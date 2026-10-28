#pragma once
#include "expanded_lut.h"
namespace pocket {
using PhotoRow=void(*)(const uint8_t*,uint8_t*,size_t,const uint8_t*);
template<int Style> inline void fixedFilmRow(const uint8_t* src,uint8_t* dst,size_t count,const uint8_t*) {
    for(size_t i=0;i<count;++i,src+=3,dst+=3){auto p=film({src[0],src[1],src[2]},Style);dst[0]=p.r;dst[1]=p.g;dst[2]=p.b;}
}
inline void expandedFilmRow(const uint8_t* src,uint8_t* dst,size_t count,const uint8_t* lut) {
    for(size_t i=0;i<count;++i,src+=3,dst+=3){auto p=sampleExpandedFilmLut(lut,{src[0],src[1],src[2]});dst[0]=p.r;dst[1]=p.g;dst[2]=p.b;}
}
inline void compactFilmRow(const uint8_t* src,uint8_t* dst,size_t count,const uint8_t* lut) {
    for(size_t i=0;i<count;++i,src+=3,dst+=3){auto p=sampleFilmLut(reinterpret_cast<const uint8_t(*)[3]>(lut),{src[0],src[1],src[2]});dst[0]=p.r;dst[1]=p.g;dst[2]=p.b;}
}
inline PhotoRow photoRow(unsigned style) {
    static const PhotoRow rows[]={fixedFilmRow<0>,fixedFilmRow<1>,fixedFilmRow<2>,fixedFilmRow<3>,fixedFilmRow<4>,fixedFilmRow<5>,fixedFilmRow<6>,fixedFilmRow<7>,fixedFilmRow<8>,fixedFilmRow<9>,fixedFilmRow<10>,fixedFilmRow<11>,fixedFilmRow<12>,fixedFilmRow<13>,fixedFilmRow<14>,fixedFilmRow<15>,fixedFilmRow<16>,fixedFilmRow<17>,fixedFilmRow<18>,fixedFilmRow<19>,fixedFilmRow<20>,fixedFilmRow<21>,fixedFilmRow<22>,fixedFilmRow<23>,fixedFilmRow<24>,fixedFilmRow<25>,fixedFilmRow<26>,fixedFilmRow<27>,fixedFilmRow<28>};
    return rows[style<StyleCount?style:0];
}
}
