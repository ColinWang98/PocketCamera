#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
namespace pocket {
inline uint32_t previewIntervalMs(bool recording) {return recording?200:80;}
class IdleDimmer {
    uint32_t lastActivity=0;
public:
    void activity(uint32_t now) { lastActivity=now; }
    uint8_t tick(uint32_t now,bool busy) {
        if(busy) lastActivity=now;
        return now-lastActivity>=30000?25:120;
    }
};
class PreviewRate {
    uint32_t windowStart=0,windowFrames=0,lastFrame=0;
    unsigned rate=0;
    bool seen=false;
public:
    void reset(uint32_t now) { windowStart=now;windowFrames=0;lastFrame=now;rate=0;seen=false; }
    void frame(uint32_t now) { ++windowFrames;lastFrame=now;seen=true; }
    bool tick(uint32_t now) {
        uint32_t elapsed=now-windowStart;
        if(elapsed<1000) return false;
        rate=uint64_t(windowFrames)*10000/elapsed;windowFrames=0;windowStart=now;return true;
    }
    bool hasFrame() const { return seen; }
    bool stale(uint32_t now) const { return seen&&now-lastFrame>=2000; }
    unsigned fpsTenths(uint32_t now) const { return !seen||stale(now)?0:rate; }
};
inline void formatFreeSpace(char* out,size_t size,bool valid,uint64_t bytes) {
    if(!valid) { std::snprintf(out,size,"SD --");return; }
    uint64_t mib=bytes/(1024*1024);
    if(mib>=1024) std::snprintf(out,size,"SD %llu.%uG",static_cast<unsigned long long>(mib/1024),unsigned(mib%1024*10/1024));
    else std::snprintf(out,size,"SD %lluM",static_cast<unsigned long long>(mib));
}
}
