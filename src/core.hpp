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
    // Размер окна движется только к цели. При смене направления гасим
    // прежнюю скорость, иначе панель ещё несколько кадров идёт от курсора.
    bool approach(double target,double seconds,double speed=1){
        double start=x;
        if((target-x)*velocity<=0)velocity=0;
        step(target,seconds,speed,0);
        if((target-x)*(target-start)<=0){x=target;velocity=0;}
        return x!=start||x!=target;
    }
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
// Внутренние элементы не растягиваем по горизонтали. В широком окне
// добавляем поля, в узком равномерно вписываем всю панель. Обратное
// преобразование используется и для ввода мыши, включая захват ползунка.
struct IslandLayout {
    static constexpr float designWidth=422;
    float zoom=1,left{},top{};
    static IslandLayout fit(float width,float height){
        float fitScale=std::min(1.f,width/designWidth);
        return {fitScale,(width-designWidth*fitScale)/2,height*(1-fitScale)/2};
    }
    float localX(float x)const{return (x-left)/zoom;}
    float localY(float y)const{return (y-top)/zoom;}
};
// Колесо и тачпад изменяют общую цель, без очереди отдельных анимаций.
// Первый кадр после простоя ограничен периодом монитора. Тормозим до
// границы без отскока, при смене направления сразу гасим старую скорость.
struct ScrollMotion {
    Spring position;
    double goal{};
    bool starting{};
    void reset(double value){position={value};goal=value;starting=false;}
    void shift(double distance,double limit){
        if(!distance)return;
        if(position.x==goal)starting=true;
        if((goal-position.x)*distance<0)goal=position.x;
        goal=std::clamp(goal+distance,0.,limit);
    }
    bool advance(double dt,int hz){
        if(position.x==goal)return false;
        position.approach(goal,starting?std::min(dt,1./std::max(hz,1)):dt,1.52);
        starting=false;
        if(std::abs(goal-position.x)<.06)reset(goal);
        return true;
    }
};
// Добавляем сантиметр только к часам, пока нет других виджетов.
// Если драйвер не сообщает плотность матрицы, используем масштаб интерфейса.
// У предельной ширины оставляем контент видимым в границах буфера окна.
inline double closedSpan(double content,double factor,unsigned rawDpi){
    const double pixels=(rawDpi>=30 && rawDpi<=1000 ? double(rawDpi) : 96.*factor)/2.54;
    return std::min(602.,content+pixels/factor);
}
inline double islandSpan(double closed,double opened,double progress){
    return std::lerp(closed,opened,std::clamp(progress,0.,1.));
}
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
