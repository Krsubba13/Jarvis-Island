#pragma once
#include "glass.hpp"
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
inline void drawPlayer(Canvas& c){
    auto& m=data.media;
    c.cover(m.art,22,72,98);
    c.text(m.title.empty()?tr(L"Нет медиасессии",L"No media session"):m.title,138,69,316,32,21,c.ink,1);
    c.text(m.artist.empty()?tr(L"Медиаплеер Windows",L"Windows media"):m.artist,139,102,309,22,14,c.muted);
    c.text(m.source,139,128,304,20,12,c.muted);
    drawAudio(c,139,166,305,34,mode==4?16:64);
    c.box(23,197,426,5,2,c.ink,.15f);
    if(m.length>0){
        c.box(23,197,float(std::clamp(m.position/m.length,0.,1.))*426,5,2,c.accent);
        if(m.seek)c.hit(23,186,426,24,[&c]{seekPercent=std::clamp(int((c.mx-23)/4.26f),0,100);mediaCommand=7;});
        c.text(duration(int(std::clamp(m.position,0.,m.length))),23,207,80,20,11,c.muted);
        c.text(duration(int(m.length)),397,207,65,20,11,c.muted);
    }
    c.button(L"\xE7F5",22,245,40,40,[]{mediaCommand=5;},false,17);
    c.text(metric(m.volume),62,245,47,40,13,c.ink,1,true);
    c.button(L"\xE995",109,245,40,40,[]{mediaCommand=6;},false,17);
    c.button(L"\xE892",174,244,42,42,[]{mediaCommand=2;},false,17);
    c.button(m.playing?L"\xE769":L"\xE768",224,237,56,56,[]{mediaCommand=1;},true,22);
    c.button(L"\xE893",288,244,42,42,[]{mediaCommand=3;},false,17);
    c.button(tr(L"Источник",L"Source"),354,245,96,40,[]{mediaCommand=4;});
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
    if(!game)cells.insert(cells.end(),{{L"DISK",metric(s.disk)},{L"R  MiB/s",decimal(s.read)},{L"W  MiB/s",decimal(s.write)},{L"NET  MiB/s",decimal(s.net)},{L"BAT",metric(s.battery)}});
    int i=0;
    for(auto& [label,value]:cells){
        float x=21+(i%4)*109.f,y=(game?107:65)+(i/4)*(game?51.f:44.f);++i;
        c.box(x,y,102,game?46.f:41.f,12,c.ink,.064f);
        c.text(label,x+10,y+3,88,17,10,c.muted,1);
        bool thermal=label==L"GPU °C"||label==L"HOT SPOT";
        c.text(value,x+10,y+18,90,25,16,thermal&&value!=L"—"?(_wtoi(value.c_str())>85?0xff815b:c.accent):c.ink,1);
    }
    bool frame=game && metrics!=2;
    int count=int(frame?s.graph.size():s.history.size());
    c.text(frame?L"FRAME   ms":L"CPU   %",23,game?269.f:265.f,95,28,12,c.accent,1);
    float dx=330.f/89;
    for(int j=1;j<count;j++){
        auto point=[&](int k){return (game?303.f:296.f)-float(std::clamp(frame?s.graph[k]/40.:s.history[k]/100.,0.,1.))*(game?39:49);};
        if(!frame&&(s.history[j]<0||s.history[j-1]<0))continue;
        c.line(114+(j-1)*dx,point(j-1),114+j*dx,point(j),c.accent,2);
    }
    if(frame&&!count)c.text(tr(L"Ожидание данных PresentMon",L"Waiting for PresentMon"),121,269,310,28,13,c.muted);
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
inline void drawPanel(){
    auto& c=panel;auto& m=data.media;auto& s=data.system;
    c.begin(dpi);c.radius=std::min(float(rounding),c.h/2);c.lite=lite;c.glow=shine/100.f;
    auto color=m.art&&page==0?m.art->color:tint;
    c.glass(theme,blend(0x858597,color,saturation/100.f),opacity/100.f,blur);
    float progress=std::clamp(float(spring.x),0.f,1.f);
    if(progress<.52f){
        c.alpha=1-progress/.52f;
        bool music=mediaEnabled&&!m.title.empty()&&!gameView&&!deadline;
        if(music)c.cover(m.art,9,7,30);
        else{
            for(int i=0;i<5;i++){
                float h=std::array<float,5>{7,16,11,21,9}[i];
                c.box(16+4.4f*i,22-h/2,2.9f,h,1.4f,c.accent);
            }
        }
        Str title=ringing?tr(L"Сигнал",L"Alarm"):deadline?duration(std::max<time_t>(0,deadline-time(nullptr))):gameView?fps(s.current)+L" FPS":music?m.title:formatTime(time(nullptr),clock12?L"%I:%M %p":L"%H:%M");
        c.text(title,48,0,124,44,music?14:17,c.ink,1);
        if(music&&data.sound&&visual)drawAudio(c,174,22,43,23,8);
        else if(gameView&&monitoring)c.text(metric(s.gpu),164,0,58,44,13,c.accent,1,true);
        else if(data.unread)c.text(number(data.unread),177,0,44,44,15,c.accent,1,true);
        else c.text(formatTime(time(nullptr),L"%d.%m"),163,0,58,44,13,c.muted,1,true);
    }else{
        c.alpha=std::min(1.f,(progress-.52f)*2.1f);
        float x=19;
        for(int i=0;i<5;i++){
            if((i==0&&!mediaEnabled)||(i==2&&!monitoring)||(i==3&&!games))continue;
            c.button(Str(1,L"\xE8D6\xE823\xE9D9\xE7FC\xEA8F"[i]),x,13,44,37,[i]{
                selectPage(i);if(i==4){std::lock_guard lock(mutex);shared.unread=0;}
            },page==i,17);x+=50;
        }
        c.button(L"\xE718",361,13,42,37,[]{pinned=!pinned;},pinned,16);
        c.button(L"\xE713",410,13,42,37,settings,false,17);
        c.alpha*=std::clamp(float(fade.x),0.f,1.f);
        if(page==0)drawPlayer(c);if(page==1)drawClock(c);
        if(page==2||page==3)drawSystem(c,page==3);if(page==4)drawNotices(c);
    }
    c.end();
}
}
