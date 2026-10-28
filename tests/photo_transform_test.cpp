#include "photo_transform.h"
#include <cassert>
#include <vector>
using namespace pocket;
int main(){
    std::vector<uint8_t> expanded(ExpandedFilmLutBytes),compact(17*17*17*3);
    for(int style=0;style<StyleCount;++style){
        if(style>=17){expandFilmLut(FilmLuts[style-17],expanded.data());memcpy(compact.data(),FilmLuts[style-17],compact.size());}
        auto row=photoRow(style);
        for(int r=0;r<256;++r)for(int g=0;g<256;++g)for(int b:{0,1,15,16,127,128,254,255}){
            uint8_t in[3]={uint8_t(r),uint8_t(g),uint8_t(b)},out[3];auto ref=film({in[0],in[1],in[2]},style);
            row(in,out,1,nullptr);assert(out[0]==ref.r&&out[1]==ref.g&&out[2]==ref.b);
            if(style>=17){expandedFilmRow(in,out,1,expanded.data());assert(out[0]==ref.r&&out[1]==ref.g&&out[2]==ref.b);
                compactFilmRow(in,out,1,compact.data());assert(out[0]==ref.r&&out[1]==ref.g&&out[2]==ref.b);}
        }
    }
}
