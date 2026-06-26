#include "leveler_service.h"
#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include <stdio.h>
#include <string.h>

#define LCD_UPDATE_INTERVAL_MS 250

static void log_info(LevelerService* self, const char* msg)
{
    if (self->log) {
        self->log->write(self->log->ctx, LOG_LEVEL_INFO, "LEVELER", msg);
    }
}

static void log_error(LevelerService* self, const char* msg)
{
    if (self->log) {
        self->log->write(self->log->ctx, LOG_LEVEL_ERROR, "LEVELER", msg);
    }
}

void leveler_service_init(LevelerService* self, 
                          IStepper* stepper, ILcd* lcd, IVfd* vfd, 
                          IEncoder* encoder, IEstop* estop, IBluetooth* bluetooth,
                          ILog* log, IClock* clock)
{
    self->stepper = stepper;
    self->lcd = lcd;
    self->vfd = vfd;
    self->encoder = encoder;
    self->estop = estop;
    self->bluetooth = bluetooth;
    self->log = log;
    self->clock = clock;

    self->state = LEVELER_STATE_BOOT;
    self->edit_param = EDIT_THICKNESS;
    
    self->target_thickness = 2.0f;  // 2.0 mm default
    self->current_thickness = 0.0f;
    self->target_speed = 50.0f;     // 50% default
    self->motor_on = false;
    
    self->last_encoder_count = 0;
    self->estop_active = false;
    self->last_update_ms = 0;
    self->last_ble_notify_ms = 0;
    
    self->button_press_start_ms = 0;
    self->button_was_pressed = false;
}

void leveler_service_trigger_estop(LevelerService* self)
{
    if (self->state == LEVELER_STATE_ESTOP) {
        return;
    }
    
    self->state = LEVELER_STATE_ESTOP;
    self->estop_active = true;
    self->motor_on = false;

    // Safety: Shut down all power outputs immediately
    if (self->vfd) {
        self->vfd->stop(self->vfd->ctx);
    }
    if (self->stepper) {
        self->stepper->stop(self->stepper->ctx);
        self->stepper->enable(self->stepper->ctx, false);
    }

    log_error(self, "!!! EMERGENCY STOP TRIGGERED !!!");

    // Immediate LCD update
    if (self->lcd) {
        self->lcd->clear(self->lcd->ctx);
        self->lcd->print(self->lcd->ctx, 0, 0, "!!! PARO EMERG !!!");
        self->lcd->print(self->lcd->ctx, 0, 1, "Rearme con SW");
    }

    // Force immediate Bluetooth notification on Estop
    if (self->bluetooth) {
        char notify_buf[200];
        snprintf(notify_buf, sizeof(notify_buf),
                 "{\"grosor_actual\":%.2f,\"grosor_objetivo\":%.2f,\"vfd_pct\":%.0f,\"motor_on\":false,\"estop\":true,\"estado\":\"ESTOP\"}",
                 self->current_thickness,
                 self->target_thickness,
                 self->target_speed);
        self->bluetooth->send_notification(self->bluetooth->ctx, notify_buf);
    }
}

