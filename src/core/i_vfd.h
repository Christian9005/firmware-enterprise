#ifndef CORE_I_VFD_H
#define CORE_I_VFD_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void* ctx;
    void (*init)(void* ctx);
    void (*set_speed)(void* ctx, float percentage); // 0.0 to 100.0%
    void (*start)(void* ctx);
    void (*stop)(void* ctx);
} IVfd;

#endif // CORE_I_VFD_H
