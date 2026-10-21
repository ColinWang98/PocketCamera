"""Original synthetic mechanical shutter: two damped impacts, no borrowed recording."""
from pathlib import Path
import math,random,struct,wave
r=Path(__file__).resolve().parents[1]
rate=16000;count=2240;rng=random.Random(27);values=[0.0]*count
# Short curtain/latch impacts: noise attack and irregular damped resonances.
for start,gain,decay in [(0.002,1.0,0.009),(0.044,0.82,0.013),(0.078,0.12,0.008)]:
    previous=0.0
    for i in range(int(start*rate),count):
        t=i/rate-start
        noise=rng.uniform(-1,1);high=noise-0.65*previous;previous=noise
        envelope=(1-math.exp(-t/0.0002))*math.exp(-t/decay)
        impact=0.68*high+0.17*math.sin(2*math.pi*1370*t)+0.13*math.sin(2*math.pi*2637*t)+0.12*math.sin(2*math.pi*430*t)
        values[i]+=gain*envelope*impact
peak=max(abs(v) for v in values)
pcm=[round(v/peak*24500*min(1,(count-1-i)/160)) for i,v in enumerate(values)]
pcm[0]=pcm[-1]=0
header='#pragma once\n#include <cstdint>\nnamespace pocket {\n// Original generated 140 ms mechanical click; static Flash data, safe for async playback.\nconstexpr uint32_t ShutterSampleRate=16000;\nconst int16_t ShutterPcm[]={\n'
header+=''.join('    '+','.join(str(v) for v in pcm[i:i+16])+',\n' for i in range(0,count,16))
header+='};\n}\n'
(r/'shared/shutter_sound.h').write_text(header,encoding='utf-8')
with wave.open(str(r/'docs/previews/shutter-v2.7.wav'),'wb') as out:
    out.setnchannels(1);out.setsampwidth(2);out.setframerate(rate);out.writeframes(struct.pack('<'+str(count)+'h',*pcm))
