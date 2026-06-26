#ifndef CORE_PORT_I_MQTT_H
#define CORE_PORT_I_MQTT_H

#include <stdbool.h>

typedef struct {
    void* ctx;
    bool (*connect)(void* ctx, const char* uri);
    void (*disconnect)(void* ctx);
    bool (*publish)(void* ctx, const char* topic, const char* payload, int qos, bool retain);
    bool (*is_connected)(void* ctx);
} IMqtt;

#endif
