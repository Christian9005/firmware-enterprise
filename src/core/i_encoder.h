#ifndef CORE_I_ENCODER_H
#define CORE_I_ENCODER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void* ctx;
    void (*init)(void* ctx);
    int32_t (*get_count)(void* ctx);
    void (*set_count)(void* ctx, int32_t count);
    bool (*is_button_pressed)(void* ctx);
    bool (*get_button_clicked)(void* ctx); // Returns true once per click, clears flag
} IEncoder;

#endif // CORE_I_ENCODER_H
