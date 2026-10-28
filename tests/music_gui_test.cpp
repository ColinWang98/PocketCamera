#include "music_gui.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace pocket;
struct Canvas {
 int x=0,y=0,cx=0,cy=0,cw=240,ch=135,draws=0;
 void fillRect(int x,int y,int w,int h,uint16_t){assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=240&&y+h<=135);++draws;}
 void drawRect(int x,int y,int w,int h,uint16_t c){fillRect(x,y,w,h,c);}
 void drawLine(int x,int y,int u,int v,uint16_t){assert(x>=0&&x<240&&u>=0&&u<240&&y>=0&&y<135&&v>=0&&v<135);++draws;}
 void drawFastHLine(int x,int y,int w,uint16_t c){drawLine(x,y,x+w-1,y,c);}
 void fillCircle(int x,int y,int r,uint16_t c){fillRect(x-r,y-r,r*2+1,r*2+1,c);}
 void drawCircle(int x,int y,int r,uint16_t c){fillCircle(x,y,r,c);}
 void setTextSize(int n){assert(n==1);}void setTextColor(uint16_t,uint16_t){}
 void setCursor(int a,int b){x=a;y=b;}
 void setClipRect(int a,int b,int w,int h){cx=a;cy=b;cw=w;ch=h;}void clearClipRect(){cx=cy=0;cw=240;ch=135;}
 void print(const char*s){assert(y>=0&&y+8<=135);if(cw==240)assert(x>=0&&x+int(strlen(s))*6<=240);++draws;}
};
int main(){
 for(bool list:{false,true})for(bool play:{false,true})for(bool paused:{false,true})for(int mode=0;mode<4;++mode) {
  MusicGuiState s;s.list=list;s.playing=play;s.paused=paused;s.mode=MusicMode(mode);s.count=200;s.track=199;s.volume=255;s.progress=100;
  s.title="A very long music filename that must be clipped safely.mp3";s.rows[0]=s.title;s.rows[1]="two.wav";s.rows[2]="three.mp3";s.rows[3]="four.wav";
  Canvas c;drawMusicGui(c,s);assert(c.draws>15&&c.cw==240);
 }
 Canvas c;MusicGuiState empty;drawMusicGui(c,empty);
 empty.error="Unsupported or damaged audio";drawMusicGui(c,empty);
 puts("PASS: cassette/list/status/progress layouts fit 240x135; long titles are clipped");
}
