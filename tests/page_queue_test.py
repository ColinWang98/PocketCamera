"""Execute production page transitions; a gallery trip must not cancel/reupload."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
code=s[s.index('void enterPage() {'):s.index('void keyTick()')]
src=r/'.cache/page-queue.cpp';src.write_text(r'''
#include <cassert>
#include <cstdio>
#include <string>
enum class Page {Home,Photo,Video,Gallery,Music,Recorder,Network,Files,Settings};Page page=Page::Home;
int selected=2,pauses=0,aborts=0;bool backgroundActive=true,requestPending=true;
bool fileServer=false,dirty=false,galleryGrid=true,galleryDeleteOpen=false,captureSettingsOpen=false,photoReview=false,shotQueued=false,savePhoto=true;
bool videoOn=false,videoWarming=false,stopVideoRequested=false,passwordEntry=false,scanPending=false,scanStarting=false,homeNeedsFullDraw=false,playRecordingAfterScan=false;
int galleryPage=0,gallerySingleIndex=0,fileIndex=0;
std::string listedDirectory;
struct {bool open=false;operator bool(){return open;}void close(){open=false;}}listDirectory;
struct {void cancel(){}}galleryReader;
struct {bool active(){return false;}void cancel(){}}selfTimer;
struct {void fillScreen(int){}}screen;
struct {void setAutoReconnect(bool){}}WiFi;
constexpr int TFT_BLACK=0;
constexpr size_t JpegCapacity=98304,BackgroundScratchBytes=40960;
size_t capacity=BackgroundScratchBytes;bool memoryFails=false;
bool resizeJpegBuffer(size_t n){if(memoryFails)return false;capacity=n;return true;}
void pauseBackground(){if(backgroundActive){++pauses;backgroundActive=requestPending=false;savePhoto=false;}}
void abortImage(const char*){++aborts;requestPending=false;}
void message(const char*,bool=false){}void toggleServer(){fileServer=!fileServer;}void stopAudio(){}void stopPhotoSound(){}
void listFiles(const char*,const char*){}void scheduleNetworkScan(){}void startCameraNetwork(){}void leaveCameraNetwork(){}
void cancelGalleryDelete(){}void closeCaptureSettings(){}void finishRecording(){}
bool onCameraPage(){return page==Page::Photo||page==Page::Video;}
'''+code+r'''
int main(){
 enterPage();assert(page==Page::Gallery&&backgroundActive&&requestPending&&!pauses&&!aborts);
 galleryGrid=false;goHome();assert(page==Page::Gallery&&galleryGrid&&backgroundActive&&!pauses);
 goHome();assert(page==Page::Home&&backgroundActive&&requestPending&&!pauses&&!aborts);
 for(int i:{0,1,3,4,5,6,7}){selected=i;backgroundActive=requestPending=savePhoto=true;int before=pauses;enterPage();assert(pauses==before+1&&!backgroundActive);page=Page::Home;}
 selected=0;memoryFails=true;enterPage();assert(page==Page::Home);memoryFails=false;enterPage();assert(page==Page::Photo&&capacity==JpegCapacity);goHome();assert(page==Page::Home&&capacity==BackgroundScratchBytes);
 puts("PASS: Home/grid/single preserve running FX; camera/video/audio/network/files/settings cancel without gallery reupload");
}
''',encoding='utf8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host');exe=src.with_suffix('.exe')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17',str(src),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
