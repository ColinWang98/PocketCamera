"""Execute actual capture preparation with a simulated sensor/I2C error."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/camera/main.cpp').read_text()
a=s.index('void capture(');b=s.index('    auto fb=photoEffect?',a)
fixture=r'''
#include "capture_settings.h"
using namespace pocket;
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <string>
std::string order;
enum framesize_t {FRAMESIZE_QVGA,FRAMESIZE_5MP,FRAMESIZE_INVALID};
framesize_t currentSize=FRAMESIZE_QVGA;int currentExposure=0,currentConfig=64,currentQuality=2;
CaptureSettings retainedSettings;
bool cameraOK=true,responseStream=false,failWrite=false;int writes=0,discarded=0,errors=0,level=-1;
int wb=-1,mirror=-1,flip=-1,q=-1;bool failConfig=false;
struct camera_fb_t{} frame;camera_fb_t* retainedPhoto=nullptr;
struct Sensor {struct Status {framesize_t framesize=FRAMESIZE_QVGA;}status;
 int set_exposure_ctrl(Sensor*,int ec){++writes;level=ec;return failWrite?-1:0;}
 int set_framesize(Sensor*,framesize_t f){order+="R";status.framesize=f;q=-99;wb=-99;return 0;}
 int set_quality(Sensor*,int v){order+="Q";q=v;return 0;}
 int set_wb_mode(Sensor*,int v){wb=v;return 0;}
 int set_hmirror(Sensor*,int v){mirror=v;return failConfig?-1:0;}
 int set_vflip(Sensor*,int v){flip=v;return 0;}
}sensor;
Sensor* esp_camera_sensor_get(){return &sensor;}
camera_fb_t* esp_camera_fb_get(){++discarded;return &frame;}
void esp_camera_fb_return(camera_fb_t*){}uint32_t micros(){return 0;}
bool clientCancelled(){return false;}void delay(int){}
void error(uint32_t,const char*){++errors;}
struct Server{void send(int,const char*,const char*){++errors;}}server;
'''+s[a:b]+r'''}
int main(){
 capture(1,0,0,false,false,0,5);assert(writes==1&&level==5&&currentExposure==5&&discarded==2);
 capture(2,0,0,false,false,0,5);assert(writes==1&&discarded==2);
 order.clear();capture(3,0,0,true,false,0,0);assert(order.front()=='R' && order.back()=='Q' && q==CaptureSettings{}.photoQuality() && wb==0);assert(writes==2&&level==0&&currentExposure==0&&currentSize==FRAMESIZE_5MP);
 retainedPhoto=&frame;capture(4,17,0,false,true,0,6);assert(writes==2&&retainedPhoto==&frame);
 retainedPhoto=nullptr;failWrite=true;capture(5,0,0,false,false,0,3);assert(errors==1&&currentExposure==-1);
 failWrite=false;capture(6,0,0,false,false,0,3);assert(currentExposure==3&&writes==4);
 CaptureSettings config;assert(config.load(451));
 capture(7,0,0,false,false,0,3,config);assert(wb==3&&mirror==1&&flip==1&&q==2);
 capture(8,0,0,true,false,0,3,config);assert(q==0);
 retainedPhoto=&frame;retainedSettings=config;
 capture(9,17,0,false,true,0,3);assert(wb==3&&mirror==1&&q==0);
 retainedPhoto=nullptr;failConfig=true;
 capture(10,0,0,false,false,0,3);assert(currentConfig==-1);
 failConfig=false;capture(11,0,0,false,false,0,3,config);assert(currentConfig==451&&wb==3&&flip==1);
 puts("PASS: actual sensor preparation changes EC once, warms frames, restores neutral, preserves retained exposure, retries I2C failure");
}
'''
src=r/'.cache/exposure_capture_test.cpp';src.write_text(fixture);exe=src.with_suffix('.exe')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
