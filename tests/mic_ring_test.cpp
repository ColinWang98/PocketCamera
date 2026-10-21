#include "mic_ring.h"
#include <cassert>
#include <cstdio>
#include <thread>

int main() {
  pocket::MicRing<8> ring;
  assert(ring.empty());
  int a=ring.reserve(), b=ring.reserve();
  assert(a>=0 && b>=0 && a!=b && ring.queued()==2);
  assert(ring.take()==-1);
  // Delivery order follows completion, not the numerical slot identity.
  assert(ring.complete(b));
  assert(ring.complete(a));
  assert(!ring.complete(a));
  assert(ring.take()==b);
  assert(ring.take()==-1); // A consumer may hold only one buffer.
  ring.release();
  assert(ring.take()==a);
  int ids[7];
  for(int i=0;i<7;++i) { ids[i]=ring.reserve(); assert(ids[i]>=0 && ids[i]!=a); }
  assert(ring.reserve()==-1); // Never overwrite a reader or queued audio.
  ring.release();
  for(int i=0;i<7;++i) assert(ring.complete(ids[i]));
  for(int i=0;i<7;++i) { assert(ring.take()==ids[i]); ring.release(); }
  assert(ring.empty());
  int c=ring.reserve(); ring.cancel(c);
  assert(ring.empty() && ring.take()==-1);
  for(int i=0;i<32;++i) {
    c=ring.reserve(); assert(c>=0 && ring.complete(c));
    assert(ring.take()==c); ring.release(); assert(ring.empty());
  }
  // Exercise publication and reuse with capture and storage on separate tasks.
  int samples[8]{};
  constexpr int rounds=10000;
  std::thread capture([&] {
    for(int n=1;n<=rounds;++n) {
      int id;
      while((id=ring.reserve())<0) std::this_thread::yield();
      samples[id]=n;
      assert(ring.complete(id));
    }
  });
  for(int n=1;n<=rounds;++n) {
    int id;
    while((id=ring.take())<0) std::this_thread::yield();
    assert(samples[id]==n);
    ring.release();
  }
  capture.join();
  assert(ring.empty());
  std::puts("PASS: microphone ownership, completion ordering, overflow, cancellation and drain");
}
