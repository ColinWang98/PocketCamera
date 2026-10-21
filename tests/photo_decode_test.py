"""Vendor JPEG decoder + actual camera adapters + strip encoder, compared via Pillow."""
from pathlib import Path
import os,subprocess
from PIL import Image,ImageChops,ImageStat
root=Path(__file__).resolve().parents[1]
cache=root/'.cache/photo-decode-v27';cache.mkdir(parents=True,exist_ok=True)
(cache/'esp_err.h').write_text('#pragma once\ntypedef int esp_err_t;\n#define ESP_OK 0\n#define ESP_FAIL -1\n')
(cache/'esp_heap_caps.h').write_text('#pragma once\n')
(cache/'esp_system.h').write_text('#pragma once\n#define ESP_IDF_VERSION_MAJOR 5\n')
(cache/'esp_log.h').write_text('#pragma once\n#define ESP_LOGE(...) ((void)0)\n')
main=(root/'firmware/camera/main.cpp').read_text(encoding='utf-8')
adapters=main[main.index('bool photoKeepGoing()'):main.index('void fullResolutionEffect(')]
fixture=r"""
#include "PhotoJpegStream.h"
#include "esp_jpg_decode.h"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace pocket;
bool cancelled=false;
bool clientCancelled(){return cancelled;}
uint32_t millis(){static uint32_t t=0;return ++t;}
void delay(int){}
uint32_t ticks=UINT32_MAX-10000;
uint32_t fakeMicros(){uint32_t t=ticks;ticks+=11;return t;}
unsigned progressCalls=0,lastPercent=0;uint32_t lastDecode=0,lastFilter=0,lastEncode=0;
void progress(uint8_t p,uint32_t d,uint32_t f,uint32_t e){assert(p>=lastPercent&&p<=100&&d>=lastDecode&&f>=lastFilter&&e>=lastEncode);lastPercent=p;lastDecode=d;lastFilter=f;lastEncode=e;++progressCalls;ticks+=100;}
"""+adapters+r"""
int main(int argc,char**argv){
 assert(argc==8 || argc==9);int fault=argc==9?atoi(argv[8]):0;int w=atoi(argv[3]),h=atoi(argv[4]),zoom=atoi(argv[5]),mask=atoi(argv[6]),style=atoi(argv[7]);
 FILE*f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);std::vector<uint8_t>source(n);assert(fread(source.data(),1,n,f)==n);fclose(f);
 auto crop=photoCrop(w,h,zoom,mask);std::vector<uint8_t>strip(crop.w*16*3),jpeg(2*1024*1024);
 uint32_t started=ticks;
 std::vector<uint8_t> table(ExpandedFilmLutBytes);
 PhotoJpegStream output(strip.data(),jpeg.data(),jpeg.size(),photoKeepGoing,fakeMicros);
 assert(output.begin(w,h,crop,style));assert(output.prepareLut(table.data()));
 if(fault==1)source.resize(n/2);
 PhotoDecode context{source.data(),source.size(),output,w+(fault==2),h,progress};
 if(fault==3)cancelled=true;
 bool ok=esp_jpg_decode(source.size(),JPG_SCALE_NONE,photoRead,photoWrite,&context)==ESP_OK && context.valid && output.finish();
 if(fault){assert(!ok);return 0;}assert(ok);
 assert(progressCalls>0&&lastPercent==100&&output.filterMicros()>0&&output.encodeMicros()>0);
 assert(context.decodeMicros()+output.filterMicros()+output.encodeMicros()<uint32_t(ticks-started));
 f=fopen(argv[2],"wb");assert(f);fwrite(jpeg.data(),1,output.size(),f);fclose(f);
}
"""
(cache/'test.cpp').write_text(fixture,encoding='utf-8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(root/'.cache/zig-photo-v27')
zig=str(root/'.tools/ziglang/zig.exe')
includes=['-I'+str(root/'shared'),'-I'+str(root/'firmware/camera'),'-I'+str(root/'lib/PY260Camera/conversions/include'),'-I'+str(root/'lib/PY260Camera/conversions/private_include'),'-I'+str(root/'lib/PY260Camera/target/jpeg_include'),'-I'+str(cache)]
objects=[]
for name,source in [('decode','lib/PY260Camera/conversions/esp_jpg_decode.c'),('tjpgd','lib/PY260Camera/target/tjpgd.c')]:
    obj=cache/(name+'.o');objects.append(str(obj))
    subprocess.run([zig,'cc','-w','-O2','-c',*includes,str(root/source),'-o',str(obj)],check=True,env=env)
exe=cache/'test.exe'
subprocess.run([zig,'c++','-w','-O2','-UNDEBUG','-std=c++17',*includes,str(cache/'test.cpp'),str(root/'lib/PY260Camera/conversions/jpge.cpp'),*objects,'-o',str(exe)],check=True,env=env)
for w,h in [(319,241),(2592,1944)]:
    # Synthetic RGB gradient built for decoder orientation/crop tests; no user photos modified.
    im=Image.new('RGB',(w,h));row=bytearray(w*h*3)
    for y in range(h):
        for x in range(w):
            i=(y*w+x)*3;row[i:i+3]=bytes((30+x*190//w,20+y*190//h,70))
    im=Image.frombytes('RGB',(w,h),bytes(row));src=cache/f'source-{w}.jpg';im.save(src,quality=95,subsampling=2)
    decoded=Image.open(src).convert('RGB')
    for zoom,mask in [(0,0),(0,2),(1,3),(3,4)]:
        out=cache/f'out-{w}-z{zoom}-m{mask}.jpg'
        subprocess.run([str(exe),str(src),str(out),str(w),str(h),str(zoom),str(mask),'0'],check=True)
        scale=[100,125,150,200][zoom];cw,ch=w*100//scale,h*100//scale;x,y=(w-cw)//2,(h-ch)//2
        if mask:
            n,d=[(0,1),(4,3),(3,2),(16,9),(1,1)][mask];u=min(cw//n,ch//d);ww,hh=u*n,u*d;x+=(cw-ww)//2;y+=(ch-hh)//2;cw,ch=ww,hh
        result=Image.open(out).convert('RGB');assert result.size==(cw,ch)
        mean=ImageStat.Stat(ImageChops.difference(result,decoded.crop((x,y,x+cw,y+ch)))).mean
        assert max(mean)<3,mean
    for fault in [1,2,3]:
        subprocess.run([str(exe),str(src),str(cache/'invalid.jpg'),str(w),str(h),'0','0','17',str(fault)],check=True)
    # Real LUT must remain full size and its monochrome output must preserve neutral channels.
    out=cache/f'film-{w}.jpg';subprocess.run([str(exe),str(src),str(out),str(w),str(h),'0','0','23'],check=True)
    result=Image.open(out).convert('RGB');assert result.size==(w,h)
    r,g,b=result.split();assert ImageStat.Stat(ImageChops.difference(r,b)).mean[0]<2
print('PASS: vendor esp_jpg_decode callbacks + production adapter + jpge; 10 JPEGs at native/odd size, exact crops, RGB orientation and full-size Tri-X, truncated input, mismatched dimensions and cancellation')
