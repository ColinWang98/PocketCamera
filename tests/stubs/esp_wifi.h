#pragma once
#include <cstdint>
using esp_err_t=int;
constexpr esp_err_t ESP_OK=0,ESP_ERR_WIFI_STATE=0x3006;
enum wifi_scan_type_t { WIFI_SCAN_TYPE_ACTIVE, WIFI_SCAN_TYPE_PASSIVE };
struct wifi_scan_time_t { struct { uint32_t min,max; } active; uint32_t passive; };
struct wifi_scan_config_t {
    uint8_t* ssid; uint8_t* bssid; uint8_t channel; bool show_hidden;
    wifi_scan_type_t scan_type; wifi_scan_time_t scan_time; uint8_t home_chan_dwell_time;
};
