#pragma once
#include "camera_core.h"

namespace pocket {
constexpr size_t ExpandedFilmLutBytes=256*17*17*3;
inline int expandedLutBlend(int a,int b,int fraction) {
    int n=(a<<8)-a+(b-a)*fraction+127;
    return (n+1+(n>>8))>>8;
}
// Precompute the exact first interpolation, including its original /255 rounding.
inline void expandFilmLut(const uint8_t (*source)[3],uint8_t* table) {
    for(int b=0;b<17;++b) for(int g=0;g<17;++g) for(int r=0;r<256;++r) {
        int index=(r>>4)+17*(g+17*b),fraction=((r&15)<<4)+(r>>4);
        auto out=table+3*(r+256*(g+17*b));
        for(int c=0;c<3;++c) out[c]=expandedLutBlend(source[index][c],source[index+1][c],fraction);
    }
}
inline Pixel sampleExpandedFilmLut(const uint8_t* table,Pixel p) {
    auto base=table+3*(p.r+256*((p.g>>4)+17*(p.b>>4)));
    int green=((p.g&15)<<4)+(p.g>>4),blue=((p.b&15)<<4)+(p.b>>4);
    Pixel out;uint8_t* channels[]={&out.r,&out.g,&out.b};
    for(int c=0;c<3;++c) {
        int low=expandedLutBlend(base[c],base[c+256*3],green);
        int high=expandedLutBlend(base[c+256*17*3],base[c+256*18*3],green);
        *channels[c]=expandedLutBlend(low,high,blue);
    }
    return out;
}
}
