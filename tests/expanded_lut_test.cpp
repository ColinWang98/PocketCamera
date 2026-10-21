#include "expanded_lut.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>
using namespace pocket;
volatile unsigned checksum;
int main(){
    std::vector<uint8_t> table(ExpandedFilmLutBytes+2,0xa5);
    for(int style=17;style<StyleCount;++style){
        expandFilmLut(FilmLuts[style-17],table.data()+1);
        assert(table.front()==0xa5&&table.back()==0xa5);
        for(unsigned value=0;value<0x1000000;++value){
            Pixel p{uint8_t(value),uint8_t(value>>8),uint8_t(value>>16)};
            auto a=sampleFilmLut(FilmLuts[style-17],p),b=sampleExpandedFilmLut(table.data()+1,p);
            assert(a.r==b.r&&a.g==b.g&&a.b==b.b);
        }
    }
    double times[2];
    for(int expanded=0;expanded<2;++expanded){
        unsigned rng=7,sum=0;auto begin=std::chrono::steady_clock::now();
        for(int i=0;i<4000000;++i){
            rng=rng*1664525+1013904223;Pixel p{uint8_t(rng),uint8_t(rng>>8),uint8_t(rng>>16)};
            auto out=expanded?sampleExpandedFilmLut(table.data()+1,p):sampleFilmLut(FilmLuts[7],p);sum+=out.r+out.g+out.b;
        }
        checksum=sum;times[expanded]=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    }
    printf("PASS: all 16777216 RGB colors x %u LUTs match exactly; host %.3fs -> %.3fs (%.2fx). Table %u bytes.\n",unsigned(StyleCount-17),times[0],times[1],times[0]/times[1],unsigned(ExpandedFilmLutBytes));
}
