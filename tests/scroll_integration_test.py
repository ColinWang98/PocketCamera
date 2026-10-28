"""Exercise the real ADV input handler, including hold, locking and gallery actions."""
from pathlib import Path
import os, subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text()
block=s[s.index('void scrollTick()'):s.index('bool allowedPath(')]
actions=(r/'firmware/adv/GalleryActions.h').read_text()
pagination=actions[actions.index('inline int galleryPageIndex('):actions.index('inline bool deleteGalleryPhoto(')]
fixture=r'''
#include "scroll_control.h"
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace pocket;
struct {template<class... T> void printf(const char*,T...) {}} Serial;
enum class Page {Photo,Music,Home,Gallery,Network};Page page=Page::Photo;
struct OriginalCleanup {enum{Idle};int state=Idle;}originalCleanup;
bool galleryMulti=false;int toggles=0;void galleryToggle(){++toggles;}
bool captureSettingsOpen=false;void captureSettingsClick(){}
ScrollControl scrollControl;int zoom=0,volume=100,galleryPage=0,moves=0,entered=0,fileIndex=0;
bool photoReview=false,savePhoto=false,shotQueued=false,dirty=false,paused=false,galleryGrid=true,decoder=false,galleryDeleteOpen=false;
std::vector<int> files{1,2};
struct Timer {bool locked=false;bool active(){return locked;}}selfTimer;
struct Idle {void activity(uint32_t){}}idleDimmer;
struct Card {struct Speaker {void setVolume(int){}}Speaker;}M5Cardputer;
uint32_t tick=0;uint32_t millis(){return tick;}
int rotation=0;bool buttonDown=false;
bool readScroll(uint8_t reg,uint8_t*p,uint8_t){if(reg==0x50){p[0]=rotation;p[1]=uint16_t(rotation)>>8;rotation=0;}else *p=buttonDown?0:1;return true;}
void musicVolume(int d){volume=std::max(0,std::min(255,volume+d*8));dirty=true;}
void musicToggle(){paused=!paused;dirty=true;}
void move(int d){moves+=d;}void enterPage(){++entered;}
'''+pagination+block+r'''
void event(int rotationValue=0,bool down=false){tick+=31;rotation=rotationValue;buttonDown=down;scrollTick();}
int main(){
 event(1);assert(zoom==1);
 event(0,true);assert(scrollControl.exposureMode);
 event(0,true);assert(scrollControl.exposureMode); // Holding does not toggle repeatedly.
 event(0,false);event(1);assert(scrollControl.exposure==1&&zoom==1);
 savePhoto=true;event(1,true);assert(scrollControl.exposure==1&&scrollControl.exposureMode);
 event();savePhoto=false;shotQueued=true;event(-1,true);assert(scrollControl.exposure==1&&scrollControl.exposureMode);
 event();shotQueued=false;photoReview=true;event(-1,true);assert(scrollControl.exposure==1&&scrollControl.exposureMode);
 event();photoReview=false;selfTimer.locked=true;event(-1,true);assert(scrollControl.exposure==1&&scrollControl.exposureMode);
 event();selfTimer.locked=false;event(0,true);assert(!scrollControl.exposureMode);
 event();page=Page::Home;event(1);event(0,true);assert(moves==1&&entered==1);
 event();page=Page::Gallery;event(0,true);assert(!galleryGrid&&galleryPage==-1);
 event();files.resize(19);galleryGrid=true;fileIndex=7;event(1);assert(fileIndex==15);
 event(1);assert(fileIndex==18);event(1);assert(fileIndex==2);event(-1);assert(fileIndex==18);
 galleryMulti=true;event();event(0,true);assert(toggles==1&&galleryGrid);event();galleryMulti=false;
 galleryDeleteOpen=true;event(-1,true);assert(fileIndex==18&&galleryGrid);
 event();galleryDeleteOpen=false;galleryGrid=false;int oldMoves=moves;event(-1);assert(moves==oldMoves-1);
 puts("PASS: actual scroll handler holds, photo locks, home selection, gallery page turns, individual view and deletion prompt lock");
}
'''
src=r/'.cache/scroll_integration_test.cpp';src.write_text(fixture)
exe=src.with_suffix('.exe');env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
