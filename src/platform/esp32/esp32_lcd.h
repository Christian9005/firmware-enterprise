#ifndef ESP32_LCD_H
#define ESP32_LCD_H

#include "core/i_lcd.h"
#include "driver/i2c.h"

typedef struct {
    i2c_port_t i2c_port;
    uint8_t address;
    uint8_t backlight_val; // LCD_BACKLIGHT (0x08) or LCD_NOBACKLIGHT (0x00)
} Esp32Lcd;

void esp32_lcd_init(Esp32Lcd* self, ILcd* out_interface, i2c_port_t port, uint8_t addr);

#endif // ESP32_LCD_H
