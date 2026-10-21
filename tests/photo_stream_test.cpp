#include "PhotoJpegStream.h"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace pocket;
int polls=0,cancelAt=0;
bool poll(){return !(cancelAt && ++polls>=cancelAt);}
Pixel source(int x,int y,int w,int h){return {uint8_t(30+x*190/w),uint8_t(20+y*190/h),70};}
bool feed(PhotoJpegStream& stream,int w,int h){
    for(int y=0;y<h;y+=16) for(int x=0;x<w;x+=16){
        int tw=std::min(16,w-x),th=std::min(16,h-y);uint8_t tile[16*16*3];
        for(int yy=0;yy<th;++yy)for(int xx=0;xx<tw;++xx){auto p=source(x+xx,y+yy,w,h);int i=(yy*tw+xx)*3;tile[i]=p.r;tile[i+1]=p.g;tile[i+2]=p.b;}
        if(!stream.tile(x,y,tw,th,tile))return false;
    }return stream.finish();
}
bool sink(void* context,const uint8_t* bytes,size_t count) {
    auto& out=*static_cast<std::vector<uint8_t>*>(context);out.insert(out.end(),bytes,bytes+count);return true;
}
bool failSink(void*,const uint8_t*,size_t){return false;}
int main(int argc,char**argv){
    assert(argc==2);
    {
        std::vector<uint8_t> strip(320*16*3),reference(200000),streamed;
        PhotoJpegStream a(strip.data(),reference.data(),reference.size(),poll);
        assert(a.begin(320,240,{0,0,320,240},18,80)&&feed(a,320,240));
        PhotoJpegStream b(strip.data(),nullptr,reference.size(),poll,nullptr,sink,&streamed);
        assert(b.begin(320,240,{0,0,320,240},18,80)&&feed(b,320,240));
        assert(b.size()==a.size()&&streamed.size()==a.size()&&!memcmp(streamed.data(),reference.data(),a.size()));
        PhotoJpegStream c(strip.data(),nullptr,reference.size(),poll,nullptr,failSink,nullptr);
        bool started=c.begin(320,240,{0,0,320,240},18,80);assert(!started || !feed(c,320,240));
    }
    size_t qualitySizes[3];int qi=0;
    for(unsigned quality:{90u,80u,65u}) {
        std::vector<uint8_t> strip(320*16*3),jpeg(200000);
        PhotoJpegStream s(strip.data(),jpeg.data(),jpeg.size(),poll);
        assert(s.begin(320,240,{0,0,320,240},17,quality)&&feed(s,320,240));
        qualitySizes[qi++]=s.size();
    }
    assert(qualitySizes[0]>qualitySizes[1]&&qualitySizes[1]>qualitySizes[2]);
    for(int style=17;style<StyleCount;++style) {
        auto c=photoCrop(319,241,1,2);
        std::vector<uint8_t> strip(c.w*16*3),reference(200000),fast(200000),table(ExpandedFilmLutBytes);
        PhotoJpegStream a(strip.data(),reference.data(),reference.size(),poll);
        assert(a.begin(319,241,c,style)&&feed(a,319,241));
        PhotoJpegStream b(strip.data(),fast.data(),fast.size(),poll);
        assert(b.begin(319,241,c,style)&&b.prepareLut(table.data())&&feed(b,319,241));
        assert(a.size()==b.size()&&!memcmp(reference.data(),fast.data(),a.size()));
    }
    for(auto size:{std::pair<int,int>{2592,1944},{319,241}})for(int mask=0;mask<=4;++mask)for(int zoom:{0,3}){
        auto c=photoCrop(size.first,size.second,zoom,mask);
        assert(c.w>0 && c.h>0 && c.x>=0 && c.y>=0 && c.x+c.w<=size.first && c.y+c.h<=size.second);
        if(mask){const int n[]={0,4,3,16,1},d[]={0,3,2,9,1};assert(c.w*d[mask]==c.h*n[mask]);}
        std::vector<uint8_t> strip(size_t(c.w)*16*3),jpeg(2*1024*1024);
        PhotoJpegStream stream(strip.data(),jpeg.data(),jpeg.size(),poll);
        assert(stream.begin(size.first,size.second,c,0));assert(feed(stream,size.first,size.second));
        assert(stream.rows()==c.h && stream.size()>100);
        char path[512];snprintf(path,sizeof(path),"%s/%d-%d-z%d-m%d.jpg",argv[1],size.first,size.second,zoom,mask);
        FILE*f=fopen(path,"wb");assert(f);fwrite(jpeg.data(),1,stream.size(),f);fclose(f);
    }
    uint8_t strip[64*16*3],jpeg[8192],tile[16*16*3]{};
    {PhotoJpegStream s(strip,jpeg,700,poll);assert(s.begin(64,33,photoCrop(64,33,0,0),0));assert(!feed(s,64,33));assert(s.size()<=700);}
    {PhotoJpegStream s(strip,jpeg,sizeof(jpeg),poll);assert(!s.begin(64,33,{0,0,65,33},0));}
    {PhotoJpegStream s(strip,jpeg,sizeof(jpeg),poll);assert(s.begin(64,33,photoCrop(64,33,0,0),17));assert(!s.tile(16,0,16,16,tile));assert(!s.finish());}
    {PhotoJpegStream s(strip,jpeg,100,poll);bool ok=s.begin(64,33,photoCrop(64,33,0,0),0);assert(!ok || !feed(s,64,33));assert(s.size()<=100);}
    {PhotoJpegStream s(strip,jpeg,sizeof(jpeg),poll);assert(s.begin(64,33,photoCrop(64,33,0,0),17));polls=0;cancelAt=3;assert(!feed(s,64,33));assert(!s.finish());cancelAt=0;}
    {PhotoJpegStream s(strip,jpeg,sizeof(jpeg),poll);assert(s.begin(64,33,photoCrop(64,33,0,0),0));assert(!s.finish());}
}
