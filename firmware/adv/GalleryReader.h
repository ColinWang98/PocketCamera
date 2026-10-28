#pragma once
#include "../../third_party/tjpgd/resume.h"
#include <SD.h>
#include "photo_ui.h"
#include "photo_crop.h"

// Main-loop only. Workspace is borrowed above the transport's 8 KiB buffer.
class GalleryReader {
    lgfxJdec jd{};PocketJpegCursor cursor{};File file;
    String path;uint8_t* work=nullptr;uint16_t* pixels=nullptr;
    pocket::Crop crop{};pocket::PhotoRect box{};
    int width=0,height=0;uint32_t sourceBytes=0,signature=0;
    bool thumbnail=false,running=false,cacheWrite=false;
    static uint32_t input(void* context,uint8_t* bytes,uint32_t count) {
        auto& self=*static_cast<GalleryReader*>(context);
        if(bytes)return self.file.read(bytes,count);
        auto at=self.file.position();return self.file.seek(at+count)?count:0;
    }
    static uint32_t output(void* context,void* bitmap,JRECT* r) {
        auto& self=*static_cast<GalleryReader*>(context);auto& c=self.crop;
        int scale=1<<self.jd.scale,w=self.width,h=self.height;
        int x0=std::max(0,(int(r->left)*scale-c.x)*w/c.w);
        int y0=std::max(0,(int(r->top)*scale-c.y)*h/c.h);
        int x1=std::min(w,((int(r->right)+1)*scale-c.x)*w/c.w+1);
        int y1=std::min(h,((int(r->bottom)+1)*scale-c.y)*h/c.h+1);
        const auto* rgb=static_cast<const uint8_t*>(bitmap);
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x) {
            int sx=(c.x+x*c.w/w)/scale,sy=(c.y+y*c.h/h)/scale;
            if(sx<int(r->left)||sx>int(r->right)||sy<int(r->top)||sy>int(r->bottom))continue;
            auto p=rgb+((sy-r->top)*(r->right-r->left+1)+sx-r->left)*3;
            uint16_t color=(uint16_t(p[0]>>3)<<11)|(uint16_t(p[1]>>2)<<5)|(p[2]>>3);
            if(self.thumbnail)self.pixels[y*w+x]=color;
            else screen.drawPixel(self.box.x+x,self.box.y+y,color);
        }
        return 1;
    }
    void paintCache() {
        int w=box.w,h=std::max(1,box.w*height/width);
        if(h>box.h){h=box.h;w=std::max(1,box.h*width/height);}
        int left=box.x+(box.w-w)/2,top=box.y+(box.h-h)/2;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)screen.drawPixel(left+x,top+y,pixels[(y*height/h)*width+x*width/w]);
    }
public:
    bool active() const {return running||cacheWrite;}
    void cancel() {file.close();running=cacheWrite=false;path="";}
    bool begin(const String& name,pocket::PhotoRect destination,pocket::Crop requested,bool thumb,uint32_t recipe,uint8_t* scratch) {
        cancel();if(!scratch)return false;
        path=name;box=destination;thumbnail=thumb;work=scratch;pixels=reinterpret_cast<uint16_t*>(scratch+4096);
        file=SD.open(path);if(!file)return false;sourceBytes=file.size();signature=recipe^uint32_t(file.getLastWrite());
        screen.fillRect(box.x,box.y,box.w,box.h,TFT_BLACK);
        if(thumbnail && SD.exists(path+".thumb")) {
            File cached=SD.open(path+".thumb");uint32_t head[6]{};
            bool ok=cached && cached.read(reinterpret_cast<uint8_t*>(head),sizeof(head))==sizeof(head);
            width=head[3]&0xffff;height=head[3]>>16;
            size_t bytes=size_t(width)*height*2;
            ok=ok && head[0]==0x32544850 && head[1]==sourceBytes && head[2]==signature && width>0 && height>0 && width<=64 && height<=64 && cached.size()==sizeof(head)+bytes;
            ok=ok && cached.read(reinterpret_cast<uint8_t*>(pixels),bytes)==int(bytes) && pocket::crc32(reinterpret_cast<uint8_t*>(pixels),bytes)==head[4] && pocket::crc32(reinterpret_cast<uint8_t*>(head),20)==head[5];
            cached.close();if(ok){file.close();paintCache();return true;}
        }
        if(lgfx_jd_prepare(&jd,input,work,4096,this)!=JDR_OK){cancel();return false;}
        crop=requested.w>0?requested:pocket::Crop{0,0,jd.width,jd.height};
        if(crop.x<0||crop.y<0||crop.w<=0||crop.h<=0||crop.x+crop.w>jd.width||crop.y+crop.h>jd.height){cancel();return false;}
        int maxW=thumb?64:box.w,maxH=thumb?64:box.h;
        width=maxW;height=std::max(1,maxW*crop.h/crop.w);
        if(height>maxH){height=maxH;width=std::max(1,maxH*crop.w/crop.h);}
        if(!thumb){box.x+=(box.w-width)/2;box.y+=(box.h-height)/2;}
        else memset(pixels,0,size_t(width)*height*2);
        unsigned scale=0;while(scale<3 && (crop.w>>(scale+1))>=width && (crop.h>>(scale+1))>=height)++scale;
        running=pocket_jd_start(&jd,&cursor,scale)==JDR_OK;return running;
    }
    bool step() {
        if(cacheWrite) {
            cacheWrite=false;String temp=path+".thumb.part";SD.remove(temp);File out=SD.open(temp,FILE_WRITE);
            uint32_t head[6]={0x32544850,sourceBytes,signature,uint32_t(width)|(uint32_t(height)<<16),pocket::crc32(reinterpret_cast<uint8_t*>(pixels),size_t(width)*height*2),0};
            head[5]=pocket::crc32(reinterpret_cast<uint8_t*>(head),20);
            bool ok=out && out.write(reinterpret_cast<uint8_t*>(head),sizeof(head))==sizeof(head) && out.write(reinterpret_cast<uint8_t*>(pixels),size_t(width)*height*2)==size_t(width)*height*2;
            out.close();if(ok){SD.remove(path+".thumb");SD.rename(temp,path+".thumb");}return true;
        }
        if(!running)return true;
        if(pocket_jd_step(&jd,&cursor,output)!=JDR_OK){cancel();return false;}
        if(cursor.y>=jd.height){file.close();running=false;if(thumbnail){paintCache();cacheWrite=true;}}
        return true;
    }
};
