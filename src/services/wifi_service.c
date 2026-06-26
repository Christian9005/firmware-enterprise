#include "wifi_service.h"

void wifi_service_init(WifiService* svc, const IWifi* wifi, const ILog* log)
{
    if (!svc) {
        return;
    }
    svc->wifi = wifi;
    svc->log = log;
}

bool wifi_service_connect(WifiService* svc, const char* ssid, const char* pass)
{
    if (!svc || !svc->wifi || !svc->wifi->connect) {
        return false;
    }
    return svc->wifi->connect(svc->wifi->ctx, ssid, pass);
}

void wifi_service_disconnect(WifiService* svc)
{
    if (!svc || !svc->wifi || !svc->wifi->disconnect) {
        return;
    }
    svc->wifi->disconnect(svc->wifi->ctx);
}

bool wifi_service_is_connected(const WifiService* svc)
{
    if (!svc || !svc->wifi || !svc->wifi->is_connected) {
        return false;
    }
    return svc->wifi->is_connected(svc->wifi->ctx);
}