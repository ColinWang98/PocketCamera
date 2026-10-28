#pragma once
#include "photo_crop.h"
#include "photo_transform.h"
#include "jpge.h"

namespace pocket {
// TJpgDec emits RGB MCU tiles in raster order, at most 16 rows high.
// Only one cropped strip is retained; jpge consumes its scanlines in order.
class PhotoJpegStream : public jpge::output_stream {
    uint8_t* strip;
    uint8_t* output;
    uint8_t* lut=nullptr;
    size_t capacity,used=0;
    bool (*poll)();
    uint32_t (*clock)();
    bool (*writer)(void*,const uint8_t*,size_t);
    void* writerContext;
    uint32_t filterUs=0,encodeUs=0,writerUs=0;
    PhotoRow transform=fixedFilmRow<0>;
    jpge::jpeg_encoder encoder;
    Crop crop{};
    int width=0,height=0,nextX=0,nextY=0,stripHeight=0,encodedRows=0;
    uint8_t style=0;
    bool good=false,finished=false;
public:
    PhotoJpegStream(uint8_t* pixels,uint8_t* jpeg,size_t limit,bool (*keepGoing)(),uint32_t (*clockUs)()=nullptr,
                    bool (*write)(void*,const uint8_t*,size_t)=nullptr,void* context=nullptr)
        :strip(pixels),output(jpeg),capacity(limit),poll(keepGoing),clock(clockUs),writer(write),writerContext(context) {}
    uint32_t now() const {return clock?clock():0;}
    uint32_t filterMicros() const {return filterUs;}
    uint32_t encodeMicros() const {return encodeUs;}
    uint32_t writerMicros() const {return writerUs;}
    uint32_t encodeCpuMicros() const {return encodeUs-writerUs;}
    bool begin(int w,int h,Crop area,uint8_t profile,unsigned quality=90) {
        width=w;height=h;crop=area;style=profile;transform=photoRow(style);
        if(!strip || (!output && !writer) || w<=0 || h<=0 || crop.x<0 || crop.y<0 || crop.w<=0 || crop.h<=0 ||
           crop.x+crop.w>w || crop.y+crop.h>h || !poll()) return false;
        jpge::params params;params.m_quality=quality;
        good=true;
        uint32_t started=now();
        if(!encoder.init(this,crop.w,crop.h,3,params)) good=false;
        encodeUs+=now()-started;
        return good;
    }
    // Call only after begin: the encoder's essential buffers take priority.
    bool prepareLut(uint8_t* memory) {
        if(!good || !poll()) return false;
        lut=style>=17 && style<StyleCount?memory:nullptr;
        if(lut) {
            transform=expandedFilmRow;
            uint32_t started=now();expandFilmLut(FilmLuts[style-17],lut);filterUs+=now()-started;
        }
        return poll();
    }
    bool prepareCompactLut(uint8_t* memory) {
        if(!good || !poll() || !memory || style<17 || style>=StyleCount)return false;
        uint32_t started=now();memcpy(memory,FilmLuts[style-17],17*17*17*3);
        lut=memory;transform=compactFilmRow;filterUs+=now()-started;return poll();
    }
    bool put_buf(const void* bytes,int count) override {
        if(!good || count<0 || size_t(count)>capacity-used || !poll()) {good=false;return false;}
        if(count) {
            if(writer) {uint32_t started=now();bool ok=writer(writerContext,static_cast<const uint8_t*>(bytes),size_t(count));writerUs+=now()-started;if(!ok){good=false;return false;}}
            else memcpy(output+used,bytes,count);
            used+=size_t(count);
        }
        return true;
    }
    jpge::uint get_size() const override {return jpge::uint(used);}
    size_t size() const {return used;}
    int rows() const {return encodedRows;}
    bool tile(int x,int y,int w,int h,const uint8_t* rgb) {
        if(!good || finished || !poll() || !rgb || x!=nextX || y!=nextY ||
           w<=0 || h<=0 || h>16 || x+w>width || y+h>height) {good=false;return false;}
        if(!x) stripHeight=h;
        if(h!=stripHeight) {good=false;return false;}
        int left=std::max(x,crop.x),right=std::min(x+w,crop.x+crop.w);
        int top=std::max(y,crop.y),bottom=std::min(y+h,crop.y+crop.h);
        uint32_t started=now();
        if(right>left)for(int yy=top;yy<bottom;++yy) {
            const auto src=rgb+((yy-y)*w+left-x)*3;
            auto dst=strip+((yy-y)*crop.w+left-crop.x)*3;
            transform(src,dst,size_t(right-left),lut);
        }
        filterUs+=now()-started;
        nextX=x+w;
        if(nextX==width) {
            for(int yy=top;yy<bottom;++yy) {
                if(!poll()) {good=false;return false;}
                started=now();bool encoded=encoder.process_scanline(strip+(yy-y)*crop.w*3);encodeUs+=now()-started;
                if(!encoded) {good=false;return false;}
                ++encodedRows;
            }
            nextX=0;nextY+=h;
        }
        return true;
    }
    bool finish() {
        if(!good || finished || nextX || nextY!=height || encodedRows!=crop.h || !poll()) {good=false;return false;}
        uint32_t started=now();good=encoder.process_scanline(nullptr) && good;encodeUs+=now()-started;
        finished=true;
        return good;
    }
};
}
