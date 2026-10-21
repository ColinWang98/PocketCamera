#include "fullscreen_gui.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace pocket;
struct Canvas {
 int x=0,y=0,size=1;std::vector<std::string> text;
 void bounds(int a,int b,int w,int h) {assert(a>=0&&b>=0&&w>0&&h>0&&a+w<=240&&b+h<=135);}
 void fillRect(int a,int b,int w,int h,uint16_t) {bounds(a,b,w,h);assert(b+h<=12||b>=111||(a==100&&b==50&&w==40&&h==34));}
 void setTextSize(int v){size=v;}
 void setTextColor(uint16_t,uint16_t){}
 void setCursor(int a,int b){x=a;y=b;}
 void print(const char* s){bounds(x,y,std::strlen(s)*6*size,8*size);text.emplace_back(s);}
 bool has(const char* s){for(auto& v:text)if(v==s)return true;return false;}
};
int main(){
 auto panel=previewViewport(PreviewMode::Panel);assert(panel.x==4&&panel.w==152);
 auto full=previewViewport(PreviewMode::FullFit);assert(full.x==0&&full.w==240&&full.h==135);
 auto fit=previewGeometry(PreviewMode::FullFit,320,240);assert(fit.x==30&&fit.y==0&&fit.w==180&&fit.h==135);
 auto crop=previewGeometry(PreviewMode::FullCrop,320,240);assert(crop.x==0&&crop.y==-22&&crop.w==240&&crop.h==180);
 auto gb=previewGeometry(PreviewMode::FullFit,128,112);assert(gb.w==154&&gb.h==135);
 assert(previewBufferBytes(PreviewMode::FullCrop)==64800);
 CameraGuiState state{"GB-Green","1.0x","Ready",false,true,true,true,false,false,74,0,0};
 state.linkLabel="LIVE";state.spaceLabel="SD 14.2G";state.fpsTenths=32;state.rssi=-54;
 Canvas c;drawFullscreenGui(c,state);assert(c.has("GB-Green")&&c.has("LIVE")&&c.has("74%")&&c.has("3.2fps"));
 state.exposure=-3;state.exposureMode=true;
 Canvas ec;drawFullscreenGui(ec,state);assert(ec.has("EC-3")&&ec.has("1.0x"));
 state.timer=10;state.grid=true;state.guide="16:9";state.showMessage=true;
 Canvas timer;drawFullscreenGui(timer,state);assert(timer.has("10")&&timer.has("16:9 G")&&timer.has("Ready"));
 state.video=true;state.recording=true;state.timer=0;state.seconds=72;
 Canvas rec;drawFullscreenGui(rec,state);assert(rec.has("REC 1:12"));
 puts("PASS: fullscreen fit/crop geometry, buffer sizes and edge-only HUD bounds");
}
