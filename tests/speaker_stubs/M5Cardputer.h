#pragma once
#include "Arduino.h"
#include <deque>
#include <vector>

struct SpeakerStub {
  struct Pending { const int16_t* data; size_t count; };
  std::deque<Pending> pending;
  std::vector<int16_t> played;
  std::vector<size_t> submitted;
  bool reject=false, stuck=false, beginOK=true, deferredStop=false;
  unsigned stops=0;
  bool begin() { return beginOK; }
  void end() { pending.clear(); }
  size_t isPlaying(uint8_t) { return pending.size(); }
  bool playRaw(const int16_t* data,size_t count,uint32_t,bool,uint32_t,int) {
    if(reject || pending.size()>=2) return false;
    pending.push_back({data,count}); submitted.push_back(count); return true;
  }
  void stop(uint8_t=0) { ++stops; if(!deferredStop) pending.clear(); }
  void tick(uint32_t time) {
    if(stuck || pending.empty() || time%10) return;
    const auto p=pending.front();
    played.insert(played.end(),p.data,p.data+p.count);
    pending.pop_front();
  }
};
struct CardputerStub { SpeakerStub Speaker; };
extern CardputerStub M5Cardputer;
