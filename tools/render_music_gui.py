"""Render the production Music GUI; host font approximates the device's 6x8 font."""
from pathlib import Path
import os, subprocess, xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
s = (root/'tests/render_camera_gui.cpp').read_text()
s = s[:s.index('int main(')]
s = s.replace('#include "camera_gui.h"', '#include "music_gui.h"\n#include "camera_gui.h"')
s = s.replace('    void finish()', r'''
    void setClipRect(int x,int y,int w,int h){out<<"<clip x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\"/>\n";}
    void clearClipRect(){out<<"<clip x=\"0\" y=\"0\" width=\"240\" height=\"135\"/>\n";}
    void finish()''')
s += r'''
int main(int argc,char**argv){
 pocket::MusicGuiState state;state.title="03 - Late Night Walk.wav";state.count=16;state.track=2;state.volume=100;state.progress=36;state.mode=pocket::MusicMode::RepeatAll;state.playing=true;state.seconds=1;
 SvgCanvas tape(std::string(argv[1])+"/music-tape.svg",false);pocket::drawMusicGui(tape,state);tape.finish();
 state.list=true;state.cursor=2;state.active=2;state.rows[0]="01 - Street Lights.wav";state.rows[1]="02 - Spring Rain.mp3";state.rows[2]=state.title;state.rows[3]="04 - A Long Song Title.wav";
 SvgCanvas list(std::string(argv[1])+"/music-list.svg",false);pocket::drawMusicGui(list,state);list.finish();
}
'''
cache = root/'.cache'
cpp = cache/'render_music_gui.cpp'
cpp.write_text(s)
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(cache/'zig-host')
exe = cpp.with_suffix('.exe')
subprocess.run([str(root/'.tools/ziglang/zig.exe'), 'c++', '-std=c++17', '-I'+str(root/'shared'), str(cpp), '-o', str(exe)], check=True, env=env)
out = root/'docs/previews'
out.mkdir(exist_ok=True)
subprocess.run([str(exe), str(out)], check=True)
scale = 4
font = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 8*scale)
for source in out.glob('music-*.svg'):
    image = Image.new('RGB', (240*scale, 135*scale))
    clip = (0, 0, 240*scale, 135*scale)
    for e in ET.parse(source).getroot():
        a = e.attrib
        n = lambda k: float(a[k])*scale
        shape = e.tag.split('}')[-1]
        if shape == 'clip':
            clip = (int(n('x')), int(n('y')), int(n('x')+n('width')), int(n('y')+n('height')))
            continue
        layer = image.copy()
        d = ImageDraw.Draw(layer)
        fill = a.get('fill')
        fill = None if fill == 'none' else fill
        stroke = a.get('stroke')
        if shape == 'rect':
            d.rectangle((n('x'), n('y'), n('x')+n('width')-1, n('y')+n('height')-1), fill=fill, outline=stroke, width=scale)
        elif shape == 'circle':
            d.ellipse((n('cx')-n('r'), n('cy')-n('r'), n('cx')+n('r'), n('cy')+n('r')), fill=fill, outline=stroke, width=scale)
        elif shape == 'line':
            d.line((n('x1'), n('y1'), n('x2'), n('y2')), fill=stroke, width=scale)
        elif shape == 'text':
            for i, c in enumerate(e.text or ''):
                d.text((n('x')+i*6*scale, n('y')-7*scale), c, font=font, fill=fill, anchor='lt')
        image.paste(layer.crop(clip), clip)
    image.save(source.with_suffix('.png'))
    print(source.with_suffix('.png'))
