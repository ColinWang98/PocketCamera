#pragma once
#include "camera_core.h"

namespace pocket {
// Integer multiples preserve the selected ratio in the saved JPEG dimensions.
inline Crop photoCrop(int width,int height,int zoom,int mask) {
    auto crop=centerCrop(width,height,zoom);
    constexpr int num[]={0,4,3,16,1},den[]={1,3,2,9,1};
    if(mask<1 || mask>4) return crop;
    int units=std::min(crop.w/num[mask],crop.h/den[mask]);
    int w=units*num[mask],h=units*den[mask];
    return {crop.x+(crop.w-w)/2,crop.y+(crop.h-h)/2,w,h};
}
}
