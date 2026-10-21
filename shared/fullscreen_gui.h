#pragma once
#include <cstring>
#include "preview_layout.h"
#include "photo_ui.h"
namespace pocket {
// Edge-only refresh: the center remains untouched except an active countdown.
template<typename Canvas> void drawFullscreenGui(Canvas& c,const CameraGuiState& state) {
    c.fillRect(0,0,240,12,CameraGuiBackground);c.fillRect(0,123,240,12,CameraGuiBackground);c.setTextSize(1);
    auto text=[&](int x,int y,const char* source,unsigned limit,uint16_t color) {
        char value[40];unsigned n=0;if(!source)source="--";
        while(n<limit&&source[n]) {char a=source[n];value[n]=(a>=32&&a<=126)?a:'?';++n;}value[n]=0;
        if(n) {c.setTextColor(color,CameraGuiBackground);c.setCursor(x,y);c.print(value);}
    };
    text(3,2,state.style,8,CameraGuiText);text(63,2,state.zoom,5,state.exposureMode?CameraGuiText:CameraGuiAmber);
    char value[40];
    if(state.video) {
        if(state.recording) std::snprintf(value,sizeof(value),"REC %lu:%02lu",static_cast<unsigned long>(state.seconds/60),static_cast<unsigned long>(state.seconds%60));
        else std::snprintf(value,sizeof(value),"%s",state.busy?"BUSY":"VIDEO");
        text(105,2,value,16,state.recording?CameraGuiRed:CameraGuiText);
    } else {
        unsigned delay=state.timer?state.timer:state.timerDelay;
        if(delay) {std::snprintf(value,sizeof(value),"T%us",delay);text(105,2,value,6,CameraGuiAmber);}
        if(state.guide&&std::strcmp(state.guide,"OFF")) {
            std::snprintf(value,sizeof(value),"%s%s",state.guide,state.grid?" G":"");text(153,2,value,8,CameraGuiMuted);
        } else if(state.grid) text(153,2,"GRID",4,CameraGuiMuted);
    }
    if(state.battery<0) std::snprintf(value,sizeof(value),"--%%");
    else std::snprintf(value,sizeof(value),"%d%%",std::min(100,state.battery));
    text(212,2,value,4,state.battery>=0&&state.battery<=20?CameraGuiAmber:CameraGuiText);
    text(3,125,state.linkLabel?state.linkLabel:(state.wifi?"WiFi":"OFF"),5,state.error?CameraGuiRed:CameraGuiGreen);
    std::snprintf(value,sizeof(value),"%u.%ufps",state.fpsTenths/10,state.fpsTenths%10);text(42,125,value,7,CameraGuiMuted);
    if(state.wifi&&state.rssi<0) std::snprintf(value,sizeof(value),"%ddB",state.rssi);
    else std::snprintf(value,sizeof(value),"--dB");text(89,125,value,6,CameraGuiMuted);
    text(126,125,state.sd?(state.spaceLabel?state.spaceLabel:"SD OK"):"NO SD",10,state.sd?CameraGuiGreen:CameraGuiAmber);
    if(!state.video) {
        std::snprintf(value,sizeof(value),"EC%+d",state.exposure);
        text(209,125,value,5,state.exposureMode?CameraGuiAmber:CameraGuiMuted);
    } else text(209,125,state.sound?"SND":"MUTE",4,CameraGuiMuted);
    if(state.showMessage) {
        c.fillRect(0,111,240,12,CameraGuiBackground);
        text(3,113,state.status,39,state.error?CameraGuiRed:CameraGuiText);
    }
    if(!state.video) drawSelfTimer(c,state.timer,100,50);
}
}
