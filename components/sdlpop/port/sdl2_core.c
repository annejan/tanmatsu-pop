// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL 2 start-up, time and the error record for SDLPoP, on FreeRTOS. After
// tanmatsu-keen's port/sdl2_core.c, without threads: the engine has none.
//
// The tick is 1 ms (CONFIG_FREERTOS_HZ=1000): the engine waits for its timers
// with SDL_Delay(1) in a loop.

#include <SDL.h>

#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "pop_port.h"

static char const TAG[] = "sdl-core";

// ---- Start-up ----

int SDL_Init(Uint32 flags)
{
    if (flags & (SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER)) {
        pop_events_start();
    }
    return 0;
}

int SDL_InitSubSystem(Uint32 flags)
{
    if (flags & SDL_INIT_HAPTIC) {
        return SDL_SetError("No rumble");
    }
    return SDL_Init(flags);
}

// The engine calls this just before exit(), which goes to the launcher
// (port/pop_tanmatsu.c).
void SDL_Quit(void)
{
}

void SDL_GetVersion(SDL_version* ver)
{
    if (ver != NULL) {
        SDL_VERSION(ver);
    }
}

int SDL_ShowSimpleMessageBox(Uint32 flags, const char* title, const char* message, SDL_Window* window)
{
    (void)flags;
    (void)window;
    ESP_LOGE(TAG, "%s: %s", title ? title : "", message ? message : "");
    return 0;
}

// ---- The error text ----

// As SDL/src/SDL_error_c.h (SDL 2.32.10): SDL_GetErrBuf() hands this to SDL's
// compiled SDL_error.c, so keep the two the same. That header pulls in
// SDL_internal.h, which wants SDL's own build flags. One record for all
// tasks: only the game's task and the audio task use SDL, and the sound code
// sets no errors.
typedef struct SDL_error {
    int              error;
    char*            str;
    size_t           len;
    SDL_realloc_func realloc_func;
    SDL_free_func    free_func;
} SDL_error;

SDL_error* SDL_GetErrBuf(void);

SDL_error* SDL_GetErrBuf(void)
{
    static SDL_error record;
    static char      text[256];
    record.str = text;
    record.len = sizeof(text);
    return &record;
}

// ---- Mutexes ----

// SDL's own log (SDL_log.c) wants one. The engine has none.

SDL_mutex* SDL_CreateMutex(void)
{
    return (SDL_mutex*)xSemaphoreCreateRecursiveMutex();
}

void SDL_DestroyMutex(SDL_mutex* mutex)
{
    if (mutex != NULL) {
        vSemaphoreDelete((SemaphoreHandle_t)mutex);
    }
}

int SDL_LockMutex(SDL_mutex* mutex)
{
    if (mutex != NULL) {
        xSemaphoreTakeRecursive((SemaphoreHandle_t)mutex, portMAX_DELAY);
    }
    return 0;
}

int SDL_UnlockMutex(SDL_mutex* mutex)
{
    if (mutex != NULL) {
        xSemaphoreGiveRecursive((SemaphoreHandle_t)mutex);
    }
    return 0;
}

// ---- Time ----

Uint32 SDL_GetTicks(void)
{
    return (Uint32)(esp_timer_get_time() / 1000);
}

Uint64 SDL_GetTicks64(void)
{
    return (Uint64)(esp_timer_get_time() / 1000);
}

Uint64 SDL_GetPerformanceCounter(void)
{
    return (Uint64)esp_timer_get_time();
}

Uint64 SDL_GetPerformanceFrequency(void)
{
    return 1000000;
}

static int64_t slept_us;  // when the game last gave up its core

// Some of the engine's loops (a dialog that waits for a key) look for events
// without a pause. The idle task of this core must run now and then.
void pop_core_breathe(void)
{
    if (esp_timer_get_time() - slept_us > 20000) {
        SDL_Delay(1);
    }
}

void SDL_Delay(Uint32 ms)
{
    if (ms == 0) {
        taskYIELD();
        return;
    }
    const TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks > 0 ? ticks : 1);
    slept_us = esp_timer_get_time();
}

// ---- Timers ----

// The engine has one use for a timer: Shift + L lets go of Shift a quarter of
// a second later (seg000.c). It looks for events all the time, so a timer
// runs there, on the game's own task, and needs no lock.
#define TIMERS 4
static struct {
    SDL_TimerCallback callback;  // NULL: free
    void*             param;
    Uint32            interval;
    int64_t           due_us;
} timers[TIMERS];

SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void* param)
{
    for (int i = 0; i < TIMERS && callback != NULL; i++) {
        if (timers[i].callback == NULL) {
            timers[i].callback = callback;
            timers[i].param    = param;
            timers[i].interval = interval;
            timers[i].due_us   = esp_timer_get_time() + (int64_t)interval * 1000;
            return i + 1;
        }
    }
    SDL_SetError("No free timer");
    return 0;
}

SDL_bool SDL_RemoveTimer(SDL_TimerID id)
{
    if (id < 1 || id > TIMERS || timers[id - 1].callback == NULL) {
        return SDL_FALSE;
    }
    timers[id - 1].callback = NULL;
    return SDL_TRUE;
}

void pop_core_run_timers(void)
{
    for (int i = 0; i < TIMERS; i++) {
        if (timers[i].callback == NULL || esp_timer_get_time() < timers[i].due_us) {
            continue;
        }
        const Uint32 next = timers[i].callback(timers[i].interval, timers[i].param);
        if (next == 0) {
            timers[i].callback = NULL;
        } else {
            timers[i].interval = next;
            timers[i].due_us   = esp_timer_get_time() + (int64_t)next * 1000;
        }
    }
}
