#pragma once
// Включается внутри island::v1. Сроки таймера и тишины хранятся как
// абсолютные секунды, пауза сохраняется отдельно от запущенного отсчёта.
inline time_t quietUntil{},pausedSeconds{},timerSpan{};
inline bool autoFold{},foldUntilLeave{},summaryEnabled{},timerFinished{};
inline int clockTool{};
inline void saveTimer(){
    cfg.set(L"deadline",deadline);cfg.set(L"timerSpan",timerSpan);cfg.set(L"pausedSeconds",pausedSeconds);
    ++generation;
}
inline void startCountdown(time_t span){
    if(span<=0)return;
    if(!pausedSeconds||pausedSeconds!=span)timerSpan=span;
    deadline=time(nullptr)+span;pausedSeconds=0;saveTimer();
    if(autoFold&&!pinned){foldUntilLeave=true;expanded=false;}
}
inline void pauseCountdown(){
    if(deadline){
        pausedSeconds=std::max<time_t>(1,deadline-time(nullptr));deadline=0;saveTimer();
    }else startCountdown(pausedSeconds?pausedSeconds:minutes*60);
}
inline void quietFor(int length){
    dnd=length!=0;quietUntil=length>0?time(nullptr)+length*60:0;
    cfg.set(L"dnd",dnd);cfg.set(L"quietUntil",quietUntil);
    ++generation;
}
// Сводка хранит только числа за одни местные сутки. Названия треков,
// процессы и тексты уведомлений в файл счётчиков не попадают.
struct DayLog {
    Str day,lastSong;time_t previous{},saved{};
    long long focus{},music{},gamesTime{},completed{},songs{};
    void persist(){
        if(!summaryEnabled||day.empty())return;
        cfg.set(L"date",day,L"Summary");
        cfg.set(L"quiet",focus,L"Summary");cfg.set(L"music",music,L"Summary");
        cfg.set(L"games",gamesTime,L"Summary");cfg.set(L"completed",completed,L"Summary");
        cfg.set(L"songs",songs,L"Summary");saved=time(nullptr);
    }
    void reset(){focus=music=gamesTime=completed=songs=0;lastSong.clear();persist();}
    void update(time_t now){
        if(!summaryEnabled){previous=0;lastSong.clear();return;}
        if(previous==now)return;
        auto today=formatTime(now,L"%Y%m%d");
        if(day!=today){
            day=today;previous=now;
            if(cfg.read(L"date",L"",L"Summary")==today){
                auto read=[](Str key){return cfg.get(key,0,86400,L"Summary");};
                focus=read(L"quiet");music=read(L"music");gamesTime=read(L"games");
                completed=read(L"completed");songs=read(L"songs");saved=now;
            }else reset();
        }
        auto elapsed=now-previous;previous=now;
        if(elapsed>0&&elapsed<=3){
            if(dnd)focus+=elapsed;
            if(gameView)gamesTime+=elapsed;
            if(mediaEnabled&&data.media.playing)music+=elapsed;
        }
        if(mediaEnabled&&data.media.playing){
            auto key=data.media.title+L"\n"+data.media.artist;
            if(lastSong!=key){lastSong=key;++songs;}
        }
        if(now-saved>=60)persist();
    }
};
inline DayLog dayLog;
inline void ring(Canvas& c,float cx,float cy,float radius,float ratio,unsigned color){
    auto center=D2D1::Point2F(cx,cy);
    c.target->DrawEllipse(D2D1::Ellipse(center,radius,radius),c.color(c.ink,.095f),6);
    float span=std::clamp(ratio,0.f,1.f)*6.2831853f;
    if(span<=0)return;
    if(ratio>=.9999f){c.target->DrawEllipse(D2D1::Ellipse(center,radius,radius),c.color(color),6);return;}
    com_ptr<ID2D1PathGeometry> path;com_ptr<ID2D1GeometrySink> sink;
    if(FAILED(factory->CreatePathGeometry(path.put()))||FAILED(path->Open(sink.put())))return;
    auto tip=D2D1::Point2F(cx+sinf(span)*radius,cy-cosf(span)*radius);
    sink->BeginFigure(D2D1::Point2F(cx,cy-radius),D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(tip,D2D1::SizeF(radius,radius),0,
        D2D1_SWEEP_DIRECTION_CLOCKWISE,ratio>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if(SUCCEEDED(sink->Close()))c.target->DrawGeometry(path.get(),c.color(color),6);
    c.target->FillEllipse(D2D1::Ellipse(tip,3,3),c.color(color));
}
inline void timeView(Canvas& c){
    auto now=time(nullptr);
    if(ringing){
        c.text(timerFinished?tr(L"Время вышло",L"Time’s up"):tr(L"Будильник",L"Alarm"),20,88,432,60,34,c.ink,1,true);
        c.text(formatTime(now,L"%H:%M"),20,149,432,41,21,c.muted,1,true);
        c.button(tr(L"Остановить сигнал",L"Dismiss"),87,219,298,55,stopSignal,true);return;
    }
    Str titles[]={tr(L"Таймер",L"Timer"),tr(L"Секундомер",L"Stopwatch"),tr(L"Будильник",L"Alarm")};
    for(int i=0;i<3;i++)c.button(titles[i],22+144.f*i,65,139,32,[i]{clockTool=i;fade={};},clockTool==i);
    if(clockTool==0){
        auto left=deadline?std::max<time_t>(0,deadline-now):pausedSeconds?pausedSeconds:minutes*60;
        auto label=duration(left);if(left<3600)label=label.substr(3);
        ring(c,126,203,79,deadline||pausedSeconds?float(left)/std::max<time_t>(1,timerSpan):1,c.accent);
        c.text(label,52,166,148,52,left<3600?39:28,c.ink,1,true);
        c.text(deadline?tr(L"До ",L"Until ")+formatTime(deadline,L"%H:%M"):pausedSeconds?tr(L"Пауза",L"Paused"):tr(L"Минуты",L"Minutes"),52,217,148,24,13,c.muted,1,true);
        if(!deadline&&!pausedSeconds){
            int presets[]={5,25,45};
            for(int i=0;i<3;i++)c.button(number(presets[i])+tr(L" мин",L" min"),232+i*73.f,127,68,39,[n=presets[i]]{startCountdown(n*60);},minutes==presets[i]);
            c.button(L"−",232,177,49,39,[]{change(L"minutes",std::max(1,minutes-1));});
            c.text(number(minutes)+tr(L" мин",L" min"),282,177,110,39,16,c.ink,1,true);
            c.button(L"+",395,177,51,39,[]{change(L"minutes",std::min(180,minutes+1));});
        }else{
            c.text(tr(L"Длительность",L"Duration"),232,125,214,24,14,c.muted,1,true);
            c.text(duration(timerSpan),232,148,214,35,22,c.ink,1,true);
            c.button(tr(L"Отменить",L"Cancel"),232,186,214,34,[]{deadline=pausedSeconds=timerSpan=0;saveTimer();});
        }
        c.button(deadline?tr(L"Пауза",L"Pause"):pausedSeconds?tr(L"Продолжить",L"Resume"):tr(L"Запустить",L"Start"),232,232,214,48,pauseCountdown,true);
    }else if(clockTool==1){
        c.text(duration(watchSaved+(watchStart?now-watchStart:0)),22,119,428,91,61,c.ink,1,true);
        c.button(watchStart?tr(L"Пауза",L"Pause"):tr(L"Старт",L"Start"),55,232,176,49,[now]{
            if(watchStart){watchSaved+=now-watchStart;watchStart=0;}else watchStart=now;
        },true);
        c.button(tr(L"Сбросить",L"Reset"),241,232,176,49,[]{watchStart=watchSaved=0;});
    }else{
        c.text(formatTime(nextAlarm(now,alarmMinute),L"%H:%M"),26,116,221,81,55,c.ink,1,true);
        for(int i=0;i<4;i++){
            int step=std::array<int,4>{-60,-1,1,60}[i];
            c.button((step>0?L"+":L"")+number(step),27+i*54.f,211,49,39,[step]{
                change(L"minute",(alarmMinute+step+1440)%1440);if(alarm)schedule();
            });
        }
        c.button(daily?tr(L"Каждый день",L"Daily"):tr(L"Один раз",L"Once"),258,134,186,42,[]{change(L"daily",!daily);});
        c.button(alarm?tr(L"Выключить",L"Disable"):tr(L"Включить",L"Enable"),258,191,186,57,[]{
            if(alarm){alarm=0;cfg.set(L"alarm",0);}else schedule();
        },alarm!=0);
        c.text(alarm?formatTime(alarm,L"%d.%m   ·   %H:%M"):tr(L"Будильник выключен",L"Alarm is off"),25,267,420,28,14,c.muted,0,true);
    }
}
inline void focusView(Canvas& c){
    c.text(L"\xE708",21,77,69,67,31,c.accent,2,true);
    c.text(tr(L"Не беспокоить",L"Do not disturb"),97,78,341,37,25,c.ink,1);
    c.text(!dnd?tr(L"Уведомления включены",L"Alerts enabled"):quietUntil?tr(L"Тишина до ",L"Quiet until ")+formatTime(quietUntil,L"%H:%M"):tr(L"Без ограничения",L"Until disabled"),98,115,336,27,15,c.muted);
    for(int i=0;i<3;i++){
        auto n=std::array<int,3>{15,30,60}[i];
        c.button(number(n)+tr(L" мин",L" min"),24+i*144.f,161,136,47,[n]{quietFor(n);});
    }
    c.button(dnd?tr(L"Вернуть уведомления",L"Resume alerts"):tr(L"До отключения",L"Until disabled"),24,220,424,45,[]{quietFor(dnd?0:-1);},true);
    c.text(tr(L"Только остров. Таймеры и будильники продолжат работать.",L"Island only. Timers and alarms still work."),20,271,432,28,12,c.muted,0,true);
}
inline void summaryView(Canvas& c){
    c.text(tr(L"Сегодня",L"Today"),25,68,240,45,28,c.ink,1);
    c.button(summaryEnabled?tr(L"Отключить",L"Disable"):tr(L"Включить",L"Enable"),298,74,148,36,[]{
        if(summaryEnabled)dayLog.persist();
        change(L"summary",!summaryEnabled);
    },summaryEnabled);
    if(!summaryEnabled){
        c.text(tr(L"Сводка за день выключена",L"Daily summary is off"),20,147,432,43,21,c.ink,1,true);
        c.text(tr(L"Локальные счётчики без имён программ и треков",L"Local totals without application or track names"),21,193,430,34,14,c.muted,0,true);return;
    }
    Str labels[]={tr(L"МУЗЫКА",L"MUSIC"),tr(L"ТИШИНА",L"QUIET"),tr(L"ИГРЫ",L"GAMES"),tr(L"ТАЙМЕРЫ",L"TIMERS")};
    Str values[]={duration(dayLog.music),duration(dayLog.focus),duration(dayLog.gamesTime),number(dayLog.completed)};
    for(int i=0;i<4;i++){
        float x=24+i%2*216.f,y=124+i/2*68.f;c.box(x,y,209,61,15,c.ink,.065f);
        c.text(labels[i],x+15,y+4,180,22,11,c.muted,1);c.text(values[i],x+14,y+21,177,34,23,c.ink,1);
    }
    c.text(tr(L"Треков за день  ·  ",L"Tracks today  ·  ")+number(dayLog.songs),26,266,280,34,14,c.muted);
    c.button(tr(L"Сбросить",L"Reset"),318,266,129,34,[]{dayLog.reset();});
}

