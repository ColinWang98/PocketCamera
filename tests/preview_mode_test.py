"""Compile the actual mode switch with allocation failures injected."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];s=(root/'firmware/adv/main.cpp').read_text()
start=s.index('void switchPreviewMode()')
block=s[start:s.index('void applyLocalPreview(',start)]
fixture=r'''
#include "preview_layout.h"
#include "runtime_status.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
PreviewMode previewMode=PreviewMode::Panel;
bool previewBufferOK=true,hasPreview=true,dirty=false,busy=false,canvasFrameValid=true;
unsigned creates=0,deletes=0,failBytes=0;
PreviewRate previewRate;
struct Canvas{void deleteSprite(){++deletes;}}previewCanvas;
struct Screen{void fillScreen(int){}}screen;
constexpr int TFT_BLACK=0;
uint32_t millis(){return 100;}
bool runtimeBusy(){return busy;}
void message(const char*,bool=false){}
void beginPreviewBuffer(){++creates;previewBufferOK=previewBufferBytes(previewMode)!=failBytes;}
'''+block+r'''
int main(){
 switchPreviewMode();assert(previewMode==PreviewMode::FullFit&&previewBufferOK&&creates==0&&deletes==0);
 assert(!hasPreview&&canvasFrameValid&&dirty);
 switchPreviewMode();assert(previewMode==PreviewMode::FullCrop&&creates==0&&deletes==0);
 switchPreviewMode();assert(previewMode==PreviewMode::Panel&&creates==0&&deletes==0);
 busy=true;dirty=false;hasPreview=true;switchPreviewMode();assert(previewMode==PreviewMode::Panel&&creates==0&&hasPreview&&!dirty);
 puts("PASS: real V mode cycle shares one canvas without allocation and blocks during active media");
}
'''
cache=root/'.cache';cpp=cache/'preview_mode_test.cpp';cpp.write_text(fixture)
exe=cache/'preview_mode_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(root/'shared'),str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
