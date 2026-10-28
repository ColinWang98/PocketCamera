#include <Arduino.h>
#include <esp_camera.h>
#include "cam_hal.h"
#include <img_converters.h>
#include <esp_heap_caps.h>
#include <WiFi.h>
#include <WebServer.h>
#include <lwip/sockets.h>
#include <errno.h>
#include "camera_core.h"
#include "wifi_config.h"
#include "esp_jpg_decode.h"
#include "PhotoJpegStream.h"
#include "photo_progress.h"
#include "fx_job.h"

using namespace pocket;
static_assert(PY260_JPEG_FRAME_BUFFER_BYTES>=CameraMaxTransferJpeg,"PY260 upload buffer must cover transport limit");
WebServer server(80);
String apSSID;
bool cameraOK=false;
framesize_t currentSize=FRAMESIZE_5MP;
int currentExposure=-1,currentConfig=-1,currentQuality=-1;
CaptureSettings retainedSettings;
camera_fb_t* retainedPhoto=nullptr;
uint32_t photoHeldAt=0;
bool responseStream=false;
uint32_t progressId=0,progressAt=0,networkWaitUs=0;
PhotoProgress photoProgress;
uint32_t previewCaptureUs=0,previewSendUs=0,previewLogAt=0;
bool sendPacket(WiFiClient& client,Type type,uint32_t id,const uint8_t* p,size_t n);

