#ifndef CORE_I_LCD_H
#define CORE_I_LCD_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void* ctx;
    void (*init)(void* ctx);
    void (*clear)(void* ctx);
    void (*print)(void* ctx, uint8_t col, uint8_t row, const char* str);
    void (*set_backlight)(void* ctx, bool on);
} ILcd;

#endif // CORE_I_LCD_H
