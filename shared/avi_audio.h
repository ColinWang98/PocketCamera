#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace pocket {
constexpr size_t AviAudioHeaderSize=324;

// The audio sample clock selects the current fixed-rate video slot.
// sampleRate and fps must be nonzero; use the ceiling helper when finalizing.
inline uint32_t videoSlotForAudio(uint32_t samples,uint32_t sampleRate,uint32_t fps) {
    return uint32_t(uint64_t(samples)*fps/sampleRate);
}
inline uint32_t videoSlotsForAudio(uint32_t samples,uint32_t sampleRate,uint32_t fps) {
    return uint32_t((uint64_t(samples)*fps+sampleRate-1)/sampleRate);
}

// AVI 1.0: RIFF + hdrl(avih, video strl, PCM strl) + LIST/movi.
// moviBytes counts complete padded chunks; indexBytes excludes the idx1 header.
inline std::array<uint8_t,AviAudioHeaderSize> aviAudioHeader(
    uint32_t width,uint32_t height,uint32_t frames,uint32_t audioSamples,
    uint32_t sampleRate,uint32_t moviBytes,uint32_t indexBytes,uint32_t durationMs) {
    std::array<uint8_t,AviAudioHeaderSize> h{};
    auto tag=[&](size_t at,const char* text) { memcpy(h.data()+at,text,4); };
    auto u32=[&](size_t at,uint32_t value) {
        for(int n=0;n<4;++n) h[at+n]=uint8_t(value>>(n*8));
    };
    auto u16=[&](size_t at,uint16_t value) { h[at]=uint8_t(value); h[at+1]=uint8_t(value>>8); };
    uint32_t scale=durationMs?durationMs:1,rate=frames?frames*1000:1;
    uint32_t a=scale,b=rate;
    while(b) { uint32_t remainder=a%b; a=b; b=remainder; }
    scale/=a; rate/=a;
    tag(0,"RIFF"); u32(4,AviAudioHeaderSize+moviBytes+indexBytes); tag(8,"AVI ");
    tag(12,"LIST"); u32(16,292); tag(20,"hdrl");
    tag(24,"avih"); u32(28,56);
    u32(32,frames?uint32_t(uint64_t(durationMs)*1000/frames):0);
    u32(44,0x10); // AVIF_HASINDEX
    u32(48,frames); u32(56,2); u32(60,width*height*3);
    u32(64,width); u32(68,height);

    tag(88,"LIST"); u32(92,116); tag(96,"strl");
    tag(100,"strh"); u32(104,56); tag(108,"vids"); tag(112,"MJPG");
    u32(128,scale); u32(132,rate); u32(140,frames);
    u32(144,width*height*3); u32(148,0xffffffff);
    u16(160,uint16_t(width)); u16(162,uint16_t(height));
    tag(164,"strf"); u32(168,40); u32(172,40);
    u32(176,width); u32(180,height); u16(184,1); u16(186,24);
    tag(188,"MJPG"); u32(192,width*height*3);

    tag(212,"LIST"); u32(216,92); tag(220,"strl");
    tag(224,"strh"); u32(228,56); tag(232,"auds");
    u32(252,1); u32(256,sampleRate); u32(264,audioSamples);
    u32(268,sampleRate*2/5); u32(272,0xffffffff); u32(276,2);
    tag(288,"strf"); u32(292,16); u16(296,1); u16(298,1);
    u32(300,sampleRate); u32(304,sampleRate*2); u16(308,2); u16(310,16);

    tag(312,"LIST"); u32(316,moviBytes+4); tag(320,"movi");
    return h;
}
} // namespace pocket
