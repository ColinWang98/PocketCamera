"""Compile actual ADV busy policy/runtime tick against SD and display spies."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
s=(root/'firmware/adv/main.cpp').read_text()
busy=s[s.index('bool runtimeBusy()'):s.index('const char* cameraLiveLabel()')]
tick=s[s.index('void runtimeTick()'):s.index('CameraGuiState cameraGuiState()')]
fixture=r'''
#include "runtime_status.h"
#include "photo_ui.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
uint32_t clockMs=100;
uint32_t millis(){return clockMs;}
bool recordOn=false,videoOn=false,videoWarming=false,videoDraining=false,savePhoto=false,shotQueued=false,photoReview=false,fileServer=false,paused=false;
PhotoCountdown selfTimer;
struct Decoder {bool isRunning(){return true;}} player;
Decoder* decoder=nullptr;
IdleDimmer idleDimmer;PreviewRate previewRate;
uint8_t currentBrightness=120;
uint32_t storageAt=0,systemUiAt=0;bool storageSampled=false,storageValid=false,sdOK=true,dirty=false;
uint64_t storageFree=0;char storageLabel[12]="SD --";int signalRssi=0;
struct Card {unsigned queries=0;uint64_t totalBytes(){++queries;return 16ull<<30;}uint64_t usedBytes(){++queries;return 2ull<<30;}} SD;
struct Screen {unsigned writes=0;void setBrightness(unsigned){++writes;}} lcd;
constexpr int WL_CONNECTED=3;
struct Wifi {int status(){return WL_CONNECTED;}int RSSI(){return -54;}} WiFi;
enum class Page {Home,Settings,Photo};Page page=Page::Home;
bool onCameraPage(){return page==Page::Photo;}
unsigned diagnostics=0;void drawRuntimeDiagnostics(){++diagnostics;}
'''+busy+tick+r'''
int main(){
 idleDimmer.activity(100);runtimeTick();assert(SD.queries==2&&storageValid);
 assert(storageFree==(14ull<<30));
 clockMs=30100;runtimeTick();assert(currentBrightness==25);
 bool* gates[]={&recordOn,&videoOn,&videoWarming,&videoDraining,&savePhoto,&shotQueued,&photoReview,&fileServer};
 for(auto gate:gates){*gate=true;++clockMs;unsigned before=SD.queries;runtimeTick();assert(currentBrightness==120&&SD.queries==before);*gate=false;}
 decoder=&player;++clockMs;unsigned before=SD.queries;runtimeTick();assert(currentBrightness==120&&SD.queries==before);
 paused=true;assert(!runtimeBusy());decoder=nullptr;
 selfTimer.start(clockMs,10);assert(runtimeBusy());selfTimer.cancel();
 uint32_t last=clockMs;clockMs=last+29999;runtimeTick();assert(currentBrightness==120);
 clockMs=last+30000;runtimeTick();assert(currentBrightness==25);
 idleDimmer.activity(clockMs);runtimeTick();assert(currentBrightness==120);
 page=Page::Settings;dirty=false;clockMs+=1000;runtimeTick();assert(diagnostics==1);
 puts("PASS: real runtime tick dims/wakes; active media inhibits dimming and SD polling; diagnostics refreshes");
}
'''
cache=root/'.cache';cpp=cache/'runtime_integration_test.cpp';cpp.write_text(fixture)
exe=cache/'runtime_integration_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(root/'shared'),str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
