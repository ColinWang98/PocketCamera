"""Render synthetic scene through production Game Boy palettes for comparison."""
from pathlib import Path
import os, subprocess
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
cache=root/'.cache';cache.mkdir(exist_ok=True)
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
exe=cache/'render_gameboy_palettes.exe'
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11','-I'+str(root/'shared'),str(root/'tests/render_gameboy_palettes.cpp'),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe),str(cache)],check=True)
canvas=Image.new('RGB',(1088,280),'#111719');draw=ImageDraw.Draw(canvas)
font=ImageFont.truetype('C:/Windows/Fonts/consola.ttf',20)
for i,name in enumerate(['GB-Cam','GB-Red','GB-Green','GB-Blue']):
 image=Image.open(cache/f'gb-palette-{i}.ppm').resize((256,224),Image.Resampling.NEAREST)
 x=8+i*272;canvas.paste(image,(x,40));draw.text((x,10),name,font=font,fill='#efefdf')
output=root/'docs/previews/gameboy-palettes.png';canvas.save(output);print(output)
