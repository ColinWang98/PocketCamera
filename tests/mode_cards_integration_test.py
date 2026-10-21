from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
block=s[s.index('int modeCardValue()'):s.index('void drawCaptureSettings()')]
opening=s[s.index("            if(c=='s' || c=='q')"):s.index("            if(c=='g')")]
source='''#include "mode_cards.h"
#include "capture_settings.h"
#include "scroll_control.h"
#include <cassert>
using namespace pocket;
int profile=18,compositionMask=2,captureSettingsRow=0,closed=0;
bool modeCardsOpen=true,captureSettingsEdit=false,dirty=false;
bool requestPending=true,cameraUiError=false,captureSettingsOpen=false,hasPreview=true,canvasFrameValid=false;
void abortImage(const char*){requestPending=false;cameraUiError=true;}
ModeCards modeCards;CaptureSettings captureSettings;ScrollControl scrollControl;
void closeCaptureSettings(){++closed;modeCards.cancel();}
'''+block+'void openMode(char c){'+opening+'}\n'+'''
int main(){
 openMode('q');assert(captureSettingsOpen&&modeCardsOpen&&!requestPending&&!cameraUiError&&!hasPreview&&canvasFrameValid);
 captureSettingsClick();assert(modeCards.editing&&modeCards.value==18&&!closed);
 modeCards.turn(1);assert(profile==18);modeCards.cancel();assert(profile==18);
 captureSettingsClick();modeCards.turn(1);captureSettingsClick();assert(profile==19&&closed==1);
 modeCards.category=1;captureSettingsClick();modeCards.turn(1);captureSettingsClick();
 assert(captureSettings.photoQuality()==2&&captureSettings.previewQuality()==2);
 modeCards.category=2;captureSettingsClick();modeCards.turn(1);captureSettingsClick();assert(scrollControl.exposure==1);
 modeCards.category=3;captureSettingsClick();modeCards.turn(1);captureSettingsClick();assert(captureSettings.wb()==1&&captureSettings.photoQuality()==2);
 modeCards.category=4;captureSettingsClick();modeCards.turn(1);captureSettingsClick();assert(compositionMask==3);
}
'''
p=r/'.cache/mode_cards_integration_test.cpp';p.write_text(source,encoding='utf8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(r/'shared'),str(p),'-o',str(p.with_suffix('.exe'))],env=env,check=True)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
print('PASS: actual mode handlers apply only on confirmation; cancel preserves settings; preview quality stays independent')
