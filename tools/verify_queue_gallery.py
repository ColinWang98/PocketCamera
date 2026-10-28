"""Host regression suite. Hardware timing and power-loss tests are separate."""
from pathlib import Path
import os, subprocess, sys, time

root=Path(__file__).resolve().parents[1]
logs=root/'.cache/queue-gallery-validation'
logs.mkdir(parents=True,exist_ok=True)
env=os.environ.copy()
env['ZIG_GLOBAL_CACHE_DIR']=str(root/'.cache/zig-host')
results=[]
def run(name,commands):
    at=time.monotonic();passed=True
    with (logs/(name+'.log')).open('w',encoding='utf8') as log:
        for command in commands:
            result=subprocess.run(command,cwd=root,env=env,stdout=log,stderr=subprocess.STDOUT)
            if result.returncode:passed=False;break
    line=f'{name}: {"PASS" if passed else "FAIL"} {time.monotonic()-at:.1f}s'
    results.append(line);print(line,flush=True)
    (logs/'summary.txt').write_text('\n'.join(results)+'\n',encoding='utf8')
    return passed

passed=True
for test in sorted((root/'tests').glob('*test.py')):
    passed=run(test.stem,[[sys.executable,str(test)]]) and passed
# Standalone shared-code tests; the remaining C++ fixtures have dedicated Python drivers.
exclude={'photo_stream_test','speaker_output_test','wifi_scan_fix_test'}
zig=str(root/'.tools/ziglang/zig.exe')
for test in sorted((root/'tests').glob('*test.cpp')):
    if test.stem in exclude:continue
    exe=logs/(test.stem+'.exe')
    passed=run(test.stem,[[zig,'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(root/'shared'),str(test),'-o',str(exe)],[str(exe)]]) and passed
sys.exit(0 if passed else 1)
