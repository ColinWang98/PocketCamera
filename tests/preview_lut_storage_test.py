from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
assert 'previewLutStorage(jpegBuffer,JpegCapacity)' in s,'Local preview still requires a separate heap allocation'
a=s.index('            if(!savePhoto && !previewLutPending && previewLut && expected>JpegCapacity-PreviewLutBytes)')
block=s[a:s.index('            if(previewLutPending &&',a)]
source='''#include "local_preview.h"
#include <cassert>
#include <vector>
using namespace pocket;
constexpr size_t JpegCapacity=96*1024;
std::vector<uint8_t> memory(JpegCapacity,0);uint8_t* jpegBuffer=memory.data();
uint8_t* previewLut=previewLutStorage(jpegBuffer,JpegCapacity);
bool savePhoto=false,previewLutPending=false,previewLocalFrame=false,localPreviewDisabled=false;
int previewLutStyle=18,aborts=0;size_t expected=0;
void abortImage(const char*){++aborts;}
void accept(){while(true){'''+block+'''break;}}
int main(){
 assert(previewLut==jpegBuffer+83565);assert(!previewLutStorage(nullptr,JpegCapacity));
 assert(!previewLutStorage(jpegBuffer,PreviewLutBytes*2-1));
 std::fill(previewLut,previewLut+PreviewLutBytes,0x5a);
 expected=74597;previewLocalFrame=true;accept();assert(!aborts&&previewLutStyle==18);
 std::fill(jpegBuffer,jpegBuffer+expected,0xcc);
 for(size_t i=0;i<PreviewLutBytes;i++)assert(previewLut[i]==0x5a);
 expected=JpegCapacity-PreviewLutBytes;accept();assert(!aborts&&previewLutStyle==18);
 expected=JpegCapacity-PreviewLutBytes+1;accept();assert(aborts==1&&localPreviewDisabled&&previewLutStyle==-1);
 previewLocalFrame=false;previewLutStyle=18;accept();assert(aborts==1&&previewLutStyle==-1);
 savePhoto=true;previewLutStyle=18;expected=5*1024*1024;accept();assert(aborts==1&&previewLutStyle==18);
}
'''
p=r/'.cache/preview_lut_storage_test.cpp';p.write_text(source,encoding='utf8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(r/'shared'),str(p),'-o',str(p.with_suffix('.exe'))],env=env,check=True)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
assert 'free(previewLut)' not in s
print('PASS: LUT reuses bounded JPEG tail without heap allocation; oversized preview invalidates cache before overwrite; saved photos unaffected')
