#pragma once
#include "platform.hpp"
namespace island::v1 {
using namespace D2D1;
using RectF32=D2D1_RECT_F;
using Action=std::function<void()>;
// Копия обработчика остаётся у окна на время захвата мыши.
// Список областей перерисовывается и может переместиться на каждом кадре.
using Scrub=std::function<void(float,float,bool)>;
struct Hit {RectF32 rect;Action action;Scrub scrub{};};
inline Scrub activeScrub;
inline Str previewKey;
inline int previewValue{};
inline int sliderValue(const Str& key,int value){return previewKey==key?previewValue:value;}
inline bool inside(RectF32 r,float x,float y){return x>=r.left && x<r.right && y>=r.top && y<r.bottom;}
inline com_ptr<ID2D1Factory> factory;
inline com_ptr<IDWriteFactory> fonts;
inline unsigned blend(unsigned a,unsigned b,float t){
    unsigned result=0;
    for(int i:{0,8,16})result|=unsigned(((a>>i)&255)*(1-t)+((b>>i)&255)*t)<<i;
    return result;
}
inline Str faceFamily=L"Segoe UI";
extern unsigned surfaces[];
struct Canvas {
    RECT viewport{};
    Matrix3x2F origin=Matrix3x2F::Identity();
    HWND hwnd{}; com_ptr<ID2D1HwndRenderTarget> target;com_ptr<ID2D1SolidColorBrush> brush;
    std::map<int,com_ptr<IDWriteTextFormat>> styles;
    com_ptr<ID2D1Bitmap> bitmap,background; std::shared_ptr<Cover> cached;
    std::vector<Hit> hits;
    float w{},h{},mx=-1,my=-1,alpha=1,glow=.8f,radius=24;
    unsigned ink{},muted{},accent{},base{}; bool pressed{},light{},lite{};
    bool pointerGlow=true;
    int hoverGroup=0;
    // Градиентные кисти принадлежат конкретной цели Direct2D. При смене
    // геометрии обновляются только параметры, без повторного создания стопов.
    std::map<uint64_t,com_ptr<ID2D1RadialGradientBrush>> gradients;
    struct Hover {float intensity{};ULONGLONG stamp{};};
    std::map<int,Hover> effects;
    bool animating{};
    // Альфа изменяется по фактическому времени между кадрами, даже если
    // монитор меняет частоту. В покое дополнительная перерисовка не нужна.
    float animate(float x,float y,bool over){
        auto& fx=effects[hoverGroup*2000000+int(y)*1024+int(x)];
        auto now=GetTickCount64();
        float elapsed=std::min(32.f,float(now-fx.stamp));fx.stamp=now;
        float goal=over&&(pressed||pointerGlow)?(pressed?1.5f:1.f):0.f;
        fx.intensity+=(goal-fx.intensity)*(1-expf(-elapsed/47));
        if(std::abs(goal-fx.intensity)<.025f||lite)fx.intensity=goal;
        else animating=true;
        return fx.intensity;
    }
    // Размеры интерфейса заданы в DIP. Растеризацию текста и привязку
    // пикселей к монитору выполняет Direct2D с текущим DPI окна.
    void begin(float dpi){
        RECT rc{}; GetClientRect(hwnd,&rc);
        auto size=SizeU(rc.right,rc.bottom);
        if(!target){
            winrt::check_hresult(factory->CreateHwndRenderTarget(RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),
                HwndRenderTargetProperties(hwnd,size,D2D1_PRESENT_OPTIONS_NONE),target.put()));
            target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            winrt::check_hresult(target->CreateSolidColorBrush(ColorF(0u),brush.put()));
        }
        auto old=target->GetPixelSize();
        if(old.width!=size.width || old.height!=size.height)winrt::check_hresult(target->Resize(size));
        target->SetDpi(dpi,dpi);
        w=(viewport.right-viewport.left)*96/dpi;h=(viewport.bottom-viewport.top)*96/dpi;
        origin=Matrix3x2F::Translation(viewport.left*96/dpi,viewport.top*96/dpi);
        alpha=1;hits.clear();animating=false;
        target->BeginDraw();target->SetTransform(origin);target->Clear(ColorF(0u,0.f));
    }
    // Маска охватывает весь кадр, включая фон, фотографию и блики.
    // Кэшируем слой и геометрию, пока форма не меняется.
    com_ptr<ID2D1RoundedRectangleGeometry> outlineMask;
    com_ptr<ID2D1Layer> shapeLayer;
    float maskWidth{},maskHeight{},maskRadius{};
    void beginShape(){
        if(!outlineMask || maskWidth!=w || maskHeight!=h || maskRadius!=radius){
            outlineMask=nullptr;
            winrt::check_hresult(factory->CreateRoundedRectangleGeometry(
                RoundedRect(RectF(0,0,w,h),radius,radius),outlineMask.put()));
            maskWidth=w;maskHeight=h;maskRadius=radius;
        }
        if(!shapeLayer)winrt::check_hresult(target->CreateLayer(nullptr,shapeLayer.put()));
        target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        target->PushLayer(LayerParameters(RectF(0,0,w,h),outlineMask.get(),
            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE),shapeLayer.get());
    }
    void reset(){shapeLayer=nullptr;background=nullptr;gradients.clear();brush=nullptr;bitmap=nullptr;cached.reset();target=nullptr;}
    void end(){target->PopLayer();if(FAILED(target->EndDraw()))reset();}
    ID2D1Brush* color(unsigned rgb,float opacity=1){
        brush->SetColor(ColorF(rgb,std::clamp(opacity*alpha,0.f,1.f)));return brush.get();
    }
    void box(float x,float y,float width,float height,float r,unsigned rgb,float opacity=1,bool outline=false){
        auto shape=RoundedRect(RectF(x,y,x+width,y+height),r,r);
        if(outline)target->DrawRoundedRectangle(shape,color(rgb,opacity));
        else target->FillRoundedRectangle(shape,color(rgb,opacity));
    }
    void line(float x,float y,float a,float b,unsigned rgb,float thickness=1,float opacity=1){
        target->DrawLine(Point2F(x,y),Point2F(a,b),color(rgb,opacity),thickness);
    }
    void text(Str value,float x,float y,float width,float height,int size,unsigned rgb,int mode=0,bool center=false){
        if(value.empty()||width<1)return;
        auto& style=styles[size*10+mode*2+center];
        if(!style){
            winrt::check_hresult(fonts->CreateTextFormat(mode==3?faceFamily.c_str():mode==2?L"Segoe Fluent Icons":L"Segoe UI Variable",nullptr,
                (mode==1||mode==3)?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,float(size),L"",style.put()));
            style->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            style->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            if(center)style->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER};
            com_ptr<IDWriteInlineObject> dots;
            fonts->CreateEllipsisTrimmingSign(style.get(),dots.put());style->SetTrimming(&trim,dots.get());
        }
        target->DrawText(value.data(),UINT(value.size()),style.get(),RectF(x,y,x+width,y+height),color(rgb),D2D1_DRAW_TEXT_OPTIONS(D2D1_DRAW_TEXT_OPTIONS_CLIP|D2D1_DRAW_TEXT_OPTIONS_NO_SNAP));
    }
    void flare(float x,float y,float rx,float ry,unsigned rgb,float opacity){
        if(lite)return;
        if(gradients.size()>32)gradients.clear();
        auto& gradient=gradients[(uint64_t(rgb)<<8)|unsigned(opacity*255)];
        if(!gradient){
            D2D1_GRADIENT_STOP stops[]={{0,ColorF(rgb,1.f)},{1,ColorF(rgb,0.f)}};
            com_ptr<ID2D1GradientStopCollection> collection;
            if(FAILED(target->CreateGradientStopCollection(stops,2,collection.put())) ||
               FAILED(target->CreateRadialGradientBrush(RadialGradientBrushProperties(Point2F(x,y),Point2F(),rx,ry),collection.get(),gradient.put())))return;
        }
        gradient->SetCenter(Point2F(x,y));gradient->SetRadiusX(rx);gradient->SetRadiusY(ry);
        gradient->SetOpacity(opacity*glow*alpha);
        target->FillEllipse(Ellipse(Point2F(x,y),rx,ry),gradient.get());
    }
    void glass(int theme,unsigned tint,float opacity,bool blur,bool compact=false){
        DWORD appsLight=0,bytes=sizeof(appsLight);
        if(theme==3)RegGetValueW(HKEY_CURRENT_USER,LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&appsLight,&bytes);
        light=theme==0 || (theme==3&&appsLight); ink=light?0x171933:0xf9f8ff;muted=light?0x515371:0xc2c3dc;
        base=light?0xf7f8ff:theme==2?0x211638:theme==5?0x030406:0x10151c;
        accent=blend(tint,light?0x132335:0xe3f4ff,light?.44f:.36f);
        // Системный Acrylic заполняет весь прямоугольный HWND, включая
        // незанятую часть анимационного буфера. Рассеиваем свет внутри маски.
        bool frost=blur&&!lite;
        if(theme>6)base=surfaces[theme];
        if(frost&&!compact){
            box(0,0,w,h,0,light?0xd4e1f4:0x101824,.88f);
            opacity*=.61f;
            flare(w*.66f,h*.23f,w*.74f,h*.85f,accent,.54f);
        }
        if(theme==6){
            base=0;ink=0xf5f7fc;muted=0xa7afc0;
            box(0,0,w,h,0,base,opacity);
            box(.6f,.6f,w-1.2f,h-1.2f,radius,ink,.1f,true);return;
        }
        if(compact){
            light=false;ink=0xf8f9fa;muted=0xb6bec8;
            box(0,0,w,h,0,0x050608,.98f);
            return;
        }
        box(0,0,w,h,0,base,theme==5?std::min(1.f,opacity+.115f):opacity);
        flare(w*.12f,0,w*.76f,h*1.1f,tint,theme==5?.038f:.32f);
        flare(w*.97f,h,w*.55f,h*.93f,theme==5?0x90b4ce:0x528fea,theme==5?.055f:.22f);
        flare(w*.3f,-h*.19f,w*.58f,h*.46f,0xffffff,.125f);
        box(.6f,.6f,w-1.2f,h-1.2f,radius,0xffffff,.14f,true);
        box(2,2,w-4,h-4,std::max(1.f,radius-2),0xffffff,.035f,true);
        if(!lite){
            // Тонкие отражения двух противоположных кромок следуют за указателем.
            float focus=!pointerGlow||mx<0?.29f:std::clamp(mx/w,.14f,.86f);
            flare(w*focus,1,w*.26f,3.8f,0xffffff,.27f);
            flare(w*(1-focus),h-1,w*.32f,4.4f,accent,.18f);
            box(3,3,w-6,h-6,std::max(1.f,radius-3),0x060514,.10f,true);
        }
    }
    void hit(float x,float y,float width,float height,Action action){hits.push_back({RectF(x,y,x+width,y+height),action});}
    void button(Str title,float x,float y,float width,float height,Action action,bool active=false,int icon=0){
        hit(x,y,width,height,action);bool over=inside(hits.back().rect,mx,my);
        float highlight=animate(x,y,over);
        float offset=std::max(0.f,highlight-1.f)*2;
        box(x+offset,y+offset,width-2*offset,height-2*offset,std::min(height/2,13.f),active?accent:ink,(active?.23f:.055f)+highlight*.11f);
        if(highlight>.01f||active)box(x+.5f,y+.5f,width-1,height-1,std::min(height/2,13.f),active?accent:ink,active?.23f:highlight*.23f,true);
        text(title,x+3,y+offset,width-6,height,icon?icon:13,active?accent:ink,icon?2:1,true);
    }
    void cover(const std::shared_ptr<Cover>& art,float x,float y,float side){
        if(!art){
            box(x,y,side,side,side*.26f,accent,.2f);
            text(L"\xE8D6",x,y,side,side,int(side*.46f),accent,2,true);return;
        }
        if(cached!=art){
            bitmap=nullptr;
            winrt::check_hresult(target->CreateBitmap(SizeU(160,160),art->pixels.data(),640,
                BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),bitmap.put()));
            cached=art;
        }
        com_ptr<ID2D1RoundedRectangleGeometry> mask;
        winrt::check_hresult(factory->CreateRoundedRectangleGeometry(RoundedRect(RectF(x,y,x+side,y+side),side*.23f,side*.23f),mask.put()));
        target->PushLayer(LayerParameters(InfiniteRect(),mask.get()),nullptr);
        target->DrawBitmap(bitmap.get(),RectF(x,y,x+side,y+side),alpha);target->PopLayer();
    }
};
}
