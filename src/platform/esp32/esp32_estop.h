#ifndef ESP32_ESTOP_H
#define ESP32_ESTOP_H

#include "core/i_estop.h"
#include "driver/gpio.h"

typedef struct {
    gpio_num_t pin;
    void (*callback)(void* arg);
    void* callback_arg;
} Esp32Estop;

void esp32_estop_init(Esp32Estop* self, IEstop* out_interface, gpio_num_t pin);

#endif // ESP32_ESTOP_H
