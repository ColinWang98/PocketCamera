#pragma once
#include "music_playback.h"
#include <cstdio>
#include <initializer_list>
namespace pocket {
struct MusicGuiState {
    const char* title="NO TAPE",*error=nullptr;
    int track=0,count=0,volume=0;
    unsigned progress=0,seconds=0;
    MusicMode mode=MusicMode::Sequence;
    bool playing=false,paused=false,scanning=false,list=false,approximate=false;
    const char* rows[4]{};
    int first=0,cursor=0,active=-1;
};
template<class Canvas> void drawMusicGui(Canvas& c,const MusicGuiState& s) {
    constexpr uint16_t paper=0xef19,ink=0x2124,orange=0xdba5,muted=0x8c0f,tape=0xd5f3;
    c.fillRect(0,0,240,135,paper);c.setTextSize(1);
    auto text=[&](int x,int y,const char* value,uint16_t fg,uint16_t bg){c.setTextColor(fg,bg);c.setCursor(x,y);c.print(value);};
    char line[48];
    c.fillRect(0,0,240,16,ink);
    text(7,4,"POCKET TAPE",paper,ink);
    text(149,4,s.scanning?"SCANNING":s.paused?"II PAUSE":s.playing?"> PLAY":"[] STOP",orange,ink);
    if(s.list) {
        for(int i=0;i<4;++i) {
            int n=s.first+i,y=23+i*18;bool selected=n==s.cursor;
            uint16_t bg=selected?ink:paper,fg=selected?paper:ink;
            c.fillRect(7,y-2,226,16,bg);
            std::snprintf(line,sizeof(line),"%c%03d",n==s.active?'>':' ',n+1);
            if(s.rows[i]) {
                text(9,y,line,selected?orange:muted,bg);
                c.setClipRect(38,y,191,10);text(39,y,s.rows[i],fg,bg);c.clearClipRect();
            }
        }
    } else {
        c.setClipRect(9,21,222,10);text(10,22,s.title,ink,paper);c.clearClipRect();
        c.fillRect(9,36,222,53,tape);c.drawRect(9,36,222,53,ink);
        c.fillRect(13,40,214,11,orange);text(17,42,"NORMAL / TYPE I",ink,orange);
        text(177,42,"MP3/WAV",ink,orange);
        c.fillRect(79,56,82,23,ink);
        text(91,64,MusicModeNames[unsigned(s.mode)],paper,ink);
        c.drawFastHLine(48,53,145,ink);c.drawFastHLine(48,81,145,ink);
        static const int8_t dx[]={9,6,0,-6,-9,-6,0,6},dy[]={0,6,9,6,0,-6,-9,-6};
        unsigned phase=s.playing&&!s.paused?s.seconds%8:0;
        for(int x:{53,187}) {
            c.fillCircle(x,67,14,paper);c.drawCircle(x,67,14,ink);c.drawCircle(x,67,4,ink);
            for(int j=0;j<4;++j){unsigned p=(phase+j*2)%8;c.drawLine(x+dx[p]/2,67+dy[p]/2,x+dx[p],67+dy[p],j==0?orange:ink);}
            c.fillCircle(x,67,2,ink);
        }
        for(int x:{14,225})for(int y:{40,84})c.fillCircle(x,y,1,ink);
    }
    c.fillRect(9,94,222,3,muted);c.fillRect(9,94,int(222*(s.progress>100?100:s.progress)/100),3,orange);
    std::snprintf(line,sizeof(line),"%02d/%02d %s %s%u%%",s.count?s.track+1:0,s.count,MusicModeNames[unsigned(s.mode)],s.approximate?"~":"",s.progress);
    text(9,101,line,ink,paper);
    std::snprintf(line,sizeof(line),"VOL %u",unsigned(s.volume)*100/255);text(183,101,line,ink,paper);
    if(s.error)text(9,114,s.error,ink,paper);
    else text(9,114,s.list?"ENTER PLAY  L TAPE  M MODE":"L LIST  M MODE  [ ] SEEK 5%",ink,paper);
    text(9,125,"N/P TRACK  SPACE PLAY  ` HOME",muted,paper);
}
}
