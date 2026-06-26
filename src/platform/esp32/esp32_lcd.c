#include "esp32_lcd.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rom/ets_sys.h"

static const char* TAG = "ESP32_LCD";

#define LCD_CLEARDISPLAY   0x01
#define LCD_RETURNHOME     0x02
#define LCD_ENTRYMODESET   0x04
#define LCD_DISPLAYCONTROL 0x08
#define LCD_FUNCTIONSET    0x20
#define LCD_SETDDRAMADDR   0x80

// Entry mode flags
#define LCD_ENTRYLEFT      0x02

// Display control flags
#define LCD_DISPLAYON      0x04
#define LCD_CURSOROFF      0x00
#define LCD_BLINKOFF       0x00

// Function set flags
#define LCD_4BITMODE       0x00
#define LCD_2LINE          0x08
#define LCD_5x8DOTS        0x00

// Backlight control
#define LCD_BACKLIGHT      0x08
#define LCD_NOBACKLIGHT    0x00

// Register select & Enable bits
#define PIN_RS             0x01
#define PIN_RW             0x02
#define PIN_EN             0x04

static esp_err_t pcf8574_write(Esp32Lcd* self, uint8_t data)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (self->address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, data, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(self->i2c_port, cmd, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static void lcd_pulse_enable(Esp32Lcd* self, uint8_t data)
{
    pcf8574_write(self, data | PIN_EN);
    ets_delay_us(1); // Enable pulse must be > 450ns
    
    pcf8574_write(self, data & ~PIN_EN);
    ets_delay_us(50); // Commands need > 37us to settle
}

static void lcd_write_4bit(Esp32Lcd* self, uint8_t value, uint8_t mode)
{
    uint8_t pin_mode = mode | self->backlight_val;
    uint8_t hi = (value & 0xF0) | pin_mode;
    uint8_t lo = ((value << 4) & 0xF0) | pin_mode;

    pcf8574_write(self, hi);
    lcd_pulse_enable(self, hi);

    pcf8574_write(self, lo);
    lcd_pulse_enable(self, lo);
}

static void lcd_send_command(Esp32Lcd* self, uint8_t value)
{
    lcd_write_4bit(self, value, 0);
}

static void lcd_send_data(Esp32Lcd* self, uint8_t value)
{
    lcd_write_4bit(self, value, PIN_RS);
}

static void impl_clear(void* ctx)
{
    Esp32Lcd* self = (Esp32Lcd*)ctx;
    lcd_send_command(self, LCD_CLEARDISPLAY);
    vTaskDelay(pdMS_TO_TICKS(2)); // Clear display command takes ~1.52ms
}

static void impl_print(void* ctx, uint8_t col, uint8_t row, const char* str)
{
    Esp32Lcd* self = (Esp32Lcd*)ctx;
    uint8_t row_offsets[] = { 0x00, 0x40, 0x14, 0x54 };
    
    if (row >= 2) row = 1; // Limit to 16x2
    
    lcd_send_command(self, LCD_SETDDRAMADDR | (col + row_offsets[row]));
    
    while (*str) {
        lcd_send_data(self, (uint8_t)*str++);
    }
}

static void impl_set_backlight(void* ctx, bool on)
{
    Esp32Lcd* self = (Esp32Lcd*)ctx;
    self->backlight_val = on ? LCD_BACKLIGHT : LCD_NOBACKLIGHT;
    pcf8574_write(self, self->backlight_val);
}

static void impl_init(void* ctx)
{
    Esp32Lcd* self = (Esp32Lcd*)ctx;
    self->backlight_val = LCD_BACKLIGHT;

    // Wait for display to power up (needs at least 40ms)
    vTaskDelay(pdMS_TO_TICKS(50));

    // Force 4-bit initialization sequence
    // HD44780 datasheet page 46, figure 24
    uint8_t init_mode = self->backlight_val;
    pcf8574_write(self, 0x30 | init_mode);
    lcd_pulse_enable(self, 0x30 | init_mode);
    vTaskDelay(pdMS_TO_TICKS(5));

    lcd_pulse_enable(self, 0x30 | init_mode);
    ets_delay_us(150);

    lcd_pulse_enable(self, 0x30 | init_mode);
    ets_delay_us(150);

    // Set to 4-bit interface
    pcf8574_write(self, 0x20 | init_mode);
    lcd_pulse_enable(self, 0x20 | init_mode);
    vTaskDelay(pdMS_TO_TICKS(2));

    // Display configuration
    lcd_send_command(self, LCD_FUNCTIONSET | LCD_4BITMODE | LCD_2LINE | LCD_5x8DOTS);
    vTaskDelay(pdMS_TO_TICKS(2));

    lcd_send_command(self, LCD_DISPLAYCONTROL | LCD_DISPLAYON | LCD_CURSOROFF | LCD_BLINKOFF);
    vTaskDelay(pdMS_TO_TICKS(2));

    lcd_send_command(self, LCD_CLEARDISPLAY);
    vTaskDelay(pdMS_TO_TICKS(2));

    lcd_send_command(self, LCD_ENTRYMODESET | LCD_ENTRYLEFT);
    vTaskDelay(pdMS_TO_TICKS(2));
}

void esp32_lcd_init(Esp32Lcd* self, ILcd* out_interface, i2c_port_t port, uint8_t addr)
{
    self->i2c_port = port;
    self->address = addr;
    self->backlight_val = LCD_BACKLIGHT;

    out_interface->ctx = self;
    out_interface->init = impl_init;
    out_interface->clear = impl_clear;
    out_interface->print = impl_print;
    out_interface->set_backlight = impl_set_backlight;

    ESP_LOGI(TAG, "LCD I2C Driver mapping set. Addr: 0x%02X", addr);
}
