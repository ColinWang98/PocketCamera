"""Exercise the actual ADV preview drawing block against a recording canvas."""
from pathlib import Path
import os
import subprocess
root = Path(__file__).resolve().parents[1]
source = (root / "firmware/adv/main.cpp").read_text(encoding="utf-8")
start = source.index("                if((page==Page::Photo || page==Page::Video) && imageWidth && imageHeight")
end = source.index("                if(videoOn) saveVideoFrame();", start)
block = source[start:end]
fixture = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include "preview_buffer.h"
#include "runtime_status.h"
using namespace pocket;
enum class Page { Photo, Video, Home };
Page page=Page::Photo;
PreviewMode previewMode=PreviewMode::Panel;
CameraGuiState cameraGuiState(){return {"Original","1.0x","Ready",false,true,true,true,false,false,74,0,0};}
uint16_t imageWidth=320,imageHeight=240;
bool hasPreview=false,dirty=false,compositionGrid=false,previewBufferOK=true,uiDirty=false,canvasFrameValid=true;
int compositionMask=0;PhotoCountdown selfTimer;PreviewRate previewRate;
std::string status;
void message(const char* text,bool=false) {status=text;}
uint32_t millis() { return 0; }
uint32_t microClock=100,previewWaitUs=0,previewRequestAt=0,previewLutUs=0,previewRenderUs=0;
uint32_t micros(){return microClock++;}
bool previewLocalFrame=false;int filterCalls=0;
void applyLocalPreview(int x,int y,int w,int h){assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=240&&y+h<=135);++filterCalls;}
uint8_t jpegBuffer[1]{};
unsigned received=1;
struct Canvas {
 unsigned frames=0,pushes=0;bool decodeOK=true;
 void setClipRect(int,int,int,int){}void clearClipRect(){}
 void drawCircle(int,int,int,uint16_t){}void fillCircle(int,int,int,uint16_t){}
 void drawFastHLine(int,int,int,uint16_t){}
 void drawRect(int,int,int,int,uint16_t) {}
 void drawLine(int,int,int,int,uint16_t) {}
 void setTextSize(int) {}void setTextColor(uint16_t,uint16_t) {}void setCursor(int,int) {}void print(const char*) {}
 void fillRect(int x,int y,int w,int h,int) {assert(x>=0&&y>=0&&x+w<=240&&y+h<=135);}
 bool drawJpg(const uint8_t*,unsigned,int,int,int,int,int,int,float,float) { ++frames; return decodeOK; }
 void pushSprite(int x,int y) {assert(x==0&&y==0);++pushes;}
} previewCanvas;
void refresh() {
''' + block + r'''
}
int main() {
 refresh();assert(previewCanvas.pushes==0&&hasPreview&&canvasFrameValid&&uiDirty);
 for(int i=0;i<100;++i) refresh();assert(previewCanvas.frames==101&&previewCanvas.pushes==0);
 imageWidth=128;imageHeight=112;refresh();assert(previewCanvas.frames==102);
 previewCanvas.decodeOK=false;refresh();assert(previewCanvas.pushes==0&&hasPreview&&!canvasFrameValid);
 previewBufferOK=false;previewCanvas.decodeOK=true;refresh();assert(previewCanvas.frames==103);
 previewBufferOK=true;imageWidth=0;refresh();assert(previewCanvas.frames==103);
 imageWidth=320;imageHeight=240;previewLocalFrame=true;refresh();assert(filterCalls==1&&previewCanvas.frames==104&&canvasFrameValid);
 previewCanvas.decodeOK=false;refresh();assert(filterCalls==1&&!canvasFrameValid);
 assert(previewWaitUs>0&&previewRenderUs>0);
 puts("PASS: actual receive block pushes complete buffered previews only; decode/allocation failure keeps last frame");
}
'''
cache=root/".cache"
cache.mkdir(exist_ok=True)
cpp=cache/"preview_refresh_test.cpp"
cpp.write_text(fixture,encoding="utf-8")
exe=cache/"preview_refresh_test.exe"
env=os.environ.copy()
env["ZIG_GLOBAL_CACHE_DIR"]=str(cache/"zig-host")
subprocess.run([str(root/".tools/ziglang/zig.exe"),"c++","-std=c++11","-I"+str(root/"shared"),str(cpp),"-o",str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
