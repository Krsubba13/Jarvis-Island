#pragma once
#include <future>
#include "glass.hpp"
#include "bridge.hpp"
namespace island::v1 {
inline Config cfg;
inline Canvas panel;
inline Snapshot data;
inline bool previewMode{},english{},pinned{},hidden{},pass{},expanded{},lite{},gameView{},dnd{},quietGame{},clock12{},daily{},autoMusic{},blur{},ringing{};

inline int iconMask=127;
inline int dockHeight=500;
inline int page{},section=1,position{},monitorIndex{},theme{},opacity{},shine{},rounding{},speed{},delayIn{},delayOut{},mode{},minutes{},alarmMinute{},sound{},timeout{},scale{},hotkey{},metrics{},noticeIndex{},monthOffset{},saturation{};
inline unsigned tint{},systemTint{};
inline time_t deadline{},alarm{},popupUntil{},watchStart{},watchSaved{};
inline Spring spring,fade,containerWidth{422};
inline IslandLayout contentLayout;
inline int compactWidth=82,musicWidth=274,openWidth=422;
inline int openSpeed=100,closeSpeed=100;
inline bool hoverOpen=true,hoverClose=true;
// При проверке остаёмся на текущем месте в ленте настроек.
enum class MotionTest {Idle,Waiting,Closing,Resting,Opening};
inline MotionTest motionTest{};
inline ULONGLONG motionDue{};
inline Str profile;
inline std::vector<RECT> monitors;
inline float dpi=96;
inline unsigned panelRawDpi=0; // Горизонтальная плотность текущего дисплея.
inline Str tr(const wchar_t* ru,const wchar_t* en){return english?en:ru;}
inline Str metric(int value,Str unit=L"%"){return value<0?L"—":number(value)+unit;}
inline Str decimal(double value){
    if(value<0)return L"—";
    wchar_t result[48]{};swprintf_s(result,L"%.1f",value);return result;
}
inline Str fps(double value){return value>0?decimal(value):L"—";}
inline int previousPage=5;
inline std::vector<Str> options;
inline int firstOption{},currentOption{};
inline ScrollMotion settingsMotion,optionMotion;
inline std::function<void(int)> chooseOption;
inline void picker(std::vector<Str> entries,int current,std::function<void(int)> select){
    options=std::move(entries);currentOption=current;chooseOption=select;
    firstOption=std::max(0,std::min(int(options.size())-9,current-3));
    optionMotion.reset(firstOption*44.);
}
inline float scroll{},scrollLimit{};
inline void selectPage(int index){
    if(index==0)index=5;
    if(page==index)return;
    if(index==11)previousPage=page;
    if(listingSessions.exchange(index==15)!=(index==15))++mediaEvents;
    options.clear();page=index;fade={};scroll=0;settingsMotion.reset(0);++generation;
}
inline void settings();
inline void refresh();
inline void arrange();
inline void setPass(bool enabled);
inline void change(Str key,long long value,bool local=false){
    cfg.set(key,value,local&&!profile.empty()?profile:L"Island"); refresh();
}
inline void schedule(){
    alarm=nextAlarm(time(nullptr),alarmMinute);cfg.set(L"alarm",alarm);
}
inline void stopSignal(){PlaySoundW(nullptr,nullptr,0);ringing=false;popupUntil=0;}
inline void signal(){
    ringing=true;popupUntil=time(nullptr)+30;selectPage(1);
    PlaySoundW(sound==0?L"SystemExclamation":sound==1?L"SystemAsterisk":L"SystemHand",nullptr,SND_ALIAS|SND_ASYNC|SND_LOOP);
}
// Амплитуды берём только из последнего полученного буфера. При отсутствии
// устройства или пакетов не подменяем спектр декоративными значениями.
inline void drawAudio(Canvas& c,float x,float y,float width,float height,int count){
    if(!data.sound || !visual)return;
    float dx=width/count;
    for(int i=0;i<count;i++){
        int k=i*64/count;
        float value=data.bars[k];
        if(visual==1){
            // Один столбец покрывает целую полосу. Низкие частоты разделяем
            // подробнее, верхние объединяем, чтобы не терять узкие пики.
            int first=i*i*64/(count*count);
            int end=std::max(first+1,(i+1)*(i+1)*64/(count*count));
            value=*std::max_element(data.spectrum.begin()+first,data.spectrum.begin()+end);
        }
        if(visual==2 && i>0)c.line(x+(i-1)*dx,y-data.wave[(i-1)*64/count]*height,x+i*dx,y-data.wave[k]*height,c.accent,1.6f);
        else if(visual!=2 && value>.0001f){
            float bar=std::min(1.f,sqrtf(value)*(visual==1?3.3f:1.6f))*height;
            c.box(x+i*dx,y-bar/2,dx*.62f,bar,dx*.3f,c.accent,.94f);
        }
    }
}
#include "routines.hpp"
#include "signals.hpp"
#include "activity.hpp"
#include "dashboard.hpp"
#include "photo.hpp"
#include "appearance.hpp"
#include "telemetry_view.hpp"
inline void drawSystem(Canvas& c,bool game){
    auto& s=data.system;
    if(game){
        if(!monitoring && metrics==2)c.text(tr(L"Мониторинг отключён",L"Monitoring disabled"),23,130,410,40,17,c.muted);
        c.text(s.game?s.app:tr(L"Игра не обнаружена",L"No game detected"),23,65,325,35,20,c.ink,1);
        c.text(s.game?duration(time(nullptr)-s.start):L"",350,65,105,35,15,c.accent);
    }
    if(!game&&!detailed){
        c.text(tr(L"Система",L"System"),21,61,240,40,20,c.ink,1);
        pill(c,tr(L"Подробнее",L"More"),324,65,123,33,[]{detailed=true;});
        for(int i=0;i<6;i++){
            int id=std::array{5,4,6,3,2,7}[i];
            float x=20+i%3*146.f,y=112+i/3*70.f;
            c.box(x,y,137,62,15,c.ink,.065f);
            c.text(statName(id),x+14,y+3,115,23,13,c.muted,1);
            c.text(statValue(id),x+14,y+22,117,36,22,c.ink,1);
        }
    }else{
    std::vector<std::pair<Str,Str>> cells;
    if(game&&metrics!=2)cells={{L"FPS",fps(s.current)},{L"AVG",fps(s.average)},{L"1% LOW",fps(s.low)},{L"0.1% LOW",fps(s.tail)},
        {L"MIN",fps(s.minimum)},{L"MAX",fps(s.maximum)},{L"FRAME",s.graph.empty()?L"—":decimal(s.graph.back())+L" ms"}};
    if(!game||(monitoring&&metrics!=1)){
        cells.insert(cells.end(),{{L"CPU",metric(s.cpu)},{L"GPU",metric(s.gpu)},{L"RAM",metric(s.ram)},{L"VRAM MiB",metric(s.vram,L"")},{L"CPU MHz",metric(s.mhz,L"")}});
    }
    if(!game || (monitoring&&metrics==2))cells.insert(cells.end(),{{L"GPU °C",metric(s.edge,L"°")},{L"HOT SPOT",metric(s.hot,L"°")},{L"GPU MHz",metric(s.clock,L"")},{L"GPU W",metric(s.watts,L"")},{L"FAN RPM",metric(s.fan,L"")}});
    if(!game)cells.insert(cells.end(),{{L"DISK",metric(s.disk)},{L"R  MiB/s",decimal(s.read)},{L"W  MiB/s",decimal(s.write)},{L"CPU °C",metric(s.cpuHeat,L"°")},{L"CPU W",metric(s.cpuPower,L"")}});
    if(!game&&networkEnabled)cells.emplace_back(L"NET  MiB/s",data.network.name.empty()?L"—":decimal((data.network.up+data.network.down)/1048576.));
    if(!game&&s.battery>=0)c.text(tr(L"Заряд ",L"Battery ")+metric(s.battery),23,253,84,24,12,c.muted,1);
    int i=0;
    for(auto& [label,value]:cells){
        float x=21+(i%4)*109.f,y=(game?107:64)+(i/4)*(game?51.f:45.f);++i;
        c.box(x,y,102,game?46.f:41.f,12,c.ink,.064f);
        c.text(label,x+10,y+3,88,17,10,c.muted,1);
        bool thermal=label==L"CPU °C"||label==L"GPU °C"||label==L"HOT SPOT";
        c.text(value,x+10,y+18,90,25,16,thermal&&value!=L"—"?(_wtoi(value.c_str())>85?0xff815b:c.accent):c.ink,1);
    }
    }
    bool frame=game && metrics!=2;
    int count=int(frame?s.graph.size():s.history.size());
    if(!game){c.text(L"CPU   %",24,275,78,23,11,c.accent,1);}
    if(game)c.text(frame?(s.etw?L"DXGI   ms":L"FRAME   ms"):L"CPU   %",23,game?269.f:265.f,95,28,12,c.accent,1);
    float dx=330.f/std::max(1,count-1);
    for(int j=1;j<count;j++){
        auto point=[&](int k){return (game?303.f:308.f)-float(std::clamp(frame?s.graph[k]/40.:s.history[k]/100.,0.,1.))*(game?39:54);};
        if(!frame&&(s.history[j]<0||s.history[j-1]<0))continue;
        c.line(114+(j-1)*dx,point(j-1),114+j*dx,point(j),c.accent,2);
    }
    if(frame&&!count)c.text(tr(L"Ожидание ETW / PresentMon",L"Waiting for ETW / PresentMon"),121,269,310,28,13,c.muted);
}
inline void drawNotices(Canvas& c){
    int n=int(data.notices.size());noticeIndex=std::min(noticeIndex,std::max(0,n-1));
    c.text(tr(L"Уведомления",L"Notifications"),22,68,257,38,23,c.ink,1);
    c.button(tr(L"Очистить",L"Clear"),346,69,105,34,[]{clearHistory=true;});
    if(n){
        auto& item=data.notices[noticeIndex];
        c.text(item.source+L"   ·   "+item.stamp,25,118,419,25,14,c.accent);
        c.text(item.title,25,150,421,31,18,c.ink,1);
        c.text(item.body,25,186,421,28,15,c.muted);
        c.button(L"‹",23,240,40,36,[]{noticeIndex=std::max(0,noticeIndex-1);});
        c.text(number(noticeIndex+1)+L" / "+number(n),71,240,85,36,14,c.ink,1,true);
        c.button(L"›",163,240,40,36,[]{noticeIndex++;});
        c.button(tr(L"Скрыть источник",L"Block source"),247,240,202,36,[source=item.source]{cfg.set(L"blocked",cfg.read(L"blocked")+L";"+source);});
    }else c.text(noticeMode==1?tr(L"Нет новых уведомлений",L"No new notifications"):tr(L"Нет доступа к уведомлениям",L"Notification access unavailable"),24,123,414,60,17,c.muted);
}
inline float shapeRadius(float progress){return 20+(rounding-20)*progress;}
inline void startAreaCapture();
// Короткие действия главной страницы. Звуковая кнопка управляет
// только входом, не затрагивая громкость проигрывателя.
inline void quickActions(Canvas& c){
    int state=micState.load();
    bool muted=state>=0&&(state&1);
    unsigned ink=state<0?c.muted:muted?0xff6484:c.accent;
    c.hit(275,16,29,29,toggleMicrophone);
    float hover=c.animate(275,16,inside(c.hits.back().rect,c.mx,c.my));
    c.box(275,16,29,29,14.5f,ink,.12f+.12f*hover);
    c.text(L"\xE720",275,16,29,29,15,ink,2,true);
    if(muted)c.line(283,24,296,37,ink,1.9f);
    if(state<0)c.text(L"?",294,29,10,14,10,c.ink,1,true);
    c.hit(307,16,29,29,startAreaCapture);
    float highlight=c.animate(307,16,inside(c.hits.back().rect,c.mx,c.my));
    c.box(307,16,29,29,14.5f,c.ink,.07f+.12f*highlight);
    areaIcon(c,321.5f,30.5f,c.ink,6.5f+highlight*.75f);
}
inline void toolView(Canvas& c){
    Str names[]={tr(L"Итоги дня",L"Daily summary"),tr(L"Календарь",L"Calendar"),tr(L"Устройства",L"Devices"),
        tr(L"Сеть",L"Network"),tr(L"Оформление",L"Appearance"),tr(L"Снимок области",L"Screen snip")};
    for(int i=0;i<6;i++){
        float x=22+i%2*217.f,y=71+i/2*77.f;
        c.hit(x,y,211,70,[i]{
            if(i==0)selectPage(9);
            if(i==1)selectPage(6);
            if(i==2)selectPage(7);
            if(i==3||i==4){section=i==3?15:1;settings();}
            if(i==5){
                foldUntilLeave=true;expanded=false;pinned=false;
                ShellExecuteW(nullptr,L"open",L"ms-screenclip:",nullptr,nullptr,SW_SHOW);
            }
        });
        float amount=c.animate(x,y,inside(c.hits.back().rect,c.mx,c.my));
        c.box(x,y,211,70,18,c.ink,.065f+.08f*amount);
        c.text(Str(1,L"\xE9D2\xE787\xE7F8\xE839\xE790\xE722"[i]),x+10,y,40,70,21,c.accent,2,true);
        c.text(names[i],x+58,y,146,70,14,c.ink,1);
    }
}
inline void drawPanel(){
    auto& c=panel;c.begin(dpi);
    float t=std::clamp(float(spring.x),0.f,1.f);
    c.radius=std::min({c.w/2,c.h/2,shapeRadius(t)});
    c.beginShape();c.lite=lite;c.glow=shine/100.f;
    auto color=data.media.art&&page==5?data.media.art->color:tint;
    c.glass(theme,blend(0x89939b,color,saturation/100.f),opacity/100.f,blur,t<.12f);
    drawPhoto(c);
    if(textColor&&page!=11&&page!=12)c.ink=swatches[textColor];
    contentLayout={};
    if(t<.36f){
        c.alpha=1-t/.36f;
        c.target->SetTransform(Matrix3x2F::Translation((c.w-activity.total)/2,(c.h-34)/2)*c.origin);
        if(position<6){c.alpha*=1-float(feedback.visibility.x);compactView(c);}
        c.target->SetTransform(c.origin);
        if(position>=6)c.box(c.w/2-2,c.h/2-18,4,36,2,data.media.playing?c.accent:c.ink);
    }else{
        contentLayout=IslandLayout::fit(float(containerWidth.x),c.h);
        contentLayout.left+=(c.w-float(containerWidth.x))*.5f;
        c.target->SetTransform(Matrix3x2F::Scale(contentLayout.zoom,contentLayout.zoom)*
            Matrix3x2F::Translation(contentLayout.left,contentLayout.top)*c.origin);
        c.alpha=std::clamp((t-.36f)*1.6f,0.f,1.f);
        constexpr int pages[]={5,1,4,2,13,7,3,12,11};
        Str labels[]={tr(L"Главная",L"Home"),tr(L"Таймер",L"Timer"),tr(L"События",L"Alerts"),tr(L"Система",L"System"),tr(L"Сеть",L"Network"),tr(L"Экран",L"Display"),tr(L"Игра",L"Game"),tr(L"Дизайн",L"Design"),tr(L"Настройки",L"Settings")};
        float x=17;
        int selected=page==15?5:page==14?3:page==6?1:page==8?4:page==9||page==10?5:page;
        // Главная и настройки всегда доступны для восстановления значков.
        auto visible=[](int i){return i==0||i==8||((iconMask&(1<<(i-1)))&&(i!=4||networkEnabled));};
        int count=0;for(int i=0;i<9;i++)if(visible(i))++count;
        float activeWidth=page==5?80.f:98.f;
        float step=std::min(36.f,(page==5?168.f:218.f)/(count-1));
        bool selectedVisible=false;
        for(int i=0;i<9;i++)if(visible(i)&&pages[i]==selected)selectedVisible=true;
        c.box(14,13,6+(selectedVisible?activeWidth+step*(count-1):step*count),35,18,c.ink,.078f);
        for(int i=0;i<9;i++){
            int index=pages[i];if(!visible(i))continue;
            bool active=index==selected;
            float w=active?activeWidth:step;
            c.hit(x,16,w,29,[index]{
                if(index==11){section=1;settings();return;}
                if(index==2&&!monitoring){section=7;settings();return;}
                if(index==2)detailed=false;
                selectPage(index);
            });
            bool over=inside(c.hits.back().rect,c.mx,c.my);
            if(active)c.flare(x+w/2,30,64,23,c.ink,.24f);
            c.box(x,16,w,29,15,c.ink,active?1.f:c.animate(x,16,over)*.13f);
            c.text(Str(1,L"\xE80F\xE823\xEA8F\xE9D9\xE701\xE7F4\xE7FC\xE790\xE713"[i]),x,16,active?30.f:w,29,14,active?c.base:c.ink,2,true);
            if(active)c.text(labels[i],x+25,15,w-27,30,12,c.base,1,true);
            x+=w;
        }
        if(page==5)quickActions(c);
        pill(c,L"\xE718",page==5?374.f:340.f,16,29,29,[]{pinned=!pinned;},pinned,14);
        if(page!=5)pill(c,L"\xE921",374,16,29,29,[]{pinned=expanded=false;foldUntilLeave=true;popupUntil=0;if(page==11)selectPage(previousPage);},false,13);
        float appear=std::clamp(float(fade.x),0.f,1.f);c.alpha*=appear;
        if(page==15)playlist(c);
        if(page==11)drawSettings(c);
        if(page==12)design(c);
        if(page==13)networkScreen(c);
        if(page==3)gameScreen(c);
        if(page==5)region(c,1,0,6*(1-appear),[&]{homeView(c);});
        if(page==5||page==9||page==10)pill(c,L"\xE712",193,61,24,23,[]{selectPage(page==10?5:10);},false,12);
        region(c,.894f,0,6*(1-appear),[&]{
        if(page==1)timeView(c);
        if(page==8)focusView(c);
        if(page==9)summaryView(c);
        if(page==10)toolView(c);
        if(page==2||page==14)drawSystem(c,page==14);
        if(page==2&&detailed)pill(c,tr(L"Свернуть",L"Less"),360,306,86,26,[]{detailed=false;});
        if(page==4){
            drawNotices(c);
            pill(c,tr(L"Не беспокоить",L"Do not disturb"),173,70,155,32,[]{selectPage(8);},silenced());
        }
        if(page==6)calendarView(c);
        if(page==7){
            std::vector<Device> devices;
            {std::lock_guard lock(bridge.guard);devices=bridge.devices;}

            if(devices.empty()){
                c.text(L"Jarvis Display Control",24,87,424,40,23,c.ink,1,true);
                c.text(tr(L"Нет подключения к JDC/1",L"JDC/1 disconnected"),24,134,424,32,15,c.muted,0,true);
                pill(c,tr(L"Повторить",L"Retry"),47,210,178,46,[]{bridge.send(L"LIST");},true);
                pill(c,tr(L"Параметры",L"Settings"),240,210,185,46,[]{section=10;settings();});
            }else{
                auto current=bridge.index(devices);
                auto d=devices[current];
                c.text(d.name,24,71,249,37,21,c.ink,1);
                c.button(number(current+1)+L" / "+number(devices.size())+L"   ›",345,72,100,34,[]{bridge.next();});
                c.text(d.online?tr(L"В сети",L"Online"):tr(L"Нет связи",L"Offline"),25,109,365,25,14,c.muted);
                pill(c,tr(L"Автопоиск ТВ",L"Scan TVs"),296,108,149,30,[]{bridge.send(L"SCAN");});
                auto adjust=[&](Str title,Str key,int value,float y){
                    value=sliderValue(d.id+key,value);
                    c.text(title,25,y,196,39,16,c.ink,1);
                    c.text(metric(value),268,y,74,39,15,c.accent,1,true);
                    if(value>=0&&d.online){
                        c.box(27,y+37,165,4,2,c.ink,.17f);
                        c.box(27,y+37,1.65f*value,4,2,c.accent);
                        c.box(21+1.65f*value,y+33,12,12,6,c.ink);
                        // Единичная команда на отпускание мыши ограничивает
                        // нагрузку на медленную шину DDC/CI при настройке.
                        c.hit(22,y+26,179,24,[]{});
                        slider(c,d.id+key,27*.894f,165*.894f,0,100,1,[=](int target){
                            bridge.adjust(d.id,key,target,0);
                        });
                    }
                    if(value>=0&&d.online)for(int delta:{-5,5})c.button(delta<0?L"−":L"+",delta<0?216.f:352.f,y,49,39,[=]{
                        bridge.adjust(d.id,key,value,delta);
                    });
                };
                adjust(tr(L"Яркость",L"Brightness"),L"brightness",d.brightness,144);
                adjust(tr(L"Громкость",L"Volume"),L"volume",d.volume,195);
                if(d.mute>=0&&d.online)c.button(tr(L"Без звука",L"Mute"),25,254,178,38,[d]{bridge.send(L"SET\t"+d.id+L"\tmute\t"+number(!d.mute));},d.mute!=0);
                if(d.online&&!d.inputs.empty())pill(c,tr(L"Вход · ",L"Input · ")+d.input,218,254,226,38,[d]{
                    auto it=std::find(d.inputs.begin(),d.inputs.end(),d.input);
                    bridge.send(L"SET\t"+d.id+L"\tinput\t"+(it==d.inputs.end()||++it==d.inputs.end()?d.inputs.front():*it));
                });
                else c.button(tr(L"Входы и настройки",L"Inputs and settings"),218,254,226,38,[]{section=10;settings();});
            }
        }
        });

    }
    if(feedback.visibility.x>.25&&c.h>80){
        float width=page==5?256.f:322.f;
        c.box(14,12,width,37,18,c.base,.97f);
        c.hit(14,12,width,37,[]{});
    }
    if(t>.97f&&(page==5||page==15))mediaFeedback(c);
    feedback.draw(c);c.target->SetTransform(c.origin);c.end();
}
}
