#ifndef PLATFORM_ESP32_CLOCK_H
#define PLATFORM_ESP32_CLOCK_H

#include "core/i_clock.h"

typedef struct { int _unused; } Esp32Clock;

void esp32_clock_init(Esp32Clock* self, IClock* out);

#endif
