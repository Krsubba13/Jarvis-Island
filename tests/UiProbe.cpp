// Сборка только по явной опции ISLAND_PROBES. Снимаем собственное окно
// через PrintWindow. Нет чтения экрана, взаимодействия с чужими процессами
// и записи параметров в пользовательский профиль.
#define wWinMain ApplicationEntry
#include "../src/main.cpp"
#undef wWinMain
#include <iostream>
using namespace island::v1;
void capture(HWND owner,Str name){
    RECT r{};GetClientRect(owner,&r);
    auto dc=GetDC(owner);auto cache=CreateCompatibleDC(dc);
    BITMAPINFO info{};auto& hdr=info.bmiHeader;hdr.biSize=sizeof(hdr);
    hdr.biWidth=r.right;hdr.biHeight=-r.bottom;hdr.biPlanes=1;hdr.biBitCount=32;
    void* bits{};auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto old=SelectObject(cache,bitmap);
    if(!PrintWindow(owner,cache,PW_RENDERFULLCONTENT))throw std::runtime_error("capture");
    GdiFlush();
    BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(hdr);
    file.bfSize=file.bfOffBits+r.right*r.bottom*4;
    std::ofstream out(home/(name+L".bmp"),std::ios::binary);
    out.write(reinterpret_cast<char*>(&file),sizeof(file));out.write(reinterpret_cast<char*>(&hdr),sizeof(hdr));
    out.write(static_cast<char*>(bits),r.right*r.bottom*4);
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
    bool listen=argc>1&&std::string_view(argv[1])=="--media";
    cfg.set(L"media",listen?1:0);cfg.set(L"stats",0);cfg.set(L"skin",5);cfg.set(L"netBlock",0);
    cfg.set(L"position",1);cfg.set(L"screen",0);cfg.set(L"follow",0);
    displays();
    winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.put()));
    winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(fonts.put_void())));
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=procedure;cls.lpszClassName=L"JarvisIslandProbe";
    RegisterClassW(&cls);
    auto create=[&]{return CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"Jarvis Island Test",WS_POPUP,0,0,148,34,nullptr,nullptr,cls.hInstance,nullptr);};
    panel.hwnd=create();prefs.hwnd=create();refresh();selectPage(5);arrange();ShowWindow(panel.hwnd,SW_SHOWNOACTIVATE);
    std::jthread monitor(monitorLoop),network(networkLoop),media(mediaLoop),audio(loopback);
    if(listen){
        pump(3300);capture(panel.hwnd,L"session");pinned=true;selectPage(0);pump(700);capture(panel.hwnd,L"player");
        std::cout<<"connected "<<data.media.connected<<" playing "<<data.media.playing<<" pcm "<<data.sound<<" art "<<bool(data.media.art)<<"\n";
        // На главной захват аудио останавливается, проверяем PCM до перехода.
        selectPage(5);pump(550);capture(panel.hwnd,L"dashboard");
    }else{
        pump(3000);capture(panel.hwnd,L"compact");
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
        for(int index:{5,1,2,3,4,6,7,8,9,10}){
            selectPage(index);pump(450);capture(panel.hwnd,L"page"+number(index));
            if(!panel.target||panel.hits.size()<10)return 7;
        }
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
        SetWindowPos(prefs.hwnd,HWND_TOP,200,300,792,640,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        for(section=0;section<16;section++){
            InvalidateRect(prefs.hwnd,nullptr,FALSE);pump(90);
            if(!prefs.target||prefs.hits.size()<17)return 8;
            capture(prefs.hwnd,L"settings"+number(section));
        }
        SendMessageW(prefs.hwnd,WM_CLOSE,0,0);
        if(IsWindowVisible(prefs.hwnd)||!IsWindow(panel.hwnd))return 9;
    }
    monitor.request_stop();network.request_stop();media.request_stop();audio.request_stop();
    panel.reset();prefs.reset();DestroyWindow(prefs.hwnd);DestroyWindow(panel.hwnd);
    std::cout<<"UI probe OK\n";
}
