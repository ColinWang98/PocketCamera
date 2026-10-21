"""Run portable request/framing checks; USB assertions are source checks, not hardware tests."""
from pathlib import Path
import os
import subprocess

root = Path(__file__).resolve().parents[1]
cache = root / '.cache'
cache.mkdir(exist_ok=True)
source = cache / 'wifi_contract_test.cpp'
source.write_text(r'''
#include "camera_core.h"
#include "wifi_config.h"
#include <cassert>
#include <limits>
using namespace pocket;
int main() {
    CameraRequest r{};
    assert(parseCameraRequest("1","preview","0","0","0",StyleCount,r));
    assert(r.id==1 && !r.capture && !r.high);
    assert(parseCameraRequest("4294967295","capture","0","0","1",StyleCount,r));
    assert(r.id==UINT32_MAX && r.capture && r.high);
    assert(parseCameraRequest("12","capture","13","3","0",StyleCount,r));
    for(auto bad : {"", "0", "-1", "+1", " 1", "1x", "4294967296", "99999999999999999999999"})
        assert(!parseCameraRequest(bad,"capture","0","0","1",StyleCount,r));
    assert(!parseCameraRequest(nullptr,"capture","0","0","1",StyleCount,r));
    assert(!parseCameraRequest("1","other","0","0","0",StyleCount,r));
    assert(parseCameraRequest("1","preview","14","0","0",StyleCount,r));
    assert(parseCameraRequest("1","preview","15","0","0",StyleCount,r));
    assert(parseCameraRequest("1","preview","16","0","0",StyleCount,r));
    for(auto style : {"17","18","19","20","21","22","23","24"}) {
        assert(parseCameraRequest("1","preview",style,"0","0",StyleCount,r));
        assert(parseCameraRequest("1","capture",style,"3","0",StyleCount,r));
    }
    assert(!parseCameraRequest("1","preview","25","0","0",StyleCount,r));
    assert(!parseCameraRequest("1","preview","0","4","0",StyleCount,r));
    assert(!parseCameraRequest("1","preview","0","0","2",StyleCount,r));
    assert(!parseCameraRequest("1","preview","0","0","1",StyleCount,r));
    assert(!parseCameraRequest("1","capture","1","0","1",StyleCount,r));
    assert(!parseCameraRequest("1","capture","0","1","1",StyleCount,r));
    assert(parseCameraRequest("1","capture","17","0","0",StyleCount,r,"2") && r.mask==2);
    assert(parseCameraRequest("1","capture","0","0","0",StyleCount,r,"4") && r.mask==4);
    assert(parseCameraRequest("1","preview","0","0","0",StyleCount,r) && r.mask==0);
    for(auto bad : {"", "-1", "5", "2x"}) assert(!parseCameraRequest("1","capture","0","0","0",StyleCount,r,bad));
    assert(!parseCameraRequest("1","capture","0","0","1",StyleCount,r,"2"));
    assert(!parseCameraRequest("1","preview","0","0","0",StyleCount,r,"2"));
    for(size_t size : {size_t(1),size_t(1020),size_t(1021),size_t(2572415),CameraMaxTransferJpeg}) {
        std::vector<uint8_t> jpeg(size,0xAB), body;
        auto append=[&](Type type,const uint8_t* p,size_t n) {
            auto b=packet(type,7,p,n); body.insert(body.end(),b.begin(),b.end());
        };
        uint8_t meta[8]{}; put32(meta,size); put16(meta+4,320); put16(meta+6,240);
        append(Type::Start,meta,8);
        uint8_t chunk[1024];
        for(size_t pos=0;pos<size;) {
            size_t n=std::min(size_t(1020),size-pos);
            put32(chunk,pos); memcpy(chunk+4,jpeg.data()+pos,n); append(Type::Data,chunk,n+4); pos+=n;
        }
        uint8_t crc[4]; put32(crc,crc32(jpeg.data(),size)); append(Type::End,crc,4);
        assert(body.size()==cameraBodyLength(size));
        Reader reader; size_t received=0, packets=0;
        for(auto byte:body) if(reader.push(byte)) {
            assert(reader.id()==7); ++packets;
            if(reader.type()==Type::Data) {
                assert(get32(reader.data())==received); received+=reader.size()-4;
            }
            if(reader.type()==Type::End) assert(get32(reader.data())==crc32(jpeg.data(),size));
        }
        assert(received==size && packets==2+(size+1019)/1020);
    }
}
''', encoding='utf-8')
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(cache / 'zig-host')
exe = cache / 'wifi_contract_test.exe'
subprocess.run([str(root / '.tools/ziglang/zig.exe'), 'c++', '-w', '-std=c++17',
                '-I' + str(root / 'shared'), str(source), '-o', str(exe)], check=True, env=env)
subprocess.run([str(exe)], check=True)
camera = (root / 'firmware/camera/main.cpp').read_text(encoding='utf-8')
assert 'HardwareSerial' not in camera and 'cameraUart' not in camera, 'Camera must not reassign USB pins to UART'
camera_env = (root / 'platformio.ini').read_text().split('[env:camera]')[1]
assert '-DARDUINO_USB_CDC_ON_BOOT=1' in camera_env
assert '-DARDUINO_USB_MODE=1' in camera_env
print('PASS: strict HTTP request validation, CAM1 body lengths/CRC, and USB build/source invariants')
