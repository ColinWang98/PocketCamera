"""Decode generated CBR/VBR MP3s with the pinned libmad and test fresh-decoder seeks.

Host -O3/-Os equality is supplementary: target listening/load is a separate check.
"""
from pathlib import Path
import os, subprocess, concurrent.futures

root = Path(__file__).resolve().parents[1]
cache = root/'.cache/music-mp3'
cache.mkdir(parents=True, exist_ok=True)
lib = root/'.pio/libdeps/adv/ESP8266Audio/src'
stub = root/'tests/music_stubs'
zig = str(root/'.tools/ziglang/zig.exe')
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(root/'.cache/zig-host')

def run(cmd):
    subprocess.run(cmd, check=True, env=env, stdout=subprocess.DEVNULL)

ffmpeg = next((root/'.tools/imageio_ffmpeg/binaries').glob('ffmpeg-*.exe'))
for name, channels, bitrate in [('mono', '1', ['-b:a', '64k']), ('stereo', '2', ['-b:a', '192k']), ('vbr', '2', ['-q:a', '3'])]:
    run([str(ffmpeg), '-hide_banner', '-loglevel', 'error', '-y', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=44100:duration=3', '-ac', channels, '-codec:a', 'libmp3lame', *bitrate, str(cache/(name+'.mp3'))])

cpp = cache/'decode.cpp'
cpp.write_text(r'''
#include "MusicMp3.h"
#undef stack
#undef NDEBUG
#include <cassert>
#include <vector>
#include <fstream>
#include <algorithm>
DevNullOut silencedLogger;Print* audioLogger=&silencedLogger;
struct Source:AudioFileSource {
 std::vector<uint8_t> data;unsigned pos=0;bool opened=true;
 Source(const char*path){std::ifstream f(path,std::ios::binary);data.assign(std::istreambuf_iterator<char>(f),{});}
 uint32_t read(void*dst,uint32_t n)override{n=std::min(n,unsigned(data.size()-pos));memcpy(dst,data.data()+pos,n);pos+=n;return n;}
 bool seek(int32_t p,int)override{if(p<0||p>data.size())return false;pos=p;return true;}
 bool close()override{opened=false;return true;}bool isOpen()override{return opened;}
 uint32_t getSize()override{return data.size();}uint32_t getPos()override{return pos;}
};
struct Out:AudioOutput {
 unsigned budget=0,count=0;uint64_t hash=1469598103934665603ull;
 bool begin()override{return true;}bool stop()override{return true;}
 bool ConsumeSample(int16_t*s)override{if(!budget)return false;--budget;++count;for(int i=0;i<2;++i){hash^=uint16_t(s[i]);hash*=1099511628211ull;}return true;}
};
int main(int argc,char**argv){
 for(unsigned percent:{0,5,50,95}) {
  Source source(argv[1]);Out out;MusicMp3 decoder;
  assert(decoder.begin(&source,&out));
  if(percent){assert(decoder.seekTo(uint64_t(source.getSize())*percent/100));}
  unsigned loops=0;bool running=true;
  while(running&&++loops<10000){out.budget=512;running=decoder.loop();}
  fprintf(stderr,"case=%s percent=%u running=%d loops=%u samples=%u pos=%u/%u\n",argv[1],percent,running,loops,out.count,source.getPos(),source.getSize());
  assert(!running&&loops<10000&&out.count>100);
  printf("%u %u %llu\n",percent,out.count,(unsigned long long)out.hash);decoder.stop();
 }
}
''')
common = []

def compile_source(path):
    obj = cache/(path.stem+'.o')
    run([zig, 'cc', '-O3', '-Wno-unknown-pragmas', '-Wno-implicit-function-declaration', '-I'+str(stub), '-I'+str(lib/'libmad'), '-c', str(path), '-o', str(obj)])
    return str(obj)

with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    common = list(pool.map(compile_source, [p for p in (lib/'libmad').glob('*.c') if p.name != 'layer3.c']))
outputs = []
for opt in ['O3', 'Os']:
    obj = cache/('layer3-'+opt+'.o')
    run([zig, 'cc', '-'+opt, '-Wno-unknown-pragmas', '-Wno-implicit-function-declaration', '-I'+str(stub), '-I'+str(lib/'libmad'), '-c', str(lib/'libmad/layer3.c'), '-o', str(obj)])
    exe = cache/('decode-'+opt+'.exe')
    run([zig, 'c++', '-std=c++17', '-O2', '-DCORE_MOCK', '-I'+str(stub), '-I'+str(lib), '-I'+str(root/'firmware/adv'), str(cpp), str(lib/'AudioGeneratorMP3.cpp'), *common, str(obj), '-o', str(exe)])
    outputs.append([subprocess.check_output([str(exe), str(cache/(name+'.mp3'))], timeout=20) for name in ['mono', 'stereo', 'vbr']])
assert outputs[0] == outputs[1], 'Optimization changed decoded PCM'
print('PASS: real MP3 CBR mono/stereo and VBR decode/seek at 0/5/50/95%; host O3/Os PCM identical')
