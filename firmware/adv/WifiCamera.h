#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <atomic>
#include "camera_core.h"
#include "wifi_config.h"

struct CameraMessage {
    uint32_t epoch=0,request=0;
    uint16_t length=0;
    pocket::Type kind=pocket::Type::Error;
    uint8_t bytes[pocket::MaxPayload]{};
    uint32_t id() const {return request;}
    pocket::Type type() const {return kind;}
    size_t size() const {return length;}
    const uint8_t* data() const {return bytes;}
    void reset() {length=0;request=0;}
};

// Worker owns socket and packet validation. Main owns every SD access.
// Four slots serve upload OR download, never both at the same time.
class WifiCamera {
    struct Request {
        uint32_t epoch=0,id=0;
        uint8_t style=0,zoom=0,high=0,mask=0;
        bool capture=false;
        uint8_t exposure=0;
        uint16_t config=72;
        bool lut=false,capabilities=false,fx=false;
        uint32_t sourceBytes=0,sourceCRC=0;
    };
    QueueHandle_t requests=nullptr,chunks=nullptr;
    TaskHandle_t task=nullptr;
    std::atomic<uint32_t> epoch{0},uploadEpoch{0},protectedEpoch{0},uploadTime{0},uploadTimeEpoch{0};
    std::atomic<int> capability{-1};
    uint32_t queryAt=0;
    std::atomic<uint32_t> querying{0};
    static void entry(void* self) {static_cast<WifiCamera*>(self)->run();}
    bool publish(CameraMessage& chunk) {
        while(epoch.load()==chunk.epoch) {
            if(xQueueSend(chunks,&chunk,pdMS_TO_TICKS(20))==pdTRUE) return true;
        }
        return false;
    }
    void fail(const Request& request,const char* message) {
        CameraMessage chunk;chunk.epoch=request.epoch;chunk.request=request.id;
        chunk.length=std::min(strlen(message),sizeof(chunk.bytes));memcpy(chunk.bytes,message,chunk.length);
        publish(chunk);
    }
    void endQuery(uint32_t generation) {uint32_t expected=generation;querying.compare_exchange_strong(expected,0);}
    void endUpload(uint32_t generation) {
        uint32_t expected=generation;uploadEpoch.compare_exchange_strong(expected,0);
    }
    class Upload:public Stream {
        WifiCamera& owner;uint32_t generation,remaining,last;
        CameraMessage current;size_t cursor=0;
    public:
        Upload(WifiCamera& camera,const Request& request):owner(camera),generation(request.epoch),remaining(request.sourceBytes),last(millis()) {}
        int available() override {
            if(owner.epoch.load()!=generation || millis()-last>10000) return -1;
            if(!remaining) return 0;
            if(cursor<current.length) return current.length-cursor;
            while(xQueueReceive(owner.chunks,&current,pdMS_TO_TICKS(20))==pdTRUE) {
                if(current.epoch!=generation) continue;
                cursor=0;last=millis();return current.length;
            }
            return 0;
        }
        int read() override {if(available()<=0)return -1;--remaining;return current.bytes[cursor++];}
        int peek() override {return available()>0?current.bytes[cursor]:-1;}
        size_t readBytes(char* bytes,size_t n) override {
            if(available()<=0) return 0;
            n=std::min(n,std::min(size_t(remaining),size_t(current.length)-cursor));
            memcpy(bytes,current.bytes+cursor,n);cursor+=n;remaining-=n;return n;
        }
        void flush() override {}
        size_t write(uint8_t) override {return 0;}
        bool complete() const {return !remaining;}
    };
    void run() {
        for(;;) {
            Request request;
            if(xQueueReceive(requests,&request,portMAX_DELAY)!=pdTRUE || request.epoch!=epoch.load()) continue;
            if(WiFi.status()!=WL_CONNECTED) {
                endUpload(request.epoch);if(request.capabilities) {if(epoch.load()==request.epoch)capability=-1;endQuery(request.epoch);}else fail(request,"Camera Wi-Fi disconnected");continue;
            }
            WiFiClient socket;HTTPClient http;
            http.setConnectTimeout(1500);http.setTimeout(request.fx || (request.capture&&!request.high)?pocket::CameraFxTimeoutMs:10000);http.setReuse(false);
            char url[176];
            snprintf(url,sizeof(url),"http://%s/frame?id=%lu&type=%s&style=%u&zoom=%u&high=%u&mask=%u&ec=%u&cfg=%u",
                pocket::CameraHost,(unsigned long)request.id,request.capture?"capture":"preview",request.style,request.zoom,request.high,request.mask,request.exposure,request.config);
            if(request.lut) snprintf(url,sizeof(url),"http://%s/lut?id=%lu&style=%u",pocket::CameraHost,(unsigned long)request.id,request.style);
            if(request.capabilities || request.fx) snprintf(url,sizeof(url),"http://%s/%s",pocket::CameraHost,request.fx?"fx-job":"capabilities");
            if(!http.begin(socket,url)) {endUpload(request.epoch);endQuery(request.epoch);fail(request,"Camera HTTP setup failed");continue;}
            http.addHeader("X-Camera-Key",pocket::CameraKey);
            if(request.capture&&!request.high) http.addHeader("X-Camera-Progress","1");
            uint32_t started=millis();int code;
            if(request.fx) {
                char metadata[128];snprintf(metadata,sizeof(metadata),"%lu,%u,%u,%u,%u,%lu,%lu",(unsigned long)request.id,request.style,request.zoom,request.mask,request.config,(unsigned long)request.sourceCRC,(unsigned long)request.sourceBytes);
                http.addHeader("X-Camera-Job",metadata);http.addHeader("Content-Type","application/octet-stream");
                Upload source(*this,request);code=http.sendRequest("POST",&source,request.sourceBytes);
                uploadTime=millis()-started;uploadTimeEpoch=request.epoch;endUpload(request.epoch);
                if(!source.complete()) {http.end();if(epoch.load()==request.epoch)fail(request,"Original upload interrupted");continue;}
                started=millis();
            } else code=http.GET();
            if(request.capabilities) {
                int supported=0;
                if(code==200 && http.getSize()>0 && http.getSize()<=256) {
                    String body=http.getString();body.replace(" ","");body.replace("\n","");body.replace("\r","");
                    supported=body.indexOf("\"deferred_fx\":1")>=0 && body.indexOf("\"max_jpeg\":5242880")>=0;
                }
                http.end();if(epoch.load()==request.epoch) {capability=(code==200||code==404)?supported:-1;endQuery(request.epoch);}continue;
            }
            int length=http.getSize();constexpr size_t maxBody=pocket::cameraBodyLength(pocket::CameraMaxTransferJpeg)+32768;
            if(code!=200 || (length!=-1 && (length<20 || size_t(length)>maxBody))) {
                http.end();if(epoch.load()==request.epoch)fail(request,pocket::cameraHttpFailure(code,request.style,request.mask));continue;
            }
            auto stream=http.getStreamPtr();size_t received=0;uint32_t last=millis();bool ok=true,ended=false;
            pocket::Reader framing;uint8_t input[768];
            while(!ended && epoch.load()==request.epoch) {
                if(millis()-started>pocket::CameraFxTimeoutMs+5000) {ok=false;break;}
                size_t available=stream->available();
                if(available) {
                    size_t count=std::min(available,sizeof(input));
                    if(length>=0) count=std::min(count,size_t(length)-received);
                    if(!count) {ok=false;break;}
                    int n=stream->read(input,count);
                    if(n<=0 || received+size_t(n)>maxBody) {ok=false;break;}
                    for(int i=0;i<n;++i) if(framing.push(input[i])) {
                        if(framing.id()!=request.id) {ok=false;break;}
                        CameraMessage chunk;chunk.epoch=request.epoch;chunk.request=request.id;chunk.kind=framing.type();chunk.length=framing.size();
                        memcpy(chunk.bytes,framing.data(),chunk.length);
                        ended=chunk.kind==pocket::Type::End || chunk.kind==pocket::Type::StreamEnd || chunk.kind==pocket::Type::Error;
                        if(ended && ((length>=0 && received+i+1!=size_t(length)) || i+1!=n)) {ok=false;ended=false;break;}
                        if(!publish(chunk)) {ok=false;break;}
                    }
                    received+=n;last=millis();if(!ok)break;
                } else {
                    if(!http.connected() || millis()-last>10000) {ok=false;break;}
                    vTaskDelay(pdMS_TO_TICKS(2));
                }
            }
            http.end();
            if(epoch.load()==request.epoch && (!ok || !ended)) fail(request,"Camera transfer interrupted");
        }
    }
    void submit(Request& request) {
        request.epoch=++epoch;uploadEpoch=request.fx?request.epoch:0;querying=request.capabilities?request.epoch:0;
        protectedEpoch=(request.capture||request.fx)?request.epoch:0;
        xQueueOverwrite(requests,&request);
    }
public:
    bool begin() {
        requests=xQueueCreate(1,sizeof(Request));chunks=xQueueCreate(4,sizeof(CameraMessage));
        if(requests && chunks && xTaskCreate(entry,"camera-http",8192,this,1,&task)==pdPASS) return true;
        if(requests)vQueueDelete(requests);if(chunks)vQueueDelete(chunks);requests=chunks=nullptr;return false;
    }
    void cancel() {++epoch;uploadEpoch=protectedEpoch=0;querying=false;}
    void finish() {protectedEpoch=0;}
    void resetCapabilities() {capability=-1;queryAt=0;}
    bool capabilityPending() const {return querying.load()!=0 && querying.load()==epoch.load();}
    int deferredCapability() const {return capability.load();}
    bool queryCapabilities() {
        if(!requests || protectedEpoch || capability.load()>=0 || (queryAt&&millis()-queryAt<5000))return false;
        Request request;request.capabilities=true;submit(request);queryAt=millis();return true;
    }
    bool startEffect(uint32_t id,uint8_t style,uint8_t zoom,uint8_t mask,uint16_t config,uint32_t bytes,uint32_t crc) {
        if(!requests || !bytes || bytes>pocket::CameraMaxTransferJpeg)return false;
        Request request;request.id=id;request.style=style;request.zoom=zoom;request.mask=mask;request.config=config;
        request.capture=request.fx=true;request.sourceBytes=bytes;request.sourceCRC=crc;uploadTime=0;submit(request);return true;
    }
    bool uploading() const {return uploadEpoch.load()==epoch.load() && uploadEpoch.load()!=0;}
    uint32_t uploadMs() const {return uploadTimeEpoch.load()==epoch.load()?uploadTime.load():0;}
    bool uploadRoom() {return uploading() && uxQueueSpacesAvailable(chunks)>0;}
    bool feedUpload(const uint8_t* bytes,size_t n) {
        if(!uploading() || !n || n>pocket::MaxPayload)return false;
        CameraMessage chunk;chunk.epoch=epoch.load();chunk.kind=pocket::Type::Ack;chunk.length=n;memcpy(chunk.bytes,bytes,n);
        return xQueueSend(chunks,&chunk,0)==pdTRUE;
    }
    bool next(CameraMessage& message) {
        if(!chunks || uploading()) return false;
        while(xQueueReceive(chunks,&message,0)==pdTRUE) if(message.epoch==epoch.load() && message.kind!=pocket::Type::Ack) return true;
        return false;
    }
    size_t write(const uint8_t* bytes,size_t length) {
        if(!requests)return 0;pocket::Reader reader;bool complete=false;
        for(size_t i=0;i<length;++i) complete=reader.push(bytes[i]);if(!complete)return 0;
        if(reader.type()==pocket::Type::Cancel) {cancel();return length;}
        if(reader.type()==pocket::Type::Ack) return length;
        if(protectedEpoch.load()==epoch.load() && protectedEpoch.load())return 0;
        Request request;request.id=reader.id();
        if(reader.type()==pocket::Type::Lut && reader.size()==1) {request.style=reader.data()[0];request.lut=true;}
        else if((reader.type()==pocket::Type::Preview || reader.type()==pocket::Type::Capture) && ((reader.size()>=3&&reader.size()<=5)||reader.size()==7)) {
            auto p=reader.data();request.style=p[0];request.zoom=p[1];request.high=p[2];request.mask=reader.size()>=4?p[3]:0;
            request.capture=reader.type()==pocket::Type::Capture;request.exposure=reader.size()>=5?p[4]:0;
            request.config=reader.size()==7?p[5]|uint16_t(p[6])<<8:72;
        } else return 0;
        submit(request);return length;
    }
};

