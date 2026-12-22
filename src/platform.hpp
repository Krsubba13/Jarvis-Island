#pragma once
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <powrprof.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audioclient.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.Notifications.Management.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <mutex>
#include <array>
#include <atomic>
#include <map>
#include <deque>
#include <functional>
#include "core.hpp"
namespace island::v1 {
using Str=std::wstring;
using namespace std::chrono_literals;
namespace fs=std::filesystem;
using winrt::com_ptr;
inline Str number(long long x){return std::to_wstring(x);}
inline Str formatTime(time_t t,const wchar_t* pattern){
    tm local{}; localtime_s(&local,&t);
    wchar_t result[96]{}; wcsftime(result,96,pattern,&local); return result;
}
inline Str duration(long long seconds){
    wchar_t out[64]{};
    swprintf_s(out,L"%02lld:%02lld:%02lld",seconds/3600,seconds/60%60,seconds%60);
    return out;
}
inline fs::path home;
inline void log(const char* event){
    static std::mutex guard; std::lock_guard lock(guard);
    auto path=home/L"events.log"; std::error_code ec;
    auto length=fs::file_size(path,ec);
    std::ofstream(path,(!ec && length>262144)?std::ios::trunc:std::ios::app)<<time(nullptr)<<" "<<event<<"\n";
}
// Профиль хранится в UTF-16. Числа читаются с ограничениями даже при ручной правке.
struct Config {
    fs::path file=home/L"settings.ini";
    Str read(Str key, Str fallback=L"",Str section=L"Island") const {
        wchar_t value[2048]{};
        GetPrivateProfileStringW(section.c_str(),key.c_str(),fallback.c_str(),value,2048,file.c_str());
        return value;
    }
    long long get(Str key,long long fallback=0,long long limit=1'000'000'000'000,Str section=L"Island") const {
        return std::clamp(_wtoi64(read(key,number(fallback),section).c_str()),0LL,limit);
    }
    void set(Str key,Str value,Str section=L"Island") const {
        if(!WritePrivateProfileStringW(section.c_str(),key.c_str(),value.c_str(),file.c_str()))log("settings write failed");
    }
    void set(Str key,long long value,Str section=L"Island") const { set(key,number(value),section); }
};
inline void createProfile(fs::path file){
    if(!fs::exists(file))std::ofstream(file,std::ios::binary).write("\xff\xfe",2);
}
struct Cover { std::vector<BYTE> pixels; unsigned color=0x9878ff; };
struct Media {
    bool yandex{},yandexReady{};
    bool canShuffle{},shuffle{},canRepeat{},liked{};int repeat{};
    Str title,artist,source,album;
    std::vector<std::pair<uint64_t,Str>> sessions;
    std::vector<Str> localTracks,favorites;
    unsigned trackIndex{};
    uint64_t id{},updated{}; unsigned count{};
    bool muted{},playing{},seek{},connected{},manual{},play{},pause{},toggle{},next{},previous{};
    double rate=1;
    double position{},length{}; int volume=-1;
    std::shared_ptr<Cover> art;
};
struct System {
    int cpuHeat=-1,cpuPower=-1;
    int edge=-1,hot=-1,clock=-1,fan=-1,watts=-1;
    int cpu=-1,ram=-1,gpu=-1,vram=-1,mhz=-1,battery=-1,disk=-1;
    double read=-1,write=-1,net=-1;
    Str app; bool full{},game{},etw{}; DWORD pid{};
    std::deque<int> history;
    double current{},average{},low{},tail{},minimum{},maximum{};
    std::vector<double> graph; time_t start{};
};
struct Notice { Str source,title,body,stamp; unsigned id{}; };
struct Network {
    Str name;bool wireless{};
    std::vector<std::pair<unsigned,Str>> adapters;
    std::deque<std::pair<double,double>> history;
    double down{},up{};bool active{};
};
inline std::atomic<int> networkPeriod{1000},networkThreshold{128};
inline std::atomic<unsigned> adapter{};
inline std::atomic<bool> networkEnabled{true};
struct Snapshot {
    Network network;
    Media media; System system; std::array<float,64> wave{},bars{},spectrum{};
    bool sound{}; std::deque<Notice> notices; int unread{},access{};
};
// Рабочие потоки публикуют короткие снимки. Под блокировкой нет вызовов COM.
inline std::mutex mutex;
inline Snapshot shared;
// Команда привязана к показанной сессии. Очередь сохраняет серию быстрых нажатий.
struct TransportCommand {int action,value;uint64_t id;Str key;};
inline std::vector<fs::path> pendingFiles;
inline std::atomic<int> mediaResult{};
inline std::atomic<bool> listingSessions{};
inline std::deque<TransportCommand> commands;
inline std::atomic<unsigned> mediaEvents{1};
inline void transport(int action,int value=0,uint64_t session=0,Str key={}){
    std::lock_guard lock(mutex);
    if(commands.size()<64)commands.push_back({action,value,action==13||session?session:shared.media.id,std::move(key)});
    ++mediaEvents;
}
inline std::atomic<int> visual{},interval{2},noticeMode{},monitoring{1},games{1},stats{1};
inline std::atomic<bool> mediaEnabled{true},clearHistory{};
inline std::atomic<unsigned> generation{};
// Вызовы выполняются только на рабочих MTA. Ограничиваем ожидание, чтобы
// исчезнувший проигрыватель или служба уведомлений не удерживали выход.
template<class Operation>
auto bounded(Operation operation){
    using Status=winrt::Windows::Foundation::AsyncStatus;
    auto end=GetTickCount64()+2200;
    while(operation.Status()==Status::Started){
        if(GetTickCount64()>=end){operation.Cancel();throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_TIMEOUT));}
        Sleep(5);
    }
    return operation.GetResults();
}
inline void pauseWorker(std::stop_token stop,int ms){
    for(int i=0;i<ms && !stop.stop_requested();i+=50)std::this_thread::sleep_for(50ms);
}
inline bool listed(Str list, Str name){
    list=L";"+list+L";"; name=L";"+name+L";";
    CharLowerBuffW(list.data(),DWORD(list.size())); CharLowerBuffW(name.data(),DWORD(name.size()));
    return list.find(name)!=Str::npos;
}
}
