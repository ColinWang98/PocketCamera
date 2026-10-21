#include "scroll_control.h"
#include "wifi_config.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
int main() {
    ScrollControl control; int zoom=0;
    control.turn(1,zoom,false); assert(zoom==1 && control.exposure==0);
    control.click(false); control.turn(1,zoom,false);
    assert(control.exposureMode && zoom==1 && control.exposure==1);
    for(int i=0;i<20;i++) control.turn(1,zoom,false);
    assert(control.exposure==3);
    for(int i=0;i<20;i++) control.turn(-1,zoom,false);
    assert(control.exposure==-3);
    control.click(true); control.turn(1,zoom,true);
    assert(control.exposureMode && control.exposure==-3 && zoom==1);
    control.click(false); control.turn(-100,zoom,false); assert(zoom==0);
    control.turn(100,zoom,false); assert(zoom==3);
    const int expected[]={6,4,2,0,1,3,5};
    for(int ec=-3;ec<=3;ec++) assert(exposureRegister(ec)==expected[ec+3]);
    CameraRequest r;
    assert(parseCameraRequest("1","preview","0","0","0",25,r));
    assert(r.exposure==0);
    assert(parseCameraRequest("1","capture","0","0","1",25,r,nullptr,"6"));
    assert(r.exposure==6);
    assert(!parseCameraRequest("1","preview","0","0","0",25,r,nullptr,"7"));
    assert(!parseCameraRequest("1","preview","0","0","0",25,r,nullptr,"-1"));
    assert(!parseCameraRequest("1","preview","0","0","0",25,r,nullptr,""));
    puts("PASS: scroll mode, bounds, busy lock, sensor mapping and request validation");
}
