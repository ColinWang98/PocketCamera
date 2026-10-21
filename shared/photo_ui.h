#pragma once
#include <cstdint>
#include "camera_gui.h"
namespace pocket {
constexpr const char* PhotoMaskNames[]={"OFF","4:3","3:2","16:9","1:1"};
constexpr uint8_t SelfTimerSeconds[]={0,2,10};
class PhotoCountdown {
    uint32_t started=0,duration=0;
    int shown=-1;
    bool running=false;
public:
    void start(uint32_t now,unsigned seconds) { started=now;duration=seconds*1000;shown=-1;running=duration!=0; }
    void cancel() { running=false; }
    bool active() const { return running; }
    unsigned remaining(uint32_t now) const {
        uint32_t elapsed=now-started;
        return !running||elapsed>=duration?0:(duration-elapsed+999)/1000;
    }
    int poll(uint32_t now) {
        if(!running) return -1;
        int left=remaining(now);
        if(!left) running=false;
        if(left==shown) return -1;
        shown=left;return left;
    }
};
struct PhotoRect { int x,y,w,h; };
inline PhotoRect photoFrame(PhotoRect image,int mask) {
    constexpr int num[]={0,4,3,16,1},den[]={1,3,2,9,1};
    if(mask<1||mask>4) return image;
    PhotoRect result=image;
    if(image.w*den[mask]>image.h*num[mask]) result.w=image.h*num[mask]/den[mask];
    else result.h=image.w*den[mask]/num[mask];
    result.x+=(image.w-result.w)/2;result.y+=(image.h-result.h)/2;
    return result;
}
inline PhotoRect galleryTile(int index) { return {2+(index%4)*60,21+(index/4)*49,56,43}; }
inline bool photoReviewActive(uint32_t now,uint32_t start) { return now-start<2000; }
template<typename Canvas> void drawPhotoComposition(Canvas& c,PhotoRect image,int mask,bool grid) {
    PhotoRect frame=photoFrame(image,mask);
    if(mask) {
        if(frame.y>image.y) c.fillRect(image.x,image.y,image.w,frame.y-image.y,0);
        if(frame.y+frame.h<image.y+image.h) c.fillRect(image.x,frame.y+frame.h,image.w,image.y+image.h-frame.y-frame.h,0);
        if(frame.x>image.x) c.fillRect(image.x,frame.y,frame.x-image.x,frame.h,0);
        if(frame.x+frame.w<image.x+image.w) c.fillRect(frame.x+frame.w,frame.y,image.x+image.w-frame.x-frame.w,frame.h,0);
        c.drawRect(frame.x,frame.y,frame.w,frame.h,CameraGuiMuted);
    }
    if(grid) for(int i=1;i<3;++i) {
        int x=frame.x+frame.w*i/3,y=frame.y+frame.h*i/3;
        c.drawLine(x,frame.y,x,frame.y+frame.h-1,CameraGuiMuted);
        c.drawLine(frame.x,y,frame.x+frame.w-1,y,CameraGuiMuted);
    }
}
template<typename Canvas> void drawSelfTimer(Canvas& c,unsigned seconds,int x=60,int y=46) {
    if(!seconds) return;
    char value[4];std::snprintf(value,sizeof(value),"%u",seconds);
    c.fillRect(x,y,40,34,CameraGuiBackground);
    c.setTextSize(3);c.setTextColor(CameraGuiText,CameraGuiBackground);
    c.setCursor(x+(seconds>=10?2:11),y+5);c.print(value);c.setTextSize(1);
}
}
