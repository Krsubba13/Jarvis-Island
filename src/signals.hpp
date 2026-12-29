#pragma once
// Поток Core Audio передаёт цель одним атомарным значением. Ни COM-вызовов,
// ни отрисовки на потоке обратного вызова нет. Старое устройство отпускаем
// после переподключения, даже если исходный выход уже удалён.
inline std::atomic<int> endpointState{-1};
// Последняя координата важнее промежуточных. Один сигнал будит уже
// подключённый поток Core Audio, без запросов метаданных GSMTC при движении.
inline std::atomic<int> targetVolume{-1};
inline winrt::handle volumeWake{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
inline void requestVolume(int value){
    targetVolume=std::clamp(value,0,100);
    if(volumeWake)SetEvent(volumeWake.get());
}
struct AudioEvents: winrt::implements<AudioEvents,IAudioEndpointVolumeCallback>{
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA e) noexcept override{
        if(e)endpointState=int(e->fMasterVolume*100+.5f)+(e->bMuted?128:0);
        return S_OK;
    }
};
// Чётный номер поколения обозначает включённый микрофон, младший
// бит — системное отключение звука. При замене устройства отклоняем
// старый клик, чтобы он не включил другой микрофон.
inline std::atomic<int> micState{-1},micRequest{-1},micResult{-1};
inline void toggleMicrophone(){
    int state=micState.load();
    if(state<0){micResult=2;return;}
    micRequest=state;
    if(volumeWake)SetEvent(volumeWake.get());
}
struct Microphone {
    com_ptr<IAudioEndpointVolume> volume;
    Str id;
    int serial{};
    // Проверяем состояние перед записью. Если другой клиент уже изменил
    // его или сменилось устройство, не инвертируем новое значение.
    template<class Endpoint> static int apply(Endpoint& endpoint,int serial,int request){
        BOOL muted{};
        winrt::check_hresult(endpoint.GetMute(&muted));
        if(request>=0&&request==serial+int(muted!=0)){
            winrt::check_hresult(endpoint.SetMute(!(request&1),nullptr));
            winrt::check_hresult(endpoint.GetMute(&muted));
        }
        return serial+int(muted!=0);
    }
    // Только управление конечной точкой. Запись звука и чтение
    // аудиопотока микрофона не нужны.
    void update(int request){
        try{
            auto devices=winrt::create_instance<IMMDeviceEnumerator>(__uuidof(MMDeviceEnumerator));
            com_ptr<IMMDevice> device;
            winrt::check_hresult(devices->GetDefaultAudioEndpoint(eCapture,eConsole,device.put()));
            LPWSTR name{};winrt::check_hresult(device->GetId(&name));
            Str next=name;CoTaskMemFree(name);
            if(!volume||next!=id){
                volume=nullptr;
                winrt::check_hresult(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,volume.put_void()));
                id=next;serial+=2;
            }
            int state=apply(*volume.get(),serial,request);
            micState=state;
            if(request>=0)micResult=(state==(request^1))?(state&1):2;
        }catch(...){
            volume=nullptr;micState=-1;
            if(request>=0)micResult=2;
        }
    }
};
inline void endpointLoop(std::stop_token stop){
    winrt::init_apartment();
    Microphone microphone;
    auto sink=winrt::make_self<AudioEvents>();
    com_ptr<IAudioEndpointVolume> current;
    Str id;
    while(!stop.stop_requested()){
        microphone.update(micRequest.exchange(-1));
        try{
            auto device=speakers();LPWSTR name{};
            winrt::check_hresult(device->GetId(&name));Str next=name;CoTaskMemFree(name);
            if(!current||id!=next){
                auto fresh=endpoint<IAudioEndpointVolume>();
                if(current)current->UnregisterControlChangeNotify(sink.get());
                current=nullptr;
                winrt::check_hresult(fresh->RegisterControlChangeNotify(sink.get()));
                current=fresh;id=next;
                float v{};BOOL m{};
                if(SUCCEEDED(current->GetMasterVolumeLevelScalar(&v))&&SUCCEEDED(current->GetMute(&m)))
                    endpointState=int(v*100+.5f)+(m?128:0);
            }
        }catch(...){
            if(current)current->UnregisterControlChangeNotify(sink.get());
            current=nullptr;endpointState=-1;
        }
        auto expires=GetTickCount64()+2000;
        while(!stop.stop_requested()&&GetTickCount64()<expires){
            if(volumeWake)WaitForSingleObject(volumeWake.get(),100);else Sleep(50);
            if(int request=micRequest.exchange(-1);request>=0)microphone.update(request);
            int next=targetVolume.exchange(-1);
            if(next>=0&&current){
                if(FAILED(current->SetMasterVolumeLevelScalar(next/100.f,nullptr)))break;
                Sleep(12);
            }
        }
    }
    if(current)current->UnregisterControlChangeNotify(sink.get());
}
inline int feedbackDuration=1450;
inline int motion[3]{},motionTheme=-1;
inline Str motionKey(int index,int skin){return L"motion."+number(skin)+L"."+number(index);}
inline int defaultMotion(int skin){
    constexpr int effects[]={3,4,2,1,1,1,2,3,1,2,4,3,4,3,2,2,2};
    return effects[skin];
}
// Рамка выделения рисуется в DIP и не зависит от версии шрифта Windows.
inline void areaIcon(Canvas& c,float x,float y,unsigned color,float size=7){
    for(float dx:{-1.f,1.f})for(float dy:{-1.f,1.f}){
        float a=x+dx*size,b=y+dy*(size-1);
        c.line(a,b,a-dx*4,b,color,1.5f);
        c.line(a,b,a,b-dy*4,color,1.5f);
    }
    c.box(x-1.6f,y-1.6f,3.2f,3.2f,1.6f,color);
}
struct Feedback{
    int preview=-1,kind{},volume{},last=-1;bool mute{};
    HKL layout{};Str language;
    ULONGLONG start{},until{},sample{};
    Spring level,visibility;
    void show(int event,int value,bool muted,Str label=L""){
        auto now=GetTickCount64();
        if(now>=until||event!=kind||event!=1)start=now;
        if(now>=until)level.x=value/100.;
        preview=-1;kind=event;volume=value;mute=muted;language=label;until=now+feedbackDuration;
    }
    bool update(ULONGLONG now,double dt){
        if(now-sample>=80){
            sample=now;
            if(auto w=GetForegroundWindow()){
                auto h=GetKeyboardLayout(GetWindowThreadProcessId(w,nullptr));
                if(h&&layout&&h!=layout){
                    wchar_t tag[16]{};
                    if(GetLocaleInfoW(MAKELCID(LOWORD(ULONG_PTR(h)),SORT_DEFAULT),LOCALE_SISO639LANGNAME,tag,16)){
                        CharUpperBuffW(tag,DWORD(wcslen(tag)));show(0,100,false,tag);
                    }
                }
                if(h)layout=h;
            }
        }
        int next=endpointState.load();
        if(next>=0&&last>=0&&next!=last)show(((last^next)&128)?2:1,next&127,next>=128);
        last=next;
        auto old=visibility.x;
        bool moving=visibility.step(now<until,dt,1.,.1);
        level.step(mute?0.:volume/100.,dt,.62,.1);
        return moving||old!=visibility.x||now<until;
    }
    void draw(Canvas& c){
        if(visibility.x<=0)return;
        int style=kind>=3?2:kind;
        int fx=motion[style]?motion[style]:defaultMotion(theme);
        if(preview>=0){fx=int(cfg.get(motionKey(kind,preview),0,14));if(!fx)fx=defaultMotion(preview);}
        float a=lite||fx==11?float(GetTickCount64()<until):float(visibility.x);
        float phase=float(GetTickCount64()-start)*.009f;
        float x=c.h>80?(page==5?29.f:62.f):(c.w-226)/2,y=(c.h>80?15.f:5.f)+(1-a)*5;
        unsigned col=mute?0xff6484:c.accent;
        auto saved=c.alpha;c.alpha=a;
        c.box(x,y,226,30,15,c.light?0xe2e7ef:0x10141b);
        if(fx==2||fx==10)c.flare(x+108,y+15,120,23,col,.36f);
        if(fx==3)c.box(x+1,y+1,224,28,14,c.ink,.32f,true);
        // Стиль состояния применяется также к микрофону и снимку области.
        if(!lite && fx>=12){
            for(int j=0;j<6;j++){
                float angle=phase-j*.38f;
                float px=fx==13?18+12*cosf(angle):14+198*(.5f+.5f*sinf(angle));
                float py=fx==13?15+12*sinf(angle):fx==14?15+11*sinf(angle*3):27;
                c.box(x+px-1.5f,y+py-1.5f,3,3,1.5f,col,1-j*.15f);
            }
        }
        if(kind>=3){
            // Вспышка и расходящееся кольцо сопровождают подтверждённый
            // результат команды, без имитации сигнала микрофона.
            float progress=std::min(1.f,phase/4);
            if(!lite&&fx!=11)c.box(x+18-14*progress,y+15-14*progress,28*progress,28*progress,
                14*progress,col,1-progress,true);
            if(kind==4)areaIcon(c,x+18,y+15,col);
            else c.text(L"\xE720",x+5,y,26,30,15,col,2,true);
            if(kind==3&&mute)c.line(x+11,y+8,x+25,y+22,col,2);
            c.text(language,x+34,y,186,30,12,c.ink,1,true);
            c.alpha=saved;return;
        }
        float pulse=fx==6?8*sinf(phase)*expf(-phase*.4f):fx==2?2*sinf(phase):0;
        c.text(kind==0?L"\xE765":mute?L"\xE74F":L"\xE767",x+5,y-pulse,32,30,16,col,2,true);
        float amount=fx==11?(mute?0:volume/100.f):float(level.x);
        for(int i=0;i<32;i++){
            float wave=sinf(phase-i*.38f);
            float h=fx==5?10+6*wave:fx==8?4+12*abs(wave):fx==9?8+4*wave:fx==4?11:5;
            if(!lite&&fx>=12)h=fx==12?4+13*powf(std::max(0.f,wave),6):fx==13?7+4*wave:3+11*abs(sinf(i*13.7f+phase));
            unsigned rgb=fx==10?blend(col,0xfc7cef,i/31.f):col;
            if(fx==7||fx==2)c.flare(x+40+i*4,y+15,10,9,rgb,fx==7?.28f*(1+wave):.13f);
            c.box(x+40+i*4,y+15-h/2,fx==4||fx==5?2.6f:4.1f,h,1,rgb,i<amount*32?(fx==9?.7f+.3f*wave:1.f):.19f);
        }
        c.text(!kind?language:mute?L"MUTE":metric(volume),x+171,y,50,30,12,col,1,true);
        c.alpha=saved;
    }
};
inline Feedback feedback;
inline Spring extent{306},capsule{82};
inline double pageHeight(){
    switch(page){
    case 1:return 364;
    case 3:return gameView?626:534;
    case 11:return 600;
    case 12:return 516;
    case 13:return 416;
    case 15:return 465;
    default:return 306;
    }
}
