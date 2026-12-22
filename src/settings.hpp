#pragma once
#include "island.hpp"
#include "bridge.hpp"
namespace island::v1 {
inline bool startup(bool toggle=false){
    HKEY key{}; if(RegCreateKeyExW(HKEY_CURRENT_USER,LR"(Software\Microsoft\Windows\CurrentVersion\Run)",0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&key,nullptr))return false;
    bool exists=RegQueryValueExW(key,L"JarvisIsland",nullptr,nullptr,nullptr,nullptr)==ERROR_SUCCESS;
    if(toggle){
        wchar_t path[MAX_PATH]{};GetModuleFileNameW(nullptr,path,MAX_PATH);Str cmd=L"\""+Str(path)+L"\"";
        if(exists)RegDeleteValueW(key,L"JarvisIsland");
        else RegSetValueExW(key,L"JarvisIsland",0,REG_SZ,reinterpret_cast<BYTE*>(cmd.data()),DWORD((cmd.size()+1)*2));
    }
    RegCloseKey(key);return exists;
}
inline void refresh(){
    auto get=[](Str key,int def,int max,bool local=false){
        auto value=cfg.get(key,def,max);
        return int(local&&!profile.empty()?cfg.get(key,value,max,profile):value);
    };
    english=get(L"en",0,1); position=get(L"position",1,7,true);dockHeight=get(L"dockHeight",500,1000);monitorIndex=get(L"screen",0,32);
    theme=get(L"skin",6,16,true);
    for(int i=0;i<3;i++)motion[i]=get(motionKey(i,theme),0,11);
    networkEnabled=get(L"network",1,1);networkPeriod=std::max(250,get(L"netPeriod",1000,5000));
    networkThreshold=get(L"threshold",0,10000);rateUnit=get(L"rateUnit",get(L"bytes",0,1),3);
    followQuiet=get(L"syncQuiet",1,1);
    iconMask=get(L"icons",127,127);
    adapter=unsigned(cfg.get(L"adapter",0,UINT_MAX));
    musicBlock=get(L"musicBlock",1,1);gameBlock=get(L"gameBlock",1,1);timerBlock=get(L"timerBlock",1,1);
    networkBlock=get(L"netBlock",0,1);priority=get(L"priority",0,2);bounce=get(L"bounce",20,100);opacity=std::max(40,get(L"opacity",100,100,true));
    shine=get(L"shine",85,100);rounding=std::max(10,get(L"radius",32,44));blur=get(L"blur",0,1);
    speed=std::max(25,get(L"speed",100,200));delayIn=get(L"open",130,2000);delayOut=get(L"close",360,3000);
    compactWidth=std::max(70,get(L"compactWidth",82,144));
    musicWidth=std::max(230,get(L"musicWidth",274,420));
    openWidth=std::max(360,get(L"openWidth",422,550));
    // Старые профили наследуют общую скорость и пружину до первой настройки.
    openSpeed=std::max(25,get(L"openSpeed",speed,200));
    closeSpeed=std::max(25,get(L"closeSpeed",speed,200));
    openBounce=get(L"openBounce",bounce,100);closeBounce=get(L"closeBounce",bounce,100);
    speed=std::max(25,get(L"widgetSpeed",speed,200));bounce=get(L"widgetBounce",bounce,100);
    hoverOpen=get(L"hoverOpen",1,1);hoverClose=get(L"hoverClose",1,1);
    saturation=get(L"saturation",95,100);scale=std::max(65,get(L"scale",100,150,true));
    mode=get(L"visual",1,4);mediaEnabled=get(L"media",1,1,true);autoMusic=get(L"follow",0,1);
    monitoring=get(L"monitor",1,1);games=get(L"gaming",1,1);stats=get(L"stats",1,1);
    interval=std::max(1,get(L"interval",2,10,true));metrics=get(L"metrics",0,2,true);
    autoFold=get(L"foldTimer",1,1);summaryEnabled=get(L"summary",0,1);
    quietUntil=cfg.get(L"quietUntil");pausedSeconds=cfg.get(L"pausedSeconds",0,10859);
    timerSpan=cfg.get(L"timerSpan",get(L"minutes",25,180)*60,10859);
    dnd=get(L"dnd",0,1);quietGame=get(L"quiet",1,1,true);timeout=std::max(1,get(L"timeout",5,30));
    clock12=get(L"12h",0,1);daily=get(L"daily",0,1);minutes=get(L"minutes",25,180);timerSeconds=get(L"timerSeconds",0,59);
    alarmMinute=get(L"minute",480,1439);sound=get(L"sound",0,2);deadline=cfg.get(L"deadline");alarm=cfg.get(L"alarm");
    lite=get(L"lite",0,1)||(gameView&&get(L"gameLite",1,1));
    hotkey=get(L"key",0,2);
    if(panel.hwnd){
        UnregisterHotKey(panel.hwnd,1);
        if(!RegisterHotKey(panel.hwnd,1,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,L"IJO"[hotkey]))log("hotkey unavailable");
    }
    tint=theme==4?unsigned(get(L"tint",0x34b6bd,0xffffff)):theme==2?0xa476ff:theme==5?0x8ac9e6:theme==1?0x5788b0:theme==6?0x4fe8ff:systemTint;
    if((!monitoring&&page==2)||(!networkEnabled&&page==13))selectPage(5);
    if(theme>5)tint=accents[theme];
    clockFace=get(L"face",0,9);clockFont=get(L"font",0,35);
    if(faceFamily!=families[clockFont]){faceFamily=families[clockFont];panel.styles.clear();}
    indicator=get(L"indicator",0,8);loadMask=get(L"loads",7,15);
    homeBlock=get(L"homeBlock",0,2);textColor=get(L"textColor",0,9);
    gameMask=get(L"gameMask",13,4095,true);gameStyle=get(L"gameStyle",1,2,true);
    breakIndex=get(L"break",0,3);
    feedbackDuration=get(L"eventDuration",1450,4000);
    if(panel.hwnd)InvalidateRect(panel.hwnd,nullptr,FALSE);
    ++generation;
}
inline void transfer(bool save){
    wchar_t file[MAX_PATH]=L"JarvisIsland.ini";OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=panel.hwnd;dialog.lpstrFilter=L"Jarvis Island\0*.ini\0";dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
    dialog.lpstrDefExt=L"ini"; dialog.Flags=OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|(save?0:OFN_FILEMUSTEXIST);
    if(save){if(GetSaveFileNameW(&dialog))CopyFileW(cfg.file.c_str(),file,FALSE);}
    else if(GetOpenFileNameW(&dialog)){
        std::error_code ec;
        if(fs::file_size(file,ec)>65536)return;
        Config candidate{file};
        if(candidate.read(L"schema")!=L"1" || candidate.file==cfg.file)return;
        if(CopyFileW(file,cfg.file.c_str(),FALSE)){noticeMode=0;cfg.set(L"notifications",0);refresh();}
    }
}
inline void addGame(bool exclude){
    wchar_t file[MAX_PATH]{};OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=panel.hwnd;dialog.lpstrFilter=L"Application\0*.exe\0";dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
    dialog.Flags=OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST;
    if(GetOpenFileNameW(&dialog)){
        Str name=fs::path(file).filename().wstring();
        Str key=exclude?L"exclude":L"games";
        auto list=cfg.read(key);
        if(!listed(list,name))cfg.set(key,list+L";"+name);
        cfg.set(L"selected",name);
    }
}
inline void drawSection(Canvas& c,int group){
    Str labels[]={tr(L"Общие",L"General"),tr(L"Внешний вид",L"Appearance"),tr(L"Динамический остров",L"Island"),
        tr(L"Анимации",L"Motion"),tr(L"Музыка",L"Music"),tr(L"Уведомления",L"Notifications"),
        tr(L"Часы и будильники",L"Clock and alarms"),tr(L"Мониторинг системы",L"System monitor"),
        tr(L"Игровой режим",L"Game mode"),tr(L"Игровые профили",L"Game profiles"),tr(L"Устройства",L"Devices"),
        tr(L"Горячие клавиши",L"Hotkeys"),tr(L"Производительность",L"Performance"),tr(L"Диагностика",L"Diagnostics"),tr(L"О программе",L"About"),tr(L"Сеть",L"Network"),tr(L"Значки острова",L"Island icons"),tr(L"Ширина острова",L"Island width"),tr(L"Открытие и закрытие",L"Opening and closing")};
    c.text(labels[group],278,66,470,40,17,c.muted,1);
    float y=109;
    auto row=[&](Str name,Str value,Action action={},bool on=false){
        c.line(292,y+53,741,y+53,c.ink,1,.08f);c.text(name,289,y,270,51,17,c.ink);
        if(action){
            c.hit(565,y+5,189,41,action);
            float hover=c.animate(565,y,inside(c.hits.back().rect,c.mx,c.my));
            c.box(565,y+5,189,41,14,c.ink,.07f+hover*.08f);
            c.text(value,576,y+4,159,42,16,c.ink,1,!on);
            if(on)c.text(L"⌄",722,y+1,28,40,17,c.muted,1,true);
        }
        else c.text(value,555,y,200,51,14,c.accent,1,true);
        y+=57;
    };
    auto toggle=[&](Str name,Str key,bool value,bool local=false,Action custom={}){
        c.line(292,y+53,741,y+53,c.ink,1,.08f);
        c.text(name,289,y,388,51,17,c.ink);
        c.box(696,y+10,55,31,16,value?c.accent:c.muted,value?1.f:.35f);
        c.box(value?724.f:700.f,y+14,23,23,12,value?c.base:0xffffff);
        if(custom)c.hit(286,y,470,51,custom);
        else c.hit(286,y,470,51,[=]{change(key,!value,local);});
        y+=57;
    };
    auto cycle=[&](Str name,Str key,int value,int max,Str title,bool local=false){
        row(name,title,[=]{change(key,(value+1)%(max+1),local);},true);
    };
    // Подписи копируем в действие, поскольку локальные массивы живут
    // только до конца отрисовки. Выбор сохраняется при отпускании кнопки.
    auto choices=[&](Str name,Str key,int value,const auto& list,bool local=false,Str caption=L""){
        std::vector<Str> entries(std::begin(list),std::end(list));
        row(name,caption.empty()?entries[value]:caption,[=]{
            picker(entries,value,[=](int index){change(key,index,local);});
        },true);
    };
    auto range=[&](Str name,Str key,int value,int low,int high,int step,Str unit,bool local=false){
        c.line(292,y+53,741,y+53,c.ink,1,.08f);c.text(name,289,y,194,51,17,c.ink);
        value=sliderValue(key,value);
        float fill=115.f*(value-low)/std::max(1,high-low);
        c.box(493,y+24,115,5,2,c.ink,.19f);c.box(493,y+24,fill,5,2,c.ink);
        c.box(485+fill,y+18,16,16,8,c.ink);
        c.hit(485,y+4,131,43,[]{});
        slider(c,key,493*.77f-194,115*.77f,low,high,step,[=](int target){change(key,target,local);});
        c.button(L"−",619,y+7,29,37,[=]{change(key,std::max(low,value-step),local);});
        c.text(number(value)+unit,648,y,76,51,15,c.accent,1,true);
        c.button(L"+",725,y+7,29,37,[=]{change(key,std::min(high,value+step),local);});y+=57;
    };
    auto& themes=themeNames;
    Str places[]={tr(L"Слева вверху",L"Top left"),tr(L"По центру вверху",L"Top center"),tr(L"Справа вверху",L"Top right"),
        tr(L"Слева внизу",L"Bottom left"),tr(L"По центру внизу",L"Bottom center"),tr(L"Справа внизу",L"Bottom right"),
        tr(L"Левая грань",L"Left edge"),tr(L"Правая грань",L"Right edge")};
    switch(group){
    case 0:
        toggle(tr(L"Английский язык",L"English"),L"en",english);
        if(previewMode)row(tr(L"Автозапуск",L"Startup"),tr(L"Пробный запуск",L"Preview"));
        else row(tr(L"Автозапуск",L"Start with Windows"),startup()?tr(L"Вкл.",L"On"):tr(L"Выкл.",L"Off"),[]{startup(true);});
        row(tr(L"Настройки",L"Preferences"),tr(L"Экспорт",L"Export"),[]{transfer(true);});
        row(L"",tr(L"Импорт",L"Import"),[]{transfer(false);});
        row(tr(L"По умолчанию",L"Defaults"),tr(L"Сбросить",L"Reset"),[]{
            CopyFileW(cfg.file.c_str(),(home/L"backup.ini").c_str(),FALSE);
            DeleteFileW(cfg.file.c_str());createProfile(cfg.file);cfg.set(L"schema",1);noticeMode=0;pinned=false;refresh();
        });
        row(L"Jarvis Island",tr(L"Завершить",L"Quit"),[]{PostMessageW(panel.hwnd,WM_CLOSE,0,0);});break;
    case 1:
        choices(tr(L"Тема",L"Theme"),L"skin",theme,themes,true);
        range(tr(L"Непрозрачность",L"Opacity"),L"opacity",opacity,40,100,5,L"%",true);
        toggle(tr(L"Размытие DWM",L"DWM blur"),L"blur",blur);
        range(tr(L"Блики",L"Highlights"),L"shine",shine,0,100,5,L"%");
        range(tr(L"Насыщенность",L"Saturation"),L"saturation",saturation,0,100,5,L"%");
        range(tr(L"Скругление",L"Radius"),L"radius",rounding,10,44,2,L"");
        if(theme==4)for(int i=0;i<6;i++){
            unsigned rgb=std::array<unsigned,6>{0xff7099,0x5987ff,0x30bfb1,0xf5a240,0xa079ff,0x94b935}[i];
            float x=288+i*57.f;c.box(x,y+11,40,40,20,rgb);c.hit(x,y+11,40,40,[rgb]{change(L"tint",rgb);});
        }break;
    case 2:
        cycle(tr(L"Приоритет",L"Priority"),L"priority",priority,2,priority==1?tr(L"Игры",L"Games"):priority==2?tr(L"Музыка",L"Music"):tr(L"Таймер",L"Timer"));
        choices(tr(L"Расположение",L"Position"),L"position",position,places,true);
        cycle(tr(L"Монитор",L"Monitor"),L"screen",monitorIndex,std::max(0,int(monitors.size())-1),number(monitorIndex+1));
        range(tr(L"Масштаб",L"Scale"),L"scale",scale,65,150,5,L"%",true);
        toggle(tr(L"Скрывать на полном экране",L"Hide in fullscreen"),L"hideFull",cfg.get(L"hideFull",1));
        toggle(tr(L"Скрывать и в играх",L"Also hide in games"),L"hideGame",cfg.get(L"hideGame"));
        row(tr(L"Закреплять при запуске",L"Pin at startup"),cfg.get(L"pin")?tr(L"Да",L"Yes"):tr(L"Нет",L"No"),[]{pinned=!cfg.get(L"pin");change(L"pin",pinned);});break;
    case 3:{
        int id=motionTheme<0?theme:motionTheme;
        row(tr(L"Для темы",L"For theme"),themeNames[id],[id]{picker({std::begin(themeNames),std::end(themeNames)},id,[](int index){motionTheme=index;});},true);
        Str names[]={tr(L"Авто",L"Auto"),tr(L"Плавно",L"Smooth"),tr(L"Неон",L"Neon"),tr(L"Стекло",L"Glass"),tr(L"Сегменты",L"Steps"),tr(L"Волна",L"Wave"),tr(L"Пружина",L"Spring"),tr(L"Комета",L"Comet"),tr(L"Затвор",L"Shutter"),tr(L"Эхо",L"Echo"),tr(L"Призма",L"Prism"),tr(L"Статика",L"Still")};
        for(int i=0;i<3;i++){
            auto key=motionKey(i,id);int n=int(cfg.get(key,0,11));
            choices(i==0?tr(L"Раскладка",L"Layout"):i==1?tr(L"Громкость",L"Volume"):tr(L"Мьют",L"Mute"),key,n,names,false,n?names[n]:names[0]+L" · "+names[defaultMotion(id)]);
            pill(c,L"▷",494,y-49,42,38,[i,id]{feedback.show(i,69,i==2,L"RU");feedback.preview=id;});
        }
        range(tr(L"Время показа",L"Event duration"),L"eventDuration",feedbackDuration,450,4000,100,L" ms");
        row(tr(L"Эффекты темы",L"Theme effects"),tr(L"Сбросить",L"Reset"),[id]{for(int i=0;i<3;i++)cfg.set(motionKey(i,id),0);refresh();});
        range(tr(L"Отскок блоков",L"Widget bounce"),L"widgetBounce",bounce,0,100,5,L"%");
        range(tr(L"Смена блоков",L"Widget speed"),L"widgetSpeed",speed,25,200,5,L"%");break;}
    case 17:
        range(tr(L"Часы",L"Clock"),L"compactWidth",compactWidth,70,144,2,L"");
        range(tr(L"С музыкой",L"With music"),L"musicWidth",musicWidth,230,420,2,L"");
        range(tr(L"Открытый остров",L"Open island"),L"openWidth",openWidth,360,550,2,L"");
        row(tr(L"Ширина в DIP",L"Width in DIP"),tr(L"Сбросить",L"Reset"),[]{
            cfg.set(L"compactWidth",82);cfg.set(L"musicWidth",274);change(L"openWidth",422);
        });break;
    case 18:
        toggle(tr(L"Открывать при наведении",L"Open on hover"),L"hoverOpen",hoverOpen);
        range(tr(L"Задержка открытия",L"Open delay"),L"open",delayIn,0,2000,10,L" ms");
        range(tr(L"Скорость открытия",L"Open speed"),L"openSpeed",openSpeed,25,200,5,L"%");
        range(tr(L"Отскок открытия",L"Open bounce"),L"openBounce",openBounce,0,100,5,L"%");
        toggle(tr(L"Сворачивать при уходе мыши",L"Close on pointer exit"),L"hoverClose",hoverClose);
        range(tr(L"Задержка закрытия",L"Close delay"),L"close",delayOut,0,3000,10,L" ms");
        range(tr(L"Скорость закрытия",L"Close speed"),L"closeSpeed",closeSpeed,25,200,5,L"%");
        range(tr(L"Отскок закрытия",L"Close bounce"),L"closeBounce",closeBounce,0,100,5,L"%");
        pill(c,tr(L"Проверить",L"Preview"),290,y+6,218,40,[]{
            motionTest=MotionTest::Waiting;motionDue=GetTickCount64()+delayOut;
        },true);
        pill(c,tr(L"Сбросить",L"Reset"),522,y+6,218,40,[]{
            cfg.set(L"openSpeed",100);cfg.set(L"closeSpeed",100);
            cfg.set(L"openBounce",20);cfg.set(L"closeBounce",20);
            cfg.set(L"open",130);cfg.set(L"close",360);
            cfg.set(L"hoverOpen",1);change(L"hoverClose",1);
        });break;
    case 4:{
        toggle(tr(L"Музыка в капсуле",L"Compact music"),L"musicBlock",musicBlock);
        Str modes[]={tr(L"Выкл.",L"Off"),tr(L"Спектр",L"Spectrum"),tr(L"Волна",L"Wave"),tr(L"Полосы",L"Bars"),tr(L"Компактный",L"Compact")};
        toggle(tr(L"Медиасессии",L"Media sessions"),L"media",mediaEnabled,true);
        toggle(tr(L"Переход к музыке",L"Follow playback"),L"follow",autoMusic);
        choices(L"WASAPI Loopback",L"visual",mode,modes);
        row(L"Яндекс Музыка",data.media.yandexReady?tr(L"Подключено",L"Connected"):tr(L"Запустить",L"Launch"),[]{
            wchar_t folder[MAX_PATH]{};
            if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder)))return;
            auto exe=fs::path(folder)/L"Programs"/L"YandexMusic"/L"Яндекс Музыка.exe";
            if(INT_PTR(ShellExecuteW(panel.hwnd,L"open",exe.c_str(),L"--force-renderer-accessibility",nullptr,SW_SHOWNORMAL))<=32)
                mediaResult=-15;
        });break;}
    case 5:
        row(tr(L"Доступ Windows",L"Windows access"),noticeMode==1?tr(L"Отключить",L"Disable"):noticeMode<0?tr(L"Нет доступа",L"Unavailable"):tr(L"Запросить",L"Request"),[]{
            if(noticeMode==1){noticeMode=0;cfg.set(L"notifications",0);clearHistory=true;}else requestAccess();
        });
        toggle(tr(L"Следовать режиму Windows",L"Follow Windows DND"),L"syncQuiet",followQuiet);
        row(tr(L"Не беспокоить в Windows",L"Windows DND"),quietStatus()+L"   ↗",openQuietSettings);
        row(tr(L"Тишина в острове",L"Island silence"),dnd?tr(L"Вкл.",L"On"):tr(L"Выкл.",L"Off"),[]{quietFor(dnd?0:-1);},dnd);
        toggle(tr(L"Тишина в игре",L"Quiet in games"),L"quiet",quietGame,true);
        range(tr(L"Длительность",L"Duration"),L"timeout",timeout,1,30,1,L" s");
        row(tr(L"Фильтр источников",L"Source filter"),tr(L"Сбросить",L"Reset"),[]{cfg.set(L"blocked",L"");});break;
    case 6:{
        const wchar_t* faces[]={L"Digital",L"Seconds",L"Tiles",L"Flip",L"Analog",L"Orbits",L"Neon",L"Invert",L"Shadow",L"Line"};
        choices(tr(L"Вид часов",L"Clock style"),L"face",clockFace,faces);
        choices(tr(L"Шрифт",L"Font"),L"font",clockFont,families);
        toggle(tr(L"Свернуть при старте",L"Fold on timer start"),L"foldTimer",autoFold);
        toggle(tr(L"Таймер в капсуле",L"Compact timer"),L"timerBlock",timerBlock);
        toggle(tr(L"12-часовой формат",L"12-hour format"),L"12h",clock12);
        range(tr(L"Таймер",L"Timer"),L"minutes",minutes,0,180,1,L" min");
        row(tr(L"Будильник",L"Alarm"),formatTime(nextAlarm(time(nullptr),alarmMinute),L"%H:%M"));
        for(int step:{-60,-1,1,60}){float x=step==-60?285.f:step==-1?400.f:step==1?515.f:630.f;
            c.button((step>0?L"+":L"")+number(step),x,y,104,39,[step]{change(L"minute",(alarmMinute+step+1440)%1440);if(alarm)schedule();});}
        y+=48;toggle(tr(L"Каждый день",L"Daily"),L"daily",daily);
        cycle(tr(L"Системный звук",L"System sound"),L"sound",sound,2,number(sound+1));break;}
    case 7:{
        const wchar_t* kinds[]={L"Rings",L"Bold",L"Dots",L"Bars",L"Line",L"Glow",L"Fill",L"Pulse",L"Tiles"};
        choices(tr(L"Индикаторы",L"Indicators"),L"indicator",indicator,kinds);
        for(int i=0;i<4;i++){
            int bit=1<<i;
            row(std::array{L"CPU",L"GPU",L"RAM",L"VRAM"}[i],loadMask&bit?tr(L"Вкл.",L"On"):tr(L"Выкл.",L"Off"),[bit]{change(L"loads",loadMask^bit);},loadMask&bit);
        }
        toggle(tr(L"Счётчики Windows",L"Windows counters"),L"monitor",monitoring);
        range(tr(L"Интервал",L"Interval"),L"interval",interval,1,10,1,L" s",true);
        row(L"GPU / Hot Spot",metric(data.system.edge,L"°")+L" / "+metric(data.system.hot,L"°"));break;}
    case 8:
        toggle(tr(L"DXGI через ETW",L"DXGI via ETW"),L"trace",cfg.get(L"trace",1));
        toggle(tr(L"Игра в капсуле",L"Compact game"),L"gameBlock",gameBlock);
        toggle(tr(L"Обнаружение игр",L"Game detection"),L"gaming",games);
        toggle(tr(L"История сессий",L"Session history"),L"stats",stats);
        row(tr(L"История",L"History"),tr(L"Очистить",L"Clear"),[]{DeleteFileW((home/L"sessions.tsv").c_str());});
        cycle(tr(L"Показатели",L"Metrics"),L"metrics",metrics,2,metrics==0?tr(L"Все",L"All"):metrics==1?L"FPS":L"CPU / GPU",true);
        row(tr(L"Пропускать клики",L"Click through"),pass?L"✓":L"—",[]{setPass(!pass);});
        row(L"sessions.tsv",tr(L"Открыть журнал",L"Open log"),[]{
            auto file=home/L"sessions.tsv";if(fs::exists(file)){
                wchar_t folder[MAX_PATH]{};GetSystemDirectoryW(folder,MAX_PATH);
                ShellExecuteW(nullptr,L"open",(fs::path(folder)/L"notepad.exe").c_str(),(L"\""+file.wstring()+L"\"").c_str(),nullptr,SW_SHOW);
            }
        });break;
    case 9:{
        auto app=cfg.read(L"selected",L"FortniteClient-Win64-Shipping.exe");
        row(tr(L"Добавить игру",L"Add game"),tr(L"Выбрать EXE",L"Choose EXE"),[]{addGame(false);});
        row(tr(L"Исключить",L"Exclude"),tr(L"Выбрать EXE",L"Choose EXE"),[]{addGame(true);});
        static bool advanced=false;
        row(tr(L"Профиль",L"Profile"),app,[app]{
            auto list=cfg.read(L"games")+L";";auto pos=list.find(app+L";");
            auto begin=pos==Str::npos?0:pos+app.size()+1;if(begin>=list.size())begin=0;
            cfg.set(L"selected",list.substr(begin,list.find(L';',begin)-begin));
        });
        row(tr(L"Параметры",L"Options"),advanced?tr(L"Основные",L"Basic"):tr(L"Дополнительно",L"Advanced"),[]{advanced=!advanced;});
        if(advanced){
            auto numberField=[&](Str key,Str label,int def,int low,int high,int step){
                int v=std::max(low,int(cfg.get(key,def,high,app)));
                row(label,number(v),[=]{cfg.set(key,v+step>high?low:v+step,app);refresh();});
            };
            numberField(L"metrics",tr(L"Все / FPS / Датчики",L"All / FPS / Sensors"),0,0,2,1);
            numberField(L"interval",tr(L"Интервал, с",L"Interval, s"),2,1,10,1);
            numberField(L"opacity",tr(L"Непрозрачность, %",L"Opacity, %"),90,40,100,5);
            numberField(L"scale",tr(L"Масштаб, %",L"Scale, %"),100,65,150,5);
            break;
        }
        auto local=[&](Str label,Str key,int def,int max,Str* variants=nullptr){
            int v=int(cfg.get(key,def,max,app));
            row(label,variants?variants[v]:number(v),[=]{cfg.set(key,(v+1)%(max+1),app);refresh();});
        };
        local(tr(L"Автоматически",L"Automatic"),L"auto",1,1);
        local(tr(L"Позиция",L"Position"),L"position",position,7,places);
        local(tr(L"Тема",L"Theme"),L"skin",theme,16,themes);
        c.button(tr(L"Тишина",L"Quiet"),272,y,239,42,[app]{cfg.set(L"quiet",!cfg.get(L"quiet",1,1,app),app);refresh();},cfg.get(L"quiet",1,1,app)!=0);
        c.button(tr(L"Музыка",L"Music"),524,y,242,42,[app]{cfg.set(L"media",!cfg.get(L"media",1,1,app),app);refresh();},cfg.get(L"media",1,1,app)!=0);break;}
    case 10:{
        static size_t selected=0;
        bridge.enabled=true;
        std::vector<Device> devices;
        {std::lock_guard lock(bridge.guard);devices=bridge.devices;}
        if(devices.empty()){row(L"Jarvis Display Control",tr(L"Нет сервера JDC/1",L"No JDC/1 server"));break;}
        auto d=devices[selected%devices.size()];
        row(tr(L"Устройство",L"Device"),d.name,[]{++selected;});
        row(L"JDC/1",d.online?tr(L"В сети",L"Online"):tr(L"Отключено",L"Offline"));
        if(!d.online)break;
        auto controlValue=[&](Str key,Str label,int value){
            if(value<0)return;
            row(label,metric(value));
            for(int step:{-5,5})c.button(step<0?L"−":L"+",step<0?425.f:475.f,y-49,42,35,[=]{
                bridge.send(L"SET\t"+d.id+L"\t"+key+L"\t"+number(std::clamp(value+step,0,100)));
            });
        };
        controlValue(L"brightness",tr(L"Яркость",L"Brightness"),d.brightness);
        controlValue(L"volume",tr(L"Громкость",L"Volume"),d.volume);
        if(d.mute>=0)row(tr(L"Без звука",L"Mute"),d.mute?L"✓":L"—",[=]{bridge.send(L"SET\t"+d.id+L"\tmute\t"+number(!d.mute));});
        if(!d.inputs.empty())row(tr(L"Вход",L"Input"),d.input,[=]{
            auto it=std::find(d.inputs.begin(),d.inputs.end(),d.input);
            bridge.send(L"SET\t"+d.id+L"\tinput\t"+(it==d.inputs.end()||++it==d.inputs.end()?d.inputs.front():*it));
        });
        break;}
    case 11:
        cycle(tr(L"Скрыть остров",L"Hide island"),L"key",hotkey,2,Str(L"Ctrl + Alt + Shift + ")+L"IJO"[hotkey]);
        row(tr(L"Пропуск кликов",L"Click through"),L"Ctrl + Alt + Shift + P");
        row(tr(L"Настройки",L"Settings"),L"Ctrl + Alt + Shift + S");
        row(tr(L"Закрепить",L"Pin"),L"Ctrl + Alt + Shift + U");break;
    case 12:
        toggle(tr(L"Облегчённый режим",L"Lightweight mode"),L"lite",cfg.get(L"lite"));
        toggle(tr(L"Экономия в игре",L"Lightweight in games"),L"gameLite",cfg.get(L"gameLite",1));break;
    case 13:
        row(L"Direct2D",number(GetDpiForWindow(panel.hwnd))+L" DPI");
        row(tr(L"Профиль пользователя",L"User folder"),tr(L"Открыть",L"Open"),[]{ShellExecuteW(nullptr,L"open",home.c_str(),nullptr,nullptr,SW_SHOW);});
        row(L"WASAPI",data.sound?L"PCM":L"—");break;
    case 15:{
        toggle(tr(L"Сетевой монитор",L"Network monitor"),L"network",networkEnabled);
        toggle(tr(L"Показывать на острове",L"Compact indicator"),L"netBlock",networkBlock);
        Str units[]={unitName(0),unitName(1),unitName(2),unitName(3)};
        choices(tr(L"Единицы скорости",L"Speed units"),L"rateUnit",rateUnit,units);
        range(tr(L"Порог (0 — всегда)",L"Threshold (0 = always)"),L"threshold",networkThreshold,0,10000,32,L" KB/s");
        range(tr(L"Интервал",L"Interval"),L"netPeriod",networkPeriod,250,5000,250,L" ms");
        row(tr(L"Адаптер",L"Adapter"),adapter?data.network.name:tr(L"Авто",L"Auto"),[]{
            auto& list=data.network.adapters;
            auto it=std::find_if(list.begin(),list.end(),[](auto& pair){return pair.first==adapter;});
            if(adapter==0)it=list.begin();else if(it!=list.end())++it;
            change(L"adapter",it==list.end()?0:it->first);
        });
        row(data.network.name,rate(data.network.down));
        networkGraph(c,286,522,458,50);break;}
    case 16:{
        Str names[]={tr(L"Часы",L"Clock"),tr(L"Уведомления",L"Notifications"),tr(L"Система",L"System"),tr(L"Сеть",L"Network"),tr(L"Устройства",L"Devices"),tr(L"Игра",L"Game"),tr(L"Дизайн",L"Design")};
        for(int i=0;i<7;i++){
            int bit=1<<i;
            toggle(names[i],L"",bool(iconMask&bit),false,[bit]{change(L"icons",iconMask^bit);});
        }
        break;}
    case 14:row(L"Jarvis Island",ISLAND_VERSION);row(tr(L"Лицензия",L"License"),L"MIT");row(L"Windows 11",L"x64  ·  C++20");break;
    }
}
}
