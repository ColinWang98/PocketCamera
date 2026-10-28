"""Run the production raw HTTP upload handler with connection and allocator faults."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/camera/main.cpp').read_text()
start=s.index('class FxUploadHandler')
handler=s[start:s.index('void setup()',start)]
fixture=r'''#include "fx_job.h"
#include <cassert>
#include <string>
#include <map>
#include <vector>
#include <cstdlib>
using namespace pocket;
using String=std::string;
enum HTTPMethod {HTTP_GET,HTTP_POST};enum {RAW_START,RAW_WRITE,RAW_END,RAW_ABORTED};
struct HTTPRaw{int status;size_t totalSize=0,currentSize=0;};
bool connected=true,cameraOK=true,responseStream=false,failAlloc=false,failDeinit=false,failGet=false,failCapacity=false;
uint32_t ticks=0;int allocs=0,frees=0,returned=0,deinits=0,processed=0;size_t at=0,readLimit=SIZE_MAX,disconnectAt=SIZE_MAX;
std::vector<uint8_t> input;
size_t freePsram=0;size_t heap_caps_get_free_size(int){return freePsram;}
struct Client {bool connected(){return ::connected;}int available(){return ::connected?int(input.size()-at):0;}int read(uint8_t*p,size_t n){n=std::min(readLimit,std::min(n,input.size()-at));memcpy(p,input.data()+at,n);at+=n;if(at>=disconnectAt)::connected=false;return int(n);}void stop(){::connected=false;}void setNoDelay(bool){}};
struct WebServer{std::map<String,String> heads;size_t len=0;int code=0;String message;String header(const char*p){return heads[p];}int clientContentLength(){return len;}Client client(){return {};}void send(int c,const char*,const char*m){code=c;message=m;}}server;
struct RequestHandler {virtual bool canHandle(HTTPMethod,String){return false;}virtual bool canRaw(String){return false;}virtual void raw(WebServer&,String,HTTPRaw&){}virtual bool handle(WebServer&,HTTPMethod,String){return false;}};
std::vector<uint8_t> frameStorage(CameraMaxTransferJpeg+32,0xa5);
struct camera_fb_t{uint8_t*buf=frameStorage.data();} frame;camera_fb_t* retainedPhoto=&frame;
bool held=true;int frameGets=0;
camera_fb_t* esp_camera_fb_get(){++frameGets;if(failGet)return nullptr;assert(!held);held=true;return &frame;}
size_t cam_frame_buffer_capacity(camera_fb_t*p){assert(p==&frame&&held);return failCapacity?16:CameraMaxTransferJpeg;}
void cameraMemoryLog(const char*){}
bool ensureCamera(){return cameraOK;}
int currentConfig=1,currentQuality=1,currentExposure=1;enum{FRAMESIZE_INVALID=-1};int currentSize=1;
constexpr int ESP_OK=0,MALLOC_CAP_SPIRAM=0,MALLOC_CAP_8BIT=0;
void esp_camera_fb_return(camera_fb_t*p){assert(p==&frame&&held);held=false;++returned;}
int esp_camera_deinit(){++deinits;return failDeinit?-1:0;}
void* heap_caps_malloc(size_t n,int){if(failAlloc)return nullptr;++allocs;return malloc(n);}
void trackedFree(void*p){if(p)++frees;std::free(p);}
uint32_t millis(){return ticks;}void delay(int n){ticks+=n;}
void processFxJob(const FxJobRequest&,uint8_t*,uint16_t,uint16_t){++processed;}
struct SerialStub{template<class...A>void printf(const char*,A...){}}Serial;
#define free trackedFree
'''+handler+r'''
#undef free
void reset(){assert(allocs==frees);server={};connected=cameraOK=true;responseStream=failAlloc=failDeinit=failGet=failCapacity=false;freePsram=0;at=ticks=0;readLimit=disconnectAt=SIZE_MAX;returned=deinits=processed=0;retainedPhoto=&frame;held=true;frameGets=0;std::fill(frameStorage.begin(),frameStorage.end(),0xa5);input={0xff,0xd8,0xff,0xc0,0,17,8,7,0x98,10,0x20,3,1,0x22,0,2,0x11,1,3,0x11,1,0xff,0xda,0,2,0,0xff,0xd9};server.len=input.size();server.heads["X-Camera-Key"]=CameraKey;server.heads["Content-Type"]="application/octet-stream";server.heads["X-Camera-Job"]="7,18,0,2,72,"+std::to_string(crc32(input.data(),input.size()))+","+std::to_string(input.size());}
void run(FxUploadHandler& h){HTTPRaw raw{RAW_START};h.raw(server,"/fx-job",raw);assert(raw.totalSize==server.len);raw.status=RAW_END;h.raw(server,"/fx-job",raw);h.handle(server,HTTP_POST,"/fx-job");}
int main(){
 FxUploadHandler h;
 reset();run(h);assert(processed==1&&returned==1&&deinits==0&&cameraOK&&allocs==frees&&at==input.size());
 reset();server.heads["X-Camera-Key"]="wrong";run(h);assert(server.code==401&&returned==0&&deinits==0&&allocs==frees&&!processed);
 reset();server.heads["X-Camera-Job"]="7,29,0,2,72,0,2";run(h);assert(server.code==400&&deinits==0&&!processed);
 reset();server.heads["Content-Type"]="text/plain";run(h);assert(server.code==400&&!deinits&&!processed);
 reset();input[10]^=1;run(h);assert(server.code==400&&!processed&&allocs==frees);
 reset();input.pop_back();run(h);assert(server.code==408&&!processed&&allocs==frees);
 reset();readLimit=7;run(h);assert(processed==1&&allocs==frees);
 reset();readLimit=7;disconnectAt=7;run(h);assert(server.code==408&&!processed&&allocs==frees);
 reset();++server.len;run(h);assert(server.code==400&&!deinits&&!processed);
 for(size_t size:{size_t(2572415),CameraMaxTransferJpeg}) {
  reset();input.resize(size,0);input[size-2]=0xff;input[size-1]=0xd9;server.len=size;
  server.heads["X-Camera-Job"]="7,18,0,2,72,"+std::to_string(crc32(input.data(),input.size()))+","+std::to_string(input.size());
  run(h);assert(processed==1&&at==size&&allocs==frees&&!held&&returned==1);for(size_t i=CameraMaxTransferJpeg;i<frameStorage.size();++i)assert(frameStorage[i]==0xa5);
 }
 reset();server.len=CameraMaxTransferJpeg+1;server.heads["X-Camera-Job"]="7,18,0,2,72,0,5242881";run(h);assert(server.code==400&&!deinits&&!processed);
 reset();retainedPhoto=nullptr;held=false;run(h);assert(processed==1&&frameGets==1&&returned==1&&deinits==0);
 reset();retainedPhoto=nullptr;held=false;failGet=true;run(h);assert(server.code==503&&!processed&&!returned&&!held&&cameraOK);
 reset();failCapacity=true;run(h);assert(server.code==503&&!processed&&returned==1&&!held&&cameraOK);
 reset();cameraOK=false;run(h);assert(server.code==503&&!processed&&!returned);
 reset();input[3]=0xc2;server.heads["X-Camera-Job"]="7,18,0,2,72,"+std::to_string(crc32(input.data(),input.size()))+","+std::to_string(input.size());run(h);assert(server.code==400&&!processed&&allocs==frees);
 for(int i=0;i<30;++i){reset();run(h);assert(processed==1&&allocs==frees&&!held&&returned==1&&cameraOK&&!deinits);}
 // A saved JPEG must process without a fresh sensor frame when PSRAM can hold it.
 reset();freePsram=1024*1024;cameraOK=false;failGet=true;run(h);assert(processed==1&&frameGets==0&&returned==0&&allocs==frees);
 reset();freePsram=1024*1024;input[10]^=1;run(h);assert(server.code==400&&!processed&&allocs==frees&&!returned);
 reset();freePsram=1024*1024;readLimit=7;disconnectAt=7;run(h);assert(server.code==408&&!processed&&allocs==frees&&!returned);
 reset();freePsram=1024*1024;failAlloc=true;run(h);assert(processed==1&&returned==1&&allocs==frees);
 for(int i=0;i<30;++i){reset();freePsram=1024*1024;run(h);assert(processed==1&&allocs==frees&&returned==0&&frameGets==0);}
}'''
source=r/'.cache/fx_upload_test.cpp';source.write_text(fixture);exe=source.with_suffix('.exe');env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(r/'shared'),str(source),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
print('PASS: raw handler uses owned PSRAM without sensor acquisition, frees on faults, falls back to sole5MiB frame, and survives 30 cycles per path')
