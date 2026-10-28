"""Exercise actual resumable gallery layout and thumbnail cache with real JPEGs."""
from pathlib import Path
from PIL import Image
import ast,os,subprocess
r=Path(__file__).resolve().parents[1];c=r/'.cache/photo-display';c.mkdir(parents=True,exist_ok=True)
tree=ast.parse((r/'tests/photo_jobs_store_test.py').read_text())
fixture=next(n.value.args[0].value for n in tree.body if isinstance(n,ast.Expr) and isinstance(n.value,ast.Call) and isinstance(n.value.func,ast.Attribute) and n.value.func.attr=='write_text')
fixture=fixture.replace('position','offset').replace('String name()const{return path;}', 'String name()const{return path;} size_t position()const{return offset;} bool seek(size_t n){if(n>size())return false;offset=n;return true;} unsigned getLastWrite(){return 123;}')
(c/'SD.h').write_text(fixture)
(c/'test.cpp').write_text(r'''
#include "SD.h"
#include "photo_ui.h"
#include "photo_job.h"
#include <cassert>
#include <cstdio>
constexpr int TFT_BLACK=0;
struct Canvas {
 int left=999,top=999,right=-1,bottom=-1;std::vector<uint16_t> pixels=std::vector<uint16_t>(240*135);
 void reset(){left=top=999;right=bottom=-1;std::fill(pixels.begin(),pixels.end(),0);}
 void fillRect(int,int,int,int,int){}
 void drawPixel(int x,int y,uint16_t color){assert(x>=0&&y>=0&&x<240&&y<135);left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);pixels[y*240+x]=color;}
}screen;
#include "GalleryReader.h"
using namespace pocket;
void drain(GalleryReader& r){unsigned n=0;while(r.active()){assert(r.step());assert(++n<100000);}}
int main(int argc,char**argv){
 assert(argc==2);FILE* f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);std::vector<uint8_t> jpg(n);assert(fread(jpg.data(),1,n,f)==n);fclose(f);
 String path="/DCIM/test.jpg";disk[path]=std::make_shared<Node>(Node{jpg});alignas(8) uint8_t scratch[12288];GalleryReader reader;
 for(auto rect:{PhotoRect{4,18,152,99},PhotoRect{0,0,240,135},PhotoRect{0,0,240,120},PhotoRect{5,23,50,29}}){
  for(int mask=0;mask<5;++mask)for(int zoom=0;zoom<4;++zoom){
   screen.reset();assert(reader.begin(path,rect,photoCrop(320,240,zoom,mask),false,0,scratch));assert(reader.active());drain(reader);
   assert(screen.left>=rect.x&&screen.top>=rect.y&&screen.right<rect.x+rect.w&&screen.bottom<rect.y+rect.h);
   assert(abs(screen.left+screen.right+1-(2*rect.x+rect.w))<=2&&abs(screen.top+screen.bottom+1-(2*rect.y+rect.h))<=2);
  }
 }
 screen.reset();assert(reader.begin(path,{5,23,50,29},{},true,7,scratch));assert(reader.active());drain(reader);
 auto expected=screen.pixels;assert(SD.exists(path+".thumb"));assert(disk[path+".thumb"]->bytes.size()<=24+64*64*2);
 screen.reset();assert(reader.begin(path,{5,23,50,29},{},true,7,scratch));assert(!reader.active()&&screen.pixels==expected);
 disk[path+".thumb"]->bytes.back()^=1;
 assert(reader.begin(path,{5,23,50,29},{},true,7,scratch));assert(reader.active());drain(reader);assert(disk[path]->bytes==jpg);
 assert(reader.begin(path,{0,0,240,120},{},false,0,scratch));assert(reader.step());reader.cancel();assert(!reader.active());
 assert(reader.begin(path,{0,0,240,120},{},true,8,scratch)&&reader.active());drain(reader); // changed recipe invalidates cache
 puts("PASS: real resumable layout: 80 crop/zoom/viewport combinations, bounded proportional cache, corruption, invalidation and cancellation");
}
''')
im=Image.frombytes('RGB',(320,240),bytes((x*13+y*7+k*41)%256 for y in range(240) for x in range(320) for k in range(3)));im.save(c/'input.jpg',quality=90)
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host');zig=str(r/'.tools/ziglang/zig.exe')
subprocess.run([zig,'cc','-w','-O2','-c',str(r/'third_party/tjpgd/lgfx_tjpgd.c'),'-o',str(c/'decoder.o')],env=env,check=True)
exe=c/'test.exe'
subprocess.run([zig,'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(c/'test.cpp'),str(c/'decoder.o'),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe),str(c/'input.jpg')],check=True)
