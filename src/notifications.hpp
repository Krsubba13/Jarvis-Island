#pragma once
#include "platform.hpp"
#include <set>
namespace island::v1 {
namespace management=winrt::Windows::UI::Notifications::Management;
// Разрешение запрашивает UI по явному нажатию. Без identity Listener может
// вернуть отказ или исключение. В обоих случаях не читаем другие хранилища.
inline winrt::fire_and_forget requestAccess(){
    try{
        auto result=co_await management::UserNotificationListener::Current().RequestAccessAsync();
        noticeMode=result==management::UserNotificationListenerAccessStatus::Allowed?1:-1;
        Config{}.set(L"notifications",noticeMode==1?1:0);
    }catch(...){noticeMode=-1;}
}
// Чтение системного режима не требует доступа к содержимому уведомлений.
// -1 означает отсутствие API. В этом случае остаётся локальная тишина.
inline std::atomic<int> windowsQuiet{-1};
inline void readWindowsQuiet() noexcept {
    using namespace winrt::Windows::UI::Notifications;
    int mode=-1;
    try{mode=int(ToastNotificationManager::GetDefault().NotificationMode());}catch(...){}
    if(windowsQuiet.exchange(mode)!=mode)++generation;
}
inline void noticeLoop(std::stop_token stop){
    winrt::init_apartment();
    readWindowsQuiet();
    // Revoker хранит слабую ссылку. Удерживаем менеджер всё время подписки.
    winrt::Windows::UI::Notifications::ToastNotificationManagerForUser manager{nullptr};
    winrt::Windows::UI::Notifications::ToastNotificationManagerForUser::NotificationModeChanged_revoker subscription;
    try{
        manager=winrt::Windows::UI::Notifications::ToastNotificationManager::GetDefault();
        subscription=manager.NotificationModeChanged(
            winrt::auto_revoke,[](auto const&,auto const&){readWindowsQuiet();});
    }catch(...){}
    unsigned poll{};
    std::set<unsigned> known; bool initial=true;
    while(!stop.stop_requested()){
        if(++poll%10==0)readWindowsQuiet();
        if(clearHistory.exchange(false)){std::lock_guard lock(mutex);shared.notices.clear();shared.unread=0;}
        if(noticeMode==1)try{
            using namespace winrt::Windows::UI::Notifications;
            auto listener=management::UserNotificationListener::Current();
            if(listener.GetAccessStatus()!=management::UserNotificationListenerAccessStatus::Allowed){noticeMode=-1;continue;}
            auto list=bounded(listener.GetNotificationsAsync(NotificationKinds::Toast));
            auto blocked=Config{}.read(L"blocked");
            for(auto const& item:list){
                if(!known.insert(item.Id()).second)continue;
                auto binding=item.Notification().Visual().GetBinding(KnownNotificationBindings::ToastGeneric());
                if(!binding)continue;
                Notice n; n.id=item.Id();n.source=item.AppInfo().DisplayInfo().DisplayName();
                if(listed(blocked,n.source))continue;
                n.stamp=formatTime(winrt::clock::to_time_t(item.CreationTime()),L"%H:%M");
                for(auto const& text:binding.GetTextElements()){
                    if(n.title.empty())n.title=text.Text();else n.body+=Str(text.Text())+L" ";
                }
                std::lock_guard lock(mutex);shared.notices.push_front(n);
                if(shared.notices.size()>50)shared.notices.pop_back();
                if(!initial)shared.unread++;
            }
            initial=false;
        }catch(...){noticeMode=-1;log("notification access unavailable");}
        pauseWorker(stop,1500);
    }
    subscription.revoke();manager=nullptr;winrt::uninit_apartment();
}
}