void leveler_service_process_ble_cmd(void* arg, const char* json_str)
{
    LevelerService* self = (LevelerService*)arg;
    cJSON* root = cJSON_Parse(json_str);
    if (!root) {
        log_error(self, "BLE: Failed to parse command JSON");
        return;
    }
    
    cJSON* cmd_item = cJSON_GetObjectItem(root, "cmd");
    if (cJSON_IsString(cmd_item)) {
        const char* cmd = cmd_item->valuestring;
        
        if (strcmp(cmd, "ON") == 0) {
            if (self->state != LEVELER_STATE_ESTOP && self->state != LEVELER_STATE_CALIBRATING && !self->motor_on) {
                self->motor_on = true;
                self->state = LEVELER_STATE_RUNNING;
                self->vfd->start(self->vfd->ctx);
                self->vfd->set_speed(self->vfd->ctx, self->target_speed);
                
                self->stepper->enable(self->stepper->ctx, true);
                self->stepper->set_speed(self->stepper->ctx, 800);
                int32_t target_steps = (int32_t)(self->target_thickness * APP_STEPS_PER_MM);
                self->stepper->move_to(self->stepper->ctx, target_steps);
                
                log_info(self, "BLE Command: Motor ON");
            }
        } else if (strcmp(cmd, "OFF") == 0) {
            if (self->state == LEVELER_STATE_RUNNING || self->motor_on) {
                self->motor_on = false;
                self->state = LEVELER_STATE_IDLE;
                self->vfd->stop(self->vfd->ctx);
                self->stepper->stop(self->stepper->ctx);
                
                log_info(self, "BLE Command: Motor OFF");
            }
        } else if (strcmp(cmd, "SET_THICK") == 0) {
            cJSON* val_item = cJSON_GetObjectItem(root, "val");
            if (cJSON_IsNumber(val_item)) {
                float target = (float)val_item->valuedouble;
                if (target >= 1.0f && target <= 3.0f) {
                    self->target_thickness = target;
                    log_info(self, "BLE Command: Set Thickness");
                }
            }
        } else if (strcmp(cmd, "SET_SPEED") == 0) {
            cJSON* val_item = cJSON_GetObjectItem(root, "val");
            if (cJSON_IsNumber(val_item)) {
                float speed = (float)val_item->valuedouble;
                if (speed >= 0.0f && speed <= 100.0f) {
                    self->target_speed = speed;
                    log_info(self, "BLE Command: Set Speed");
                }
            }
        } else if (strcmp(cmd, "ESTOP") == 0) {
            leveler_service_trigger_estop(self);
        } else if (strcmp(cmd, "ARM") == 0) {
            if (self->state == LEVELER_STATE_ESTOP && !self->estop->is_pressed(self->estop->ctx)) {
                log_info(self, "BLE Command: Rearm");
                self->estop_active = false;
                self->state = LEVELER_STATE_BOOT;
            }
        }
    }
    cJSON_Delete(root);
}

static void update_lcd_display(LevelerService* self)
{
    if (!self->lcd) return;

    char line1[17];
    char line2[17];

    if (self->state == LEVELER_STATE_ESTOP) {
        return;
    }

    if (self->state == LEVELER_STATE_BOOT) {
        self->lcd->clear(self->lcd->ctx);
        self->lcd->print(self->lcd->ctx, 0, 0, "INICIANDO...");
        return;
    }

    if (self->state == LEVELER_STATE_CALIBRATING) {
        self->lcd->clear(self->lcd->ctx);
        self->lcd->print(self->lcd->ctx, 0, 0, "CALIBRANDO...");
        self->lcd->print(self->lcd->ctx, 0, 1, "Buscando Z-MIN");
        return;
    }

    // Format Line 1: Thickness
    const char* arrow_thick = (self->edit_param == EDIT_THICKNESS) ? ">" : " ";
    float display_thick = (self->state == LEVELER_STATE_RUNNING) ? self->current_thickness : self->target_thickness;
    snprintf(line1, sizeof(line1), "%sGrosor:%4.2f mm", arrow_thick, display_thick);

    // Format Line 2: Motor speed and state
    const char* arrow_speed = (self->edit_param == EDIT_SPEED) ? ">" : " ";
    const char* motor_state = self->motor_on ? " ON" : "OFF";
    snprintf(line2, sizeof(line2), "%sMotor :%3.0f%% %s", arrow_speed, self->target_speed, motor_state);

    self->lcd->print(self->lcd->ctx, 0, 0, line1);
    self->lcd->print(self->lcd->ctx, 0, 1, line2);
}

