"""Compare each MCU/scale against the pinned, unmodified M5GFX decoder."""
from pathlib import Path
from PIL import Image
import subprocess,os
r=Path(__file__).resolve().parents[1];c=r/'.cache/resume-jpeg';c.mkdir(parents=True,exist_ok=True)
vendor=r/'.pio/libdeps/adv/M5GFX/src/lgfx/utility'
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host');zig=str(r/'.tools/ziglang/zig.exe')
subprocess.run([zig,'cc','-w','-O2','-Dlgfx_jd_prepare=reference_prepare','-Dlgfx_jd_decomp=reference_decomp','-c',str(vendor/'lgfx_tjpgd.c'),'-o',str(c/'reference.o')],env=env,check=True)
subprocess.run([zig,'cc','-w','-O2','-c',str(r/'third_party/tjpgd/lgfx_tjpgd.c'),'-o',str(c/'resume.o')],env=env,check=True)
(c/'test.cpp').write_text(r'''
#include "resume.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>
extern "C" JRESULT reference_prepare(lgfxJdec*,uint32_t(*)(void*,uint8_t*,uint32_t),void*,uint_fast16_t,void*);
extern "C" JRESULT reference_decomp(lgfxJdec*,uint32_t(*)(void*,void*,JRECT*),uint_fast8_t);
struct Context{std::vector<uint8_t> data,out;size_t at=0;unsigned calls=0;};
uint32_t input(void* arg,uint8_t* data,uint32_t n){auto& c=*(Context*)arg;n=std::min(size_t(n),c.data.size()-c.at);if(data)memcpy(data,c.data.data()+c.at,n);c.at+=n;return n;}
uint32_t output(void* arg,void* bitmap,JRECT* rect){auto& c=*(Context*)arg;size_t n=(rect->right-rect->left+1)*(rect->bottom-rect->top+1)*3;auto p=(uint8_t*)bitmap;c.out.insert(c.out.end(),p,p+n);++c.calls;return 1;}
int main(int argc,char**argv){
 for(int f=1;f<argc;++f){FILE* file=fopen(argv[f],"rb");assert(file);fseek(file,0,SEEK_END);size_t n=ftell(file);rewind(file);Context source;source.data.resize(n);assert(fread(source.data.data(),1,n,file)==n);fclose(file);
 for(unsigned scale=0;scale<4;++scale){Context ref=source,got=source;lgfxJdec a{},b{};alignas(8) uint8_t workA[4096],workB[4096];
 assert(reference_prepare(&a,input,workA,sizeof(workA),&ref)==JDR_OK);assert(lgfx_jd_prepare(&b,input,workB,sizeof(workB),&got)==JDR_OK);
 assert(reference_decomp(&a,output,scale)==JDR_OK);PocketJpegCursor cursor;
 assert(pocket_jd_start(&b,&cursor,scale)==JDR_OK);
 while(cursor.y<b.height){unsigned before=got.calls;assert(pocket_jd_step(&b,&cursor,output)==JDR_OK);assert(got.calls<=before+1);}
 assert(got.calls==ref.calls&&got.out==ref.out);
 }}puts("PASS: resumable MCU output byte-identical to pinned decoder, four scales, color/grayscale/subsampling/restart/odd edges");
}
''')
exe=c/'test.exe';subprocess.run([zig,'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(r/'third_party/tjpgd'),str(c/'test.cpp'),str(c/'reference.o'),str(c/'resume.o'),'-o',str(exe)],env=env,check=True)
paths=[]
for w,h in [(37,29),(320,240),(2592,1944)]:
    raw=bytes((x*37+y*53+k*79)%256 for y in range(h) for x in range(w) for k in range(3))
    im=Image.frombytes('RGB',(w,h),raw)
    for sub in [0,1,2]:
        p=c/f'{w}-{sub}.jpg';im.save(p,quality=90,subsampling=sub,restart_marker_blocks=7);paths.append(str(p))
    p=c/f'{w}-gray.jpg';im.convert('L').save(p,quality=85);paths.append(str(p))
subprocess.run([str(exe),*paths],check=True)
