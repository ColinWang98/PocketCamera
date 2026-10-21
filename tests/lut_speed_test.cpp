#include "camera_core.h"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace pocket;
Pixel reference(const uint8_t (*lut)[3],Pixel p) {
    int values[3]={p.r*16,p.g*16,p.b*16},lo[3],fraction[3];
    for(int a=0;a<3;++a){lo[a]=std::min(values[a]/255,15);fraction[a]=values[a]-lo[a]*255;}
    auto blend=[](int a,int b,int f){return (a*(255-f)+b*f+127)/255;};
    int base=lo[0]+17*(lo[1]+17*lo[2]);Pixel out{};uint8_t* channels[]={&out.r,&out.g,&out.b};
    for(int c=0;c<3;++c){int rows[4];for(int z=0;z<2;++z)for(int y=0;y<2;++y){int i=base+y*17+z*17*17;rows[y+2*z]=blend(lut[i][c],lut[i+1][c],fraction[0]);}
        *channels[c]=blend(blend(rows[0],rows[1],fraction[1]),blend(rows[2],rows[3],fraction[1]),fraction[2]);}
    return out;
}
volatile unsigned checksum=0;
using Fn=Pixel(*)(const uint8_t (*)[3],Pixel);
double bench(Fn fn){auto start=std::chrono::steady_clock::now();unsigned sum=0,rng=7;
    for(int n=0;n<1200000;++n){rng=rng*1664525+1013904223;auto p=fn(FilmLuts[n&7],{uint8_t(rng),uint8_t(rng>>8),uint8_t(rng>>16)});sum+=p.r+p.g+p.b;}
    checksum=sum;return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();}
int main(){
    unsigned rng=19;
    for(int s=0;s<8;++s)for(int i=0;i<120000;++i){rng=rng*1664525+1013904223;Pixel p{uint8_t(rng),uint8_t(rng>>8),uint8_t(rng>>16)};
        auto a=reference(FilmLuts[s],p),b=sampleFilmLut(FilmLuts[s],p);assert(a.r==b.r&&a.g==b.g&&a.b==b.b);}
    for(int v=0;v<256;++v){int low=std::min(v*16/255,15);assert((v>>4)==low);assert(((v&15)*16+(v>>4))==v*16-low*255);}
    for(int a=0;a<256;++a)for(int b=0;b<256;++b)for(int f=0;f<256;++f){int q=a*255+(b-a)*f+127;assert(((q+1+(q>>8))>>8)==(a*(255-f)+b*f+127)/255);}
    double old=1e9,now=1e9;for(int i=0;i<3;++i){old=std::min(old,bench(reference));now=std::min(now,bench(sampleFilmLut));}
    printf("LUT exact equality: 960000 colors / 8 presets; all 16777216 blends. Host reference %.3fs optimized %.3fs (%.2fx).\n",old,now,old/now);fflush(stdout);
    assert(now<old*.95 && "LUT optimization must improve the host benchmark; hardware performance still requires measurement");
}
