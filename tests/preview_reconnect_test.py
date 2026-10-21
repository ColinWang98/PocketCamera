from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'firmware/adv/main.cpp').read_text(encoding='utf8')
assert 'void previewTransportError(' in s,'Preview HTTP failures do not recover a stale AP association'
block=s[s.index('void previewTransportError('):s.index('void abortImage(')]
source='''#include <string>
#include <cassert>
#include <cstdint>
using String=std::string;
unsigned previewConnectFailures=0;bool savePhoto=false,localPreviewDisabled=true;
enum class CameraNetwork {Ready,Retry};CameraNetwork cameraNetwork=CameraNetwork::Ready;
uint32_t cameraNetworkAt=0;uint32_t millis(){return 12345;}
struct {int cancels=0;void cancel(){++cancels;}}camera;
struct {int disconnects=0;void disconnect(bool off,bool erase){assert(!off&&!erase);++disconnects;}}WiFi;
'''+block+'''
int main(){
 for(int i=0;i<2;i++)previewTransportError("Camera HTTP connection failed");assert(!WiFi.disconnects);
 previewTransportError("Camera HTTP connection failed");assert(WiFi.disconnects==1&&camera.cancels==1&&cameraNetwork==CameraNetwork::Retry&&cameraNetworkAt==12345&&!localPreviewDisabled);
 savePhoto=true;for(int i=0;i<5;i++)previewTransportError("Camera HTTP connection failed");assert(WiFi.disconnects==1);
 savePhoto=false;previewTransportError("Camera HTTP connection failed");previewTransportError("Camera sensor not ready");
 previewTransportError("Camera HTTP connection failed");assert(previewConnectFailures==1);
}
'''
p=r/'.cache/preview_reconnect_test.cpp';p.write_text(source,encoding='utf8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++11',str(p),'-o',str(p.with_suffix('.exe'))],env=env,check=True)
subprocess.run([str(p.with_suffix('.exe'))],check=True)
print('PASS: three preview connection failures recover stale AP association without affecting active photo transfer or credentials')
