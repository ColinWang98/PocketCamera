from pathlib import Path
import re,subprocess,os
r=Path.cwd();s=(r/'firmware/adv/main.cpp').read_text()
capacity=re.search(r'constexpr size_t JpegCapacity=([^;]+);',s).group(1)
condition=re.search(r'if\((!expected \|\| expected>CameraMaxTransferJpeg.*?)\) \{',s).group(1)
src=r/'.cache/preview_capacity_test.cpp'
src.write_text('''#include <cstddef>\n#include <cassert>\n#include <cstdio>\nconstexpr size_t JpegCapacity='''+capacity+''';
constexpr size_t CameraMaxTransferJpeg=5*1024*1024;
bool rejected(size_t expected,bool savePhoto,bool available=true){char byte;char* jpegBuffer=available?&byte:nullptr;return '''+condition+''';}
int main(){assert(!rejected(74597,false));assert(!rejected(14739,false));assert(rejected(JpegCapacity+1,false));assert(rejected(0,false));assert(rejected(100,false,false));assert(!rejected(1500000,true));assert(!rejected(2572415,true));assert(rejected(CameraMaxTransferJpeg+1,true));puts("PASS: observed 74597-byte preview accepted; invalid/oversize/missing buffer rejected; photo streaming unchanged");}
''')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17',str(src),'-o',str(src.with_suffix('.exe'))],check=True,env=env)
subprocess.run([str(src.with_suffix('.exe'))],check=True)
