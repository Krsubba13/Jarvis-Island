#pragma once
// Включается внутри island::v1 после определения общего состояния окна.
// Каждый независимый блок сохраняет собственную скорость при смене цели.
enum Block {Music,NetworkRate,Timer,Alarm,Game,Toast,BlockCount};
inline bool netBytes{},musicBlock=true,networkBlock=true,gameBlock=true,timerBlock=true;
inline int priority{},bounce=50;
inline Str rate(double bytes){
    double v=bytes*(netBytes?1:8)/1000;
    int unit=v>=1000000&&!netBytes?2:v>=1000?1:0;
    v/=unit==2?1000000:unit?1000:1;
    Str label=netBytes?(unit?tr(L" МБ/с",L" MB/s"):tr(L" КБ/с",L" KB/s")):
        unit==2?tr(L" Гбит/с",L" Gb/s"):unit?tr(L" Мбит/с",L" Mb/s"):tr(L" Кбит/с",L" Kb/s");
    return (v>=100?number(llround(v)):decimal(v))+label;
}
struct Activity {
    std::array<Spring,BlockCount> animation;
    std::array<float,BlockCount> widths{192,111,85,79,86,47};
    std::array<int,BlockCount> order{Alarm,Timer,Music,NetworkRate,Game,Toast};
    float total=148;
    Media track;Network network;Spring trackFade;
    time_t timerEnd{};
    bool update(double dt){
        if(data.media.playing){
            if(track.id!=data.media.id||track.title!=data.media.title||track.artist!=data.media.artist)trackFade={};
            track=data.media;
        }
        if(data.network.active)network=data.network;
        if(deadline)timerEnd=deadline;
        bool active[]={musicBlock&&mediaEnabled&&data.media.playing,networkBlock&&networkEnabled&&data.network.active,
            timerBlock&&deadline!=0,ringing,gameBlock&&gameView,data.unread>0&&!dnd&&!(gameView&&quietGame)};
        order={Alarm,Timer,Music,NetworkRate,Game,Toast};
        if(priority==1)order={Alarm,Game,Timer,Music,NetworkRate,Toast};
        if(priority==2)order={Alarm,Music,NetworkRate,Timer,Toast,Game};
        float available=454;total=148;bool moving=false;
        for(int i:order){
            bool show=active[i]&&widths[i]<=available;
            if(show)available-=widths[i];
            auto& a=animation[i];auto old=a.x;
            bool changing=a.step(show,dt,speed/100.,bounce/100.);
            moving|=changing||old!=a.x;
            total+=widths[i]*amount(i);
        }
        moving|=trackFade.step(1,dt,1.3);
        // Скрытый блок не сбрасывает ключ играющего трека. Иначе при каждом
        // кадре заново стартует затухание, хотя ни один пиксель не меняется.
        if(!data.media.playing&&!amount(Music))track={};
        return moving;
    }
    float amount(int i)const{return float(std::clamp(animation[i].x,0.,1.));}
};
inline Activity activity;
inline void compactView(Canvas& c){
    float alpha=c.alpha;
    c.text(dnd?L"\xE708":!networkEnabled||data.network.name.empty()?L"\xE8B7":data.network.wireless?L"\xE701":L"\xE839",11,0,22,34,13,c.muted,2,true);
    c.text(formatTime(time(nullptr),clock12?L"%I:%M %p":L"%H:%M"),33,0,82,34,clock12?13:15,c.ink,1,true);
    if(data.system.battery>=0)c.text(metric(data.system.battery),108,0,37,34,11,c.muted,1,true);
    else for(int j=0;j<3;j++){
        float height=monitoring&&data.system.cpu>=0?4+(j+1)*std::min(4.f,data.system.cpu/12.f):4;
        c.box(119+j*4.f,17-height/2,2.4f,height,1.2f,c.accent);
    }
    float x=148;
    for(int i:activity.order){
        float amount=activity.amount(i);if(amount<=0)continue;
        float width=activity.widths[i]*amount;
        c.target->PushAxisAlignedClip(D2D1::RectF(x-5,0,x+width-5,34),D2D1_ANTIALIAS_MODE_ALIASED);
        c.alpha=amount*alpha;c.line(x-4,9,x-4,25,c.ink,1,.17f);
        if(i==Music){
            auto& m=activity.track;
            c.alpha*=std::clamp(float(activity.trackFade.x),0.f,1.f);
            c.cover(m.art,x+4,5,24);
            c.text(m.title,x+36,m.artist.empty()?0.f:1.f,119,m.artist.empty()?34.f:17.f,12,c.ink,1);
            if(!m.artist.empty())c.text(m.artist,x+36,16,119,15,10,c.muted);
            drawAudio(c,x+156,17,25,17,6);
        }else if(i==NetworkRate){
            c.text(L"↓",x+5,1,13,16,12,0x65e7c1,1);
            c.text(L"↑",x+5,16,13,16,12,0x80baff,1);
            c.text(rate(activity.network.down),x+19,1,86,16,11,c.ink,1);
            c.text(rate(activity.network.up),x+19,16,86,16,11,c.muted,1);
        }else{
            Str label=i==Timer?duration(std::max<time_t>(0,activity.timerEnd-time(nullptr))):i==Alarm?tr(L"Сигнал",L"Alarm"):
                i==Game?fps(data.system.current)+L" FPS":L"• "+number(data.unread);
            c.text(label,x,0,activity.widths[i]-9,34,13,i==Timer||i==Alarm?0xffbe66:c.ink,1,true);
        }
        c.target->PopAxisAlignedClip();x+=width;
    }
    c.alpha=alpha;
}
inline void networkGraph(Canvas& c,float x,float y,float width,float height){
    auto& history=data.network.history;double maxRate=1000;
    for(auto& p:history)maxRate=std::max({maxRate,p.first,p.second});
    for(int i=0;i<3;i++)c.line(x,y+i*height/2,x+width,y+i*height/2,c.ink,1,.055f);
    for(size_t i=1;i<history.size();i++){
        auto point=[&](size_t k,bool down){return y+height-height*float((down?history[k].first:history[k].second)/maxRate);};
        float dx=width/79;
        for(bool down:{false,true})c.line(x+(i-1)*dx,point(i-1,down),x+i*dx,point(i,down),down?0x43cba3:0x619cfa,1.8f);
    }
}
// Контрастная кнопка транспорта и менее заметные соседние действия.
inline void transportButton(Canvas& c,float x,float y,float side,int command,wchar_t glyph,bool main=false){
    c.hit(x,y,side,side,[command]{transport(command);});
    bool over=inside(c.hits.back().rect,c.mx,c.my);
    float amount=c.animate(x,y,over);
    float inset=c.pressed&&over?1.5f:0;
    c.box(x+inset,y+inset,side-2*inset,side-2*inset,side/2,c.ink,main?1:.08f+amount*.12f);
    c.text(Str(1,glyph),x,y+inset,side,side,main?18:15,main?c.base:c.ink,2,true);
}
inline void homeView(Canvas& c){
    auto now=time(nullptr);
    auto& sys=data.system;auto& m=data.media;
    c.text(formatTime(now,clock12?L"%I:%M %p":L"%H:%M"),23,55,255,79,clock12?43:63,c.ink,1);
    wchar_t date[96]{};
    GetDateFormatEx(english?L"en-US":L"ru-RU",0,nullptr,english?L"dddd, MMMM d":L"dddd, d MMMM",date,96,nullptr);
    c.text(date,27,128,255,27,15,c.muted);
    c.hit(22,61,239,91,[]{selectPage(6);});
    if(deadline||dnd||sys.battery>=0){
        auto heading=deadline?duration(std::max<time_t>(0,deadline-now)):dnd?(quietUntil?formatTime(quietUntil,L"%H:%M"):tr(L"Тишина",L"Quiet")):metric(sys.battery);
        c.text(heading,278,75,171,41,26,c.ink,1,true);
        c.text(deadline?tr(L"Осталось",L"Remaining"):dnd?tr(L"Не беспокоить",L"Do not disturb"):tr(L"Аккумулятор",L"Battery"),275,114,177,24,13,c.muted,1,true);
        c.hit(278,69,166,80,[]{selectPage(deadline?1:dnd?8:2);});
    }else if(monitoring){
        for(int i=0;i<3;i++){
            int v=i==0?sys.cpu:i==1?sys.gpu:sys.ram;
            float x=286+i*56.f;
            ring(c,x+23,97,18,std::clamp(v/100.f,0.f,1.f),i==1?0x59d5a5:c.accent);
            c.text(metric(v,L""),x,82,46,30,12,c.ink,1,true);
            c.text(i==0?L"CPU":i==1?L"GPU":L"RAM",x,120,46,22,10,c.muted,1,true);
        }
        c.hit(277,70,169,79,[]{selectPage(2);});
    }else c.button(tr(L"Итоги дня",L"Today"),290,86,145,41,[]{selectPage(9);});
    c.box(19,166,434,138,22,c.ink,c.light?.057f:.065f);
    if(mediaEnabled&&m.connected){
        if(m.art)c.flare(71,206,173,110,m.art->color,.15f);
        c.cover(m.art,33,180,61);
        c.text(m.title,106,179,309,29,18,c.ink,1);
        c.text(m.artist.empty()?m.source:m.artist+L"   ·   "+m.source,107,208,310,24,13,c.muted);
        c.text(L"\xE76C",420,191,21,30,12,c.muted,2,true);
        c.hit(24,170,422,72,[]{selectPage(0);});
        c.box(36,250,399,4,2,c.ink,.145f);
        if(m.length>0){
            c.box(36,250,399.f*float(std::clamp(m.position/m.length,0.,1.)),4,2,c.ink);
            if(m.seek)c.hit(36,242,399,17,[&c]{transport(7,std::clamp(int((c.mx-36)/3.99f),0,100));});
        }
        transportButton(c,154,263,33,2,L'\xE892');
        transportButton(c,216,259,40,1,m.playing?L'\xE769':L'\xE768',true);
        transportButton(c,285,263,33,3,L'\xE893');
        c.text(m.muted?L"\xE74F":L"\xE767",36,263,24,33,15,c.ink,2,true);
        c.text(metric(m.volume),67,263,54,33,12,c.muted,1);
        c.hit(29,260,90,39,[]{transport(9);});
        if(m.length>0&&m.length<86400)c.text(duration(int(std::clamp(m.position,0.,m.length))).substr(m.length>=3600?0:3),355,261,76,37,12,c.muted,1,true);
    }else{
        c.text(tr(L"Быстрый таймер",L"Quick timer"),35,177,238,28,17,c.ink,1);
        c.text(data.network.name,282,179,151,23,12,c.muted,1,true);
        for(int i=0;i<3;i++){
            auto n=std::array<int,3>{5,25,45}[i];
            c.button(number(n)+tr(L" мин",L" min"),34+78.f*i,213,72,37,[n]{
                if(!deadline&&!pausedSeconds)startCountdown(n*60);else selectPage(1);
            });
        }
        if(networkEnabled&&!data.network.name.empty()){
            networkGraph(c,286,217,146,33);
            c.text(L"↓  "+rate(data.network.down),36,263,155,25,13,c.light?0x087a5a:0x69e1bd,1);
            c.text(L"↑  "+rate(data.network.up),224,263,193,25,13,c.light?0x215c9e:0x8cbeff,1,true);
        }
    }
}
inline void calendarView(Canvas& c){
    tm local{};auto now=time(nullptr);localtime_s(&local,&now);int today=local.tm_mday;
    local.tm_mday=1;local.tm_mon+=monthOffset;local.tm_isdst=-1;
    auto first=mktime(&local);int start=(local.tm_wday+6)%7;
    SYSTEMTIME date{};date.wMonth=WORD(local.tm_mon+1);date.wYear=WORD(local.tm_year+1900);date.wDay=1;
    wchar_t title[80]{};GetDateFormatEx(english?L"en-US":L"ru-RU",0,&date,L"MMMM yyyy",title,80,nullptr);
    local.tm_mon++;local.tm_mday=0;mktime(&local);
    c.text(*title?title:formatTime(first,L"%m / %Y"),31,63,275,37,23,c.ink,1);
    c.button(L"‹",320,65,35,31,[]{monthOffset=std::max(-120,monthOffset-1);});
    c.button(L"•",362,65,35,31,[]{monthOffset=0;});
    c.button(L"›",404,65,35,31,[]{monthOffset=std::min(120,monthOffset+1);});
    for(int i=0;i<7;i++)c.text(Str(1,tr(L"ПВСЧПСВ",L"MTWTFSS")[i]),27+i*60.f,104,57,24,12,c.muted,1,true);
    for(int i=0;i<local.tm_mday;i++){
        float x=27+(i+start)%7*60.f,y=132+(i+start)/7*28.f;
        bool active=!monthOffset&&i+1==today;
        if(active)c.box(x+8,y,41,27,13,c.accent,.28f);
        c.text(number(i+1),x,y,57,27,14,active?c.accent:c.ink,1,true);
    }
}
