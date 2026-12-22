#pragma once
inline int listTab{},listOffset{},listLimit{};
inline void showList(int tab){
    listTab=tab;listOffset=0;selectPage(15);
}
inline void chooseAudio(){
    // Выбор не начинает воспроизведение. Чтение выполняет медиапоток,
    // поэтому открытый браузер продолжает играть до решения пользователя.
    std::vector<wchar_t> buffer(32768);
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=panel.hwnd;dialog.lpstrFilter=L"Audio\0*.mp3;*.m4a;*.wav;*.flac;*.aac;*.wma;*.ogg\0";
    dialog.lpstrFile=buffer.data();dialog.nMaxFile=DWORD(buffer.size());
    dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST;
    if(!GetOpenFileNameW(&dialog))return;
    std::vector<fs::path> files;
    fs::path first=buffer.data();
    auto name=buffer.data()+wcslen(buffer.data())+1;
    if(!*name)files.push_back(first);
    else while(*name&&files.size()<128){files.push_back(first/name);name+=wcslen(name)+1;}
    {std::lock_guard lock(mutex);pendingFiles=std::move(files);}
    ++mediaEvents;showList(1);
}
inline void playlist(Canvas& c){
    auto& m=data.media;
    c.text(tr(L"Треки",L"Tracks"),21,59,221,41,20,c.ink,1);
    pill(c,tr(L"←  Плеер",L"←  Player"),306,63,97,32,[]{selectPage(5);});
    Str labels[]={tr(L"Источники",L"Sources"),tr(L"Очередь",L"Queue"),tr(L"Избранное",L"Favorites")};
    for(int i=0;i<3;i++)pill(c,labels[i],16+i*131.f,110,126,33,[i]{showList(i);},i==listTab);
    int count=int(listTab==0?m.sessions.size():listTab==1?m.localTracks.size():m.favorites.size());
    listLimit=std::max(0,count-5);listOffset=std::clamp(listOffset,0,listLimit);
    if(!count)c.text(listTab==0?tr(L"Нет доступных сессий",L"No sessions"):
        listTab==1?tr(L"Выберите аудиофайлы для очереди",L"Choose audio files to queue"):
        tr(L"Отметьте трек сердцем в плеере",L"Like a track in the player"),20,181,382,107,15,c.muted,1,true);
    for(int i=listOffset;i<std::min(count,listOffset+5);i++){
        float y=155+43.f*(i-listOffset);
        Str label;bool current=false;Action action;
        if(!listTab){
            auto [id,title]=m.sessions[i];label=title;current=id==m.id;
            action=[id]{transport(13,0,id);selectPage(5);};
        }else if(listTab==1){
            label=m.localTracks[i];current=m.id==localSession&&int(m.trackIndex)==i;
            action=[i]{transport(14,i);selectPage(5);};
        }else{
            auto key=m.favorites[i];label=key;
            std::replace(label.begin(),label.end(),L'\t',L' ');
            current=key==trackKey(m);
            action=[key]{transport(12,0,0,key);};
        }
        c.box(16,y,390,38,12,current?c.accent:c.ink,current?.18f:.065f);
        c.text(label,29,y,328,38,13,current?c.accent:c.ink,1);
        c.text(listTab==2?L"\xEB52":L"\xE768",363,y,32,38,15,listTab==2?0xff6484:c.ink,2,true);
        if(listTab==2)c.hit(358,y,48,38,action);else c.hit(16,y,390,38,action);
    }
    scrollBar(c,413,155,210,5,listOffset,listLimit);
    pill(c,L"↑",17,380,43,33,[]{listOffset=std::max(0,listOffset-5);});
    pill(c,L"↓",66,380,43,33,[]{listOffset=std::min(listLimit,listOffset+5);});
    c.text(number(count),112,380,47,33,13,c.muted,1,true);
    if(!listTab)pill(c,tr(L"Автовыбор",L"Automatic"),161,380,118,33,[]{transport(13);selectPage(5);},!m.manual);
    pill(c,tr(L"Файлы…",L"Files…"),286,380,118,33,chooseAudio);
    c.text(!listTab?tr(L"Windows показывает текущий трек каждого источника",L"Windows shows the current track for each source"):
        listTab==1?tr(L"Выбор файлов заменяет локальную очередь",L"Selecting files replaces the local queue"):
        tr(L"Хранится на этом ПК. Нажмите ♥ для удаления",L"Saved on this PC. Select ♥ to remove"),14,423,394,28,12,c.muted,0,true);
}
inline int resultCode{};
inline ULONGLONG resultUntil{};
inline void mediaFeedback(Canvas& c){
    if(GetTickCount64()>=resultUntil)return;
    Str label;
    switch(resultCode){
    case -15:label=tr(L"Откройте Яндекс Музыку из настроек",L"Launch Yandex Music from settings");break;
    case -16:label=tr(L"Недоступно в этом режиме Яндекс Музыки",L"Unavailable in this playback mode");break;
    case 17:label=tr(L"Команда отправлена в Яндекс Музыку",L"Sent to Yandex Music");break;
    case -10:label=tr(L"Источник не поддерживает перемешивание",L"Source declined shuffle");break;
    case -11:label=tr(L"Источник не поддерживает повтор",L"Source declined repeat");break;
    case -12:label=tr(L"Не удалось сохранить избранное",L"Could not save favorites");break;
    case -14:label=tr(L"Не удалось открыть аудиофайл",L"Could not open audio");break;
    case 10:label=tr(L"Перемешивание · команда принята",L"Shuffle request accepted");break;
    case 11:label=tr(L"Повтор · команда принята",L"Repeat request accepted");break;
    case 12:label=tr(L"Избранное Jarvis Island обновлено",L"Island favorites updated");break;
    default:return;
    }
    c.box(38,106,346,32,16,c.light?0xe1e6f0:0x222730);
    c.text(label,43,106,336,32,13,c.ink,1,true);
}
