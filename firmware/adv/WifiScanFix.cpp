#include <esp_wifi.h>
#include <atomic>

namespace { std::atomic<int> scanError{0}; }
namespace pocket { int lastWifiScanError() { return scanError.load(); } }

extern "C" esp_err_t __real_esp_wifi_scan_start(const wifi_scan_config_t*,bool);
// Arduino2.0.17 leaves home_chan_dwell_time and unused scan-time fields
// indeterminate. Rebuild this API argument without patching the installed SDK.
extern "C" esp_err_t __wrap_esp_wifi_scan_start(const wifi_scan_config_t* source,bool block) {
    wifi_scan_config_t fixed{};
    if(source) {
        fixed.ssid=source->ssid; fixed.bssid=source->bssid;
        fixed.channel=source->channel; fixed.show_hidden=source->show_hidden;
        fixed.scan_type=source->scan_type;
        if(source->scan_type==WIFI_SCAN_TYPE_PASSIVE) fixed.scan_time.passive=source->scan_time.passive;
        else fixed.scan_time.active=source->scan_time.active;
        fixed.home_chan_dwell_time=30;
    }
    auto result=__real_esp_wifi_scan_start(source?&fixed:nullptr,block);
    scanError.store(result); return result;
}
