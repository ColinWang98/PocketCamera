#include "photo_progress.h"
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <string>
using namespace pocket;
struct Canvas {
    std::string text;int bar=-1;
    void fillRect(int x,int,int w,int,uint16_t){if(x==20)bar=w;}
    void drawRect(int,int,int,int,uint16_t){}void setTextSize(int){}void setTextColor(uint16_t,uint16_t){}void setCursor(int,int){}
    void print(const char*s){text+=s;}void printf(const char* format,...){char b[256];va_list a;va_start(a,format);vsnprintf(b,sizeof(b),format,a);va_end(a);text+=b;}
};
int main(){
    PhotoProgress a;a.stage=PhotoStage::Process;a.percent=37;a.decodeMs=1234;a.filterMs=9876;a.encodeMs=456;
    uint8_t bytes[PhotoProgressBytes];encodePhotoProgress(bytes,a);PhotoProgress b;
    assert(decodePhotoProgress(bytes,sizeof(bytes),b));assert(b.stage==a.stage&&b.percent==37&&b.decodeMs==1234&&b.filterMs==9876&&b.encodeMs==456);
    assert(!decodePhotoProgress(bytes,sizeof(bytes)-1,b));bytes[0]=99;assert(!decodePhotoProgress(bytes,sizeof(bytes),b));
    encodePhotoProgress(bytes,a);bytes[1]=101;assert(!decodePhotoProgress(bytes,sizeof(bytes),b));bytes[1]=255;assert(decodePhotoProgress(bytes,sizeof(bytes),b));
    auto framed=packet(Type::Progress,7,bytes,sizeof(bytes));Reader reader;int packets=0;
    for(auto v:framed)if(reader.push(v)){++packets;assert(reader.id()==7&&reader.type()==Type::Progress);assert(decodePhotoProgress(reader.data(),reader.size(),b));}assert(packets==1);
    assert(photoPercent(0,100)==0&&photoPercent(50,100)==50&&photoPercent(100,100)==100&&photoPercent(5,0)==255);
    Canvas c;drawPhotoProgress(c,a,true,1200,20000);assert(c.bar==74&&c.text.find("37%")!=std::string::npos&&c.text.find("Decode 1.2s")!=std::string::npos&&c.text.find("Filter 9.8s")!=std::string::npos&&c.text.find("TX+SD  1.2s")!=std::string::npos);
    c={};a.percent=255;drawPhotoProgress(c,a,false,0,300);assert(c.bar==-1&&c.text.find("...")!=std::string::npos);
    puts("PASS: progress packet CRC, stages, times, invalid/truncated payloads and unknown percentage");
}
