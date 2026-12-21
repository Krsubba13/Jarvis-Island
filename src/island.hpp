#pragma once
#include "glass.hpp"
#include "bridge.hpp"
namespace island::v1 {
inline Config cfg;
inline Canvas panel,prefs;
inline Snapshot data;
inline bool english{},pinned{},hidden{},pass{},expanded{},lite{},gameView{},dnd{},quietGame{},clock12{},daily{},autoMusic{},blur{},ringing{};
inline int page{},section{},position{},monitorIndex{},theme{},opacity{},shine{},rounding{},speed{},delayIn{},delayOut{},mode{},minutes{},alarmMinute{},sound{},timeout{},scale{},hotkey{},metrics{},noticeIndex{},monthOffset{},saturation{};
inline unsigned tint{},systemTint{};
inline time_t deadline{},alarm{},popupUntil{},watchStart{},watchSaved{};
inline Spring spring,fade;
inline Str profile;
inline std::vector<RECT> monitors;
inline float dpi=96;
inline Str tr(const wchar_t* ru,const wchar_t* en){return english?en:ru;}
inline Str metric(int value,Str unit=L"%"){return value<0?L"—":number(value)+unit;}
inline Str decimal(double value){
    if(value<0)return L"—";
    wchar_t result[48]{};swprintf_s(result,L"%.1f",value);return result;
}
inline Str fps(double value){return value>0?decimal(value):L"—";}
inline void selectPage(int index){page=index;fade={};}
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
        float value=visual==1?data.spectrum[k]:data.bars[k];
        if(visual==2 && i>0)c.line(x+(i-1)*dx,y-data.wave[(i-1)*64/count]*height,x+i*dx,y-data.wave[k]*height,c.accent,1.6f);
        else if(visual!=2 && value>.0001f){
            float bar=std::min(1.f,sqrtf(value)*1.6f)*height;
            c.box(x+i*dx,y-bar/2,dx*.62f,bar,dx*.3f,c.accent,.94f);
        }
    }
}
#include "activity.hpp"
inline void drawPlayer(Canvas& c){
    auto& m=data.media;
    if(m.art)c.flare(78,128,200,170,m.art->color,.38f);
    float previousAlpha=c.alpha;
    if(m.playing)c.alpha*=.2f+.8f*float(std::clamp(activity.trackFade.x,0.,1.));
    c.cover(m.art,22,72,98);
    c.text(m.title.empty()?tr(L"Нет медиасессии",L"No media session"):m.title,138,69,316,32,21,c.ink,1);
    c.text(m.artist.empty()?tr(L"Медиаплеер Windows",L"Windows media"):m.artist,139,102,309,22,14,c.muted);
    c.text(m.source+(m.album.empty()?L"":L"   ·   "+m.album),139,128,304,20,12,c.muted);
    c.alpha=previousAlpha;
    drawAudio(c,139,166,305,34,mode==4?16:64);
    c.box(23,197,426,5,2,c.ink,.15f);
    if(m.length>0&&m.length<2147483647.){
        c.box(23,197,float(std::clamp(m.position/m.length,0.,1.))*426,5,2,c.accent);
        if(m.seek)c.hit(23,186,426,24,[&c]{transport(7,std::clamp(int((c.mx-23)/4.26f),0,100));});
        c.text(duration(int(std::clamp(m.position,0.,m.length))),23,207,80,20,11,c.muted);
        c.text(duration(int(m.length)),397,207,65,20,11,c.muted);
    }
    c.box(23,234,124,3,1.5f,c.ink,.16f);
    if(m.volume>=0)c.box(23,234,m.volume*1.24f,3,1.5f,c.accent);
    c.hit(22,225,126,18,[&c]{transport(8,int((c.mx-23)/1.24f));});
    c.button(L"\xE7F5",22,245,40,40,[]{transport(5);},false,17);
    c.text(metric(m.volume),62,245,47,40,13,c.ink,1,true);
    c.button(L"\xE995",109,245,40,40,[]{transport(6);},false,17);
    c.button(L"\xE892",174,244,42,42,[]{transport(2);},false,17);
    c.button(m.playing?L"\xE769":L"\xE768",224,237,56,56,[]{transport(1);},true,22);
    c.button(L"\xE893",288,244,42,42,[]{transport(3);},false,17);
    c.button((m.manual?tr(L"Вручную",L"Manual"):tr(L"Авто",L"Auto"))+Str(L" · ")+number(m.count),354,245,96,40,[]{transport(4);});
}
inline void drawClock(Canvas& c){
    auto now=time(nullptr);
    c.text(formatTime(now,clock12?L"%I:%M %p":L"%H:%M:%S"),22,63,213,50,34,c.ink,1);
    c.text(formatTime(now,L"%d.%m.%Y"),24,109,200,25,15,c.muted);
    tm date{};localtime_s(&date,&now); int today=date.tm_mday;date.tm_mday=1;date.tm_mon+=monthOffset;date.tm_isdst=-1;
    auto first=mktime(&date);int start=(date.tm_wday+6)%7;date.tm_mon++;date.tm_mday=0;mktime(&date);
    c.box(235,66,217,208,20,c.ink,.055f);
    c.button(L"‹",244,74,30,29,[]{monthOffset=std::max(-120,monthOffset-1);});
    c.text(formatTime(first,L"%m / %Y"),277,74,132,29,15,c.ink,1,true);
    c.button(L"›",413,74,30,29,[]{monthOffset=std::min(120,monthOffset+1);});
    for(int i=0;i<7;i++)c.text(Str(1,tr(L"ПВСЧПСВ",L"MTWTFSS")[i]),245+i*28.f,105,26,23,11,c.muted,1,true);
    for(int i=0;i<date.tm_mday;i++){
        float x=245+(i+start)%7*28.f,y=128+(i+start)/7*23.f;
        if(!monthOffset&&i+1==today)c.box(x,y,26,23,10,c.accent,.36f);
        c.text(number(i+1),x,y,26,23,12,c.ink,0,true);
    }
    c.text(tr(L"ТАЙМЕР",L"TIMER"),24,141,103,23,11,c.accent,1);
    c.text(duration(deadline?std::max<time_t>(0,deadline-now):minutes*60),23,162,140,38,23,c.ink,1);
    c.button(deadline?L"\xE71A":L"\xE768",166,159,44,40,[]{
        deadline=deadline?0:time(nullptr)+minutes*60;cfg.set(L"deadline",deadline);
    },true,17);
    c.text(tr(L"СЕКУНДОМЕР",L"STOPWATCH"),24,212,150,22,11,c.accent,1);
    c.text(duration(watchSaved+(watchStart?now-watchStart:0)),23,235,123,33,20,c.ink,1);
    c.button(watchStart?L"\xE769":L"\xE768",139,234,34,34,[]{
        if(watchStart){watchSaved+=time(nullptr)-watchStart;watchStart=0;}else watchStart=time(nullptr);
    },false,14);
    c.button(L"\xE72C",180,234,34,34,[]{watchStart=watchSaved=0;},false,14);
    c.button(ringing?tr(L"Остановить сигнал",L"Dismiss"):alarm?formatTime(alarm,L"%H:%M  ✓"):tr(L"Включить будильник",L"Enable alarm"),22,279,430,30,[]{
        if(ringing)stopSignal();else if(alarm){alarm=0;cfg.set(L"alarm",0);}else schedule();
    },ringing||alarm!=0);
}
inline void drawSystem(Canvas& c,bool game){
    auto& s=data.system;
    if(game){
        if(!monitoring && metrics==2)c.text(tr(L"Мониторинг отключён",L"Monitoring disabled"),23,130,410,40,17,c.muted);
        c.text(s.game?s.app:tr(L"Игра не обнаружена",L"No game detected"),23,65,325,35,20,c.ink,1);
        c.text(s.game?duration(time(nullptr)-s.start):L"",350,65,105,35,15,c.accent);
    }
    std::vector<std::pair<Str,Str>> cells;
    if(game&&metrics!=2)cells={{L"FPS",fps(s.current)},{L"AVG",fps(s.average)},{L"1% LOW",fps(s.low)},{L"0.1% LOW",fps(s.tail)},
        {L"MIN",fps(s.minimum)},{L"MAX",fps(s.maximum)},{L"FRAME",s.graph.empty()?L"—":decimal(s.graph.back())+L" ms"}};
    if(!game||(monitoring&&metrics!=1)){
        cells.insert(cells.end(),{{L"CPU",metric(s.cpu)},{L"GPU",metric(s.gpu)},{L"RAM",metric(s.ram)},{L"VRAM MiB",metric(s.vram,L"")},{L"CPU MHz",metric(s.mhz,L"")}});
    }
    if(!game || (monitoring&&metrics==2))cells.insert(cells.end(),{{L"GPU °C",metric(s.edge,L"°")},{L"HOT SPOT",metric(s.hot,L"°")},{L"GPU MHz",metric(s.clock,L"")},{L"GPU W",metric(s.watts,L"")},{L"FAN RPM",metric(s.fan,L"")}});
    if(!game)cells.insert(cells.end(),{{L"DISK",metric(s.disk)},{L"R  MiB/s",decimal(s.read)},{L"W  MiB/s",decimal(s.write)},{L"NET  MiB/s",networkEnabled&&!data.network.name.empty()?decimal((data.network.up+data.network.down)/1048576.):L"—"},{L"CPU °C",metric(s.cpuHeat,L"°")},{L"CPU W",metric(s.cpuPower,L"")}});
    if(!game&&s.battery>=0)c.text(tr(L"Заряд ",L"Battery ")+metric(s.battery),23,253,84,24,12,c.muted,1);
    int i=0;
    for(auto& [label,value]:cells){
        float x=21+(i%4)*109.f,y=(game?107:64)+(i/4)*(game?51.f:45.f);++i;
        c.box(x,y,102,game?46.f:41.f,12,c.ink,.064f);
        c.text(label,x+10,y+3,88,17,10,c.muted,1);
        bool thermal=label==L"CPU °C"||label==L"GPU °C"||label==L"HOT SPOT";
        c.text(value,x+10,y+18,90,25,16,thermal&&value!=L"—"?(_wtoi(value.c_str())>85?0xff815b:c.accent):c.ink,1);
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
inline int tooltip=-1;
inline ULONGLONG tooltipSince{};
inline float shapeRadius(float progress){return 17+(rounding-17)*progress;}
inline void drawPanel(){
    auto& c=panel;c.begin(dpi);
    float t=std::clamp(float(spring.x),0.f,1.f);
    c.radius=shapeRadius(t);c.lite=lite;c.glow=shine/100.f;
    auto color=data.media.art&&page==0?data.media.art->color:tint;
    c.glass(theme,blend(0x89939b,color,saturation/100.f),opacity/100.f,blur,t<.12f);
    if(t<.36f){
        c.alpha=1-t/.36f;
        c.target->SetTransform(Matrix3x2F::Translation((c.w-activity.total)/2,(c.h-34)/2));
        compactView(c);c.target->SetTransform(Matrix3x2F::Identity());
    }else{
        c.alpha=std::clamp((t-.36f)*1.6f,0.f,1.f);
        // Порядок постоянен. Отключённые модули ведут к собственным настройкам.
        constexpr int pages[]={5,0,4,6,1,2,3,7,-1,-2};
        Str labels[]={tr(L"Главная",L"Home"),tr(L"Музыка",L"Music"),tr(L"Уведомления",L"Notifications"),
            tr(L"Календарь",L"Calendar"),tr(L"Таймеры",L"Timers"),tr(L"Система",L"System"),tr(L"Игры",L"Games"),
            tr(L"Устройства",L"Devices"),tr(L"Закрепить",L"Pin"),tr(L"Настройки",L"Settings")};
        int hovered=-1;
        for(int i=0;i<10;i++){
            int index=pages[i];float x=15+43.f*i+(i>=8?13:0);
            bool active=index==page||(index==-1&&pinned);
            c.hit(x,12,41,35,[index]{
                if(index==-1){pinned=!pinned;return;}
                if(index==-2){settings();return;}
                if((index==0&&!mediaEnabled)||(index==2&&!monitoring)||(index==3&&!games)){
                    section=index==0?4:index==2?7:8;settings();return;
                }
                if(page!=index)selectPage(index);
                if(index==4){std::lock_guard lock(mutex);shared.unread=0;}
            });
            bool over=inside(c.hits.back().rect,c.mx,c.my);if(over)hovered=i;
            float amount=c.animate(x,12,over);
            c.box(x,12,41,35,17,c.ink,(active?.155f:0.f)+amount*.09f);
            c.text(Str(1,L"\xE80F\xE8D6\xEA8F\xE787\xE916\xE9D9\xE7FC\xE7F8\xE718\xE713"[i]),x,12+(over&&c.pressed?1.f:0.f),41,35,17,active||over?c.ink:c.muted,2,true);
            if(index==4&&data.unread)c.box(x+28,17,6,6,3,0xff9459);
        }
        c.line(364,21,364,39,c.ink,1,.16f);
        c.line(23,57,449,57,c.ink,1,.08f);
        if(hovered!=tooltip){tooltip=hovered;tooltipSince=GetTickCount64();}
        float appear=std::clamp(float(fade.x),0.f,1.f);c.alpha*=appear;
        c.target->SetTransform(Matrix3x2F::Translation(0,8*(1-appear)));
        if(page==0)drawPlayer(c);
        if(page==1)drawClock(c);
        if(page==2||page==3)drawSystem(c,page==3);
        if(page==4)drawNotices(c);
        if(page==5)homeView(c);
        if(page==6)calendarView(c);
        if(page==7){
            std::vector<Device> devices;
            {std::lock_guard lock(bridge.guard);devices=bridge.devices;}
            static size_t selected=0;
            if(devices.empty()){
                c.text(L"Jarvis Display Control",24,87,424,40,23,c.ink,1,true);
                c.text(tr(L"Нет подключения к JDC/1",L"JDC/1 disconnected"),24,134,424,32,15,c.muted,0,true);
                c.button(tr(L"Настройки устройств",L"Device settings"),47,210,378,46,[]{section=10;settings();},true);
            }else{
                auto d=devices[selected%devices.size()];
                c.text(d.name,24,71,249,37,21,c.ink,1);
                c.button(number(selected%devices.size()+1)+L" / "+number(devices.size())+L"   ›",345,72,100,34,[]{++selected;});
                c.text(d.online?tr(L"В сети",L"Online"):tr(L"Нет связи",L"Offline"),25,109,365,25,14,c.muted);
                auto adjust=[&](Str title,Str key,int value,float y){
                    c.text(title,25,y,196,39,16,c.ink,1);
                    c.text(metric(value),268,y,74,39,15,c.accent,1,true);
                    if(value>=0&&d.online)for(int delta:{-5,5})c.button(delta<0?L"−":L"+",delta<0?216.f:352.f,y,49,39,[=]{
                        bridge.send(L"SET\t"+d.id+L"\t"+key+L"\t"+number(std::clamp(value+delta,0,100)));
                    });
                };
                adjust(tr(L"Яркость",L"Brightness"),L"brightness",d.brightness,144);
                adjust(tr(L"Громкость",L"Volume"),L"volume",d.volume,195);
                if(d.mute>=0&&d.online)c.button(tr(L"Без звука",L"Mute"),25,254,178,38,[d]{bridge.send(L"SET\t"+d.id+L"\tmute\t"+number(!d.mute));},d.mute!=0);
                c.button(tr(L"Входы и настройки",L"Inputs and settings"),218,254,226,38,[]{section=10;settings();});
            }
        }
        c.target->SetTransform(Matrix3x2F::Identity());
        if(tooltip>=0&&GetTickCount64()-tooltipSince>450){
            float x=std::clamp(tooltip*43.f-26,12.f,330.f);
            c.box(x,51,130,29,12,c.ink,.98f);c.text(labels[tooltip],x,51,130,29,12,c.base,1,true);
        }
    }
    c.end();
}
}
