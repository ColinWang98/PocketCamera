"""Exercise actual hotspot toggling with tracked preview-buffer ownership."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text()
code=s[s.index('void toggleServer() {'):s.index('void printFileNetworkStatus()')]
source=r'''#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
using String=std::string;
constexpr size_t JpegCapacity=96*1024,BackgroundScratchBytes=40960;
size_t jpegCapacity=JpegCapacity;
uint8_t* jpegBuffer=(uint8_t*)malloc(JpegCapacity);uint8_t* previewLut=jpegBuffer+80000;
int previewLutStyle=18;bool previewLutPending=true,previewLocalFrame=true;
bool fileServer=false,sdOK=true,apWorks=true,allocationFails=false,paused=false,cancelled=false;
int frees=0,allocations=0;String serverPass,lastMessage;
struct {String value;unsigned writes=0;bool fail=false;String getString(const char*,const char*){return value;}size_t putString(const char*,const String& s){++writes;if(fail)return 0;value=s;return s.length();}}prefs;
void* allocate(size_t n){assert(n==BackgroundScratchBytes);++allocations;return allocationFails?nullptr:std::malloc(n);}
void release(void* p){assert(paused&&cancelled&&p==jpegBuffer);++frees;std::free(p);}
bool resizeJpegBuffer(size_t n){jpegBuffer=static_cast<uint8_t*>(allocate(n));if(jpegBuffer)jpegCapacity=n;return jpegBuffer!=nullptr;}
#define malloc allocate
#define free release
constexpr int WIFI_OFF=0,WIFI_AP=2;
struct{int state=0;void disconnect(){}void mode(int m){state=m;}void softAPdisconnect(bool){}bool softAP(const char*,const char*){return apWorks;}}WiFi;
struct{void cancel(){cancelled=true;}}camera;
void pauseBackground(){paused=true;}
void stopAudio(){}unsigned long esp_random(){return 100;}
void message(const char* m,bool=false){lastMessage=m;}
struct{void println(const char*){}template<class...T>void printf(const char*,T...){} }Serial;
struct{bool active=false;void begin(){assert(!jpegBuffer&&!previewLut&&previewLutStyle==-1&&!previewLutPending&&!previewLocalFrame);active=true;}void stop(){active=false;}bool listening(){return active;}}server;
'''+code+r'''
int main(){
 for(int i=0;i<10;++i){paused=cancelled=false;toggleServer();assert(fileServer&&!jpegBuffer&&server.active);toggleServer();assert(!fileServer&&jpegBuffer&&!server.active&&WiFi.state==WIFI_OFF);}
 assert(frees==10&&allocations==10);
 assert(prefs.writes==1&&prefs.value==serverPass&&serverPass.length()==12);
 String remembered=serverPass;serverPass.clear();toggleServer();assert(serverPass==remembered&&prefs.writes==1);toggleServer();
 unsigned before=frees;
 apWorks=false;auto saved=jpegBuffer;toggleServer();assert(!fileServer&&jpegBuffer==saved&&frees==before);
 apWorks=true;toggleServer();allocationFails=true;toggleServer();assert(!fileServer&&!jpegBuffer&&lastMessage=="Preview memory unavailable");
 allocationFails=false;toggleServer();toggleServer();assert(jpegBuffer);
 prefs.value="";prefs.fail=true;saved=jpegBuffer;toggleServer();assert(!fileServer&&jpegBuffer==saved&&lastMessage=="Cannot save Wi-Fi password");
 puts("PASS: hotspot reclaims 96KiB, cancels camera before free, clears LUT alias, restores 40KiB scratch on close; AP/allocation failures and 10 cycles");
}
'''
p=r/'.cache/files_memory_test.cpp';p.write_text(source,encoding='utf8');env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17',str(p),'-o',str(p.with_suffix('.exe'))],env=env,check=True)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
