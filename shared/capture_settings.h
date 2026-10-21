#pragma once
#include <cstdint>
namespace pocket {
struct CaptureSettings {
    uint16_t bits=72; // Auto WB, normal photo JPEG, low preview JPEG, normal orientation.
    bool load(unsigned value) {
        if(value>=512 || (value&7)>4 || ((value>>3)&3)>2 || ((value>>5)&3)>2) return false;
        bits=value;return true;
    }
    unsigned wb() const {return bits&7;}
    unsigned photoQuality() const {return (bits>>3)&3;}
    unsigned previewQuality() const {return (bits>>5)&3;}
    bool mirror() const {return bits&128;}
    bool flip() const {return bits&256;}
    void adjust(int row,int delta) {
        const unsigned shifts[]={0,5,3,7,8},counts[]={5,3,3,2,2},masks[]={7,3,3,1,1};
        unsigned shift=shifts[row],mask=masks[row];
        int v=int((bits>>shift)&mask);v=(v+(delta>0?1:-1)+counts[row])%counts[row];
        bits=(bits&~(mask<<shift))|(unsigned(v)<<shift);
    }
};
inline unsigned jpegQuality(unsigned option) {const unsigned q[]={90,80,65};return q[option];}
}
