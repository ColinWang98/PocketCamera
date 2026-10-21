#include <esp_wifi.h>
#include <cassert>
#include <cstring>
#include <cstdio>
extern "C" esp_err_t __wrap_esp_wifi_scan_start(const wifi_scan_config_t*,bool);
namespace pocket { int lastWifiScanError(); }
wifi_scan_config_t seen{};
bool sawNull=false,sawBlock=false;
esp_err_t result=ESP_OK;
extern "C" esp_err_t __real_esp_wifi_scan_start(const wifi_scan_config_t* cfg,bool block) {
    sawNull=!cfg; sawBlock=block; if(cfg) seen=*cfg; return result;
}
int main() {
    wifi_scan_config_t old{};
    uint8_t ssid[]="PocketCam-test";
    old.ssid=ssid; old.channel=1; old.show_hidden=true;
    old.scan_type=WIFI_SCAN_TYPE_ACTIVE; old.scan_time.active={100,300};
    // Model the fields left indeterminate by the pinned Arduino2 WiFiScan.
    old.home_chan_dwell_time=255; old.scan_time.passive=0xdeadbeef;
    assert(__wrap_esp_wifi_scan_start(&old,false)==ESP_OK);
    assert(!sawNull && !sawBlock && seen.ssid==ssid && seen.channel==1 && seen.show_hidden);
    assert(seen.home_chan_dwell_time==30 && seen.scan_time.active.min==100 && seen.scan_time.active.max==300);
    assert(seen.scan_time.passive==0);
    old.scan_type=WIFI_SCAN_TYPE_PASSIVE; old.scan_time.passive=360;
    old.scan_time.active={0xdeadbeef,0xdeadbeef};
    result=ESP_ERR_WIFI_STATE;
    assert(__wrap_esp_wifi_scan_start(&old,true)==result && pocket::lastWifiScanError()==result);
    assert(sawBlock && seen.scan_time.passive==360 && seen.scan_time.active.min==0 && seen.scan_time.active.max==0);
    assert(__wrap_esp_wifi_scan_start(nullptr,false)==result && sawNull);
    puts("PASS: poisoned Arduino scan parameters sanitized; SDK failures preserved");
}
