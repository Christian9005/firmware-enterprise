#include "esp32_log.h"
#include "esp_log.h"

static void esp32_log_write(void* ctx, LogLevel level, const char* tag, const char* msg)
{
    Esp32Log* self = (Esp32Log*)ctx;
    const char* use_tag = tag ? tag : (self ? self->default_tag : "APP");

    switch (level) {
        case LOG_LEVEL_INFO:  ESP_LOGI(use_tag, "%s", msg); break;
        case LOG_LEVEL_WARN:  ESP_LOGW(use_tag, "%s", msg); break;
        case LOG_LEVEL_ERROR: ESP_LOGE(use_tag, "%s", msg); break;
        default: ESP_LOGI(use_tag, "%s", msg); break;
    }
}

void esp32_log_init(Esp32Log* self, ILog* out, const char* default_tag) {
    if (!self || !out) { return; }
    self->default_tag = default_tag ? default_tag : "APP";
    out->ctx = self;
    out->write = esp32_log_write;
}