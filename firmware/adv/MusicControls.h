#pragma once
MusicMode musicMode=MusicMode::Sequence;
bool musicList=false,musicError=false;
String musicPath;
uint32_t musicElapsed=0,musicClockAt=0,musicUiAt=0;
unsigned musicProgress=0;
int musicIndex() {
    auto at=std::find(files.begin(),files.end(),musicPath);
    return at==files.end()?fileIndex:int(at-files.begin());
}
void musicVolume(int direction) {
    volume=std::max(0,std::min(255,volume+direction*8));
    M5Cardputer.Speaker.setVolume(volume);dirty=true;
}
void musicToggle() {
    if(listDirectory){message("Scanning music...");return;}
    if(files.empty()){message("Add MP3 / WAV to /Music");return;}
    if(decoder && (!musicList || files[fileIndex]==musicPath))paused=!paused;
    else playFile(files[fileIndex]);
    musicClockAt=millis();dirty=true;
}
void musicSkip(int direction) {
    if(listDirectory || files.empty())return;
    fileIndex=musicNext(int(files.size()),decoder?musicIndex():fileIndex,direction,false,musicMode,esp_random());
    playFile(files[fileIndex]);
}
void musicEnded(bool failed) {
    int next=failed?-1:musicNext(int(files.size()),musicIndex(),1,true,musicMode,esp_random());
    stopAudio();musicError=failed;musicProgress=failed?musicProgress:100;
    if(next>=0 && !listDirectory){fileIndex=next;playFile(files[fileIndex]);}
    else message(failed?"Audio failed / Enter retries":"Tape ended / Enter plays");
}
void musicSeekTrack(int direction) {
    if(!decoder || !audioSource)return;
    bool wasPaused=paused,ok;
    if(audioIsWav) {
        ok=static_cast<MusicWav*>(decoder)->seekBy(direction);
        if(ok)ok=audioOut.begin();
    } else {
        uint32_t target=musicSeek(0,audioSource->getSize(),audioSource->getPos(),direction,1);
        // Start with a fresh decoder/reservoir so no pre-seek PCM leaks out.
        String path=musicPath;playFile(path);
        ok=decoder && static_cast<MusicMp3*>(decoder)->seekTo(target);
    }
    if(!ok){stopAudio();musicError=true;message("Seek failed / Enter retries");}
    else {paused=wasPaused;musicClockAt=millis();message("Seek 5% / MP3 approximate");}
    dirty=true;
}
bool musicKey(char c) {
    if(c==' '){musicToggle();return true;}
    if(c=='m'){musicMode=MusicMode((unsigned(musicMode)+1)%4);dirty=true;return true;}
    if(c=='l'){musicList=!musicList;dirty=true;return true;}
    if(c=='n'||c=='p'){musicSkip(c=='n'?1:-1);return true;}
    if(c=='['||c==']'){musicSeekTrack(c==']'?1:-1);return true;}
    if(c=='x'){stopAudio();musicError=false;message("Stopped / Enter plays");return true;}
    if(c=='-'||c=='='){musicVolume(c=='='?1:-1);return true;}
    return false;
}
void musicTick() {
    uint32_t now=millis();
    if(decoder && !paused)musicElapsed+=now-musicClockAt;
    musicClockAt=now;
    if(page!=Page::Music)return;
    if(decoder && audioSource)musicProgress=audioIsWav?static_cast<MusicWav*>(decoder)->percent():musicPercent(0,audioSource->getSize(),audioSource->getPos());
    if(decoder && !paused && now-musicUiAt>=250){musicUiAt=now;dirty=true;}
}
