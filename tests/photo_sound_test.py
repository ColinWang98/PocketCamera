"""Verify actual photo sound dispatch, PCM lifetime and mute/microphone guards."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'firmware/adv/main.cpp').read_text(encoding='utf-8')
body=s[s.index('void stopPhotoSound()'):s.index('String uniquePath(')]
fixture=r"""
#include "photo_feedback.h"
#include "shutter_sound.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
struct Speaker {
 int raws=0,tones=0,volume=0;const int16_t* samples=nullptr;size_t count=0;uint32_t rate=0;
 void begin(){}void setVolume(int v){volume=v;}void stop(){}
 void tone(int,int,int,bool){++tones;}
 bool playRaw(const int16_t* p,size_t n,uint32_t hz,bool stereo,uint32_t repeat,int channel,bool stop){
  assert(!stereo&&repeat==1&&channel==0&&stop);++raws;samples=p;count=n;rate=hz;return true;
 }
};
struct {struct Speaker Speaker;} M5Cardputer;
bool cameraUiError=false,dirty=false,photoSounds=true,recordOn=false,videoOn=false,videoWarming=false;
int soundVolume=80;PhotoTone activeCue{};uint32_t cueNext=0,now=0;uint32_t millis(){return now;}
"""+body+r"""
int main(){
 photoSound(PhotoCue::Shutter);
 auto& sp=M5Cardputer.Speaker;
 assert(sp.raws==1&&sp.tones==0&&sp.samples==ShutterPcm&&sp.volume==80);
 assert(sp.rate==16000&&sp.count==2240&&sp.samples[0]==0&&sp.samples[2239]==0);
 long long energy=0;int peak=0;for(size_t i=0;i<sp.count;++i){int v=sp.samples[i];energy+=(long long)v*v;if(v<0)v=-v;if(v>peak)peak=v;}
 assert(peak<30000&&peak>10000&&energy>100000000);
 now=1000;photoSoundTick();assert(sp.tones==0&&sp.raws==1);
 photoSounds=false;photoSound(PhotoCue::Shutter);photoSounds=true;
 recordOn=true;photoSound(PhotoCue::Shutter);recordOn=false;
 videoOn=true;photoSound(PhotoCue::Shutter);videoOn=false;
 videoWarming=true;photoSound(PhotoCue::Shutter);videoWarming=false;
 assert(sp.raws==1&&sp.tones==0);
 photoSound(PhotoCue::Saved);assert(sp.tones==1);now=2000;photoSoundTick();assert(sp.tones==2);
 photoSound(PhotoCue::Countdown);assert(sp.tones==3&&sp.raws==1);
 puts("PASS: real shutter dispatch uses persistent 140ms PCM once, no tone tail, mute/record/video guards and other cues preserved");
}
"""
c=r/'.cache/photo-sound';c.mkdir(parents=True,exist_ok=True);(c/'test.cpp').write_text(fixture,encoding='utf-8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(r/'shared'),str(c/'test.cpp'),'-o',str(c/'test.exe')],check=True,env=env)
subprocess.run([str(c/'test.exe')],check=True)
