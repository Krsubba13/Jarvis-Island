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
    // Проверяем очередь без обращения к установленной панели. Разные
    // свойства не должны затирать друг друга, шаги одной шкалы суммируются.
    Bridge test;
    test.adjust(L"display-2",L"volume",30,5);
    test.adjust(L"display-2",L"volume",30,5);
    test.send(L"SET\tdisplay-2\tmute\t1");
    test.adjust(L"display-2",L"brightness",99,5);
    test.send(L"SCAN");
    if(test.pending.size()!=4 || test.pending.front().text!=L"SET\tdisplay-2\tvolume\t40" ||
       test.pending[2].text!=L"SET\tdisplay-2\tbrightness\t100" || test.pending.back().text!=L"SCAN")return 51;
    Device offline{},online{};
    offline.id=L"display-1";online.id=L"display-2";online.online=true;
    test.devices={offline,online};
    if(test.index(test.devices)!=1)return 52;
    std::reverse(test.devices.begin(),test.devices.end());
    if(test.index(test.devices)!=0)return 53;
    test.next();if(test.index(test.devices)!=1)return 54;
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
