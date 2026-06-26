#include "mqtt_service.h"

void mqtt_service_init(MqttService* svc, const IMqtt* mqtt, const ILog* log)
{
    if (!svc) {
        return;
    }
    svc->mqtt = mqtt;
    svc->log = log;
}

bool mqtt_service_connect(MqttService* svc, const char* uri)
{
    if (!svc || !svc->mqtt || !svc->mqtt->connect) {
        return false;
    }
    return svc->mqtt->connect(svc->mqtt->ctx, uri);
}

void mqtt_service_disconnect(MqttService* svc)
{
    if (!svc || !svc->mqtt || !svc->mqtt->disconnect) {
        return;
    }
    svc->mqtt->disconnect(svc->mqtt->ctx);
}

bool mqtt_service_publish(MqttService* svc, const char* topic, const char* payload, int qos, bool retain)
{
    if (!svc || !svc->mqtt || !svc->mqtt->publish) {
        return false;
    }
    return svc->mqtt->publish(svc->mqtt->ctx, topic, payload, qos, retain);
}

bool mqtt_service_is_connected(const MqttService* svc)
{
    if (!svc || !svc->mqtt || !svc->mqtt->is_connected) {
        return false;
    }
    return svc->mqtt->is_connected(svc->mqtt->ctx);
}