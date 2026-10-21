"""Host-execute the complete production WifiCamera with bounded RTOS/HTTP mocks."""
from pathlib import Path
import os
import subprocess

root = Path(__file__).resolve().parents[1]
header = (root / 'firmware/adv/WifiCamera.h').read_text()
for platform in ('Arduino.h', 'WiFi.h', 'HTTPClient.h'):
    header = header.replace(f'#include <{platform}>', '')
# Access only: every production method body compiles unchanged.
header = header.replace('class WifiCamera {', 'class WifiCamera {\npublic:')
fixture = (root / 'tests/adv_transport_fixture.h').read_text()
cases = (root / 'tests/adv_transport_cases.cpp').read_text()
source = root / '.cache/photo_worker_test.cpp'
source.write_text(fixture + '\n' + header + '\n' + cases)
exe = source.with_suffix('.exe')
env = os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR'] = str(root / '.cache/zig-host')
subprocess.run([str(root / '.tools/ziglang/zig.exe'), 'c++', '-O2', '-UNDEBUG',
                '-std=c++17', '-I' + str(root / 'shared'), str(source), '-o', str(exe)],
               check=True, env=env)
subprocess.run([str(exe)], check=True)
