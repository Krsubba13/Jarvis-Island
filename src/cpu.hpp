#pragma once
#include "platform.hpp"
#include <wbemidl.h>
#pragma comment(lib,"wbemuuid.lib")
#pragma comment(lib,"oleaut32.lib")
namespace island::v1 {
// Только чтение существующего локального провайдера WMI. Без установки
// драйвера, портов ввода-вывода или подмены температуры CPU зоной ACPI.
struct CpuSensors {
    com_ptr<IWbemServices> service;
    struct String {
        BSTR value;
        explicit String(const wchar_t* text):value(SysAllocString(text)){}
        ~String(){SysFreeString(value);}
    };
    void connect(){
        com_ptr<IWbemLocator> locator;
        if(FAILED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(locator.put()))))return;
        for(auto path:{LR"(ROOT\LibreHardwareMonitor)",LR"(ROOT\OpenHardwareMonitor)"}){
            String root(path);
            if(SUCCEEDED(locator->ConnectServer(root.value,nullptr,nullptr,nullptr,WBEM_FLAG_CONNECT_USE_MAX_WAIT,nullptr,nullptr,service.put()))){
                if(FAILED(CoSetProxyBlanket(service.get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,
                    RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE)))service=nullptr;
                break;
            }
        }
    }
    void read(System& s){
        s.cpuHeat=s.cpuPower=-1;
        if(!service)return;
        String language(L"WQL"),query(L"SELECT Name,SensorType,Value FROM Sensor WHERE Name='CPU Package'");
        com_ptr<IEnumWbemClassObject> rows;
        if(FAILED(service->ExecQuery(language.value,query.value,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,rows.put()))){service=nullptr;return;}
        for(int i=0;i<16;i++){
            com_ptr<IWbemClassObject> row;ULONG count{};
            if(rows->Next(80,1,row.put(),&count)!=S_OK||!count)break;
            VARIANT kind{},reading{};
            if(SUCCEEDED(row->Get(L"SensorType",0,&kind,nullptr,nullptr))&&kind.vt==VT_BSTR&&kind.bstrVal&&
                SUCCEEDED(row->Get(L"Value",0,&reading,nullptr,nullptr))&&(reading.vt==VT_R4||reading.vt==VT_R8)){
                double v=reading.vt==VT_R4?reading.fltVal:reading.dblVal;
                if(v>=0&&v<1000){
                    if(wcscmp(kind.bstrVal,L"Temperature")==0&&v<160)s.cpuHeat=int(v+.5);
                    if(wcscmp(kind.bstrVal,L"Power")==0)s.cpuPower=int(v+.5);
                }
            }
            VariantClear(&kind);VariantClear(&reading);
        }
    }
};
}
