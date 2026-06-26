#ifndef CORE_PORT_I_WIFI_H
#define CORE_PORT_I_WIFI_H

#include <stdbool.h>

typedef struct {
    void* ctx;
    bool (*connect)(void* ctx, const char* ssid, const char* pass);
    void (*disconnect)(void* ctx);
    bool (*is_connected)(void* ctx);
} IWifi;

#endif
