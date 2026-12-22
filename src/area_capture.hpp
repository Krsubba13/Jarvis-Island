#pragma once
// Включается внутри island::v1. Выбор области идёт в физических пикселях
// виртуального рабочего стола, включая мониторы левее основного.
struct AreaCapture {
    HWND window{};
    POINT start{},cursor{};
    bool dragging{};
    RECT selection()const{
        return {std::min(start.x,cursor.x),std::min(start.y,cursor.y),
                std::max(start.x,cursor.x),std::max(start.y,cursor.y)};
    }
    // До отпускания кнопки содержимое экрана не читаем. Буфер обмена
    // меняем только после успешного копирования выбранной области.
    static HBITMAP extract(HDC source,RECT bounds){
        int w=bounds.right-bounds.left,h=bounds.bottom-bounds.top;
        if(!source||w<=0||h<=0)return nullptr;
        HDC memory=CreateCompatibleDC(source);
        if(!memory)return nullptr;
        HBITMAP image=CreateCompatibleBitmap(source,w,h);
        auto old=image?SelectObject(memory,image):nullptr;
        bool copied=old&&BitBlt(memory,0,0,w,h,source,bounds.left,bounds.top,SRCCOPY|CAPTUREBLT);
        if(old)SelectObject(memory,old);
        DeleteDC(memory);
        if(copied)return image;
        if(image)DeleteObject(image);
        return nullptr;
    }
    static bool copyBitmap(HWND owner,HDC source,RECT bounds){
        auto image=extract(source,bounds);
        if(!image)return false;
        if(OpenClipboard(owner)){
            bool sent=EmptyClipboard()&&SetClipboardData(CF_BITMAP,image);
            CloseClipboard();
            if(sent)return true; // Владение HBITMAP перешло к Windows.
        }
        if(image)DeleteObject(image);
        return false;
    }
    void finish(bool accept){
        if(!window)return;
        auto area=selection();
        auto overlay=window;
        MapWindowPoints(overlay,nullptr,reinterpret_cast<POINT*>(&area),2);
        // Сначала сбрасываем состояние. Скрытие и ReleaseCapture могут
        // повторно вызвать оконную процедуру.
        window=nullptr;dragging=false;
        if(GetCapture()==overlay)ReleaseCapture();
        DestroyWindow(overlay);
        if(accept&&area.right>area.left&&area.bottom>area.top){
            DwmFlush();
            HDC screen=GetDC(nullptr);
            bool ok=copyBitmap(panel.hwnd,screen,area);
            if(screen)ReleaseDC(nullptr,screen);
            feedback.show(4,0,!ok,ok?tr(L"Снимок скопирован",L"Copied to clipboard"):
                tr(L"Не удалось скопировать",L"Could not copy"));
        }
        foldUntilLeave=true;expanded=false;
        if(!hidden&&!hideFull)ShowWindow(panel.hwnd,SW_SHOWNOACTIVATE);
        ++generation;
    }
    void paint(HWND w){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        FillRect(dc,&ps.rcPaint,GetSysColorBrush(COLOR_3DDKSHADOW));
        if(dragging){
            RECT box=selection();
            FillRect(dc,&box,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            FrameRect(dc,&box,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        }
        EndPaint(w,&ps);
    }
};
inline AreaCapture areaCapture;
inline LRESULT CALLBACK areaProcedure(HWND w,UINT msg,WPARAM key,LPARAM coords){
    auto& area=areaCapture;
    if(area.window!=w)return DefWindowProcW(w,msg,key,coords);
    POINT p{GET_X_LPARAM(coords),GET_Y_LPARAM(coords)};
    switch(msg){
    case WM_PAINT:area.paint(w);return 0;
    case WM_LBUTTONDOWN:
        area.start=area.cursor=p;area.dragging=true;SetCapture(w);return 0;
    case WM_MOUSEMOVE:
        if(area.dragging){area.cursor=p;InvalidateRect(w,nullptr,FALSE);}
        return 0;
    case WM_LBUTTONUP:
        if(area.dragging){area.cursor=p;area.finish(true);}
        return 0;
    case WM_KEYDOWN:if(key==VK_ESCAPE)area.finish(false);return 0;
    case WM_ACTIVATE:if(LOWORD(key)==WA_INACTIVE)area.finish(false);return 0;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:case WM_RBUTTONDOWN:
    case WM_CLOSE:case WM_DISPLAYCHANGE:area.finish(false);return 0;
    }
    return DefWindowProcW(w,msg,key,coords);
}
inline void startAreaCapture(){
    if(areaCapture.window)return;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=areaProcedure;
    cls.lpszClassName=L"JarvisIsland.Area";cls.hCursor=LoadCursorW(nullptr,IDC_CROSS);
    RegisterClassW(&cls);
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TOOLWINDOW,cls.lpszClassName,
        L"Jarvis Island",WS_POPUP,GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_YVIRTUALSCREEN),
        GetSystemMetrics(SM_CXVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN),nullptr,nullptr,cls.hInstance,nullptr);
    if(!w||!SetLayeredWindowAttributes(w,RGB(0,0,0),110,LWA_ALPHA|LWA_COLORKEY)){
        if(w)DestroyWindow(w);
        feedback.show(4,0,true,tr(L"Снимок недоступен",L"Capture unavailable"));return;
    }
    areaCapture.window=w;
    ShowWindow(panel.hwnd,SW_HIDE);
    ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(w);
    InvalidateRect(w,nullptr,FALSE);
}
