#include "camera_gui.h"
#include "menu_gui.h"
#include "photo_ui.h"
#include "fullscreen_gui.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

static std::string rgb(uint16_t color) {
    unsigned r=((color>>11)&31)*255/31,g=((color>>5)&63)*255/63,b=(color&31)*255/31;
    std::ostringstream out; out<<'#'<<std::hex<<std::setfill('0')<<std::setw(2)<<r<<std::setw(2)<<g<<std::setw(2)<<b;
    return out.str();
}
struct SvgCanvas {
    std::ofstream out; int x=0,y=0; uint16_t foreground=0; int textScale=1;
    explicit SvgCanvas(const std::string& path,bool placeholder=true):out(path) {
        out<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"960\" height=\"540\" viewBox=\"0 0 240 135\" shape-rendering=\"crispEdges\">\n";
        fillRect(0,0,240,135,pocket::CameraGuiBackground);
        if(!placeholder) return;
        fillRect(4,18,152,99,0x2124);
        for(int column=12;column<152;column+=16) drawLine(column,18,column,116,0x2965);
        for(int row=26;row<117;row+=16) drawFastHLine(4,row,152,0x2965);
        setTextColor(pocket::CameraGuiMuted,0x2124); setCursor(35,63); print("JPEG PREVIEW");
    }
    void finish() { out<<"</svg>\n"; }
    void fillRect(int x,int y,int w,int h,uint16_t color) {
        out<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\" fill=\""<<rgb(color)<<"\"/>\n";
    }
    void drawRect(int x,int y,int w,int h,uint16_t color) {
        out<<"<rect x=\""<<x+0.5<<"\" y=\""<<y+0.5<<"\" width=\""<<w-1<<"\" height=\""<<h-1<<"\" fill=\"none\" stroke=\""<<rgb(color)<<"\"/>\n";
    }
    void drawLine(int x1,int y1,int x2,int y2,uint16_t color) {
        out<<"<line x1=\""<<x1+0.5<<"\" y1=\""<<y1+0.5<<"\" x2=\""<<x2+0.5<<"\" y2=\""<<y2+0.5<<"\" stroke=\""<<rgb(color)<<"\"/>\n";
    }
    void drawFastHLine(int x,int y,int w,uint16_t color) { drawLine(x,y,x+w-1,y,color); }
    void fillCircle(int x,int y,int radius,uint16_t color) {
        out<<"<circle cx=\""<<x<<"\" cy=\""<<y<<"\" r=\""<<radius<<"\" fill=\""<<rgb(color)<<"\"/>\n";
    }
    void drawCircle(int x,int y,int radius,uint16_t color) {
        out<<"<circle cx=\""<<x<<"\" cy=\""<<y<<"\" r=\""<<radius<<"\" fill=\"none\" stroke=\""<<rgb(color)<<"\"/>\n";
    }
    void setTextColor(uint16_t fg,uint16_t) { foreground=fg; }
    void setCursor(int left,int top) { x=left; y=top; }
    void setTextSize(int value) { textScale=value; }
    void print(const char* value) {
        std::string escaped;
        for(const char* p=value;*p;++p) {
            if(*p=='&') escaped+="&amp;";
            else if(*p=='<') escaped+="&lt;";
            else if(*p=='>') escaped+="&gt;";
            else escaped+=*p;
        }
        out<<"<text x=\""<<x<<"\" y=\""<<y+7*textScale<<"\" fill=\""<<rgb(foreground)
           <<"\" font-family=\"monospace\" font-size=\""<<8*textScale<<"\" textLength=\""<<std::string(value).size()*6*textScale
           <<"\" lengthAdjust=\"spacingAndGlyphs\">"<<escaped<<"</text>\n";
    }
};

int main(int argc,char** argv) {
    if(argc!=2) return 2;
    const char* names[]={"idle","connecting","recording"};
    const pocket::CameraGuiState states[]={
        {"GB-Cam","1.0x","Enter shutter  F film  +/- zoom",false,true,true,true,false,false,74,0,0,false},
        {"Original","1.0x","Connecting to camera...",false,false,true,true,true,false,-1,0,0,false},
        {"Original","1.0x","Recording audio + video  Enter stop",true,true,true,false,true,false,12,72,360,true},
    };
    {
        SvgCanvas canvas(std::string(argv[1])+"/camera-gui-menu.svg");
        pocket::drawMenuGui(canvas,0,true,true,74,"12:34","SD 14.2G"); canvas.finish();
        if(!canvas.out.good()) return 3;
    }
    {
        SvgCanvas canvas(std::string(argv[1])+"/camera-gui-selftimer.svg");
        pocket::drawPhotoComposition(canvas,{14,18,132,99},3,true);
        pocket::CameraGuiState state{"GB-Green","1.0x","Self timer 10s - Enter cancels",false,true,true,true,false,false,74,0,0};
        state.linkLabel="LIVE";state.spaceLabel="SD 14.2G";state.fpsTenths=32;state.rssi=-54;
        pocket::drawCameraGui(canvas,state);pocket::drawSelfTimer(canvas,10);canvas.finish();
        if(!canvas.out.good()) return 3;
    }
    for(int mode=0;mode<2;++mode) {
        SvgCanvas canvas(std::string(argv[1])+"/camera-gui-full"+(mode?"crop":"fit")+".svg",false);
        auto layout=pocket::previewGeometry(mode?pocket::PreviewMode::FullCrop:pocket::PreviewMode::FullFit,320,240);
        int left=layout.x,top=std::max(0,layout.y),width=layout.w,height=std::min(135,layout.y+layout.h)-top;
        canvas.fillRect(left,top,width,height,0x3aeb);
        canvas.fillRect(left,67,width,135-67,0x5ba9);
        canvas.fillRect(94,42,35,51,0xc4ce);canvas.fillRect(97,37,29,8,0xe5d3);
        pocket::drawPhotoComposition(canvas,{left,top,width,height},0,true);
        pocket::CameraGuiState state{"K-P400","1.0x","",false,true,true,true,false,false,74,0,0};
        state.linkLabel="LIVE";state.spaceLabel="SD 14.2G";state.fpsTenths=0;state.rssi=-54;state.grid=true;
        pocket::drawFullscreenGui(canvas,state);canvas.finish();
        if(!canvas.out.good()) return 3;
    }
    for(int i=0;i<3;++i) {
        SvgCanvas canvas(std::string(argv[1])+"/camera-gui-"+names[i]+".svg");
        auto state=states[i];state.linkLabel=i==1?"JOIN":"LIVE";state.spaceLabel="SD 14.2G";
        state.fpsTenths=i==1?0:32;state.rssi=i==1?0:-54;
        pocket::drawCameraGui(canvas,state); canvas.finish();
        if(!canvas.out.good()) return 3;
    }
}
