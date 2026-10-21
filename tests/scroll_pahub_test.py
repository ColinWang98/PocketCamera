from pathlib import Path
import subprocess,os
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text();block=s[s.index('bool readScroll('):s.index('void closeCaptureSettings(')]
fixture=r'''
#include <cstdint>
#include <cassert>
#include <cstdio>
uint32_t millis(){return 0;}
struct {template<class... T> void printf(const char*,T...) {}} Serial;
struct Bus {
 bool hub=true,selected=false,failWrite=false,stopped=false;int reads=0;
 bool scanID(uint8_t a,unsigned){assert(a==0x70);return hub;}
 bool start(uint8_t a,bool read,unsigned){assert(a==0x70&&!read);return true;}
 bool write(uint8_t value){assert(value==8);selected=!failWrite;return !failWrite;}
 bool stop(){stopped=true;return true;}
 bool readRegister(uint8_t a,uint8_t reg,uint8_t*p,uint8_t n,unsigned){++reads;assert(a==0x40);if(hub&&!selected)return false;for(int i=0;i<n;i++)p[i]=reg==0x50?1:0;return true;}
 int getPort(){return 0;}int getSDA(){return 2;}int getSCL(){return 1;}
};
struct {Bus Ex_I2C;} M5Cardputer;
'''+block+r'''
int main(){uint8_t b[2];assert(readScroll(0x50,b,2));assert(M5Cardputer.Ex_I2C.selected&&M5Cardputer.Ex_I2C.stopped);assert(readScroll(0x20,b,1));M5Cardputer.Ex_I2C={};M5Cardputer.Ex_I2C.hub=false;assert(readScroll(0x50,b,2));M5Cardputer.Ex_I2C={};M5Cardputer.Ex_I2C.failWrite=true;assert(!readScroll(0x50,b,2));assert(M5Cardputer.Ex_I2C.stopped&&M5Cardputer.Ex_I2C.reads==0);puts("PASS: PaHub channel 3, direct Scroll, and failed selection");}
'''
p=r/'.cache/scroll_pahub_test.cpp';p.write_text(fixture);env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17',str(p),'-o',str(p.with_suffix('.exe'))],check=True,env=env);subprocess.run([str(p.with_suffix('.exe'))],check=True)
