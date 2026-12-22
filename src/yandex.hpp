#pragma once
#include "platform.hpp"
#include <uiautomation.h>

namespace island::v1 {
// Только настольная медиасессия. Имя браузера или название вкладки
// не дают права отправлять команды в другой проигрыватель.
inline bool yandexId(const Str& key){
    return key==L"ru.yandex.desktop.music"||key==L"яндекс музыка.exe"||key==L"yandexmusic.exe";
}
struct YandexWindow {
    HWND main{},renderer{};
    static BOOL CALLBACK child(HWND w,LPARAM value){
        auto& self=*reinterpret_cast<YandexWindow*>(value);
        wchar_t name[80]{};
        GetClassNameW(w,name,80);
        if(wcscmp(name,L"Chrome_RenderWidgetHostHWND"))return TRUE;
        DWORD pid{},owner{};
        GetWindowThreadProcessId(w,&pid);
        GetWindowThreadProcessId(GetParent(w),&owner);
        if(pid!=owner)return TRUE;
        self.renderer=w;
        return FALSE;
    }
    static BOOL CALLBACK top(HWND w,LPARAM value){
        wchar_t name[80]{};
        GetClassNameW(w,name,80);
        if(wcscmp(name,L"Chrome_WidgetWin_1")&&wcscmp(name,L"Chrome_WidgetWin_0"))return TRUE;
        DWORD pid{};
        GetWindowThreadProcessId(w,&pid);
        HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!proc)return TRUE;
        wchar_t path[1024]{};DWORD len=1024;
        BOOL ok=QueryFullProcessImageNameW(proc,0,path,&len);
        CloseHandle(proc);
        if(!ok)return TRUE;
        auto file=wcsrchr(path,L'\\');
        if(!file||(_wcsicmp(file+1,L"Яндекс Музыка.exe")&&_wcsicmp(file+1,L"YandexMusic.exe")))return TRUE;
        auto& self=*reinterpret_cast<YandexWindow*>(value);
        if(IsWindowVisible(w)&&!wcscmp(name,L"Chrome_WidgetWin_1")&&!GetWindow(w,GW_OWNER))self.main=w;
        if(!self.renderer||self.main==w)EnumChildWindows(w,child,value);
        return TRUE;
    }
    YandexWindow(){EnumWindows(top,reinterpret_cast<LPARAM>(this));}
};
// Снимок живёт только в MTA медиапотока. В основной поток передаются
// значения переключателей, без COM-объектов и содержимого библиотеки.
struct YandexPlayer {
    using Element=com_ptr<IUIAutomationElement>;
    Element like,shuffle,repeat,queue;
    bool matched{},opened{};
    static int state(const Element& e){
        com_ptr<IUIAutomationTogglePattern> toggle;
        ToggleState value{};
        if(!e||FAILED(e->GetCurrentPatternAs(UIA_TogglePatternId,__uuidof(IUIAutomationTogglePattern),toggle.put_void()))||
           !toggle||FAILED(toggle->get_CurrentToggleState(&value)))return -1;
        return int(value);
    }
    void read(IUIAutomation* api,HWND renderer,const Str& title){
        if(!renderer||!api||title.empty())return;
        com_ptr<IUIAutomationCondition> all;
        com_ptr<IUIAutomationCacheRequest> cache;
        com_ptr<IUIAutomationElementArray> nodes;
        Element root;
        if(FAILED(api->ElementFromHandle(renderer,root.put()))||!root||
           FAILED(api->CreateTrueCondition(all.put()))||FAILED(api->CreateCacheRequest(cache.put())))return;
        cache->AddProperty(UIA_ControlTypePropertyId);
        cache->AddProperty(UIA_NamePropertyId);
        if(FAILED(root->FindAllBuildCache(TreeScope_Descendants,all.get(),cache.get(),nodes.put()))||!nodes)return;
        int n{};nodes->get_Length(&n);
        bool player=false,modal=false;
        for(int i=0;i<n;++i){
            Element item;CONTROLTYPEID type{};BSTR raw{};
            if(FAILED(nodes->GetElement(i,item.put()))||!item||FAILED(item->get_CachedControlType(&type)))continue;
            if(!player&&type!=UIA_GroupControlTypeId)continue;
            if(player&&type==UIA_ListItemControlTypeId)break;
            if(FAILED(item->get_CachedName(&raw)))continue;
            Str name(raw?raw:L"");SysFreeString(raw);
            if(!player){player=name==L"Плеер";continue;}
            // В открытой очереди есть второй блок управления и отдельные
            // сердечки строк. Граница списка исключает команды этим строкам.
            if(type==UIA_PaneControlTypeId||type==UIA_CustomControlTypeId){modal=true;continue;}
            if(type==UIA_TextControlTypeId&&name==title)matched=true;
            if(type!=UIA_ButtonControlTypeId)continue;
            if(name==L"Очередь воспроизведения"){
                if(queue)opened=true;
                queue=item;
            }
            if(modal&&!opened)continue;
            if(name==L"Нравится")like=item;
            if(name==L"В случайном порядке")shuffle=item;
            if(name==L"Повтор"||name==L"Повтор одного трека"||name==L"Повтор трека")repeat=item;
        }
    }
};
struct YandexBridge {
    com_ptr<IUIAutomation> api;
    YandexPlayer snapshot(const Media& media){
        if(!api){
            if(FAILED(CoCreateInstance(CLSID_CUIAutomation8,nullptr,CLSCTX_INPROC_SERVER,
                __uuidof(IUIAutomation),api.put_void())))return {};
            if(auto settings=api.try_as<IUIAutomation2>()){
                settings->put_ConnectionTimeout(700);
                settings->put_TransactionTimeout(900);
            }
        }
        YandexPlayer view;
        view.read(api.get(),YandexWindow{}.renderer,media.title);
        return view;
    }
    void refresh(Media& media){
        auto view=snapshot(media);
        // Даже замороженное окно сообщает о доступных кнопках. Состояние
        // сердечка принимаем только для совпадающего трека.
        media.yandexReady=bool(view.like);
        media.canShuffle=bool(view.shuffle);
        media.canRepeat=bool(view.repeat);
        if(!view.matched)return;
        media.liked=view.state(view.like)==1;
        if(auto v=view.state(view.shuffle);v>=0)media.shuffle=v==1;
        if(auto v=view.state(view.repeat);v>=0)media.repeat=v==2?1:v?2:0;
    }
    int invoke(const Media& media,int action){
        auto view=snapshot(media);
        YandexWindow window;
        if(!window.main)return -15;
        // Chromium блокирует Invoke у свёрнутого окна. Восстанавливаем его
        // без активации и повторно ищем элементы после смены дерева.
        bool minimized=IsIconic(window.main)!=FALSE;
        if(minimized){
            ShowWindowAsync(window.main,SW_SHOWNOACTIVATE);
            for(int i=0;i<3;++i){
                Sleep(190);
                view=snapshot(media);
                if(!IsIconic(window.main)&&view.matched)break;
            }
        }
        // При смене песни Chromium может оставить старое дерево до
        // первого кадра. Не отправляем команду по устаревшему заголовку.
        if(!view.matched){Sleep(120);view=snapshot(media);}
        auto& target=action==12?view.like:action==10?view.shuffle:action==11?view.repeat:view.queue;
        bool accepted=action==15&&view.matched&&view.opened;
        if(!accepted&&target&&view.matched){
            com_ptr<IUIAutomationInvokePattern> command;
            if(SUCCEEDED(target->GetCurrentPatternAs(UIA_InvokePatternId,__uuidof(IUIAutomationInvokePattern),command.put_void()))&&command)
                accepted=SUCCEEDED(command->Invoke());
        }
        if(accepted&&action==15)SetForegroundWindow(window.main);
        else if(minimized){
            Sleep(160);
            if(GetForegroundWindow()!=window.main)ShowWindowAsync(window.main,SW_SHOWMINNOACTIVE);
        }
        return accepted?17:view.matched&&!target?-16:-15;
    }
};
}
