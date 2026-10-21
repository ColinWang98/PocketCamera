#pragma once
#include "sdkconfig.h"
// The vendor driver uses native ESP-IDF log tags. Arduino's tag-less
// compatibility macros are incompatible with this fork.
#undef CONFIG_ARDUHAL_ESP_LOG
#undef CONFIG_MEGA_CCM_SUPPORT
#define CONFIG_MEGA_CCM_SUPPORT 1
#undef CONFIG_SCCB_CLK_FREQ
#define CONFIG_SCCB_CLK_FREQ 1000
#undef CONFIG_SCCB_HARDWARE_I2C_PORT1
#define CONFIG_SCCB_HARDWARE_I2C_PORT1 1
