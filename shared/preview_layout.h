#pragma once
#include <algorithm>
#include <cstddef>
#include "camera_gui.h"
namespace pocket {
enum class PreviewMode { Panel,FullFit,FullCrop };
inline CameraPreviewRect previewViewport(PreviewMode mode) {return mode==PreviewMode::Panel?CameraPreview:CameraPreviewRect{0,0,240,135};}
inline size_t previewBufferBytes(PreviewMode) {return 240*135*2;}
struct PreviewGeometry {int x,y,w,h;float scale;};
inline PreviewGeometry previewGeometry(PreviewMode mode,unsigned width,unsigned height) {
    auto r=previewViewport(mode);
    if(!width||!height) return {0,0,0,0,0};
    float sx=float(r.w)/width,sy=float(r.h)/height;
    float scale=mode==PreviewMode::FullCrop?std::max(sx,sy):std::min(sx,sy);
    int w=std::max(1,int(width*scale)),h=std::max(1,int(height*scale));
    return {(r.w-w)/2,(r.h-h)/2,w,h,scale};
}
}
