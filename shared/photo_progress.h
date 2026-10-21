#pragma once
#include "camera_core.h"
namespace pocket {
enum class PhotoStage:uint8_t { Capture, Process, Decode, Filter, Encode, Transfer };
struct PhotoProgress {
    PhotoStage stage=PhotoStage::Capture;
    uint8_t percent=255;
    uint32_t decodeMs=0,filterMs=0,encodeMs=0;
};
constexpr size_t PhotoProgressBytes=14;
inline uint8_t photoPercent(uint32_t done,uint32_t total) {
    return total?uint8_t(std::min(uint64_t(100),uint64_t(done)*100/total)):255;
}
inline void encodePhotoProgress(uint8_t* p,const PhotoProgress& value) {
    p[0]=uint8_t(value.stage);p[1]=value.percent;
    put32(p+2,value.decodeMs);put32(p+6,value.filterMs);put32(p+10,value.encodeMs);
}
inline bool decodePhotoProgress(const uint8_t* p,size_t n,PhotoProgress& value) {
    if(n!=PhotoProgressBytes || p[0]>uint8_t(PhotoStage::Transfer) || (p[1]>100&&p[1]!=255)) return false;
    value.stage=PhotoStage(p[0]);value.percent=p[1];
    value.decodeMs=get32(p+2);value.filterMs=get32(p+6);value.encodeMs=get32(p+10);return true;
}
template<class Canvas> void drawPhotoProgress(Canvas& c,const PhotoProgress& p,bool effect,uint32_t transferMs,uint32_t totalMs) {
    constexpr uint16_t bg=0x18E3,fg=0xEF5B,green=0x4D57;
    const char* stages[]={"Capture","Process","Decode","Filter","JPEG","Transfer"};
    c.fillRect(10,24,220,88,bg);c.drawRect(10,24,220,88,green);
    c.setTextSize(1);c.setTextColor(fg,bg);c.setCursor(18,30);
    c.printf("%s  %lu.%lus",effect?"PHOTO FX":"ORIGINAL",(unsigned long)(totalMs/1000),(unsigned long)(totalMs/100%10));
    c.setCursor(18,45);c.print(stages[uint8_t(p.stage)]);
    if(p.percent<=100) c.printf("  %u%%",unsigned(p.percent));else c.print("  ...");
    c.setCursor(18,61);c.printf("Decode %lu.%lus  Filter %lu.%lus",(unsigned long)(p.decodeMs/1000),(unsigned long)(p.decodeMs/100%10),(unsigned long)(p.filterMs/1000),(unsigned long)(p.filterMs/100%10));
    c.setCursor(18,75);c.printf("JPEG   %lu.%lus  TX+SD  %lu.%lus",(unsigned long)(p.encodeMs/1000),(unsigned long)(p.encodeMs/100%10),(unsigned long)(transferMs/1000),(unsigned long)(transferMs/100%10));
    c.drawRect(18,94,204,8,fg);
    if(p.percent<=100) c.fillRect(20,96,200*p.percent/100,4,green);
}
}
