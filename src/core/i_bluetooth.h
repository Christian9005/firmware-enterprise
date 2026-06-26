#ifndef CORE_I_BLUETOOTH_H
#define CORE_I_BLUETOOTH_H

typedef void (*BluetoothCommandCallback)(void* arg, const char* json_str);

typedef struct {
    void* ctx;
    void (*init)(void* ctx, BluetoothCommandCallback callback, void* arg);
    void (*send_notification)(void* ctx, const char* json_str);
} IBluetooth;

#endif // CORE_I_BLUETOOTH_H
