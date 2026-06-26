#ifndef CORE_PORT_I_CLOCK_H
#define CORE_PORT_I_CLOCK_H

#include <stdint.h>

typedef struct {
    void* ctx;
    uint64_t (*now_ms)(void* ctx);
} IClock;

#endif
