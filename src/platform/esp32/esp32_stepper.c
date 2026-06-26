#include "esp32_stepper.h"
#include "esp_log.h"
#include "rom/ets_sys.h"

static const char* TAG = "ESP32_STEPPER";

// Helper macro to lock/unlock mutex safely
#define LOCK(mutex)   xSemaphoreTake(mutex, portMAX_DELAY)
#define UNLOCK(mutex) xSemaphoreGive(mutex)

static void stepper_timer_callback(void* arg)
{
    Esp32Stepper* self = (Esp32Stepper*)arg;
    if (!self->is_enabled) {
        return;
    }

    LOCK(self->mutex);

    int32_t cur = self->current_position;
    int32_t tgt = self->target_position;

    if (cur == tgt) {
        UNLOCK(self->mutex);
        esp_timer_stop(self->timer_handle);
        return;
    }

    // Determine direction
    int dir = (tgt > cur) ? 1 : -1;

    // Check limit switch safety
    // Limit switch active low or active high
    bool limit_triggered = false;
    if (self->limit_pin != GPIO_NUM_NC) {
        int val = gpio_get_level(self->limit_pin);
        limit_triggered = self->limit_active_low ? (val == 0) : (val == 1);
    }

    // If moving down (towards limit, usually dir = -1) and limit is triggered, halt
    // We assume moving towards negative steps is moving towards limit switch
    if (limit_triggered && dir == -1) {
        self->target_position = self->current_position; // Stop here
        UNLOCK(self->mutex);
        esp_timer_stop(self->timer_handle);
        return;
    }

    // Set DIR pin
    gpio_set_level(self->dir_pin, (dir == 1) ? 1 : 0);

    // Pulse STEP pin
    gpio_set_level(self->step_pin, 1);
    ets_delay_us(5); // Minimum 5 microsecond pulse width
    gpio_set_level(self->step_pin, 0);

    // Update position
    self->current_position += dir;

    UNLOCK(self->mutex);
}

static void impl_enable(void* ctx, bool enable)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    self->is_enabled = enable;
    // Driver EN pin is usually active LOW. So enable=true -> level=0, enable=false -> level=1
    gpio_set_level(self->en_pin, enable ? 0 : 1);
    if (!enable) {
        esp_timer_stop(self->timer_handle);
    }
    UNLOCK(self->mutex);
}

static void start_timer_if_needed(Esp32Stepper* self)
{
    if (!self->is_enabled || self->steps_per_sec == 0) {
        return;
    }

    // Check if timer is already running
    if (esp_timer_is_active(self->timer_handle)) {
        return;
    }

    if (self->current_position != self->target_position) {
        uint64_t period_us = 1000000 / self->steps_per_sec;
        esp_timer_start_periodic(self->timer_handle, period_us);
    }
}

static void impl_move_to(void* ctx, int32_t target_steps)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    self->target_position = target_steps;
    start_timer_if_needed(self);
    UNLOCK(self->mutex);
}

static void impl_move_steps(void* ctx, int32_t steps)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    self->target_position = self->current_position + steps;
    start_timer_if_needed(self);
    UNLOCK(self->mutex);
}

static int32_t impl_get_position(void* ctx)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    int32_t pos = self->current_position;
    UNLOCK(self->mutex);
    return pos;
}

static void impl_set_position(void* ctx, int32_t steps)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    self->current_position = steps;
    self->target_position = steps;
    esp_timer_stop(self->timer_handle);
    UNLOCK(self->mutex);
}

static void impl_set_speed(void* ctx, uint32_t steps_per_sec)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    if (steps_per_sec < 1) steps_per_sec = 1;
    self->steps_per_sec = steps_per_sec;
    
    // If timer is running, restart it with the new speed
    if (esp_timer_is_active(self->timer_handle)) {
        esp_timer_stop(self->timer_handle);
        uint64_t period_us = 1000000 / self->steps_per_sec;
        esp_timer_start_periodic(self->timer_handle, period_us);
    }
    UNLOCK(self->mutex);
}

static bool impl_is_running(void* ctx)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    return esp_timer_is_active(self->timer_handle);
}

static void impl_stop(void* ctx)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    LOCK(self->mutex);
    self->target_position = self->current_position;
    esp_timer_stop(self->timer_handle);
    UNLOCK(self->mutex);
}

static bool impl_get_limit_switch(void* ctx)
{
    Esp32Stepper* self = (Esp32Stepper*)ctx;
    if (self->limit_pin == GPIO_NUM_NC) {
        return false;
    }
    int val = gpio_get_level(self->limit_pin);
    return self->limit_active_low ? (val == 0) : (val == 1);
}

void esp32_stepper_init(Esp32Stepper* self, IStepper* out_interface, 
                        gpio_num_t step_pin, gpio_num_t dir_pin, gpio_num_t en_pin, 
                        gpio_num_t limit_pin, bool limit_active_low)
{
    self->step_pin = step_pin;
    self->dir_pin = dir_pin;
    self->en_pin = en_pin;
    self->limit_pin = limit_pin;
    self->limit_active_low = limit_active_low;
    self->current_position = 0;
    self->target_position = 0;
    self->steps_per_sec = 800; // Default speed: 800 steps/sec
    self->is_enabled = false;

    self->mutex = xSemaphoreCreateMutex();

    // Configure GPIOs
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = ((1ULL << step_pin) | (1ULL << dir_pin) | (1ULL << en_pin));
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);

    // Initial state: Disabled, Step=Low, Dir=Low
    gpio_set_level(self->step_pin, 0);
    gpio_set_level(self->dir_pin, 0);
    gpio_set_level(self->en_pin, 1); // Disabled (Active Low)

    if (self->limit_pin != GPIO_NUM_NC) {
        gpio_config_t in_conf = {};
        in_conf.intr_type = GPIO_INTR_DISABLE;
        in_conf.mode = GPIO_MODE_INPUT;
        in_conf.pin_bit_mask = (1ULL << limit_pin);
        if (limit_active_low) {
            in_conf.pull_up_en = 1;
            in_conf.pull_down_en = 0;
        } else {
            in_conf.pull_up_en = 0;
            in_conf.pull_down_en = 1;
        }
        gpio_config(&in_conf);
    }

    // Configure esp_timer for stepper pulses
    esp_timer_create_args_t timer_args = {
        .callback = &stepper_timer_callback,
        .arg = self,
        .name = "stepper_pulse_timer",
        .dispatch_method = ESP_TIMER_TASK
    };
    esp_timer_create(&timer_args, &self->timer_handle);

    // Map interface pointers
    out_interface->ctx = self;
    out_interface->enable = impl_enable;
    out_interface->move_to = impl_move_to;
    out_interface->move_steps = impl_move_steps;
    out_interface->get_position = impl_get_position;
    out_interface->set_position = impl_set_position;
    out_interface->set_speed = impl_set_speed;
    out_interface->is_running = impl_is_running;
    out_interface->stop = impl_stop;
    out_interface->get_limit_switch = impl_get_limit_switch;

    ESP_LOGI(TAG, "Stepper initialized. Step: %d, Dir: %d, En: %d, Limit: %d", 
             step_pin, dir_pin, en_pin, limit_pin);
}
