"""Real jpge output from production RGB strip logic, independently decoded by Pillow."""
from pathlib import Path
import os,subprocess
from PIL import Image
root=Path(__file__).resolve().parents[1]
cache=root/'.cache/photo-stream-v27';cache.mkdir(parents=True,exist_ok=True)
(cache/'esp_heap_caps.h').write_text('#pragma once\n',encoding='utf-8')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(root/'.cache/zig-photo-v27')
exe=cache/'photo_stream_test.exe'
cmd=[str(root/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17',
     '-I'+str(root/'shared'),'-I'+str(root/'firmware/camera'),
     '-I'+str(root/'lib/PY260Camera/conversions/private_include'),'-I'+str(cache),
     str(root/'tests/photo_stream_test.cpp'),str(root/'lib/PY260Camera/conversions/jpge.cpp'),'-o',str(exe)]
subprocess.run(cmd,check=True,env=env)
subprocess.run([str(exe),str(cache)],check=True)
for w,h in [(2592,1944),(319,241)]:
    for mask in range(5):
        for zoom in [0,3]:
            cw,ch=w//(2 if zoom else 1),h//(2 if zoom else 1)
            x,y=(w-cw)//2,(h-ch)//2
            if mask:
                n,d=[(0,1),(4,3),(3,2),(16,9),(1,1)][mask]
                units=min(cw//n,ch//d);ww,hh=units*n,units*d
                x+=(cw-ww)//2;y+=(ch-hh)//2;cw,ch=ww,hh
            im=Image.open(cache/f'{w}-{h}-z{zoom}-m{mask}.jpg');im.load()
            assert im.size==(cw,ch),(im.size,cw,ch)
            for xx,yy in [(cw//4,ch//4),(cw//2,ch//2),(cw*3//4,ch*3//4)]:
                expected=(30+(x+xx)*190//w,20+(y+yy)*190//h,70)
                actual=im.getpixel((xx,yy))
                assert max(abs(a-b) for a,b in zip(expected,actual))<=5,(w,h,mask,zoom,expected,actual)
print('PASS: 20 native RGB strip JPEGs, 5MP/odd edges, exact crop/zoom, colors/axes, bounded output, cancellation/incomplete tiles')

