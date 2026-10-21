from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1]
assert (r/'shared/photo_progress.h').exists(), 'Photo timing/progress feature is missing'
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
exe=r/'.cache/photo_progress_test.exe'
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17','-I'+str(r/'shared'),str(r/'tests/photo_progress_test.cpp'),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
