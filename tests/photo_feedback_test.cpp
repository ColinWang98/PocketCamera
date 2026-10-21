#include "photo_feedback.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main() {
    using namespace pocket;
    auto shutter=photoCue(PhotoCue::Shutter,true,false);
    auto saved=photoCue(PhotoCue::Saved,true,false);
    auto failed=photoCue(PhotoCue::Failed,true,false);
    assert(!shutter.firstHz && shutter.firstMs && shutter.firstMs+shutter.secondMs<=180);
    assert(saved.firstHz<saved.secondHz && failed.firstHz>failed.secondHz);
    for(auto event:{PhotoCue::Shutter,PhotoCue::Saved,PhotoCue::Failed,PhotoCue::Countdown,PhotoCue::CountdownNear}) {
        assert(photoCue(event,false,false).firstMs==0);
        assert(photoCue(event,true,true).firstMs==0);
    }
    assert(photoCue(PhotoCue::CountdownNear,true,false).firstHz>photoCue(PhotoCue::Countdown,true,false).firstHz);
    puts("PASS: distinct photo cues, mute and microphone-busy gating");
}
