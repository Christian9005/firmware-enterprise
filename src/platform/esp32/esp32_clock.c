#include "esp32_clock.h"
#include "esp_timer.h"

static uint64_t esp32_now_ms(void* ctx)
{
    (void)ctx;
    return (uint64_t)(esp_timer_get_time() / 1000ULL);
}

void esp32_clock_init(Esp32Clock* self, IClock* out)
{
    if (!self || !out) { return; }
    out->ctx = self;
    out->now_ms = esp32_now_ms;
}