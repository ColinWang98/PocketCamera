"""Check real C++ LUT sampling against independent floating-point interpolation."""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import random
import re
import subprocess
from PIL import Image

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('generator', root / 'tools/generate_film_luts.py')
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)
# Synthetic level-2 Hald: each RGB axis must survive source-image sampling.
identity = Image.new('RGB', (8, 8))
for b in range(4):
    for g in range(4):
        for r in range(4):
            index = r + 4*(g+4*b)
            identity.putpixel((index%8,index//8), (r*85,g*85,b*85))
for rgb in ((0,0,0),(255,255,255),(255,0,0),(0,255,0),(0,0,255),(19,146,237)):
    assert generator.sample_hald(identity, tuple(v/255 for v in rgb)) == rgb
cache = root / '.cache'
source = cache / 'film_lut_reference.cpp'
source.write_text('''#include "camera_core.h"
#include <cstdio>
int main() { int s,r,g,b; while(scanf("%d %d %d %d",&s,&r,&g,&b)==4) {
auto p=pocket::film({uint8_t(r),uint8_t(g),uint8_t(b)},s);
printf("%d %d %d\\n",p.r,p.g,p.b); } }
''')
exe = cache / 'film_lut_reference.exe'
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(cache / 'zig-host')
subprocess.run([str(root / '.tools/ziglang/zig.exe'), 'c++', '-w', '-std=c++17',
                '-I' + str(root / 'shared'), str(source), '-o', str(exe)], check=True, env=env)
tables = [tuple(map(int, p)) for p in re.findall(r'\{(\d+),(\d+),(\d+)\}',
          (root / 'shared/film_luts.h').read_text())]
count = len(generator.PRESETS) + len(generator.STREET_PRESETS)
assert len(tables) == count * 17 ** 3
rng = random.Random(20261018)
points = [(r,g,b) for b in (0,51,102,153,204,255) for g in (0,51,102,153,204,255) for r in (0,51,102,153,204,255)]
points += [tuple(rng.randrange(256) for _ in range(3)) for _ in range(256)]
request = ''.join(f'{s} {r} {g} {b}\n' for s in range(17,17+count) for r,g,b in points)
actual = [tuple(map(int, row.split())) for row in subprocess.run([str(exe)], input=request, text=True,
          capture_output=True, check=True).stdout.splitlines()]
assert len(actual) == count * len(points)
manifest = json.loads((root / 'third_party/film_luts/manifest.json').read_text())
total_error = 0
max_source_error = 0
for preset, item in enumerate(manifest):
    if 'path' in item:
        path = root / 'third_party/film_luts' / Path(item['path']).name
        assert hashlib.sha256(path.read_bytes()).hexdigest() == item['sha256']
        image = Image.open(path).convert('RGB')
    else:
        assert item['name'] in generator.STREET_PRESETS and item['recipe_version'] == 1
    for index, rgb in enumerate(points):
        values = [v * 16 / 255 for v in rgb]
        low = [min(int(v), 15) for v in values]
        frac = [v-i for v,i in zip(values,low)]
        expected = [0.0]*3
        for z in range(2):
            for y in range(2):
                for x in range(2):
                    pixel = tables[preset*4913 + low[0]+x + 17*(low[1]+y+17*(low[2]+z))]
                    weight = (frac[0] if x else 1-frac[0])*(frac[1] if y else 1-frac[1])*(frac[2] if z else 1-frac[2])
                    for c in range(3): expected[c] += pixel[c]*weight
        got = actual[preset*len(points)+index]
        assert all(abs(got[c]-expected[c]) <= 1.6 for c in range(3)), (item['name'], rgb, got, expected)
        full = (generator.sample_hald(image, tuple(v/255 for v in rgb)) if 'path' in item
                else generator.sample_street(item['name'], tuple(v/255 for v in rgb)))
        errors = [abs(got[c]-full[c]) for c in range(3)]
        total_error += sum(errors)
        max_source_error = max(max_source_error, *errors)
print(f'PASS: {len(actual)} RGB samples match independent trilinear reference; source hashes verified; '
      f'17^3 approximation source MAE={total_error/(len(actual)*3):.2f}/255, max={max_source_error}/255')
