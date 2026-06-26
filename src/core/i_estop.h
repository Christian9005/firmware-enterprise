#ifndef CORE_I_ESTOP_H
#define CORE_I_ESTOP_H

#include <stdbool.h>

typedef struct {
    void* ctx;
    void (*init)(void* ctx, void (*callback)(void* arg), void* arg);
    bool (*is_pressed)(void* ctx);
} IEstop;

#endif // CORE_I_ESTOP_H
