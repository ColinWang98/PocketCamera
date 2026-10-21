#include "camera_core.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace pocket;
static bool same(Pixel a,Pixel b) { return a.r==b.r&&a.g==b.g&&a.b==b.b; }
int main() {
    assert(StyleCount==29);
    const char* names[]={"K-P160","K-P400","K-P800","K-Ektar","K-K25","K-K64","K-TriX","K-TMax","F-Sup400","F-Acros","G-Pos2","G-Neg2"};
    const Pixel colors[]={{0,0,0},{255,255,255},{32,32,32},{128,128,128},{220,220,220},{210,80,45},{40,160,210},{100,180,60},{180,125,110}};
    for(int s=13;s<=16;++s) assert(isGameBoyStyle(s));
    for(int s=17;s<StyleCount;++s) {
        assert(!isGameBoyStyle(s));
        assert(!std::strcmp(StyleNames[s],names[s-17])&&std::strlen(StyleNames[s])<=8);
        int changed=0;
        for(auto p:colors) changed+=!same(p,film(p,s));
        assert(changed>=5);
        for(int other=0;other<s;++other) {
            if(isGameBoyStyle(other)) continue;
            int different=0;
            for(auto p:colors) different+=!same(film(p,s),film(p,other));
            assert(different>=4);
        }
    }
    uint8_t identity[17*17*17][3];
    for(int b=0;b<17;++b) for(int g=0;g<17;++g) for(int r=0;r<17;++r) {
        int i=r+17*(g+17*b);
        identity[i][0]=(r*255+8)/16;
        identity[i][1]=(g*255+8)/16;
        identity[i][2]=(b*255+8)/16;
    }
    for(int v=0;v<256;++v) {
        Pixel p{uint8_t(v),uint8_t(255-v),uint8_t(v*37%256)};
        auto result=sampleFilmLut(identity,p);
        assert(std::abs(int(result.r)-p.r)<=1&&std::abs(int(result.g)-p.g)<=1&&std::abs(int(result.b)-p.b)<=1);
    }
    for(int s=17;s<StyleCount;++s) {
        auto black=film({0,0,0},s),white=film({255,255,255},s);
        assert(same(black,{FilmLuts[s-17][0][0],FilmLuts[s-17][0][1],FilmLuts[s-17][0][2]}));
        assert(same(white,{FilmLuts[s-17][4912][0],FilmLuts[s-17][4912][1],FilmLuts[s-17][4912][2]}));
    }
    for(int s=23;s<25;++s) for(auto input:colors) {
        auto p=film(input,s); assert(p.r==p.g&&p.g==p.b);
    }
    for(auto input:colors) {auto p=film(input,26);assert(p.r==p.g&&p.g==p.b);}
    puts("PASS: 12 distinct LUTs, legacy IDs, RGB identity/axis ordering, endpoints and monochrome");
}
