#pragma once
#include "platform.hpp"
#include <evntrace.h>
#include <evntcons.h>
namespace island::v1 {
// Сеанс ETW живёт только пока выбран игровой PID. Получаем время вызова
// Present, а не физического сканирования кадра. Буферы не пишутся на диск.
struct DxgiTrace {
    static constexpr GUID provider{0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
    struct Properties {EVENT_TRACE_PROPERTIES info{};wchar_t label[96]{};} settings;
    TRACEHANDLE session{},reader{INVALID_PROCESSTRACE_HANDLE};
    std::jthread consumer;
    DWORD pid{};Str name;
    std::mutex lock;
    std::vector<double> pending;
    uint64_t chain{};int64_t last{};double frequency{};
    static void WINAPI receive(EVENT_RECORD* record){
        auto self=static_cast<DxgiTrace*>(record->UserContext);
        auto& header=record->EventHeader;
        if(!self||header.ProcessId!=self->pid||header.EventDescriptor.Id!=42||header.ProviderId!=provider)return;
        size_t pointerBytes=header.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER?4:8;
        if(record->UserDataLength<pointerBytes+4)return;
        uint64_t swap{};DWORD flags{};
        memcpy(&swap,record->UserData,pointerBytes);
        memcpy(&flags,static_cast<BYTE*>(record->UserData)+pointerBytes,4);
        if(flags&1)return; // DXGI_PRESENT_TEST не выполняет показ.
        auto now=header.TimeStamp.QuadPart;
        if(self->chain&&swap!=self->chain&&now-self->last<self->frequency*2)return;
        if(self->last&&self->chain==swap&&now>self->last){
            double ms=(now-self->last)*1000./self->frequency;
            std::lock_guard guard(self->lock);
            if(self->pending.size()<30000)self->pending.push_back(ms);
        }
        self->last=now;self->chain=swap;
    }
    bool start(DWORD target){
        pid=target;name=L"JarvisIsland-DXGI-"+number(GetCurrentProcessId());
        LARGE_INTEGER qpc{};QueryPerformanceFrequency(&qpc);frequency=double(qpc.QuadPart);
        auto& p=settings.info;p.Wnode.BufferSize=sizeof(settings);p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
        p.Wnode.ClientContext=1;p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
        p.FlushTimer=1;p.BufferSize=32;p.MinimumBuffers=4;p.MaximumBuffers=16;
        p.LoggerNameOffset=offsetof(Properties,label);
        TRACEHANDLE handle{};
        auto result=StartTraceW(&handle,name.c_str(),&p);
        if(result!=ERROR_SUCCESS){log(result==ERROR_ACCESS_DENIED?"ETW denied":"ETW unavailable");return false;}
        session=handle;
        EVENT_FILTER_DESCRIPTOR filter{reinterpret_cast<ULONGLONG>(&pid),sizeof(pid),EVENT_FILTER_TYPE_PID};
        ENABLE_TRACE_PARAMETERS parameters{};parameters.Version=ENABLE_TRACE_PARAMETERS_VERSION_2;
        parameters.EnableFilterDesc=&filter;parameters.FilterDescCount=1;
        if(EnableTraceEx2(session,&provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,0,0,0,&parameters)!=ERROR_SUCCESS){
            log("ETW provider unavailable");return false;
        }
        EVENT_TRACE_LOGFILEW file{};file.LoggerName=name.data();file.Context=this;
        file.ProcessTraceMode=PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
        file.EventRecordCallback=receive;reader=OpenTraceW(&file);
        if(reader==INVALID_PROCESSTRACE_HANDLE)return false;
        consumer=std::jthread([this]{ProcessTrace(&reader,1,nullptr,nullptr);});
        log("DXGI trace started");return true;
    }
    std::vector<double> drain(){
        std::vector<double> out;std::lock_guard guard(lock);pending.swap(out);return out;
    }
    ~DxgiTrace(){
        if(session)ControlTraceW(session,nullptr,&settings.info,EVENT_TRACE_CONTROL_STOP);
        if(reader!=INVALID_PROCESSTRACE_HANDLE)CloseTrace(reader);
        if(consumer.joinable())consumer.join();
    }
};
}
