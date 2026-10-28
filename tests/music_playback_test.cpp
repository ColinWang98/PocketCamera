#include "music_playback.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
int main() {
 for(int m=0;m<4;++m) {
  auto mode=MusicMode(m);
  assert(musicNext(0,0,1,true,mode,12)==-1);
  assert(musicNext(3,1,-1,false,mode,12)==0);
  assert(musicNext(3,2,1,false,mode,12)==0);
 }
 assert(musicNext(3,2,1,true,MusicMode::Sequence,0)==-1);
 assert(musicNext(3,1,1,true,MusicMode::Sequence,0)==2);
 assert(musicNext(3,1,1,true,MusicMode::RepeatOne,0)==1);
 assert(musicNext(3,2,1,true,MusicMode::RepeatAll,0)==0);
 for(int i=0;i<200;++i)for(unsigned r=0;r<200;++r) {
  int n=musicNext(200,i,1,true,MusicMode::Shuffle,r);
  assert(n>=0&&n<200&&n!=i);
 }
 assert(musicNext(1,0,1,true,MusicMode::Shuffle,99)==0);
 assert(musicNext(3,1,1,false,MusicMode::Shuffle,1)==0);
 assert(musicSeek(1000,4000,1000,-1,4)==1000);
 assert(musicSeek(1000,4000,4999,1,4)==4996);
 assert(musicSeek(1000,4000,2001,1,4)==2200);
 assert(musicSeek(0,0,0,1,1)==0);
 assert(musicSeek(0,3,0,1,4)==0);
 assert(musicSeek(100,0xffff0000u,0xffff0000u,1,4)<=0xffff0060u);
 assert(musicPercent(1000,4000,999)==0);
 assert(musicPercent(1000,4000,5001)==100);
 assert(musicPercent(0,0,8)==0);
 assert(musicPercent(0,0xffff0000u,0x7fff8000u)==50);
 puts("PASS: playlist EOF policies, explicit skip, shuffle no-repeat, aligned/clamped seek and large-file progress");
}
