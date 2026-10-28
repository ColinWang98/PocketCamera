"""Compile the real camera request scheduler to exercise review suppression."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
s=(root/'firmware/adv/main.cpp').read_text()
a=s.index('    if(requestPending && millis()-lastPacket>',s.index('void cameraTick()'))
b=s.index('\nbool readScroll',a)
fixture=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "runtime_status.h"
#include "wifi_config.h"
using pocket::CameraFxTimeoutMs;
using pocket::previewIntervalMs;
enum class CameraNetwork {Ready,Retry};
CameraNetwork cameraNetwork=CameraNetwork::Ready;
struct String {String(const char*){}};
enum class PhotoCue {Failed};
bool captureSettingsOpen=false,legacyCameraNotice=false;
bool requestPending=false,videoOn=false,videoWarming=false,videoDraining=false,stopVideoRequested=false,photoReview=true;
bool shotQueued=false,wantEffect=false,needsEffect=false,savePhoto=false;
bool previewLutPending=false,localPreviewDisabled=false,backgroundActive=false;
struct Camera {
 int supported=1,queries=0;bool pending=false,canQuery=true;
 int deferredCapability(){return supported;}
 bool capabilityPending(){return pending;}
 bool queryCapabilities(){++queries;if(canQuery)pending=true;return canQuery;}
}camera;
struct {bool running=false;bool scanning(){return running;}}photoJobs;
int snapshotProfile=0,snapshotZoom=0,snapshotMask=0,requests=0;
int aborts=0;
uint32_t lastPacket=0,lastPreview=0;
uint32_t clockMs=1000;uint32_t millis() {return clockMs;}
bool onCameraPage() {return true;}
void abortImage(const String&) {++aborts;requestPending=false;}
void photoSound(PhotoCue) {}
void message(const String&) {}
bool requestImage(bool,bool=false) {++requests;requestPending=true;return true;}
void schedule() {
'''+s[a:b]+r'''
int main() {
 schedule();assert(requests==0); // Saved photo remains visible for review.
 photoReview=false;captureSettingsOpen=true;schedule();assert(requests==0);
 captureSettingsOpen=false;photoJobs.running=true;schedule();assert(requests==0);photoJobs.running=false;schedule();assert(requests==1);
 requests=0;requestPending=false;shotQueued=true;snapshotMask=2;schedule();assert(requests==1&&!shotQueued&&needsEffect);
 snapshotMask=0;needsEffect=false;
 requests=0;requestPending=false;lastPreview=0;clockMs=100;videoOn=false;schedule();assert(requests==1);
 requests=0;requestPending=false;lastPreview=0;videoOn=true;schedule();assert(requests==0);
 clockMs=201;schedule();assert(requests==1);
 requests=0;requestPending=false;videoOn=false;lastPreview=0;clockMs=1000;backgroundActive=true;
 schedule();assert(requests==0);backgroundActive=false;
 camera.supported=-1;schedule();assert(!requests&&camera.pending&&camera.queries==1);
 schedule();assert(!requests&&camera.queries==1);
 shotQueued=true;snapshotProfile=18;schedule();assert(requests==1&&!shotQueued&&needsEffect);
 requests=0;requestPending=false;savePhoto=false;camera.pending=false;camera.canQuery=false;
 schedule();assert(requests==1&&camera.queries==2); // Discovery retry backoff must allow preview.
 camera.supported=1;requests=0;requestPending=true;savePhoto=true;wantEffect=true;lastPacket=0;clockMs=60000;
 schedule();assert(!aborts&&requestPending);clockMs=65001;previewLutPending=true;
 schedule();assert(aborts==1&&!requestPending&&localPreviewDisabled);
 puts("PASS: actual request scheduler suppresses live preview during post-shot review");
}
'''
cache=root/'.cache';cpp=cache/'photo_request_gate_test.cpp';cpp.write_text(fixture)
exe=cache/'photo_request_gate_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(root/'shared'),str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
