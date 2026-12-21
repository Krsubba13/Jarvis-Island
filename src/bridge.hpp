#pragma once
#include "platform.hpp"
#include <sstream>
namespace island::v1 {
// Контракт JDC/1. Транспорт не запускает процессы, не запрашивает ключи
// телевизора и не читает файлы Display Control. Доступ только к локальному
// каналу текущего сеанса и только к серверу с тем же SID пользователя.
struct Device {
    Str id,name,input;int brightness=-1,volume=-1,mute=-1;bool online{};
    std::vector<Str> inputs;
};
struct Handle {
    HANDLE value;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    operator HANDLE()const{return value;}
};
struct Bridge {
    std::mutex guard;std::vector<Device> devices;Str pending;
    std::atomic<bool> enabled{};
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
    static std::vector<Device> query(Str command){
        Handle pipe{CreateFileW(LR"(\\.\pipe\Jarvis.DisplayControl.v1)",GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
            FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr)};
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
    void send(Str command){std::lock_guard lock(guard);pending=command;}
    void run(std::stop_token stop){
        int ticks=0;
        while(!stop.stop_requested()){
            if(enabled){
                Str command;
                {std::lock_guard lock(guard);pending.swap(command);}
                if(!command.empty()||ticks++%30==0){
                    auto latest=query(command.empty()?L"LIST":command);
                    std::lock_guard lock(guard);devices=std::move(latest);
                }
            }else ticks=0;
            pauseWorker(stop,100);
        }
    }
};
inline Bridge bridge;
}
