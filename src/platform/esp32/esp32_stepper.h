#ifndef ESP32_STEPPER_H
#define ESP32_STEPPER_H

#include "core/i_stepper.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

typedef struct {
    gpio_num_t step_pin;
    gpio_num_t dir_pin;
    gpio_num_t en_pin;
    gpio_num_t limit_pin;
    bool limit_active_low;

    volatile int32_t current_position;
    volatile int32_t target_position;
    volatile uint32_t steps_per_sec;
    volatile bool is_enabled;
    
    esp_timer_handle_t timer_handle;
    SemaphoreHandle_t mutex;
} Esp32Stepper;

void esp32_stepper_init(Esp32Stepper* self, IStepper* out_interface, 
                        gpio_num_t step_pin, gpio_num_t dir_pin, gpio_num_t en_pin, 
                        gpio_num_t limit_pin, bool limit_active_low);

#endif // ESP32_STEPPER_H
