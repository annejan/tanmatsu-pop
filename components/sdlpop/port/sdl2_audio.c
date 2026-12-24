// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL 2's old audio calls for SDLPoP (seg009.c, init_digi(); midi.c): one
// device, 16 bits stereo. The port kit's audio task asks for blocks at the
// codec's rate, 44100 Hz, which is also the engine's; the engine fills them.
//
// SDL_LockAudio() keeps the callback out, as in SDL. Between SDL_LockAudio()
// and SDL_UnlockAudio() the engine only moves pointers.

#include <SDL.h>

#include <stdbool.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "pop_port.h"
#include "tpk_audio.h"

static char const TAG[] = "sdl-audio";

static SDL_AudioCallback callback;
static void*             userdata;
static bool              started;
static volatile bool     paused = true;
static StaticSemaphore_t lock_memory;
static SemaphoreHandle_t lock;

static volatile uint32_t busy_us, longest_us;

static void fill(int16_t* samples, int frames)
{
    const int64_t start = esp_timer_get_time();
    xSemaphoreTakeRecursive(lock, portMAX_DELAY);
    if (paused) {
        memset(samples, 0, (size_t)frames * 4);
    } else {
        callback(userdata, (Uint8*)samples, frames * 4);
    }
    xSemaphoreGiveRecursive(lock);

    const uint32_t us = (uint32_t)(esp_timer_get_time() - start);
    busy_us += us;
    if (us > longest_us) {
        longest_us = us;
    }
}

int SDL_OpenAudio(SDL_AudioSpec* desired, SDL_AudioSpec* obtained)
{
    if (desired == NULL || desired->callback == NULL || desired->format != AUDIO_S16SYS || desired->channels != 2 ||
        desired->freq != TPK_AUDIO_SAMPLE_RATE) {
        return SDL_SetError("Only 16-bit stereo at %d Hz", TPK_AUDIO_SAMPLE_RATE);
    }
    if (lock == NULL) {
        lock = xSemaphoreCreateRecursiveMutexStatic(&lock_memory);
    }
    callback = desired->callback;
    userdata = desired->userdata;

    desired->silence = 0;
    desired->samples = CONFIG_TPK_AUDIO_BLOCK_FRAMES;
    desired->size    = desired->samples * 4u;
    if (obtained != NULL) {
        *obtained = *desired;
    }
    // Here, not at the first sound: without a sound device the engine must
    // know now, or its cutscenes wait for the end of music that never plays.
    const esp_err_t res = tpk_audio_start(fill);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "No sound: %s", esp_err_to_name(res));
        return SDL_SetError("No sound device");
    }
    started = true;
    return 0;
}

// The engine calls SDL_PauseAudio(0) for every sound it starts. As in SDL, a
// callback that runs is over when a pause returns.
void SDL_PauseAudio(int pause_on)
{
    SDL_LockAudio();
    paused = pause_on != 0;
    SDL_UnlockAudio();
}

void SDL_LockAudio(void)
{
    if (lock != NULL) {
        xSemaphoreTakeRecursive(lock, portMAX_DELAY);
    }
}

void SDL_UnlockAudio(void)
{
    if (lock != NULL) {
        xSemaphoreGiveRecursive(lock);
    }
}

void pop_audio_stop(void)
{
    if (started) {
        started = false;
        paused  = true;
        tpk_audio_stop();
    }
}

void pop_audio_take_stats(uint32_t* busy, uint32_t* longest)
{
    *busy      = busy_us;
    *longest   = longest_us;
    busy_us    = 0;
    longest_us = 0;
}
