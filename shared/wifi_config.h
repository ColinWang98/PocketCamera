#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "capture_settings.h"

namespace pocket {
constexpr const char* CameraApPrefix="PocketCam-";
constexpr const char* CameraPassword="PocketCam-2026";
constexpr const char* CameraKey="pocket-camera-v2";
constexpr const char* CameraHost="192.168.4.1";
// FX output allocation stays bounded; native 5MP JPEGs stream without this copy.
constexpr size_t CameraMaxJpeg=2*1024*1024;
constexpr size_t CameraMaxTransferJpeg=5*1024*1024;
constexpr uint32_t CameraFxTimeoutMs=60000;
enum class CameraScanState { Running, Failed, Complete };
inline CameraScanState cameraScanState(int result) {
    return result==-1?CameraScanState::Running:result<0?CameraScanState::Failed:CameraScanState::Complete;
}

inline const char* cameraHttpFailure(int code,uint8_t style,uint8_t mask=0) {
    if(code==400 && (style>=14 || mask)) return "Update CamS3 firmware for this style";
    if(code==400) return "Camera rejected frame parameters";
    if(code==401) return "Camera key mismatch";
    if(code==503) return "Camera sensor not ready";
    if(code<=0) return "Camera HTTP connection failed";
    if(code!=200) return "Camera HTTP response error";
    return "Camera HTTP invalid body length";
}

struct CameraRequest {
    CaptureSettings settings;
    uint32_t id=0;
    bool capture=false;
    uint8_t style=0,zoom=0,mask=0,exposure=0;
    bool high=false;
};
inline bool cameraNumber(const char* value,uint32_t limit,uint32_t& out) {
    if(!value || !*value) return false;
    uint32_t n=0;
    for(;*value;value++) {
        if(*value<'0' || *value>'9') return false;
        uint32_t digit=*value-'0';
        if(digit>limit || n>(limit-digit)/10) return false;
        n=n*10+digit;
    }
    out=n; return true;
}
inline bool parseCameraRequest(const char* id,const char* type,const char* style,
                               const char* zoom,const char* high,uint8_t styleCount,CameraRequest& out,const char* mask=nullptr,const char* exposure=nullptr,const char* config=nullptr) {
    CameraRequest r;
    uint32_t s,z,h,m=0,e=0;
    if(!type || !styleCount || !cameraNumber(id,UINT32_MAX,r.id) || !r.id ||
       !cameraNumber(style,styleCount-1,s) || !cameraNumber(zoom,3,z) || !cameraNumber(high,1,h)) return false;
    if(!strcmp(type,"capture")) r.capture=true;
    else if(strcmp(type,"preview")) return false;
    if(h && (!r.capture || s || z)) return false;
    if(mask && !cameraNumber(mask,4,m)) return false;
    if(m && (!r.capture || h)) return false;
    if(exposure && !cameraNumber(exposure,6,e)) return false;
    uint32_t cfg=64;
    if(config && (!cameraNumber(config,511,cfg) || !r.settings.load(cfg))) return false;
    r.style=s; r.zoom=z; r.high=h; r.mask=m; r.exposure=e; out=r; return true;
}
inline constexpr size_t cameraBodyLength(size_t jpegSize) {
    return 52+jpegSize+24*((jpegSize+1019)/1020);
}
}
