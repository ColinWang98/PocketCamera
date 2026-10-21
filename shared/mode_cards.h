#pragma once
#include "camera_gui.h"
#include "camera_core.h"
namespace pocket {
struct ModeCards {
    int category=0,value=0;
    bool editing=false;
    void begin(int current) {value=current;editing=true;}
    void cancel() {editing=false;}
    void turn(int delta) {
        int step=delta>0?1:-1;
        if(!editing) {category=(category+step+5)%5;return;}
        const int counts[]={StyleCount,3,7,5,5};
        if(category==2) value=std::max(0,std::min(6,value+step));
        else value=(value+step+counts[category])%counts[category];
    }
};
template<typename Canvas> void drawModeCards(Canvas& canvas,const ModeCards& mode,const char* value) {
    const char* names[]={"FILM SIMULATION","PHOTO QUALITY","EXPOSURE COMP.","WHITE BALANCE","PHOTO FRAME"};
    const char* symbols[]={"FX","JPG","+/-","WB","3:2"};
    const char* hints[]={"Saved photo + live preview","5MP / JPEG compression","Sensor steps / auto exposure","Fix the color temperature","Crop the finished photo"};
    canvas.fillRect(0,0,240,135,CameraGuiBackground);
    auto text=[&](int x,int y,const char* s,uint16_t color,int size) {
        canvas.setTextSize(size);canvas.setTextColor(color,CameraGuiBackground);canvas.setCursor(x,y);canvas.print(s);
    };
    text(8,5,mode.editing?"ADJUST / CLICK TO APPLY":"QUICK MODES / Q BACK",CameraGuiMuted,1);
    canvas.drawRect(8,22,224,80,mode.editing?CameraGuiAmber:CameraGuiMuted);
    text(20,30,names[mode.category],CameraGuiText,1);
    text(20,52,symbols[mode.category],CameraGuiAmber,2);
    text(82,54,value,CameraGuiText,2);
    text(20,85,mode.editing?"< WHEEL TO ADJUST >":"< WHEEL TO SELECT >",CameraGuiMuted,1);
    for(int i=0;i<5;i++) canvas.fillRect(89+i*13,108,8,3,i==mode.category?CameraGuiAmber:CameraGuiPanel);
    text(8,118,hints[mode.category],CameraGuiMuted,1);
    canvas.setTextSize(1);
}
}
