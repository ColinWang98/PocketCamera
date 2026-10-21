#pragma once
#include <M5Cardputer.h>
#include "mic_ring.h"

// The caller owns Mic/Speaker exclusively from begin() through end().
// Storage and AVI writes happen only in the caller, never in this callback.
class VideoMic {
public:
  static constexpr uint32_t sampleRate=16000;
  static constexpr size_t bufferSamples=1024, bufferCount=8;

  bool begin() {
    if(running()) return false;
    ring_.reset(); failed_.store(false); callbackActive_.store(false);
    M5Cardputer.Mic.end();
    auto cfg=M5Cardputer.Mic.config();
    cfg.sample_rate=sampleRate;
    cfg.stereo=false;
    M5Cardputer.Mic.config(cfg);
    if(!M5Cardputer.Mic.begin()) return false;
    M5Cardputer.Mic.setBufferReleaseCallback(this,released);
    running_.store(true); accepting_.store(true);
    // Only this first request is published from the caller. All subsequent
    // requests have one producer: the microphone callback.
    if(!queueOne()) { end(); return false; }
    return true;
  }
  bool take(const int16_t*& data,size_t& samples) {
    int id=ring_.take();
    if(id<0) { data=nullptr; samples=0; return false; }
    data=buffers_[id]; samples=bufferSamples; return true;
  }
  void release() { ring_.release(); }
  bool failed() const { return failed_.load(); }
  bool running() const { return running_.load(); }
  void requestStop() { accepting_.store(false); }
  bool drained() const {
    return !accepting_.load() && !callbackActive_.load() && ring_.empty();
  }
  // Normal stop: requestStop(), keep taking/releasing until drained(), end().
  // A caller timeout may call end() directly; any unfinished samples are lost.
  void end() {
    accepting_.store(false);
    if(running_.exchange(false)) {
      M5Cardputer.Mic.end();
      M5Cardputer.Mic.setBufferReleaseCallback(nullptr,nullptr);
    }
    ring_.reset();
  }
private:
  pocket::MicRing<bufferCount> ring_;
  int16_t buffers_[bufferCount][bufferSamples]{};
  std::atomic<bool> accepting_{false}, failed_{false};
  std::atomic<bool> running_{false}, callbackActive_{false};

  void fail() { failed_.store(true); accepting_.store(false); }
  bool queueOne() {
    int id=ring_.reserve();
    if(id<0) { fail(); return false; }
    if(!M5Cardputer.Mic.record(buffers_[id],bufferSamples)) {
      ring_.cancel(id); fail(); return false;
    }
    return true;
  }
  static void released(void* context,void* data,size_t samples) {
    static_cast<VideoMic*>(context)->completed(data,samples);
  }
  void completed(void* data,size_t samples) {
    callbackActive_.store(true);
    int id=-1;
    for(size_t i=0;i<bufferCount;++i) if(data==buffers_[i]) { id=int(i); break; }
    if(samples!=bufferSamples || !ring_.complete(id)) fail();
    while(accepting_.load() && ring_.queued()<2) if(!queueOne()) break;
    callbackActive_.store(false);
  }
};
