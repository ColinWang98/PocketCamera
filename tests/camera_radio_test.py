"""Compile the actual camera Wi-Fi power-save lifecycle against a radio spy."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
s=(root/'firmware/adv/main.cpp').read_text()
a=s.find('void cameraRadio(bool active)');assert a>=0, 'camera radio still uses ordinary Wi-Fi sleep during preview'
b=s.index('void startCameraNetwork()',a)
block=s[a:b]
fixture=r'''
#include <cassert>
#include <cstdio>
enum wifi_ps_type_t {WIFI_PS_NONE,WIFI_PS_MIN_MODEM,WIFI_PS_MAX_MODEM};
bool cameraRadioActive=false;wifi_ps_type_t cameraPreviousSleep=WIFI_PS_MIN_MODEM;
struct Radio {wifi_ps_type_t mode=WIFI_PS_MAX_MODEM;int sets=0;
 wifi_ps_type_t getSleep(){return mode;}bool setSleep(wifi_ps_type_t next){mode=next;++sets;return true;}} WiFi;
'''+block+r'''
int main(){
 cameraRadio(false);assert(WiFi.sets==0);
 cameraRadio(true);assert(WiFi.mode==WIFI_PS_NONE&&WiFi.sets==1);
 cameraRadio(true);assert(WiFi.sets==1);
 cameraRadio(false);assert(WiFi.mode==WIFI_PS_MAX_MODEM&&WiFi.sets==2);
 WiFi.mode=WIFI_PS_NONE;cameraRadio(true);cameraRadio(false);assert(WiFi.mode==WIFI_PS_NONE);
 puts("PASS: preview disables modem sleep, repeated entry is stable, exit restores previous radio policy");
}
'''
assert 'cameraRadio(true)' in s[s.index('void startCameraNetwork()'):s.index('void leaveCameraNetwork()')]
assert 'cameraRadio(false)' in s[s.index('void leaveCameraNetwork()'):s.index('void cameraNetworkTick()')]
cache=root/'.cache';cpp=cache/'camera_radio_test.cpp';cpp.write_text(fixture)
exe=cache/'camera_radio_test.exe';env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(cache/'zig-host')
subprocess.run([str(root/'.tools/ziglang/zig.exe'),'c++','-std=c++11',str(cpp),'-o',str(exe)],check=True,env=env)
subprocess.run([str(exe)],check=True)
