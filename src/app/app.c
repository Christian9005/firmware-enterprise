#include "app.h"
#include "app_config.h"
#include "services/wifi_service.h"
#include "services/mqtt_service.h"
#include "services/leveler_service.h"
#include "platform/esp32/esp32_wifi.h"
#include "platform/esp32/esp32_mqtt.h"
#include "platform/esp32/esp32_log.h"
#include "platform/esp32/esp32_clock.h"
#include "platform/esp32/esp32_stepper.h"
#include "platform/esp32/esp32_lcd.h"
#include "platform/esp32/esp32_vfd.h"
#include "platform/esp32/esp32_encoder.h"
#include "platform/esp32/esp32_estop.h"
#include "platform/esp32/esp32_bluetooth.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <stdio.h>

static WifiService wifi_service;
static MqttService mqtt_service;
static LevelerService leveler_service;

static Esp32Wifi wifi_ctx;
static Esp32Mqtt mqtt_ctx;
static Esp32Log log_ctx;
static Esp32Clock clock_ctx;
static Esp32Stepper stepper_ctx;
static Esp32Lcd lcd_ctx;
static Esp32Vfd vfd_ctx;
static Esp32Encoder encoder_ctx;
static Esp32Estop estop_ctx;
static Esp32Bluetooth bluetooth_ctx;

static IWifi i_wifi;
static IMqtt i_mqtt;
static ILog i_log;
static IClock i_clock;
static IStepper i_stepper;
static ILcd i_lcd;
static IVfd i_vfd;
static IEncoder i_encoder;
static IEstop i_estop;
static IBluetooth i_bluetooth;

static void i2c_master_init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    i2c_param_config(I2C_PORT_NUM, &conf);
    i2c_driver_install(I2C_PORT_NUM, conf.mode, 0, 0, 0);
}

static void estop_callback(void* arg)
{
    leveler_service_trigger_estop((LevelerService*)arg);
}

void app_init(void)
{
    // Initialize NVS (required for WiFi/BLE stack)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize infrastructure
    esp32_log_init(&log_ctx, &i_log, APP_LOG);
    esp32_clock_init(&clock_ctx, &i_clock);
    esp32_wifi_init(&wifi_ctx, &i_wifi);
    esp32_mqtt_init(&mqtt_ctx, &i_mqtt);

    wifi_service_init(&wifi_service, &i_wifi, &i_log);
    mqtt_service_init(&mqtt_service, &i_mqtt, &i_log);

    wifi_service_connect(&wifi_service, APP_WIFI_SSID, APP_WIFI_PASS);

    // Initialize physical peripherals
    i2c_master_init();

    esp32_stepper_init(&stepper_ctx, &i_stepper, PIN_STEPPER_STEP, PIN_STEPPER_DIR, PIN_STEPPER_EN, PIN_LIMIT_ZMIN, true);
    esp32_lcd_init(&lcd_ctx, &i_lcd, I2C_PORT_NUM, LCD_I2C_ADDR);
    esp32_vfd_init(&vfd_ctx, &i_vfd, PIN_VFD_PWM, PIN_VFD_RUN);
    esp32_encoder_init(&encoder_ctx, &i_encoder, PIN_ENCODER_A, PIN_ENCODER_B, PIN_ENCODER_SW);
    esp32_estop_init(&estop_ctx, &i_estop, PIN_ESTOP);
    
    // Initialize Bluetooth BLE controller
    esp32_bluetooth_init(&bluetooth_ctx, &i_bluetooth);

    // Initialize Business Logic (with bluetooth interface injected)
    leveler_service_init(&leveler_service, &i_stepper, &i_lcd, &i_vfd, &i_encoder, &i_estop, &i_bluetooth, &i_log, &i_clock);

    // Connect Estop physical interrupt callback
    i_estop.init(i_estop.ctx, estop_callback, &leveler_service);
}

void app_run(void)
{
    static uint64_t last_wifi_mqtt_ms = 0;
    static uint64_t last_pub_ms = 0;

    uint64_t now = i_clock.now_ms(i_clock.ctx);

    // 1. Run business logic (high-frequency cycle)
    leveler_service_update(&leveler_service);

    // 2. Handle WiFi and MQTT connection checks (every 5 seconds)
    if (now - last_wifi_mqtt_ms >= 5000) {
        last_wifi_mqtt_ms = now;

        if (wifi_service_is_connected(&wifi_service) && !mqtt_service_is_connected(&mqtt_service)) {
            mqtt_service_connect(&mqtt_service, APP_MQTT_URI);
        }
    }

    // 3. Publish status telemetry over MQTT (every 3 seconds)
    if (now - last_pub_ms >= 3000) {
        last_pub_ms = now;

        if (mqtt_service_is_connected(&mqtt_service)) {
            char payload[160];
            snprintf(payload, sizeof(payload), 
                     "{\"grosor_actual\":%.2f,\"grosor_objetivo\":%.2f,\"vfd_pct\":%.0f,\"motor\":%s,\"estop\":%s}", 
                     leveler_service.current_thickness,
                     leveler_service.target_thickness,
                     leveler_service.target_speed, 
                     leveler_service.motor_on ? "\"on\"" : "\"off\"", 
                     leveler_service.estop_active ? "\"triggered\"" : "\"ok\"");
            
            mqtt_service_publish(&mqtt_service, APP_PUB_TOPIC, payload, 0, false);
        }
    }

    // Small delay to yield to FreeRTOS idle task
    vTaskDelay(pdMS_TO_TICKS(10));
}
