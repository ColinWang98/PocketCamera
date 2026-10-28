"""Real decoder/encoder through actual deferred processing and framed network sink."""
from pathlib import Path
import os, subprocess
from PIL import Image
r=Path(__file__).resolve().parents[1];cache=r/'.cache/fx-stream';cache.mkdir(exist_ok=True)
(cache/'esp_err.h').write_text('#pragma once\ntypedef int esp_err_t;\n#define ESP_OK 0\n#define ESP_FAIL -1\n')
(cache/'esp_heap_caps.h').write_text('#pragma once\n')
(cache/'esp_system.h').write_text('#pragma once\n#define ESP_IDF_VERSION_MAJOR 5\n')
(cache/'esp_log.h').write_text('#pragma once\n#define ESP_LOGE(...) ((void)0)\n')
s=(r/'firmware/camera/main.cpp').read_text()
adapters=s[s.index('bool photoKeepGoing()'):s.index('void fullResolutionEffect(')]
stream=s[s.index('class StreamImage'):s.index('class FxUploadHandler')]
converter=(r/'lib/PY260Camera/conversions/to_bmp.c').read_text()
# Compile the vendor RGB565 decoder callbacks unchanged.
conv=converter[converter.index('static bool _rgb565_write('):converter.index('static bool jpg2rgb888(')]
conv+=converter[converter.index('bool jpg2rgb565('):converter.index('bool jpg2bmp(')]
# ESP32 size_t is unsigned int; normalize its callback return type for 64-bit host.
conv=conv.replace('static unsigned int _jpg_read(', 'static size_t _jpg_read(')
fixture=r'''#include "fx_job.h"
#include "PhotoJpegStream.h"
#include "photo_progress.h"
#include "esp_jpg_decode.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <map>
#include <cstdlib>
using namespace pocket;
bool connected=true,responseStream=false;size_t failWireAt=SIZE_MAX;
std::vector<uint8_t> wire;
struct WiFiClient{bool connected(){return ::connected;}void stop(){::connected=false;}void setNoDelay(bool){}};
struct Server{WiFiClient client(){return {};}}server;
bool writeAll(WiFiClient&,const uint8_t*p,size_t n){if(!connected||wire.size()+n>failWireAt){connected=false;return false;}wire.insert(wire.end(),p,p+n);return true;}
bool sendPacket(WiFiClient&client,Type t,uint32_t id,const uint8_t*p,size_t n){auto b=packet(t,id,p,n);return writeAll(client,b.data(),b.size());}
uint32_t millis(){static uint32_t t=0;return t++;}uint32_t micros(){return millis()*1000;}void delay(int){}
bool clientCancelled(){return !connected;}
PhotoProgress photoProgress;uint32_t progressId=0,networkWaitUs=0;
void publishProgress(bool=false){}
void photoPipelineProgress(uint8_t p,uint32_t d,uint32_t f,uint32_t e){photoProgress.percent=p;photoProgress.decodeMs=d/1000;photoProgress.filterMs=f/1000;photoProgress.encodeMs=e/1000;}
void error(uint32_t,const char*){assert(false);}
struct SerialStub{template<class...A>void printf(const char*,A...){}}Serial;
constexpr int MALLOC_CAP_SPIRAM=0,MALLOC_CAP_8BIT=0;
std::map<void*,size_t> allocations;size_t peak=0,live=0;
void* heap_caps_malloc(size_t n,int){auto p=malloc(n);assert(p);allocations[p]=n;live+=n;peak=std::max(peak,live);return p;}
void trackedFree(void*p){if(!p)return;assert(allocations.count(p));live-=allocations[p];allocations.erase(p);std::free(p);}
void* _malloc(size_t n){return heap_caps_malloc(n,0);}
struct rgb_jpg_decoder{uint16_t width,height;const uint8_t* input;uint8_t* output;size_t data_offset;};
'''+conv+'\n#define free trackedFree\n'+adapters+stream+r'''
#undef free
int main(int argc,char**argv){
 assert(argc==7);int style=atoi(argv[3]),mask=atoi(argv[4]),zoom=atoi(argv[5]),fault=atoi(argv[6]);
 FILE*f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);std::vector<uint8_t> source(n);assert(fread(source.data(),1,n,f)==n);fclose(f);
 uint16_t w,h;assert(fxJpegDimensions(source.data(),n,w,h));
 FxJobRequest job;job.id=7;job.style=style;job.zoom=zoom;job.mask=mask;job.size=n;
 if(fault==1)failWireAt=2000;
 if(fault==2){source.resize(source.size()/2);job.size=source.size();}
 StreamImage network(7);
 bool ok=isGameBoyStyle(style)?streamGameBoy(job,source.data(),w,h,network):streamFullEffect(job,source.data(),w,h,network);
 assert(allocations.empty()&&live==0&&peak<512*1024);
 if(fault){assert(!ok);if(fault==1)assert(!connected);return 0;}
 assert(ok);
 Reader reader;std::vector<uint8_t> jpeg;bool started=false,ended=false;int ow=0,oh=0;
 for(uint8_t b:wire)if(reader.push(b)){
   assert(reader.id()==7);
   switch(reader.type()){
    case Type::StreamStart:assert(!started&&reader.size()==4);started=true;ow=reader.data()[0]+256*reader.data()[1];oh=reader.data()[2]+256*reader.data()[3];break;
    case Type::Data:assert(started&&!ended&&reader.size()>4&&get32(reader.data())==jpeg.size());jpeg.insert(jpeg.end(),reader.data()+4,reader.data()+reader.size());break;
    case Type::StreamEnd:assert(started&&!ended&&reader.size()==8&&get32(reader.data())==jpeg.size()&&get32(reader.data()+4)==crc32(jpeg.data(),jpeg.size()));ended=true;break;
    default:assert(false);
   }
 }
 assert(ended&&jpeg.size()==network.size());uint16_t jw,jh;assert(fxJpegDimensions(jpeg.data(),jpeg.size(),jw,jh)&&jw==ow&&jh==oh);
 if(isGameBoyStyle(style)) {
  // Verified legacy fmt2jpg writes the logical crop; scale=8 is source decode, not output upscale.
  const int expectedW[]={128,128,126,128,112},expectedH[]={112,96,84,72,112};
  assert(ow==expectedW[mask]&&oh==expectedH[mask]);
 } else {auto crop=photoCrop(w,h,zoom,mask);assert(ow==crop.w&&oh==crop.h);}
 f=fopen(argv[2],"wb");assert(f);fwrite(jpeg.data(),1,jpeg.size(),f);fclose(f);
}'''
(cache/'test.cpp').write_text(fixture)
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-photo-v27');zig=str(r/'.tools/ziglang/zig.exe')
includes=['-I'+str(r/'shared'),'-I'+str(r/'firmware/camera'),'-I'+str(r/'lib/PY260Camera/conversions/include'),'-I'+str(r/'lib/PY260Camera/conversions/private_include'),'-I'+str(r/'lib/PY260Camera/target/jpeg_include'),'-I'+str(cache)]
objects=[]
for name,src in [('decode','lib/PY260Camera/conversions/esp_jpg_decode.c'),('tjpgd','lib/PY260Camera/target/tjpgd.c')]:
 obj=cache/(name+'.o');objects.append(str(obj));subprocess.run([zig,'cc','-w','-O2','-c',*includes,str(r/src),'-o',str(obj)],check=True,env=env)
