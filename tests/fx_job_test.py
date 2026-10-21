"""Compile the shared upload contract and reject malformed/unbounded jobs/JPEGs."""
from pathlib import Path
import os, subprocess
r=Path(__file__).resolve().parents[1]
source=r/'.cache/fx_job_test.cpp'
source.write_text(r'''#include "fx_job.h"
#include <cassert>
#include <vector>
using namespace pocket;
int main(){
 FxJobRequest job;
 assert(parseFxJob("7,18,0,2,72,4294967295,2572415",2572415,job));
 assert(job.id==7&&job.style==18&&job.mask==2&&job.size==2572415&&job.crc==0xffffffff);
 for(const char* header:{"", "0,18,0,2,72,1,3", "7,29,0,2,72,1,3", "7,18,4,2,72,1,3", "7,18,0,5,72,1,3", "7,18,0,2,511,1,3", "7,18,0,2,72,4294967296,3", "7,18,0,2,72,1,0", "7,18,0,2,72,1,5242881", "7,18,0,2,72,1,3,4", "7,18,0,2,72,1,-3", "7,18,0,2,72,1,3junk"}) assert(!parseFxJob(header,3,job));
 assert(!parseFxJob("7,18,0,2,72,1,3",4,job));
 assert(parseFxJob("7,18,0,2,72,1,5242880",5242880,job));
 uint16_t w=0,h=0;
 std::vector<uint8_t> jpg={0xff,0xd8,0xff,0xe0,0,2,0xff,0xc0,0,17,8,7,0x98,10,0x20,3,1,0x22,0,2,0x11,1,3,0x11,1,0xff,0xda,0,2,0,0xff,0xd9};
 assert(fxJpegDimensions(jpg.data(),jpg.size(),w,h)&&w==2592&&h==1944);
 jpg[13]=0xff;assert(!fxJpegDimensions(jpg.data(),jpg.size(),w,h));jpg[13]=10;
 jpg[7]=0xc2;assert(!fxJpegDimensions(jpg.data(),jpg.size(),w,h));jpg[7]=0xc0;
 jpg[9]=0xff;assert(!fxJpegDimensions(jpg.data(),jpg.size(),w,h));jpg[9]=17;
 jpg.back()=0;assert(!fxJpegDimensions(jpg.data(),jpg.size(),w,h));
 for(size_t n=0;n<30;++n)assert(!fxJpegDimensions(jpg.data(),n,w,h));
}''')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
exe=source.with_suffix('.exe')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(r/'shared'),str(source),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
print('PASS: upload header bounds, exact length, baseline JPEG dimensions/segments and SOI/EOI validation')
