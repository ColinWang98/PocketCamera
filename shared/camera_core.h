#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include "film_luts.h"

namespace pocket {
constexpr uint8_t StyleCount=29;
constexpr uint8_t GameBoyStyle=13;
constexpr const char* StyleNames[]={"Original","F-Doc","F-Neg","F-Mono","G-Pos","G-Neg","G-HBW","F-Vivid","F-Soft","F-Cine","F-Warm","G-Bleach","G-Retro","GB-Cam","GB-Red","GB-Green","GB-Blue","K-P160","K-P400","K-P800","K-Ektar","K-K25","K-K64","K-TriX","K-TMax","F-Sup400","F-Acros","G-Pos2","G-Neg2"};
enum class Type : uint8_t { Hello=1, Capture=2, Preview=3, Ack=4, Cancel=5, Lut=6, Start=128, Data=129, End=130, Progress=131, StreamStart=132, StreamEnd=133, Error=255 };
constexpr size_t MaxPayload = 1024;
inline uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24; }
inline void put32(uint8_t* p,uint32_t n) { for(int i=0;i<4;++i) p[i]=n>>(8*i); }
inline void put16(uint8_t* p,uint16_t n) { p[0]=n; p[1]=n>>8; }
inline uint32_t crcUpdate(uint32_t c,const uint8_t* p,size_t n) {
    static const uint32_t table[]={0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
    while(n--) { c^=*p++;c=(c>>4)^table[c&15];c=(c>>4)^table[c&15]; }
    return c;
}
inline uint32_t crc32(const uint8_t* p,size_t n) { return ~crcUpdate(0xffffffffu,p,n); }
inline std::vector<uint8_t> packet(Type type,uint32_t id,const uint8_t* payload,size_t n) {
    if(n>MaxPayload) return {};
    std::vector<uint8_t> out(20+n,0);
    memcpy(out.data(),"CAM1",4); out[4]=uint8_t(type);
    put32(out.data()+8,id); put32(out.data()+12,n);
    if(n) memcpy(out.data()+20,payload,n);
    auto crc=crcUpdate(0xffffffffu,out.data(),16);
    put32(out.data()+16,~crcUpdate(crc,payload,n));
    return out;
}
class Reader {
    std::array<uint8_t,20+MaxPayload> b{};
    size_t pos=0, wanted=20;
    bool done=false;
public:
    void reset() { pos=0; wanted=20; done=false; }
    bool push(uint8_t v) {
        if(done) reset();
        if(pos<4 && v!=uint8_t("CAM1"[pos])) { pos=v=='C'?1:0; b[0]='C'; return false; }
        b[pos++]=v;
        if(pos==20) {
            const auto len=get32(b.data()+12);
            if(len>MaxPayload || b[5] || b[6] || b[7]) { reset(); return false; }
            wanted=20+len;
        }
        if(pos==wanted) {
            auto crc=crcUpdate(0xffffffffu,b.data(),16);
            if(~crcUpdate(crc,b.data()+20,wanted-20)!=get32(b.data()+16)) { reset(); return false; }
            done=true; return true;
        }
        return false;
    }
    uint32_t id() const { return get32(b.data()+8); }
    Type type() const { return Type(b[4]); }
    size_t size() const { return get32(b.data()+12); }
    const uint8_t* data() const { return b.data()+20; }
};
struct Crop { int x,y,w,h; };
inline int zoomStep(int current,int delta) { return std::max(0,std::min(3,current+delta)); }
inline Crop centerCrop(int w,int h,int zoom) {
    constexpr int scale[]={100,125,150,200};
    zoom=zoomStep(zoom,0);
    int cw=w*100/scale[zoom], ch=h*100/scale[zoom];
    return {(w-cw)/2,(h-ch)/2,cw,ch};
}
struct Pixel { uint8_t r,g,b; };
inline Pixel gameBoyColor(uint8_t tone,int palette) {
    constexpr Pixel colors[4][4]={
        {{0,0,0},{85,85,85},{170,170,170},{255,255,255}},
        {{36,12,24},{107,32,58},{200,92,102},{255,226,194}},
        {{15,56,15},{48,98,48},{139,172,15},{155,188,15}},
        {{16,28,58},{37,78,133},{95,168,211},{213,241,255}}
    };
    return colors[palette>=0&&palette<4?palette:0][tone/85];
}
inline bool isGameBoyStyle(int style) { return style>=GameBoyStyle && style<=16; }
// Four-tone ordered dithering in output pixel coordinates, not sensor coordinates.
inline uint8_t gameBoyTone(uint8_t luma,int x,int y) {
    constexpr uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    int level=luma/85;
    int threshold=(2*bayer[y&3][x&3]+1)*85/32;
    if(level<3 && luma%85>threshold) ++level;
    return uint8_t(level*85);
}
// BGR input/output, matching the vendor JPEG converters. Output:128x112x3.
inline bool renderGameBoy(const uint8_t* bgr,int width,int height,int zoom,uint8_t* out,int palette=0) {
    auto crop=centerCrop(width,height,zoom);
    if(crop.w*112>crop.h*128) { int w=crop.h*128/112; crop.x+=(crop.w-w)/2; crop.w=w; }
    else { int h=crop.w*112/128; crop.y+=(crop.h-h)/2; crop.h=h; }
    if(crop.w<128 || crop.h<112) return false;
    for(int y=0;y<112;y++) for(int x=0;x<128;x++) {
        int x0=crop.x+x*crop.w/128, x1=crop.x+(x+1)*crop.w/128;
        int y0=crop.y+y*crop.h/112, y1=crop.y+(y+1)*crop.h/112;
        uint32_t sum=0,count=0;
        for(int sy=y0;sy<y1;sy++) for(int sx=x0;sx<x1;sx++) {
            auto p=bgr+(sy*width+sx)*3;
            sum+=(77*p[2]+150*p[1]+29*p[0])>>8; ++count;
        }
        uint8_t tone=gameBoyTone(sum/count,x,y);
        Pixel color=gameBoyColor(tone,palette);
        size_t dst=(y*128+x)*3; out[dst]=color.b; out[dst+1]=color.g; out[dst+2]=color.r;
    }
    return true;
}
inline uint8_t clip(int x) { return uint8_t(std::max(0,std::min(255,x))); }
// Hald-derived 17^3 RGB lattice, red changes fastest; no frame allocation.
inline Pixel sampleFilmLut(const uint8_t (*lut)[3],Pixel p) {
    int values[3]={p.r,p.g,p.b},lo[3],fraction[3];
    for(int axis=0;axis<3;++axis) {
        lo[axis]=values[axis]>>4;
        fraction[axis]=((values[axis]&15)<<4)+lo[axis];
    }
    // Exact rounded /255 for 0..65152; preserves the original interpolation bytes.
    auto blend=[](int a,int b,int fraction) {
        int n=(a<<8)-a+(b-a)*fraction+127;
        return (n+1+(n>>8))>>8;
    };
    int base=lo[0]+17*(lo[1]+17*lo[2]);
    Pixel out{}; uint8_t* channels[3]={&out.r,&out.g,&out.b};
    for(int c=0;c<3;++c) {
        int rows[4];
        for(int z=0;z<2;++z) for(int y=0;y<2;++y) {
            int i=base+y*17+z*17*17;
            rows[y+2*z]=blend(lut[i][c],lut[i+1][c],fraction[0]);
        }
        int low=blend(rows[0],rows[1],fraction[1]);
        int high=blend(rows[2],rows[3],fraction[1]);
        *channels[c]=uint8_t(blend(low,high,fraction[2]));
    }
    return out;
}
inline Pixel film(Pixel p,int profile) {
    if(profile>=17 && profile<StyleCount) return sampleFilmLut(FilmLuts[profile-17],p);
    int r=p.r,g=p.g,b=p.b;
    int y=(77*r+150*g+29*b)>>8;
    auto contrast=[](int v,int gain,int lift) { return ((v-128)*gain/100)+128+lift; };
    switch(profile) {
    case 1: // documentary: subdued colour, cooler dark tones
        r=y+(r-y)*72/100-((255-y)*4/255);
        g=y+(g-y)*72/100;
        b=y+(b-y)*78/100+((255-y)*7/255);
        r=contrast(r,108,0); g=contrast(g,108,0); b=contrast(b,108,0); break;
    case 2: // colour negative: warm lights / cyan shadows
        r=contrast(r,116,0)+y*6/255-(255-y)*7/255;
        g=contrast(g,108,0)+(255-y)*4/255;
        b=contrast(b,112,0)+(255-y)*9/255-y*5/255; break;
    case 3: r=g=b=contrast(y,108,2); break;
    case 4: r=contrast(y+(r-y)*118/100,112,0); g=contrast(y+(g-y)*118/100,112,0); b=contrast(y+(b-y)*118/100,112,0); break;
    case 5: r=contrast(y+(r-y)*86/100,92,9); g=contrast(y+(g-y)*84/100,92,5); b=contrast(y+(b-y)*80/100,92,1); break;
    case 6: r=g=b=contrast(y,155,-3); break;
    case 7: // vivid landscape
        r=contrast(y+(r-y)*135/100,114,0); g=contrast(y+(g-y)*130/100,112,0); b=contrast(y+(b-y)*132/100,110,0); break;
    case 8: // soft portrait
        r=contrast(y+(r-y)*88/100,90,7); g=contrast(y+(g-y)*86/100,90,4); b=contrast(y+(b-y)*86/100,90,2); break;
    case 9: // restrained cinema
        r=contrast(y+(r-y)*65/100,82,1); g=contrast(y+(g-y)*70/100,84,2); b=contrast(y+(b-y)*75/100,84,5); break;
    case 10: // amber nostalgia, warm lights and lifted dark tones
        r=contrast(y+(r-y)*82/100,94,9)+y*8/255;
        g=contrast(y+(g-y)*80/100,92,6)+y*3/255;
        b=contrast(y+(b-y)*74/100,90,3)-y*8/255; break;
    case 11: // bleach bypass
        r=contrast(y+(r-y)*40/100,132,-2); g=contrast(y+(g-y)*40/100,132,-2); b=contrast(y+(b-y)*45/100,132,1); break;
    case 12: // faded warm retro
        r=contrast(y+(r-y)*72/100,85,12); g=contrast(y+(g-y)*68/100,85,8); b=contrast(y+(b-y)*60/100,83,0); break;
    default: break;
    }
    return {clip(r),clip(g),clip(b)};
}
inline std::array<uint8_t,44> wavHeader(uint32_t bytes,uint32_t sampleRate) {
    std::array<uint8_t,44> h{};
    memcpy(h.data(),"RIFF",4); put32(h.data()+4,36+bytes); memcpy(h.data()+8,"WAVEfmt ",8);
    put32(h.data()+16,16); put16(h.data()+20,1); put16(h.data()+22,1);
    put32(h.data()+24,sampleRate); put32(h.data()+28,sampleRate*2);
    put16(h.data()+32,2); put16(h.data()+34,16); memcpy(h.data()+36,"data",4); put32(h.data()+40,bytes);
    return h;
}
inline std::array<uint8_t,224> aviHeader(uint32_t w,uint32_t h,uint32_t fps,uint32_t frames,uint32_t moviBytes,uint32_t indexBytes) {
    std::array<uint8_t,224> a{}; auto p=a.data();
    memcpy(p,"RIFF",4); put32(p+4,224+moviBytes+8+indexBytes-8); memcpy(p+8,"AVI LIST",8);
    put32(p+16,192); memcpy(p+20,"hdrlavih",8); put32(p+28,56);
    put32(p+32,1000000/std::max(1u,fps)); put32(p+44,0x10); put32(p+48,frames);
    put32(p+56,1); put32(p+60,65536); put32(p+64,w); put32(p+68,h);
    memcpy(p+88,"LIST",4); put32(p+92,116); memcpy(p+96,"strlstrh",8); put32(p+104,56);
    memcpy(p+108,"vidsMJPG",8); put32(p+128,1); put32(p+132,std::max(1u,fps)); put32(p+140,frames);
    put32(p+144,65536); put32(p+148,0xffffffffu); put16(p+160,w); put16(p+162,h);
    memcpy(p+164,"strf",4); put32(p+168,40); put32(p+172,40); put32(p+176,w); put32(p+180,h);
    put16(p+184,1); put16(p+186,24); memcpy(p+188,"MJPG",4); put32(p+192,w*h*3);
    memcpy(p+212,"LIST",4); put32(p+216,4+moviBytes); memcpy(p+220,"movi",4);
    return a;
}
} // namespace pocket
