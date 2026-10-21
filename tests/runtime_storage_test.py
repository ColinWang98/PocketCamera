from pathlib import Path
import os, subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
start=s.index('    if(sdOK',s.index('void runtimeTick()'))
block=s[start:s.index('    if(now-systemUiAt',start)]
source='''#include <cstdint>
#include <cassert>
enum class Page {Home,Photo,Gallery,Settings};Page page=Page::Gallery;
bool sdOK=true,busy=false,storageSampled=false,storageValid=false;
uint32_t now=60000,storageAt=0;uint64_t storageFree=0;char storageLabel[12];
struct {int scans=0;uint64_t totalBytes(){return 1024;}uint64_t usedBytes(){++scans;return 128;}}SD;
void formatFreeSpace(char*,unsigned,bool,uint64_t){}
void tick(){'''+block+'''}
int main(){
 tick();assert(SD.scans==0);
 page=Page::Photo;tick();assert(SD.scans==0);
 page=Page::Home;tick();assert(SD.scans==1);
 now+=61000;tick();assert(SD.scans==1);
 page=Page::Settings;tick();assert(SD.scans==2);
 busy=true;now+=61000;tick();assert(SD.scans==2);
}
'''
p=r/'.cache/runtime_storage_test.cpp';p.write_text(source,encoding='utf8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++11',str(p),'-o',str(p.with_suffix('.exe'))],check=True,env=env)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
print('PASS: FAT space scans never run during gallery or preview; Home samples once; Settings refreshes when idle')
