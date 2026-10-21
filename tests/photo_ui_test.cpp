#include "photo_ui.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace pocket;
struct Canvas {
 int lines=0,fills=0,rects=0;
 void bounds(int x,int y,int w,int h) { assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=240&&y+h<=135); }
 void fillRect(int x,int y,int w,int h,uint16_t) { bounds(x,y,w,h);++fills; }
 void drawRect(int x,int y,int w,int h,uint16_t) { bounds(x,y,w,h);++rects; }
 void drawLine(int x,int y,int x1,int y1,uint16_t) { bounds(x<x1?x:x1,y<y1?y:y1,1+std::abs(x-x1),1+std::abs(y-y1));++lines; }
 void setTextSize(int) {}
 void setTextColor(uint16_t,uint16_t) {}
 void setCursor(int,int) {}
 void print(const char*) {}
};
int main() {
 PhotoCountdown timer;
 timer.start(100,2); assert(timer.poll(100)==2); assert(timer.poll(100)==-1);
 assert(timer.poll(1099)==-1); assert(timer.poll(1100)==1);
 assert(timer.poll(2099)==-1); assert(timer.poll(2100)==0&&!timer.active());
 assert(timer.poll(2101)==-1);
 timer.start(0xfffffff0u,10); assert(timer.poll(0xfffffff0u)==10);
 assert(timer.poll(uint32_t(0xfffffff0u+9999))==1);
 assert(timer.poll(uint32_t(0xfffffff0u+10000))==0);
 timer.start(0,2);timer.cancel();assert(timer.poll(99999)==-1&&!timer.active());
 PhotoRect image{14,18,132,99};
 for(int m=0;m<5;++m) {
  auto r=photoFrame(image,m); assert(r.w>0&&r.h>0);
  assert(r.x>=image.x&&r.y>=image.y&&r.x+r.w<=image.x+image.w&&r.y+r.h<=image.y+image.h);
 }
 auto wide=photoFrame(image,3);assert(wide.w==132&&wide.h==74);
 auto square=photoFrame(image,4);assert(square.w==99&&square.h==99);
 for(int i=0;i<8;++i) {auto r=galleryTile(i);assert(r.x>=0&&r.y>=0&&r.x+r.w<=240&&r.y+r.h<=118);}
 Canvas off;drawPhotoComposition(off,image,0,false);assert(off.fills==0&&off.lines==0&&off.rects==0);
 Canvas guides;drawPhotoComposition(guides,image,3,true);assert(guides.fills==2&&guides.lines==4&&guides.rects==1);
 Canvas timerCanvas;drawSelfTimer(timerCanvas,10);assert(timerCanvas.fills==1);
 assert(photoReviewActive(100,100)&&photoReviewActive(2099,100)&&!photoReviewActive(2100,100));
 assert(photoReviewActive(uint32_t(0xfffffff0u+1999),0xfffffff0u));
 assert(!photoReviewActive(uint32_t(0xfffffff0u+2000),0xfffffff0u));
 puts("PASS: self timer ticks/fire/cancel/wraparound, framing masks and thumbnail tile bounds");
}
