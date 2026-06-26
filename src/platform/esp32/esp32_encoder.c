#include "esp32_encoder.h"
#include "esp_log.h"

static const char* TAG = "ESP32_ENCODER";

#define LOCK(mutex)   xSemaphoreTake(mutex, portMAX_DELAY)
#define UNLOCK(mutex) xSemaphoreGive(mutex)

static void IRAM_ATTR encoder_isr_handler(void* arg)
{
    Esp32Encoder* self = (Esp32Encoder*)arg;
    int a = gpio_get_level(self->pin_a);
    int b = gpio_get_level(self->pin_b);

    // Standard encoder logic on falling edge of A
    if (a == 0) {
        if (b == 1) {
            self->count++;
        } else {
            self->count--;
        }
    }
}

static int32_t impl_get_count(void* ctx)
{
    Esp32Encoder* self = (Esp32Encoder*)ctx;
    LOCK(self->mutex);
    int32_t val = self->count;
    UNLOCK(self->mutex);
    return val;
}

static void impl_set_count(void* ctx, int32_t count)
{
    Esp32Encoder* self = (Esp32Encoder*)ctx;
    LOCK(self->mutex);
    self->count = count;
    UNLOCK(self->mutex);
}

static bool impl_is_button_pressed(void* ctx)
{
    Esp32Encoder* self = (Esp32Encoder*)ctx;
    return gpio_get_level(self->pin_sw) == 0;
}

static bool impl_get_button_clicked(void* ctx)
{
    Esp32Encoder* self = (Esp32Encoder*)ctx;
    uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
    int pin_val = gpio_get_level(self->pin_sw);
    bool pressed = (pin_val == 0);
    bool clicked = false;

    LOCK(self->mutex);
    if (pressed && !self->sw_pressed) {
        if (now - self->last_sw_time_ms > 50) { // 50ms debounce
            self->sw_pressed = true;
            self->last_sw_time_ms = now;
        }
    } else if (!pressed && self->sw_pressed) {
        if (now - self->last_sw_time_ms > 50) {
            self->sw_pressed = false;
            self->last_sw_time_ms = now;
            clicked = true;
        }
    }
    UNLOCK(self->mutex);

    return clicked;
}

static void impl_init(void* ctx)
{
    Esp32Encoder* self = (Esp32Encoder*)ctx;

    // Configure Pin A & Pin B as inputs with Pull-up
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_NEGEDGE; // Trigger on falling edge of A
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << self->pin_a);
    io_conf.pull_up_en = 1;
    io_conf.pull_down_en = 0;
    gpio_config(&io_conf);

    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.pin_bit_mask = (1ULL << self->pin_b);
    gpio_config(&io_conf);

    // Configure Pin SW as input with Pull-up
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.pin_bit_mask = (1ULL << self->pin_sw);
    gpio_config(&io_conf);

    // Install GPIO ISR service (ignore error if already installed)
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to install GPIO ISR service: %d", err);
    }

    // Attach interrupt handler for Pin A
    gpio_isr_handler_add(self->pin_a, encoder_isr_handler, self);

    self->count = 0;
    self->sw_pressed = false;
    self->sw_clicked = false;
    self->last_sw_time_ms = 0;

    ESP_LOGI(TAG, "Encoder initialized. A: %d, B: %d, SW: %d", 
             self->pin_a, self->pin_b, self->pin_sw);
}

void esp32_encoder_init(Esp32Encoder* self, IEncoder* out_interface, 
                        gpio_num_t pin_a, gpio_num_t pin_b, gpio_num_t pin_sw)
{
    self->pin_a = pin_a;
    self->pin_b = pin_b;
    self->pin_sw = pin_sw;
    self->mutex = xSemaphoreCreateMutex();

    out_interface->ctx = self;
    out_interface->init = impl_init;
    out_interface->get_count = impl_get_count;
    out_interface->set_count = impl_set_count;
    out_interface->is_button_pressed = impl_is_button_pressed;
    out_interface->get_button_clicked = impl_get_button_clicked;
}
