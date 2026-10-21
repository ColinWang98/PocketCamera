"""Exercise actual FileWebServer writes against stalled and short-write sockets."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text()
a=s.index('class FileWebServer :');b=s.index('} server;',a)+len('} server;')
source=r'''#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <string>
using String=std::string;
uint32_t tick=0;uint32_t millis(){return tick;}void delay(unsigned n){tick+=n;}
struct{unsigned getFreeHeap(){return 40000;}}ESP;
struct{template<class...T>void printf(const char*,T...){} }Serial;
int behavior=0,calls=0;constexpr int MSG_DONTWAIT=1;std::string wire;
int send(int,const void* p,size_t n,int flags){assert(flags==MSG_DONTWAIT);++calls;if(behavior==0){errno=EAGAIN;return -1;}if(behavior==2){errno=ECONNRESET;return -1;}if(behavior==3){tick+=1000;return 1;}n=std::min(n,size_t(7));wire.append((const char*)p,n);return int(n);}
struct Client{bool live=true;bool connected(){return live;}int fd(){return 4;}void stop(){live=false;}};
constexpr int HC_NONE=0;
class WebServer{protected:bool _server=true,_chunked=false;int _currentStatus=0;Client _currentClient;
 virtual size_t _currentClientWrite(const char*,size_t n){return n;}
 void _streamFileCore(size_t,const char*,String,int){}
 public:WebServer(int){}virtual void handleClient(){}bool live(){return _currentClient.live;}void reset(){_currentClient.live=true;}
 void chunked(bool enabled){_chunked=enabled;}
 size_t testWrite(const char* p,size_t n){return _currentClientWrite(p,n);}
 template<class T>size_t streamFile(T& file,String){uint8_t b[1360];size_t sent=0;while(file.available()){int n=file.read(b,sizeof(b));if(n<=0)break;sent+=_currentClientWrite((char*)b,n);}return sent;}
};
struct File{int reads=0;size_t left=2500;size_t size(){return left;}const char* name(){return "a.jpg";}int available(){return left;}int read(uint8_t* b,size_t n){++reads;if(behavior==4)return 0;n=std::min(n,left);memset(b,0,n);left-=n;return n;}};
'''+s[a:b]+r'''
int main(){
 char bytes[200]{};server.noteRequest("gallery");
 assert(server.testWrite(bytes,sizeof(bytes))==0&&!server.live()&&tick<=1600);
 behavior=1;server.reset();server.noteRequest("gallery");assert(server.testWrite(bytes,sizeof(bytes))==sizeof(bytes)&&server.live());
 behavior=2;server.reset();server.noteRequest("gallery");assert(server.testWrite(bytes,sizeof(bytes))==0&&!server.live());
 behavior=3;server.reset();server.noteRequest("gallery");assert(server.testWrite(bytes,sizeof(bytes))<sizeof(bytes)&&!server.live());
 behavior=1;server.reset();server.noteRequest("view");File file;assert(server.streamFile(file,"image/jpeg")==2500&&file.reads==3);
 behavior=0;server.reset();server.noteRequest("view");File stalled;assert(server.streamFile(stalled,"image/jpeg")==0&&stalled.reads==1&&!server.live());
 behavior=4;server.reset();server.noteRequest("view");File bad;assert(server.streamFile(bad,"image/jpeg")==0&&bad.reads==1&&!server.live());
 behavior=1;server.reset();server.noteRequest("gallery");wire.clear();server.chunked(true);server.sendContent("abc");server.sendContent("");assert(wire=="3\r\nabc\r\n0\r\n\r\n");
 behavior=0;server.reset();server.noteRequest("gallery");wire.clear();server.chunked(true);server.sendContent("abc");assert(wire.empty()&&!server.live());
 puts("PASS: actual HTTP sender bounds stalled/slow sockets, preserves short writes, stops SD reads after failure");
}
'''
p=r/'.cache/file_server_write_test.cpp';p.write_text(source,encoding='utf8');env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17',str(p),'-o',str(p.with_suffix('.exe'))],env=env,check=True)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
