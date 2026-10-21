#include "camera_core.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

int main() {
    using namespace pocket;
    const uint8_t text[] = {'a','b','c'};
    assert(crc32(text, 3) == 0x352441c2u);
    auto wire = packet(Type::Data, 42, text, 3);
    Reader reader;
    bool ready = false;
    for (auto b : wire) ready = reader.push(b) || ready;
    assert(ready && reader.id() == 42 && reader.size() == 3);
    assert(memcmp(reader.data(), text, 3) == 0);
    wire.back() ^= 1;
    reader.reset(); ready = false;
    for (auto b : wire) ready = reader.push(b) || ready;
    assert(!ready); // corrupted frame must never reach storage
    const auto valid = packet(Type::End, 43, nullptr, 0);
    for (auto b : valid) ready = reader.push(b) || ready;
    assert(ready && reader.id() == 43); // recover after corruption
    auto huge = packet(Type::Data, 1, nullptr, 0);
    put32(huge.data()+12, 0xffffffffu);
    reader.reset();
    for (auto b : huge) assert(!reader.push(b));
    for (auto b : valid) ready = reader.push(b);
    assert(ready && reader.id() == 43);
    auto crop = centerCrop(2592, 1944, 3);
    assert(crop.x == 648 && crop.y == 486 && crop.w == 1296 && crop.h == 972);
    crop = centerCrop(320, 240, 0);
    assert(crop.x == 0 && crop.y == 0 && crop.w == 320 && crop.h == 240);
    assert(zoomStep(0,-100) == 0 && zoomStep(3,100) == 3);
    Pixel p{100,150,200};
    const auto original = film(p, 0);
    assert(original.r == p.r && original.g == p.g && original.b == p.b);
    for (int profile : {3,6}) {
        auto mono = film(p, profile);
        assert(mono.r == mono.g && mono.g == mono.b);
    }
    for (int profile=7;profile<=12;profile++) {
        auto result=film(p,profile);
        assert(result.r!=p.r || result.g!=p.g || result.b!=p.b);
    }
    assert(StyleCount==25 && std::strcmp(StyleNames[13],"GB-Cam")==0);
    int light=0,dark=0;
    for(int y=0;y<4;y++) for(int x=0;x<4;x++) {
        auto tone=gameBoyTone(128,x,y);
        assert(tone==85 || tone==170);
        assert(tone==gameBoyTone(128,x+4,y+4));
        light+=tone==170; dark+=tone==85;
        assert(gameBoyTone(0,x,y)==0 && gameBoyTone(255,x,y)==255);
    }
    assert(light==8 && dark==8);
    std::vector<uint8_t> sensor(320*240*3,0);
    // Correct 8:7 crop removes white side borders without stretching them.
    for(int y=0;y<240;y++) for(int x=0;x<320;x++) if(x<20 || x>=300)
        for(int c=0;c<3;c++) sensor[(y*320+x)*3+c]=255;
    std::vector<uint8_t> gb(128*112*3+2,0xA5);
    assert(renderGameBoy(sensor.data(),320,240,0,gb.data()+1));
    assert(gb.front()==0xA5 && gb.back()==0xA5);
    for(size_t i=1;i+1<gb.size();i++) assert(gb[i]==0);
    std::fill(sensor.begin(),sensor.end(),128);
    assert(renderGameBoy(sensor.data(),320,240,3,gb.data()+1));
    for(size_t i=1;i+1<gb.size();i+=3) {
        assert(gb[i]==gb[i+1] && gb[i+1]==gb[i+2]);
        assert(gb[i]%85==0);
    }
    const auto wav = wavHeader(32000,16000);
    assert(memcmp(wav.data(),"RIFF",4)==0 && get32(wav.data()+4)==32036);
    assert(get32(wav.data()+40)==32000 && get32(wav.data()+24)==16000);
    const auto avi = aviHeader(320,240,5,2,100,32);
    assert(memcmp(avi.data(),"RIFF",4)==0 && memcmp(avi.data()+8,"AVI ",4)==0);
    assert(get32(avi.data()+48)==2 && get32(avi.data()+64)==320);
    assert(get32(avi.data()+4)==224+100+8+32-8);
    assert(memcmp(avi.data()+220,"movi",4)==0);
    puts("PASS: CRC, packet recovery, zoom, film, Game Boy tones/dither/crop/bounds, WAV and AVI headers");
}