exe=cache/'test.exe'
subprocess.run([zig,'c++','-w','-O2','-UNDEBUG','-std=c++17',*includes,str(cache/'test.cpp'),str(r/'lib/PY260Camera/conversions/jpge.cpp'),*objects,'-o',str(exe)],check=True,env=env)
for width,height in [(319,241),(2592,1944)]:
 src=cache/f'source-{width}.jpg';Image.linear_gradient('L').resize((width,height)).convert('RGB').save(src,quality=90)
 styles=range(29) if width==2592 else [0,18]
 for style in styles:
  cases=[(0,0),(1,0),(2,1),(3,3),(4,3)] if 13<=style<=16 else [(0,0),(2,1),(4,3)]
  for mask,zoom in cases:
   out=cache/f'out-{width}-{style}-{mask}-{zoom}.jpg'
   subprocess.run([str(exe),str(src),str(out),str(style),str(mask),str(zoom),'0'],check=True)
   im=Image.open(out);im.load()
   if 13<=style<=16:
    # Explicit legacy output dimensions, independent of photoCrop implementation.
    assert im.size==[(128,112),(128,96),(126,84),(128,72),(112,112)][mask]
  for fault in ['1','2']:
   subprocess.run([str(exe),str(src),str(cache/'cancel.jpg'),str(style),'0','0',fault],check=True)
print('PASS: real deferred 29-style pipeline, crops/zoom, RGB565 GB, bounded allocations, CAM1 stream length/CRC, and disconnect cleanup')
