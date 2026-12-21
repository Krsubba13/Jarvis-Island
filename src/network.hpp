#pragma once
#include "platform.hpp"
namespace island::v1 {
// Скорости в байтах/с. Выбираем один интерфейс, не складывая VPN
// с физическим каналом. При ручном выборе не подменяем отключённый адаптер.
struct NetworkMonitor {
    struct Counters {uint64_t received,sent;};
    std::map<unsigned,Counters> previous;
    uint64_t stamp{},holdUntil{};
    unsigned selected{};
    Network view;
    static double delta(uint64_t a,uint64_t b,double seconds){
        return seconds<=0||seconds>15||b<a?0:double(b-a)/seconds;
    }
    void sample(){
        MIB_IF_TABLE2* raw{};
        if(GetIfTable2Ex(MibIfTableNormal,&raw)!=NO_ERROR){view={};previous.clear();return;}
        std::unique_ptr<MIB_IF_TABLE2,decltype(&FreeMibTable)> table(raw,FreeMibTable);
        auto now=GetTickCount64();double elapsed=(now-stamp)/1000.;stamp=now;
        std::map<unsigned,Counters> next;view.adapters.clear();
        double score=-1,down=0,up=0;unsigned winner=0;Str name;
        for(ULONG i=0;i<raw->NumEntries;i++){
            auto& row=raw->Table[i];
            if(row.Type==IF_TYPE_SOFTWARE_LOOPBACK||row.OperStatus!=IfOperStatusUp)continue;
            unsigned index=row.InterfaceIndex;view.adapters.emplace_back(index,row.Alias);
            next[index]={row.InOctets,row.OutOctets};
            if(adapter&&adapter!=index)continue;
            auto last=previous.find(index);if(last==previous.end())continue;
            double rx=delta(last->second.received,row.InOctets,elapsed),tx=delta(last->second.sent,row.OutOctets,elapsed);
            double rank=(rx+tx+1)*(selected==index?1.35:1)*(row.InterfaceAndOperStatusFlags.HardwareInterface?1.15:1);
            if(rank>score){winner=index;down=rx;up=tx;score=rank;name=row.Alias;view.wireless=row.Type==IF_TYPE_IEEE80211;}
        }
        previous.swap(next);
        if(winner!=selected||elapsed>15){
            view.down=view.up=0;view.history.clear();selected=winner;holdUntil=0;
        }
        view.name=name;
        double weight=1-exp(-elapsed/.85);
        view.down+=(down-view.down)*weight;view.up+=(up-view.up)*weight;
        if(std::max(view.down,view.up)>=networkThreshold*1000.)holdUntil=now+2300;
        view.active=winner&&now<holdUntil;
        view.history.push_back({view.down,view.up});if(view.history.size()>80)view.history.pop_front();
    }
};
inline void networkLoop(std::stop_token stop){
    NetworkMonitor monitor;
    while(!stop.stop_requested()){
        if(networkEnabled){
            try{monitor.sample();}catch(...){monitor={};log("adapter unavailable");}
        }else monitor={};
        {std::lock_guard lock(mutex);shared.network=monitor.view;}
        pauseWorker(stop,networkEnabled?networkPeriod.load():1000);
    }
}
}
