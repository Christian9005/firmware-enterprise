#ifndef ESP32_BLUETOOTH_H
#define ESP32_BLUETOOTH_H

#include "core/i_bluetooth.h"
#include <stdint.h>

typedef struct {
    BluetoothCommandCallback cmd_callback;
    void* cmd_callback_arg;
    uint16_t tx_char_val_handle;
} Esp32Bluetooth;

void esp32_bluetooth_init(Esp32Bluetooth* self, IBluetooth* out_interface);

#endif // ESP32_BLUETOOTH_H
