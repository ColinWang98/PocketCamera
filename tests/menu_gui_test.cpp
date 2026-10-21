#include "menu_gui.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
struct Canvas {
 int x=0,y=0; unsigned labels=0,selected=0;
 void bounds(int a,int b,int w,int h) { assert(a>=0&&b>=0&&w>0&&h>0&&a+w<=240&&b+h<=135); }
 void fillRect(int a,int b,int w,int h,uint16_t c) { bounds(a,b,w,h); if(c==pocket::MenuSelected) ++selected; }
 void drawRect(int a,int b,int w,int h,uint16_t) { bounds(a,b,w,h); }
 void drawLine(int a,int b,int c,int d,uint16_t) { bounds(a<c?a:c,b<d?b:d,1+std::abs(c-a),1+std::abs(d-b)); }
 void drawFastHLine(int a,int b,int w,uint16_t c) { drawLine(a,b,a+w-1,b,c); }
 void drawCircle(int a,int b,int r,uint16_t) { bounds(a-r,b-r,2*r+1,2*r+1); }
 void fillCircle(int a,int b,int r,uint16_t) { bounds(a-r,b-r,2*r+1,2*r+1); }
 void setTextSize(int v) { assert(v==1); }
 void setTextColor(uint16_t,uint16_t) {}
 void setCursor(int a,int b) { x=a;y=b; }
 void print(const char* s) {
  bounds(x,y,6*std::strlen(s),8);
  for(auto label:pocket::MenuLabels) if(!std::strcmp(label,s)) ++labels;
 }
};
int main() {
 for(int selected=0;selected<8;++selected) {
  Canvas c; pocket::drawMenuGui(c,selected,true,true,74,"12:34");
  assert(c.labels==8&&c.selected==1);
 }
 Canvas c; pocket::drawMenuGui(c,0,false,false,-1,"--:--");
 assert(c.labels==8&&c.selected==1);
 Canvas chrome;pocket::drawMenuGui(chrome,0,true,true,74,"12:34","SD 15.5G",true);
 assert(chrome.labels==0&&chrome.selected==0);
 puts("PASS: menu has eight bounded tiles and one selected highlight; offline and unknown battery supported");
}
