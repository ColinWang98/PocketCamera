#include "runtime_status.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace pocket;
int main() {
 IdleDimmer dim;dim.activity(100);
 assert(dim.tick(30099,false)==120);assert(dim.tick(30100,false)==25);
 dim.activity(30101);assert(dim.tick(30101,false)==120);
 assert(dim.tick(80000,true)==120);assert(dim.tick(109999,false)==120);assert(dim.tick(110000,false)==25);
 dim.activity(0xfffffff0u);assert(dim.tick(uint32_t(0xfffffff0u+30000),false)==25);
 PreviewRate rate;rate.reset(100);
 assert(rate.fpsTenths(100)==0&&!rate.hasFrame());
 for(unsigned n=1;n<=5;++n)rate.frame(100+n*200);
 assert(rate.tick(1100)&&rate.fpsTenths(1100)==50);
 assert(!rate.stale(3099)&&rate.stale(3100)&&rate.fpsTenths(3100)==0);
 rate.reset(0xfffffff0u);rate.frame(uint32_t(0xfffffff0u+200));
 assert(rate.tick(uint32_t(0xfffffff0u+1000))&&rate.fpsTenths(uint32_t(0xfffffff0u+1000))==10);
 char label[12];formatFreeSpace(label,sizeof(label),false,0);assert(!std::strcmp(label,"SD --"));
 formatFreeSpace(label,sizeof(label),true,0);assert(!std::strcmp(label,"SD 0M"));
 formatFreeSpace(label,sizeof(label),true,15ull*1024*1024*1024+512ull*1024*1024);assert(!std::strcmp(label,"SD 15.5G"));
 puts("PASS: idle brightness/activity/busy/wrap, measured FPS/stale/wrap and storage formatting");
}