void leveler_service_update(LevelerService* self)
{
    uint64_t now_ms = self->clock->now_ms(self->clock->ctx);

    // 1. Check physical Emergency Stop status
    if (self->estop && self->estop->is_pressed(self->estop->ctx)) {
        leveler_service_trigger_estop(self);
        return;
    }

    // State Machine
    switch (self->state) {
        case LEVELER_STATE_BOOT: {
            log_info(self, "Booting systems...");
            if (self->lcd) {
                self->lcd->init(self->lcd->ctx);
                self->lcd->clear(self->lcd->ctx);
            }
            if (self->vfd) {
                self->vfd->init(self->vfd->ctx);
            }
            if (self->encoder) {
                self->encoder->init(self->encoder->ctx);
            }
            if (self->bluetooth) {
                // Initialize BLE with our command processing callback
                self->bluetooth->init(self->bluetooth->ctx, leveler_service_process_ble_cmd, self);
            }
            
            update_lcd_display(self);
            
            self->state = LEVELER_STATE_CALIBRATING;
            self->last_update_ms = now_ms;
            break;
        }

        case LEVELER_STATE_CALIBRATING: {
            static bool homing_started = false;
            if (!homing_started) {
                log_info(self, "Starting calibration cycle (Homing)...");
                update_lcd_display(self);
                
                self->stepper->enable(self->stepper->ctx, true);
                self->stepper->set_speed(self->stepper->ctx, 300);
                
                self->stepper->move_steps(self->stepper->ctx, -12000); 
                homing_started = true;
            }

            if (!self->stepper->is_running(self->stepper->ctx)) {
                if (self->stepper->get_limit_switch(self->stepper->ctx)) {
                    log_info(self, "Limit switch detected. Calibration complete.");
                    
                    int32_t home_steps = (int32_t)(1.0f * APP_STEPS_PER_MM);
                    self->stepper->set_position(self->stepper->ctx, home_steps);
                    
                    self->stepper->set_speed(self->stepper->ctx, 600);
                    self->stepper->move_to(self->stepper->ctx, (int32_t)(1.2f * APP_STEPS_PER_MM));
                    
                    while (self->stepper->is_running(self->stepper->ctx)) {
                        vTaskDelay(pdMS_TO_TICKS(10));
                    }
                    
                    self->current_thickness = 1.2f;
                    self->target_thickness = 1.5f; 
                    
                    self->state = LEVELER_STATE_IDLE;
                    self->encoder->set_count(self->encoder->ctx, 0);
                    self->last_encoder_count = 0;
                    homing_started = false;
                    
                    if (self->lcd) {
                        self->lcd->clear(self->lcd->ctx);
                    }
                    update_lcd_display(self);
                } else {
                    log_error(self, "Calibration failed: Limit switch not triggered!");
                    homing_started = false;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                }
            }
            break;
        }

        case LEVELER_STATE_IDLE:
        case LEVELER_STATE_RUNNING: {
            bool needs_lcd_refresh = false;

            // Handle Encoder rotation
            int32_t enc_val = self->encoder->get_count(self->encoder->ctx);
            int32_t delta = enc_val - self->last_encoder_count;
            if (delta != 0) {
                if (self->edit_param == EDIT_THICKNESS) {
                    self->target_thickness += (float)delta * 0.1f;
                    if (self->target_thickness < 1.0f) self->target_thickness = 1.0f;
                    if (self->target_thickness > 3.0f) self->target_thickness = 3.0f;
                } else if (self->edit_param == EDIT_SPEED) {
                    self->target_speed += (float)delta * 5.0f;
                    if (self->target_speed < 0.0f) self->target_speed = 0.0f;
                    if (self->target_speed > 100.0f) self->target_speed = 100.0f;
                }
                self->last_encoder_count = enc_val;
                needs_lcd_refresh = true;
            }

            // Handle Encoder click
            if (self->encoder->get_button_clicked(self->encoder->ctx)) {
                self->edit_param = (self->edit_param == EDIT_THICKNESS) ? EDIT_SPEED : EDIT_THICKNESS;
                needs_lcd_refresh = true;
            }

            // Handle Encoder long press
            bool btn_pressed = self->encoder->is_button_pressed(self->encoder->ctx);
            if (btn_pressed) {
                if (!self->button_was_pressed) {
                    self->button_was_pressed = true;
                    self->button_press_start_ms = now_ms;
                } else {
                    if (now_ms - self->button_press_start_ms > 1500) {
                        self->motor_on = !self->motor_on;
                        
                        if (self->motor_on) {
                            log_info(self, "Starting process (Motor ON)");
                            self->state = LEVELER_STATE_RUNNING;
                            self->vfd->start(self->vfd->ctx);
                            self->vfd->set_speed(self->vfd->ctx, self->target_speed);
                            
                            self->stepper->enable(self->stepper->ctx, true);
                            self->stepper->set_speed(self->stepper->ctx, 800); 
                            int32_t target_steps = (int32_t)(self->target_thickness * APP_STEPS_PER_MM);
                            self->stepper->move_to(self->stepper->ctx, target_steps);
                        } else {
                            log_info(self, "Stopping process (Motor OFF)");
                            self->state = LEVELER_STATE_IDLE;
                            self->vfd->stop(self->vfd->ctx);
                            self->stepper->stop(self->stepper->ctx);
                        }
                        
                        self->button_press_start_ms = now_ms + 10000;
                        needs_lcd_refresh = true;
                    }
                }
            } else {
                self->button_was_pressed = false;
            }

            // Continuous adjustments when RUNNING
            if (self->state == LEVELER_STATE_RUNNING) {
                int32_t steps = self->stepper->get_position(self->stepper->ctx);
                float prev_thickness = self->current_thickness;
                self->current_thickness = (float)steps / APP_STEPS_PER_MM;
                
                if (prev_thickness != self->current_thickness) {
                    needs_lcd_refresh = true;
                }

                int32_t target_steps = (int32_t)(self->target_thickness * APP_STEPS_PER_MM);
                self->stepper->move_to(self->stepper->ctx, target_steps);
                self->vfd->set_speed(self->vfd->ctx, self->target_speed);
            }

            // Periodic LCD refresh
            if (needs_lcd_refresh || (now_ms - self->last_update_ms >= LCD_UPDATE_INTERVAL_MS)) {
                update_lcd_display(self);
                self->last_update_ms = now_ms;
            }
            break;
        }

        case LEVELER_STATE_ESTOP: {
            bool estop_physically_released = !self->estop->is_pressed(self->estop->ctx);

            if (estop_physically_released) {
                if (self->encoder->get_button_clicked(self->encoder->ctx)) {
                    log_info(self, "Clearing emergency state. Re-calibrating...");
                    self->estop_active = false;
                    self->state = LEVELER_STATE_BOOT;
                    self->last_update_ms = now_ms;
                }
            }
            break;
        }
    }

    // 3. Send periodic BLE Status Telemetry (every 1 second)
    if (self->bluetooth && (now_ms - self->last_ble_notify_ms >= 1000)) {
        self->last_ble_notify_ms = now_ms;
        
        char notify_buf[256];
        const char* state_str = "IDLE";
        if (self->state == LEVELER_STATE_BOOT) state_str = "BOOT";
        else if (self->state == LEVELER_STATE_CALIBRATING) state_str = "CALIBRATING";
        else if (self->state == LEVELER_STATE_RUNNING) state_str = "RUNNING";
        else if (self->state == LEVELER_STATE_ESTOP) state_str = "ESTOP";

        snprintf(notify_buf, sizeof(notify_buf),
                 "{\"grosor_actual\":%.2f,\"grosor_objetivo\":%.2f,\"vfd_pct\":%.0f,\"motor_on\":%s,\"estop\":%s,\"estado\":\"%s\"}",
                 self->current_thickness,
                 self->target_thickness,
                 self->target_speed,
                 self->motor_on ? "true" : "false",
                 self->estop_active ? "true" : "false",
                 state_str);
        
        self->bluetooth->send_notification(self->bluetooth->ctx, notify_buf);
    }
}
