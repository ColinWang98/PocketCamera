#include "SpeakerOutput.h"
#include <cassert>
#include <cstdio>

CardputerStub M5Cardputer;
uint32_t clockMs=0;
uint32_t millis() { return clockMs; }
void delay(unsigned long ms) {
  while(ms--) { ++clockMs; M5Cardputer.Speaker.tick(clockMs); }
}
void feed(SpeakerOutput& output,int count) {
  for(int i=0;i<count;++i) {
    int16_t sample[2]={int16_t(i),int16_t(i)};
    unsigned attempts=0;
    while(!output.ConsumeSample(sample)) { assert(++attempts<2000); delay(1); }
  }
}
void reset() { M5Cardputer.Speaker={}; clockMs=0; }
int main() {
  reset();
  SpeakerOutput output;
  assert(output.begin());
  feed(output,37);
  assert(output.stop()); // WAV decoder's normal EOF path.
  assert(M5Cardputer.Speaker.played.size()==37);
  assert(M5Cardputer.Speaker.submitted==std::vector<size_t>{37});
  assert(M5Cardputer.Speaker.pending.empty());
  for(int i=0;i<37;++i) assert(M5Cardputer.Speaker.played[i]==i);

  reset(); assert(output.begin());
  feed(output,1537);
  assert(output.stop());
  assert(M5Cardputer.Speaker.played.size()==1537);
  for(int i=0;i<1537;++i) assert(M5Cardputer.Speaker.played[i]==i);
  assert(M5Cardputer.Speaker.submitted.back()==1);

  reset(); assert(output.begin()); feed(output,513);
  output.abort(); // Explicit user cancellation, before decoder.stop().
  assert(output.stop());
  assert(clockMs==0 && M5Cardputer.Speaker.played.empty());
  assert(M5Cardputer.Speaker.submitted.size()==1);
  int16_t sample[2]={1,1}; assert(!output.ConsumeSample(sample));

  reset(); assert(output.begin()); // begin clears the previous abort.
  output.SetChannels(1); output.SetBitsPerSample(8);
  int16_t unsigned8[2]={255,0}; assert(output.ConsumeSample(unsigned8));
  assert(output.stop()); assert(M5Cardputer.Speaker.played[0]==32512);
  output.SetChannels(2); output.SetBitsPerSample(16);

  reset(); assert(output.begin()); feed(output,3);
  M5Cardputer.Speaker.reject=true;
  assert(!output.stop() && output.failed());
  assert(clockMs<2000 && M5Cardputer.Speaker.pending.empty());

  reset(); assert(output.begin()); feed(output,1025);
  M5Cardputer.Speaker.stuck=true;
  assert(!output.stop() && output.failed());
  assert(clockMs>0 && clockMs<=2000);
  assert(M5Cardputer.Speaker.pending.empty());

  reset(); assert(output.begin()); feed(output,3);
  M5Cardputer.Speaker.stuck=true;
  output.flush();
  assert(output.failed() && clockMs<=2000);
  assert(!output.stop()); // A void flush failure remains observable.

  reset(); assert(output.begin()); feed(output,513);
  M5Cardputer.Speaker.deferredStop=true;
  output.abort();
  assert(M5Cardputer.Speaker.pending.size()==1 && clockMs==0);
  assert(output.begin()); // End must reclaim old buffers before reuse.
  assert(M5Cardputer.Speaker.pending.empty());
  feed(output,37); assert(output.stop());
  assert(M5Cardputer.Speaker.played.size()==37);

  reset(); M5Cardputer.Speaker.beginOK=false;
  assert(!output.begin() && output.failed());
  std::puts("PASS: EOF tail, queued buffer drain, immediate abort, PCM8 conversion and bounded failures");
}
