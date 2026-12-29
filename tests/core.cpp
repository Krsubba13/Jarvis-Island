#include "../src/core.hpp"
using namespace island::v1;
int main(){
    for(int hz:{60,120,144,240}){
        ScrollMotion motion;
        motion.shift(98.4,500);
        motion.advance(.05,hz);
        if(motion.position.x<=0 || motion.position.x>=20)return 51;
        for(int i=0;i<3;i++)motion.shift(98.4,500);
        for(int i=0;i<hz/12;i++)motion.advance(1./hz,hz);
        double mid=motion.position.x;
        motion.shift(-49.2,500);motion.advance(1./hz,hz);
        if(motion.position.x>=mid)return 52;
        motion.shift(1000,500);
        for(int i=0;i<hz;i++)motion.advance(1./hz,hz);
        if(motion.position.x!=500 || motion.advance(1.,hz))return 53;
        motion.reset(0);motion.shift(-100,500);
        if(motion.advance(1.,hz))return 54;
    }
    for(double factor:{1.,1.25,1.5,2.}){
        auto width=closedSpan(82,factor,110);
        if(std::abs((width-82)*factor-110./2.54)>.01)return 41;
        if(islandSpan(width,422,1)!=422 || closedSpan(594,factor,110)>602)return 42;
        if(std::abs(closedSpan(82,factor,0)-82-96./2.54)>.01)return 43;
    }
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
    // Включая смену направления до завершения движения и крайние скорости.
    for(int hz:{60,120,144,240})for(double speed:{.25,1.,2.}){
        Spring s;
        for(int target:{1,0,1,0}){
            int frames=target==1?hz/8:hz*3;
            for(int i=0;i<frames;++i){
                auto before=s.x;
                s.approach(target,1./hz,speed);
                if(s.x<0||s.x>1||(target?s.x<before:s.x>before))return 7;
                if(islandSpan(82,422,s.x)<82||islandSpan(82,422,s.x)>422)return 8;
            }
            if(!target&&(s.x!=0||s.velocity!=0))return 10;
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
