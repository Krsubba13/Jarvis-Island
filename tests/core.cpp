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
