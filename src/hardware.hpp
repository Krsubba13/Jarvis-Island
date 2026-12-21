#pragma once
#include "platform.hpp"
namespace island::v1 {
// Только чтение системных библиотек поставщика. ABI описывает выходной
// буфер ADL PMLog. Неподдерживаемые поля оставляем пустыми даже при нуле.
struct Hardware {
    struct Sensor {int supported,value;};
    struct Report {int size;Sensor values[256];};
    using Context=void*;
    HMODULE amd{},nv{};Context context{},device{};
    template<class T> static T symbol(HMODULE dll,const char* name){
        auto address=GetProcAddress(dll,name);
        T result{};static_assert(sizeof(T)==sizeof(address));memcpy(&result,&address,sizeof(result));return result;
    }
    Hardware(){
        amd=LoadLibraryExW(L"atiadlxx.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(amd){
            auto create=symbol<int(*)(void*(*)(int),int,Context*)>(amd,"ADL2_Main_Control_Create");
            if(create && create([](int bytes){return malloc(bytes);},1,&context)!=0)context=nullptr;
        }
        nv=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(nv){
            auto init=symbol<int(*)()>(nv,"nvmlInit_v2");
            auto find=symbol<int(*)(unsigned,Context*)>(nv,"nvmlDeviceGetHandleByIndex_v2");
            if(init&&find&&init()==0)find(0,&device);
        }
    }
    ~Hardware(){
        if(amd){
            auto release=symbol<int(*)(Context)>(amd,"ADL2_Main_Control_Destroy");
            if(release&&context)release(context);FreeLibrary(amd);
        }
        if(nv){
            auto release=symbol<int(*)()>(nv,"nvmlShutdown");
            if(release)release();FreeLibrary(nv);
        }
    }
    void update(System& s){
        s.edge=s.hot=s.clock=s.fan=s.watts=-1;
        if(context){
            auto query=symbol<int(*)(Context,int,Report*)>(amd,"ADL2_New_QueryPMLogData_Get");
            Report report{};report.size=sizeof(report);
            if(query&&query(context,0,&report)==0){
                auto read=[&](int i){return report.values[i].supported?report.values[i].value:-1;};
                s.clock=read(1);s.edge=read(8);s.fan=read(14);s.watts=read(23);s.hot=read(27);
                if(s.edge>=0)return;
            }
        }
        if(device){
            unsigned value{};
            auto get=[&](const char* key){
                auto call=symbol<int(*)(Context,unsigned,unsigned*)>(nv,key);
                return call&&call(device,0,&value)==0?int(value):-1;
            };
            s.edge=get("nvmlDeviceGetTemperature");s.clock=get("nvmlDeviceGetClockInfo");
            auto power=symbol<int(*)(Context,unsigned*)>(nv,"nvmlDeviceGetPowerUsage");
            if(power&&power(device,&value)==0)s.watts=int(value/1000);
        }
    }
};
}
