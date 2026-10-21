"""Exercise actual one-commit UI scheduler and damaged-frame guard."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];s=(root/'firmware/adv/main.cpp').read_text()
a=s.index('void flushUi()');b=s.index('String scanFailure()',a);block=s[a:b]
fixture=r'''
#include "fullscreen_gui.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace pocket;
bool uiDirty=false,screenReady=true,canvasFrameValid=true,hasPreview=true,cameraPage=true;
bool savePhoto=false,shotQueued=false;
bool footerOnlyFlush=false,photoOnlyFlush=false,previewLocalFrame=false;
uint32_t clockMs=0,microClock=0,previewReportAt=0,previewWaitUs=0,previewRenderUs=0,previewLutUs=0;
uint32_t millis(){return clockMs;}uint32_t micros(){return microClock++;}
struct {unsigned getFreeHeap(){return 65536;}} ESP;
struct {int reports=0;template<typename... Args>void printf(const char*,Args...){++reports;}}Serial;
PreviewMode previewMode=PreviewMode::Panel;
namespace fonts{const int Font0=0;}
struct Clip{int x=0,y=0,w=240,h=135;};Clip activeClip;
struct Canvas{unsigned pushes=0;std::vector<Clip> regions;void pushSprite(int x,int y){assert(x==0&&y==0);++pushes;regions.push_back(activeClip);}} screen;
struct LCD{unsigned overlays=0,clips=0,clears=0;void setFont(const int*){}
 void setClipRect(int x,int y,int w,int h){activeClip.x=x;activeClip.y=y;activeClip.w=w;activeClip.h=h;++clips;}
 void clearClipRect(){activeClip=Clip{};++clears;}
} lcd;
bool onCameraPage(){return cameraPage;}
CameraGuiState cameraGuiState(){return {"Original","1.0x","Error",false,true,true,true,false,true,74,0,0};}
void drawCameraGui(LCD& d,const CameraGuiState&){++d.overlays;}
void drawFullscreenGui(LCD& d,const CameraGuiState&){++d.overlays;}
'''+block+r'''
int main(){
 flushUi();assert(screen.pushes==0);
 uiDirty=true;flushUi();assert(screen.pushes==1&&!uiDirty);
 for(int n=0;n<100;++n)uiDirty=true;flushUi();assert(screen.pushes==2);
 canvasFrameValid=false;uiDirty=true;flushUi();assert(screen.pushes==2&&lcd.overlays==1);
 previewMode=PreviewMode::FullFit;uiDirty=true;flushUi();assert(screen.pushes==2&&lcd.overlays==2);
 cameraPage=false;uiDirty=true;flushUi();assert(screen.pushes==3);
 cameraPage=true;savePhoto=true;uiDirty=true;flushUi();assert(screen.pushes==4);savePhoto=false;
 uiDirty=true;photoOnlyFlush=true;flushUi();assert(screen.pushes==5&&!photoOnlyFlush&&!footerOnlyFlush&&!uiDirty);
 auto photo=screen.regions.back();assert(photo.x==10&&photo.y==24&&photo.w==220&&photo.h==88);
 uiDirty=true;footerOnlyFlush=true;flushUi();assert(screen.pushes==6&&!footerOnlyFlush&&!photoOnlyFlush);
 auto footer=screen.regions.back();assert(footer.x==0&&footer.y==121&&footer.w==240&&footer.h==14);
 assert(lcd.clips==2&&lcd.clears==2&&activeClip.x==0&&activeClip.y==0&&activeClip.w==240&&activeClip.h==135);
 uiDirty=true;screenReady=false;photoOnlyFlush=true;flushUi();assert(screen.pushes==6&&uiDirty&&photoOnlyFlush);
 screenReady=true;clockMs=2000;flushUi();assert(screen.pushes==7&&Serial.reports==1&&previewReportAt==2000);
 uiDirty=true;flushUi();assert(Serial.reports==1);
 puts("PASS: batched UI commits once, no redundant push, failed JPEG keeps physical frame with edge-only error");
}
'''
cache=root/'.cache';cpp=cache/'ui_commit_test.cpp';cpp.write_text(fixture)
exe=cache/'ui_commit_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(root/'shared'),str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
