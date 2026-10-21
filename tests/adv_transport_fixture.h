#include "camera_core.h"
#include "wifi_config.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <functional>
#include <string>
#include <vector>
struct Done {};
uint32_t clockTick=0;
uint32_t millis(){return clockTick;}
constexpr int pdTRUE=1,pdPASS=1,portMAX_DELAY=-1,WL_CONNECTED=3;
int pdMS_TO_TICKS(int n){return n;}
void vTaskDelay(int n){clockTick+=n;}
struct Queue {size_t count,width,peak=0;std::deque<std::vector<uint8_t>> entries;};
using QueueHandle_t=Queue*;
using TaskHandle_t=void*;
std::function<void(Queue*)> onFull,onEmpty,onReceive;
QueueHandle_t xQueueCreate(size_t count,size_t width){return new Queue{count,width};}
void vQueueDelete(QueueHandle_t q){delete q;}
int xTaskCreate(void(*)(void*),const char*,int,void*,int,TaskHandle_t*){return pdPASS;}
int uxQueueSpacesAvailable(QueueHandle_t q){return q->count-q->entries.size();}
int xQueueSend(QueueHandle_t q,const void* data,int timeout){
    if(q->entries.size()==q->count && timeout && onFull)onFull(q);
    if(q->entries.size()==q->count)return 0;
    const auto* p=static_cast<const uint8_t*>(data);q->entries.emplace_back(p,p+q->width);
    q->peak=std::max(q->peak,q->entries.size());return pdTRUE;
}
void xQueueOverwrite(QueueHandle_t q,const void* data){q->entries.clear();assert(xQueueSend(q,data,0));}
int xQueueReceive(QueueHandle_t q,void* data,int timeout){
    if(onReceive)onReceive(q);
    if(q->entries.empty() && timeout && onEmpty)onEmpty(q);
    if(q->entries.empty()){if(timeout==portMAX_DELAY)throw Done{};return 0;}
    memcpy(data,q->entries.front().data(),q->width);q->entries.pop_front();return pdTRUE;
}
class Stream {
public:
    virtual ~Stream()=default;
    virtual int available()=0;virtual int read()=0;virtual int peek()=0;
    virtual size_t readBytes(char*,size_t)=0;virtual void flush()=0;virtual size_t write(uint8_t)=0;
};
struct String:std::string {
    using std::string::string;String(const std::string& s):std::string(s){}
    void replace(const char* a,const char* b){size_t p=0;while((p=find(a,p))!=npos){std::string::replace(p,strlen(a),b);p+=strlen(b);}}
    int indexOf(const char* s){auto n=find(s);return n==npos?-1:int(n);}
};
struct Wifi {int connected=WL_CONNECTED;int status(){return connected;}}WiFi;
std::vector<uint8_t> response,uploaded;
size_t responseCursor=0,fragmentBytes=71,uploadFailAfter=0;
bool stallResponse=false,setupOK=true;
int responseCode=200,responseLength=-1;
std::string requestedURL,requestMethod;
std::vector<std::pair<std::string,std::string>> requestHeaders;
std::function<void()> onRead,onUploadEnd,onGet;
struct WiFiClient {
    size_t available(){return stallResponse?0:std::min(fragmentBytes,response.size()-responseCursor);}
    int read(uint8_t* out,size_t n){memcpy(out,response.data()+responseCursor,n);responseCursor+=n;if(onRead)onRead();return n;}
};
struct HTTPClient {
    WiFiClient socket;
    void setConnectTimeout(int){}void setTimeout(int){}void setReuse(bool){}
    bool begin(WiFiClient&,const char* url){requestedURL=url;requestHeaders.clear();return setupOK;}
    void addHeader(const char* key,const char* value){requestHeaders.emplace_back(key,value);}
    int GET(){requestMethod="GET";if(onGet)onGet();return responseCode;}
    int sendRequest(const char* method,Stream* stream,size_t count){
        requestMethod=method;uint32_t last=millis();char buf[137];
        while(uploaded.size()<count){
            int available=stream->available();if(available<0)return -1;
            if(!available){if(millis()-last>11000)return -1;vTaskDelay(2);continue;}
            size_t n=stream->readBytes(buf,std::min(sizeof(buf),count-uploaded.size()));
            if(n){uploaded.insert(uploaded.end(),buf,buf+n);last=millis();}
            if(uploadFailAfter && uploaded.size()>=uploadFailAfter)return -1;
        }
        if(onUploadEnd)onUploadEnd();
        return responseCode;
    }
    int getSize(){return responseLength;}
    String getString(){return String(std::string(response.begin(),response.end()));}
    WiFiClient* getStreamPtr(){return &socket;}
    bool connected(){return stallResponse||responseCursor<response.size();}
    void end(){}
};
