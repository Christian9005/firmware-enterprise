#ifndef PLATFORM_ESP32_WIFI_H
#define PLATFORM_ESP32_WIFI_H

#include <stdbool.h>
#include "core/i_wifi.h"

typedef struct {
    bool connected;
} Esp32Wifi;

bool esp32_wifi_init(Esp32Wifi* self, IWifi* out);

#endif
