#pragma once
// Номера первых шести тем совпадают с версиями 0.2 и 0.3.
inline Str themeNames[]={L"Light",L"Midnight",L"Violet",L"Windows",L"Custom",L"Graphite",L"OLED Black",L"Glass",L"Pine",L"Bordeaux",L"Amber",L"Ice",L"Ruby",L"Mint",L"Indigo",L"Rose",L"Plum"};
inline unsigned surfaces[]={0xeaf4fa,0x0b1626,0x201534,0x182338,0x10151c,0x121619,0,0x1d2634,0x08251c,0x2d0c18,0x271803,0x053156,0x310c11,0x06312d,0x101642,0x310d23,0x260d35};
inline unsigned accents[]={0x346799,0x689fff,0xaf87ff,0x779fee,0x34b6bd,0x91e2d4,0x4fe8ff,0x93bdff,0x75ec99,0xff6694,0xffbf55,0x6bbaff,0xff5d66,0x55ffdb,0x8c99ff,0xff86bf,0xdf97ff};
inline unsigned swatches[]={0,0xffffff,0xff6875,0xffab68,0xffe061,0x67eda2,0x52dffc,0xbd9aff,0xff78b8,0x121720};
inline void design(Canvas& c){
    c.text(tr(L"Готовые темы",L"Themes"),20,65,300,30,14,c.ink,1);
    int slot=0;
    for(int id:{5,2,0,7,1,6,8,9,10,11,12,13,14,15,16}){
        float x=15+79.f*(slot%5),y=101+47.f*(slot/5);++slot;
        c.box(x,y,74,38,12,surfaces[id]);
        c.flare(x+16,y+5,64,32,accents[id],.22f);
        c.box(x,y,74,38,12,theme==id?c.ink:accents[id],theme==id?1.f:.35f,true);
        if(id==theme)c.box(x-2,y-2,78,42,14,c.ink,.65f,true);
        c.text(id==6?L"OLED":themeNames[id],x,y,74,38,12,id==6?0xffffff:accents[id],1,true);
        c.hit(x,y,74,38,[id]{clearPhoto();cfg.set(L"textColor",0);cfg.set(L"blur",id==7);change(L"skin",id,true);});
    }
    c.text(tr(L"Фон",L"Background"),18,253,130,38,13,c.ink,1);
    pill(c,tr(L"Цвет",L"Solid"),123,255,90,33,[]{clearPhoto();change(L"blur",0);},!blur&&!picture.width);
    pill(c,tr(L"Матовый",L"Frost"),218,255,90,33,[]{clearPhoto();change(L"blur",1);},blur&&!picture.width);
    pill(c,photoError?tr(L"Ошибка",L"Error"):tr(L"Фото",L"Photo"),313,255,91,33,choosePhoto,picture.width!=0);
    c.text(tr(L"Непрозрачность",L"Opacity"),18,303,165,36,13,c.ink,1);
    c.box(183,319,156,4,2,c.ink,.18f);
    int shown=sliderValue(L"opacity",opacity);
    float w=(shown-40)*2.6f;
    c.box(183,319,w,4,2,c.ink);c.box(176+w,314,14,14,7,c.ink);
    c.hit(175,305,172,32,[]{});
    slider(c,L"opacity",183,156,40,100,1,[](int value){change(L"opacity",value,true);});
    c.text(metric(shown),350,303,55,36,13,c.ink,1,true);
    c.text(tr(L"Текст",L"Text"),18,354,90,38,13,c.ink,1);
    for(int i=0;i<10;i++){
        float x=112+30.f*i;
        c.box(x,362,20,20,10,i?swatches[i]:c.accent);
        if(!i)c.text(L"A",x,362,20,20,11,c.base,1,true);
        c.box(x-2,360,24,24,12,c.ink,textColor==i?1:.15f,true);
        c.hit(x-4,358,28,28,[i]{change(L"textColor",i);});
    }
    c.text(tr(L"На главной",L"Home widget"),18,402,137,38,13,c.ink,1);
    for(int i=0;i<3;i++)pill(c,i==0?L"PC":i==1?tr(L"Таймер",L"Timer"):tr(L"Дата",L"Date"),163+i*81.f,405,78,32,[i]{change(L"homeBlock",i);},homeBlock==i);
    for(int i=0;i<4;i++)c.line(18,297+49.f*i,404,297+49.f*i,c.ink,1,.09f);
    pill(c,tr(L"Все настройки",L"All settings"),252,458,152,36,[]{section=1;settings();});
}
inline int sectionOrder[]={1,2,17,18,16,3,6,4,5,7,15,8,9,10,0,11,12,13,14};
inline float sectionSize(int id){
    int counts[]={6,theme==4?8:7,7,7,5,7,10,8,7,8,8,4,2,3,3,6,7,4,7};
    return 40+counts[id]*44.f;
}
inline void jumpTo(int id){
    scroll=0;
    for(int k:sectionOrder){if(k==id)break;scroll+=sectionSize(k);}
    settingsMotion.reset(scroll);
}
inline void drawSection(Canvas&,int);
inline void drawSettings(Canvas& c){
    c.text(tr(L"Настройки",L"Settings"),20,60,220,43,20,c.ink,1);
    pill(c,tr(L"←   Назад",L"←   Back"),312,65,90,32,[]{selectPage(previousPage);});
    float height=0;for(int id:sectionOrder)height+=sectionSize(id);
    scrollLimit=height-470;
    if(scroll>scrollLimit || settingsMotion.goal>scrollLimit){
        scroll=std::min(scroll,scrollLimit);settingsMotion.reset(scroll);
    }
    if(c.h<126)return;
    if(!options.empty()){
        c.hit(0,55,422,550,[]{options.clear();});
        c.box(16,108,390,461,18,c.ink,.065f);
        // Дополнительная строка плавно появляется снизу. Обрезаем и
        // отрисовку, и области нажатия, чтобы не перекрывать кнопки внизу.
        float offset=float(optionMotion.position.x);
        int start=int(offset/44);
        c.target->PushAxisAlignedClip(RectF(20,118,390,514),D2D1_ANTIALIAS_MODE_ALIASED);
        for(int i=start;i<std::min(int(options.size()),start+10);i++){
            pill(c,options[i],32,121+i*44.f-offset,358,38,[i]{chooseOption(i);options.clear();},currentOption==i);
            auto& hit=c.hits.back().rect;
            hit.top=std::max(hit.top,118.f);hit.bottom=std::min(hit.bottom,514.f);
        }
        c.target->PopAxisAlignedClip();
        scrollBar(c,398,121,390,9,firstOption,int(options.size())-9,offset/44.f);
        pill(c,L"↑",34,522,80,33,[]{firstOption=std::max(0,firstOption-9);optionMotion.goal=firstOption*44.;});
        pill(c,tr(L"Закрыть",L"Close"),126,522,170,33,[]{options.clear();});
        pill(c,L"↓",308,522,80,33,[]{firstOption=std::min(std::max(0,int(options.size())-9),firstOption+9);optionMotion.goal=firstOption*44.;});
        return;
    }
    c.target->PushAxisAlignedClip(RectF(0,106,422,c.h-12),D2D1_ANTIALIAS_MODE_ALIASED);
    float y=106-scroll;
    for(int id:sectionOrder){
        if(y<c.h&&y+sectionSize(id)>106){
            c.box(14,y+30,383,sectionSize(id)-38,17,c.ink,.049f);
            // Одинаковые координаты соседних секций относятся к разным кнопкам.
            c.hoverGroup=id+1;
            region(c,.77f,-194,y-53,[&]{drawSection(c,id);},106);
            c.hoverGroup=0;
        }
        y+=sectionSize(id);
    }
    c.target->PopAxisAlignedClip();
    scrollBar(c,408,110,464,470,scroll,scrollLimit);
}
