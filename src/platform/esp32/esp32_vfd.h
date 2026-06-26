#ifndef ESP32_VFD_H
#define ESP32_VFD_H

#include "core/i_vfd.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

typedef struct {
    gpio_num_t pwm_pin;
    gpio_num_t run_pin;
    ledc_channel_t ledc_channel;
    ledc_timer_t ledc_timer;
    ledc_mode_t speed_mode;
    
    volatile bool is_running;
    volatile float current_speed_pct;
} Esp32Vfd;

void esp32_vfd_init(Esp32Vfd* self, IVfd* out_interface, 
                    gpio_num_t pwm_pin, gpio_num_t run_pin);

#endif // ESP32_VFD_H
