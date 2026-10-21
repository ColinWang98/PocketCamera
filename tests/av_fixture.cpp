#include "avi_audio.h"
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include <cassert>

static void put32(uint8_t* p,uint32_t v) {
    for(int i=0;i<4;++i) p[i]=uint8_t(v>>(i*8));
}

int main(int argc,char** argv) {
    if(argc!=4&&argc!=5) return 2;
    assert(pocket::videoSlotForAudio(0,16000,5)==0);
    assert(pocket::videoSlotForAudio(3199,16000,5)==0);
    assert(pocket::videoSlotForAudio(3200,16000,5)==1);
    assert(pocket::videoSlotForAudio(15999,16000,5)==4);
    assert(pocket::videoSlotsForAudio(0,16000,5)==0);
    assert(pocket::videoSlotsForAudio(1,16000,5)==1);
    assert(pocket::videoSlotsForAudio(16000,16000,5)==5);
    assert(pocket::videoSlotsForAudio(16001,16000,5)==6);
    assert(pocket::videoSlotForAudio(3200000000u,16000,5)==1000000u);
    std::ifstream source(argv[1],std::ios::binary);
    std::vector<uint8_t> jpeg((std::istreambuf_iterator<char>(source)),{});
    if(jpeg.empty()) return 3;
    constexpr uint32_t frames=5,samples=16000,rate=16000;
    std::vector<uint8_t> pcm(samples*2);
    for(uint32_t i=0;i<samples;++i) {
        int16_t value=int16_t(std::sin(i*440.0*6.283185307179586/rate)*12000);
        pcm[i*2]=uint8_t(value); pcm[i*2+1]=uint8_t(uint16_t(value)>>8);
    }
    std::ofstream raw(argv[3],std::ios::binary);
    raw.write(reinterpret_cast<char*>(pcm.data()),pcm.size());
    constexpr uint32_t audioBytes=samples*2/frames;
    uint32_t sizes[frames],offsets[frames],moviBytes=0;
    for(uint32_t i=0;i<frames;++i) {
        bool missing=argc==5&&(i==1||i==3||(i==4&&strcmp(argv[4],"empty-tail")==0));
        sizes[i]=missing?0:jpeg.size();
        offsets[i]=4+moviBytes;
        moviBytes+=8+sizes[i]+(sizes[i]&1)+8+audioBytes;
    }
    auto header=pocket::aviAudioHeader(320,240,frames,samples,rate,moviBytes,frames*32,1000);
    std::ofstream avi(argv[2],std::ios::binary);
    avi.write(reinterpret_cast<char*>(header.data()),header.size());
    for(uint32_t i=0;i<frames;++i) {
        uint8_t h[8]; memcpy(h,"00dc",4); put32(h+4,sizes[i]);
        avi.write(reinterpret_cast<char*>(h),8);
        avi.write(reinterpret_cast<char*>(jpeg.data()),sizes[i]);
        if(sizes[i]&1) avi.put(0);
        memcpy(h,"01wb",4); put32(h+4,audioBytes);
        avi.write(reinterpret_cast<char*>(h),8);
        avi.write(reinterpret_cast<char*>(pcm.data()+i*audioBytes),audioBytes);
    }
    uint8_t idx[8]; memcpy(idx,"idx1",4); put32(idx+4,frames*32);
    avi.write(reinterpret_cast<char*>(idx),8);
    for(uint32_t i=0;i<frames;++i) {
        uint8_t entry[16]; memcpy(entry,"00dc",4); put32(entry+4,sizes[i]?0x10:0);
        put32(entry+8,offsets[i]); put32(entry+12,sizes[i]);
        avi.write(reinterpret_cast<char*>(entry),16);
        memcpy(entry,"01wb",4); put32(entry+4,0);
        put32(entry+8,offsets[i]+8+sizes[i]+(sizes[i]&1)); put32(entry+12,audioBytes);
        avi.write(reinterpret_cast<char*>(entry),16);
    }
    return avi.good()&&raw.good()?0:4;
}
