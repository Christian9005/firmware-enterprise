#ifndef SERVICES_LEVELER_SERVICE_H
#define SERVICES_LEVELER_SERVICE_H

#include "core/i_stepper.h"
#include "core/i_lcd.h"
#include "core/i_vfd.h"
#include "core/i_encoder.h"
#include "core/i_estop.h"
#include "core/i_bluetooth.h"
#include "core/i_log.h"
#include "core/i_clock.h"

typedef enum {
    LEVELER_STATE_BOOT,
    LEVELER_STATE_CALIBRATING,
    LEVELER_STATE_IDLE,
    LEVELER_STATE_RUNNING,
    LEVELER_STATE_ESTOP
} LevelerState;

typedef enum {
    EDIT_THICKNESS = 0,
    EDIT_SPEED = 1
} EditParameter;

typedef struct {
    IStepper* stepper;
    ILcd* lcd;
    IVfd* vfd;
    IEncoder* encoder;
    IEstop* estop;
    IBluetooth* bluetooth;
    ILog* log;
    IClock* clock;
    
    LevelerState state;
    EditParameter edit_param;
    
    float target_thickness;  // in mm (1.0 to 3.0)
    float current_thickness; // in mm
    float target_speed;      // in % (0 to 100)
    bool motor_on;
    
    int32_t last_encoder_count;
    bool estop_active;
    
    uint64_t last_update_ms;
    uint64_t last_ble_notify_ms;
    uint64_t button_press_start_ms;
    bool button_was_pressed;
} LevelerService;

void leveler_service_init(LevelerService* self, 
                          IStepper* stepper, ILcd* lcd, IVfd* vfd, 
                          IEncoder* encoder, IEstop* estop, IBluetooth* bluetooth,
                          ILog* log, IClock* clock);

void leveler_service_update(LevelerService* self);

// Public E-Stop trigger
void leveler_service_trigger_estop(LevelerService* self);

// BLE Command receiver
void leveler_service_process_ble_cmd(void* arg, const char* json_str);

#endif // SERVICES_LEVELER_SERVICE_H
