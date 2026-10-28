from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
assert (root/'firmware/adv/MusicWav.h').exists(), 'WAV frame-safe seeking missing'
fixture=r"""
#include "MusicWav.h"
#include <vector>
#include <cassert>
DevNullOut silencedLogger;Print* audioLogger=&silencedLogger;
struct Source:AudioFileSource {
 std::vector<uint8_t> bytes;uint32_t pos=0;bool open=true,failSeek=false;unsigned failAt=0xffffffff;
 uint32_t read(void*p,uint32_t n)override{if(pos>=failAt)return 0;n=std::min(n,uint32_t(bytes.size()-pos));memcpy(p,bytes.data()+pos,n);pos+=n;return n;}
 bool seek(int32_t p,int)override{if(failSeek||p<0||p>bytes.size())return false;pos=p;return true;}
 bool isOpen()override{return open;}bool close()override{open=false;return true;}
 uint32_t getPos()override{return pos;}uint32_t getSize()override{return bytes.size();}
 void u16(unsigned n){bytes.push_back(n);bytes.push_back(n>>8);}void u32(unsigned n){u16(n);u16(n>>16);}
 Source(int channels,int bits){
  for(char c:std::string("RIFF"))bytes.push_back(c);u32(40+4000);
  for(char c:std::string("WAVEfmt "))bytes.push_back(c);u32(16);u16(1);u16(channels);u32(8000);u32(8000*channels*bits/8);u16(channels*bits/8);u16(bits);
  for(char c:std::string("data"))bytes.push_back(c);u32(4000);bytes.resize(4044);bytes.insert(bytes.end(),100,0x77);
 }
};
struct Output:AudioOutput {int budget=0;bool begin()override{return true;}bool stop()override{return true;}bool ConsumeSample(int16_t*)override{if(!budget)return false;--budget;return true;}};
int main(){
 for(int channels:{1,2})for(int bits:{8,16}) {
  Source source(channels,bits);Output out;MusicWav wav;
  assert(wav.begin(&source,&out));assert(wav.percent()==0);
  assert(wav.seekBy(1));assert(source.getPos()==244&&wav.percent()==5);
  out.budget=20;wav.loop();assert(wav.percent()>=5);
  for(int i=0;i<30;++i)assert(wav.seekBy(1));
  assert(source.getPos()<=4044-channels*bits/8); // Never seeks into LIST or beyond PCM.
  for(int i=0;i<30;++i)assert(wav.seekBy(-1));assert(source.getPos()==44);
  source.failSeek=true;assert(!wav.seekBy(1));assert(source.getPos()==44);
  source.failSeek=false;out.budget=5000;wav.loop();assert(!wav.isRunning());
 }
 Source truncated(2,16);truncated.bytes.resize(3000);Output truncatedOut;MusicWav truncatedWav;assert(!truncatedWav.begin(&truncated,&truncatedOut));truncatedWav.stop();
 Source broken(2,16);Output out;MusicWav wav;assert(wav.begin(&broken,&out));broken.failAt=1000;out.budget=5000;wav.loop();assert(!wav.isRunning()&&wav.failed());
 puts("PASS: real pinned WAV decoder seeks mono/stereo 8/16-bit on PCM frames, resets read-ahead, excludes trailing chunks and handles seek failure");
}
"""
fixture=fixture.replace('#include <vector>','#include <vector>\n#include <string>\n#include <algorithm>')
cache=root/'.cache';cpp=cache/'music_wav_test.cpp';cpp.write_text(fixture)
lib=root/'.pio/libdeps/adv/ESP8266Audio/src'
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host');exe=cpp.with_suffix('.exe')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++17','-I'+str(root/'tests/music_stubs'),'-I'+str(root/'firmware/adv'),'-I'+str(root/'shared'),'-I'+str(lib),str(cpp),str(lib/'AudioGeneratorWAV.cpp'),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
