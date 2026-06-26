#ifndef ESP32_ENCODER_H
#define ESP32_ENCODER_H

#include "core/i_encoder.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

typedef struct {
    gpio_num_t pin_a;
    gpio_num_t pin_b;
    gpio_num_t pin_sw;
    
    volatile int32_t count;
    volatile uint8_t last_state;
    
    volatile bool sw_pressed;
    volatile bool sw_clicked;
    uint32_t last_sw_time_ms;
    
    SemaphoreHandle_t mutex;
} Esp32Encoder;

void esp32_encoder_init(Esp32Encoder* self, IEncoder* out_interface, 
                        gpio_num_t pin_a, gpio_num_t pin_b, gpio_num_t pin_sw);

#endif // ESP32_ENCODER_H
