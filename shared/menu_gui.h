#pragma once
#include "camera_gui.h"
#include <cstring>
namespace pocket {
constexpr uint16_t MenuSelected=0x1248;
constexpr const char* MenuLabels[]={"CAMERA","VIDEO","GALLERY","MUSIC","RECORD","WI-FI","FILES","SETTINGS"};
template<typename Canvas> void drawMenuGui(Canvas& c,int selected,bool wifi,bool sd,int battery,const char* clock,const char* spaceLabel=nullptr,bool chromeOnly=false) {
    if(chromeOnly) {c.fillRect(0,0,240,16,CameraGuiBackground);c.fillRect(0,121,240,14,CameraGuiBackground);}
    else c.fillRect(0,0,240,135,CameraGuiBackground);
    c.setTextSize(1);
    auto text=[&](int x,int y,const char* value,uint16_t color,uint16_t background) {
        c.setTextColor(color,background); c.setCursor(x,y); c.print(value);
    };
    text(4,4,"POCKET",CameraGuiText,CameraGuiBackground);
    text(100,4,wifi?"WiFi":"OFF",wifi?CameraGuiGreen:CameraGuiMuted,CameraGuiBackground);
    text(148,4,clock,CameraGuiText,CameraGuiBackground);
    char charge[6];
    if(battery<0) std::snprintf(charge,sizeof(charge),"--%%");
    else std::snprintf(charge,sizeof(charge),"%d%%",battery>100?100:battery);
    text(212,4,charge,battery>=0&&battery<=20?CameraGuiAmber:CameraGuiText,CameraGuiBackground);
    c.drawFastHLine(0,15,240,CameraGuiPanel);
    if(!chromeOnly) for(int i=0;i<8;++i) {
        int x=2+(i%4)*60,y=21+(i/4)*49;
        bool active=i==selected;
        uint16_t bg=active?MenuSelected:CameraGuiPanel;
        uint16_t ink=active?CameraGuiGreen:CameraGuiText;
        c.fillRect(x,y,56,43,bg); c.drawRect(x,y,56,43,active?CameraGuiGreen:CameraGuiMuted);
        int cx=x+28,cy=y+15;
        switch(i) {
        case 0: // Camera body and lens.
            c.drawRect(cx-12,cy-7,25,16,ink); c.drawCircle(cx,cy+1,5,ink);
            c.drawLine(cx-8,cy-10,cx-2,cy-10,ink); break;
        case 1: // Video body and finder.
            c.drawRect(cx-13,cy-7,18,16,ink);
            c.drawLine(cx+5,cy-3,cx+12,cy-7,ink); c.drawLine(cx+12,cy-7,cx+12,cy+8,ink);
            c.drawLine(cx+12,cy+8,cx+5,cy+4,ink); break;
        case 2: // Framed landscape.
            c.drawRect(cx-13,cy-9,27,20,ink); c.drawCircle(cx+6,cy-4,2,ink);
            c.drawLine(cx-10,cy+7,cx-3,cy-1,ink); c.drawLine(cx-3,cy-1,cx+3,cy+7,ink);
            c.drawLine(cx+3,cy+7,cx+8,cy+2,ink); break;
        case 3: // Musical note.
            c.drawLine(cx-5,cy-8,cx-5,cy+7,ink); c.drawLine(cx+7,cy-10,cx+7,cy+5,ink);
            c.drawLine(cx-5,cy-8,cx+7,cy-10,ink);
            c.fillCircle(cx-8,cy+7,3,ink); c.fillCircle(cx+4,cy+5,3,ink); break;
        case 4: // Microphone.
            c.drawRect(cx-4,cy-10,9,15,ink); c.drawLine(cx-8,cy-1,cx-8,cy+6,ink);
            c.drawLine(cx+8,cy-1,cx+8,cy+6,ink); c.drawLine(cx-8,cy+6,cx+8,cy+6,ink);
            c.drawLine(cx,cy+6,cx,cy+11,ink); c.drawLine(cx-5,cy+11,cx+5,cy+11,ink); break;
        case 5: // Radio waves.
            c.drawLine(cx-13,cy-5,cx-7,cy-10,ink); c.drawLine(cx-7,cy-10,cx+7,cy-10,ink);
            c.drawLine(cx+7,cy-10,cx+13,cy-5,ink); c.drawLine(cx-8,cy,cx-4,cy-4,ink);
            c.drawLine(cx-4,cy-4,cx+4,cy-4,ink); c.drawLine(cx+4,cy-4,cx+8,cy,ink);
            c.fillCircle(cx,cy+7,2,ink); break;
        case 6: // Folder.
            c.drawRect(cx-13,cy-5,27,16,ink); c.drawLine(cx-13,cy-5,cx-13,cy-10,ink);
            c.drawLine(cx-13,cy-10,cx-3,cy-10,ink); c.drawLine(cx-3,cy-10,cx+1,cy-5,ink); break;
        case 7: // Controls.
            for(int j=0;j<3;++j) {
                int row=cy-7+j*8; c.drawLine(cx-12,row,cx+12,row,ink);
                c.fillRect(cx+(j==1?4:-7),row-2,4,5,ink);
            } break;
        }
        int length=std::strlen(MenuLabels[i]);
        text(x+(56-length*6)/2,y+32,MenuLabels[i],active?CameraGuiText:CameraGuiMuted,bg);
    }
    c.drawFastHLine(0,118,240,CameraGuiPanel);
    text(4,125,sd?(spaceLabel?spaceLabel:"SD OK"):"NO SD",sd?CameraGuiGreen:CameraGuiAmber,CameraGuiBackground);
    text(70,125,", / select   Enter open",CameraGuiText,CameraGuiBackground);
}
}
