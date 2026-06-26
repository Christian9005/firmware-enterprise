#ifndef PLATFORM_ESP32_LOG_H
#define PLATFORM_ESP32_LOG_H

#include "core/i_log.h"

typedef struct {
    const char* default_tag;
} Esp32Log;

void esp32_log_init(Esp32Log* self, ILog* out, const char* default_tag);

#endif
