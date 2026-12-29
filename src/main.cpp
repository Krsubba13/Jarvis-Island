#include "monitor.hpp"
#include "network.hpp"
#include "media.hpp"
#include "notifications.hpp"
#include "settings.hpp"
#include <windowsx.h>
#include <shellscalingapi.h>
namespace island::v1 {
inline bool hovering{},hideFull{},occluded{};
#include "area_capture.hpp"
inline ULONGLONG hoverChanged{};
// У широкой музыкальной капсулы край может уйти из-под неподвижного
// указателя при открытии. Пока курсор не сдвинулся, это не уход мыши.
// Форма HWND при этом остаётся точной: клик вне панели достаётся фону.
struct HoverAnchor {
    POINT last{};
    bool armed{};
    bool update(bool inside,POINT pt,bool retain){
        if(inside){last=pt;armed=true;}
        else if(!retain||std::abs(pt.x-last.x)>2||std::abs(pt.y-last.y)>2)armed=false;
        return inside||armed;
    }
};
inline HoverAnchor hoverAnchor;
inline int refreshRate=60;
inline NOTIFYICONDATAW tray{};
inline void displays(){
    monitors.clear();
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR, HDC, LPRECT rect,LPARAM)->BOOL{
        if(!rect->left&&!rect->top)monitors.insert(monitors.begin(),*rect);
        else monitors.push_back(*rect);return TRUE;
    },0);
    if(monitors.empty())monitors.push_back({0,0,GetSystemMetrics(0),GetSystemMetrics(1)});
    DWORD color=0;BOOL opaque=0;DwmGetColorizationColor(&color,&opaque);systemTint=color&0xffffff;
}
inline void setPass(bool enabled){
    pass=enabled;
    auto style=GetWindowLongPtrW(panel.hwnd,GWL_EXSTYLE);
    auto mask=WS_EX_TRANSPARENT|WS_EX_LAYERED;
    SetWindowLongPtrW(panel.hwnd,GWL_EXSTYLE,pass?style|mask:style&~LONG_PTR(mask));
    if(pass)SetLayeredWindowAttributes(panel.hwnd,0,255,LWA_ALPHA);
    panel.reset();++generation;
}
inline void settings(){
    if(pass)setPass(false);
    hidden=false;foldUntilLeave=false;expanded=true;
    selectPage(11);jumpTo(section);section=1;motionTheme=-1;++generation;
}
// Перетаскивание не активирует окно. При отпускании сохраняем точку
// привязки и относительную высоту, независимую от DPI экрана.
struct DragState {
    bool armed{},moving{};
    POINT start{};RECT origin{};
} drag;
inline void dockAt(POINT pt){
    for(size_t i=0;i<monitors.size();++i){
        auto r=monitors[i];if(!PtInRect(&r,pt))continue;
        int w=r.right-r.left,h=r.bottom-r.top,x=pt.x-r.left,y=pt.y-r.top;
        int edge=MulDiv(30,int(dpi),96);
        int anchor=x<edge?6:x>=w-edge?7:x*3/w+(y<h/2?0:3);
        if(anchor>=6)cfg.set(L"dockHeight",MulDiv(y,1000,h));
        cfg.set(L"screen",int(i));change(L"position",anchor,true);break;
    }
}
inline RECT lastBounds{};
inline void arrange(){
    if(drag.moving)return;
    auto r=monitors[monitorIndex%monitors.size()];
    float t=float(std::clamp(spring.x,0.,1.));
    float factor=dpi/96;
    // HWND и его буфер Direct2D не меняются на каждом кадре. Область
    // окна ограничивает и отрисовку, и ввод, поэтому поля вокруг острова
    // пропускают мышь в приложение под ним.
    const bool side=position>=6;
    int hostW=2*int(std::ceil(301*factor)),hostH=2*int(std::ceil(315*factor));
    int width=int(std::lround(islandSpan(side?16:capsule.x,containerWidth.x,spring.x)*factor));
    int height=int(std::lround(islandSpan(side?76:40,extent.x,spring.x)*factor));
    width=std::clamp(width,2,hostW);height=std::clamp(height,2,hostH);
    int left=0,top=0,x=0,y=0;
    if(side){
        int anchor=r.top+MulDiv(r.bottom-r.top,dockHeight,1000);
        height=(height+1)&~1;
        x=position==6?r.left:r.right-hostW;
        y=std::clamp<int>(anchor-hostH/2,r.top,r.bottom-hostH);
        left=position==6?0:hostW-width;
        top=std::clamp(anchor-y-height/2,0,hostH-height);
    }else{
        // Чётная ширина сохраняет целочисленный центр обеих кромок.
        if(position%3==1)width=(width+1)&~1;
        x=position%3==0?r.left+14:position%3==1?r.left+(r.right-r.left-hostW)/2:r.right-hostW-14;
        y=position<3?r.top+12:r.bottom-hostH-12;
        left=position%3==0?0:position%3==1?(hostW-width)/2:hostW-width;
        top=position<3?0:hostH-height;
    }
    RECT host{x,y,x+hostW,y+hostH},visible{left,top,left+width,top+height};
    bool relocate=!EqualRect(&host,&lastBounds);
    if(relocate){
        SetWindowPos(panel.hwnd,HWND_TOPMOST,x,y,hostW,hostH,SWP_NOACTIVATE|SWP_NOREDRAW|SWP_NOCOPYBITS);
        lastBounds=host;
    }
    // Регион Win32 задаёт область ввода. Даём маске Direct2D запас
    // на полупрозрачные пиксели дуги, иначе GDI срезает их ступеньками.
    int radius=std::max(1,std::min({width,height,int(2*shapeRadius(t)*factor)})-4);
    static int lastRadius{};
    if(relocate||!EqualRect(&visible,&panel.viewport)||radius!=lastRadius){
        HRGN clip=CreateRoundRectRgn(left,top,left+width+1,top+height+1,radius,radius);
        if(clip){
            if(SetWindowRgn(panel.hwnd,clip,FALSE)){panel.viewport=visible;lastRadius=radius;}
            else DeleteObject(clip);
        }
    }
}
// Опрос входа замедлен в покое. Во время движения используется отдельный
// высокоточный таймер, частота выбирается по активному дисплею.
inline int tick(){
    static auto previousTick=std::chrono::steady_clock::now();
    static ULONGLONG sample{},lastDraw{};
    static unsigned seen=0;static time_t clock{};
    auto now=std::chrono::steady_clock::now();auto ms=GetTickCount64();auto seconds=time(nullptr);
    double dt=std::chrono::duration<double>(now-previousTick).count();previousTick=now;
    bool dirty=clock!=seconds || generation!=seen;clock=seconds;seen=generation;
    static int lastMic=-1;
    int mic=micState.load();
    if(mic!=lastMic){dirty=true;lastMic=mic;}
    if(int result=micResult.exchange(-1);result>=0){
        feedback.show(3,0,result!=0,result==2?tr(L"Микрофон недоступен",L"Microphone unavailable"):
            result?tr(L"Микрофон выключен",L"Microphone muted"):tr(L"Микрофон включён",L"Microphone on"));
        dirty=true;
    }
    if(auto result=mediaResult.exchange(0)){
        resultCode=result;resultUntil=ms+2100;dirty=true;
    }
    if(resultUntil&&ms>=resultUntil){resultUntil=0;dirty=true;}
    if(quietUntil&&seconds>=quietUntil)quietFor(0);
    dayLog.update(seconds);
    if(deadline && seconds>=deadline){
        deadline=pausedSeconds=timerSpan=0;saveTimer();timerFinished=true;
        if(summaryEnabled){++dayLog.completed;dayLog.persist();}
        signal();
    }
    if(alarm&&seconds>=alarm){alarm=daily?nextAlarm(seconds,alarmMinute):0;cfg.set(L"alarm",alarm);timerFinished=false;signal();}
    if(ringing && seconds>=popupUntil)stopSignal();
    if(ms-sample>=(visual?30u:250u) || dirty){
        bool playing=data.media.playing;int unread=data.unread;
        {std::lock_guard lock(mutex);data=shared;}
        if(gameView!=data.system.game || (gameView&&profile!=data.system.app)){
            gameView=data.system.game;profile=gameView?data.system.app:L"";refresh();if(page!=11)selectPage(gameView?3:mediaEnabled&&autoMusic&&data.media.playing?0:5);dirty=true;
        }
        if(int state=endpointState.load();state>=0){data.media.volume=state&127;data.media.muted=state>=128;}
        if(data.media.playing && !playing)dirty=true;
        if(page!=11 && !ringing && !silenced() && !(gameView&&quietGame) && data.unread>unread){
            selectPage(4);popupUntil=seconds+timeout;noticeIndex=0;
        }else if(page!=11&&page!=15&&!playing&&data.media.playing&&mediaEnabled&&autoMusic&&!gameView&&!ringing)selectPage(0);
        sample=ms;
    }
    static time_t lastBreak{};
    if(!gameView||!breakIndex)lastBreak=0;
    else if(seconds-std::max(data.system.start,lastBreak)>=(breakIndex+1)*1800){
        lastBreak=seconds;
        if(!silenced()){feedback.show(0,100,false,tr(L"Отдых",L"Break"));MessageBeep(MB_OK);}
    }
    // Состояние микшера может меняться десятки раз за секунду.
    // Данные монитора перечитываем только при смене дисплея или конфигурации.
    static ULONGLONG sampledDisplay{};
    static int oldScale=-1,oldMonitor=-1;
    if(dirty){
        auto r=monitors[monitorIndex%monitors.size()];
        HMONITOR display=MonitorFromRect(&r,2);UINT dx=96,dy=96;
        if(ms-sampledDisplay>=1000||oldScale!=scale||oldMonitor!=monitorIndex){
        sampledDisplay=ms;oldScale=scale;oldMonitor=monitorIndex;
        GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dx,&dy);
        UINT rawX=0,rawY=0;
        panelRawDpi=SUCCEEDED(GetDpiForMonitor(display,MDT_RAW_DPI,&rawX,&rawY))?rawX:0;
        dpi=std::min({dx*scale/100.f,(r.right-r.left-30)*96.f/602,(r.bottom-r.top-30)*96.f/650});
        MONITORINFOEXW info{};info.cbSize=sizeof(info);GetMonitorInfoW(display,&info);
        // Если MDT_RAW_DPI недоступен, получаем ширину именно этого экрана
        // в миллиметрах и пикселях. Коэффициент масштабирования Windows
        // не влияет на физическую длину добавленных полей.
        if(!panelRawDpi && info.szDevice[0]){
            if(auto dc=CreateDCW(L"DISPLAY",info.szDevice,nullptr,nullptr)){
                int mm=GetDeviceCaps(dc,HORZSIZE),pixels=GetDeviceCaps(dc,DESKTOPHORZRES);
                DeleteDC(dc);
                if(mm>0 && pixels>0)panelRawDpi=UINT(std::lround(25.4*pixels/mm));
            }
        }
        DEVMODEW dm{};dm.dmSize=sizeof(dm);
        if(EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&dm))refreshRate=std::clamp(int(dm.dmDisplayFrequency),60,360);
        }
        hideFull=cfg.get(L"hideFull",1)&&data.system.full&&(!gameView||cfg.get(L"hideGame",0))&&MonitorFromWindow(GetForegroundWindow(),2)==display;
    }
    bool invisible=hidden||hideFull;
    if(areaCapture.window){visual=0;return 100;}
    if(occluded!=invisible){occluded=invisible;ShowWindow(panel.hwnd,invisible?SW_HIDE:SW_SHOWNOACTIVATE);dirty=true;}
    if(invisible){hoverAnchor={};bridge.active(false);visual=0;return 160;}
    POINT cursor{};GetCursorPos(&cursor);
    bool over=hoverAnchor.update(!pass&&WindowFromPoint(cursor)==panel.hwnd,cursor,
        expanded&&!pass&&!foldUntilLeave&&!drag.moving);
    if(over!=hovering){hovering=over;hoverChanged=ms;if(!over){panel.mx=panel.my=-1;dirty=true;}}
    if(!over)foldUntilLeave=false;
    if(foldUntilLeave)expanded=false;
    else if(!drag.armed&&(over?hoverOpen:hoverClose)&&ms-hoverChanged>=ULONGLONG(over?delayIn:delayOut))expanded=over;
    bool open=activeScrub||volumeBar.dragging||page==11||expanded||pinned||popupUntil>seconds;
    if(page!=11||ringing)motionTest=MotionTest::Idle;
    if(motionTest==MotionTest::Waiting&&ms>=motionDue)motionTest=MotionTest::Closing;
    if(motionTest==MotionTest::Closing&&spring.x==0){
        motionTest=MotionTest::Resting;motionDue=ms+350+delayIn;
    }
    if(motionTest==MotionTest::Resting&&ms>=motionDue)motionTest=MotionTest::Opening;
    if(motionTest==MotionTest::Opening&&spring.x==1)motionTest=MotionTest::Idle;
    if(motionTest==MotionTest::Closing||motionTest==MotionTest::Resting)open=false;
    // Обмен нужен лишь при видимой панели дисплея или секции устройств.
    bool showDevices=false;
    if(open && page==11 && options.empty()){
        float top=106-scroll;
        for(int id:sectionOrder){
            if(id==10){showDevices=top<panel.h && top+sectionSize(id)>106;break;}
            top+=sectionSize(id);
        }
    }
    bridge.active(open && (page==7 || showDevices));
    auto oldX=spring.x;auto oldFade=fade.x;
    // Время ожидания в покое не должно превращаться в первый шаг
    // анимации на 50 мс. При смене цели начинаем с одного кадра.
    static bool previousGoal=false;
    double frame=previousGoal==open?dt:std::min(dt,1./refreshRate);
    previousGoal=open;
    bool moving=spring.approach(open,frame,(open?openSpeed:closeSpeed)/100.);
    moving|=containerWidth.approach(openWidth,dt,1.15);
    moving|=activity.update(dt);
    if(volumeBar.dragging&&(page!=5||!mediaEnabled||!data.media.connected||data.media.volume<0))ReleaseCapture();
    moving|=volumeBar.update(ms,dt,open&&spring.x>.94&&page==5&&mediaEnabled&&data.media.connected&&data.media.volume>=0,panel.mx,panel.my);
    moving|=feedback.update(ms,dt);
    // Ширина строки музыки уже рассчитана из musicWidth. Убираем поля
    // часов синхронно с появлением первого блока, включая уведомления.
    double widgetVisibility=0;
    for(auto& block:activity.animation)widgetVisibility=std::max(widgetVisibility,block.x);
    double compact=std::lerp(closedSpan(activity.total,dpi/96,panelRawDpi),
                             double(activity.total),std::clamp(widgetVisibility,0.,1.));
    moving|=capsule.approach(ms<feedback.until?242:compact,dt,1.1);
    if(page==11 && !activeScrub){
        if(options.empty()){
            moving|=settingsMotion.advance(dt,refreshRate);
            scroll=float(settingsMotion.position.x);
        }else moving|=optionMotion.advance(dt,refreshRate);
    }
    moving|=extent.approach(pageHeight(),dt,speed/100.);
    if(data.media.playing&&data.media.updated&&ms>data.media.updated){
        data.media.position+=(ms-data.media.updated)*data.media.rate/1000.;
        data.media.updated=ms;
    }
    moving=fade.step(1,dt,1.35)||moving;
    visual=mediaEnabled&&data.media.playing&&((open&&page==5)||(!open&&musicBlock&&!lite))?mode:0;
    if(panel.animating||dirty||moving||oldX!=spring.x||oldFade!=fade.x||(visual&&ms-lastDraw>=32)||ms-lastDraw>1000){
        arrange();InvalidateRect(panel.hwnd,nullptr,FALSE);UpdateWindow(panel.hwnd);lastDraw=ms;
    }
    return (moving||panel.animating)?(lite?25:std::max(2,1000/refreshRate)):visual?33:50;
}
inline bool restartRequested{};
inline UINT explorerReady=RegisterWindowMessageW(L"TaskbarCreated");
inline void trayCommand(int id){
    switch(id){
    case 101:hidden=false;setPass(false);pinned=true;selectPage(5);break;
    case 102:hidden=!hidden;break;
    case 103:settings();break;
    case 104:change(L"gaming",!games);break;
    case 105:case 106:restartRequested=id==105;log(restartRequested?"tray restart":"tray exit");PostQuitMessage(0);break;
    }
}
// Системное контекстное меню получает фокус только по явному вызову из трея.
// Закрытие окна настроек никогда не передаёт команду выхода приложению.
inline void trayMenu(){
    auto menu=CreatePopupMenu();if(!menu)return;
    AppendMenuW(menu,MF_STRING,101,tr(L"Открыть остров",L"Open island").c_str());
    AppendMenuW(menu,MF_STRING,102,(hidden?tr(L"Показать",L"Show"):tr(L"Скрыть",L"Hide")).c_str());
    AppendMenuW(menu,MF_STRING,103,tr(L"Настройки",L"Settings").c_str());
    AppendMenuW(menu,MF_STRING|(games?MF_CHECKED:0),104,tr(L"Игровой режим",L"Game mode").c_str());
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,105,tr(L"Перезапустить",L"Restart").c_str());
    AppendMenuW(menu,MF_STRING,106,tr(L"Выход",L"Exit").c_str());
    POINT pt{};GetCursorPos(&pt);SetForegroundWindow(panel.hwnd);
    auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,0,panel.hwnd,nullptr);
    DestroyMenu(menu);PostMessageW(panel.hwnd,WM_NULL,0,0);trayCommand(command);
}
LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM key,LPARAM param){
    bool main=w==panel.hwnd;auto& c=panel;
    if(main&&msg==explorerReady){Shell_NotifyIconW(NIM_ADD,&tray);return 0;}
    switch(msg){
    case WM_MOUSEWHEEL:
        if(activeScrub||volumeBar.dragging)return 0;
        if(page==15){
            listOffset=std::clamp(listOffset+(GET_WHEEL_DELTA_WPARAM(key)>0?-1:1),0,listLimit);
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(page==11){
            const double delta=-GET_WHEEL_DELTA_WPARAM(key)/double(WHEEL_DELTA);
            if(!options.empty()){
                optionMotion.shift(delta*88.,44.*std::max(0,int(options.size())-9));
                firstOption=int(std::lround(optionMotion.goal/44));
            }else settingsMotion.shift(delta*98.4,scrollLimit);
            return 0;
        }
        if(main && (page==0||page==5) && spring.x>.9 && mediaEnabled){
            transport(GET_WHEEL_DELTA_WPARAM(key)>0?6:5);return 0;
        }
        break;
    case WM_MOUSEACTIVATE:if(main)return MA_NOACTIVATE;break;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};BeginPaint(w,&ps);
        if(c.hwnd==w)try{if(main)drawPanel();}catch(...){log("paint failure");c.reset();}
        EndPaint(w,&ps);return 0;}
    case WM_CAPTURECHANGED:
        activeScrub={};previewKey.clear();InvalidateRect(w,nullptr,FALSE);
        if(main&&drag.armed){drag={};lastBounds={};++generation;}
        volumeBar.dragging=false;c.pressed=false;return 0;
    case WM_MOUSELEAVE:c.mx=c.my=-1;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
        TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT),TME_LEAVE,w,0};TrackMouseEvent(&tracking);
        float factor=96/(main?dpi:GetDpiForWindow(w)*1.f);
        if(motionTest!=MotionTest::Idle&&msg==WM_LBUTTONDOWN){motionTest=MotionTest::Idle;return 0;}
        c.mx=contentLayout.localX((GET_X_LPARAM(param)-c.viewport.left)*factor);
        c.my=contentLayout.localY((GET_Y_LPARAM(param)-c.viewport.top)*factor);
        if(main&&msg==WM_LBUTTONDOWN&&page==11){
            // Останавливаем ленту под пальцем до выбора строки или ползунка.
            settingsMotion.reset(scroll);
            optionMotion.reset(optionMotion.position.x);
            firstOption=int(std::lround(optionMotion.position.x/44));
        }
        if(main&&msg==WM_LBUTTONDOWN&&spring.x>.94){
            for(auto it=c.hits.rbegin();it!=c.hits.rend();++it){
                if(!inside(it->rect,c.mx,c.my))continue;
                if(it->scrub){activeScrub=it->scrub;SetCapture(w);}
                break;
            }
        }
        if(activeScrub){
            if(msg==WM_LBUTTONUP){
                auto finish=std::move(activeScrub);
                finish(c.mx,c.my,true);
                activeScrub={};previewKey.clear();ReleaseCapture();
            }else activeScrub(c.mx,c.my,false);
            if(page==11){
                settingsMotion.reset(scroll);
                optionMotion.reset(firstOption*44.);
            }
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(msg==WM_LBUTTONDOWN&&volumeBar.open&&page==5&&spring.x>.94&&volumeBar.onTrack(c.mx,c.my)){
            volumeBar.dragging=true;SetCapture(w);
        }
        if(volumeBar.dragging&&(page!=5||!mediaEnabled)){
            volumeBar={};ReleaseCapture();return 0;
        }
        if(volumeBar.dragging){
            volumeBar.move(c.mx,GetTickCount64());
            if(msg==WM_LBUTTONUP){volumeBar.dragging=false;ReleaseCapture();}
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(msg==WM_LBUTTONDOWN){
            if(!main && c.my<48 && c.mx<719){SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}
            if(main&&(spring.x<.4||c.my<11)){
                drag.armed=true;GetCursorPos(&drag.start);GetWindowRect(w,&drag.origin);
            }
            c.pressed=true;SetCapture(w);
        }
        if(main&&drag.armed){
            POINT pt{};GetCursorPos(&pt);
            auto dx=pt.x-drag.start.x,dy=pt.y-drag.start.y;
            if(abs(dx)>5||abs(dy)>5)drag.moving=true;
            if(msg==WM_LBUTTONUP){
                bool moved=drag.moving;drag={};
                if(moved){
                    c.pressed=false;ReleaseCapture();lastBounds={};dockAt(pt);arrange();return 0;
                }
            }else if(drag.moving){
                SetWindowPos(w,nullptr,drag.origin.left+dx,drag.origin.top+dy,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
                return 0;
            }
        }
        if(msg==WM_LBUTTONUP&&c.pressed){
            ReleaseCapture();c.pressed=false;
            Action action;
            for(auto& hit:c.hits)if(inside(hit.rect,c.mx,c.my))action=hit.action;
            if(action)action();else if(main&&spring.x<.5){
                foldUntilLeave=false;expanded=true;hoverChanged=GetTickCount64();
                if(hoverOpen)pinned=true;
            }
        }
        InvalidateRect(w,nullptr,FALSE);return 0;}
    case WM_RBUTTONUP:if(main)settings();return 0;
    case WM_HOTKEY:
        if(key==1){hidden=!hidden;++generation;}
        if(key==2)setPass(!pass);
        if(key==3)settings();
        if(key==4)pinned=!pinned;
        return 0;
    case WM_KEYDOWN:if(key==VK_ESCAPE&&!main)ShowWindow(w,SW_HIDE);return 0;
    case WM_APP+1:
        if(param==WM_LBUTTONUP)settings();
        if(param==WM_RBUTTONUP||param==WM_CONTEXTMENU)trayMenu();
        return 0;
    case WM_POWERBROADCAST:if(key==PBT_APMRESUMEAUTOMATIC){++generation;++mediaEvents;}return TRUE;
    case WM_DISPLAYCHANGE:case WM_DWMCOLORIZATIONCOLORCHANGED:displays();refresh();return 0;
    case WM_DPICHANGED:
        if(!main){auto r=reinterpret_cast<RECT*>(param);SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
            SetWindowRgn(w,CreateRoundRectRgn(0,0,r->right-r->left+1,r->bottom-r->top+1,48,48),TRUE);}
        ++generation;return 0;
    case WM_CLOSE:if(main)PostQuitMessage(0);else ShowWindow(w,SW_HIDE);return 0;
    }
    return DefWindowProcW(w,msg,key,param);
}
int run(HINSTANCE instance,Str arguments){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    PWSTR local=nullptr;winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local));
    wchar_t module[MAX_PATH]{};GetModuleFileNameW(nullptr,module,MAX_PATH);
    previewMode=fs::path(module).filename()==L"JarvisIsland_Preview.exe";
    home=fs::path(local)/(previewMode?L"JarvisIslandPreview":L"JarvisIsland");CoTaskMemFree(local);
    fs::create_directories(home);cfg.file=home/L"settings.ini";createProfile(cfg.file);cfg.set(L"schema",1);
    if(cfg.read(L"games").empty())cfg.set(L"games",L"FortniteClient-Win64-Shipping.exe;cs2.exe;dota2.exe;GTA5.exe;RocketLeague.exe;MetroExodus.exe");
    if(cfg.read(L"games")==L"FortniteClient-Win64-Shipping.exe;cs2.exe;dota2.exe;GTA5.exe;RocketLeague.exe")
        cfg.set(L"games",cfg.read(L"games")+L";MetroExodus.exe");
    noticeMode=int(cfg.get(L"notifications",0,1));
    displays();
    winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.put()));
    winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(fonts.put_void())));
    WNDCLASSW wc{};wc.hInstance=instance;wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpfnWndProc=procedure;wc.lpszClassName=L"JarvisIsland.v1";
    if(!RegisterClassW(&wc))return 2;
    panel.hwnd=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Jarvis Island",WS_POPUP,0,0,232,44,nullptr,nullptr,instance,nullptr);
    if(!panel.hwnd)return 3;
    refresh();pinned=cfg.get(L"pin")||arguments==L"--home"||arguments==L"--player";
    selectPage(arguments==L"--player"&&mediaEnabled?0:5);arrange();ShowWindow(panel.hwnd,SW_SHOWNOACTIVATE);
    tray.cbSize=sizeof(tray);tray.hWnd=panel.hwnd;tray.uID=1;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=WM_APP+1;tray.hIcon=wc.hIcon;wcscpy_s(tray.szTip,L"Jarvis Island");Shell_NotifyIconW(NIM_ADD,&tray);
    for(int i=0;i<3;i++)if(!RegisterHotKey(panel.hwnd,i+2,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,L"PSU"[i]))log("hotkey unavailable");
    std::jthread display([](std::stop_token stop){bridge.run(stop);});
    std::jthread audioEvents(endpointLoop),network(networkLoop),monitor(monitorLoop),media(mediaLoop),audio(loopback),notices(noticeLoop);
    auto timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
    bool running=true;
    while(running){
        MSG message{};
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
            if(message.message==WM_QUIT){running=false;break;}
            TranslateMessage(&message);DispatchMessageW(&message);
        }
        if(!running)break;
        // Время рисования входит в бюджет кадра. Не добавляем после него
        // ещё один полный период дисплея во время прокрутки.
        auto start=std::chrono::steady_clock::now();
        int delay=tick();
        auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start);
        auto remaining=std::max<long long>(1000,1000LL*delay-elapsed.count());
        LARGE_INTEGER due{};due.QuadPart=-10LL*remaining;
        if(timer)SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE);
        MsgWaitForMultipleObjectsEx(timer?1:0,&timer,delay+2,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
    if(areaCapture.window)areaCapture.finish(false);
    display.request_stop();network.request_stop();monitor.request_stop();media.request_stop();audio.request_stop();notices.request_stop();
    dayLog.persist();
    if(timer)CloseHandle(timer);Shell_NotifyIconW(NIM_DELETE,&tray);stopSignal();
    for(int i=1;i<=4;i++)UnregisterHotKey(panel.hwnd,i);
    media.join();audio.join();display.join();network.join();monitor.join();notices.join();
    panel.reset();panel.styles.clear();fonts=nullptr;factory=nullptr;
    DestroyWindow(panel.hwnd);return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    auto guard=CreateMutexW(nullptr,FALSE,L"Local\\JarvisIsland.v1");
    if(!guard || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    int result=1;
    try{result=island::v1::run(instance,args?args:L"");}catch(...){island::v1::log("startup failure");}
    CloseHandle(guard);
    if(result==0&&island::v1::restartRequested){
        wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);
        STARTUPINFOW start{};start.cb=sizeof(start);PROCESS_INFORMATION process{};
        if(CreateProcessW(file,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&process)){
            CloseHandle(process.hThread);CloseHandle(process.hProcess);
        }else island::v1::log("restart failed");
    }
    return result;
}
