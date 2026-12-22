#pragma once
// Данные компактного блока и предпросмотра выбираются по общей маске.
// Для длинного списка меняем группу каждые три секунды, сохраняя ширину.
inline int gameStyle=1,breakIndex{};
inline bool detailed{};
inline Str statName(int i){
    Str names[]={L"FPS",L"Frame ms",L"GPU °C",L"CPU °C",L"GPU %",L"CPU %",L"RAM",L"VRAM MiB",L"Hot Spot",L"1% Low",L"AVG FPS",tr(L"Время",L"Time")};
    return names[i];
}
inline Str statValue(int i){
    auto& s=data.system;
    if(!monitoring&&i>=2&&i<=8)return L"—";
    switch(i){
    case 0:return fps(s.current);
    case 1:return s.graph.empty()?L"—":decimal(s.graph.back());
    case 2:return metric(s.edge,L"°");
    case 3:return metric(s.cpuHeat,L"°");
    case 4:return metric(s.gpu);
    case 5:return metric(s.cpu);
    case 6:return metric(s.ram);
    case 7:return metric(s.vram,L"");
    case 8:return metric(s.hot,L"°");
    case 9:return fps(s.low);
    case 10:return fps(s.average);
    default:return s.game?duration(time(nullptr)-s.start):L"—";
    }
}
inline void gameStrip(Canvas& c,float x,float y,float width){
    std::vector<int> chosen;
    for(int i=0;i<12;i++)if(gameMask&(1<<i))chosen.push_back(i);
    if(chosen.empty())return;
    size_t start=(GetTickCount64()/3000%((chosen.size()+2)/3))*3;
    unsigned color=gameStyle==0?0xff6473:gameStyle==2?0x5dffec:c.ink;
    if(gameStyle==2)c.box(x+3,y+1,width-9,32,15,color,.65f,true);
    int count=int(std::min<size_t>(3,chosen.size()-start));
    float step=(width-12)/count;
    for(int j=0;j<count;j++){
        int id=chosen[start+j];
        float left=x+5+j*step;
        if(j)c.line(left,y+6,left,y+28,c.ink,1,.2f);
        c.text(statName(id),left,y+1,step,13,10,c.muted,1,true);
        c.text(statValue(id),left,y+13,step,19,13,color,1,true);
    }
}
inline void gameScreen(Canvas& c){
    c.box(14,63,394,71,19,0x401c70);
    c.target->PushAxisAlignedClip(RectF(14,63,408,134),D2D1_ANTIALIAS_MODE_ALIASED);
    c.flare(32,99,340,122,0xeb1744,.62f);c.target->PopAxisAlignedClip();
    c.text(tr(L"Режим игры",L"Game mode"),29,74,250,27,16,0xffffff,1);
    c.text(tr(L"FPS, нагрузка и время игровой сессии",L"FPS, hardware load and play time"),29,99,306,21,12,0xffe6fa);
    c.box(353,87,39,23,12,games?0x40b8a1:0x826299);
    c.box(games?371.f:356.f,90,17,17,9,0xffffff);
    c.hit(335,67,70,62,[]{change(L"gaming",!games);});
    c.text(tr(L"Оформление в игре",L"Game appearance"),16,143,300,29,13,c.ink,1);
    for(int i=0;i<3;i++){
        float x=15+i*133.f;
        c.box(x,173,125,66,16,c.ink,.09f);
        c.box(x+7,182,111,25,13,0x090b11);
        unsigned rgb=i==0?0xff5160:i==1?0xffffff:0x51ffed;
        if(i==2){c.flare(x+63,194,61,23,rgb,.25f);c.box(x+7,182,111,25,13,rgb,.87f,true);}
        c.text(fps(data.system.current)+L" FPS",x,182,125,25,12,rgb,1,true);
        c.text(i==0?tr(L"Красный",L"Red"):i==1?tr(L"Обычный",L"Normal"):tr(L"Неон",L"Neon"),x,209,125,27,12,c.ink,1,true);
        if(gameStyle==i)c.box(x-1,172,127,68,16,c.accent,1,true);
        c.hit(x,173,125,66,[i]{change(L"gameStyle",i,true);});
    }
    c.text(tr(L"В острове во время игры",L"Compact game metrics"),16,247,270,28,13,c.ink,1);
    pill(c,tr(L"Профили",L"Profiles"),312,248,94,25,[]{section=9;settings();});
    c.box(14,278,394,43,15,c.ink,.06f);gameStrip(c,32,282,360);
    for(int i=0;i<12;i++){
        float x=14+i%4*100.f,y=330+i/4*33.f;
        c.button(statName(i),x,y,94,28,[i]{change(L"gameMask",gameMask^(1<<i),true);},gameMask&(1<<i));
    }
    c.text(tr(L"Перерыв",L"Break reminder"),17,435,154,31,13,c.ink);
    for(int i=0;i<4;i++)pill(c,i?number(30+30*i)+tr(L" м",L" m"):tr(L"Нет",L"Off"),171+i*60.f,435,57,30,[i]{change(L"break",i);},breakIndex==i);
    auto& s=data.system;
    c.box(14,478,394,39,13,c.ink,.065f);
    c.text(!games?tr(L"Режим игры выключен",L"Game mode is off"):s.game?s.app:tr(L"Ожидание игры",L"Waiting for a game"),26,478,250,39,13,c.ink,1);
    pill(c,s.game?tr(L"Детали",L"Details"):tr(L"История",L"History"),290,483,105,29,[]{if(gameView)selectPage(14);else{section=8;settings();}});
    if(s.game){
        c.text(duration(time(nullptr)-s.start),22,535,115,48,18,c.ink,3);
        c.text(fps(s.current)+L" FPS",148,535,116,48,17,c.accent,1);
        c.text(L"1%   "+fps(s.low),275,535,123,48,15,c.ink,1);
        c.text(s.etw?L"DXGI / ETW":tr(L"Источник FPS · PresentMon CSV",L"FPS source · PresentMon CSV"),22,586,373,23,12,c.muted);
    }
}
inline void networkScreen(Canvas& c){
    auto& n=data.network;
    c.text(n.name.empty()?tr(L"Нет адаптера",L"No adapter"):n.name,20,68,284,35,18,c.ink,1);
    pill(c,tr(L"Параметры",L"Options"),312,70,92,32,[]{section=15;settings();});
    for(int i=0;i<2;i++){
        float x=15+i*201.f;
        c.box(x,118,191,73,16,c.ink,.07f);
        c.text(i?tr(L"↑  Отправка",L"↑  Upload"):tr(L"↓  Получение",L"↓  Download"),x+14,124,165,25,12,c.muted);
        c.text(n.name.empty()?L"—":rate(i?n.up:n.down),x+14,148,173,35,19,i?0x679fff:0x38ba94,1);
    }
    networkGraph(c,21,208,377,94);
    c.text(tr(L"Порог активности",L"Activation threshold"),19,321,190,33,13,c.ink);
    c.text(number(networkThreshold)+L" KB/s",226,321,167,33,14,c.accent,1,true);
    pill(c,tr(L"В капсуле",L"Compact indicator"),16,362,193,35,[]{change(L"netBlock",!networkBlock);},networkBlock);
    pill(c,unitName(rateUnit),215,362,191,35,[]{change(L"rateUnit",(rateUnit+1)%4);});
}
