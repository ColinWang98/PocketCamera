#include "camera_core.h"
#include <fstream>
#include <iterator>
#include <vector>

int main(int argc,char** argv) {
    if(argc!=4) return 2;
    std::ifstream source(argv[1],std::ios::binary);
    std::vector<uint8_t> jpeg((std::istreambuf_iterator<char>(source)),{});
    if(jpeg.empty()) return 3;
    constexpr uint32_t frames=5;
    const uint32_t chunk=8+jpeg.size()+(jpeg.size()&1);
    auto header=pocket::aviHeader(320,240,5,frames,frames*chunk,frames*16);
    std::ofstream avi(argv[2],std::ios::binary);
    avi.write(reinterpret_cast<char*>(header.data()),header.size());
    for(uint32_t i=0;i<frames;i++) {
        uint8_t h[8]; memcpy(h,"00dc",4); pocket::put32(h+4,jpeg.size());
        avi.write(reinterpret_cast<char*>(h),8); avi.write(reinterpret_cast<char*>(jpeg.data()),jpeg.size());
        if(jpeg.size()&1) avi.put(0);
    }
    uint8_t idx[8]; memcpy(idx,"idx1",4); pocket::put32(idx+4,frames*16); avi.write(reinterpret_cast<char*>(idx),8);
    for(uint32_t i=0;i<frames;i++) {
        uint8_t entry[16]; memcpy(entry,"00dc",4); pocket::put32(entry+4,0x10);
        pocket::put32(entry+8,4+i*chunk); pocket::put32(entry+12,jpeg.size()); avi.write(reinterpret_cast<char*>(entry),16);
    }
    avi.close();
    auto wh=pocket::wavHeader(32000,16000); std::ofstream wav(argv[3],std::ios::binary);
    wav.write(reinterpret_cast<char*>(wh.data()),wh.size()); for(int i=0;i<32000;i++) wav.put(0);
    return 0;
}