void error(uint32_t id,const char* message) {
    Serial.printf("Request %lu: %s\n",static_cast<unsigned long>(id),message);
    if(responseStream) {
        auto client=server.client();sendPacket(client,Type::Error,id,reinterpret_cast<const uint8_t*>(message),strlen(message));client.stop();return;
    }
    server.send(500,"text/plain",message);
}
// Use nonblocking socket writes so a stalled/disconnected ADV cannot hold a frame indefinitely.
bool writeAll(WiFiClient& client,const uint8_t* data,size_t size) {
    uint32_t progressed=millis();
    while(size && client.connected()) {
        int n=::send(client.fd(),data,size,MSG_DONTWAIT);
        if(n>0) { data+=n; size-=n; progressed=millis(); continue; }
        if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) break;
        if(millis()-progressed>1500) break;
        uint32_t waitAt=micros();delay(1);networkWaitUs+=micros()-waitAt;
    }
    if(size) {Serial.printf("[camera-send] unsent=%u idle=%lu connected=%d errno=%d\n",unsigned(size),(unsigned long)(millis()-progressed),int(client.connected()),errno);client.stop();}
    return !size;
}
bool sendPacket(WiFiClient& client,Type type,uint32_t id,const uint8_t* p,size_t n) {
    if(n>MaxPayload) return false;
    uint8_t bytes[20+MaxPayload]{};
    memcpy(bytes,"CAM1",4);bytes[4]=uint8_t(type);put32(bytes+8,id);put32(bytes+12,n);
    if(n) memcpy(bytes+20,p,n);
    put32(bytes+16,~crcUpdate(crcUpdate(0xffffffffu,bytes,16),p,n));
    return writeAll(client,bytes,20+n);
}
void publishProgress(bool force=false) {
    if(!responseStream || (!force && millis()-progressAt<250)) return;
    progressAt=millis();uint8_t bytes[PhotoProgressBytes];encodePhotoProgress(bytes,photoProgress);
    auto client=server.client();sendPacket(client,Type::Progress,progressId,bytes,sizeof(bytes));
}
void photoPipelineProgress(uint8_t percent,uint32_t decodeUs,uint32_t filterUs,uint32_t encodeUs) {
    photoProgress.stage=PhotoStage::Process;photoProgress.percent=percent;
    photoProgress.decodeMs=decodeUs/1000;photoProgress.filterMs=filterUs/1000;photoProgress.encodeMs=encodeUs/1000;
    publishProgress();
}
void transfer(uint32_t id,const uint8_t* p,size_t size,uint16_t w,uint16_t h) {
    uint32_t sendAt=micros();
    if(!size || size>CameraMaxTransferJpeg) {
        Serial.printf("[jpeg-limit] id=%lu bytes=%u limit=%u size=%ux%u\n",(unsigned long)id,unsigned(size),unsigned(CameraMaxTransferJpeg),w,h);
        error(id,size?"JPEG exceeds transfer limit":"Camera returned empty JPEG"); return;
    }
    auto client=server.client();
    client.setTimeout(1); client.setNoDelay(true);
    if(responseStream) {photoProgress.stage=PhotoStage::Transfer;photoProgress.percent=0;publishProgress(true);}
    else {
        server.setContentLength(cameraBodyLength(size));
        server.sendHeader("Cache-Control","no-store");
        server.sendHeader("Connection","close");
        server.send(200,"application/octet-stream","");
    }
    uint8_t meta[8]; put32(meta,size); put16(meta+4,w); put16(meta+6,h);
    if(!sendPacket(client,Type::Start,id,meta,8)) return;
    uint8_t chunk[1024];
    for(size_t offset=0;offset<size;) {
        size_t count=std::min(size_t(1020),size-offset);
        put32(chunk,offset); memcpy(chunk+4,p+offset,count);
        if(!sendPacket(client,Type::Data,id,chunk,count+4)) return;
        offset+=count;
    }
    uint8_t checksum[4]; put32(checksum,crc32(p,size));
    sendPacket(client,Type::End,id,checksum,4);
    client.stop();
    previewSendUs=micros()-sendAt;
}
void cameraMemoryLog(const char* stage) {
    Serial.printf("[camera-memory] %s psram_free=%u psram_largest=%u internal_free=%u\n",stage,
        unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
        unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),
        unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
}
bool initCamera() {
    camera_config_t c{};
    c.ledc_channel=LEDC_CHANNEL_0; c.ledc_timer=LEDC_TIMER_0;
    c.pin_d0=6; c.pin_d1=15; c.pin_d2=16; c.pin_d3=7;
    c.pin_d4=5; c.pin_d5=10; c.pin_d6=4; c.pin_d7=13;
    c.pin_xclk=11; c.pin_pclk=12; c.pin_vsync=42; c.pin_href=18;
    c.pin_sccb_sda=17; c.pin_sccb_scl=41; c.pin_pwdn=-1; c.pin_reset=21;
    c.xclk_freq_hz=20000000; c.pixel_format=PIXFORMAT_JPEG;
    // PY260/MEGA_CCM uses quality enum 0=high, 1=normal, 2=low.
    c.frame_size=FRAMESIZE_5MP; c.jpeg_quality=0; c.fb_count=1;
    c.fb_location=CAMERA_FB_IN_PSRAM; c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
    cameraMemoryLog("init-before");
    bool ready=psramFound() && esp_camera_init(&c)==ESP_OK;
    cameraMemoryLog(ready?"init-ready":"init-failed");
    return ready;
}
bool ensureCamera() {
    if(cameraOK) return true;
    cameraOK=initCamera();
    currentSize=FRAMESIZE_INVALID;currentConfig=currentQuality=currentExposure=-1;
    return cameraOK;
}
bool clientCancelled() { return !server.client().connected(); }
bool photoKeepGoing() {
    static uint32_t yielded=0;
    if(millis()-yielded>=8) {delay(1);yielded=millis();}
    return !clientCancelled();
}
struct PhotoDecode {
    const uint8_t* source;
    size_t length;
    PhotoJpegStream& output;
    int width,height;
    uint32_t started=0,callbackUs=0;
    void (*report)(uint8_t,uint32_t,uint32_t,uint32_t);
    bool valid=true;
    PhotoDecode(const uint8_t* data,size_t size,PhotoJpegStream& stream,int w,int h,
                void (*progress)(uint8_t,uint32_t,uint32_t,uint32_t)=nullptr)
        :source(data),length(size),output(stream),width(w),height(h),started(stream.now()),report(progress) {}
    uint32_t decodeMicros() const {return output.now()-started-callbackUs;}
};
size_t photoRead(void* arg,size_t index,uint8_t* bytes,size_t count) {
    auto& context=*static_cast<PhotoDecode*>(arg);
    if(!context.valid || clientCancelled() || index>context.length) return 0;
    count=std::min(count,context.length-index);
    if(bytes && count) memcpy(bytes,context.source+index,count);
    return count;
}
bool photoWrite(void* arg,uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint8_t* rgb) {
    auto& context=*static_cast<PhotoDecode*>(arg);
    if(!context.valid || clientCancelled()) return false;
    if(!rgb) {
        // The vendor decoder ignores the return value of start/end notifications.
        context.valid=w==context.width && h==context.height;
        return context.valid;
    }
    uint32_t started=context.output.now();
    context.valid=context.output.tile(x,y,w,h,rgb);
    uint32_t finished=context.output.now();context.callbackUs+=finished-started;
    if(context.valid && context.report && x+w==context.width)
        context.report(uint8_t(uint32_t(y+h)*100/context.height),context.decodeMicros(),context.output.filterMicros(),context.output.encodeMicros());
    context.callbackUs+=context.output.now()-finished;
    return context.valid;
}
void fullResolutionEffect(uint32_t id,camera_fb_t* fb,uint8_t profile,uint8_t zoom,uint8_t mask,unsigned quality=90) {
    auto crop=photoCrop(fb->width,fb->height,zoom,mask);
    auto strip=static_cast<uint8_t*>(heap_caps_malloc(size_t(crop.w)*16*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto jpeg=static_cast<uint8_t*>(heap_caps_malloc(CameraMaxJpeg,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    uint8_t* lut=nullptr;
    bool ok=false;size_t length=0;
    if(strip && jpeg && !clientCancelled()) {
        PhotoJpegStream output(strip,jpeg,CameraMaxJpeg,photoKeepGoing,[]()->uint32_t{return micros();});
        if(output.begin(fb->width,fb->height,crop,profile,quality)) {
            if(profile>=17 && profile<StyleCount) {
                lut=static_cast<uint8_t*>(heap_caps_malloc(ExpandedFilmLutBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
                Serial.printf("[photo] expanded LUT=%u bytes\n",unsigned(lut?ExpandedFilmLutBytes:0));
            }
            // Start decode timing after preparation; its time belongs to Filter.
            bool prepared=output.prepareLut(lut);
            PhotoDecode context{fb->buf,fb->len,output,fb->width,fb->height,photoPipelineProgress};
            ok=prepared && esp_jpg_decode(fb->len,JPG_SCALE_NONE,photoRead,photoWrite,&context)==ESP_OK &&
               context.valid;
            uint32_t decodedUs=context.decodeMicros();
            if(ok) ok=output.finish();
            photoPipelineProgress(ok?100:photoProgress.percent,decodedUs,output.filterMicros(),output.encodeMicros());
            length=output.size();
        }
    }
    esp_camera_fb_return(fb);
    free(strip);
    free(lut);
    if(!clientCancelled()) {
        if(ok && length) transfer(id,jpeg,length,crop.w,crop.h);
        else error(id,"Full-size FX failed: decode, memory or JPEG limit");
    }
    free(jpeg);
}
void capture(uint32_t id,uint8_t profile,uint8_t zoom,bool high,bool photoEffect,uint8_t mask=0,uint8_t exposure=0,CaptureSettings settings={}) {
    uint32_t captureAt=micros();
    if(clientCancelled()) return;
    if(!cameraOK) { error(id,"PY260 init failed; check power/driver"); return; }
    if(high && (profile || zoom || mask)) { error(id,"5MP style/zoom not available"); return; }
    if(photoEffect && !retainedPhoto) {
        if(responseStream) error(id,"No retained exposure; capture original first");
        else server.send(409,"text/plain","No retained exposure; capture original first");return;
    }
    if(retainedPhoto && !photoEffect) { esp_camera_fb_return(retainedPhoto); retainedPhoto=nullptr; }
    if(photoEffect) settings=retainedSettings;
    auto sensor=esp_camera_sensor_get();
    framesize_t wanted=high?FRAMESIZE_5MP:FRAMESIZE_QVGA;
    bool resolutionChanged=!photoEffect && currentSize!=wanted;
    bool configChanged=!photoEffect && (resolutionChanged || currentConfig!=settings.bits);
    unsigned quality=high?settings.photoQuality():settings.previewQuality();
    bool qualityChanged=!photoEffect && (resolutionChanged || currentQuality!=int(quality));
    bool exposureChanged=!photoEffect && (resolutionChanged || currentExposure!=exposure);
    // Resolution writes may reset sensor controls. Apply every control afterwards,
    // and commit caches only after all writes and warm-up frames succeed.
    if(resolutionChanged) {
        auto previousSize=sensor->status.framesize;
        currentSize=FRAMESIZE_INVALID;currentConfig=currentQuality=currentExposure=-1;
        if(sensor->set_framesize(sensor,wanted)!=0) {
            sensor->status.framesize=previousSize;
            error(id,"Resolution switch failed"); return;
        }
    }
    if(configChanged) currentConfig=-1;
    if(qualityChanged) currentQuality=-1;
    if(exposureChanged) currentExposure=-1;
    if(configChanged && (sensor->set_wb_mode(sensor,settings.wb())!=0 ||
        sensor->set_hmirror(sensor,settings.mirror())!=0 || sensor->set_vflip(sensor,settings.flip())!=0)) {
        error(id,"Camera settings failed");return;
    }
    if(exposureChanged && sensor->set_exposure_ctrl(sensor,exposure)!=0) {
        error(id,"Exposure compensation failed");return;
    }
    if(qualityChanged && sensor->set_quality(sensor,quality)!=0) {
        error(id,"Quality switch failed");return;
    }
    if(resolutionChanged || exposureChanged || configChanged || qualityChanged) {
        for(int i=0;i<2;i++) {
            if(clientCancelled()) return;
            auto old=esp_camera_fb_get();
            if(!old) { if(!clientCancelled()) error(id,"Resolution warm-up failed"); return; }
            esp_camera_fb_return(old);
            if(clientCancelled()) return;
            delay(30);
        }
    }
    if(resolutionChanged) currentSize=wanted;
    if(exposureChanged) currentExposure=exposure;
    if(!photoEffect) {currentConfig=settings.bits;currentQuality=quality;}
    if(clientCancelled()) return;
    auto fb=photoEffect?retainedPhoto:esp_camera_fb_get();
    previewCaptureUs=micros()-captureAt;
    if(photoEffect) retainedPhoto=nullptr;
    if(clientCancelled()) { if(fb) esp_camera_fb_return(fb); return; }
    if(!fb || fb->format!=PIXFORMAT_JPEG) { if(fb) esp_camera_fb_return(fb); error(id,"Capture failed"); return; }
    if(high) {
        Serial.printf("[photo-source] bytes=%u size=%ux%u quality=%u soi=%d eoi=%d\n",unsigned(fb->len),fb->width,fb->height,quality,
            fb->len>=2 && fb->buf[0]==0xff && fb->buf[1]==0xd8,
            fb->len>=2 && fb->buf[fb->len-2]==0xff && fb->buf[fb->len-1]==0xd9);
        retainedPhoto=fb; retainedSettings=settings; photoHeldAt=millis();
        transfer(id,fb->buf,fb->len,fb->width,fb->height);
        photoHeldAt=millis(); return;
    }
    if(!profile && !zoom && !photoEffect) { transfer(id,fb->buf,fb->len,fb->width,fb->height); esp_camera_fb_return(fb); return; }
    if(photoEffect && !isGameBoyStyle(profile)) { fullResolutionEffect(id,fb,profile,zoom,mask,jpegQuality(settings.photoQuality()));return; }
    photoProgress.stage=PhotoStage::Decode;photoProgress.percent=255;publishProgress(true);uint32_t stageStarted=micros();
    // Vendor conversion functions use BGR byte order for PIXFORMAT_RGB888.
    const int width=photoEffect?(fb->width+7)/8:fb->width;
    const int height=photoEffect?(fb->height+7)/8:fb->height;
    auto rgb=static_cast<uint8_t*>(heap_caps_malloc(width*height*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    bool decoded=false;
    if(rgb && photoEffect) {
        auto small=static_cast<uint8_t*>(heap_caps_malloc(width*height*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if(small && !clientCancelled() && jpg2rgb565(fb->buf,fb->len,small,JPG_SCALE_8X) && !clientCancelled()) {
            for(int i=0;i<width*height;i++) {
                uint16_t value=small[i*2]|uint16_t(small[i*2+1])<<8;
                rgb[i*3]=(value&31)*255/31;
                rgb[i*3+1]=((value>>5)&63)*255/63;
                rgb[i*3+2]=(value>>11)*255/31;
            }
            decoded=true;
        }
        free(small);
    } else if(rgb) decoded=fmt2rgb888(fb->buf,fb->len,PIXFORMAT_JPEG,rgb);
    photoProgress.decodeMs=(micros()-stageStarted)/1000;
    if(clientCancelled()) { free(rgb); esp_camera_fb_return(fb); return; }
    if(!decoded) {
        free(rgb); esp_camera_fb_return(fb); error(id,"JPEG decode failed"); return;
    }
    esp_camera_fb_return(fb);
    auto crop=centerCrop(width,height,zoom);
    photoProgress.stage=PhotoStage::Filter;publishProgress(true);stageStarted=micros();
    if(isGameBoyStyle(profile)) {
        auto gb=static_cast<uint8_t*>(heap_caps_malloc(128*112*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if(!gb || !renderGameBoy(rgb,width,height,zoom,gb,profile-GameBoyStyle)) {
            free(gb); free(rgb); error(id,"Game Boy conversion failed"); return;
        }
        free(rgb); rgb=gb; crop=photoCrop(128,112,0,photoEffect?mask:0);
        if(crop.x || crop.y || crop.w!=128 || crop.h!=112) {
            for(int y=0;y<crop.h;++y) memmove(rgb+y*crop.w*3,rgb+((y+crop.y)*128+crop.x)*3,crop.w*3);
        }
    } else {
        for(int y=0;y<crop.h;y++) for(int x=0;x<crop.w;x++) {
            size_t src=((y+crop.y)*width+x+crop.x)*3, dst=(y*crop.w+x)*3;
            auto p=film({rgb[src+2],rgb[src+1],rgb[src]},profile);
            rgb[dst]=p.b; rgb[dst+1]=p.g; rgb[dst+2]=p.r;
        }
    }
    if(clientCancelled()) { free(rgb); return; }
    photoProgress.filterMs=(micros()-stageStarted)/1000;photoProgress.stage=PhotoStage::Encode;publishProgress(true);stageStarted=micros();
    uint8_t* jpeg=nullptr; size_t length=0;
    bool encoded=fmt2jpg(rgb,crop.w*crop.h*3,crop.w,crop.h,PIXFORMAT_RGB888,photoEffect?jpegQuality(settings.photoQuality()):jpegQuality(settings.previewQuality()),&jpeg,&length);
    photoProgress.encodeMs=(micros()-stageStarted)/1000;
    free(rgb);
    if(clientCancelled()) { free(jpeg); return; }
    if(encoded && jpeg) transfer(id,jpeg,length,crop.w,crop.h);
    else error(id,"JPEG encode failed");
    free(jpeg);
}
bool authenticated() {
    if(server.header("X-Camera-Key")==CameraKey) return true;
    server.send(401,"text/plain","Camera authentication required"); return false;
}
void frameRequest() {
    responseStream=false;photoProgress={};
    if(!authenticated()) return;
    CameraRequest request;
    if(server.args()!=5+int(server.hasArg("mask"))+int(server.hasArg("ec"))+int(server.hasArg("cfg")) || !server.hasArg("id") || !server.hasArg("type") ||
       !server.hasArg("style") || !server.hasArg("zoom") || !server.hasArg("high") ||
       !parseCameraRequest(server.arg("id").c_str(),server.arg("type").c_str(),
                           server.arg("style").c_str(),server.arg("zoom").c_str(),
                           server.arg("high").c_str(),StyleCount,request,
                           server.hasArg("mask")?server.arg("mask").c_str():nullptr,
                           server.hasArg("ec")?server.arg("ec").c_str():nullptr,
                           server.hasArg("cfg")?server.arg("cfg").c_str():nullptr)) {
        server.send(400,"text/plain","Invalid frame parameters"); return;
    }
    if(!ensureCamera()) { server.send(503,"text/plain","PY260 initialization failed"); return; }
    if(request.capture && !request.high && server.header("X-Camera-Progress")=="1") {
        auto client=server.client();client.setNoDelay(true);
        const char header[]="HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
        if(!writeAll(client,reinterpret_cast<const uint8_t*>(header),sizeof(header)-1)) return;
        responseStream=true;progressId=request.id;publishProgress(true);
    }
    digitalWrite(14,HIGH);
    uint32_t frameAt=micros();previewCaptureUs=previewSendUs=0;
    capture(request.id,request.style,request.zoom,request.high,request.capture && !request.high,request.mask,request.exposure,request.settings);
    if(!request.capture && millis()-previewLogAt>=2000) {
        previewLogAt=millis();
        Serial.printf("[preview-cam] capture=%lu decode=%lu filter=%lu jpeg=%lu send=%lu total=%lu ms\n",
            (unsigned long)(previewCaptureUs/1000),(unsigned long)photoProgress.decodeMs,
            (unsigned long)photoProgress.filterMs,(unsigned long)photoProgress.encodeMs,
            (unsigned long)(previewSendUs/1000),(unsigned long)((micros()-frameAt)/1000));
    }
    if(responseStream) {auto client=server.client();client.stop();responseStream=false;}
    digitalWrite(14,LOW);
}
void lutRequest() {
    responseStream=false;
    if(!authenticated()) return;
    uint32_t id,style;
    if(server.args()!=2 || !cameraNumber(server.arg("id").c_str(),UINT32_MAX,id) || !id ||
       !cameraNumber(server.arg("style").c_str(),StyleCount-1,style) || style<17) {
        server.send(400,"text/plain","Invalid LUT request");return;
    }
    transfer(id,reinterpret_cast<const uint8_t*>(FilmLuts[style-17]),sizeof(FilmLuts[0]),17,17*17);
}

// Deferred output streams directly to the ADV without a complete JPEG output buffer.
class StreamImage {
    WiFiClient client;
    uint32_t id,offset=0,crc=0xffffffffu;
    size_t pending=0;
    uint8_t packetData[MaxPayload];
    bool good=true;
public:
    explicit StreamImage(uint32_t request):client(server.client()),id(request) {}
    bool begin(uint16_t w,uint16_t h) {
        uint8_t dimensions[4];put16(dimensions,w);put16(dimensions+2,h);
        good=sendPacket(client,Type::StreamStart,id,dimensions,sizeof(dimensions));return good;
    }
    bool flush() {
        if(!good || !client.connected()) return false;
        if(!pending) return true;
        put32(packetData,offset);
        good=sendPacket(client,Type::Data,id,packetData,pending+4);
        if(good) {offset+=pending;pending=0;}
        return good;
    }
    bool write(const uint8_t* data,size_t size) {
        if(!good || size>CameraMaxTransferJpeg-offset-pending) {good=false;return false;}
        while(size) {
            size_t count=std::min(size,MaxPayload-4-pending);
            memcpy(packetData+4+pending,data,count);crc=crcUpdate(crc,data,count);
            pending+=count;data+=count;size-=count;
            if(pending==MaxPayload-4 && !flush()) return false;
        }
        return good;
    }
    static bool sink(void* context,const uint8_t* data,size_t size) {
        return static_cast<StreamImage*>(context)->write(data,size);
    }
    bool finish() {
        if(!flush() || !offset) return false;
        uint8_t end[8];put32(end,offset);put32(end+4,~crc);
        good=sendPacket(client,Type::StreamEnd,id,end,sizeof(end));return good;
    }
    size_t size() const {return offset+pending;}
};

bool streamFullEffect(const FxJobRequest& job,const uint8_t* original,uint16_t width,uint16_t height,StreamImage& wire) {
    auto crop=photoCrop(width,height,job.zoom,job.mask);
    auto strip=static_cast<uint8_t*>(heap_caps_malloc(size_t(crop.w)*16*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    uint8_t* lut=nullptr;
    bool ok=false;
    if(strip && !clientCancelled() && wire.begin(crop.w,crop.h)) {
        PhotoJpegStream output(strip,nullptr,CameraMaxTransferJpeg,photoKeepGoing,[]()->uint32_t{return micros();},StreamImage::sink,&wire);
        if(output.begin(width,height,crop,job.style,jpegQuality(job.settings.photoQuality()))) {
            if(job.style>=17 && job.style<StyleCount)
                #ifdef POCKET_COMPACT_LUT_BENCH
                lut=static_cast<uint8_t*>(heap_caps_malloc(17*17*17*3,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
            bool prepared=job.style>=17?output.prepareCompactLut(lut):output.prepareLut(nullptr);
#else
                lut=static_cast<uint8_t*>(heap_caps_malloc(ExpandedFilmLutBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
            bool prepared=output.prepareLut(lut);
#endif
            PhotoDecode context{original,job.size,output,width,height,photoPipelineProgress};
            ok=prepared && esp_jpg_decode(job.size,JPG_SCALE_NONE,photoRead,photoWrite,&context)==ESP_OK && context.valid;
            uint32_t decodeUs=context.decodeMicros();
            if(ok) ok=output.finish();
            Serial.printf("[fx-cpu] decode_us=%lu filter_us=%lu encode_cpu_us=%lu writer_us=%lu (writer overlaps encode/response)\n",(unsigned long)decodeUs,(unsigned long)output.filterMicros(),(unsigned long)output.encodeCpuMicros(),(unsigned long)output.writerMicros());
            photoPipelineProgress(ok?100:photoProgress.percent,decodeUs,output.filterMicros(),output.encodeMicros());
        }
    }
    free(lut);free(strip);
    return ok && wire.finish();
}

struct GameBoyDecode {
    const uint8_t* source;size_t length;uint8_t* pixels;
    uint16_t width,height;bool valid=true;
    GameBoyDecode(const uint8_t* data,size_t size,uint8_t* output,uint16_t w,uint16_t h)
        :source(data),length(size),pixels(output),width(w),height(h) {}
};
size_t gameBoyRead(void* arg,size_t offset,uint8_t* bytes,size_t count) {
    auto& context=*static_cast<GameBoyDecode*>(arg);
    if(!context.valid || offset>context.length || !photoKeepGoing()) return 0;
    count=std::min(count,context.length-offset);
    if(bytes && count) memcpy(bytes,context.source+offset,count);
    return count;
}
bool gameBoyWrite(void* arg,uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint8_t* rgb) {
    auto& context=*static_cast<GameBoyDecode*>(arg);
    if(!context.valid || !photoKeepGoing()) return false;
    if(!rgb) {context.valid=w==context.width && h==context.height;return context.valid;}
    if(x+w>context.width || y+h>context.height) {context.valid=false;return false;}
    for(int yy=0;yy<h;++yy) for(int xx=0;xx<w;++xx) {
        const uint8_t* p=rgb+(yy*w+xx)*3;
        uint16_t value=((p[0]&0xf8)<<8)|((p[1]&0xfc)<<3)|(p[2]>>3);
        size_t offset=(size_t(y+yy)*context.width+x+xx)*2;
        context.pixels[offset]=value;context.pixels[offset+1]=value>>8;
    }
    return true;
}

bool streamGameBoy(const FxJobRequest& job,const uint8_t* original,uint16_t width,uint16_t height,StreamImage& wire) {
    int w=(width+7)/8,h=(height+7)/8;
    auto small=static_cast<uint8_t*>(heap_caps_malloc(size_t(w)*h*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto rgb=static_cast<uint8_t*>(heap_caps_malloc(size_t(w)*h*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto gb=static_cast<uint8_t*>(heap_caps_malloc(128*112*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    bool ok=false;uint32_t at=micros();
    photoProgress.stage=PhotoStage::Decode;publishProgress(true);
    GameBoyDecode context{original,job.size,small,uint16_t(w),uint16_t(h)};
    if(small && rgb && gb && photoKeepGoing() &&
       esp_jpg_decode(job.size,JPG_SCALE_8X,gameBoyRead,gameBoyWrite,&context)==ESP_OK && context.valid && photoKeepGoing()) {
        for(int i=0;i<w*h;++i) {
            uint16_t value=small[i*2]|uint16_t(small[i*2+1])<<8;
            rgb[i*3]=(value&31)*255/31;rgb[i*3+1]=((value>>5)&63)*255/63;rgb[i*3+2]=(value>>11)*255/31;
        }
        photoProgress.decodeMs=(micros()-at)/1000;
        photoProgress.stage=PhotoStage::Filter;publishProgress(true);at=micros();
        ok=renderGameBoy(rgb,w,h,job.zoom,gb,job.style-GameBoyStyle);
        photoProgress.filterMs=(micros()-at)/1000;
    }
    free(small);free(rgb);
    auto crop=photoCrop(128,112,0,job.mask);
    if(ok && photoKeepGoing()) {
        // Compact BGR crop into RGB for the same bounded strip encoder as full-size FX.
        for(int y=0;y<crop.h;++y) for(int x=0;x<crop.w;++x) {
            size_t src=((y+crop.y)*128+x+crop.x)*3,dst=(y*crop.w+x)*3;
            uint8_t b=gb[src],g=gb[src+1],r=gb[src+2];gb[dst]=r;gb[dst+1]=g;gb[dst+2]=b;
        }
        auto strip=static_cast<uint8_t*>(heap_caps_malloc(size_t(crop.w)*16*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        ok=strip && wire.begin(crop.w,crop.h);
        if(ok) {
            photoProgress.stage=PhotoStage::Encode;publishProgress(true);at=micros();
            PhotoJpegStream output(strip,nullptr,CameraMaxTransferJpeg,photoKeepGoing,[]()->uint32_t{return micros();},StreamImage::sink,&wire);
            ok=output.begin(crop.w,crop.h,{0,0,crop.w,crop.h},0,jpegQuality(job.settings.photoQuality()));
            for(int y=0;ok && y<crop.h;y+=16) ok=output.tile(0,y,crop.w,std::min(16,crop.h-y),gb+size_t(y)*crop.w*3);
            if(ok) ok=output.finish();
            photoProgress.encodeMs=(micros()-at)/1000;publishProgress(true);
        }
        free(strip);
    } else ok=false;
    free(gb);
    return ok && wire.finish();
}

void processFxJob(const FxJobRequest& job,uint8_t* original,uint16_t width,uint16_t height) {
    auto client=server.client();client.setNoDelay(true);
    const char header[]="HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
    if(!writeAll(client,reinterpret_cast<const uint8_t*>(header),sizeof(header)-1)) {Serial.printf("[fx-response] id=%lu header failed\n",(unsigned long)job.id);return;}
    responseStream=true;photoProgress={};networkWaitUs=0;progressId=job.id;publishProgress(true);
    StreamImage wire(job.id);
    uint32_t at=millis();
    bool ok=isGameBoyStyle(job.style)?streamGameBoy(job,original,width,height,wire):streamFullEffect(job,original,width,height,wire);
    if(!ok && client.connected()) error(job.id,"Deferred FX failed: decode, memory, transfer or JPEG limit");
    Serial.printf("[fx-job] id=%lu input=%lu output=%u decode=%lu filter=%lu encode_including_writer=%lu send_wait=%lu total=%lu success=%d\n",
        (unsigned long)job.id,(unsigned long)job.size,unsigned(wire.size()),(unsigned long)photoProgress.decodeMs,
        (unsigned long)photoProgress.filterMs,(unsigned long)photoProgress.encodeMs,(unsigned long)(networkWaitUs/1000),(unsigned long)(millis()-at),ok);
    client.stop();responseStream=false;
}

class FxUploadHandler : public RequestHandler {
    FxJobRequest job;
    uint8_t* original=nullptr;
    uint8_t* ownedOriginal=nullptr;
    camera_fb_t* uploadFrame=nullptr;
    uint16_t width=0,height=0;
    bool ready=false,rejected=false;
    void reset() {
        free(ownedOriginal);ownedOriginal=nullptr;original=nullptr;ready=false;
        if(uploadFrame) {
            esp_camera_fb_return(uploadFrame);uploadFrame=nullptr;
            cameraMemoryLog("fx-frame-return");
        }
    }
    void reject(WebServer& target,int code,const char* message) {
        Serial.printf("[fx-reject] code=%d reason=%s\n",code,message);
        reset();rejected=true;target.send(code,"text/plain",message);auto client=target.client();client.stop();
    }
public:
    ~FxUploadHandler() {reset();}
    bool canHandle(HTTPMethod method,String uri) override {return method==HTTP_POST && uri=="/fx-job";}
    bool canRaw(String uri) override {return uri=="/fx-job";}
    void raw(WebServer& target,String,HTTPRaw& raw) override {
        if(raw.status==RAW_ABORTED) {reset();return;}
        if(raw.status!=RAW_START) return;
        reset();rejected=false;responseStream=false;
        // Consume exactly Content-Length here. The pinned WebServer otherwise
        // reads a full 1436-byte final block and waits for bytes that cannot arrive.
        int contentLength=target.clientContentLength();
        raw.totalSize=contentLength>0?size_t(contentLength):0;
        if(target.header("X-Camera-Key")!=CameraKey) {reject(target,401,"Camera authentication required");return;}
        if(target.header("Content-Type")!="application/octet-stream" || contentLength<=0 ||
           !parseFxJob(target.header("X-Camera-Job").c_str(),size_t(contentLength),job)) {
            reject(target,400,"Invalid FX upload parameters");return;
        }
        Serial.printf("[fx-upload] id=%lu bytes=%lu style=%u zoom=%u mask=%u\n",(unsigned long)job.id,(unsigned long)job.size,job.style,job.zoom,job.mask);
        // Keep room for the RGB strip, full-precision LUT and JPEG encoder.
        // Stored photos need no fresh sensor frame when a separate upload fits.
        if(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)>=size_t(job.size)+512*1024)
            ownedOriginal=static_cast<uint8_t*>(heap_caps_malloc(job.size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        original=ownedOriginal;
        if(!original) {
            if(!ensureCamera()) {reject(target,503,"Camera sensor not ready");return;}
            // The single checked-out frame is DMA-inactive until returned.
            uploadFrame=retainedPhoto?retainedPhoto:esp_camera_fb_get();
            retainedPhoto=nullptr;
            if(!uploadFrame || cam_frame_buffer_capacity(uploadFrame)<job.size) {
                reject(target,503,"Camera upload buffer unavailable");return;
            }
            original=uploadFrame->buf;
        }
        cameraMemoryLog(ownedOriginal?"fx-upload-owned":"fx-frame-borrow");
        auto client=target.client();client.setNoDelay(true);
        uint32_t start=millis(),last=start,crc=0xffffffffu;size_t received=0;
        while(received<job.size && client.connected()) {
            int available=client.available();
            if(available>0) {
                size_t count=std::min(size_t(available),std::min(size_t(4096),size_t(job.size)-received));
                int got=client.read(original+received,count);
                if(got>0) {crc=crcUpdate(crc,original+received,got);received+=got;last=millis();}
            } else delay(1);
            if(millis()-last>8000 || millis()-start>120000) break;
        }
        Serial.printf("[fx-upload-end] id=%lu received=%u expected=%lu crc_ok=%d connected=%d elapsed=%lu idle=%lu\n",(unsigned long)job.id,unsigned(received),(unsigned long)job.size,int(~crc==job.crc),int(client.connected()),(unsigned long)(millis()-start),(unsigned long)(millis()-last));
        if(received!=job.size) {reject(target,408,"FX upload interrupted or timed out");return;}
        if(~crc!=job.crc || !fxJpegDimensions(original,received,width,height)) {
            reject(target,400,"FX upload CRC or JPEG invalid");return;
        }
        ready=true;
    }
    bool handle(WebServer& target,HTTPMethod method,String uri) override {
        if(!canHandle(method,uri)) return false;
        if(ready) {processFxJob(job,original,width,height);reset();}
        else if(!rejected) reject(target,400,"FX raw body required");
        return true;
    }
};

void setup() {
    Serial.begin(115200);
    pinMode(14,OUTPUT); digitalWrite(14,LOW);
    WiFi.mode(WIFI_AP);
    uint8_t mac[6]; WiFi.softAPmacAddress(mac);
    char suffix[7]; snprintf(suffix,sizeof(suffix),"%02X%02X%02X",mac[3],mac[4],mac[5]);
    apSSID=String(CameraApPrefix)+suffix;
    IPAddress address(192,168,4,1);
    bool apOK=WiFi.softAPConfig(address,address,IPAddress(255,255,255,0)) &&
              WiFi.softAP(apSSID.c_str(),CameraPassword,1,false,1);
    Serial.printf("Pocket Camera V2: %s at %s (%s)\n",apSSID.c_str(),CameraHost,apOK?"AP ready":"AP failed");
    cameraOK=initCamera(); Serial.println(cameraOK?"PY260 ready":"PY260 init FAILED");
    const char* headers[]={"X-Camera-Key","X-Camera-Progress","X-Camera-Job","Content-Type"}; server.collectHeaders(headers,4);
    server.addHandler(new FxUploadHandler());
    server.on("/capabilities",HTTP_GET,[]() {
        if(!authenticated()) return;
        server.send(200,"application/json","{\"deferred_fx\":1,\"max_jpeg\":5242880}");
    });
    server.on("/frame",HTTP_GET,frameRequest);
    server.on("/lut",HTTP_GET,lutRequest);
    server.on("/status",HTTP_GET,[]() {
        if(!authenticated()) return;
        server.send(200,"application/json",String("{\"board\":\"CamS3-5MP\",\"camready\":")+
                    (cameraOK?"true":"false")+",\"stylecount\":"+StyleCount+
                    ",\"version\":\"2.10.0-rc1\",\"apSSID\":\""+apSSID+"\"}");
    });
    server.onNotFound([]() { server.send(404,"text/plain","Not found"); });
    server.begin();
}
void loop() {
    if(retainedPhoto && millis()-photoHeldAt>30000) { esp_camera_fb_return(retainedPhoto); retainedPhoto=nullptr; }
    server.handleClient();
    delay(1);
}
