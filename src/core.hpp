#pragma once
#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>
#include <string>
#include <chrono>
namespace island::v1 {
// Интегрируем затухающую пружину короткими шагами. После сна пропускаем
// накопленный интервал, чтобы длинная пауза не разогнала панель.
struct Spring {
    double x{}, velocity{};
    bool step(double target, double seconds, double speed=1,double bounce=.5) {
        double remaining=std::min(seconds,.08)*speed;
        while(remaining>0){
            double dt=std::min(remaining,.004);
            velocity+=((target-x)*640-(52-20*std::clamp(bounce,0.,1.))*velocity)*dt;
            x+=velocity*dt;
            remaining-=dt;
        }
        if(std::abs(x-target)<.0008 && std::abs(velocity)<.02) {
            x=target; velocity=0; return false;
        }
        return true;
    }
};
// Абсолютное время сохраняется в профиле. После пробуждения пропущенные
// ежедневные сигналы объединяем в один и переходим к следующей местной дате.
inline time_t nextAlarm(time_t now,int minute){
    tm local{}; localtime_s(&local,&now);
    local.tm_hour=minute/60; local.tm_min=minute%60; local.tm_sec=0;
    local.tm_isdst=-1;
    auto due=mktime(&local);
    if(due<=now){ ++local.tm_mday; local.tm_isdst=-1; due=mktime(&local); }
    return due;
}
struct Frames {
    std::vector<double> ms;
    void add(double value){
        if(value>0 && std::isfinite(value)){
            if(ms.size()>=120000) ms.erase(ms.begin(),ms.begin()+10000);
            ms.push_back(value);
        }
    }
    // Для хвоста берём среднее время худших кадров и только затем обращаем.
    double fps(double fraction=1) const {
        if(ms.empty() || ms.size()*fraction<1) return 0;
        auto n=size_t(std::ceil(ms.size()*fraction));
        if(n==ms.size()) return 1000*n/std::accumulate(ms.begin(),ms.end(),0.);
        auto copy=ms;
        std::nth_element(copy.begin(),copy.begin()+n,copy.end(),std::greater<>());
        return 1000*n/std::accumulate(copy.begin(),copy.begin()+n,0.);
    }
};
}
