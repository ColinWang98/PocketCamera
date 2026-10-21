"""Compile production UI allocator with injected 16/8-bit allocation failures."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];s=(root/'firmware/adv/main.cpp').read_text()
a=s.index('void initializeUiBuffer()');block=s[a:s.index('void beginPreviewBuffer()',a)]
fixture=r'''
#include <cassert>
#include <cstdio>
#include <initializer_list>
bool screenReady=false;
struct Canvas{int depth=0,fail=0,calls=0,held=0;void setPsram(bool b){assert(!b);}void setColorDepth(int d){depth=d;held=0;}void* createSprite(int w,int h){assert(w==240&&h==135);++calls;if(fail==3||(fail==1&&depth==16))return nullptr;held=w*h*depth/8;return this;}}screen;
'''+block+r'''
int main(){
 initializeUiBuffer();assert(screenReady&&screen.held==64800&&screen.calls==1);
 screen={};screen.fail=1;initializeUiBuffer();assert(screenReady&&screen.depth==8&&screen.held==32400&&screen.calls==2);
 screen={};screen.fail=3;initializeUiBuffer();assert(!screenReady&&screen.held==0&&screen.calls==2);
 puts("PASS: real UI allocator uses one RGB565 buffer, RGB332 fallback, and safe allocation failure");
}
'''
cache=root/'.cache';cpp=cache/'ui_allocation_test.cpp';cpp.write_text(fixture)
exe=cache/'ui_allocation_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11',str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
