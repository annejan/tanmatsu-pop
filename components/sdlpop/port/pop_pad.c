// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A USB game controller as SDL 2's game controller. SDLPoP has its own layout
// for one (seg009.c, process_events()):
//   left stick, d-pad   run, jump, crouch
//   X, triggers         Shift: step, grab, pick up, strike
//   Y                   up; A: down
//   Start, Back         the menu
// tpk_badge_hid names the buttons by their place, as on an Xbox pad. There is
// one controller, with instance number 0, and no rumble.

#include <SDL.h>

#include <stdbool.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/power.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "pop_port.h"

static const char TAG[] = "pop-pad";

#define SAMPLE_US 8000

struct _SDL_GameController {
    int dummy;
};
static struct _SDL_GameController the_pad;

static bool   started, connected;
static bool   held[SDL_CONTROLLER_BUTTON_MAX];
static Sint16 axes[SDL_CONTROLLER_AXIS_MAX];

// ---- USB ----

void pop_pad_start(QueueHandle_t bsp_queue)
{
    if (started) {
        return;
    }
    if (bsp_power_set_usb_host_boost_enabled(true) == ESP_OK) {
        started = badge_hid_init(bsp_queue) == ESP_OK;
        if (!started) {
            ESP_LOGW(TAG, "No USB input");
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
}

void pop_pad_stop(void)
{
    // The port power only goes off after a clean stop: a device that
    // disappears under the driver crashes it.
    if (started && badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    started = false;
}

static void device_event(Uint32 type)
{
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type          = type;
    ev.cdevice.which = 0;
    SDL_PushEvent(&ev);
}

static void button(SDL_GameControllerButton which, bool down)
{
    if (held[which] == down) {
        return;
    }
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type           = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
    ev.cbutton.which  = 0;
    ev.cbutton.button = (Uint8)which;
    ev.cbutton.state  = down ? SDL_PRESSED : SDL_RELEASED;
    if (SDL_PushEvent(&ev) == 1) {
        held[which] = down;
    }
}

static void axis(SDL_GameControllerAxis which, int value)
{
    if (axes[which] == value) {
        return;
    }
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type        = SDL_CONTROLLERAXISMOTION;
    ev.caxis.which = 0;
    ev.caxis.axis  = (Uint8)which;
    ev.caxis.value = (Sint16)value;
    if (SDL_PushEvent(&ev) == 1) {
        axes[which] = (Sint16)value;
    }
}

// 0..255 with the middle at 128, to SDL's -32768..32767.
static int stick(uint8_t v)
{
    const int value = ((int)v - 128) * 258;
    return value > 32767 ? 32767 : value < -32768 ? -32768 : value;
}

void pop_pad_poll(void)
{
    static int64_t last_us;
    const int64_t  now = esp_timer_get_time();
    if (!started || now - last_us < SAMPLE_US) {
        return;
    }
    last_us = now;
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    const gamepad_report_t* g = &st.gamepad;
    // Not device_connected: the driver clears it when any device goes, also a
    // keyboard on the same hub. gamepad_seen is the controller's own.
    const bool seen = st.gamepad_seen;
    if (seen && !g->valid) {
        return;  // another report of the same device: nothing new
    }
    if (seen && !connected) {
        ESP_LOGI(TAG, "Game controller connected");
        // No SDL_CONTROLLERDEVICEADDED: the engine then sets is_joyst_mode but
        // leaves is_keyboard_mode set, and the arrow keys never work again
        // (seg009.c). Its first button or stick movement switches both.
        connected = true;
    }
    if (!connected) {
        return;
    }

    // One that is pulled out lets go of everything first.
    button(SDL_CONTROLLER_BUTTON_DPAD_UP, seen && g->dpad_up);
    button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, seen && g->dpad_down);
    button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, seen && g->dpad_left);
    button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, seen && g->dpad_right);
    button(SDL_CONTROLLER_BUTTON_A, seen && g->buttons.a);
    button(SDL_CONTROLLER_BUTTON_B, seen && g->buttons.b);
    button(SDL_CONTROLLER_BUTTON_X, seen && g->buttons.x);
    button(SDL_CONTROLLER_BUTTON_Y, seen && g->buttons.y);
    button(SDL_CONTROLLER_BUTTON_START, seen && g->buttons.start);
    button(SDL_CONTROLLER_BUTTON_BACK, seen && g->buttons.select);
    axis(SDL_CONTROLLER_AXIS_LEFTX, seen ? stick(g->lx) : 0);
    axis(SDL_CONTROLLER_AXIS_LEFTY, seen ? stick(g->ly) : 0);
    axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, !seen ? 0 : g->buttons.l2 ? 32767 : g->lt * 128);
    axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, !seen ? 0 : g->buttons.r2 ? 32767 : g->rt * 128);

    if (!seen) {
        ESP_LOGI(TAG, "Game controller gone");
        connected = false;
        device_event(SDL_CONTROLLERDEVICEREMOVED);
    }
}

// ---- SDL's calls ----

int SDL_NumJoysticks(void)
{
    return connected ? 1 : 0;
}

SDL_bool SDL_IsGameController(int joystick_index)
{
    return joystick_index == 0 && connected ? SDL_TRUE : SDL_FALSE;
}

SDL_GameController* SDL_GameControllerOpen(int joystick_index)
{
    return joystick_index == 0 ? &the_pad : NULL;
}

SDL_GameController* SDL_GameControllerFromInstanceID(SDL_JoystickID joyid)
{
    return joyid == 0 ? &the_pad : NULL;
}

void SDL_GameControllerClose(SDL_GameController* gamecontroller)
{
    (void)gamecontroller;
}

int SDL_GameControllerAddMappingsFromRW(SDL_RWops* rw, int freerw)
{
    if (rw != NULL && freerw) {
        SDL_RWclose(rw);
    }
    return 0;  // the buttons have their names already
}

int SDL_GameControllerRumble(SDL_GameController* gamecontroller, Uint16 low, Uint16 high, Uint32 ms)
{
    (void)gamecontroller;
    (void)low;
    (void)high;
    (void)ms;
    return SDL_Unsupported();
}

SDL_Joystick* SDL_JoystickOpen(int device_index)
{
    (void)device_index;
    SDL_Unsupported();
    return NULL;
}

int SDL_JoystickRumble(SDL_Joystick* joystick, Uint16 low, Uint16 high, Uint32 ms)
{
    (void)joystick;
    (void)low;
    (void)high;
    (void)ms;
    return SDL_Unsupported();
}

SDL_Haptic* SDL_HapticOpen(int device_index)
{
    (void)device_index;
    SDL_Unsupported();
    return NULL;
}

int SDL_HapticRumbleInit(SDL_Haptic* haptic)
{
    (void)haptic;
    return SDL_Unsupported();
}

int SDL_HapticRumblePlay(SDL_Haptic* haptic, float strength, Uint32 length)
{
    (void)haptic;
    (void)strength;
    (void)length;
    return SDL_Unsupported();
}
