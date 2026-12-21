#pragma once
#include "platform.hpp"
#include <numbers>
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
    auto stream=props.Thumbnail().OpenReadAsync().get();
    if(!stream.Size() || stream.Size()>8388608)return {};
    winrt::Windows::Storage::Streams::DataReader reader(stream);
    auto size=reader.LoadAsync(unsigned(stream.Size())).get();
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
inline void mediaLoop(std::stop_token stop){
    winrt::init_apartment();
    Manager manager{nullptr}; Media last; int selected=-1,round=0,retry=0;
    while(!stop.stop_requested()){
        int command=mediaCommand.exchange(0); Media m;
        if(!mediaEnabled){
            {std::lock_guard lock(mutex);shared.media={};}
            pauseWorker(stop,500);continue;}
        if(!command && round++%12){pauseWorker(stop,50);continue;}
        try{
            auto volume=endpoint<IAudioEndpointVolume>(); float level=0;
            if(command==5)volume->VolumeStepDown(nullptr);
            if(command==6)volume->VolumeStepUp(nullptr);
            if(SUCCEEDED(volume->GetMasterVolumeLevelScalar(&level)))m.volume=int(level*100+.5);
        }catch(...){}
        try{
            if(!manager)manager=Manager::RequestAsync().get();
            auto sessions=manager.GetSessions();
            if(command==4 && sessions.Size())selected=(selected+2)%int(sessions.Size()+1)-1;
            if(selected>=int(sessions.Size()))selected=-1;
            auto current=selected<0?manager.GetCurrentSession():sessions.GetAt(selected);
            if(current){
                if(command==1)current.TryTogglePlayPauseAsync().get();
                if(command==2)current.TrySkipPreviousAsync().get();
                if(command==3)current.TrySkipNextAsync().get();
                auto info=current.GetPlaybackInfo();auto timeline=current.GetTimelineProperties();
                m.playing=info.PlaybackStatus()==control::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                m.seek=info.Controls().IsPlaybackPositionEnabled();
                m.length=timeline.EndTime().count()/1e7;
                m.position=timeline.Position().count()/1e7;
                if(m.playing && timeline.LastUpdatedTime().time_since_epoch().count()>0)
                    m.position+=std::chrono::duration<double>(winrt::clock::now()-timeline.LastUpdatedTime()).count();
                if(command==7 && m.seek && m.length>0)
                    current.TryChangePlaybackPositionAsync(int64_t(m.length*1e5*seekPercent)).get();
                auto props=current.TryGetMediaPropertiesAsync().get();
                m.title=props.Title(); m.artist=props.Artist();m.source=current.SourceAppUserModelId();
                if(m.title.empty())m.title=L"Audio";
                if(m.source.starts_with(L"MSEdge"))m.source=L"Microsoft Edge";
                if(m.source.starts_with(L"Chrome"))m.source=L"Google Chrome";
                if(last.title==m.title && last.source==m.source && last.artist==m.artist&&(last.art||++retry%10))m.art=last.art;
                else try{m.art=artwork(props);}catch(...){log("artwork unavailable");}
            }
        }catch(...){if(manager)log("media session disconnected");manager=nullptr;}
        last=m;
        {std::lock_guard lock(mutex);shared.media=m;}
        ++generation; pauseWorker(stop,50);
    }
    manager=nullptr;winrt::uninit_apartment();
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
