#include "mode_cards.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace pocket;
struct Canvas {
    int x=0,y=0,size=1;unsigned draws=0;
    void fillRect(int x,int y,int w,int h,uint16_t){assert(x>=0&&y>=0&&x+w<=240&&y+h<=135);++draws;}
    void drawRect(int x,int y,int w,int h,uint16_t c){fillRect(x,y,w,h,c);}
    void setTextSize(int s){size=s;}
    void setTextColor(uint16_t,uint16_t){}
    void setCursor(int a,int b){x=a;y=b;}
    void print(const char* s){assert(x>=0&&y>=0&&x+int(strlen(s))*6*size<=240&&y+8*size<=135);++draws;}
};
int main(){
    ModeCards m;
    m.turn(-1);assert(m.category==4);
    m.turn(1);assert(m.category==0);
    m.begin(StyleCount-1);m.turn(1);assert(m.value==0&&m.editing);
    m.cancel();assert(!m.editing&&m.category==0);
    m.category=2;m.begin(6);m.turn(1);assert(m.value==6);
    for(int i=0;i<10;i++)m.turn(-1);assert(m.value==0);
    for(int c=0;c<5;c++)for(bool edit:{false,true}){
        m.category=c;m.editing=edit;Canvas canvas;
        drawModeCards(canvas,m,"K-P400");assert(canvas.draws>12&&canvas.size==1);
    }
    puts("PASS: mode selection wraps, exposure clamps, editing cancels, card rendering fits 240x135");
}
