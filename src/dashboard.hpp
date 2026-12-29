#pragma once
// Единая система координат в DIP. Пересчитываем и указатель, и все
// созданные внутри блока зоны ввода обратно в пространство окна.
template<class F> void region(Canvas& c,float scaleBy,float x,float y,F render,float clipTop=0){
    float px=c.mx,py=c.my;
    c.mx=(px-x)/scaleBy;c.my=(py-y)/scaleBy;
    auto first=c.hits.size();
    Matrix3x2F parent;
    c.target->GetTransform(&parent);
    c.target->SetTransform(Matrix3x2F::Scale(scaleBy,scaleBy)*Matrix3x2F::Translation(x,y)*parent);
    render();
    c.target->SetTransform(parent);
    c.mx=px;c.my=py;
    for(size_t i=first;i<c.hits.size();++i){
        auto& r=c.hits[i].rect;
        r=RectF(x+r.left*scaleBy,std::max(clipTop,y+r.top*scaleBy),x+r.right*scaleBy,y+r.bottom*scaleBy);
    }
}
inline void pill(Canvas& c,Str label,float x,float y,float width,float height,Action action,bool selected,int icon){
    c.hit(x,y,width,height,action);
    auto over=c.animate(x,y,inside(c.hits.back().rect,c.mx,c.my));
    if(selected)c.flare(x+width/2,y+height/2,width*.79f,height*.91f,c.accent,.21f);
    c.box(x,y,width,height,height/2,c.ink,selected?1:.064f+.085f*over);
    c.text(label,x,y,width,height,icon?icon:12,selected?c.base:c.ink,icon?2:1,true);
}
inline int clockFace{},clockFont{},indicator{},loadMask=7,homeBlock{},textColor{};
inline const wchar_t* families[]={L"Segoe UI",L"Consolas",L"Georgia",L"Arial",L"Bahnschrift",L"Trebuchet MS",L"Cascadia Mono",L"Calibri",L"Cambria",L"Candara",L"Century Gothic",L"Corbel",L"Courier New",L"Franklin Gothic Book",L"Lucida Console",L"Tahoma",L"Times New Roman",L"Verdana",L"Arial Black",L"Arial Narrow",L"Book Antiqua",L"Bookman Old Style",L"Cascadia Code",L"Century Schoolbook",L"Comic Sans MS",L"Constantia",L"Franklin Gothic Medium",L"Gabriola",L"Impact",L"Lucida Sans Unicode",L"Palatino Linotype",L"Segoe Print",L"Segoe UI Light",L"Sitka Display",L"Sylfaen",L"Segoe UI Variable Text"};
inline void face(Canvas& c,float x,float y,float width,float h){
    auto now=time(nullptr);
    auto value=formatTime(now,clock12?L"%I:%M %p":clockFace==1?L"%H:%M:%S":L"%H:%M");
    int size=clock12||clockFace==1?29:44;
    if(clockFace==2||clockFace==3){
        float w=width/value.size();
        for(size_t i=0;i<value.size();i++){
            float left=x+w*i;
            if(iswdigit(value[i]))c.box(left,y+4,w-2,h-8,6,c.ink,.12f);
            c.text(Str(1,value[i]),left,y,w,h,int(w*.93f),c.ink,3,true);
            if(clockFace==3)c.line(left,y+h/2,left+w-2,y+h/2,c.base,1.6f);
        }
    }else if(clockFace==4||clockFace==5){
        tm t{};localtime_s(&t,&now);
        float cx=x+25,cy=y+h/2;
        if(clockFace==5){
            ring(c,cx,cy,20,t.tm_sec/60.f,c.accent);
            ring(c,cx,cy,13,t.tm_min/60.f,c.ink);
            ring(c,cx,cy,6,(t.tm_hour%12)/12.f,0xb093ff);
        }else{
            c.box(x+3,cy-22,44,44,22,c.ink,.14f);
            auto hand=[&](float a,float len,unsigned rgb){c.line(cx,cy,cx+sinf(a)*len,cy-cosf(a)*len,rgb,2);};
            hand((t.tm_hour+t.tm_min/60.f)*.523599f,12,c.ink);hand(t.tm_min*.10472f,18,c.accent);
        }
        c.text(value,x+56,y,width-56,h,clock12?19:27,c.ink,3);
    }else{
        if(clockFace==6)c.flare(x+60,y+h/2,104,39,c.accent,.54f);
        if(clockFace==7)c.box(x,y+3,width,h-6,12,c.ink);
        if(clockFace==8)c.text(value,x+2,y+2,width,h,size,c.accent,3);
        if(clockFace==9)c.line(x,y+h-2,x+width,y+h-2,c.accent,2);
        c.text(value,x,y,width,h,size,clockFace==7?c.base:clockFace==6?c.accent:c.ink,3,clockFace==7);
    }
}
inline void loads(Canvas& c){
    auto& s=data.system;
    int values[]={s.cpu,s.gpu,s.ram,s.vram};
    const wchar_t* labels[]={L"CPU",L"GPU",L"RAM",L"VRAM"};
    unsigned colors[]={c.ink,0x83aaff,0xbca1ff,0x60edc9};
    float x=380;
    for(int i=3;i>=0;i--)if(loadMask&(1<<i)){
        int v=values[i];float f=std::clamp(v/100.f,0.f,1.f);
        unsigned color=colors[i];
        if(i==3||indicator==8)c.box(x-22,73,44,37,11,color,.12f);
        else if(indicator==0||indicator==1){
            c.box(x-20,70,40,40,20,c.ink,.075f);
            ring(c,x,90,indicator?14.f:18.f,f,color,indicator?5.f:3.f);
        }else if(indicator==2||indicator==3){
            for(int j=0;j<7;j++){
                float h=indicator==2?4.f:3+j*1.1f;
                c.box(x-20+j*6,110-h,4,h,2,color,j<f*7?1:.14f);
            }
        }else if(indicator==4||indicator==5){
            c.box(x-19,104,38,4,2,c.ink,.14f);c.box(x-19,104,38*f,4,2,color);
            if(indicator==5)c.flare(x-19+38*f,106,14,9,color,.79f);
        }else if(indicator==6)c.box(x-19,109-f*37,38,f*37,5,color,.29f);
        else c.box(x-16,74,32,32,16,color,.08f+f*.42f);
        c.text(metric(v,L""),x-22,76,44,27,12,c.ink,1,true);
        c.text(labels[i],x-24,111,48,19,10,c.muted,1,true);x-=49;
    }
}
// Вертикальный бегунок сохраняет смещение места захвата. Нажатие
// вне бегунка перемещает его середину к указателю.
template<class T> void scrollBar(Canvas& c,float x,float y,float height,float visible,T& offset,T limit,float displayed=-1){
    if(limit<=0)return;
    float thumb=std::max(28.f,height*visible/(visible+limit));
    // При плавной прокрутке ползунок следует за видимой строкой,
    // даже если индекс конечной строки уже изменился.
    float path=height-thumb,top=y+path*(displayed<0?float(offset):displayed)/limit;
    c.hit(x-7,y,14,height,[]{});
    c.hits.back().scrub=[=,&offset,grab=-1.f](float,float py,bool)mutable{
        if(grab<0)grab=py>=top&&py<top+thumb?py-top:thumb/2;
        float value=std::clamp((py-y-grab)/path,0.f,1.f)*limit;
        if constexpr(std::is_integral_v<T>)offset=T(std::round(value));
        else offset=value;
    };
    float width=inside(c.hits.back().rect,c.mx,c.my)?6.f:4.f;
    c.box(x-1,y,2,height,1,c.ink,.08f);
    c.box(x-width/2,top,width,thumb,width/2,c.ink,.48f);
}
// Движение меняет только предпросмотр. Медленная запись настройки,
// перемотка или запрос монитору выполняются один раз на отпускание.
template<class F> void slider(Canvas& c,Str key,float left,float width,int low,int high,int step,F commit){
    c.hits.back().scrub=[=](float x,float,bool release){
        float f=std::clamp((x-left)/width,0.f,1.f);
        previewKey=key;
        previewValue=f==1?high:std::clamp(low+int(std::round(f*(high-low)/step))*step,low,high);
        if(release)commit(previewValue);
    };
}
#include "playlist.hpp"
// Область между значком и шкалой оставляем проходимой. Захват мыши
// удерживает слайдер при выходе за край до отпускания левой кнопки.
struct VolumeBubble {
    bool open{},dragging{};
    int pending=-1;
    ULONGLONG hideAt{},settleAt{};
    Spring opacity;
    static bool onTrack(float x,float y){return x>=211&&x<=352&&y>=174&&y<=210;}
    void reveal(ULONGLONG now){open=true;hideAt=now+260;}
    void move(float x,ULONGLONG now){
        int next=std::clamp(int(std::lround((x-219)*100/126)),0,100);
        if(next!=pending)requestVolume(next);
        pending=next;settleAt=now+350;
    }
    bool update(ULONGLONG now,double dt,bool enabled,float x,float y){
        if(!enabled){*this={};return false;}
        if(inside(RectF(285,243,319,279),x,y)||dragging||
            (open&&(inside(RectF(165,165,404,217),x,y)||inside(RectF(282,212,322,251),x,y))))reveal(now);
        if(now>=hideAt)open=false;
        if(!dragging&&now>=settleAt)pending=-1;
        double old=opacity.x;
        return opacity.step(open,dt,1.9,.05)||old!=opacity.x;
    }
};
inline VolumeBubble volumeBar;
inline void homeView(Canvas& c){
    wchar_t date[80]{};
    GetDateFormatEx(english?L"en-US":L"ru-RU",0,nullptr,L"dddd, d MMMM",date,80,nullptr);
    face(c,22,61,174,52);
    c.text(date,22,112,192,21,12,c.muted);
    c.hit(18,62,182,72,[]{selectPage(1);});
    if(!homeBlock&&monitoring)loads(c);
    else if(homeBlock==1)c.text(duration(deadline?std::max<time_t>(0,deadline-time(nullptr)):pausedSeconds?pausedSeconds:minutes*60+timerSeconds),212,66,182,59,26,c.accent,3,true);
    else c.text(formatTime(time(nullptr),L"%d.%m.%Y"),211,68,191,55,22,c.muted,3,true);
    c.hit(211,64,191,68,[]{selectPage(!homeBlock&&monitoring?2:1);});
    c.box(14,145,394,147,18,c.light?0xffffff:0x151a22,c.light?.7f:.65f);
    c.box(14,145,394,147,18,c.ink,.05f,true);
    if(!mediaEnabled){
        pill(c,tr(L"Включить плеер",L"Enable player"),105,199,212,40,[]{change(L"media",1,true);});return;
    }
    auto& m=data.media;
    if(!m.connected){
        pill(c,tr(L"Треки и файлы",L"Tracks and files"),105,159,212,34,[]{showList(1);});
        c.text(tr(L"Быстрый таймер",L"Quick timer"),32,198,358,23,13,c.muted,1,true);
        for(int i=0;i<4;i++){
            int n=std::array{5,10,15,30}[i];
            pill(c,number(n)+tr(L" мин",L" min"),38+i*88.f,233,81,36,[n]{
                clockTool=0;selectPage(1);if(!deadline&&!pausedSeconds)startCountdown(60*n);
            });
        }
        return;
    }
    if(m.art)c.flare(67,190,103,63,m.art->color,.19f);
    auto alpha=c.alpha;
    if(m.playing)c.alpha*=.25f+.75f*float(activity.trackFade.x);
    c.cover(m.art,27,156,50);
    c.text(m.title.empty()?tr(L"Нет медиасессии",L"No media session"):m.title,90,158,296,24,16,c.ink,1);
    c.text(m.artist+(m.artist.empty()?L"":L" · ")+(m.source.empty()?L"Windows":m.source),90,182,245,21,13,c.muted);
    c.alpha=alpha;
    c.hit(26,153,366,56,[]{showList(0);});
    drawAudio(c,341,192,48,16,mode==4?6:14);
    auto stamp=[](double t){auto str=duration(int(t));return t<3600?str.substr(t<600?4:3):str;};
    bool valid=m.length>0&&m.length<2147483647.;
    double at=valid?std::clamp(m.position,0.,m.length):0;
    if(valid&&previewKey==L"seek")at=m.length*previewValue/100.;
    float left=valid&&m.length>=3600?82.f:60.f,len=422-2*left;
    c.text(stamp(at),22,211,left-23,24,11,c.ink,1,true);
    c.text(valid?stamp(m.length):L"—",422-left,211,left-20,24,11,c.ink,1,true);
    c.box(left,221,len,4,2,c.ink,.17f);
    if(valid)c.box(left,221,len*float(at/m.length),4,2,c.ink);
    if(valid&&m.seek){
        c.hit(left-4,212,len+8,22,[]{});
        if(previewKey==L"seek"||inside(c.hits.back().rect,c.mx,c.my))
            c.box(left+len*float(at/m.length)-5,218,10,10,5,c.ink);
        slider(c,L"seek",left,len,0,100,1,[id=m.id,key=trackKey(m)](int value){
            if(data.media.id==id&&trackKey(data.media)==key)transport(7,value,id,key);
        });
    }
    auto key=[&](float x,wchar_t glyph,int command,bool enabled,bool active=false){
        float side=command==1?42.f:32.f;
        if(enabled||command==10||command==11){
            c.hit(x-side/2,261-side/2,side,side,[command,id=m.id,ym=m.yandex,keyName=(m.yandex||command==12)?trackKey(m):Str{}]{
                if(command==8)volumeBar.reveal(GetTickCount64());
                else if(command==4&&ym)transport(15,0,id,keyName);
                else if(ym&&command>=10&&command<=12)transport(command+10,0,id,keyName);
                else if(command==4)showList(id==localSession?1:0);
                else transport(command,0,id,keyName);
            });
            c.box(x-side/2,261-side/2,side,side,side/2,c.ink,command==1?1.f:.14f*c.animate(x,261,inside(c.hits.back().rect,c.mx,c.my)));
        }
        c.text(Str(1,glyph),x-16,244,32,34,17,!enabled?blend(c.ink,c.base,.58f):command==1?c.base:active?(command==12?0xff6484:c.accent):c.ink,2,true);
    };
    key(46,0xE8B1,10,m.canShuffle,m.shuffle);key(83,m.liked?0xEB52:0xEB51,12,m.connected,m.liked);
    key(160,0xE892,2,m.previous);key(211,m.playing?0xE769:0xE768,1,m.toggle||(m.playing?m.pause:m.play));
    key(262,0xE893,3,m.next);key(302,m.muted?0xE74F:0xE767,8,m.volume>=0,m.muted);
    key(340,0xE700,4,true,m.manual);key(377,m.repeat==1?0xE8ED:0xE8EE,11,m.canRepeat,m.repeat!=0);
    if(m.repeat==1)c.text(L"1",384,241,13,16,10,c.accent,1,true);
    if(volumeBar.opacity.x>.005){
        int level=volumeBar.pending>=0?volumeBar.pending:std::max(0,m.volume);
        float fill=1.26f*level;
        c.alpha*=std::clamp(float(volumeBar.opacity.x),0.f,1.f);
        c.box(170,170,230,43,19,c.light?0xe1e6f0:0x242934);
        c.box(170,170,230,43,19,c.ink,.14f,true);
        c.hit(170,170,230,43,[]{});
        pill(c,m.muted?L"\xE74F":L"\xE767",176,176,30,30,[]{transport(9);},false,15);
        c.box(219,189,126,5,2,c.ink,.2f);c.box(219,189,fill,5,2,c.accent);
        c.box(212+fill,184,14,14,7,c.ink);
        c.text(metric(level),352,174,45,34,12,c.ink,1,true);
        c.alpha=alpha;
    }
}
