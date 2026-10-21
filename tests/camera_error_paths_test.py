"""Compile the actual capture routine with fault-injected camera/socket stubs.

This checks state and ownership on host; it does not measure hardware timeouts.
"""
from pathlib import Path
import os
import subprocess

root = Path(__file__).resolve().parents[1]
camera = (root / 'firmware/camera/main.cpp').read_text(encoding='utf-8')
capture_start='bool clientCancelled()' if 'bool clientCancelled()' in camera else 'void capture('
capture = camera[camera.index(capture_start):camera.index('bool authenticated()')]
driver = (root / 'lib/PY260Camera/driver/cam_hal.c').read_text(encoding='utf-8')
deadline = (driver[driver.index('TickType_t elapsed ='):driver.index('//recurse!!!!')]
            if 'TickType_t elapsed =' in driver else 'return cam_take(timeout - (xTaskGetTickCount() - start));')
fixture = r'''
#include "camera_core.h"
#include "capture_settings.h"
#include "PhotoJpegStream.h"
#include "photo_progress.h"
#include <cassert>
#include <cstdlib>
#include <set>
#include <map>
using namespace pocket;
struct SerialStub {template<typename... Args> void printf(const char*,Args...) {}} Serial;
PhotoProgress photoProgress;
CaptureSettings retainedSettings;
int currentConfig=CaptureSettings{}.bits,currentQuality=CaptureSettings{}.previewQuality(),currentExposure=0;
uint32_t previewCaptureUs=0;
bool responseStream=false;
uint32_t micros(){static uint32_t t=0;return ++t;}
void publishProgress(bool=false){}
void photoPipelineProgress(uint8_t percent,uint32_t d,uint32_t f,uint32_t e){photoProgress.percent=percent;photoProgress.decodeMs=d/1000;photoProgress.filterMs=f/1000;photoProgress.encodeMs=e/1000;}
enum framesize_t { FRAMESIZE_QVGA, FRAMESIZE_5MP, FRAMESIZE_INVALID };
enum { PIXFORMAT_JPEG, PIXFORMAT_RGB888, JPG_SCALE_8X, JPG_SCALE_NONE, ESP_OK=0, MALLOC_CAP_SPIRAM=0, MALLOC_CAP_8BIT=0 };
struct camera_fb_t { uint8_t* buf; size_t len; int width,height,format; };
uint8_t jpegData[4]{};
camera_fb_t frame{jpegData,4,2592,1944,PIXFORMAT_JPEG};
bool connected=true,cameraOK=true,frameSizeFailure=false,qualityFailure=false;
bool disconnectTransfer=false;
int outputWidth=0,outputHeight=0;
int errors=0,frameGets=0,returns=0,transfers=0,nullAt=0,disconnectGet=0,disconnectStage=0,sets=0;
framesize_t currentSize=FRAMESIZE_QVGA;
camera_fb_t* retainedPhoto=nullptr;
uint32_t photoHeldAt=0;
struct Sensor { struct { framesize_t framesize; } status;
    int set_framesize(Sensor*,framesize_t size) { ++sets; status.framesize=size; return frameSizeFailure?-1:0; }
    int set_quality(Sensor*,int) { return qualityFailure?-1:0; }
    int set_wb_mode(Sensor*,int) {return 0;}
    int set_hmirror(Sensor*,int) {return 0;}
    int set_vflip(Sensor*,int) {return 0;}
    int set_exposure_ctrl(Sensor*,int) {return 0;}
} sensor{{FRAMESIZE_QVGA}};
Sensor* esp_camera_sensor_get() { return &sensor; }
camera_fb_t* esp_camera_fb_get() { ++frameGets; if(frameGets==disconnectGet) connected=false; return frameGets==nullAt?nullptr:&frame; }
void esp_camera_fb_return(camera_fb_t* fb) { assert(fb==&frame); ++returns; }
uint32_t millis() { return 100; }
void delay(int) {}
struct Server { struct Client { bool connected() { return ::connected; } };
    Client client() { return {}; }
    void send(int,const char*,const char*) { ++errors; }
} server;
void error(uint32_t,const char*) { ++errors; }
void transfer(uint32_t,const uint8_t*,size_t,uint16_t w,uint16_t h) { outputWidth=w; outputHeight=h; ++transfers; if(disconnectTransfer) connected=false; }
constexpr size_t CameraMaxJpeg=2*1024*1024;
int allocationCount=0,failAllocation=0,decoderFailure=0;
std::set<void*> allocations;
std::map<void*,size_t> sizes;size_t allocatedBytes=0,memoryBudget=SIZE_MAX;bool failEncoder=false;
void* reserve(size_t size){if(size>memoryBudget-allocatedBytes)return nullptr;auto p=calloc(1,size);if(p){allocations.insert(p);sizes[p]=size;allocatedBytes+=size;}return p;}
void* heap_caps_malloc(size_t size,int) { if(++allocationCount==failAllocation)return nullptr;return reserve(size); }
void trackedFree(void* p) { if(p) { assert(allocations.erase(p)==1);allocatedBytes-=sizes.at(p);sizes.erase(p);std::free(p); } }
void* testEncoderAlloc(size_t size){return failEncoder?nullptr:reserve(size);}
void testEncoderFree(void* p){trackedFree(p);}
bool jpg2rgb565(const uint8_t*,size_t,uint8_t*,int) { if(disconnectStage==1) connected=false; return true; }
bool fmt2rgb888(const uint8_t*,size_t,int,uint8_t*) { if(disconnectStage==1) connected=false; return true; }
int expectedPalette=-1;
bool fmt2jpg(uint8_t* data,size_t bytes,int w,int h,int,int quality,uint8_t** out,size_t* length) {
    if(expectedPalette>=0) {
        assert(w==128 && h==112 && bytes==128*112*3 && quality==jpegQuality(CaptureSettings{}.previewQuality()));
        auto color=gameBoyColor(0,expectedPalette);
        assert(data[0]==color.b && data[1]==color.g && data[2]==color.r);
    }
    *out=static_cast<uint8_t*>(heap_caps_malloc(4,0)); *length=4;
    if(disconnectStage==2) connected=false; return true;
}
int esp_jpg_decode(size_t,int scale,size_t(*read)(void*,size_t,uint8_t*,size_t),
        bool(*write)(void*,uint16_t,uint16_t,uint16_t,uint16_t,uint8_t*),void* arg) {
    assert(scale==JPG_SCALE_NONE);
    uint8_t bytes[4];assert(read(arg,0,bytes,4)==4);
    if(disconnectStage==1)connected=false;
    if(decoderFailure==1)return -1;
    write(arg,0,0,decoderFailure==2?1:frame.width,frame.height,nullptr);
    uint8_t tile[16*16*3]{};
    for(int y=0;y<frame.height;y+=16)for(int x=0;x<frame.width;x+=16) {
        if(!write(arg,x,y,std::min(16,frame.width-x),std::min(16,frame.height-y),tile))return -1;
        if(decoderFailure==3)return -1;
    }
    write(arg,frame.width,frame.height,frame.width,frame.height,nullptr);
    return 0;
}
#define free trackedFree
'''+capture+r'''
#undef free
void reset() {
    assert(allocations.empty());
    assert(allocatedBytes==0);memoryBudget=SIZE_MAX;failEncoder=false;
    currentConfig=CaptureSettings{}.bits;currentQuality=CaptureSettings{}.previewQuality();currentExposure=0;
    expectedPalette=-1;allocationCount=failAllocation=decoderFailure=0;
    connected=cameraOK=true; frameSizeFailure=qualityFailure=disconnectTransfer=false;
    errors=frameGets=returns=transfers=nullAt=disconnectGet=disconnectStage=sets=0;
    currentSize=sensor.status.framesize=FRAMESIZE_QVGA; retainedPhoto=nullptr;
}
using TickType_t=uint32_t;
TickType_t tickNow=0,requestedTicks=0;
TickType_t xTaskGetTickCount() { return tickNow; }
camera_fb_t* cam_take(TickType_t ticks) { requestedTicks=ticks; return &frame; }
camera_fb_t* retryDeadline(TickType_t timeout,TickType_t start) {
'''+deadline+r'''
}
int main() {
    for(int palette=0;palette<4;++palette) {
        reset(); expectedPalette=palette; capture(1,GameBoyStyle+palette,0,false,false);
        assert(transfers==1 && errors==0 && allocations.empty());
    }
    reset(); nullAt=1; capture(1,0,0,true,false);
    assert(frameGets==1 && !returns && errors==1 && !retainedPhoto);
    reset(); nullAt=2; capture(1,0,0,true,false);
    assert(frameGets==2 && returns==1 && errors==1 && !retainedPhoto);
    reset(); connected=false; capture(1,0,0,true,false);
    assert(frameGets==0 && !retainedPhoto && !errors);
    reset(); disconnectGet=1; capture(1,0,0,true,false);
    assert(frameGets==1 && returns==1 && !retainedPhoto && !transfers);
    reset(); disconnectGet=3; capture(1,0,0,true,false);
    assert(frameGets==3 && returns==3 && !retainedPhoto && !transfers);
    reset(); frameSizeFailure=true; capture(1,0,0,true,false);
    assert(errors==1 && currentSize==FRAMESIZE_INVALID && sensor.status.framesize==FRAMESIZE_QVGA);
    frameSizeFailure=false; capture(2,0,0,false,false);
    assert(sets==2 && sensor.status.framesize==FRAMESIZE_QVGA && transfers==1);
    reset(); qualityFailure=true; capture(1,0,0,true,false);
    assert(errors==1 && currentSize==FRAMESIZE_INVALID && frameGets==0);
    qualityFailure=false; capture(2,0,0,false,false);
    assert(sets==2 && transfers==1);
    reset(); disconnectStage=1; capture(1,1,0,false,false);
    assert(returns==1 && allocations.empty() && transfers==0);
    reset(); disconnectStage=2; capture(1,1,0,false,false);
    assert(returns==1 && allocations.empty() && transfers==0);
    reset(); disconnectTransfer=true; capture(1,0,0,true,false);
    assert(retainedPhoto==&frame && frameGets==3 && returns==2);
    connected=true; disconnectTransfer=false; capture(2,1,0,false,true);
    assert(!retainedPhoto && frameGets==3 && returns==3 && allocations.empty() && transfers==2);
    assert(outputWidth==2592 && outputHeight==1944);
    reset(); retainedPhoto=&frame; disconnectStage=1; capture(2,1,0,false,true);
    assert(!retainedPhoto && !frameGets && returns==1 && allocations.empty() && !transfers);
    for(int allocation=1;allocation<=2;++allocation) {
        reset();retainedPhoto=&frame;failAllocation=allocation;capture(2,17,0,false,true);
        assert(returns==1 && errors==1 && !transfers && allocations.empty() && !retainedPhoto);
    }
    for(int failure=1;failure<=3;++failure) {
        reset();retainedPhoto=&frame;decoderFailure=failure;capture(2,17,0,false,true);
        assert(returns==1 && errors==1 && !transfers && allocations.empty() && !retainedPhoto);
    }
    reset();retainedPhoto=&frame;failAllocation=3;capture(2,18,0,false,true,2);
    assert(outputWidth==2592 && outputHeight==1728 && returns==1 && !errors && transfers==1 && allocations.empty());
    // Room for encoder OR optional LUT, not both: required buffers must win.
    reset();memoryBudget=CameraMaxJpeg+2592*16*3+ExpandedFilmLutBytes+10000;
    retainedPhoto=&frame;capture(2,18,0,false,true,2);
    assert(outputWidth==2592 && outputHeight==1728 && !errors && transfers==1 && allocations.empty());
    reset();failEncoder=true;retainedPhoto=&frame;capture(2,18,0,false,true,2);
    assert(errors==1 && !transfers && allocationCount==2 && allocations.empty());
    reset();retainedPhoto=&frame;capture(2,0,0,false,true,2);
    assert(outputWidth==2592 && outputHeight==1728 && returns==1 && !errors && transfers==1 && allocations.empty());
    reset();retainedPhoto=&frame;capture(2,GameBoyStyle,0,false,true,4);
    assert(outputWidth==112 && outputHeight==112 && returns==1 && !errors && transfers==1 && allocations.empty());
    for(uint32_t start : {uint32_t(0),UINT32_MAX-100}) {
        tickNow=start+3999; requestedTicks=0;
        assert(retryDeadline(4000,start)==&frame && requestedTicks==1);
        tickNow=start+4000; requestedTicks=0;
        assert(!retryDeadline(4000,start) && !requestedTicks);
        tickNow=start+4001;
        assert(!retryDeadline(4000,start) && !requestedTicks);
    }
}
'''
cache=root / '.cache'
cache.mkdir(exist_ok=True)
(cache / 'photo-stream-v27').mkdir(exist_ok=True)
(cache / 'photo-stream-v27/esp_heap_caps.h').write_text('#pragma once\n',encoding='utf-8')
source=cache / 'camera_error_paths_test.cpp'
source.write_text(fixture,encoding='utf-8')
exe=cache / 'camera_error_paths_test.exe'
env=os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR']=str(cache / 'zig-photo-v27')
encoder=(root / 'lib/PY260Camera/conversions/jpge.cpp').read_text()
encoder=encoder.replace('namespace jpge {','extern void* testEncoderAlloc(size_t);\nextern void testEncoderFree(void*);\nnamespace jpge {',1)
encoder=encoder.replace('void * b = malloc(nSize);','void * b = testEncoderAlloc(nSize);').replace('jpge_free(void *p) { free(p); }','jpge_free(void *p) { testEncoderFree(p); }')
encoder_file=cache/'jpge_memory_fault.cpp';encoder_file.write_text(encoder)
subprocess.run([str(root / '.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17',
                '-I'+str(root / 'shared'),'-I'+str(root / 'firmware/camera'),
                '-I'+str(root / 'lib/PY260Camera/conversions/private_include'),'-I'+str(cache / 'photo-stream-v27'),
                str(source),str(encoder_file),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
print('PASS: actual capture routine with injected failures/disconnects; owned-buffer cleanup and timeout arithmetic')
