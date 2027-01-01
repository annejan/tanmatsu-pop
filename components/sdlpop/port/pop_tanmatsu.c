// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Starts SDLPoP on its own task and gives it a way out: exit() and the power
// button go back to the launcher. After tanmatsu-sc2's port/uqm_tanmatsu.c.

#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "bsp/device.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "pop_port.h"
#include "sdkconfig.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

static const char TAG[] = "pop";

// In PSRAM. SDLPoP keeps small buffers on the stack only, but the picture
// decoders of loose PNG files (stb_image) want room.
#define GAME_STACK_SIZE  (128 * 1024)
// How long the game gets to stop after the power button.
#define LEAVE_TIMEOUT_MS 5000

// The engine's main(), renamed by components/sdlpop/CMakeLists.txt.
extern int sdlpop_main(int argc, char* argv[]);

// SDLPoP.cfg (menu.c) starts with a checksum of the program, so that another
// version does not read it. There is no program file here: change this number
// when an update of the submodule changes process_ingame_settings_*().
#define SETTINGS_VERSION 0x504F5031
extern uint32_t exe_crc;
// The engine seeds its dice with the time, which is the same at each start
// when the badge's clock is not set (seg009.c, prandom()).
extern uint32_t random_seed;
extern uint16_t seed_was_init;

static pop_fatal_fn show_error;
static TaskHandle_t game_handle;
static atomic_bool  exiting;

__attribute__((noreturn)) void __wrap_exit(int status);

static void game_task(void* arg)
{
    (void)arg;
    // The engine takes its folder from argv[0]: the data, the settings and the
    // saved games are there.
    static const char* argv[10] = {POP_GAME_DIR "/prince"};
    int                argc     = 1;
#ifndef POP_RELEASE
    if (pop_autorun_load()) {
        // Only for a measured run. It takes a sample every tick, here 1 ms, so
        // it keeps the last 6 s and costs some of this core.
        tpk_profiler_start(xTaskGetCurrentTaskHandle(), 0);
    }
    argc += pop_autorun_args(argv + 1, 8);
#endif
    // Without these the engine makes its path for saved games from a buffer it
    // never filled (seg000.c, get_writable_file_path()).
    setenv("SDLPOP_SAVE_PATH", POP_GAME_DIR, 1);
#ifndef POP_RELEASE
    // A test leaves the player's saved games alone.
    if (pop_autorun_ran()) {
        setenv("SDLPOP_SAVE_PATH", POP_GAME_DIR "/test-save", 1);
    }
#endif
    setenv("HOME", POP_GAME_DIR, 1);
    exe_crc       = SETTINGS_VERSION;
    random_seed   = esp_random();
    seed_was_init = 1;
    pop_music_prepare(TPK_AUDIO_SAMPLE_RATE);
    ESP_LOGI(TAG, "Starting the game");
    __wrap_exit(sdlpop_main(argc, (char**)argv));
}

// A failed allocation is logged at once, at most 5 lines a second.
static void alloc_failed(size_t size, uint32_t caps, const char* function)
{
    static int64_t window_us;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window_us > 1000000) {
        window_us = now;
        lines     = 0;
    }
    if (++lines > 5) {
        return;
    }
    ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
             (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

#ifndef POP_RELEASE
// Free sizes only: walking the heap makes the panel blink.
static void heartbeat_task(void* arg)
{
    (void)arg;
    uint32_t last_shown = 0;
    unsigned last_made  = 0;
    int64_t  last_us    = esp_timer_get_time();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(4000));
        const int64_t       now  = esp_timer_get_time();
        const float         secs = (float)(now - last_us) / 1e6f;
        const unsigned      made = pop_video_frame_number();
        tpk_display_stats_t shown;
        uint32_t            busy, longest;
        tpk_display_get_stats(&shown);
        pop_audio_take_stats(&busy, &longest);
        ESP_LOGI(TAG,
                 "alive: %.1f pictures/s made, %.1f shown, %u us each to make; sound %.1f ms a second, longest %u us; "
                 "internal %u free, PSRAM %u free, stack left %u",
                 (made - last_made) / secs, (shown.presented - last_shown) / secs, pop_video_take_convert_us(),
                 busy / 1000.0f / secs, (unsigned)longest, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)uxTaskGetStackHighWaterMark(game_handle));
        last_shown = shown.presented;
        last_made  = made;
        last_us    = now;
        tpk_sdlog_sync();
    }
}
#endif

void pop_tanmatsu_start(pop_fatal_fn fatal)
{
    show_error = fatal;
#if CONFIG_PM_ENABLE
    // The sdkconfig turns on frequency scaling. The game wants full speed.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "pop", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);

    // Neither a picture, a look for events nor a file call for 30 s: record
    // where each task waits, and restart. Both start before the game's task,
    // which takes this core at once: the power button must also work while the
    // game reads its settings.
    tpk_crashlog_watch();
    pop_events_start();

    if (xTaskCreatePinnedToCoreWithCaps(game_task, "pop-game", GAME_STACK_SIZE, NULL, 5, &game_handle, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        tpk_crashlog_pause(true);  // the message waits for a key
        pop_events_stop();         // and reads the BSP's queue itself
        fatal("Not enough memory to start the game.");
        return;
    }
#ifndef POP_RELEASE
    xTaskCreatePinnedToCore(heartbeat_task, "pop-heartbeat", 4096, NULL, 2, NULL, 1);
#endif
}

// The way out writes to the card. If that hangs, the badge still restarts.
#define QUIT_TIMEOUT_MS 10000

static void last_resort_task(void* arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(QUIT_TIMEOUT_MS));
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void pop_tanmatsu_quit(void)
{
    // The game that stops and the power button can both get here.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    xTaskCreatePinnedToCore(last_resort_task, "pop-restart", 3072, NULL, configMAX_PRIORITIES - 2, NULL, 1);
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Quitting to the launcher");
#ifndef POP_RELEASE
    if (pop_autorun_ran()) {
        tpk_profiler_stop(POP_GAME_DIR "/profile.bin");
    }
#endif
    pop_audio_stop();
    pop_video_stop(500);
    pop_pad_stop();
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// The power button: the game stops by itself (SDL_QUIT). One that loads or
// hangs does not: this task waits, then goes. A second press wakes it at once.
static TaskHandle_t leave_handle;

static void leave_task(void* arg)
{
    (void)arg;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    pop_tanmatsu_quit();
}

void pop_tanmatsu_leave(void)
{
    if (leave_handle != NULL) {
        xTaskNotifyGive(leave_handle);
        return;
    }
    ESP_LOGI(TAG, "Power button: asking the game to stop");
    pop_events_push_quit();
    if (xTaskCreatePinnedToCore(leave_task, "pop-leave", 8192, NULL, 7, &leave_handle, 1) != pdPASS) {
        leave_handle = NULL;
    }
}

// The engine's quit() ends in exit(). Linked with -Wl,--wrap=exit.
void __wrap_exit(int status)
{
    ESP_LOGI(TAG, "exit(%d)", status);
    if (atomic_exchange(&exiting, true)) {
        pop_tanmatsu_quit();
    }
    if (status != 0 && show_error != NULL && leave_handle == NULL) {
        tpk_crashlog_pause(true);
        pop_audio_stop();
        pop_video_stop(500);
        pop_events_stop();
        show_error("The game stopped with an error.\n\nCheck that all .DAT files of Prince of Persia\nare in the folder " POP_FOLDER
                   "/data on the SD card.");
    }
    pop_tanmatsu_quit();
}
