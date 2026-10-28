#pragma once
#include <cstdint>
namespace pocket {
enum class MusicMode : uint8_t { Sequence, RepeatOne, RepeatAll, Shuffle };
constexpr const char* MusicModeNames[]={"ORDER","ONE","ALL","SHUFFLE"};
inline int musicNext(int count,int current,int direction,bool ended,MusicMode mode,uint32_t random) {
    if(count<=0)return -1;
    if(current<0 || current>=count)current=0;
    if(ended) {
        if(mode==MusicMode::RepeatOne)return current;
        if(mode==MusicMode::Sequence && current==count-1)return -1;
    }
    if(mode==MusicMode::Shuffle && count>1 && direction>0)return (current+1+random%unsigned(count-1))%count;
    return (current+(direction<0?count-1:1))%count;
}
inline unsigned musicPercent(uint32_t start,uint32_t bytes,uint32_t position) {
    if(!bytes || position<=start)return 0;
    uint32_t used=position-start;
    return used>=bytes?100:unsigned(uint64_t(used)*100/bytes);
}
// Stop at the last complete PCM frame (or byte for MP3), never beyond data.
inline uint32_t musicSeek(uint32_t start,uint32_t bytes,uint32_t position,int direction,uint32_t frame) {
    if(!frame || bytes<frame)return start;
    uint32_t used=position>start?position-start:0;
    int64_t target=int64_t(used)+(direction<0?-1:1)*int64_t(bytes/20?bytes/20:frame);
    uint32_t limit=(bytes/frame-1)*frame;
    uint32_t offset=target<0?0:target>limit?limit:uint32_t(target);
    return start+offset/frame*frame;
}
}
