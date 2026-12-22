#include "../src/core.hpp"
using namespace island::v1;
int main(){
    for(int rate:{60,120,144,240}){
        Spring s;
        for(int target:{1,0}){
            for(int i=0;i<rate;++i)s.step(target,1./rate);
            if(s.x!=target || s.velocity!=0)return 1;
        }
    }
    for(int hz:{60,120,144})for(double bounce:{0.,.5,1.}){
        Spring s;
        for(int i=0;i<hz;i++)s.step((i/3)%2,1./hz,1,bounce);
        for(int i=0;i<2*hz;i++)s.step(0,1./hz,1,bounce);
        if(s.x!=0||s.velocity!=0)return 6;
    }
    // Проверяем реальный выход за точку останова и обратимость координат.
    for(int hz:{60,120,144,240}){
        Spring s;
        double widest=0,narrowest=422;
        for(int i=0;i<hz;i++){
            s.step(1,1./hz,1,1);
            widest=std::max(widest,islandSpan(82,422,s.x,5));
        }
        for(int i=0;i<hz;i++){
            s.step(0,1./hz,1,1);
            narrowest=std::min(narrowest,islandSpan(82,422,s.x,5));
        }
        if(widest<=422||widest>437||narrowest>=82||narrowest<77||s.x!=0)return 7;
        for(int i=0;i<2*hz;++i){
            s.step(i<hz?1:0,1./hz,1,0);
            if(s.x<0||s.x>1)return 8;
        }
    }
    for(float width:{360.f,422.f,550.f}){
        auto fit=IslandLayout::fit(width,600);
        if(std::abs(fit.localX(width/2)-211)>.01||std::abs(fit.localY(300)-300)>.01)return 9;
    }
    Frames f;
    f.add(-1); f.add(NAN);
    if(f.fps())return 2;
    for(int i=0;i<999;i++) f.add(10);
    if(f.fps(.001))return 3;
    f.add(20);
    if(f.fps(.001)!=50 || std::abs(f.fps(.01)-1000./11)>.001 || std::abs(f.fps()-1000000./10010)>.001)return 4;
    auto now=time(nullptr);
    for(int i=0;i<1440;i++)if(nextAlarm(now,i)<=now)return 5;
}
