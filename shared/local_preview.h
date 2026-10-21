#pragma once
#include "camera_core.h"
namespace pocket {
constexpr size_t PreviewLutBytes=17*17*17*3;
inline uint8_t* previewLutStorage(uint8_t* buffer,size_t capacity) {
    return buffer && capacity>=2*PreviewLutBytes?buffer+capacity-PreviewLutBytes:nullptr;
}
inline bool localPreviewStyle(int style) {return style>=17 && style<StyleCount;}
// M5GFX's 16-bit sprite stores byte-swapped RGB565 (swap565_t).
inline uint16_t localPreviewPixel(const uint8_t (*lut)[3],uint16_t stored) {
    unsigned rgb=uint16_t(stored<<8|stored>>8);
    Pixel p{uint8_t(((rgb>>11)&31)*255/31),uint8_t(((rgb>>5)&63)*255/63),uint8_t((rgb&31)*255/31)};
    auto out=sampleFilmLut(lut,p);
    unsigned value=((out.r>>3)<<11)|((out.g>>2)<<5)|(out.b>>3);
    return uint16_t(value<<8|value>>8);
}
inline void filterPreviewPixels(uint16_t* pixels,int width,int height,int x,int y,int w,int h,const uint8_t (*lut)[3]) {
    int right=std::min(width,x+w),bottom=std::min(height,y+h);
    for(int row=std::max(0,y);row<bottom;row++) for(int col=std::max(0,x);col<right;col++) {
        auto& pixel=pixels[row*width+col];pixel=localPreviewPixel(lut,pixel);
    }
}
}
