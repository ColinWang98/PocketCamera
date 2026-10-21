#pragma once
#include <algorithm>
namespace pocket {
// PY260 exposure compensation enum: neutral, +1, -1, +2, -2, +3, -3.
// These are sensor steps; the vendor does not specify photographic EV units.
inline unsigned exposureRegister(int step) { return step>0?step*2-1:-step*2; }
struct ScrollControl {
    bool exposureMode=false;
    int exposure=0;
    void click(bool locked) { if(!locked) exposureMode=!exposureMode; }
    void turn(int delta,int& zoom,bool locked) {
        if(locked) return;
        if(exposureMode) exposure=std::max(-3,std::min(3,exposure+delta));
        else zoom=std::max(0,std::min(3,zoom+delta));
    }
};
}
