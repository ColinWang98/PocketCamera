"""Execute production SD coalescing and active upload producer with real bounded transport."""
from pathlib import Path
import os
import subprocess

r = Path(__file__).resolve().parents[1]
h = (r/'firmware/adv/WifiCamera.h').read_text()
for platform in ('Arduino.h', 'WiFi.h', 'HTTPClient.h'):
    h = h.replace(f'#include <{platform}>', '')
h = h.replace('class WifiCamera {', 'class WifiCamera {\npublic:')
s = (r/'firmware/adv/BackgroundJobs.h').read_text()
buffers = s[s.index('bool flushPhotoBytes()'):s.index('bool photoPending(')]
producer = s[s.index('    if(backgroundActive) {', s.index('void backgroundTick()')):s.index('    if(deleteBatch.held()', s.index('void backgroundTick()'))]
fixture = (r/'tests/adv_transport_fixture.h').read_text() + h + r'''
using namespace pocket;
WifiCamera camera;
constexpr size_t SdWriteBufferBytes=8192;
uint8_t memory[96*1024];uint8_t* jpegBuffer=memory;
size_t sdBuffered=0;uint32_t sdWriteUs=0,microTick=0,readDelay=0;
uint32_t micros(){return microTick;}
struct Sink {
    std::vector<uint8_t> bytes;std::vector<size_t> writes;bool fail=false;
    size_t write(const uint8_t* p,size_t n){writes.push_back(n);microTick+=100;size_t saved=fail?n-1:n;bytes.insert(bytes.end(),p,p+saved);return saved;}
}imageFile;
struct Source {
    std::vector<uint8_t> bytes;size_t cursor=0;bool shortRead=false,closed=false;
    int read(uint8_t* out,size_t n){assert(!closed);n=std::min(n,bytes.size()-cursor);if(shortRead&&n)--n;memcpy(out,bytes.data()+cursor,n);cursor+=n;microTick+=readDelay;return n;}
    void close(){closed=true;}
}uploadFile;
struct {uint32_t sourceBytes=0;}backgroundJob;
bool backgroundActive=true;uint32_t uploadFed=0,lastPacket=0;int aborted=0;
void abortImage(const char*){++aborted;camera.cancel();}
''' + buffers + '\nvoid pump(){\n' + producer + '\n}\n' + r'''
void reset(){camera.cancel();camera.requests->entries.clear();camera.chunks->entries.clear();uploadFile={};imageFile={};uploadFed=sdBuffered=sdWriteUs=microTick=readDelay=0;aborted=0;backgroundActive=true;jpegBuffer=memory;}
int main(){
    assert(camera.begin());std::vector<uint8_t> original(CameraMaxTransferJpeg);for(size_t i=0;i<original.size();++i)original[i]=uint8_t(i*13);
    reset();for(size_t pos=0;pos<original.size();){size_t n=std::min(size_t(1020),original.size()-pos);assert(bufferPhotoBytes(original.data()+pos,n));pos+=n;}
    assert(flushPhotoBytes());assert(imageFile.bytes==original);assert(!sdBuffered&&sdWriteUs==imageFile.writes.size()*100);
    for(size_t n:imageFile.writes)assert(n==8192);
    reset();assert(bufferPhotoBytes(original.data(),10001));assert(sdBuffered==1809);assert(flushPhotoBytes());assert(imageFile.writes==std::vector<size_t>({8192,1809}));
    reset();imageFile.fail=true;assert(!bufferPhotoBytes(original.data(),8192));assert(sdBuffered==8192);
    reset();jpegBuffer=nullptr;assert(!bufferPhotoBytes(original.data(),1));
    // The actual SD producer fills at most four slots; actual Upload consumes
    // small fragments, and pumping resumes when capacity returns.
    reset();uploadFile.bytes=original;backgroundJob.sourceBytes=original.size();
    assert(camera.startEffect(7,18,1,2,72,original.size(),0));WifiCamera::Request request;memcpy(&request,camera.requests->entries.front().data(),sizeof(request));
    WifiCamera::Upload upload(camera,request);std::vector<uint8_t> received;char block[137];
    while(!upload.complete()){
        pump();assert(camera.chunks->entries.size()<=4);
        size_t n=upload.readBytes(block,sizeof(block));assert(n);received.insert(received.end(),block,block+n);
    }
    assert(received==original&&uploadFile.closed&&uploadFed==original.size()&&!aborted);
    reset();uploadFile.bytes.assign(5000,0x5a);backgroundJob.sourceBytes=5000;assert(camera.startEffect(7,18,0,0,72,5000,0));
    pump();assert(uploadFed==4096&&uploadFile.cursor==4096&&!uploadFile.closed);pump();assert(uploadFed==4096);
    reset();uploadFile.bytes.assign(5000,0x5a);backgroundJob.sourceBytes=5000;readDelay=2000;assert(camera.startEffect(7,18,0,0,72,5000,0));
    pump();assert(uploadFed==2048&&microTick==4000);
    reset();uploadFile.bytes.assign(5000,0x5a);uploadFile.shortRead=true;backgroundJob.sourceBytes=5000;assert(camera.startEffect(7,18,0,0,72,5000,0));
    pump();assert(aborted==1&&!uploadFed&&!camera.uploading());
    puts("PASS: actual SD producer obeys queue backpressure/4 ms budget, handles read failure, streams 5 MiB through bounded Upload, and coalesces writes into 8 KiB");
}
'''
src = r/'.cache/adv_transport_sd_test.cpp'
src.write_text(fixture)
exe = src.with_suffix('.exe')
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-O2','-UNDEBUG','-std=c++17',
               '-I'+str(r/'shared'),str(src),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
