"""Ensure Music's size-only libmad override cannot change codec tables/algorithm."""
from pathlib import Path
import ast
r=Path(__file__).resolve().parents[1]
s=(r/'tools/adv_lto_sources.py').read_text()
tree=ast.parse(s)
fn=next((n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name=='compact_audio_source'),None)
assert fn is not None, 'Missing bounded MP3 size optimization; existing app slot is too small'
ns={};exec(compile(ast.Module(body=[fn],type_ignores=[]),'<compact_audio_source>','exec'),ns)
original=(r/'.pio/libdeps/adv/ESP8266Audio/src/libmad/layer3.c').read_text()
compact=ns['compact_audio_source'](original)
assert compact!=original
assert compact.replace('#pragma GCC optimize ("Os")','#pragma GCC optimize ("O3")')==original
assert compact.count('#pragma GCC optimize ("Os")')==1
try:ns['compact_audio_source']('unexpected source')
except ValueError:pass
else:raise AssertionError('Unrecognized decoder source must not be silently patched')
print('PASS: MP3 compaction changes only the pinned compile optimization pragma; precision/tables unchanged')
