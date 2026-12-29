// Сборка только по явной опции ISLAND_PROBES. Снимаем собственное окно
// через PrintWindow. В режиме --media читаем состояние плеера без команд
// и записи параметров в пользовательский профиль.
#define wWinMain ApplicationEntry
#include "../src/main.cpp"
#undef wWinMain
#include <iostream>
using namespace island::v1;
void capture(HWND owner,Str name){
    RECT r{};GetClientRect(owner,&r);
    auto view=panel.viewport;
    auto dc=GetDC(owner);auto cache=CreateCompatibleDC(dc);
    BITMAPINFO info{};auto& hdr=info.bmiHeader;hdr.biSize=sizeof(hdr);
    hdr.biWidth=r.right;hdr.biHeight=-r.bottom;hdr.biPlanes=1;hdr.biBitCount=32;
    void* bits{};auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto old=SelectObject(cache,bitmap);
    if(!PrintWindow(owner,cache,PW_RENDERFULLCONTENT))throw std::runtime_error("capture");
    GdiFlush();
    BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(hdr);
    hdr.biWidth=view.right-view.left;hdr.biHeight=view.top-view.bottom;
    file.bfSize=file.bfOffBits+hdr.biWidth*(-hdr.biHeight)*4;
    std::ofstream out(home/(name+L".bmp"),std::ios::binary);
    out.write(reinterpret_cast<char*>(&file),sizeof(file));out.write(reinterpret_cast<char*>(&hdr),sizeof(hdr));
    // PrintWindow рисует всё окно от (0,0), включая поля за областью ввода.
    for(int y=view.top;y<view.bottom;y++)
        out.write(static_cast<char*>(bits)+4*(y*r.right+view.left),hdr.biWidth*4);
    SelectObject(cache,old);DeleteObject(bitmap);DeleteDC(cache);ReleaseDC(owner,dc);
}
void pump(int ms){
    auto end=GetTickCount64()+ms;
    do{
        MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        tick();Sleep(6);
    }while(GetTickCount64()<end);
}
int main(int argc,char** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    home=fs::current_path()/L"captures";fs::create_directories(home);cfg.file=home/L"probe.ini";createProfile(cfg.file);
    // Декодируем собственный снимок из документации без внешних ресурсов.
    if(fs::exists(L"../docs/home.png")){
        auto photo=std::async(std::launch::async,Photo::read,fs::path(L"../docs/home.png")).get();
        if(!photo.width||photo.pixels.size()!=4*photo.width*photo.height)return 28;
    }
    bool queueTest=argc>1&&std::string_view(argv[1])=="--queue";
    bool listen=argc>1&&std::string_view(argv[1])=="--media";
    cfg.set(L"openWidth",422);cfg.set(L"compactWidth",82);cfg.set(L"musicWidth",274);
    cfg.set(L"openSpeed",100);cfg.set(L"closeSpeed",100);cfg.set(L"openBounce",20);cfg.set(L"closeBounce",20);
    cfg.set(L"open",130);cfg.set(L"close",360);
    cfg.set(L"minutes",25);cfg.set(L"timerSeconds",0);cfg.set(L"network",1);
    cfg.set(L"media",listen||queueTest?1:0);cfg.set(L"stats",0);cfg.set(L"skin",6);cfg.set(L"netBlock",0);
    cfg.set(L"position",1);cfg.set(L"screen",0);cfg.set(L"follow",0);
    displays();readWindowsQuiet();
    winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.put()));
    winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(fonts.put_void())));
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=procedure;cls.lpszClassName=L"JarvisIslandProbe";
    RegisterClassW(&cls);
    auto create=[&]{return CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"Jarvis Island Test",WS_POPUP,0,0,148,34,nullptr,nullptr,cls.hInstance,nullptr);};
    panel.hwnd=create();refresh();selectPage(5);arrange();ShowWindow(panel.hwnd,SW_SHOWNOACTIVATE);
    if(argc>1&&std::string_view(argv[1])=="--smooth"){
        // Изолированный профиль, имитация сообщения медиасеанса без плеера.
        hoverOpen=hoverClose=false;mediaEnabled=musicBlock=true;
        position=0;
        // Белая подложка только под тестовым окном даёт контрольный цвет
        // для проверки субпиксельного покрытия после композиции DWM.
        auto anchor=monitors[monitorIndex];
        auto plate=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"",
            WS_POPUP|SS_WHITERECT,anchor.left+14,anchor.top+12,100,100,nullptr,nullptr,cls.hInstance,nullptr);
        SetWindowPos(plate,panel.hwnd,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
        arrange();
        pump(850);
        std::cout<<"clock="<<panel.w<<std::endl;
        if(std::abs(panel.w-closedSpan(compactWidth,dpi/96,panelRawDpi))>2)return 101;
        capture(panel.hwnd,L"clock");
        DwmFlush();
        POINT point{panel.viewport.left,panel.viewport.top};ClientToScreen(panel.hwnd,&point);
        auto surface=GetDC(nullptr);
        int middle=0,white=0,black=0;
        int corner=std::min(95,int(std::lround(20*dpi/96)));
        for(int y=0;y<corner;y++){
            for(int x=0;x<corner;x++){
                int level=GetRValue(GetPixel(surface,point.x+x,point.y+y));
                if(level>235)++white;else if(level<40)++black;else ++middle;
            }
        }
        ReleaseDC(nullptr,surface);DestroyWindow(plate);
        std::cout<<"corner white="<<white<<" dark="<<black<<" blended="<<middle<<std::endl;
        if(!white || !black || middle<corner/2)return 108;
        {std::lock_guard lock(mutex);shared.media.playing=true;shared.media.title=L"Music";}
        ++generation;pump(1200);
        std::cout<<"music="<<panel.w<<std::endl;
        if(std::abs(panel.w-musicWidth)>2)return 102;
        capture(panel.hwnd,L"music");
        {std::lock_guard lock(mutex);shared.media.playing=false;}
        ++generation;pump(1200);
        if(std::abs(panel.w-closedSpan(compactWidth,dpi/96,panelRawDpi))>2)return 103;
        settings();pump(850);jumpTo(1);pump(80);
        if(std::abs(panel.w-openWidth)>2)return 104;
        SendMessageW(panel.hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);
        int changes=0;float last=0;
        for(int i=0;i<60;i++){
            pump(6);if(scroll<last || scroll>98.41f)return 105;
            if(scroll!=last)++changes;last=scroll;
        }
        std::cout<<"settings="<<panel.w<<" steps="<<changes<<" final="<<scroll<<std::endl;
        if(changes<6 || std::abs(scroll-98.4)>.1)return 106;
        capture(panel.hwnd,L"settings");
        picker(std::vector<Str>(17,L"Choice"),0,[](int){});
        SendMessageW(panel.hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);pump(420);
        if(firstOption!=2 || optionMotion.position.x!=88)return 107;
        panel.reset();DestroyWindow(panel.hwnd);return 0;
    }
    if(argc>1&&std::string_view(argv[1])=="--motion"){
        // Одинаковая последовательность шагов до и после смены отрисовки.
        // Измеряем геометрию реального окна, не частоту физического дисплея.
        int resizes=0,moves=0,changes=0,drift=0,reverse=0;
        RECT prev{},before{};
        auto shape=[&]{
            RECT r{};auto region=CreateRectRgn(0,0,0,0);
            GetWindowRgn(panel.hwnd,region);GetRgnBox(region,&r);DeleteObject(region);
            MapWindowPoints(panel.hwnd,nullptr,reinterpret_cast<POINT*>(&r),2);return r;
        };
        GetWindowRect(panel.hwnd,&prev);before=shape();
        for(int target:{1,0})for(int i=0;i<80;i++){
            spring.approach(target,1./144);
            arrange();
            RECT now{};GetWindowRect(panel.hwnd,&now);
            if(now.left!=prev.left||now.top!=prev.top)++moves;
            if(now.right-now.left!=prev.right-prev.left||now.bottom-now.top!=prev.bottom-prev.top)++resizes;
            auto current=shape();
            if(!EqualRect(&current,&before))++changes;
            if(current.left+current.right!=before.left+before.right)++drift;
            auto delta=current.right-current.left-(before.right-before.left);
            if(target?delta<0:delta>0)++reverse;
            before=current;prev=now;
        }
        std::cout<<"HWND moves="<<moves<<" resizes="<<resizes<<" visible changes="<<changes
            <<" center shifts="<<drift<<" reversals="<<reverse<<"\n";
        HoverAnchor anchor;
        if(!anchor.update(true,{500,20},false)||!anchor.update(false,{500,20},true)||
           anchor.update(false,{504,20},true)||anchor.update(false,{500,20},true))return 92;
        // Изменение формы не должно захватывать мышь на прозрачных полях.
        for(int dock=0;dock<8;dock++){
            position=dock;spring={};arrange();
            RECT host{};GetWindowRect(panel.hwnd,&host);
            for(double progress:{0.,.1,.35,.6,1.,.4,0.}){
                spring.x=progress;arrange();
                RECT check{};GetWindowRect(panel.hwnd,&check);
                if(!EqualRect(&host,&check))return 93;
                auto view=panel.viewport;
                HRGN region=CreateRectRgn(0,0,0,0);
                if(!GetWindowRgn(panel.hwnd,region)||!PtInRegion(region,(view.left+view.right)/2,(view.top+view.bottom)/2)
                    ||PtInRegion(region,view.left-1,view.top+5))return 94;
                DeleteObject(region);
            }
        }
        DestroyWindow(panel.hwnd);
        return (moves||resizes||drift||reverse||changes<20)?91:0;
    }
    std::jthread monitor(monitorLoop),network(networkLoop),media(mediaLoop),audio(loopback);
    if(queueTest){
        // Три локальных WAV с цифровой тишиной. Не запускаем команды для
        // браузеров и не запускаем поток управления системной громкостью.
        std::vector<fs::path> paths;
        for(int i=1;i<=3;i++){
            auto path=home/(L"Test "+number(i)+L".wav");
            std::ofstream out(path,std::ios::binary);
            auto put=[&](int n,int size=4){out.write(reinterpret_cast<char*>(&n),size);};
            out<<"RIFF";put(480036);out<<"WAVEfmt ";put(16);put(1,2);put(1,2);
            put(8000);put(16000);put(2,2);put(16,2);out<<"data";put(480000);
            out<<std::string(480000,'\0');paths.push_back(path);
        }
        {std::lock_guard lock(mutex);pendingFiles=paths;}++mediaEvents;
        pinned=true;showList(1);pump(2300);
        auto click=[](int x,int y){
            auto pos=MAKELPARAM(panel.viewport.left+int(x*dpi/96),panel.viewport.top+int(y*dpi/96));
            SendMessageW(panel.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,pos);
            SendMessageW(panel.hwnd,WM_LBUTTONUP,0,pos);pump(650);
        };
        if(data.media.localTracks.size()!=3)return 30;
        capture(panel.hwnd,L"queue");click(144,214);pump(650);
        if(data.media.id!=localSession||data.media.trackIndex!=1||!data.media.playing)return 31;
        bool before=data.media.liked;click(83,261);
        if(data.media.liked==before||Favorites{}.entries.contains(trackKey(data.media))==before)return 32;
        click(83,261);if(data.media.liked!=before)return 33;
        click(46,261);if(!data.media.shuffle)return 34;
        for(int modeValue:{1,2,0}){click(377,261);if(data.media.repeat!=modeValue)return 35;}
        click(340,261);if(page!=15)return 36;
        click(364,80);if(page!=5)return 37;
        auto mouse=[](UINT msg,int x,int y){
            SendMessageW(panel.hwnd,msg,msg==WM_LBUTTONDOWN?MK_LBUTTON:0,MAKELPARAM(panel.viewport.left+int(x*dpi/96),panel.viewport.top+int(y*dpi/96)));
        };
        mouse(WM_LBUTTONDOWN,75,223);mouse(WM_MOUSEMOVE,211,223);
        if(previewKey!=L"seek"||abs(previewValue-50)>1)return 61;
        mouse(WM_LBUTTONUP,211,223);pump(800);
        if(data.media.position<14||data.media.position>19||activeScrub)return 62;
        // Реальный указатель остаётся вне стенда. Windows вправе поставить
        // WM_MOUSELEAVE сразу после синтетического движения. Обрабатываем
        // каждый из двух отсчётов до следующей выборки очереди сообщений.
        mouse(WM_MOUSEMOVE,302,261);tick();pump(175);
        if(!volumeBar.open){
            std::cout<<"hover failure volume="<<data.media.volume<<" connected="<<data.media.connected
                <<" page="<<page<<" hideAt="<<volumeBar.hideAt<<" now="<<GetTickCount64()<<"\n";
            return 47;
        }
        capture(panel.hwnd,L"volumeHover");
        mouse(WM_MOUSEMOVE,301,226);tick();pump(115);
        mouse(WM_LBUTTONDOWN,223,191);
        mouse(WM_MOUSEMOVE,281,170);
        if(!volumeBar.dragging||targetVolume<47||targetVolume>51)return 48;
        mouse(WM_LBUTTONUP,338,191);
        if(volumeBar.dragging||targetVolume<93||targetVolume>96)return 49;
        mouse(WM_MOUSEMOVE,63,76);pump(650);
        if(volumeBar.open||volumeBar.opacity.x>.01)return 50;
        auto& bar=volumeBar;
        bar.update(100,.05,true,302,261);
        bar.update(290,.05,true,304,230);
        if(!bar.open)return 38;
        bar.move(219,300);if(targetVolume!=0)return 39;
        bar.move(400,310);if(targetVolume!=100)return 40;
        bar.update(700,.05,true,90,90);if(bar.open)return 41;
        targetVolume=-1;
        readWindowsQuiet();std::cout<<"NotificationMode "<<windowsQuiet.load()<<"\n";
        windowsQuiet=1;followQuiet=true;quietFor(0);if(!silenced())return 42;
        windowsQuiet=0;if(silenced())return 43;
        readWindowsQuiet();
        std::cout<<"Queue, playback, favorites, shuffle, repeat, volume and DND OK\n";
    }else if(listen){
        pump(3300);capture(panel.hwnd,L"session");pinned=true;selectPage(0);pump(700);capture(panel.hwnd,L"player");
        std::cout<<"connected "<<data.media.connected<<" playing "<<data.media.playing<<" pcm "<<data.sound<<" art "<<bool(data.media.art)<<"\n";
        std::cout<<"Yandex "<<data.media.yandex<<" UIA "<<data.media.yandexReady<<" repeat control "<<data.media.canRepeat<<" shuffle control "<<data.media.canShuffle<<"\n";
        showList(0);pump(1400);capture(panel.hwnd,L"sessionList");
        std::cout<<"Visible sessions "<<data.media.sessions.size()<<"\n";
        selectPage(5);pump(550);capture(panel.hwnd,L"dashboard");
    }else{
        pump(3000);capture(panel.hwnd,L"compact");
        if(abs(panel.w-closedSpan(clock12?104:82,dpi/96,panelRawDpi))>2)return 58;
        if(!data.network.name.empty()){
            change(L"threshold",0);change(L"netBlock",1);pump(900);
            if(abs(panel.w-(clock12?215:193))>2)return 63;
            capture(panel.hwnd,L"networkCompact");change(L"netBlock",0);pump(900);
        }
        for(int i=0;i<56;i++){
            pinned=i<29;pump(17);capture(panel.hwnd,L"motion"+number(100+i));
        }
        pump(600);
        if(spring.x!=0)return 5;
        auto r=monitors.front();
        dockAt({r.left+1,(r.top+r.bottom)/2});pump(300);
        if(position!=6||panel.w>19)return 10;
        capture(panel.hwnd,L"edge");
        dockAt({r.right-1,(r.top+r.bottom)/2});pump(220);
        if(position!=7)return 11;
        dockAt({(r.left+r.right)/2,r.top+2});
        pinned=true;pump(650);if(spring.x!=1)return 6;
        for(int index:{5,1,2,3,4,6,7,8,9,10,12,13}){
            selectPage(index);pump(450);capture(panel.hwnd,L"page"+number(index));
            if(!panel.target||panel.hits.size()<10)return 7;
        }
        // Обработчик микрофона здесь не запущен. Передаём тестовое
        // состояние и проверяем запрос, не меняя звук на ПК владельца.
        selectPage(5);pump(480);
        island::v1::Microphone input;input.update(-1);
        std::cout<<"Default microphone available "<<(micState.load()>=0)<<"\n";
        struct TestInput {
            BOOL muted{};int writes{};
            HRESULT GetMute(BOOL* out){*out=muted;return S_OK;}
            HRESULT SetMute(BOOL value,LPCGUID){muted=value;++writes;return S_OK;}
        } endpoint;
        if(island::v1::Microphone::apply(endpoint,2,2)!=3||!endpoint.muted)return 86;
        if(island::v1::Microphone::apply(endpoint,2,2)!=3||island::v1::Microphone::apply(endpoint,4,3)!=5||endpoint.writes!=1)return 87;
        if(island::v1::Microphone::apply(endpoint,2,3)!=2||endpoint.muted)return 88;
        micState=2;pump(100);capture(panel.hwnd,L"quickActions");
        auto hitAction=[](float x){
            Action action;
            for(auto& hit:panel.hits)if(inside(hit.rect,x,30))action=hit.action;
            return action;
        };
        auto mic=hitAction(289),snip=hitAction(321);
        if(!mic||!snip||!snip.target<void(*)()>()||*snip.target<void(*)()>()!=startAreaCapture)return 80;
        mic();if(micRequest.exchange(-1)!=2)return 81;
        micState=3;micResult=1;pump(230);capture(panel.hwnd,L"micMuted");
        if(feedback.kind!=3||!feedback.mute)return 82;
        mic();if(micRequest.exchange(-1)!=3)return 83;
        micState=-1;mic();pump(100);if(micRequest!=-1||micResult!=-1)return 84;
        AreaCapture selection;
        selection.start={180,125};selection.cursor={40,23};
        RECT expected{40,23,180,125},actual=selection.selection();
        if(!EqualRect(&expected,&actual))return 85;
        // Выделение на синтетической поверхности. Буфер обмена владельца
        // и пиксели рабочего стола не используются.
        HDC source=CreateCompatibleDC(nullptr);
        auto bitmap=CreateBitmap(200,150,1,1,nullptr);
        auto previous=SelectObject(source,bitmap);
        PatBlt(source,0,0,200,150,BLACKNESS);
        PatBlt(source,40,23,1,1,WHITENESS);
        auto part=AreaCapture::extract(source,actual);
        BITMAP info{};if(!part||!GetObjectW(part,sizeof(info),&info)||info.bmWidth!=140||info.bmHeight!=102)return 89;
        SelectObject(source,part);
        if(GetPixel(source,0,0)!=RGB(255,255,255)||GetPixel(source,1,1)!=0)return 90;
        SelectObject(source,previous);DeleteDC(source);DeleteObject(part);DeleteObject(bitmap);
        feedback={};
        selectPage(1);startCountdown(300);pump(480);pauseCountdown();
        if(deadline||pausedSeconds<298||pausedSeconds>300)return 12;
        pump(180);capture(panel.hwnd,L"paused");
        pauseCountdown();if(!deadline||pausedSeconds||timerSpan!=300)return 13;
        deadline=timerSpan=0;saveTimer();quietFor(15);
        if(!dnd||quietUntil-time(nullptr)<898)return 14;
        quietFor(0);if(dnd||quietUntil)return 15;
        for(int style:{0,1,2,3,4,5}){
            change(L"skin",style);selectPage(2);pump(420);capture(panel.hwnd,L"style"+number(style));
        }
        change(L"skin",6);settings();pump(650);
        if(page!=11||abs(panel.w-422)>2||abs(panel.h-600)>2)return 8;
        for(int i=0;i<19;i++){
            jumpTo(i);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(100);
            if(!panel.target||panel.hits.size()<13)return 9;
            capture(panel.hwnd,L"settings"+number(i));
        }
        // Доставляем обычные сообщения нашему окну. Глобальный курсор,
        // громкость и активное приложение пользователя не меняются.
        auto click=[](int x,int y){
            auto point=MAKELPARAM(panel.viewport.left+int(x*dpi/96),panel.viewport.top+int(y*dpi/96));
            SendMessageW(panel.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,point);
            SendMessageW(panel.hwnd,WM_LBUTTONUP,0,point);pump(80);
        };
        jumpTo(1);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(100);
        auto slide=[](int x,int y,int endX,int endY){
            auto point=[](int a,int b){return MAKELPARAM(panel.viewport.left+int(a*dpi/96),panel.viewport.top+int(b*dpi/96));};
            SendMessageW(panel.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,point(x,y));
            SendMessageW(panel.hwnd,WM_MOUSEMOVE,MK_LBUTTON,point(endX,endY));pump(55);
            SendMessageW(panel.hwnd,WM_LBUTTONUP,0,point(endX,endY));pump(65);
        };
        // Проверяем ввод при смещении и уменьшении содержимого.
        jumpTo(17);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(140);
        slide(218,245,295,245);pump(650);if(abs(panel.w-550)>2)return 70;
        slide(290,245,238,245);pump(650);if(abs(panel.w-360)>2)return 71;
        click(260,291);pump(650);if(abs(panel.w-422)>2)return 72;
        jumpTo(18);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(140);
        slide(215,246,276,246);if(openSpeed!=200||closeSpeed!=100)return 73;
        slide(215,377,170,377);if(closeSpeed!=25||openSpeed!=200)return 74;
        click(320,421);if(openSpeed!=100||closeSpeed!=100)return 75;
        float savedScroll=scroll;
        click(113,421);if(motionTest==MotionTest::Idle)return 76;
        pump(850);if(spring.x!=0)return 77;
        pump(1300);if(spring.x!=1||motionTest!=MotionTest::Idle||scroll!=savedScroll)return 78;
        jumpTo(1);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(110);
        slide(408,120,408,590);if(scroll!=scrollLimit||activeScrub)return 54;
        slide(408,550,408,80);if(scroll!=0)return 55;
        slide(188,201,231,201);if(opacity!=70||activeScrub)return 59;
        slide(230,201,286,201);if(opacity!=100)return 60;
        click(308,170);if(options.size()!=17)return 17;
        slide(398,142,398,530);if(firstOption!=8)return 56;
        slide(398,500,398,90);if(firstOption!=0)return 57;
        click(172,272);if(!options.empty()||theme!=3)return 18;
        change(L"skin",6);
        SendMessageW(panel.hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);pump(70);
        if(scroll<45||scroll>99||abs(panel.w-422)>2)return 19;
        jumpTo(3);InvalidateRect(panel.hwnd,nullptr,FALSE);pump(110);
        click(206,211);if(feedback.preview!=6)return 20;
        feedback.show(1,65,false);pump(300);capture(panel.hwnd,L"volume");
        if(!IsWindow(panel.hwnd))return 16;
        pump(1550);click(350,82);pump(480);
        if(page!=2||abs(panel.h-306)>2)return 21;
        selectPage(1);pump(550);click(178,276);
        if(minutes!=10)return 22;
        click(291,195);if(minutes!=11)return 23;
        click(291,234);if(timerSeconds!=1)return 24;
        change(L"minutes",25);change(L"timerSeconds",0);
        selectPage(3);pump(550);int mask=gameMask;
        click(42,345);if(gameMask!=(mask^1))return 25;
        click(42,345);if(gameMask!=mask)return 26;
        change(L"network",0);selectPage(5);pump(550);
        if(panel.hits.size()<10)return 27;
        change(L"network",1);
        change(L"rateUnit",2);if(rate(1500000)!=L"1.5 МБ/с")return 44;
        change(L"rateUnit",3);if(rate(1500000)!=L"1500 КБ/с")return 45;
        change(L"rateUnit",0);
        change(L"icons",0);pump(130);
        if(iconMask!=0||!networkEnabled)return 46;
        capture(panel.hwnd,L"hiddenIcons");change(L"icons",127);
        for(int i=0;i<10;i++){
            change(L"face",i);change(L"indicator",i%9);pump(80);
            if(!panel.target||clockFace!=i||indicator!=i%9)return 29;
        }
        change(L"face",0);change(L"indicator",0);
        pinned=false;pump(700);feedback.show(0,100,false,L"EN");pump(370);
        capture(panel.hwnd,L"layout");
    }
    monitor.request_stop();network.request_stop();media.request_stop();audio.request_stop();
    panel.reset();DestroyWindow(panel.hwnd);
    std::cout<<"UI probe OK\n";
}
