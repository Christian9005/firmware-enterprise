#include "esp32_mqtt.h"
#include "esp_event.h"

static void esp32_mqtt_on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    Esp32Mqtt *self = (Esp32Mqtt *) arg;
    if (!self) { return; }

    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)data;
    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: self->connected = true;
            break;
        case MQTT_EVENT_DISCONNECTED: self->connected = false;
            break;
        default: break;
    }
}

static bool esp32_mqtt_connect(void *ctx, const char *uri) {
    Esp32Mqtt *self = (Esp32Mqtt *) ctx;
    if (!self || !uri) { return false; }

    if (self->client) {
        esp_mqtt_client_stop(self->client);
        esp_mqtt_client_destroy(self->client);
        self->client = NULL;
    }

    esp_mqtt_client_config_t cfg = { .broker.address.uri = uri };
    self->client = esp_mqtt_client_init(&cfg);
    if (!self->client) { return false; }

    if (esp_mqtt_client_register_event(self->client, ESP_EVENT_ANY_ID, esp32_mqtt_on_event, self) != ESP_OK) {
        return false;
    }

    return esp_mqtt_client_start(self->client) == ESP_OK;
}

static void esp32_mqtt_disconnect(void* ctx)
{
    Esp32Mqtt* self = (Esp32Mqtt*)ctx;
    if (!self || !self->client) { return; }
    esp_mqtt_client_stop(self->client);
    esp_mqtt_client_destroy(self->client);
    self->client = NULL;
    self->connected = false;
}

static bool esp32_mqtt_publish(void* ctx, const char* topic, const char* payload, int qos, bool retain)
{
    Esp32Mqtt* self = (Esp32Mqtt*)ctx;
    if (!self || !self->client || !topic || !payload) { return false; }
    int msg_id = esp_mqtt_client_publish(self->client, topic, payload, 0, qos, retain);
    return msg_id >= 0;
}

static bool esp32_mqtt_is_connected(void* ctx)
{
    Esp32Mqtt* self = (Esp32Mqtt*)ctx;
    return self ? self->connected : false;
}

void esp32_mqtt_init(Esp32Mqtt* self, IMqtt* out)
{
    if (!self || !out) { return; }
    self->client = NULL;
    self->connected = false;

    out->ctx = self;
    out->connect = esp32_mqtt_connect;
    out->disconnect = esp32_mqtt_disconnect;
    out->publish = esp32_mqtt_publish;
    out->is_connected = esp32_mqtt_is_connected;
}
