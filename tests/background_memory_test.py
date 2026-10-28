"""Exercise the production scratch resize with allocation failure and retained data."""
from pathlib import Path
import os
import subprocess

r = Path(__file__).resolve().parents[1]
s = (r/'firmware/adv/main.cpp').read_text(encoding='utf8')
start = s.index('bool resizeJpegBuffer(size_t capacity) {')
code = s[start:s.index('void beginPreviewBuffer()', start)]
bg=(r/'firmware/adv/BackgroundJobs.h').read_text()
bg=bg[bg.index('void backgroundTick() {'):bg.index('    if(fxRecoveryFile) {',bg.index('void backgroundTick() {'))]+'    ++advanced;\n}\n'
fixture = r'''
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdio>
constexpr size_t BackgroundScratchBytes=40960;
uint8_t* jpegBuffer=nullptr;size_t jpegCapacity=0;
uint8_t* previewLut=nullptr;int previewLutStyle=-1;
bool previewLutPending=false,previewLocalFrame=false;
int cancels=0,allocations=0;bool fail=false;
struct {void cancel(){++cancels;}}galleryReader;
void* checkedRealloc(void* p,size_t n){++allocations;return fail?nullptr:std::realloc(p,n);}
enum class Page {Home,Gallery};Page page=Page::Home;
bool fileServer=false,recordOn=false,videoOn=false,videoWarming=false;void* decoder=nullptr;
bool backgroundHeld=false;unsigned pendingJobs=1,finalizeStage=0;int advanced=0,finalized=0;
struct {void close(){}}fxRecoveryFile;
void pauseBackground(){}void finalizeTick(){++finalized;}void message(const char*,bool=false){}
#define realloc checkedRealloc
''' + code + bg + r'''
#undef realloc
int main(){
 assert(resizeJpegBuffer(40960));assert(jpegBuffer&&jpegCapacity==40960);
 memset(jpegBuffer,0x5a,40960);auto p=jpegBuffer;int count=cancels;
 assert(resizeJpegBuffer(40960));assert(jpegBuffer==p&&cancels==count&&allocations==1);
 fail=true;assert(!resizeJpegBuffer(98304));assert(jpegBuffer==p&&jpegCapacity==40960);
 for(int i=0;i<40960;++i)assert(jpegBuffer[i]==0x5a);
 fail=false;assert(resizeJpegBuffer(98304));memset(jpegBuffer,0xa5,98304);
 previewLut=jpegBuffer+83565;previewLutStyle=18;previewLutPending=previewLocalFrame=true;
 assert(resizeJpegBuffer(40960));assert(!previewLut&&previewLutStyle==-1&&!previewLutPending&&!previewLocalFrame);
 for(int i=0;i<40960;++i)assert(jpegBuffer[i]==0xa5);
 for(int i=0;i<30;++i){assert(resizeJpegBuffer(98304));assert(resizeJpegBuffer(40960));}
 free(jpegBuffer);jpegBuffer=nullptr;jpegCapacity=0;backgroundTick();assert(backgroundHeld&&!advanced&&!finalized);finalizeStage=1;backgroundTick();assert(!finalized);puts("PASS: background scratch retains data, releases 56 KiB, preserves allocation on failure, and invalidates borrowed views");
}
'''
src = r/'.cache/background-memory.cpp';src.write_text(fixture,encoding='utf8')
exe = src.with_suffix('.exe');env = os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-O2','-UNDEBUG','-std=c++17',str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
