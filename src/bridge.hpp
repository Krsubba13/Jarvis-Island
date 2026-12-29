#pragma once
#include "platform.hpp"
#include <sstream>
#include <condition_variable>
#include <optional>
namespace island::v1 {
// Контракт JDC/1. Транспорт не запускает процессы, не запрашивает ключи
// телевизора и не читает файлы Display Control. Доступ только к локальному
// каналу текущего сеанса и только к серверу с тем же SID пользователя.
struct Device {
    Str id,name,input;int brightness=-1,volume=-1,mute=-1;bool online{};
    std::vector<Str> inputs;
    bool operator==(const Device&) const=default;
};
struct Handle {
    HANDLE value;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    operator HANDLE()const{return value;}
};
struct Bridge {
    std::mutex guard;
    std::condition_variable_any wake;
    std::vector<Device> devices;
    struct Request {Str text;ULONGLONG created;};
    std::deque<Request> pending;
    bool enabled=false,refresh=false;
    // Одинаковый выбор на вкладке и в настройках. Сортировка и появление
    // устройств больше не меняют адресата уже отрисованных кнопок.
    Str selected;
    size_t index(const std::vector<Device>& list){
        auto it=std::find_if(list.begin(),list.end(),[&](auto& d){return d.id==selected;});
        if(it==list.end())it=std::find_if(list.begin(),list.end(),[](auto& d){return d.online;});
        if(it==list.end())it=list.begin();
        if(it!=list.end())selected=it->id;
        return size_t(it-list.begin());
    }
    void next(){
        std::lock_guard lock(guard);
        if(!devices.empty())selected=devices[(index(devices)+1)%devices.size()].id;
        ++generation;
    }
    static bool trusted(HANDLE pipe){
        ULONG pid{};DWORD a=0,b=0;
        if(!GetNamedPipeServerProcessId(pipe,&pid)||!ProcessIdToSessionId(pid,&a)||
            !ProcessIdToSessionId(GetCurrentProcessId(),&b)||a!=b)return false;
        Handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid)};
        Handle server{},client{};
        if(!process||!OpenProcessToken(process,TOKEN_QUERY,&server.value)||!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&client.value))return false;
        alignas(TOKEN_USER) BYTE user[512]{},own[512]{};DWORD size=0;
        return GetTokenInformation(server,TokenUser,user,sizeof(user),&size)&&GetTokenInformation(client,TokenUser,own,sizeof(own),&size)
            && EqualSid(reinterpret_cast<TOKEN_USER*>(user)->User.Sid,reinterpret_cast<TOKEN_USER*>(own)->User.Sid);
    }
    static DWORD transfer(HANDLE pipe,void* payload,DWORD count,bool write){
        Handle event{CreateEventW(nullptr,TRUE,FALSE,nullptr)};if(!event)return 0;
        OVERLAPPED op{};op.hEvent=event;
        DWORD done{};
        BOOL ok=write?WriteFile(pipe,payload,count,&done,&op):ReadFile(pipe,payload,count,&done,&op);
        if(!ok && GetLastError()!=ERROR_IO_PENDING)return 0;
        if(!ok&&WaitForSingleObject(event,400)!=WAIT_OBJECT_0)CancelIoEx(pipe,&op);
        return GetOverlappedResult(pipe,&op,&done,TRUE)?done:0;
    }
    static bool token(const Str& s){
        return !s.empty()&&s.size()<=64&&s.find_first_not_of(L"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_.-")==Str::npos;
    }
    static std::optional<std::vector<Device>> query(Str command){
        Handle pipe{CreateFileW(LR"(\\.\pipe\Jarvis.DisplayControl.v1)",GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
            FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr)};
        // Допускается повтор открытия занятого канала, но никогда не
        // повторяем запись уже отправленной команды после тайм-аута.
        if(pipe.value==INVALID_HANDLE_VALUE && GetLastError()==ERROR_PIPE_BUSY &&
            WaitNamedPipeW(LR"(\\.\pipe\Jarvis.DisplayControl.v1)",80))
            pipe.value=CreateFileW(LR"(\\.\pipe\Jarvis.DisplayControl.v1)",GENERIC_READ|GENERIC_WRITE,0,nullptr,
                OPEN_EXISTING,FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
        if(pipe.value==INVALID_HANDLE_VALUE||!trusted(pipe))return {};
        DWORD pipeMode=PIPE_READMODE_MESSAGE;
        if(!SetNamedPipeHandleState(pipe,&pipeMode,nullptr,nullptr))return {};
        Str request=L"JDC/1\t"+command+L"\n";DWORD size=DWORD(request.size()*2);
        if(transfer(pipe,request.data(),size,true)!=size)return {};
        wchar_t buffer[8192]{};DWORD bytes=transfer(pipe,buffer,sizeof(buffer),false);
        if(!bytes||bytes%2)return {};
        std::wistringstream stream(Str(buffer,bytes/2));Str line;
        if(!std::getline(stream,line)||line!=L"JDC/1\tOK")return {};
        std::vector<Device> result;
        while(result.size()<32&&std::getline(stream,line)){
            std::wistringstream fields(line);std::vector<Str> row;Str field;
            while(std::getline(fields,field,L'\t'))row.push_back(field);
            if(row.size()<7||!token(row[0]))continue;
            Device d;d.id=row[0];d.name=row[1];d.online=row[2]==L"1";
            auto read=[](Str value){
                if(value.empty()||value.size()>3||value.find_first_not_of(L"0123456789")!=Str::npos)return -1;
                return std::min(100,_wtoi(value.c_str()));
            };
            d.brightness=read(row[3]);d.volume=read(row[4]);d.mute=read(row[5]);d.input=row[6];
            for(size_t i=7;i<row.size();i++)if(token(row[i]))d.inputs.push_back(row[i]);
            result.push_back(d);
        }
        return result;
    }
    void active(bool show){
        std::lock_guard lock(guard);
        if(enabled==show)return;
        enabled=show;refresh=show;wake.notify_one();
    }
    void enqueue(Str command){
        if(pending.size()>=16)return;
        pending.push_back({std::move(command),GetTickCount64()});
        wake.notify_one();
    }
    void send(Str command){
        std::lock_guard lock(guard);
        enqueue(std::move(command));
    }
    // Последнее значение одного ползунка вытесняет промежуточное. При
    // быстрых нажатиях +/- считаем от цели, пока ТВ ещё отвечает на шаг.
    struct Aim {int value;ULONGLONG until;};
    std::map<Str,Aim> aims;
    void adjust(const Str& id,const Str& key,int actual,int delta){
        std::lock_guard lock(guard);
        auto prefix=L"SET\t"+id+L"\t"+key+L"\t";
        auto& aim=aims[prefix];
        auto now=GetTickCount64();
        int value=std::clamp((delta && aim.until>now?aim.value:actual)+delta,0,100);
        Str command=prefix+number(value);
        aim={value,now+900};
        if(!pending.empty() && pending.back().text.starts_with(prefix))
            pending.back()={command,now};
        else enqueue(command);
    }
    void run(std::stop_token stop){
        using Clock=std::chrono::steady_clock;
        auto nextPoll=Clock::now();
        unsigned misses=0;
        int replies=0;
        std::unique_lock lock(guard);
        while(!stop.stop_requested()){
            if(!enabled && pending.empty())wake.wait(lock,stop,[&]{return enabled||!pending.empty();});
            else wake.wait_until(lock,stop,nextPoll,[&]{return refresh||!enabled||!pending.empty();});
            if(stop.stop_requested())break;
            while(!pending.empty() && GetTickCount64()-pending.front().created>900)pending.pop_front();
            if(!enabled && pending.empty())continue;
            Str command=L"LIST";
            if(!pending.empty()){command=std::move(pending.front().text);pending.pop_front();}
            refresh=false;
            lock.unlock();
            auto latest=query(command);
            lock.lock();
            if(latest){
                misses=0;
                if(devices!=*latest){devices=std::move(*latest);++generation;}
            }else if(++misses>=2){
                if(!devices.empty()){devices.clear();++generation;}
                pending.clear();aims.clear();
            }
            // SET подтверждает приём. Значение читаем повторно из снимка
            // оборудования. В покое и при закрытом экране опрос не нужен.
            if(command!=L"LIST")replies=4;
            int delay=enabled?850:0;
            if(replies>0){delay=replies==4?90:240;--replies;}
            if(!latest)delay=misses==1?120:1800;
            nextPoll=Clock::now()+std::chrono::milliseconds(delay);
        }
    }
};
inline Bridge bridge;
}
