#pragma once
#include <winrt/Windows.Media.Playback.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Storage.h>
#include <set>
namespace island::v1 {
namespace playback=winrt::Windows::Media::Playback;
inline constexpr uint64_t localSession=UINT64_MAX;
// Только явные отметки сохраняются в профиле. Убираем разделители полей
// и ограничиваем длину строк из недоверенных метаданных проигрывателей.
inline Str trackKey(const Media& m){
    auto field=[](Str value){
        value=value.substr(0,320);
        for(auto& ch:value)if(ch<32)ch=L' ';
        return value;
    };
    return field(m.title)+L"\t"+field(m.artist)+L"\t"+field(m.source);
}
struct Favorites {
    std::set<Str> entries;
    fs::path file=home/L"favorites.tsv";
    Favorites(){
        std::error_code ec;
        if(fs::file_size(file,ec)>4*1024*1024||ec)return;
        std::ifstream input(file);std::string line;
        while(entries.size()<1000&&std::getline(input,line))try{
            if(line.size()<4096&&std::count(line.begin(),line.end(),'\t')==2)entries.insert(Str(winrt::to_hstring(line)));
        }catch(...){}
    }
    bool toggle(const Str& key){
        auto next=entries;
        if(!next.erase(key)){
            if(next.size()>=1000)return false;
            next.insert(key);
        }
        auto temp=file;temp+=L".tmp";
        std::ofstream out(temp,std::ios::trunc);
        for(auto& item:next)out<<winrt::to_string(item)<<'\n';
        out.close();
        if(!out||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return false;
        entries.swap(next);return true;
    }
};
// Плейлист создаётся исключительно для выбранных файлов. Список браузера
// через системную медиасессию не предоставляется. Команды не эмулируют ввод.
struct LocalQueue {
    playback::MediaPlayer player{nullptr};
    playback::MediaPlaybackList list{nullptr};
    std::vector<Str> names;
    bool active{};
    void load(const std::vector<fs::path>& files,std::stop_token stop){
        playback::MediaPlaybackList next;
        std::vector<Str> tracks;
        for(auto& path:files){
            if(stop.stop_requested())return;
            try{
                auto file=bounded(winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(path.wstring()));
                auto source=winrt::Windows::Media::Core::MediaSource::CreateFromStorageFile(file);
                next.Items().Append(playback::MediaPlaybackItem(source));
                tracks.push_back(path.stem().wstring());
            }catch(...){}
        }
        if(tracks.empty())throw winrt::hresult_error(E_INVALIDARG);
        playback::MediaPlayer fresh;
        fresh.CommandManager().IsEnabled(false);
        fresh.AutoPlay(false);fresh.Source(next);
        if(player)player.Close();
        player=fresh;list=next;names=std::move(tracks);active=false;
    }
    void select(unsigned index){
        if(!list||index>=names.size())return;
        if(list.CurrentItemIndex()!=index)list.MoveTo(index);
        active=true;player.Play();
    }
    void leave(){if(active)player.Pause();active=false;}
    void command(int action,int value){
        if(!active)return;
        auto state=player.PlaybackSession();
        switch(action){
        case 1:if(state.PlaybackState()==playback::MediaPlaybackState::Playing)player.Pause();else player.Play();break;
        case 2:list.MovePrevious();break;
        case 3:list.MoveNext();break;
        case 7:if(state.CanSeek())state.Position(state.NaturalDuration()*std::clamp(value,0,100)/100);break;
        case 10:list.ShuffleEnabled(!list.ShuffleEnabled());break;
        case 11:{
            bool one=player.IsLoopingEnabled(),all=list.AutoRepeatEnabled();
            player.IsLoopingEnabled(!one&&!all);list.AutoRepeatEnabled(one);break;
        }}
    }
    void snapshot(Media& m){
        if(listingSessions)m.localTracks=names;
        if(!active)return;
        auto state=player.PlaybackSession();
        unsigned index=list.CurrentItemIndex();if(index>=names.size())index=0;
        m.trackIndex=index;m.title=names[index];m.source=L"Jarvis Island";m.id=localSession;
        m.connected=m.manual=m.toggle=m.canRepeat=true;
        m.canShuffle=m.next=m.previous=names.size()>1;
        m.shuffle=list.ShuffleEnabled();m.repeat=player.IsLoopingEnabled()?1:list.AutoRepeatEnabled()?2:0;
        m.playing=state.PlaybackState()==playback::MediaPlaybackState::Playing;
        m.length=state.NaturalDuration().count()/1e7;m.position=state.Position().count()/1e7;
        m.seek=state.CanSeek();m.updated=GetTickCount64();
    }
    ~LocalQueue(){if(player)try{player.Close();}catch(...){}}
};
}
