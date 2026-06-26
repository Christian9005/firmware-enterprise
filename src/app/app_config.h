#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#define APP_LOG "APP"
#define APP_WIFI_SSID "SSID"
#define APP_WIFI_PASS "PASSWORD"
#define APP_MQTT_URI  "mqtt://broker.hivemq.com"
#define APP_PUB_TOPIC "firmware/hello"

// --- Hardware Pin Definitions ---

// I2C for LCD 16x2
#define PIN_I2C_SDA        21
#define PIN_I2C_SCL        22
#define I2C_PORT_NUM       I2C_NUM_0
#define LCD_I2C_ADDR       0x27 // Or 0x3F depending on PCF8574 backpack

// Dual Stepper Motors (Z-Axis)
#define PIN_STEPPER_STEP   18
#define PIN_STEPPER_DIR    19
#define PIN_STEPPER_EN     5
#define PIN_LIMIT_ZMIN     15

// Rotary Encoder with Button
#define PIN_ENCODER_A      25
#define PIN_ENCODER_B      26
#define PIN_ENCODER_SW     27

// Emergency Stop (NC contacts, pulls up when open)
#define PIN_ESTOP          14

// VFD (AC Motor control)
#define PIN_VFD_PWM        12
#define PIN_VFD_RUN        13

// --- Machine Parameters ---

// Target steps per millimeter (for calibration)
// Calculation: (200 steps/rev * 8 microsteps) / 4.0mm screw lead = 400 steps/mm
// For a T10 screw, verify your lead. For example, if lead is 2mm, steps/mm = 800.
#define APP_STEPS_PER_MM   400.0f

#endif // APP_CONFIG_H
