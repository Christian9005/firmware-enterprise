#include "esp32_vfd.h"
#include "esp_log.h"

static const char* TAG = "ESP32_VFD";

static void impl_set_speed(void* ctx, float percentage)
{
    Esp32Vfd* self = (Esp32Vfd*)ctx;
    if (percentage < 0.0f) percentage = 0.0f;
    if (percentage > 100.0f) percentage = 100.0f;

    self->current_speed_pct = percentage;

    // Calculate duty cycle: 10-bit resolution -> 0 to 1023
    // If VFD is running, set the calculated duty; if stopped, keep duty at 0
    uint32_t duty = 0;
    if (self->is_running) {
        duty = (uint32_t)((percentage / 100.0f) * 1023.0f);
    }

    ledc_set_duty(self->speed_mode, self->ledc_channel, duty);
    ledc_update_duty(self->speed_mode, self->ledc_channel);

    ESP_LOGD(TAG, "Speed set to %.1f%% (Duty: %lu)", percentage, duty);
}

static void impl_start(void* ctx)
{
    Esp32Vfd* self = (Esp32Vfd*)ctx;
    if (self->is_running) return;

    self->is_running = true;
    gpio_set_level(self->run_pin, 1); // Activate RUN relay

    // Set the duty cycle back to the configured speed percentage
    impl_set_speed(self, self->current_speed_pct);

    ESP_LOGI(TAG, "VFD Started. Speed: %.1f%%", self->current_speed_pct);
}

static void impl_stop(void* ctx)
{
    Esp32Vfd* self = (Esp32Vfd*)ctx;
    if (!self->is_running) return;

    self->is_running = false;
    gpio_set_level(self->run_pin, 0); // Deactivate RUN relay

    // Clear PWM duty for safety
    ledc_set_duty(self->speed_mode, self->ledc_channel, 0);
    ledc_update_duty(self->speed_mode, self->ledc_channel);

    ESP_LOGI(TAG, "VFD Stopped");
}

static void impl_init(void* ctx)
{
    Esp32Vfd* self = (Esp32Vfd*)ctx;

    // 1. Configure LEDC Timer
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = self->speed_mode,
        .duty_resolution  = LEDC_TIMER_10_BIT,
        .timer_num        = self->ledc_timer,
        .freq_hz          = 1000,  // 1 kHz frequency
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    // 2. Configure LEDC Channel
    ledc_channel_config_t ledc_channel = {
        .speed_mode     = self->speed_mode,
        .channel        = self->ledc_channel,
        .timer_sel      = self->ledc_timer,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = self->pwm_pin,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_channel);

    // 3. Configure RUN Relay GPIO Pin
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << self->run_pin);
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);

    gpio_set_level(self->run_pin, 0); // Initial state: Stopped

    self->is_running = false;
    self->current_speed_pct = 0.0f;

    ESP_LOGI(TAG, "LEDC and RUN pin configured. PWM: %d, RUN Relay: %d", 
             self->pwm_pin, self->run_pin);
}

void esp32_vfd_init(Esp32Vfd* self, IVfd* out_interface, 
                    gpio_num_t pwm_pin, gpio_num_t run_pin)
{
    self->pwm_pin = pwm_pin;
    self->run_pin = run_pin;
    self->ledc_channel = LEDC_CHANNEL_0;
    self->ledc_timer = LEDC_TIMER_0;
    self->speed_mode = LEDC_LOW_SPEED_MODE;
    self->is_running = false;
    self->current_speed_pct = 0.0f;

    out_interface->ctx = self;
    out_interface->init = impl_init;
    out_interface->set_speed = impl_set_speed;
    out_interface->start = impl_start;
    out_interface->stop = impl_stop;
}
