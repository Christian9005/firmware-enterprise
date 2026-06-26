#ifndef WIFI_SERVICE_H
#define WIFI_SERVICE_H

#include <stdbool.h>
#include "i_wifi.h"
#include "i_log.h"

typedef struct {
    const IWifi* wifi;
    const ILog* log;
} WifiService;

void wifi_service_init(WifiService* svc, const IWifi* wifi, const ILog* log);
bool wifi_service_connect(WifiService* svc, const char* ssid, const char* pass);
void wifi_service_disconnect(WifiService* svc);
bool wifi_service_is_connected(const WifiService* svc);

#endif