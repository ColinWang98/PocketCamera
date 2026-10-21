"""Execute production settings editing, selection, persistence and screen bounds."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text()
block=s[s.index('void closeCaptureSettings()'):s.index('void move(int delta)')]
move=s[s.index('void move(int delta)'):s.index('    if(page==Page::Home)',s.index('void move(int delta)'))]+'}\n'
fixture=r'''
#include "capture_settings.h"
#include "mode_cards.h"
#include "scroll_control.h"
#include "photo_ui.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace pocket;
CaptureSettings captureSettings;uint16_t savedCaptureSettings=64;
bool captureSettingsOpen=true,captureSettingsEdit=false,hasPreview=true,canvasFrameValid=false,dirty=false;
int captureSettingsRow=0;
ModeCards modeCards;ScrollControl scrollControl;bool modeCardsOpen=false,galleryDeleteOpen=false;
int profile=0,compositionMask=0;const auto& styles=StyleNames;
constexpr int TFT_BLACK=0;
struct Prefs {int writes=0;unsigned value=64;bool fail=false;size_t putUShort(const char*,unsigned n){++writes;if(fail)return 0;value=n;return 2;}}prefs;
int errors=0;void message(const char*,bool){++errors;}
struct Screen {
 void fillScreen(int){}void setTextSize(int){}void setTextColor(int,int){}
 void setCursor(int x,int y){assert(x>=0&&x<240&&y>=0&&y+8<=135);}
 void fillRect(int x,int y,int w,int h,int){assert(x>=0&&y>=0&&x+w<=240&&y+h<=135);}
 void drawRect(int x,int y,int w,int h,int c){fillRect(x,y,w,h,c);}
 void print(const char*){}template<typename... A>void printf(const char*,A...){}
}screen;
'''+block+move+r'''
int main(){
 drawCaptureSettings();move(1);assert(captureSettingsRow==1&&!prefs.writes);
 captureSettingsClick();assert(captureSettingsEdit);move(1);assert(captureSettings.previewQuality()==0);
 captureSettingsClick();assert(!captureSettingsEdit);move(-1);assert(captureSettingsRow==0);
 captureSettingsClick();move(1);assert(captureSettings.wb()==1&&!prefs.writes);drawCaptureSettings();
 closeCaptureSettings();assert(prefs.writes==1&&prefs.value==captureSettings.bits&&!captureSettingsOpen&&!hasPreview&&canvasFrameValid);
 closeCaptureSettings();assert(prefs.writes==1); // No repeated flash writes without changes.
 captureSettingsOpen=true;captureSettingsRow=5;captureSettingsClick();assert(!captureSettingsOpen);
 captureSettings.adjust(3,1);prefs.fail=true;closeCaptureSettings();assert(errors==1&&savedCaptureSettings!=captureSettings.bits);
 puts("PASS: settings editing/selection, bounded drawing, explicit save only, failure and Back");
}
'''
src=r/'.cache/capture_settings_ui_test.cpp';src.write_text(fixture);exe=src.with_suffix('.exe')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
