#pragma once
#include "platform.hpp"
#include <numbers>
#include <winrt/Windows.Media.h>
#include "library.hpp"
#include "yandex.hpp"
namespace island::v1 {
namespace control=winrt::Windows::Media::Control;
using Session=control::GlobalSystemMediaTransportControlsSession;
using Manager=control::GlobalSystemMediaTransportControlsSessionManager;
template<class T> com_ptr<T> audioService(IAudioClient* client){
    com_ptr<T> result; winrt::check_hresult(client->GetService(__uuidof(T),result.put_void())); return result;
}
inline com_ptr<IMMDevice> speakers(){
    auto devices=winrt::create_instance<IMMDeviceEnumerator>(__uuidof(MMDeviceEnumerator));
    com_ptr<IMMDevice> device;
    winrt::check_hresult(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,device.put()));
    return device;
}
template<class T> com_ptr<T> endpoint(){
    com_ptr<T> result;
    winrt::check_hresult(speakers()->Activate(__uuidof(T),CLSCTX_ALL,nullptr,result.put_void())); return result;
}
// Ограничиваем размер входного потока и декодируем миниатюру через штатный WIC.
inline std::shared_ptr<Cover> artwork(control::GlobalSystemMediaTransportControlsSessionMediaProperties const& props){
    if(!props.Thumbnail())return {};
    auto stream=bounded(props.Thumbnail().OpenReadAsync());
    if(!stream.Size() || stream.Size()>8388608)return {};
    winrt::Windows::Storage::Streams::DataReader reader(stream);
    auto size=bounded(reader.LoadAsync(unsigned(stream.Size())));
    std::vector<BYTE> bytes(size);reader.ReadBytes(bytes);
    auto wic=winrt::create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
    com_ptr<IWICStream> input; com_ptr<IWICBitmapDecoder> decoder; com_ptr<IWICBitmapFrameDecode> frame;
    com_ptr<IWICBitmapScaler> scale; com_ptr<IWICFormatConverter> convert;
    using winrt::check_hresult;
    check_hresult(wic->CreateStream(input.put()));
    check_hresult(input->InitializeFromMemory(bytes.data(),size));
    check_hresult(wic->CreateDecoderFromStream(input.get(),nullptr,WICDecodeMetadataCacheOnDemand,decoder.put()));
    check_hresult(decoder->GetFrame(0,frame.put()));
    check_hresult(wic->CreateBitmapScaler(scale.put()));
    check_hresult(scale->Initialize(frame.get(),160,160,WICBitmapInterpolationModeLinear));
    check_hresult(wic->CreateFormatConverter(convert.put()));
    check_hresult(convert->Initialize(scale.get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    auto result=std::make_shared<Cover>();auto& p=result->pixels;p.resize(160*640);
    check_hresult(convert->CopyPixels(nullptr,640,UINT(p.size()),p.data()));
    unsigned b=0,g=0,r=0;
    for(size_t i=0;i<p.size();i+=4){ b+=p[i];g+=p[i+1];r+=p[i+2]; }
    result->color=(r/25600<<16)|(g/25600<<8)|(b/25600);
    return result;
}
// События не переносят данные в UI. Обработчик лишь пробуждает единственный
// поток-владелец. Даже запоздалый вызов старого источника не может опубликовать трек.
struct MediaStateManager {
    YandexBridge yandex;
    ULONGLONG nextAccessibility{};
    Manager manager{nullptr};
    using Status=control::GlobalSystemMediaTransportControlsSessionPlaybackStatus;
    struct Source {
        Session session{nullptr};uint64_t id{};
        Session::PlaybackInfoChanged_revoker playback;
        Session::MediaPropertiesChanged_revoker metadata;
        Session::TimelinePropertiesChanged_revoker timeline;
        bool playing{},valid{},current{};
    };
    Manager::SessionsChanged_revoker list;
    Manager::CurrentSessionChanged_revoker current;
    std::vector<std::unique_ptr<Source>> sources;
    uint64_t sequence{},chosen{},missingSince{},lastCover{};
    Media last;
    Favorites favorites;
    LocalQueue local;
    void connect(){
        auto signal=[](auto const&,auto const&){++mediaEvents;};
        if(!manager){
            manager=bounded(Manager::RequestAsync());
            list=manager.SessionsChanged(winrt::auto_revoke,signal);
            current=manager.CurrentSessionChanged(winrt::auto_revoke,signal);
        }
        auto active=manager.GetCurrentSession();
        std::vector<std::unique_ptr<Source>> fresh;
        for(auto session:manager.GetSessions())try{
            auto match=std::find_if(sources.begin(),sources.end(),[&](auto& p){return p&&p->session==session;});
            std::unique_ptr<Source> src;
            if(match!=sources.end())src=std::move(*match);
            else{
                src=std::make_unique<Source>();src->session=session;src->id=++sequence;
                src->playback=session.PlaybackInfoChanged(winrt::auto_revoke,signal);
                src->metadata=session.MediaPropertiesChanged(winrt::auto_revoke,signal);
                src->timeline=session.TimelinePropertiesChanged(winrt::auto_revoke,signal);
            }
            src->current=active==session;src->valid=false;
            try{
                auto info=session.GetPlaybackInfo();
                if(info){src->playing=info.PlaybackStatus()==Status::Playing;src->valid=true;}
            }catch(...){}
            fresh.push_back(std::move(src));
        }catch(...){log("media session unavailable");}
        sources.swap(fresh);
    }
    Source* pick(){
        Source* best=nullptr; int score=-1;bool found=false;
        for(auto& p:sources){
            if(p->id==chosen)found=true;
            if(!p->valid)continue;
            int rank=(p->id==chosen?32:0)+(p->playing?16:0)+(p->current?4:0)+(p->id==last.id?2:0);
            if(rank>score){score=rank;best=p.get();}
        }
        // Кратковременное исчезновение браузерной вкладки не должно
        // оставлять выбор привязанным к удалённому объекту.
        if(!found)chosen=0;
        return best;
    }
    void cycle(){
        auto it=std::find_if(sources.begin(),sources.end(),[&](auto& p){return p->id==chosen;});
        if(!chosen)it=sources.begin();
        else if(it!=sources.end())++it;
        chosen=it==sources.end()?0:(*it)->id;
    }
    // Метаданные публикуются одним снимком. Последний корректный снимок
    // переживает короткую паузу в списке сессий при переходе к следующему треку.
    void update(std::stop_token stop){
        std::deque<TransportCommand> queue;
        std::vector<fs::path> files;
        {std::lock_guard lock(mutex);queue.swap(commands);files.swap(pendingFiles);}
        if(!files.empty())try{
            local.load(files,stop);mediaResult=14;
        }catch(...){mediaResult=-14;}
        try{connect();}catch(...){sources.clear();manager=nullptr;}
        int level=last.volume;BOOL muted=FALSE;
        try{
            auto volume=endpoint<IAudioEndpointVolume>();float scalar{};
            for(auto cmd:queue){
                if(cmd.action==9&&SUCCEEDED(volume->GetMute(&muted)))volume->SetMute(!muted,nullptr);
                if(cmd.action==5)volume->VolumeStepDown(nullptr);
                if(cmd.action==6)volume->VolumeStepUp(nullptr);
                if(cmd.action==8)volume->SetMasterVolumeLevelScalar(std::clamp(cmd.value,0,100)/100.f,nullptr);
            }
            volume->GetMute(&muted);
            if(SUCCEEDED(volume->GetMasterVolumeLevelScalar(&scalar)))level=int(scalar*100+.5);
        }catch(...){level=-1;}
        for(auto cmd:queue){
            if(stop.stop_requested())return;
            if(cmd.action==15||((cmd.action==10||cmd.action==11||cmd.action==12)&&cmd.key.starts_with(L"YM:"))){
                auto source=pick();
                mediaResult=-15;
                if(source&&source->id==cmd.id&&last.yandex&&last.id==cmd.id&&cmd.key==L"YM:"+trackKey(last)){
                    try{
                        auto props=bounded(source->session.TryGetMediaPropertiesAsync());
                        if(props&&props.Title()==last.title&&props.Artist()==last.artist)
                            mediaResult=yandex.invoke(last,cmd.action);
                    }catch(...){log("Yandex control unavailable");}
                }
                continue;
            }
            if(cmd.action==12){
                if(!cmd.key.empty())mediaResult=favorites.toggle(cmd.key)?12:-12;
                continue;
            }
            if(cmd.action==14){
                try{local.select(unsigned(cmd.value));}catch(...){mediaResult=-14;}
                continue;
            }
            if(cmd.action==13){local.leave();chosen=cmd.id;continue;}
            if(cmd.action==4){local.leave();cycle();continue;}
            if(cmd.id==localSession){
                try{local.command(cmd.action,cmd.value);}catch(...){mediaResult=-14;}
                continue;
            }
            auto p=pick();if(!p||p->id!=cmd.id){if(cmd.action==10||cmd.action==11)mediaResult=-cmd.action;continue;}
            auto& session=p->session;
            try{
                // Возможности и текущее состояние возвращаются независимо.
                // Даже при пустом состоянии пробуем штатную команду и проверяем ответ.
                if(cmd.action==10)mediaResult=bounded(session.TryChangeShuffleActiveAsync(!last.shuffle))?10:-10;
                if(cmd.action==11)mediaResult=bounded(session.TryChangeAutoRepeatModeAsync(
                    static_cast<winrt::Windows::Media::MediaPlaybackAutoRepeatMode>((last.repeat+1)%3)))?11:-11;
                if(cmd.action==1){
                    if(last.toggle)bounded(session.TryTogglePlayPauseAsync());
                    else if(p->playing)bounded(session.TryPauseAsync());else bounded(session.TryPlayAsync());
                }
                if(cmd.action==2)bounded(session.TrySkipPreviousAsync());
                if(cmd.action==3)bounded(session.TrySkipNextAsync());
                if(cmd.action==7&&last.seek)bounded(session.TryChangePlaybackPositionAsync(int64_t(last.length*1e5*cmd.value)));
            }catch(...){if(cmd.action==10||cmd.action==11)mediaResult=-cmd.action;log("media command failed");}
        }
        auto selected=pick(); Media m;
        if(local.active){missingSince=0;}
        else if(!selected){
            if(!missingSince)missingSince=GetTickCount64();
            if(GetTickCount64()-missingSince<1400 && last.id&&last.id!=localSession&&queue.empty()&&files.empty())return;
        }else{
            missingSince=0;auto session=selected->session;
            m.connected=true;m.id=selected->id;m.manual=chosen==m.id;m.count=unsigned(sources.size());
            m.source=session.SourceAppUserModelId();
            Str key=m.source;CharLowerBuffW(key.data(),DWORD(key.size()));
            m.yandex=yandexId(key);
            if(m.yandex||key.find(L"yandexmusic")!=Str::npos||key.find(L"яндекс музыка")!=Str::npos)m.source=L"Яндекс Музыка";
            else if(key.find(L"yandex")!=Str::npos||key.starts_with(L"browser.exe"))m.source=L"Яндекс Браузер";
            else if(key.starts_with(L"msedge"))m.source=L"Microsoft Edge";
            else if(key.starts_with(L"chrome"))m.source=L"Google Chrome";
            else if(key.find(L"firefox")!=Str::npos)m.source=L"Firefox";
            auto info=session.GetPlaybackInfo();if(!info)throw winrt::hresult_error(E_PENDING);
            m.playing=info.PlaybackStatus()==Status::Playing;
            auto controls=info.Controls();
            if(controls){
                try{
                    m.canShuffle=controls.IsShuffleEnabled();m.canRepeat=controls.IsRepeatEnabled();
                    if(auto shuffle=info.IsShuffleActive())m.shuffle=shuffle.Value();
                    if(auto repeat=info.AutoRepeatMode())m.repeat=int(repeat.Value());
                }catch(...){}
                m.seek=controls.IsPlaybackPositionEnabled();m.play=controls.IsPlayEnabled();
                m.pause=controls.IsPauseEnabled();m.toggle=controls.IsPlayPauseToggleEnabled();
                m.next=controls.IsNextEnabled();m.previous=controls.IsPreviousEnabled();
            }
            try{
                if(auto rate=info.PlaybackRate())m.rate=rate.Value();
                auto timeline=session.GetTimelineProperties();
                if(timeline){
                    m.length=timeline.EndTime().count()/1e7;m.position=timeline.Position().count()/1e7;
                    if(m.playing&&timeline.LastUpdatedTime().time_since_epoch().count()>0)
                        m.position+=std::max(0.,std::chrono::duration<double>(winrt::clock::now()-timeline.LastUpdatedTime()).count())*m.rate;
                }
            }catch(...){}
            m.updated=GetTickCount64();
            auto props=bounded(session.TryGetMediaPropertiesAsync());
            if(!props)throw winrt::hresult_error(E_PENDING);
            m.title=props.Title();m.artist=props.Artist();m.album=props.AlbumTitle();
            if(m.title.empty())m.title=m.source.empty()?L"Audio":m.source;
            bool same=last.id==m.id&&last.title==m.title&&last.artist==m.artist&&last.album==m.album;
            if(same&&(last.art||m.updated-lastCover<5000))m.art=last.art;
            else try{lastCover=m.updated;m.art=artwork(props);}catch(...){log("thumbnail unavailable");}
            if(!same)log("media track updated");
        }
        local.snapshot(m);
        if(m.yandex){
            if(last.yandex&&m.id==last.id&&trackKey(m)==trackKey(last)&&queue.empty()&&GetTickCount64()<nextAccessibility){
                m.yandexReady=last.yandexReady;m.liked=last.liked;
                m.canRepeat=last.canRepeat;m.repeat=last.repeat;
                m.canShuffle=last.canShuffle;m.shuffle=last.shuffle;
            }else try{
                yandex.refresh(m);nextAccessibility=GetTickCount64()+6500;
            }catch(...){log("Yandex accessibility unavailable");}
        }
        else m.liked=favorites.entries.contains(trackKey(m));
        if(listingSessions){
            m.favorites.assign(favorites.entries.begin(),favorites.entries.end());
            for(auto& src:sources)if(src->valid)try{
                Str label(src->session.SourceAppUserModelId());
                if(src->id==m.id)label=m.title+L" · "+m.source;
                else if(m.sessions.size()<12){
                    auto props=bounded(src->session.TryGetMediaPropertiesAsync());
                    if(props)label=Str(props.Title())+L" · "+label;
                }
                m.sessions.emplace_back(src->id,label);
                if(stop.stop_requested())return;
            }catch(...){}
        }
        m.volume=level;m.muted=muted!=FALSE;
        if(last.id!=m.id||last.playing!=m.playing)log(m.playing?"media playing":m.id?"media paused":"media empty");
        last=m;
        {std::lock_guard lock(mutex);shared.media=m;}
        ++generation;
    }
};
inline void mediaLoop(std::stop_token stop){
    winrt::init_apartment();
    std::unique_ptr<MediaStateManager> state;
    unsigned seen=0;uint64_t nextPoll=0;int failures=0;
    while(!stop.stop_requested()){
        if(!mediaEnabled){
            state.reset();nextPoll=0;
            {std::lock_guard lock(mutex);shared.media={};commands.clear();pendingFiles.clear();}
            pauseWorker(stop,200);continue;
        }
        if(seen==mediaEvents&&GetTickCount64()<nextPoll){pauseWorker(stop,50);continue;}
        seen=mediaEvents.load();
        try{
            if(!state)state=std::make_unique<MediaStateManager>();
            state->update(stop);failures=0;
            nextPoll=GetTickCount64()+(state->local.active?500:state->last.playing?1500:3000);
        }catch(...){
            if(!failures++)log("media retry");
            if(failures>=4){
                state.reset();std::lock_guard lock(mutex);shared.media={};++generation;
            }
            pauseWorker(stop,failures<4?250:1500);
        }
    }
    state.reset();winrt::uninit_apartment();
}
// 512 отсчётов микса превращаются в 64 полосы. Для спектра используется
// дискретное преобразование с окном Ханна. Таблица коэффициентов строится один раз.
struct Analyzer {
    float cosine[64][512]{},sine[64][512]{};
    Analyzer(){
        for(int k=0;k<64;k++)for(int n=0;n<512;n++){
            double a=2*std::numbers::pi*n/512, w=.5-.5*cos(a);
            cosine[k][n]=float(w*cos((k+1)*a)); sine[k][n]=float(w*sin((k+1)*a));
        }
    }
    void publish(const float* samples){
        std::array<float,64> wave{},bars{},spectrum{};
        for(int k=0;k<64;k++){
            wave[k]=samples[k*8];
            for(int j=0;j<8;j++)bars[k]=std::max(bars[k],std::abs(samples[k*8+j]));
            if(visual==1){
                float x=0,y=0;
                for(int n=0;n<512;n++){x+=samples[n]*cosine[k][n];y+=samples[n]*sine[k][n];}
                spectrum[k]=std::min(1.f,std::hypot(x,y)/32);
            }
        }
        std::lock_guard lock(mutex);shared.wave=wave;shared.bars=bars;shared.spectrum=spectrum;shared.sound=true;
    }
};
inline void loopback(std::stop_token stop){
    winrt::init_apartment(); auto analyzer=std::make_unique<Analyzer>();
    using winrt::check_hresult;
    while(!stop.stop_requested()){
        if(!visual){pauseWorker(stop,300);continue;}
        try{
            auto client=endpoint<IAudioClient>(); WAVEFORMATEX* format=nullptr;
            check_hresult(client->GetMixFormat(&format));
            std::unique_ptr<WAVEFORMATEX,decltype(&CoTaskMemFree)> guard(format,CoTaskMemFree);
            if(format->wBitsPerSample!=32 || !(format->wFormatTag==WAVE_FORMAT_IEEE_FLOAT ||
                (format->wFormatTag==WAVE_FORMAT_EXTENSIBLE && reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format)->SubFormat.Data1==WAVE_FORMAT_IEEE_FLOAT)))
                throw winrt::hresult_error(E_NOTIMPL);
            check_hresult(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,1000000,0,format,nullptr));
            auto capture=audioService<IAudioCaptureClient>(client.get());check_hresult(client->Start());
            float ring[512]{}; unsigned cursor=0;
            while(visual && !stop.stop_requested()){
                std::this_thread::sleep_for(33ms); UINT32 count=0; bool received=false;
                for(;;){
                    check_hresult(capture->GetNextPacketSize(&count));if(!count)break;
                    BYTE* data=nullptr; DWORD flags=0;check_hresult(capture->GetBuffer(&data,&count,&flags,nullptr,nullptr));
                    for(unsigned i=0;i<count;i++){
                        float sample=0;
                        if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT))for(int j=0;j<format->nChannels;j++)
                            sample+=reinterpret_cast<float*>(data)[i*format->nChannels+j]/format->nChannels;
                        ring[cursor++%512]=sample;
                    }
                    capture->ReleaseBuffer(count);received=true;
                }
                if(received){
                    float sorted[512];for(int i=0;i<512;i++)sorted[i]=ring[(cursor+i)%512];
                    analyzer->publish(sorted);
                }else{std::lock_guard lock(mutex);shared.sound=false;}
            }
            client->Stop();
        }catch(...){log("loopback unavailable");pauseWorker(stop,3000);}
        std::lock_guard lock(mutex);shared.sound=false;
    }
    winrt::uninit_apartment();
}
}
