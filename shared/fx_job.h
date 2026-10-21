#pragma once
#include "camera_core.h"
#include "wifi_config.h"

namespace pocket {
constexpr uint8_t DeferredFxVersion=1;
struct FxJobRequest {
    uint32_t id=0,crc=0,size=0;
    uint8_t style=0,zoom=0,mask=0;
    CaptureSettings settings;
};
// The pinned WebServer raw parser does not expose URL arguments. Keep a small
// bounded numeric header instead of allocating/parsing the JPEG as a String.
inline bool parseFxJob(const char* header,size_t contentLength,FxJobRequest& out) {
    if(!header) return false;
    uint32_t fields[7]{};
    const uint32_t limits[]={UINT32_MAX,StyleCount-1,3,4,511,UINT32_MAX,CameraMaxTransferJpeg};
    for(unsigned i=0;i<7;++i) {
        if(*header<'0' || *header>'9') return false;
        uint32_t value=0;
        do {
            unsigned digit=*header++-'0';
            if(digit>limits[i] || value>(limits[i]-digit)/10) return false;
            value=value*10+digit;
        } while(*header>='0' && *header<='9');
        fields[i]=value;
        if(i<6) {if(*header++!=',') return false;}
        else if(*header) return false;
    }
    FxJobRequest job;
    if(!fields[0] || !fields[6] || fields[6]!=contentLength || !job.settings.load(fields[4])) return false;
    job.id=fields[0];job.style=fields[1];job.zoom=fields[2];job.mask=fields[3];job.crc=fields[5];job.size=fields[6];
    out=job;return true;
}
inline bool fxJpegDimensions(const uint8_t* p,size_t size,uint16_t& width,uint16_t& height) {
    if(!p || size<4 || p[0]!=0xff || p[1]!=0xd8 || p[size-2]!=0xff || p[size-1]!=0xd9) return false;
    bool found=false;
    for(size_t at=2;at+1<size;) {
        if(p[at++]!=0xff) return false;
        while(at<size && p[at]==0xff) ++at;
        if(at>=size) return false;
        uint8_t marker=p[at++];
        if(marker==0xd9 || marker==0 || (marker>=0xd0 && marker<=0xd8)) return false;
        if(at+2>size) return false;
        size_t length=(size_t(p[at])<<8)|p[at+1];
        if(length<2 || length>size-at) return false;
        if(marker==0xda) return found;
        if(marker>=0xc0 && marker<=0xcf && marker!=0xc4 && marker!=0xc8 && marker!=0xcc) {
            if(marker!=0xc0 || found || length<17 || p[at+2]!=8 || p[at+7]!=3) return false;
            uint16_t h=uint16_t(p[at+3])<<8|p[at+4],w=uint16_t(p[at+5])<<8|p[at+6];
            if(!w || !h || w>2592 || h>1944) return false;
            width=w;height=h;found=true;
        }
        at+=length;
    }
    return false;
}
}
