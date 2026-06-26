#ifndef PLATFORM_ESP32_MQTT_H
#define PLATFORM_ESP32_MQTT_H

#include <stdbool.h>
#include "core/i_mqtt.h"
#include "mqtt_client.h"

typedef struct {
    esp_mqtt_client_handle_t client;
    bool connected;
} Esp32Mqtt;

void esp32_mqtt_init(Esp32Mqtt *self, IMqtt* out);

#endif
