from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
p=root/'firmware/adv/MusicControls.h'
assert p.exists(), 'Music controls not implemented'
fixture=r"""
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <string>
#include <vector>
#include "music_playback.h"
using namespace pocket;
struct String:std::string {using std::string::string;String()=default;String(const std::string&s):std::string(s){};};
enum class Page {Music,Recorder,Home};Page page=Page::Music;
std::vector<String> files{"a.wav","b.mp3","c.wav"};int fileIndex=0,volume=100;
bool dirty=false,paused=false,listDirectory=false;
uint32_t now=0;uint32_t millis(){return now;}uint32_t esp_random(){return 1;}
struct Source {uint32_t size=10000,pos=1000;bool seekOk=true;unsigned getPos(){return pos;}unsigned getSize(){return size;}bool seek(int n,int){if(!seekOk)return false;pos=n;return true;}} source,*audioSource=&source;
struct MusicWav {bool failed(){return false;}unsigned percent(){return 10;}bool seekBy(int){return true;}} wav;
struct MusicMp3 {bool seekTo(unsigned n){return source.seek(n,SEEK_SET);}};
struct Decoder : MusicWav, MusicMp3 {bool run=true,ended=false,fatal=false;void desync(){}bool isRunning(){return run;}bool loop(){if(fatal)run=false;return !ended;}} decode,*decoder=nullptr;
bool audioIsWav=false;
struct {unsigned count=100;bool broken=false;bool begin(){return true;}bool stop(){return true;}bool failed(){return broken;}unsigned samples(){return count;}} audioOut;
struct {struct {void setVolume(int){}} Speaker;} M5Cardputer;
String status;void message(const String&s,bool=false){status=s;dirty=true;}
bool recordOn=false,recordWriteFailed=false;unsigned recordBytes=0;void drainRecording(){}void finishRecording(){}
int plays=0;void stopAudio(){decoder=nullptr;paused=false;}
void playFile(const String&);
"""+p.read_text().replace("#pragma once", "")+(lambda t:t[t.index("void audioTick() {"):t.index("void send(Type",t.index("void audioTick() {"))])((root/"firmware/adv/main.cpp").read_text())+r"""
void playFile(const String& path){++plays;decoder=&decode;musicPath=path;paused=false;musicElapsed=0;musicClockAt=millis();musicError=false;}
int main(){
 musicToggle();assert(plays==1&&decoder&&musicPath=="a.wav");
 musicToggle();assert(paused);now=500;musicTick();assert(musicElapsed==0);
 musicToggle();now=1500;musicTick();assert(musicElapsed==1000);
 musicList=true;fileIndex=2;musicToggle();assert(musicPath=="c.wav"&&!paused);
 // Background directory insertions cannot change the identity of the playing track.
 files.insert(files.begin(),"0.wav");assert(musicIndex()==3);
 musicMode=MusicMode::RepeatOne;musicEnded(false);assert(musicPath=="c.wav"&&decoder);
 musicMode=MusicMode::Sequence;musicEnded(false);assert(!decoder&&musicProgress==100);
 fileIndex=1;musicToggle();musicMode=MusicMode::RepeatAll;musicEnded(false);assert(musicPath=="b.mp3");
 int before=plays;musicEnded(true);assert(!decoder&&musicError&&plays==before);
 listDirectory=true;musicToggle();assert(!decoder);listDirectory=false;
 fileIndex=0;musicToggle();paused=true;source.pos=5000;musicSeekTrack(1);assert(paused&&source.pos==5500);
 source.seekOk=false;musicSeekTrack(1);assert(!decoder&&musicError);
 source.seekOk=true;musicKey('m');assert(musicMode==MusicMode::Shuffle);
 assert(musicKey('l'));assert(!musicList);
 volume=252;musicVolume(1);assert(volume==255);volume=2;musicVolume(-1);assert(volume==0);
 decoder=&decode;decode.ended=true;paused=false;audioOut.count=1;musicMode=MusicMode::RepeatAll;
 before=plays;audioTick();assert(!decoder&&musicError&&plays==before); // Empty/undecodable stream must not auto-loop.
 decode.run=true;decode.fatal=true;decoder=&decode;audioOut.count=900;paused=false;
 before=plays;audioTick();assert(!decoder&&musicError&&plays==before); // Fatal decode after valid PCM is not natural EOF.
 decode.run=true;decode.fatal=false;
 files.clear();fileIndex=0;musicToggle();assert(!decoder);musicSkip(1);assert(!decoder);
 puts("PASS: actual Music controls, EOF/error, scan gate, stable track identity, pause and seek failures");
}
"""
cache=root/'.cache';cpp=cache/'music_controls_test.cpp';cpp.write_text(fixture)
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host');exe=cpp.with_suffix('.exe')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++17','-I'+str(root/'shared'),str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
