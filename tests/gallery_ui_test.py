"""Exercise actual gallery prompts/rendering/list cache with a deterministic display and SD."""
from pathlib import Path
import ast,os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
assert 'void beginGalleryDelete()' in s,'Gallery delete confirmation is not implemented'
c=r/'.cache/gallery-ui-test';c.mkdir(parents=True,exist_ok=True)
tree=ast.parse((r/'tests/photo_jobs_store_test.py').read_text(encoding='utf8'))
fixture=next(n.value.args[0].value for n in tree.body if isinstance(n,ast.Expr) and isinstance(n.value,ast.Call) and isinstance(n.value.func,ast.Attribute) and n.value.func.attr=='write_text')
fixture=fixture.replace('size_t length()const{return size();}', 'void toLowerCase(){for(char& c:*this)c=tolower(c);} size_t length()const{return size();}')
fixture=fixture.replace('#include <map>','#include <cctype>\n#include <map>')
fixture=fixture.replace('inline std::map<String,std::shared_ptr<Node>> disk;', 'inline std::map<String,std::shared_ptr<Node>> disk; inline int sdOpens=0;inline String failRemove;')
fixture=fixture.replace('File open(const String& p,int mode=FILE_READ){', 'File open(const String& p,int mode=FILE_READ){++sdOpens;')
fixture=fixture.replace('bool remove(const String& p){bool existed=', 'bool remove(const String& p){if(p==failRemove)return false;bool existed=')
(c/'SD.h').write_text(fixture,encoding='utf8')
listing=s[s.index('void listFiles('):s.index('SpeakerOutput audioOut;')]
gallery=s[s.index('void beginGalleryDelete()'):s.index('#include "BackgroundJobs.h"')]
source=r'''
#include "GalleryActions.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
PhotoJobs photoJobs;std::vector<String> files;int fileIndex=0;
bool sdOK=true,galleryListDirty=true,galleryDeleteOpen=false,galleryDeleteFailed=false,gallerySinglePending=false,galleryGrid=true;
bool dirty=false,uiDirty=false;unsigned pendingJobs=0;bool backgroundHeld=false;
String listedDirectory,galleryDeletePath;int gallerySingleIndex=-1,galleryPage=-1,galleryThumbNext=0,galleryThumbEnd=0;uint32_t galleryThumbAt=0;
uint32_t now=0;uint32_t millis(){return now;}int pauses=0;void pauseBackground(){++pauses;}
void message(const String&,bool=false){}void footer(const String&){}
struct Rect{int x,y,w,h;};Rect galleryTile(int i){return {2+i%4*60,21+i/4*49,56,43};}
namespace fonts{constexpr int Font0=0;}
constexpr int TFT_BLACK=0,CameraGuiBackground=1,CameraGuiText=2,CameraGuiPanel=3,CameraGuiGreen=4,CameraGuiMuted=5,CameraGuiAmber=6;
struct Canvas{void fillScreen(int){}void fillRect(int,int,int,int,int){}void setFont(const int*){}void setTextSize(int){}void setTextColor(int,int){}void setCursor(int,int){}void print(const String&){}template<class... A>void printf(const char*,A... a){}void drawRect(int,int,int,int,int){}}screen;
int decodes=0;bool drawPhotoFile(const String&,Rect,bool* waiting=nullptr){++decodes;if(waiting)*waiting=false;return true;}
enum class Page{Gallery,Home};Page page=Page::Gallery;
'''+listing+gallery+r'''
int main(){
 disk["/DCIM/IMG_1_ORIG.jpg"]=std::make_shared<Node>();listFiles("/DCIM",".jpg");int opens=sdOpens;
 listFiles("/DCIM",".jpg");assert(sdOpens==opens);galleryListDirty=true;listFiles("/DCIM",".jpg");assert(sdOpens>opens);
 beginGalleryDelete();assert(galleryDeleteOpen&&pauses==1&&SD.exists("/DCIM/IMG_1_ORIG.jpg"));
 cancelGalleryDelete();assert(!galleryDeleteOpen&&SD.exists("/DCIM/IMG_1_ORIG.jpg"));
 beginGalleryDelete();confirmGalleryDelete();assert(!galleryDeleteOpen&&disk.empty()&&files.empty());
 disk["/DCIM/failure.jpg"]=std::make_shared<Node>();galleryListDirty=true;listFiles("/DCIM",".jpg");
 failRemove="/DCIM/failure.jpg";beginGalleryDelete();confirmGalleryDelete();assert(galleryDeleteOpen&&galleryDeleteFailed&&backgroundHeld);
 failRemove="";confirmGalleryDelete();assert(!galleryDeleteOpen&&disk.empty());
 files={"/DCIM/one_ORIG.jpg","/DCIM/two_ORIG.jpg"};fileIndex=0;galleryGrid=false;
 drawGallery();drawGallery();assert(decodes==1);fileIndex=1;drawGallery();assert(decodes==2);
 galleryGrid=true;drawGallery();assert(decodes==2);galleryTick();assert(decodes==2);
 now=200;galleryTick();assert(decodes==3);galleryDeleteOpen=true;galleryTick();assert(decodes==3);
 puts("PASS: no delete before confirmation, cancel preserves files, cached lists/single views, deferred thumbnail and prompt guards");
}
'''
# Arduino String numeric construction is only needed by gallery footer text.
source=source.replace('String(files.size())','std::to_string(files.size())')
cpp=c/'test.cpp';cpp.write_text(source,encoding='utf8');exe=c/'test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(cpp),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
