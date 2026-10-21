using namespace pocket;
WifiCamera camera;
std::vector<CameraMessage> delivered;
void drain(){CameraMessage m;while(camera.next(m))delivered.push_back(m);}
void reset(){
    camera.cancel();camera.finish();camera.resetCapabilities();camera.requests->entries.clear();camera.chunks->entries.clear();camera.chunks->peak=0;
    response.clear();uploaded.clear();delivered.clear();responseCursor=clockTick=uploadFailAfter=0;fragmentBytes=71;
    stallResponse=false;setupOK=true;responseCode=200;responseLength=-1;WiFi.connected=WL_CONNECTED;
    onRead={};onUploadEnd={};onGet={};onReceive={};onEmpty={};onFull=[](Queue* q){assert(q==camera.chunks);drain();};
}
size_t sendRequest(Type kind=Type::Capture,bool high=true){
    uint8_t options[]={17,1,uint8_t(high),2,4,0xc3,1};
    auto p=packet(kind,7,options,sizeof(options));return camera.write(p.data(),p.size());
}
void append(Type kind,const uint8_t* data,size_t n,uint32_t id=7){auto p=packet(kind,id,data,n);response.insert(response.end(),p.begin(),p.end());}
std::vector<uint8_t> makeImage(size_t count,bool streaming=false){
    std::vector<uint8_t> raw(count);for(size_t i=0;i<count;++i)raw[i]=uint8_t(i*31);
    uint8_t meta[8]{};put32(meta,streaming?0:count);put16(meta+4,2592);put16(meta+6,1944);
    append(streaming?Type::StreamStart:Type::Start,meta,8);
    uint8_t data[1024];for(size_t pos=0;pos<count;){size_t n=std::min(size_t(1020),count-pos);put32(data,pos);memcpy(data+4,raw.data()+pos,n);append(Type::Data,data,n+4);pos+=n;}
    uint8_t end[8];put32(end,streaming?count:crc32(raw.data(),count));put32(end+4,crc32(raw.data(),count));
    append(streaming?Type::StreamEnd:Type::End,end,streaming?8:4);return raw;
}
void execute(){try{camera.run();}catch(Done&){}drain();}
size_t errors(){size_t n=0;for(const auto& m:delivered)n+=m.kind==Type::Error;return n;}
void checkImage(const std::vector<uint8_t>& raw,bool streaming=false){
    assert(!errors());assert(delivered.front().kind==(streaming?Type::StreamStart:Type::Start));
    assert(delivered.back().kind==(streaming?Type::StreamEnd:Type::End));
    std::vector<uint8_t> result;for(const auto& m:delivered)if(m.kind==Type::Data){assert(get32(m.bytes)==result.size());result.insert(result.end(),m.bytes+4,m.bytes+m.length);}
    assert(result==raw);assert(get32(delivered.back().bytes+(streaming?4:0))==crc32(raw.data(),raw.size()));
    assert(camera.chunks->peak<=4);
}
int main(){
    assert(camera.begin());assert(camera.chunks->count==4);
    for(auto size:{size_t(3),size_t(2572415),CameraMaxTransferJpeg})for(bool fixed:{false,true}){
        reset();assert(sendRequest());auto raw=makeImage(size);if(fixed)responseLength=response.size();execute();checkImage(raw);
        assert(requestedURL.find("cfg=451")!=std::string::npos);
        for(const auto& h:requestHeaders)assert(h.first!="X-Camera-Progress");
    }
    reset();sendRequest();makeImage(4000);response.pop_back();execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);response.back()^=1;execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);responseLength=response.size()+5;execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);responseLength=response.size()-5;execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);uint8_t b=0;append(Type::Progress,&b,1);responseLength=response.size();execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);stallResponse=true;execute();assert(errors()==1&&clockTick>=10000&&clockTick<70000);
    reset();sendRequest();responseCode=500;execute();assert(errors()==1);
    reset();sendRequest();makeImage(4000);onRead=[](){camera.cancel();};execute();assert(!errors()&&delivered.empty());
    reset();sendRequest();uint8_t bad[3]={'b','a','d'};append(Type::Error,bad,3);execute();assert(errors()==1&&delivered.size()==1);
    reset();sendRequest();append(Type::Error,bad,3,99);execute();assert(errors()==1);
    reset();sendRequest(Type::Capture,false);auto fullStream=makeImage(CameraMaxTransferJpeg,true);execute();checkImage(fullStream,true);
    bool progress=false;for(const auto& h:requestHeaders)progress|=h.first=="X-Camera-Progress";assert(progress);
    reset();sendRequest();setupOK=false;execute();assert(errors()==1);
    reset();sendRequest();WiFi.connected=0;execute();assert(errors()==1);
    reset();sendRequest();responseLength=cameraBodyLength(CameraMaxTransferJpeg)+32769;execute();assert(errors()==1);
    reset();assert(sendRequest());auto generation=camera.epoch.load();assert(!sendRequest(Type::Preview));assert(camera.epoch.load()==generation);
    camera.finish();assert(sendRequest(Type::Preview));generation=camera.epoch.load();assert(sendRequest(Type::Preview));assert(camera.epoch.load()!=generation);
    reset();auto source=std::vector<uint8_t>(2572415,0xa5);size_t sourcePos=0;Queue* queue=camera.chunks;
    assert(camera.startEffect(7,18,1,2,451,source.size(),crc32(source.data(),source.size())));
    assert(!sendRequest(Type::Preview));auto result=makeImage(10000,true);
    onEmpty=[&](Queue* q){if(q!=queue||sourcePos==source.size())return;size_t n=std::min(size_t(997),source.size()-sourcePos);assert(camera.uploadRoom());assert(camera.feedUpload(source.data()+sourcePos,n));sourcePos+=n;};
    execute();assert(uploaded==source&&camera.chunks==queue&&!camera.uploading());assert(requestMethod=="POST");checkImage(result,true);
    assert(requestedURL.find("/fx-job")!=std::string::npos);
    reset();assert(camera.startEffect(7,18,0,0,72,5000,0));uint8_t chunk[1025]{};
    assert(!camera.feedUpload(chunk,1025));for(int i=0;i<4;++i)assert(camera.feedUpload(chunk,1000));
    assert(!camera.uploadRoom()&&!camera.feedUpload(chunk,1));CameraMessage m;assert(!camera.next(m));camera.cancel();assert(!camera.feedUpload(chunk,1));
    reset();assert(!camera.startEffect(7,18,0,0,72,0,0));assert(!camera.startEffect(7,18,0,0,72,CameraMaxTransferJpeg+1,0));
    reset();assert(camera.startEffect(7,18,0,0,72,1000,0));execute();assert(errors()==1&&!camera.uploading()&&clockTick>=10000);
    reset();assert(camera.startEffect(7,18,0,0,72,4000,0));for(int i=0;i<4;++i)assert(camera.feedUpload(chunk,1000));
    uploadFailAfter=137;execute();assert(errors()==1&&delivered.size()==1&&!camera.uploading());
    reset();assert(camera.startEffect(7,18,0,0,72,3,0));assert(camera.feedUpload(chunk,3));camera.cancel();
    assert(camera.startEffect(7,18,0,0,72,3,0));uint8_t fresh[]={9,8,7};assert(camera.feedUpload(fresh,3));result=makeImage(3,true);execute();assert(uploaded==std::vector<uint8_t>({9,8,7}));checkImage(result,true);
    reset();assert(camera.queryCapabilities());assert(camera.capabilityPending());
    std::string caps="{ \"deferred_fx\": 1, \"max_jpeg\": 5242880 }";response.assign(caps.begin(),caps.end());responseLength=response.size();execute();
    assert(camera.deferredCapability()==1&&!camera.capabilityPending()&&delivered.empty());assert(!camera.queryCapabilities());
    reset();assert(camera.queryCapabilities());responseCode=404;execute();assert(camera.deferredCapability()==0&&!camera.capabilityPending());
    reset();assert(camera.queryCapabilities());responseCode=503;execute();assert(camera.deferredCapability()==-1&&!camera.capabilityPending());
    reset();sendRequest();assert(!camera.queryCapabilities());
    // Main can cancel an old HTTP operation and enqueue a newer FX before the
    // old HTTP call returns. Old cleanup must not clear the new upload epoch.
    reset();assert(camera.startEffect(7,18,0,0,72,3,0));assert(camera.feedUpload(fresh,3));
    bool superseded=false;
    onUploadEnd=[&](){camera.cancel();assert(camera.startEffect(8,18,0,0,72,3,0));superseded=true;};
    onReceive=[&](Queue* q){if(q==camera.requests&&superseded)throw Done{};};
    execute();assert(camera.uploading());assert(camera.feedUpload(fresh,3));
    reset();assert(camera.queryCapabilities());superseded=false;
    onGet=[&](){assert(sendRequest());superseded=true;};
    onReceive=[&](Queue* q){if(q==camera.requests&&superseded)throw Done{};};
    caps="{\"deferred_fx\":1,\"max_jpeg\":5242880}";response.assign(caps.begin(),caps.end());responseLength=response.size();
    execute();assert(!camera.capabilityPending());assert(camera.deferredCapability()==-1);
    assert(!sendRequest(Type::Preview));camera.finish();assert(sendRequest(Type::Preview));assert(!camera.capabilityPending());
    puts("PASS: production worker parses fragmented fixed/streaming 5 MiB responses, rejects broken transfers, protects captures, and reuses four bounded queue slots for fragmented upload/download");
}
