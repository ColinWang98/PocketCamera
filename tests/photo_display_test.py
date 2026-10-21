"""Exercise saved-photo drawing with the pinned M5GFX image alignment implementation."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text(encoding='utf-8')
draw=s[s.index('bool drawPhotoFile('):s.index('void startPhotoReview(')]
expire=s[s.index('    if(photoReview && !photoReviewActive('):s.index('    if(!selfTimer.active()) return;',s.index('void photoInteractionTick()'))]
gfx=(r/'.pio/libdeps/adv/M5GFX/src/lgfx/v1/LGFXBase.cpp').read_text(encoding='utf-8')
info=gfx[gfx.index('  struct image_info_t'):gfx.index('  bool LGFXBase::draw_bmp(')]
fixture=r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstdio>
#include <string>
#include "photo_job.h"
#include "photo_crop.h"
using namespace pocket;
enum datum_t{top_left=0,top_center=1,top_right=2,middle_left=4,middle_center=5,bottom_left=8,baseline_left=16};
struct LGFXBase{
 int cx=0,cy=0,cw=240,ch=135;
 void getClipRect(int* x,int* y,int* w,int* h){*x=cx;*y=cy;*w=cw;*h=ch;}
 void setClipRect(int x,int y,int w,int h){cx=x;cy=y;cw=w;ch=h;}
 int width(){return 240;}int height(){return 135;}
};
'''+info+r'''
struct String:std::string {using std::string::string;String(const std::string& s):std::string(s){} size_t length()const{return size();}bool endsWith(const char* p)const{std::string t(p);return size()>=t.size()&&compare(size()-t.size(),t.size(),t)==0;}String substring(size_t a,size_t b)const{return substr(a,b-a);}};
struct Jobs {bool waiting=false;PhotoJob job;bool load(const String&,PhotoJob& out){out=job;return waiting;}}photoJobs;
struct File{operator bool(){return true;}void close(){}};
struct SDClass{File open(const String&){return {};}} SD;
struct PhotoRect{int x,y,w,h;};
constexpr uint16_t TFT_BLACK=0;
struct Canvas:LGFXBase{
 int sourceW=2592,sourceH=1944,drawX=0,drawY=0,drawW=0,drawH=0;
 void fillRect(int,int,int,int,uint16_t){}
 bool drawJpg(File*,int x,int y,int w,int h,int ox,int oy,float sx,float sy,datum_t datum=top_left){
  image_info_t info;bool ok=info.begin(this,x,y,w,h,ox,oy,sx,sy,datum,sourceW,sourceH);
  drawX=info.x;drawY=info.y;drawW=info.maxWidth;drawH=info.maxHeight;info.end();return ok;
 }
} screen;
bool photoReview=true,hasPreview=true;uint32_t photoReviewStarted=0;
uint32_t millis(){return 2001;}bool photoReviewActive(uint32_t now,uint32_t start){return now-start<2000;}
void message(const char*){}
'''+draw+r'''
void expireReview(){
'''+expire+r'''
}
int main(){
 for(auto rect:{PhotoRect{4,18,152,99},PhotoRect{0,0,240,135},PhotoRect{0,0,240,120},PhotoRect{5,23,50,29}}){
  for(auto size:{PhotoRect{0,0,2592,1944},PhotoRect{0,0,2592,1728},PhotoRect{0,0,1944,1944},PhotoRect{0,0,128,112}}){
   screen.sourceW=size.w;screen.sourceH=size.h;assert(drawPhotoFile("photo.jpg",rect));
   assert(std::abs(2*screen.drawX+screen.drawW-(2*rect.x+rect.w))<=2);
   assert(std::abs(2*screen.drawY+screen.drawH-(2*rect.y+rect.h))<=2);
   assert(screen.drawX>=rect.x&&screen.drawY>=rect.y&&screen.drawX+screen.drawW<=rect.x+rect.w&&screen.drawY+screen.drawH<=rect.y+rect.h);
  }
 }
 photoJobs.waiting=true;
 for(int style:{0,13,18})for(int mask=0;mask<5;++mask)for(int zoom=0;zoom<4;++zoom){
  photoJobs.job.style=style;photoJobs.job.mask=mask;photoJobs.job.zoom=zoom;
  screen.sourceW=2592;screen.sourceH=1944;
  assert(drawPhotoFile("/DCIM/test_ORIG.jpg",{0,0,240,120}));
  assert(screen.drawX>=0&&screen.drawY>=0&&screen.drawX+screen.drawW<=240&&screen.drawY+screen.drawH<=120);
  if(style==13&&mask==0)assert(std::abs(screen.drawW*112-screen.drawH*128)<200);
  else if(mask==2)assert(std::abs(screen.drawW*2-screen.drawH*3)<5);
 }
 expireReview();assert(!photoReview&&hasPreview);
 puts("PASS: actual saved-photo draw centers all aspect ratios within panel/fullscreen/gallery; review expiry keeps last image until live frame");
}
'''
c=r/'.cache';src=c/'photo_display_test.cpp';src.write_text(fixture)
e=c/'photo_display_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(c/'zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(e)],check=True,env=env)
subprocess.run([str(e)],check=True)
