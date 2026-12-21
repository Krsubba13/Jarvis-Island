// Отдельный источник событий для просмотра прототипа на Windows.
// Передаёт только код языка и уровень звука по стандартному выводу.
// Не читает нажатия клавиш, названия окон и содержимое аудиопотока.
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <iostream>
#include <cmath>
#include <cstdlib>

using Microsoft::WRL::ComPtr;

// Повторно подключаемся при смене устройства вывода или потере связи.
static ComPtr<IAudioEndpointVolume> connect(IMMDeviceEnumerator* devices){
    ComPtr<IMMDevice> device;
    ComPtr<IAudioEndpointVolume> volume;
    if(devices && SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&device)))
        device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,
                         reinterpret_cast<void**>(volume.GetAddressOf()));
    return volume;
}

// Код языка определяем по раскладке потока активного окна. Окно может
// исчезнуть между вызовами. В этом случае пропускаем одну выборку.
static void language(HKL& previous){
    const HWND active=GetForegroundWindow();
    if(!active)return;
    const DWORD thread=GetWindowThreadProcessId(active,nullptr);
    if(!thread)return;
    const HKL layout=GetKeyboardLayout(thread);
    if(!layout||layout==previous)return;
    previous=layout;
    wchar_t iso[10]{};
    const auto id=LOWORD(reinterpret_cast<ULONG_PTR>(layout));
    if(!GetLocaleInfoW(MAKELCID(id,SORT_DEFAULT),LOCALE_SISO639LANGNAME,iso,10))return;
    std::string code;
    for(wchar_t c:iso){
        if(!c)break;
        if(c<L'a'||c>L'z')return;
        code+=static_cast<char>(c-L'a'+'A');
    }
    if(code.size()==2||code.size()==3)std::cout<<"layout "<<code<<std::endl;
}

static void observe(HANDLE parent){
    ComPtr<IMMDeviceEnumerator> devices;
    CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices));
    ComPtr<IAudioEndpointVolume> endpoint;
    HKL previous{};
    int lastLevel=-1;
    BOOL lastMute=FALSE;
    ULONGLONG reconnect=0;
    do{
        language(previous);
        const auto now=GetTickCount64();
        if(now>=reconnect){endpoint=connect(devices.Get());reconnect=now+2000;}
        float scalar{};BOOL mute{};
        if(endpoint&&SUCCEEDED(endpoint->GetMasterVolumeLevelScalar(&scalar))&&
           SUCCEEDED(endpoint->GetMute(&mute))){
            const auto level=static_cast<int>(std::lround(100*scalar));
            if(lastLevel!=level||lastMute!=mute){
                std::cout<<"audio "<<level<<" "<<(mute?1:0)<<std::endl;
                lastLevel=level;lastMute=mute;
            }
        }
        // Завершаем наблюдение при закрытии запускающего процесса.
    }while(parent&&std::cout&&WaitForSingleObject(parent,100)==WAIT_TIMEOUT);
}
int main(int argc,char** argv){
    HANDLE parent=argc==2?OpenProcess(SYNCHRONIZE,FALSE,std::strtoul(argv[1],nullptr,10)):nullptr;
    if(argc==2&&!parent)return 2;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){if(parent)CloseHandle(parent);return 3;}
    observe(parent);
    CoUninitialize();
    if(parent)CloseHandle(parent);
    return 0;
}
