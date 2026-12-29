#pragma once
// Включается внутри island::v1 после определения общего состояния окна.
// Каждый независимый блок сохраняет собственную скорость при смене цели.
inline void gameStrip(Canvas&,float,float,float);
inline int gameMask=13;
enum Block {Music,NetworkRate,Timer,Alarm,Game,Toast,BlockCount};
inline int rateUnit{};
inline Str unitName(int index){
    Str names[]={tr(L"Авто · бит/с",L"Auto · bit/s"),tr(L"Авто · Б/с",L"Auto · B/s"),tr(L"МБ/с",L"MB/s"),tr(L"КБ/с",L"KB/s")};
    return names[index];
}
inline bool musicBlock=true,networkBlock=false,gameBlock=true,timerBlock=true;
inline int priority{};
inline Str rate(double bytes){
    if(rateUnit>=2){
        double value=bytes/(rateUnit==2?1000000.:1000.);
        wchar_t digits[48]{};
        swprintf_s(digits,value>=100?L"%.0f":value>=1?L"%.1f":L"%.3f",value);
        return Str(digits)+L" "+unitName(rateUnit);
    }
    bool netBytes=rateUnit==1;
    double v=bytes*(netBytes?1:8)/1000;
    int unit=v>=1000000&&!netBytes?2:v>=1000?1:0;
    v/=unit==2?1000000:unit?1000:1;
    Str label=netBytes?(unit?tr(L" МБ/с",L" MB/s"):tr(L" КБ/с",L" KB/s")):
        unit==2?tr(L" Гбит/с",L" Gb/s"):unit?tr(L" Мбит/с",L" Mb/s"):tr(L" Кбит/с",L" Kb/s");
    return (v>=100?number(llround(v)):decimal(v))+label;
}
struct Activity {
    std::array<Spring,BlockCount> animation;
    std::array<float,BlockCount> widths{192,111,85,79,258,47};
    std::array<int,BlockCount> order{Alarm,Timer,Music,NetworkRate,Game,Toast};
    float total=82,clockWidth=82;
    Media track;Network network;Spring trackFade;
    time_t timerEnd{};
    bool update(double dt){
        if(data.media.playing){
            if(track.id!=data.media.id||track.title!=data.media.title||track.artist!=data.media.artist)trackFade={};
            track=data.media;
        }
        if(networkBlock&&!data.network.name.empty())network=data.network;
        if(deadline)timerEnd=deadline;
        bool active[]={musicBlock&&mediaEnabled&&data.media.playing,networkBlock&&networkEnabled&&!data.network.name.empty()&&(networkThreshold==0||data.network.active),
            timerBlock&&deadline!=0,ringing,gameBlock&&gameView&&gameMask!=0,data.unread>0&&!silenced()&&!(gameView&&quietGame)};
        order={Alarm,Timer,Music,NetworkRate,Game,Toast};
        if(priority==1||(gameView&&priority==0))order={Alarm,Game,Timer,Music,NetworkRate,Toast};
        if(priority==2)order={Alarm,Music,NetworkRate,Timer,Toast,Game};
        // В режиме музыки меняется длина строки названия. Под размер
        // часов резервируем место отдельно, включая AM/PM.
        total=float(std::max(compactWidth,clock12?104:70));
        float playingClock=clock12?104.f:82.f;
        widths[Music]=float(musicWidth)-playingClock;
        float available=std::min(454.f,594.f-total);bool moving=false;
        for(int i:order){
            bool show=active[i]&&widths[i]<=available;
            if(show)available-=widths[i]+(i==Music?playingClock-total:0.f);
            auto& a=animation[i];auto old=a.x;
            bool changing=a.approach(show,dt,speed/100.);
            moving|=changing||old!=a.x;
        }
        // Ширина часов в музыкальном режиме независима от ширины пустой
        // капсулы. Переход между ними ведёт та же пружина, что и обложку.
        clockWidth=std::lerp(total,playingClock,amount(Music));
        total=clockWidth;
        for(int i:order){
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
    // Часы завершают ряд. Музыка всегда рядом с часами, приоритет
    // определяет только то, какие блоки поместятся на экране.
    float x=8;
    auto layout=activity.order;
    auto music=std::find(layout.begin(),layout.end(),Music);
    std::rotate(music,music+1,layout.end());
    for(int i:layout){
        float amount=activity.amount(i);if(amount<=0)continue;
        float width=activity.widths[i]*amount;
        c.target->PushAxisAlignedClip(D2D1::RectF(x-5,0,x+width-5,34),D2D1_ANTIALIAS_MODE_ALIASED);
        c.alpha=amount*alpha;if(x>8)c.line(x-4,9,x-4,25,c.ink,1,.17f);
        if(i==Music){
            auto& m=activity.track;
            c.alpha*=std::clamp(float(activity.trackFade.x),0.f,1.f);
            c.cover(m.art,x+4,5,24);
            c.text(m.title,x+36,0,activity.widths[Music]-77,34,12,c.ink,1);
            drawAudio(c,x+activity.widths[Music]-36,17,25,17,visual==4?4:6);
        }else if(i==NetworkRate){
            c.text(L"↓",x+5,1,13,16,12,0x65e7c1,1);
            c.text(L"↑",x+5,16,13,16,12,0x80baff,1);
            c.text(rate(activity.network.down),x+19,1,86,16,11,c.ink,1);
            c.text(rate(activity.network.up),x+19,16,86,16,11,c.muted,1);
        }else if(i==Game)gameStrip(c,x,0,width);
        else{
            Str label=i==Timer?duration(std::max<time_t>(0,activity.timerEnd-time(nullptr))):i==Alarm?tr(L"Сигнал",L"Alarm"):
                L"• "+number(data.unread);
            c.text(label,x,0,activity.widths[i]-9,34,13,i==Timer||i==Alarm?0xffbe66:c.ink,1,true);
        }
        c.target->PopAxisAlignedClip();x+=width;
    }
    c.alpha=alpha;
    if(x>8)c.line(x-4,9,x-4,25,c.ink,1,.17f);
    c.text(formatTime(time(nullptr),clock12?L"%I:%M %p":L"%H:%M"),x,0,activity.clockWidth-16,34,clock12?13:15,c.ink,1,true);
}
inline void networkGraph(Canvas& c,float x,float y,float width,float height){
    auto& history=data.network.history;double maxRate=1000;
    for(auto& p:history)maxRate=std::max({maxRate,p.first,p.second});
    // Держим шкалу постоянной между степенями двойки, новые точки справа.
    maxRate=1000*exp2(ceil(log2(maxRate/1000)));
    float left=x+92,dx=(width-92)/79;
    for(int i=0;i<=4;i++){
        float row=y+i*height/4;
        c.line(left,row,x+width,row,c.ink,1,.14f);
        if(i%2==0)c.text(rate(maxRate*(4-i)/4),x,row-10,90,20,11,c.muted);
    }
    for(size_t i=1;i<history.size();i++){
        auto point=[&](size_t k,bool down){return y+height-height*float((down?history[k].first:history[k].second)/maxRate);};
        float right=x+width-(history.size()-1-i)*dx;
        for(bool down:{false,true})c.line(right-dx,point(i-1,down),right,point(i,down),down?0x38ba94:0x679fff,2);
    }
    c.text(L"−"+number((79*networkPeriod.load()+500)/1000)+tr(L" с",L" s"),left,y+height+6,97,22,11,c.muted);
    c.text(tr(L"Сейчас",L"Now"),x+width-49,y+height+6,49,22,11,c.muted);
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
