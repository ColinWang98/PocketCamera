"""Run the production USB command handler against in-memory SD and serial devices."""
from pathlib import Path
import os, subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text(encoding='utf-8')
assert 'void usbFileCommand(' in s, 'USB file reader is missing'
code=s[s.index('void usbFileCommand('):s.index('void enterPage() {')]
allowed=s[s.index('bool allowedPath('):s.index('bool allowedPhotoPath(')]
base=(r/'tests/media_gallery_test.py').read_text(encoding='utf-8').split("fixture=r'''",1)[1].split('constexpr size_t CONTENT_LENGTH_UNKNOWN',1)[0]
base=base.replace('#include <algorithm>','#include <algorithm>\n#include <cstring>\n#include <cstdlib>\n#include <cstdarg>\n#include "camera_core.h"\nusing namespace pocket;')
base=base.replace('bool directory=false;','bool directory=false;std::string data;')
base=base.replace('Node{path,true,{}}','Node{path,true,"",{}}').replace('Node{path,directory,{}}','Node{path,directory,"",{}}')
base=base.replace('void close(){node.reset();}', '''size_t size(){return node->data.size();}
 bool seek(size_t offset){next=offset;return offset<=size();}
 size_t read(uint8_t* p,size_t n){n=std::min(n,size()-next);memcpy(p,node->data.data()+next,n);next+=n;return n;}
 void close(){node.reset();}''')
fixture=base+r'''
#include "capture_settings.h"
constexpr unsigned JpegCapacity=96*1024,MALLOC_CAP_8BIT=1;
size_t jpegCapacity=JpegCapacity;
uint8_t jpegMemory[1]{};uint8_t* jpegBuffer=jpegMemory;CaptureSettings captureSettings;
struct {unsigned getFreeHeap(){return 64000;}}ESP;
unsigned heap_caps_get_largest_free_block(unsigned caps){assert(caps==MALLOC_CAP_8BIT);return 32000;}
struct {struct {unsigned scans=0;bool scanID(unsigned address,unsigned speed){assert(speed==100000);++scans;return address==0x70;}}Ex_I2C;}M5Cardputer;
struct SerialClass {
 std::string out,input;size_t at=0;
 int available(){return input.size()-at;}int read(){return (unsigned char)input[at++];}
 void println(const char* s){out+=s;out+='\n';}
 void printf(const char* f,...){char b[512];va_list a;va_start(a,f);vsnprintf(b,sizeof(b),f,a);va_end(a);out+=b;}
 size_t write(const uint8_t* b,size_t n){out.append((const char*)b,n);return n;}
} Serial;
void printFileNetworkStatus(){Serial.println("[files-net] diagnostic");}
enum class Page{Home,Files};Page page=Page::Files;int selected=0;unsigned pendingJobs=0;String status="ready";
bool sdOK=true,fileServer=false,savePhoto=false,videoOn=false,recordOn=false;
struct Idle{void activity(unsigned){}}idleDimmer;unsigned millis(){return 0;}
'''+allowed+code+r'''
void command(const std::string& s){Serial.out.clear();Serial.input=s+"\n";Serial.at=0;while(Serial.available())usbFilesTick();}
int main(){
 SD.directory("/DCIM");SD.add("/DCIM","/DCIM/a.jpg");SD.files["/DCIM/a.jpg"]->data=std::string(1200,'X');
 SD.add("/DCIM","/DCIM/a.json");SD.files["/DCIM/a.json"]->data="{}";
 SD.add("/DCIM","/DCIM/a.jpg.part");
 command("PCFS L /DCIM");assert(Serial.out.find("PCFS FILE 1200 /DCIM/a.jpg\n")!=std::string::npos&&Serial.out.find(".part")==std::string::npos&&Serial.out.find("PCFS END")!=std::string::npos);
 command("PCFS R 0 /DCIM/a.jpg");assert(Serial.out.find("PCFS DATA 1024 1200 ")==0&&Serial.out.find(std::string(1024,'X'))!=std::string::npos);
 command("PCFS R 1024 /DCIM/a.jpg");assert(Serial.out.find("PCFS DATA 176 1200 ")==0);
 command("PCFS R 1200 /DCIM/a.jpg");assert(Serial.out.find("PCFS DATA 0 1200 ")==0);
 for(auto x:{"PCFS R 1201 /DCIM/a.jpg","PCFS R -1 /DCIM/a.jpg","PCFS R 0 /DCIM/../x","PCFS R 0 /DCIM/a.jpg.part","PCFS R 0 /DCIM/missing.jpg","PCFS R 0 /DCIM/","PCFS L /","PCFS W /DCIM/a.jpg"}){command(x);assert(Serial.out.find("PCFS ERR")==0);}
 page=Page::Home;command("PCFS R 0 /DCIM/a.jpg");assert(Serial.out.find("PCFS ERR FILES")==0);
 page=Page::Files;fileServer=true;command("PCFS L /DCIM");assert(Serial.out.find("PCFS ERR FILES")==0);fileServer=false;
 page=Page::Home;fileServer=true;command("PCNET ?");assert(Serial.out=="[files-net] diagnostic\n");page=Page::Files;fileServer=false;
 command(std::string(220,'x')+"PCFS L /DCIM");assert(Serial.out.empty());
 command("PCFS L /DCIM");assert(Serial.out.find("PCFS FILE")==0);
 command("PCDIAG?");assert(Serial.out.find("capacity=98304")!=std::string::npos&&Serial.out.find("[i2c-found] 70")!=std::string::npos);
 assert(M5Cardputer.Ex_I2C.scans==112&&Serial.out.find("[diag] scan complete")!=std::string::npos);
 assert(SD.files["/DCIM/a.jpg"]->data==std::string(1200,'X'));
 puts("PASS: USB read-only listing, chunk offsets, EOF, blocked paths, Files gate and overlong line recovery");
}
'''
c=r/'.cache';src=c/'usb_files_test.cpp';src.write_text(fixture,encoding='utf-8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(c/'zig-host');exe=c/'usb_files_test.exe'
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
