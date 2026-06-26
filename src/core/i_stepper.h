#ifndef CORE_I_STEPPER_H
#define CORE_I_STEPPER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void* ctx;
    void (*enable)(void* ctx, bool enable);
    void (*move_to)(void* ctx, int32_t target_steps);
    void (*move_steps)(void* ctx, int32_t steps);
    int32_t (*get_position)(void* ctx);
    void (*set_position)(void* ctx, int32_t steps);
    void (*set_speed)(void* ctx, uint32_t steps_per_sec);
    bool (*is_running)(void* ctx);
    void (*stop)(void* ctx);
    bool (*get_limit_switch)(void* ctx);
} IStepper;

#endif // CORE_I_STEPPER_H
