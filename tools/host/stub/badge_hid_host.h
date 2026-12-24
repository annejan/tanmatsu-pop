// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Host stand-in, see tools/host/build.sh.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
typedef struct{bool valid,dpad_up,dpad_down,dpad_left,dpad_right;struct{unsigned a:1,b:1,x:1,y:1,select:1,start:1,l2:1,r2:1;}buttons;uint8_t lx,ly,lt,rt;}gamepad_report_t;
typedef struct{bool device_connected,gamepad_seen;gamepad_report_t gamepad;}badge_hid_state_t;
extern badge_hid_state_t h_pad;
static inline void badge_hid_get_state(badge_hid_state_t*o){*o=h_pad;}
static inline esp_err_t badge_hid_init(QueueHandle_t q){return 0;}
static inline esp_err_t badge_hid_deinit(void){return 0;}
