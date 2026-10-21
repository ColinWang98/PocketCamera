"""Compile actual driver frame selection/capacity and prove held frames cannot restart DMA."""
from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'lib/PY260Camera/driver/cam_hal.c').read_text()
h=(r/'lib/PY260Camera/driver/private_include/cam_hal.h').read_text()
macro=next(line for line in h.splitlines() if line.startswith('#define PY260_JPEG_FRAME_BUFFER_BYTES'))
selection=s[s.index('static bool cam_get_next_frame('):s.index('void IRAM_ATTR ll_cam_send_event')]
give=s[s.index('void cam_give(camera_fb_t'):s.index('void cam_give_all(')]
capacity=s[s.index('size_t cam_frame_buffer_capacity('):]
a=s.index('    if(cam_obj->jpeg_mode){',s.index('esp_err_t cam_config('));b=s.index('    ret = cam_dma_config(config);',a)
sizing=s[a:b]
# Before publication, the production producer must stop DMA and mark the frame held.
producer=s[s.index('} else if (cam_event == CAM_VSYNC_EVENT)'):s.index('//send frame')]
assert producer.index('ll_cam_stop(cam_obj);') < producer.index('cam_obj->frames[frame_pos].en = 0;')
fixture=r'''#include <cassert>
#include <cstdint>
#include <cstddef>
'''+macro+r'''
struct camera_fb_t{struct{uint64_t tv_sec,tv_usec;}timestamp;};
struct Frame {camera_fb_t fb;int en=1;};
struct Cam{Frame*frames;int frame_cnt;size_t fb_size,recv_size;bool jpeg_mode;int width=320,height=240,in_bytes_per_pixel=2,fb_bytes_per_pixel=3;};
Frame frame;Cam camera{&frame,1,PY260_JPEG_FRAME_BUFFER_BYTES,0,true};Cam*cam_obj=&camera;
int dmaStarts=0;bool ll_cam_start(Cam*,int){++dmaStarts;return true;}void ll_cam_do_vsync(Cam*){}uint64_t esp_timer_get_time(){return 100;}
constexpr unsigned MEGA_CCM_PID=0x039e;
'''+selection+give+capacity+r'''
void configure(unsigned sensor_pid){
'''+sizing+r'''
}
int main(){
 configure(MEGA_CCM_PID);assert(camera.fb_size==5242880&&camera.recv_size==2592*1944);
 configure(0x1234);assert(camera.fb_size==2592*1944);
 camera.jpeg_mode=false;configure(MEGA_CCM_PID);assert(camera.fb_size==320*240*3&&camera.recv_size==320*240*2);
 camera.jpeg_mode=true;configure(MEGA_CCM_PID);
 int index=0;frame.en=0;
 for(int i=0;i<30;++i){
  assert(cam_frame_buffer_capacity(&frame.fb)==5242880);
  assert(!cam_start_frame(&index));assert(dmaStarts==i);
  cam_give(&frame.fb);assert(cam_frame_buffer_capacity(&frame.fb)==0);
  assert(cam_start_frame(&index));assert(dmaStarts==i+1);
  frame.en=0; // Producer stops DMA then publishes this frame with en=0.
 }
 camera_fb_t alien;assert(!cam_frame_buffer_capacity(&alien)&&!cam_frame_buffer_capacity(nullptr));
 camera.frame_cnt=2;assert(!cam_frame_buffer_capacity(&frame.fb));camera.frame_cnt=1;
 cam_obj=nullptr;assert(!cam_frame_buffer_capacity(&frame.fb));
}'''
source=r/'.cache/camera_fb_lease_test.cpp';source.write_text(fixture);exe=source.with_suffix('.exe')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-O2','-UNDEBUG','-std=c++17',str(source),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
print('PASS: actual PY260-only5MiB sizing; actual cam_start_frame cannot start DMA while held; exactpointer/singleframe capacity and30lease cycles')
