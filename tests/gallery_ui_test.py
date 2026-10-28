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
gallery=s[s.index('bool galleryChecked('):s.index('void maintenanceTick()')]
maintenance=s[s.index('void maintenanceTick()'):s.index('#include "BackgroundJobs.h"')]
source=r'''
#include "DeleteBatch.h"
#include "OriginalCleanup.h"
#include "photo_ui.h"
#include "photo_crop.h"
#include <cassert>
#include <cstdio>
#include <type_traits>
using namespace pocket;
template<class T,typename std::enable_if<std::is_integral<T>::value,int>::type =0>String operator+(const String& s,T n){return std::string(s)+std::to_string(n);}
PhotoJobs photoJobs;DeleteBatch deleteBatch;OriginalCleanup originalCleanup;
std::vector<String> files,gallerySelected;int fileIndex=0;bool galleryManaged[200]{};
String galleryId(int i){return galleryManaged[i]?photoStem(files[i]):files[i];}
bool sdOK=true,galleryListDirty=true,galleryDeleteOpen=false,galleryDeleteFailed=false,gallerySinglePending=false,galleryGrid=true,galleryMulti=false;
bool dirty=false,uiDirty=false,footerOnlyFlush=false,photoOnlyFlush=false,playRecordingAfterScan=false,recordOn=false;
String listedDirectory,galleryDeletePath,listExtension;File listDirectory;
int gallerySingleIndex=-1,galleryPage=-1,galleryThumbNext=0,galleryThumbEnd=0;uint32_t galleryThumbAt=0;
uint32_t now=0;uint32_t millis(){return now;}
void message(const String&,bool=false){}void footer(const String&){}void playFile(const String&){}
bool musicList=false;
namespace fonts{constexpr int Font0=0;}
constexpr int TFT_BLACK=0;
struct Canvas{void fillScreen(int){}void fillRect(int,int,int,int,int){}void setFont(const int*){}void setTextSize(int){}void setTextColor(int,int){}void setCursor(int,int){}void print(const String&){}template<class... A>void printf(const char*,A... a){}void drawRect(int,int,int,int,int){}}screen;
int decodes=0;
struct Reader{bool running=false;void cancel(){running=false;}bool active(){return running;}bool step(){running=false;return true;}bool begin(const String&,PhotoRect,Crop,bool,uint32_t,uint8_t*){++decodes;running=true;return true;}}galleryReader;
uint8_t jpegBuffer[96*1024];constexpr size_t SdWriteBufferBytes=8192;
enum class Page{Gallery,Home,Recorder,Music,Photo};Page page=Page::Gallery;
void stopSelectedBackground(const std::vector<String>&){}
void galleryReplace(const String&,const String&);
'''+listing+gallery+r'''
bool photoReview=false,requestPending=false,savePhoto=false,queueRetry=false,backgroundActive=false,backgroundHeld=false;
unsigned pendingJobs=0;constexpr size_t MaintenanceScratchOffset=32768;
uint32_t microNow=0;uint32_t micros(){return microNow+=500;}
struct {template<class... A>void printf(const char*,A...){}}Serial;
'''+maintenance+r'''
void scan(){unsigned n=0;while(listDirectory){listStep();assert(++n<1000);}}
int main(){
 disk["/DCIM/a.jpg"]=std::make_shared<Node>();disk["/DCIM/b.jpg"]=std::make_shared<Node>();
 listFiles("/DCIM",".jpg");page=Page::Home;maintenanceTick();assert(files.empty()&&listDirectory);
 page=Page::Gallery;maintenanceTick();assert(!files.empty());disk.clear();files.clear();listedDirectory="";listDirectory.close();page=Page::Gallery;

 for(int i=0;i<19;++i){char path[64];snprintf(path,sizeof(path),"/DCIM/import_%02d.jpg",i);disk[path]=std::make_shared<Node>();}
 listFiles("/DCIM",".jpg");assert(files.empty());listStep();assert(files.size()==1);scan();assert(files.size()==19);
 int opens=sdOpens;fileIndex=10;listFiles("/DCIM",".jpg");assert(sdOpens==opens&&fileIndex==10);
 galleryMulti=true;galleryToggle();fileIndex=0;gallerySelectPage();assert(gallerySelected.size()==9);
 gallerySelectPage();assert(gallerySelected.size()==1);fileIndex=18;galleryToggle();assert(gallerySelected.size()==2);
 beginGalleryDelete();assert(galleryDeleteOpen&&!deleteBatch.held());cancelGalleryDelete();assert(disk.size()==19);
 beginGalleryDelete();confirmGalleryDelete();assert(deleteBatch.held()&&SD.exists("/DCIM/import_10.jpg")&&SD.exists("/DCIM/import_18.jpg"));
 while(deleteBatch.busy())deleteBatch.step(photoJobs);assert(deleteBatch.completed==2&&disk.size()==17);
 // ORIG->FX completion preserves selection and position, including a racing directory scan.
 files.clear();gallerySelected.clear();listedDirectory="/DCIM";fileIndex=0;
 PhotoJob j;j.sourceBytes=100;String base="/DCIM/IMG_000100";assert(photoJobs.store(base,j));
 disk[base+"_ORIG.jpg"]=std::make_shared<Node>();files.push_back(base+"_ORIG.jpg");galleryManaged[0]=true;galleryToggle();
 galleryReplace(base,base+"_FX.jpg");assert(fileIndex==0&&files.size()==1&&galleryChecked(files[0]));
 galleryGrid=false;gallerySingleIndex=-1;drawGallery();drawGallery();assert(decodes==1);
 galleryTick();assert(!galleryReader.active());
 galleryGrid=true;galleryPage=-1;drawGallery();now=200;galleryTick();assert(decodes==2);
 footerOnlyFlush=true;photoOnlyFlush=true;now=400;galleryTick();assert(!footerOnlyFlush&&!photoOnlyFlush);
 puts("PASS: segmented scan, cursor cache, page/cross-page selection, confirm/cancel, stable FX identity, resumable draw and flush flags");
}
'''
cpp=c/'test.cpp';cpp.write_text(source,encoding='utf8');exe=c/'test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(cpp),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
