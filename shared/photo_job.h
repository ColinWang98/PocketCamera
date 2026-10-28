#pragma once
#include "camera_core.h"
#include "capture_settings.h"
#include <array>
namespace pocket {
enum class JobState:uint32_t { Pending=0, Failed=1, Done=2 };
struct PhotoJob {
    uint32_t version=2,sequence=0;
    JobState state=JobState::Pending;
    uint32_t sourceBytes=0,sourceCRC=0,style=0,zoom=0,mask=0,config=72,exposure=0;
    uint32_t sourceWidth=2592,sourceHeight=1944,queuedTick=0,bootToken=0;
    uint32_t createdEpoch=0,readyMs=0,waitMs=0,uploadMs=0,decodeMs=0,filterMs=0,encodeMs=0;
    uint32_t downloadMs=0,sdWriteMs=0,fxBytes=0,fxCRC=0,activeMs=0;
    // 0: legacy keep, 1: cleanup owed, 2: cleanup committed.
    uint32_t retention=1,attemptMs=0,retries=0;
};
static_assert(sizeof(PhotoJob)==29*4,"Update durable job codec when fields change");
constexpr size_t PhotoJobBytes=sizeof(PhotoJob)+8;
inline bool validPhotoJob(const PhotoJob& j) {
    CaptureSettings config;
    return (j.version==1 || j.version==2) && j.retention<=2 && !(j.state==JobState::Done && j.retention==1 && !j.fxBytes) && uint32_t(j.state)<=2 && j.sourceBytes>0 && j.sourceBytes<=5*1024*1024 &&
        j.sourceWidth>0 && j.sourceWidth<=2592 && j.sourceHeight>0 && j.sourceHeight<=1944 && j.style<StyleCount && j.zoom<=3 && j.mask<=4 && j.exposure<=6 && config.load(j.config) && j.fxBytes<=5*1024*1024;
}
inline std::array<uint8_t,PhotoJobBytes> encodePhotoJob(const PhotoJob& j) {
    std::array<uint8_t,PhotoJobBytes> out{};memcpy(out.data(),"PCJ2",4);
    uint32_t words[29];memcpy(words,&j,sizeof(j));
    for(unsigned i=0;i<29;++i) put32(out.data()+4+i*4,words[i]);
    put32(out.data()+out.size()-4,crc32(out.data(),out.size()-4));return out;
}
inline bool decodePhotoJob(const uint8_t* data,size_t size,PhotoJob& j) {
    bool legacy=size==112 && !memcmp(data,"PCJ1",4);
    if((!legacy && (size!=PhotoJobBytes || memcmp(data,"PCJ2",4))) || get32(data+size-4)!=crc32(data,size-4)) return false;
    uint32_t words[29]{};for(unsigned i=0;i<(legacy?26u:29u);++i) words[i]=get32(data+4+i*4);
    PhotoJob candidate;memcpy(&candidate,words,sizeof(candidate));
    if(legacy && candidate.version!=1)return false;
    if(!validPhotoJob(candidate)) return false;j=candidate;return true;
}
inline bool canQueuePhoto(unsigned pending,bool needsEffect) {return !needsEffect || pending<32;}
}
