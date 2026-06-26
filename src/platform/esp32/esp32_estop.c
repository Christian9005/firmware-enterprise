#include "esp32_estop.h"
#include "esp_log.h"

static const char* TAG = "ESP32_ESTOP";

static void IRAM_ATTR estop_isr_handler(void* arg)
{
    Esp32Estop* self = (Esp32Estop*)arg;
    if (self->callback) {
        self->callback(self->callback_arg);
    }
}

static bool impl_is_pressed(void* ctx)
{
    Esp32Estop* self = (Esp32Estop*)ctx;
    // NC circuit: Not pressed = 0 (closed to GND), Pressed/Disconnected = 1 (pull-up active)
    return gpio_get_level(self->pin) == 1;
}

static void impl_init(void* ctx, void (*callback)(void* arg), void* arg)
{
    Esp32Estop* self = (Esp32Estop*)ctx;
    self->callback = callback;
    self->callback_arg = arg;

    // Configure Pin as input with Pull-up
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_POSEDGE; // Trigger when circuit opens (0 -> 1)
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << self->pin);
    io_conf.pull_up_en = 1;
    io_conf.pull_down_en = 0;
    gpio_config(&io_conf);

    // Install GPIO ISR service (ignore error if already installed)
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to install GPIO ISR service: %d", err);
    }

    // Attach interrupt handler
    gpio_isr_handler_add(self->pin, estop_isr_handler, self);

    ESP_LOGI(TAG, "Emergency Stop initialized on Pin %d (NC logic, active high/open)", self->pin);
}

void esp32_estop_init(Esp32Estop* self, IEstop* out_interface, gpio_num_t pin)
{
    self->pin = pin;
    self->callback = NULL;
    self->callback_arg = NULL;

    out_interface->ctx = self;
    out_interface->init = impl_init;
    out_interface->is_pressed = impl_is_pressed;
}
