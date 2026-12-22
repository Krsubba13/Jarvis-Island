#pragma once
// Выбранный пользователем фон живёт до закрытия, как в прототипе.
// Путь не сохраняется в экспортируемом INI. Декодирование на MTA-потоке
// ограничено по исходному размеру и размеру передаваемой текстуры.
struct Photo {
    UINT width{},height{};
    std::vector<BYTE> pixels;
    static Photo read(fs::path file)try{
        winrt::init_apartment();
        if(fs::file_size(file)>24*1024*1024)return {};
        auto wic=winrt::create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
        com_ptr<IWICBitmapDecoder> decoder;com_ptr<IWICBitmapFrameDecode> frame;
        com_ptr<IWICFormatConverter> convert;com_ptr<IWICBitmapScaler> scaler;
        using winrt::check_hresult;
        check_hresult(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,decoder.put()));
        check_hresult(decoder->GetFrame(0,frame.put()));
        UINT w{},h{};check_hresult(frame->GetSize(&w,&h));
        if(!w||!h||uint64_t(w)*h>48000000)return {};
        double ratio=std::min(1.,1400./std::max(w,h));
        Photo image{std::max(1u,UINT(w*ratio)),std::max(1u,UINT(h*ratio)),{}};
        check_hresult(wic->CreateBitmapScaler(scaler.put()));
        check_hresult(scaler->Initialize(frame.get(),image.width,image.height,WICBitmapInterpolationModeLinear));
        check_hresult(wic->CreateFormatConverter(convert.put()));
        check_hresult(convert->Initialize(scaler.get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        image.pixels.resize(image.width*image.height*4);
        check_hresult(convert->CopyPixels(nullptr,image.width*4,UINT(image.pixels.size()),image.pixels.data()));
        return image;
    }catch(...){return {};}
};
inline std::future<Photo> reading;
inline Photo picture;
inline bool photoError{};
inline void choosePhoto(){
    if(reading.valid())return;
    wchar_t file[MAX_PATH]{};OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=panel.hwnd;dialog.lpstrFilter=L"Image\0*.png;*.jpg;*.jpeg;*.webp\0";
    dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;dialog.Flags=OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST;
    if(GetOpenFileNameW(&dialog)){
        reading=std::async(std::launch::async,Photo::read,fs::path(file));photoError=false;
    }
}
inline void clearPhoto(){picture={};panel.background=nullptr;photoError=false;}
inline void drawPhoto(Canvas& c){
    if(reading.valid()&&reading.wait_for(0ms)==std::future_status::ready){
        picture=reading.get();c.background=nullptr;photoError=picture.pixels.empty();
    }
    if(!picture.width)return;
    if(!c.background)winrt::check_hresult(c.target->CreateBitmap(SizeU(picture.width,picture.height),
        picture.pixels.data(),picture.width*4,BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),c.background.put()));
    float zoom=std::max(c.w/picture.width,c.h/picture.height);
    float x=(c.w-picture.width*zoom)/2,y=(c.h-picture.height*zoom)/2;
    c.target->DrawBitmap(c.background.get(),RectF(x,y,c.w-x,c.h-y),.42f*opacity/100);
}
