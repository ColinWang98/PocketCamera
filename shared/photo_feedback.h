#pragma once
#include <cstdint>
namespace pocket {
enum class PhotoCue { Shutter, Saved, Failed, Countdown, CountdownNear };
struct PhotoTone { uint16_t firstHz,firstMs,secondHz,secondMs; };
inline PhotoTone photoCue(PhotoCue event,bool enabled,bool microphoneBusy) {
    if(!enabled || microphoneBusy) return {};
    switch(event) {
    case PhotoCue::Countdown: return {1000,35,0,0};
    case PhotoCue::CountdownNear: return {1600,50,0,0};
    case PhotoCue::Shutter: return {0,140,0,0}; // PCM, not a pitched tone.
    case PhotoCue::Saved: return {1200,45,1800,65};
    case PhotoCue::Failed: return {550,80,330,90};
    }
    return {};
}
}
