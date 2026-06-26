#ifndef MQTT_SERVICE_H
#define MQTT_SERVICE_H

#include <stdbool.h>
#include "i_mqtt.h"
#include "i_log.h"

typedef struct {
    const IMqtt* mqtt;
    const ILog* log;
} MqttService;

void mqtt_service_init(MqttService* svc, const IMqtt* mqtt, const ILog* log);
bool mqtt_service_connect(MqttService* svc, const char* uri);
void mqtt_service_disconnect(MqttService* svc);
bool mqtt_service_publish(MqttService* svc, const char* topic, const char* payload, int qos, bool retain);
bool mqtt_service_is_connected(const MqttService* svc);

#endif