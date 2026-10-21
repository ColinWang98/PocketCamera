#include "camera_gui.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

struct TextCall { int x,y; uint16_t color; std::string value; };
struct TestCanvas {
    int x=0,y=0,size=1;
    uint16_t color=0;
    unsigned primitives=0;
    std::vector<TextCall> text;
    void bounds(int left,int top,int width,int height) {
        assert(left>=0&&top>=0&&width>0&&height>0&&left+width<=240&&top+height<=135);
        ++primitives;
    }
    void fillRect(int left,int top,int width,int height,uint16_t) {
        bounds(left,top,width,height);
        auto p=pocket::CameraPreview;
        assert(left+width<=p.x||left>=p.x+p.w||top+height<=p.y||top>=p.y+p.h);
    }
    void drawRect(int left,int top,int width,int height,uint16_t) { bounds(left,top,width,height); }
    void drawFastHLine(int left,int top,int width,uint16_t) { bounds(left,top,width,1); }
    void drawLine(int x1,int y1,int x2,int y2,uint16_t) {
        bounds(x1<x2?x1:x2,y1<y2?y1:y2,1+std::abs(x2-x1),1+std::abs(y2-y1));
    }
    void fillCircle(int cx,int cy,int radius,uint16_t) { bounds(cx-radius,cy-radius,radius*2+1,radius*2+1); }
    void drawCircle(int cx,int cy,int radius,uint16_t) { bounds(cx-radius,cy-radius,radius*2+1,radius*2+1); }
    void setTextColor(uint16_t fg,uint16_t) { color=fg; }
    void setCursor(int left,int top) { x=left; y=top; }
    void setTextSize(int value) { size=value; assert(value==1); }
    void print(const char* value) {
        assert(value&&std::strlen(value)<=39);
        for(const char* p=value;*p;++p) assert(*p>=32&&*p<=126);
        bounds(x,y,6*std::strlen(value),8);
        text.push_back({x,y,color,value});
    }
    const TextCall& find(const char* value) {
        for(auto& call:text) if(call.value==value) return call;
        assert(false&&"Expected displayed text missing");
        return text[0];
    }
};

int main() {
    static_assert(pocket::CameraPreview.x==4&&pocket::CameraPreview.y==18);
    static_assert(pocket::CameraPreview.w==152&&pocket::CameraPreview.h==99);
    pocket::CameraGuiState state{"GB-Cam","1.0x","Ready",false,true,true,true,false,false,74,0,0};
    TestCanvas idle; pocket::drawCameraGui(idle,state);
    assert(idle.primitives>10);
    idle.find("PHOTO"); idle.find("GB-Cam"); idle.find("1.0x");
    idle.find("SD OK"); idle.find("SND ON"); idle.find("74%"); idle.find("Ready");
    state.style="LongStyleNameNeverFits";
    state.status="123456789012345678901234567890123456789EXTRA";
    TestCanvas clipped; pocket::drawCameraGui(clipped,state);
    clipped.find("LongStyl"); clipped.find("123456789012345678901234567890123456789");
    state={"GR-Pos","2.0x","Connecting to camera",false,false,false,false,true,false,-1,0,0};
    TestCanvas connecting; pocket::drawCameraGui(connecting,state);
    connecting.find("OFF"); connecting.find("NO SD"); connecting.find("SND OFF");
    connecting.find("--%"); connecting.find("BUSY");
    state={"Original","1.0x","Recording audio + video",true,true,true,false,true,false,12,72,360};
    state.recording=true;
    TestCanvas recording; pocket::drawCameraGui(recording,state);
    recording.find("VIDEO"); recording.find("1:12 360f");
    recording.find("REC");
    assert(recording.find("12%").color!=idle.find("74%").color);
    state.recording=false; state.busy=false;
    TestCanvas videoIdle; pocket::drawCameraGui(videoIdle,state);
    videoIdle.find("IDLE");
    assert(videoIdle.find("1:12 360f").color!=recording.find("1:12 360f").color);
    state.busy=true;
    TestCanvas videoBusy; pocket::drawCameraGui(videoBusy,state);
    videoBusy.find("BUSY");
    assert(videoBusy.find("1:12 360f").color==videoIdle.find("1:12 360f").color);
    state.error=true; state.busy=false; state.status="SD write failed";
    TestCanvas error; pocket::drawCameraGui(error,state);
    error.find("ERR");
    assert(error.find("SD write failed").color!=idle.find("Ready").color);
    state.status="bad\nline"; state.style=nullptr;
    TestCanvas control; pocket::drawCameraGui(control,state);
    control.find("bad?line"); control.find("--");
    state={"GB-Green","1.0x","Preview ready",false,true,true,true,false,false,74,0,0};
    state.linkLabel="LIVE";state.spaceLabel="SD 15.5G";state.fpsTenths=32;state.rssi=-54;
    TestCanvas metrics;pocket::drawCameraGui(metrics,state);
    metrics.find("LIVE");metrics.find("3.2fps -54dB");metrics.find("SD 15.5G");
    state.wifi=false;state.linkLabel="JOIN";
    TestCanvas offlineMetrics;pocket::drawCameraGui(offlineMetrics,state);offlineMetrics.find("3.2fps --dB");
    state.wifi=true;state.linkLabel="LIVE";
    state.video=true;TestCanvas videoMetrics;pocket::drawCameraGui(videoMetrics,state);videoMetrics.find("3.2 FPS");
    std::cout<<"PASS: camera GUI geometry, preserved JPEG area, clipping, busy/error and battery states\n";
}
