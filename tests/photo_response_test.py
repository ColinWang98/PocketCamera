"""Actual camera request/response functions: opt-in framing and legacy compatibility."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/camera/main.cpp').read_text()
error=s[s.index('void error('):s.index('// Use nonblocking')]
responses=s[s.index('bool sendPacket(WiFiClient& client,Type type,uint32_t id,const uint8_t* p,size_t n) {'):s.index('void cameraMemoryLog(')]
request=s[s.index('void frameRequest()'):s.index('// Deferred processing holds')]
fixture=r'''
#include "photo_progress.h"
#include "wifi_config.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
using namespace pocket;
std::vector<uint8_t> wire;bool connected=true,responseStream=false,cameraOK=true,failCapture=false;
uint32_t previewCaptureUs=0,previewSendUs=0,previewLogAt=0;
uint32_t tick=0,progressAt=0,progressId=0;PhotoProgress photoProgress;
struct WiFiClient{void setTimeout(int){}void setNoDelay(bool){}void stop(){connected=false;}};
struct Server {bool optin=true;int code=0;size_t length=0;std::map<std::string,std::string> params{{"id","7"},{"type","capture"},{"style","17"},{"zoom","0"},{"high","0"}};
WiFiClient client(){return {};}void send(int n,const char*,const char*){code=n;}void sendHeader(const char*,const char*){}void setContentLength(size_t n){length=n;}
std::string header(const char*){return optin?"1":"";}int args(){return params.size();}bool hasArg(const char*k){return params.count(k);}std::string arg(const char*k){return params[k];}
}server;
struct SerialType{template<class... A>void printf(const char*,A...){}}Serial;
uint32_t millis(){return tick;}uint32_t micros(){return tick*1000;}bool writeAll(WiFiClient&,const uint8_t*p,size_t n){if(!connected)return false;wire.insert(wire.end(),p,p+n);return true;}
bool sendPacket(WiFiClient&,Type,uint32_t,const uint8_t*,size_t);
bool authenticated(){return true;}bool ensureCamera(){return cameraOK;}constexpr int HIGH=1,LOW=0;void digitalWrite(int,int){}
'''+error+responses+r'''
int capturedExposure=-1;
void capture(uint32_t id,uint8_t,uint8_t,bool,bool,uint8_t,uint8_t ec,CaptureSettings){capturedExposure=ec;if(failCapture){error(id,"test capture failed");return;}const uint8_t image[]={1,2,3};transfer(id,image,3,320,240);}
'''+request+r'''
void reset(){wire.clear();connected=true;responseStream=false;server.code=0;server.length=0;cameraOK=true;failCapture=false;server.optin=true;}
std::vector<Type> types(size_t start){Reader r;std::vector<Type> out;for(size_t i=start;i<wire.size();++i)if(r.push(wire[i])){assert(r.id()==7);out.push_back(r.type());}return out;}
size_t headerEnd(){std::string all(wire.begin(),wire.end());assert(all.find("HTTP/1.0 200 OK\r\n")==0);assert(all.find("Transfer-Encoding")==std::string::npos&&all.find("Content-Length")==std::string::npos);auto end=all.find("\r\n\r\n");assert(end!=std::string::npos);return end+4;}
int main(){
 reset();transfer(7,nullptr,CameraMaxTransferJpeg+1,2592,1944);assert(server.code==500&&wire.empty());
 reset();transfer(7,nullptr,0,2592,1944);assert(server.code==500&&wire.empty());

 reset();{std::vector<uint8_t> raw(2572415,0x5a);transfer(7,raw.data(),raw.size(),2592,1944);assert(server.code==200&&server.length==wire.size());auto packets=types(0);assert(packets.front()==Type::Start&&packets.back()==Type::End);}

 reset();auto oldParams=server.params;server.params={{"id","7"},{"style","18"}};
 lutRequest();assert(server.code==200&&server.length==wire.size());
 {Reader reader;size_t received=0;for(auto byte:wire)if(reader.push(byte)){
   if(reader.type()==Type::Start){assert(get32(reader.data())==sizeof(FilmLuts[1]));assert(reader.data()[4]==17);}
   if(reader.type()==Type::Data){size_t n=reader.size()-4;assert(!memcmp(reader.data()+4,reinterpret_cast<const uint8_t*>(FilmLuts[1])+received,n));received+=n;}
 }assert(received==sizeof(FilmLuts[1]));}
 reset();server.params["style"]="16";lutRequest();assert(server.code==400&&wire.empty());
 reset();server.params["style"]="29";lutRequest();assert(server.code==400&&wire.empty());
 server.params=oldParams;
 reset();server.params["cfg"]="511";frameRequest();assert(server.code==400&&wire.empty());
 reset();server.params["cfg"]="64";frameRequest();assert(!wire.empty());server.params.erase("cfg");
 reset();server.params["ec"]="5";frameRequest();assert(capturedExposure==5&&!wire.empty());
 reset();server.params["ec"]="7";frameRequest();assert(server.code==400&&wire.empty());
 reset();server.params["ec"]="0";frameRequest();assert(capturedExposure==0&&!wire.empty());server.params.erase("ec");
 reset();frameRequest();assert(!connected&&!responseStream);auto t=types(headerEnd());assert((t==std::vector<Type>{Type::Progress,Type::Progress,Type::Start,Type::Data,Type::End}));
 reset();server.params["style"]="0";server.params["high"]="1";frameRequest();assert(server.code==200&&server.length==wire.size());assert((types(0)==std::vector<Type>{Type::Start,Type::Data,Type::End}));server.params["style"]="17";server.params["high"]="0";
 reset();server.optin=false;frameRequest();assert(!connected&&server.code==200&&server.length==wire.size());assert((types(0)==std::vector<Type>{Type::Start,Type::Data,Type::End}));
 reset();failCapture=true;frameRequest();assert(server.code==0&&!connected);assert((types(headerEnd())==std::vector<Type>{Type::Progress,Type::Error}));
 reset();cameraOK=false;frameRequest();assert(server.code==503&&wire.empty());
 reset();server.params["id"]="bad";frameRequest();assert(server.code==400&&wire.empty());server.params["id"]="7";
 reset();responseStream=true;progressId=7;tick=0;publishProgress(true);size_t one=wire.size();tick=249;publishProgress();assert(wire.size()==one);tick=250;publishProgress();assert(wire.size()==one*2);
 puts("PASS: actual camera handler opt-in HTTP/1.0 progress stream, legacy length, binary errors, pre-header validation and 250ms report limit");
}
'''
src=r/'.cache/photo_response_test.cpp';src.write_text(fixture);exe=src.with_suffix('.exe');env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
