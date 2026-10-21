#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace pocket {
// One producer reserves/completes capture buffers; one consumer takes/releases.
// reset() is legal only after the microphone task has stopped.
template<size_t Count> class MicRing {
  enum State : uint8_t { Free, Queued, Ready, Reading };
  std::atomic<uint8_t> state_[Count];
  int completed_[Count]{};
  std::atomic<uint32_t> written_{0}, read_{0};
  int held_=-1;
public:
  MicRing() { reset(); }
  void reset() {
    for(auto& s:state_) s.store(Free);
    written_.store(0); read_.store(0); held_=-1;
  }
  int reserve() {
    for(size_t i=0;i<Count;++i) {
      uint8_t expected=Free;
      if(state_[i].compare_exchange_strong(expected,Queued)) return int(i);
    }
    return -1;
  }
  void cancel(int id) {
    if(id>=0 && size_t(id)<Count) {
      uint8_t expected=Queued;
      state_[id].compare_exchange_strong(expected,Free);
    }
  }
  bool complete(int id) {
    if(id<0 || size_t(id)>=Count) return false;
    uint8_t expected=Queued;
    if(!state_[id].compare_exchange_strong(expected,Ready)) return false;
    auto w=written_.load(std::memory_order_relaxed);
    completed_[w%Count]=id;
    written_.store(w+1,std::memory_order_release);
    return true;
  }
  int take() {
    if(held_>=0) return -1;
    auto r=read_.load(std::memory_order_relaxed);
    if(r==written_.load(std::memory_order_acquire)) return -1;
    held_=completed_[r%Count];
    state_[held_].store(Reading);
    read_.store(r+1,std::memory_order_release);
    return held_;
  }
  void release() {
    if(held_>=0) { state_[held_].store(Free,std::memory_order_release); held_=-1; }
  }
  size_t queued() const {
    size_t count=0;
    for(const auto& s:state_) if(s.load()==Queued) ++count;
    return count;
  }
  bool empty() const {
    for(const auto& s:state_) if(s.load()!=Free) return false;
    return true;
  }
};
}
