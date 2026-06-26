#include "esp32_wifi.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include <string.h>

static void esp32_wifi_on_event(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    Esp32Wifi* self = (Esp32Wifi*)arg;
    if (!self) { return; }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        self->connected = false;
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        self->connected = true;
    }
}

static bool esp32_wifi_connect(void* ctx, const char* ssid, const char* pass) {
    Esp32Wifi* self = (Esp32Wifi*)ctx;
    if (!self || !ssid ) { return false; }

    wifi_config_t cfg = {0};
    strncpy((char*)cfg.sta.ssid, ssid, sizeof(cfg.sta.ssid) -1);
    if (pass) {
        strncpy((char*)cfg.sta.password, pass, sizeof(cfg.sta.password) -1);
    }
    cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) { return false; }
    if (esp_wifi_set_config(WIFI_IF_STA, &cfg) != ESP_OK) { return false; }
    if (esp_wifi_start() != ESP_OK) { return false; }
    return esp_wifi_connect() == ESP_OK;
}

static void esp32_wifi_disconnect(void* ctx)
{
    (void)ctx;
    esp_wifi_disconnect();
}

static bool esp32_wifi_is_connected(void* ctx)
{
    Esp32Wifi* self = (Esp32Wifi*)ctx;
    return self ? self->connected : false;
}

bool esp32_wifi_init(Esp32Wifi* self, IWifi* out) {
    if (!self || !out) { return false; }
    self->connected = false;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        if (nvs_flash_erase() != ESP_OK) { return false; }
        if (nvs_flash_init() != ESP_OK) { return false; }
    } else if (err != ESP_OK) {
        return false;
    }

    if (esp_netif_init() != ESP_OK) { return false; }
    if (esp_event_loop_create_default() != ESP_OK) { return false; }
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) { return false; }

    if (esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &esp32_wifi_on_event, self) != ESP_OK) { return false; }
    if (esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &esp32_wifi_on_event, self) != ESP_OK) { return false; }

    out->ctx = self;
    out->connect = esp32_wifi_connect;
    out->disconnect = esp32_wifi_disconnect;
    out->is_connected = esp32_wifi_is_connected;
    return true;

}