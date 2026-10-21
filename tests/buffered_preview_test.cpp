#include "preview_buffer.h"
#include "photo_crop.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace pocket;
int filterCalls=0;
void checkFilter(int x,int y,int w,int h) {assert(x==14&&y==18&&w==132&&h==99);++filterCalls;}
struct Canvas {
 int width=240,height=135,originX=0,originY=0;
 PhotoRect lastFrame{};bool clipping=false;
 unsigned decoded=0,pushed=0,cleared=0,lines=0;bool decodeOK=true,expectFullCoverage=false;
 void bounds(int x,int y,int w,int h) { assert(w>0&&h>0);if(!clipping) assert(x>=0&&y>=0&&x+w<=width&&y+h<=height); }
 void fillRect(int x,int y,int w,int h,uint16_t) { bounds(x,y,w,h);++cleared; }
 void setClipRect(int x,int y,int w,int h){bounds(x,y,w,h);clipping=true;}
 void clearClipRect(){clipping=false;}
 void drawCircle(int,int,int,uint16_t){}
 void fillCircle(int,int,int,uint16_t){}
 void drawFastHLine(int x,int y,int w,uint16_t){bounds(x,y,w,1);}
 void drawRect(int x,int y,int w,int h,uint16_t) { bounds(x,y,w,h);lastFrame={x,y,w,h}; }
 void drawLine(int x,int y,int x1,int y1,uint16_t) {bounds(x<x1?x:x1,y<y1?y:y1,std::abs(x-x1)+1,std::abs(y-y1)+1);++lines;}
 bool drawJpg(const uint8_t*,size_t,int x,int y,int maxW,int maxH,int,int,float,float) {
  // Pinned M5GFX computes right/bottom before clipping negative x/y.
  if(expectFullCoverage) {assert(std::min(width,x+maxW)==width);assert(std::min(height,y+maxH)==height);}
  assert(cleared>0);++decoded;return decodeOK;
 }
 void pushSprite(int x,int y) {assert(x==originX&&y==originY&&decoded>0);++pushed;}
 void setTextSize(int) {}void setTextColor(uint16_t,uint16_t) {}void setCursor(int,int) {}void print(const char*) {}
};
int main() {
 uint8_t jpeg[1]{};Canvas canvas;
 Canvas filtered;assert(renderBufferedPreview(filtered,jpeg,1,320,240,true,0,false,0,PreviewMode::Panel,nullptr,true,checkFilter));assert(filterCalls==1);
 assert(renderBufferedPreview(canvas,jpeg,1,320,240,true,3,true,10));assert(canvas.pushed==1&&canvas.lines==4);
 for(int n=0;n<100;++n)assert(renderBufferedPreview(canvas,jpeg,1,128,112,false,0,false,0));
 assert(canvas.pushed==101);
 canvas.decodeOK=false;assert(!renderBufferedPreview(canvas,jpeg,1,320,240,true,0,false,0));assert(canvas.pushed==101);
 assert(!renderBufferedPreview(canvas,jpeg,1,0,240,true,0,false,0));assert(canvas.pushed==101);
 Canvas full;full.width=240;full.height=135;full.originX=full.originY=0;
 CameraGuiState hud{"GB-Green","1.0x","Ready",false,true,true,true,false,false,74,0,0};
 hud.timer=10;
 assert(renderBufferedPreview(full,jpeg,1,320,240,true,3,true,10,PreviewMode::FullFit,&hud));
 full.expectFullCoverage=true;
 assert(renderBufferedPreview(full,jpeg,1,128,112,true,4,true,10,PreviewMode::FullCrop,&hud));
 assert(full.pushed==2);
 for(int mask=1;mask<=4;++mask) {
  Canvas check;
  assert(renderBufferedPreview(check,jpeg,1,320,240,true,mask,false,0,PreviewMode::FullCrop));
  auto saved=photoCrop(2592,1944,0,mask);
  auto geometry=previewGeometry(PreviewMode::FullCrop,320,240);
  float scale=240.0f/2592;
  assert(std::abs(check.lastFrame.x-(geometry.x+saved.x*scale))<=1);
  assert(std::abs(check.lastFrame.y-(geometry.y+saved.y*scale))<=1);
  assert(std::abs(check.lastFrame.w-saved.w*scale)<=1);
  assert(std::abs(check.lastFrame.h-saved.h*scale)<=1);
 }
 assert(PreviewBufferBytes==64800);
 puts("PASS: offscreen decode/composition/timer before one push; failed or invalid JPEG never reaches LCD");
}
