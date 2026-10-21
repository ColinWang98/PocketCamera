#pragma once
#include <algorithm>
#include <cstddef>
#include "photo_ui.h"
#include "fullscreen_gui.h"
namespace pocket {
constexpr size_t PreviewBufferBytes=240*135*2;
// Canvas owns the offscreen RGB565 pixels. Only a complete decoded frame is pushed.
template<typename Canvas> bool renderBufferedPreview(Canvas& canvas,const uint8_t* jpeg,size_t bytes,
        unsigned width,unsigned height,bool photo,int mask,bool grid,unsigned countdown,PreviewMode mode=PreviewMode::Panel,const CameraGuiState* hud=nullptr,bool commit=true,void (*filter)(int,int,int,int)=nullptr) {
    if(!width||!height||!jpeg||!bytes) return false;
    auto viewport=previewViewport(mode);auto geometry=previewGeometry(mode,width,height);
    canvas.setClipRect(viewport.x,viewport.y,viewport.w,viewport.h);
    canvas.fillRect(viewport.x,viewport.y,viewport.w,viewport.h,0);
    // M5GFX calculates right/bottom before clipping negative destination coordinates.
    int maxW=viewport.w-std::min(geometry.x,0),maxH=viewport.h-std::min(geometry.y,0);
    if(!canvas.drawJpg(jpeg,bytes,viewport.x+geometry.x,viewport.y+geometry.y,maxW,maxH,0,0,geometry.scale,geometry.scale)) {
        canvas.clearClipRect();return false;
    }
    if(filter) {
        int left=std::max(viewport.x,viewport.x+geometry.x),top=std::max(viewport.y,viewport.y+geometry.y);
        int right=std::min(viewport.x+viewport.w,viewport.x+geometry.x+geometry.w);
        int bottom=std::min(viewport.y+viewport.h,viewport.y+geometry.y+geometry.h);
        filter(left,top,right-left,bottom-top);
    }
    if(photo) {
        // Frame the source image before the viewport clips it, matching the saved crop.
        drawPhotoComposition(canvas,{viewport.x+geometry.x,viewport.y+geometry.y,geometry.w,geometry.h},mask,grid);
        if(mode==PreviewMode::Panel||!hud) drawSelfTimer(canvas,countdown,mode==PreviewMode::Panel?60:100,mode==PreviewMode::Panel?46:50);
    }
    canvas.clearClipRect();
    if(hud) {if(mode==PreviewMode::Panel) drawCameraGui(canvas,*hud);else drawFullscreenGui(canvas,*hud);}
    if(commit) canvas.pushSprite(0,0);
    return true;
}
}
