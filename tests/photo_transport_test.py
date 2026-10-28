"""Execute actual ADV requestImage through the full production HTTP queue adapter."""
from pathlib import Path
import os
import subprocess

r = Path(__file__).resolve().parents[1]
s = (r/'firmware/adv/main.cpp').read_text()
h = (r/'firmware/adv/WifiCamera.h').read_text()
for platform in ('Arduino.h', 'WiFi.h', 'HTTPClient.h'):
    h = h.replace(f'#include <{platform}>', '')
h = h.replace('class WifiCamera {', 'class WifiCamera {\npublic:')
request = s[s.index('bool requestImage('):s.index('bool writeVideoChunk(')]
fixture = (r/'tests/adv_transport_fixture.h').read_text() + h + r'''
#include "scroll_control.h"
#include "local_preview.h"
using namespace pocket;
WifiCamera camera;
WifiCamera::Request queued{};int calls=0;
size_t write(const uint8_t* p,size_t n){auto result=camera.write(p,n);if(result){++calls;assert(!camera.requests->entries.empty());memcpy(&queued,camera.requests->entries.front().data(),sizeof(queued));}return result;}
enum class CameraNetwork {Ready,Off};CameraNetwork cameraNetwork=CameraNetwork::Ready;
enum class Page {Photo,Video};Page page=Page::Photo;
bool requestPending=false,cameraTransportOK=true,receivedStart=false,savePhoto=false,streamingImage=false;
uint32_t received=0,expected=0,imageCRC=0,lastPacket=0,requestId=0,sdBuffered=0,sdWriteUs=0;
int snapshotProfile=17,snapshotZoom=1,snapshotMask=2,profile=5,zoom=3,compositionMask=4;
ScrollControl scrollControl;int snapshotExposure=-2;
CaptureSettings captureSettings,snapshotSettings;
uint8_t* previewLut=nullptr;int previewLutStyle=-1,requestedPreviewStyle=0;
constexpr size_t JpegCapacity=96*1024;size_t jpegCapacity=JpegCapacity;uint8_t storage[JpegCapacity];uint8_t* jpegBuffer=storage;
struct {template<class... Args>void printf(const char*,Args...) {}} Serial;
bool previewLutPending=false,previewLocalFrame=false,localPreviewDisabled=false;
uint32_t previewRequestAt=0;uint32_t micros(){return 0;}
struct {unsigned freeHeap=100000;unsigned getFreeHeap(){return freeHeap;}} ESP;
CameraMessage receiver;
void send(Type t,const uint8_t* p,size_t n){auto bytes=packet(t,requestId,p,n);write(bytes.data(),bytes.size());}
void complete(){requestPending=false;camera.finish();}
''' + request + r'''
int main(){
 assert(camera.begin());snapshotSettings.load(451);captureSettings.load(8);
 sdBuffered=123;sdWriteUs=44;streamingImage=true;
 assert(requestImage(true,false));assert(queued.capture&&queued.style==17&&queued.zoom==1&&queued.mask==2&&!queued.high);
 assert(!sdBuffered&&!sdWriteUs&&!streamingImage);
 assert(queued.exposure==4&&queued.config==451);
 assert(!requestImage(true,false));assert(calls==1);
 complete();assert(requestImage(true,true));assert(queued.high&&!queued.mask&&!queued.style&&!queued.zoom);
 assert(queued.exposure==4);scrollControl.exposure=3;
 complete();assert(requestImage(false));assert(!queued.capture&&queued.style==5&&queued.zoom==3&&!queued.mask);
 assert(queued.exposure==5&&queued.config==8);
 complete();page=Page::Video;assert(requestImage(false));assert(!queued.style&&!queued.zoom&&!queued.mask);
 assert(queued.exposure==0);
 uint8_t oldOptions[]={13,2,0};auto legacy=packet(Type::Capture,99,oldOptions,3);assert(write(legacy.data(),legacy.size()));assert(queued.id==99&&queued.style==13&&!queued.mask&&queued.config==72);
 complete();page=Page::Photo;profile=18;assert(requestImage(false));
 assert(previewLutPending&&queued.lut&&queued.style==18&&!previewLocalFrame);
 complete();previewLutStyle=18;assert(requestImage(false));
 assert(!queued.lut&&queued.style==0&&previewLocalFrame&&!previewLutPending);
 complete();assert(requestImage(true,false));assert(!previewLocalFrame&&queued.style==17&&queued.capture);
 complete();localPreviewDisabled=true;assert(requestImage(false));assert(queued.style==18&&!queued.lut&&!previewLocalFrame);
 previewLut=nullptr;previewLutStyle=-1;localPreviewDisabled=false;ESP.freeHeap=32000;
 complete();assert(requestImage(false));assert(previewLutPending&&!localPreviewDisabled&&previewLut==storage+JpegCapacity-PreviewLutBytes);
 previewLut=nullptr;jpegBuffer=nullptr;previewLutStyle=-1;
 complete();assert(requestImage(false));assert(localPreviewDisabled&&!previewLocalFrame&&queued.style==18);
 complete();jpegCapacity=40960;int queuedBefore=calls;assert(!requestImage(false)&&calls==queuedBefore&&!requestPending);jpegCapacity=JpegCapacity;
 complete();cameraNetwork=CameraNetwork::Off;int before=calls;assert(!requestImage(true,true)&&calls==before&&!requestPending);
 puts("PASS: actual ADV request snapshots photo options, resets SD/stream state, preserves preview/LUT fallback and sends legacy defaults through production queue");
}
'''
src = r/'.cache/photo_transport_test.cpp'
src.write_text(fixture)
exe = src.with_suffix('.exe')
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-O2','-UNDEBUG','-std=c++17',
               '-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
