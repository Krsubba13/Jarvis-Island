#include "../src/monitor.hpp"
#include "../src/network.hpp"
#include "../src/bridge.hpp"
#include "../src/media.hpp"
using namespace island::v1;
// Изолированные тестовые файлы в каталоге CTest. Системные параметры и
// реальный канал Display Control не используются.
int main(){
    home=fs::current_path()/L"fixtures";
    fs::create_directories(home);
    Config c; createProfile(c.file);
    c.set(L"label",L"Музыка"); c.set(L"interval",200,L"game.exe");
    if(c.read(L"label")!=L"Музыка"||c.get(L"interval",1,10,L"game.exe")!=10)return 1;
    if(!listed(L"A.exe;Игра.exe",L"игра.EXE")||listed(L"abc.exe",L"bc.exe"))return 2;
    if(Bridge::token(L"x\tSET")||Bridge::token(L"../test")||!Bridge::token(L"screen-1"))return 3;
    auto path=home/L"present.csv";
    std::ofstream(path)<<"Application,ProcessID,SwapChainAddress,MsBetweenPresents\nold,100,1,25\n";
    System systemState;systemState.pid=100;
    PresentStream source;source.poll(systemState);
    std::ofstream(path,std::ios::app)<<"app,99,1,16\napp,100,1,10\napp,100,2,70\napp,100,1,30\napp,100,1,";
    source.poll(systemState);
    if(systemState.graph.size()!=2||systemState.current!=50||systemState.maximum!=100)return 4;
    std::ofstream(path,std::ios::app)<<"5\n";
    source.poll(systemState);
    if(systemState.current!=200 || systemState.graph.size()!=3)return 5;
    auto analyzer=std::make_unique<Analyzer>();float pcm[512]{};
    visual=1;analyzer->publish(pcm);
    if(shared.spectrum[3]!=0)return 6;
    for(int i=0;i<512;i++)pcm[i]=float(.1*sin(2*std::numbers::pi*4*i/512));
    analyzer->publish(pcm);auto& spectrum=shared.spectrum;
    if(std::max_element(spectrum.begin(),spectrum.end())-spectrum.begin()!=3)return 7;
    if(NetworkMonitor::delta(100,300,.5)!=400||NetworkMonitor::delta(300,100,1)!=0||
        NetworkMonitor::delta(1,2,20)!=0)return 8;
    return 0;
}
