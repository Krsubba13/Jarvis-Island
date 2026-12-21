#pragma once
#include "platform.hpp"
#include <sstream>
#include "hardware.hpp"
#include "trace.hpp"
#include "cpu.hpp"
namespace island::v1 {
// Английские пути PDH одинаковы для русской и английской локализации.
// Суммируем процессы одного движка GPU, затем выбираем наиболее занятый движок.
struct Counters {
    PDH_HQUERY query{}; PDH_HCOUNTER values[7]{};
    Counters(){
        PdhOpenQueryW(nullptr,0,&query);
        int i=0;
        for(auto path:{LR"(\Processor(_Total)\% Processor Time)",LR"(\GPU Engine(*)\Utilization Percentage)",
            LR"(\GPU Adapter Memory(*)\Dedicated Usage)",LR"(\PhysicalDisk(_Total)\Disk Read Bytes/sec)",
            LR"(\PhysicalDisk(_Total)\Disk Write Bytes/sec)",
            LR"(\PhysicalDisk(_Total)\% Idle Time)",LR"(\Processor Information(_Total)\Processor Frequency)"})
            PdhAddEnglishCounterW(query,path,0,&values[i++]);
        PdhCollectQueryData(query);
    }
    ~Counters(){if(query)PdhCloseQuery(query);}
    double sample(int i,double scale=1){
        DWORD bytes=0,count=0;
        if(!values[i] || PdhGetFormattedCounterArrayW(values[i],PDH_FMT_DOUBLE,&bytes,&count,nullptr)!=PDH_MORE_DATA)return -1;
        std::vector<BYTE> buf(bytes);
        auto items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        if(PdhGetFormattedCounterArrayW(values[i],PDH_FMT_DOUBLE,&bytes,&count,items))return -1;
        std::map<Str,double> sums;
        for(DWORD j=0;j<count;j++){
            auto& v=items[j].FmtValue; if(v.CStatus>1)continue;
            Str name=items[j].szName;
            auto at=name.find(L"luid_");
            sums[i==1 && at!=Str::npos?name.substr(at):L""]+=v.doubleValue/scale;
        }
        double result=-1;
        for(auto& pair:sums)result=std::max(result,pair.second);
        return result;
    }
    void update(System& s){
        PdhCollectQueryData(query);
        MEMORYSTATUSEX m{}; m.dwLength=sizeof(m);
        s.ram=GlobalMemoryStatusEx(&m)?int(m.dwMemoryLoad):-1;
        s.cpu=int(sample(0)); s.gpu=std::min(100,int(sample(1))); s.vram=int(sample(2,1048576));
        s.read=sample(3,1048576); s.write=sample(4,1048576);
        int idle=int(sample(5)); s.disk=idle<0?-1:100-idle; s.mhz=int(sample(6));
        SYSTEM_POWER_STATUS p{}; s.battery=GetSystemPowerStatus(&p)&&p.BatteryLifePercent<=100?p.BatteryLifePercent:-1;
        s.history.push_back(s.cpu); if(s.history.size()>90)s.history.pop_front();
    }
};
// Читаем только дописываемый CSV PresentMon. Старые строки при входе игнорируем.
// Фильтруем PID и первую цепочку обмена, чтобы не складывать кадры разных окон.
struct PresentStream {
    Frames frames; std::streamoff offset{}; int pid=-1,ms=-1,chain=-1; std::string first;
    static std::vector<std::string> split(std::string line){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        std::stringstream stream(line); std::vector<std::string> fields; std::string field;
        while(std::getline(stream,field,','))fields.push_back(field);
        return fields;
    }
    void poll(System& s){
        std::ifstream file(home/L"present.csv",std::ios::binary);
        s.current=0;
        if(!file)return;
        file.seekg(0,std::ios::end); auto end=file.tellg();
        if(end<=0)return;
        std::string line;
        if(!offset || end<offset){
            file.seekg(0); std::getline(file,line); if(file.eof())return;
            pid=ms=chain=-1; first.clear();
            auto header=split(line);
            for(int i=0;i<int(header.size());i++){
                if(header[i]=="ProcessID")pid=i;
                if(header[i]=="MsBetweenPresents")ms=i;
                if(header[i]=="SwapChainAddress")chain=i;
            }
            offset=end;return;
        }
        if(ms<0 || pid<0)return;
        file.seekg(offset); double total=0; int count=0;
        while(std::getline(file,line) && !file.eof()){
            offset=file.tellg(); auto row=split(line);
            if(int(row.size())<=std::max({ms,pid,chain}) || std::strtoul(row[pid].c_str(),nullptr,10)!=s.pid)continue;
            if(chain>=0){
                if(first.empty())first=row[chain];
                if(row[chain]!=first)continue;
            }
            double value=std::atof(row[ms].c_str());
            if(value<=0 || !std::isfinite(value))continue;
            frames.add(value); total+=value; count++;
        }
        summarize(s,count,total);
    }
    void summarize(System& s,int count,double total){
        if(!count){s.current=0;return;}
        s.current=1000*count/total; s.average=frames.fps(); s.low=frames.fps(.01); s.tail=frames.fps(.001);
        auto& data=frames.ms; auto bounds=std::minmax_element(data.begin(),data.end());
        s.minimum=1000/ *bounds.second; s.maximum=1000/ *bounds.first;
        s.graph.assign(data.end()-std::min<size_t>(90,data.size()),data.end());
    }
};
inline void foreground(System& s){
    HWND w=GetForegroundWindow(); RECT r{}; MONITORINFO m{sizeof(m)};
    s.full=w && w!=GetShellWindow() && GetWindowRect(w,&r) && GetMonitorInfoW(MonitorFromWindow(w,2),&m)
        && r.left<=m.rcMonitor.left && r.right>=m.rcMonitor.right && r.top<=m.rcMonitor.top && r.bottom>=m.rcMonitor.bottom;
    s.pid=0; s.app.clear(); GetWindowThreadProcessId(w,&s.pid);
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,s.pid);
    if(process){
        wchar_t path[1024]{}; DWORD n=1024;
        if(QueryFullProcessImageNameW(process,0,path,&n))s.app=fs::path(path).filename().wstring();
        CloseHandle(process);
    }
    Config c;
    s.game=games && !s.app.empty() && listed(c.read(L"games",L"FortniteClient-Win64-Shipping.exe;cs2.exe;dota2.exe;GTA5.exe;RocketLeague.exe;MetroExodus.exe"),s.app)
        && !listed(c.read(L"exclude"),s.app) && c.get(L"auto",1,1,s.app);
}
inline void monitorLoop(std::stop_token stop){
    winrt::init_apartment();
    CpuSensors sensors;if(monitoring)sensors.connect();
    std::unique_ptr<DxgiTrace> trace;
    System state; Hardware hardware; PresentStream stream; std::unique_ptr<Counters> counters;
    long long cpu=0,gpu=0; int samples=0,peak=-1;
    auto finish=[&]{
        if(state.game && stats){
            std::ofstream file(home/L"sessions.tsv",std::ios::app);
            auto safe=state.app;
            if(!safe.empty()&&Str(L"=+-@").find(safe.front())!=Str::npos)safe=L"'"+safe;
            file<<state.start<<"\t"<<winrt::to_string(safe)<<"\t"<<time(nullptr)-state.start<<"\t"<<(state.average?state.average:-1)<<"\t"<<(state.low?state.low:-1)<<"\t"<<(samples?cpu/samples:-1)<<"\t"<<(samples?gpu/samples:-1)<<"\t"<<peak<<"\n";
        }
    };
    while(!stop.stop_requested()){
        System next=state; foreground(next);
        if(next.pid!=state.pid || next.game!=state.game){
            finish();trace.reset(); peak=-1;cpu=gpu=samples=0; stream={};
            next.etw=false;
            if(next.game&&Config{}.get(L"trace",1,1)){
                trace=std::make_unique<DxgiTrace>();
                if(!trace->start(next.pid))trace.reset();
            }
            next.start=time(nullptr); next.graph.clear();
            next.current=next.average=next.minimum=next.maximum=next.low=next.tail=0;
        }
        state=next;
        if(monitoring){
            if(!counters)counters=std::make_unique<Counters>();
            counters->update(state);hardware.update(state);sensors.read(state);
        }else counters.reset();
        if(state.game){
            if(trace){
                auto batch=trace->drain();
                if(!batch.empty()||state.etw){
                    if(!state.etw)stream={};
                    state.etw=true;
                    for(auto value:batch)stream.frames.add(value);
                    stream.summarize(state,int(batch.size()),std::accumulate(batch.begin(),batch.end(),0.));
                }else stream.poll(state);
            }else stream.poll(state);
            if(stats && monitoring && state.cpu>=0 && state.gpu>=0){peak=std::max(peak,state.edge);cpu+=state.cpu;gpu+=state.gpu;samples++;}
        }
        {std::lock_guard lock(mutex);shared.system=state;}
        pauseWorker(stop,1000*std::max(1,interval.load()));
    }
    finish();trace.reset();sensors.service=nullptr;winrt::uninit_apartment();
}
}
