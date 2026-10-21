#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace pocket {
struct CameraPreviewRect { int x,y,w,h; };
constexpr CameraPreviewRect CameraPreview{4,18,152,99};
struct CameraGuiState {
    const char* style; const char* zoom; const char* status;
    bool video,wifi,sd,sound,busy,error;
    int battery;
    uint32_t seconds,frames;
    bool recording;
    const char* linkLabel;const char* spaceLabel;unsigned fpsTenths;int rssi;
    const char* guide;bool grid,review,showMessage;unsigned timer,timerDelay;
    int exposure=0;bool exposureMode=false;
    CameraGuiState(const char* styleValue,const char* zoomValue,const char* statusValue,
                   bool videoValue,bool wifiValue,bool sdValue,bool soundValue,
                   bool busyValue,bool errorValue,int batteryValue,
                   uint32_t secondsValue,uint32_t framesValue,bool recordingValue=false)
        :style(styleValue),zoom(zoomValue),status(statusValue),video(videoValue),
         wifi(wifiValue),sd(sdValue),sound(soundValue),busy(busyValue),error(errorValue),
         battery(batteryValue),seconds(secondsValue),frames(framesValue),recording(recordingValue),
         linkLabel(nullptr),spaceLabel(nullptr),fpsTenths(0),rssi(0),
         guide(nullptr),grid(false),review(false),showMessage(false),timer(0),timerDelay(0) {}
};
constexpr uint16_t CameraGuiBackground=0x0841,CameraGuiPanel=0x18E3;
constexpr uint16_t CameraGuiText=0xEF5B,CameraGuiMuted=0x8C50;
constexpr uint16_t CameraGuiGreen=0x4D57,CameraGuiAmber=0xED27,CameraGuiRed=0xE966;

// Draw only the chrome around CameraPreview. The owner clears the full screen
// on entry and supplies the JPEG itself; status refreshes preserve that image.
template<typename Canvas> void drawCameraGui(Canvas& canvas,const CameraGuiState& state) {
    canvas.fillRect(0,0,240,16,CameraGuiBackground);
    canvas.fillRect(160,18,80,100,CameraGuiPanel);
    canvas.fillRect(0,121,240,14,CameraGuiBackground);
    canvas.drawFastHLine(0,15,240,CameraGuiPanel);
    canvas.drawFastHLine(0,121,240,CameraGuiPanel);
    canvas.drawRect(3,17,154,101,CameraGuiMuted);
    canvas.drawLine(3,17,12,17,CameraGuiText);
    canvas.drawLine(3,17,3,26,CameraGuiText);
    canvas.drawLine(147,117,156,117,CameraGuiText);
    canvas.drawLine(156,108,156,117,CameraGuiText);
    canvas.setTextSize(1);
    auto text=[&](int x,int y,const char* source,unsigned limit,uint16_t color,uint16_t background) {
        char value[40]; unsigned n=0;
        if(!source) source="--";
        while(n<limit&&source[n]) {
            char c=source[n]; value[n]=(c>=32&&c<=126)?c:'?'; ++n;
        }
        value[n]=0;
        if(n) { canvas.setTextColor(color,background); canvas.setCursor(x,y); canvas.print(value); }
    };
    text(4,4,state.video?"VIDEO":"PHOTO",5,CameraGuiText,CameraGuiBackground);
    if(state.video) {
        char counter[40];
        snprintf(counter,sizeof(counter),"%lu:%02lu %luf",
                 static_cast<unsigned long>(state.seconds/60),
                 static_cast<unsigned long>(state.seconds%60),
                 static_cast<unsigned long>(state.frames));
        text(45,4,counter,17,state.recording?CameraGuiRed:CameraGuiMuted,CameraGuiBackground);
    }
    if(!state.video && state.linkLabel) {
        char metrics[32];
        if(state.wifi&&state.rssi<0) snprintf(metrics,sizeof(metrics),"%u.%ufps %ddB",state.fpsTenths/10,state.fpsTenths%10,state.rssi);
        else snprintf(metrics,sizeof(metrics),"%u.%ufps --dB",state.fpsTenths/10,state.fpsTenths%10);
        text(45,4,metrics,17,CameraGuiMuted,CameraGuiBackground);
    }
    bool linkOK=state.wifi&&(!state.linkLabel||std::strcmp(state.linkLabel,"STALL")!=0);
    text(162,4,state.linkLabel?state.linkLabel:(state.wifi?"WiFi":"OFF"),8,
         state.error?CameraGuiRed:(linkOK?CameraGuiGreen:CameraGuiAmber),CameraGuiBackground);
    char battery[6];
    if(state.battery<0) snprintf(battery,sizeof(battery),"--%%");
    else snprintf(battery,sizeof(battery),"%d%%",state.battery>100?100:state.battery);
    text(212,4,battery,4,state.battery<0?CameraGuiMuted:(state.battery<=20?CameraGuiAmber:CameraGuiText),CameraGuiBackground);
    if(state.video && state.linkLabel) {
        char rate[16];snprintf(rate,sizeof(rate),"%u.%u FPS",state.fpsTenths/10,state.fpsTenths%10);
        text(164,20,rate,9,CameraGuiMuted,CameraGuiPanel);
    } else text(164,20,"FILM",4,CameraGuiMuted,CameraGuiPanel);
    text(164,31,state.style,8,CameraGuiText,CameraGuiPanel);
    text(164,46,"ZOOM",4,state.exposureMode?CameraGuiMuted:CameraGuiAmber,CameraGuiPanel);
    text(164,55,state.zoom,8,state.exposureMode?CameraGuiText:CameraGuiAmber,CameraGuiPanel);
    if(!state.video) {
        char ec[12];snprintf(ec,sizeof(ec),"EC %+d",state.exposure);
        text(164,65,ec,8,state.exposureMode?CameraGuiAmber:CameraGuiMuted,CameraGuiPanel);
    }
    text(164,73,state.sd?(state.spaceLabel?state.spaceLabel:"SD OK"):"NO SD",9,state.sd?CameraGuiGreen:CameraGuiAmber,CameraGuiPanel);
    text(164,85,state.sound?"SND ON":"SND OFF",7,CameraGuiText,CameraGuiPanel);
    text(164,104,state.error?"ERR":(state.recording?"REC":(state.busy?"BUSY":(state.video?"IDLE":"SHOT"))),4,
         state.error||state.recording?CameraGuiRed:(state.busy?CameraGuiAmber:CameraGuiMuted),CameraGuiPanel);
    canvas.drawCircle(219,104,12,state.error?CameraGuiRed:(state.busy?CameraGuiAmber:CameraGuiText));
    canvas.fillCircle(219,104,8,CameraGuiRed);
    text(3,125,state.status,39,state.error?CameraGuiRed:CameraGuiText,CameraGuiBackground);
}
}
