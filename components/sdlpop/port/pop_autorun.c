// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Debug builds: a script that plays the game with nobody at the badge, for
// measuring. The shape is tanmatsu-julius' port/jl_autorun.c. autorun.txt in
// the game's folder is renamed to autorun.done.txt before it runs, so that a
// script that crashes the game does not run again. One step a line:
//   args WORDS...   the engine's command line ("megahit 3"); first line only
//   wait MS         play for MS milliseconds
//   key NAME        press and release a key for 100 ms ("Return", "A")
//   down NAME       press a key and hold it ("Left Shift", "Right")
//   up NAME         let it go
//   mem             log the free memory and the volume
//   cardtest        write and read a file with the internal RAM full
//                   (cardtest.c); the log has the result
//   fuzz MS SEED    press and hold random game keys for MS milliseconds
//   panel NAME      save what the panel shows as panel_NAME.png in the game's
//                   folder: upright as on the badge, after the PPA's scaling
//   quit            leave the game, as the power button does
// The names are SDL's (SDL_GetScancodeName()).

#include "pop_port.h"

#ifdef POP_RELEASE

bool pop_autorun_load(void)
{
    return false;
}

void pop_autorun_poll(void)
{
}

#else

#include <SDL.h>
#include <SDL_image.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef POP_HOST
#include "bsp/display.h"
#include "esp_cache.h"
#include "esp_lcd_mipi_dsi.h"
#include "cardtest.h"
#include "tpk_display.h"
#endif
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "tpk_audio.h"

static const char TAG[] = "pop-autorun";

#define SCRIPT      POP_GAME_DIR "/autorun.txt"
#define SCRIPT_DONE POP_GAME_DIR "/autorun.done.txt"
#define SCRIPT_SIZE 8192

static char*   script;
static char*   next_line;  // NULL: no script runs
static int64_t wait_until_us;
static int     key_to_release;

static const int fuzz_keys[] = {SDL_SCANCODE_UP,   SDL_SCANCODE_DOWN,   SDL_SCANCODE_LEFT,
                                SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,  SDL_SCANCODE_RIGHT,
                                SDL_SCANCODE_UP,   SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LSHIFT};
static int64_t   fuzz_until_us;
static uint32_t  fuzz_random;

// One random key goes down, or up when it was down.
static void fuzz_step(void)
{
    const bool over = esp_timer_get_time() >= fuzz_until_us;
    fuzz_random     = fuzz_random * 1103515245u + 12345u;
    const Uint8* held = SDL_GetKeyboardState(NULL);
    if (over) {
        fuzz_until_us = 0;
        for (size_t i = 0; i < SDL_arraysize(fuzz_keys); i++) {
            if (held[fuzz_keys[i]]) {
                pop_events_inject_key(fuzz_keys[i], false);
            }
        }
        return;
    }
    const int key = fuzz_keys[(fuzz_random >> 16) % SDL_arraysize(fuzz_keys)];
    pop_events_inject_key(key, !held[key]);
    wait_until_us = esp_timer_get_time() + 30000 + (int64_t)((fuzz_random >> 8) % 250) * 1000;
}

// The panel is upright, 480x800, and turned by 270 degrees in the badge.
static void save_panel(const char* name)
{
#ifdef POP_HOST
    extern void host_shot(const char* name);
    host_shot(name);
#else
    esp_lcd_panel_handle_t panel;
    void*                  fb[2];
    if (bsp_display_get_panel(&panel) != ESP_OK ||
        esp_lcd_dpi_panel_get_frame_buffer(panel, 2, &fb[0], &fb[1]) != ESP_OK) {
        ESP_LOGE(TAG, "No panel buffers");
        return;
    }
    enum { W = 480, H = 800 };
    // tpk_display flips between the two: the first picture goes to fb[1]. This
    // is the game's task, so no new picture comes while it copies.
    tpk_display_present_wait();
    tpk_display_stats_t shown;
    tpk_display_get_stats(&shown);
    const Uint16* from = fb[shown.presented & 1];
    // The PPA wrote it: the cache may hold older pixels.
    esp_cache_msync((void*)from, W * H * 2, ESP_CACHE_MSYNC_FLAG_DIR_M2C);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, H, W, 16, SDL_PIXELFORMAT_RGB565);
    if (s == NULL) {
        return;
    }
    for (int y = 0; y < W; y++) {
        Uint16* line = (Uint16*)((Uint8*)s->pixels + y * s->pitch);
        for (int x = 0; x < H; x++) {
            line[x] = from[x * W + (W - 1 - y)];
        }
    }
    char file[96];
    snprintf(file, sizeof(file), POP_GAME_DIR "/panel_%s.png", name);
    ESP_LOGI(TAG, "%s: %s", file, IMG_SavePNG(s, file) == 0 ? "saved" : SDL_GetError());
    SDL_FreeSurface(s);
#endif
}

bool pop_autorun_ran(void)
{
    return script != NULL;
}

bool pop_autorun_load(void)
{
    FILE* f = fopen(SCRIPT, "r");
    if (f == NULL) {
        return false;
    }
    script = calloc(1, SCRIPT_SIZE);
    if (script != NULL) {
        fread(script, 1, SCRIPT_SIZE - 1, f);
    }
    fclose(f);
    remove(SCRIPT_DONE);
    rename(SCRIPT, SCRIPT_DONE);
    next_line = script;
    ESP_LOGI(TAG, "Running %s", SCRIPT);
    return script != NULL;
}

static int key_by_name(const char* name)
{
    for (int sc = 1; sc < SDL_NUM_SCANCODES; sc++) {
        if (strcasecmp(SDL_GetScancodeName((SDL_Scancode)sc), name) == 0) {
            return sc;
        }
    }
    ESP_LOGW(TAG, "No key \"%s\"", name);
    return 0;
}

// The next line, without its line end; NULL at the end of the script.
static char* take_line(void)
{
    if (next_line == NULL || next_line[0] == '\0') {
        next_line = NULL;
        return NULL;
    }
    char* line = next_line;
    char* end  = strpbrk(line, "\r\n");
    if (end != NULL) {
        next_line = end + strspn(end, "\r\n");
        *end      = '\0';
    } else {
        next_line = line + strlen(line);
    }
    return line;
}

int pop_autorun_args(const char** argv, int room)
{
    if (next_line == NULL || strncmp(next_line, "args ", 5) != 0) {
        return 0;
    }
    int   n    = 0;
    char* line = take_line() + 5;
    char* save = NULL;
    for (char* w = strtok_r(line, " ", &save); w != NULL && n < room; w = strtok_r(NULL, " ", &save)) {
        argv[n++] = w;
    }
    return n;
}

void pop_autorun_poll(void)
{
    if (next_line == NULL || esp_timer_get_time() < wait_until_us) {
        return;
    }
    if (key_to_release != 0) {
        pop_events_inject_key(key_to_release, false);
        key_to_release = 0;
    }
    if (fuzz_until_us != 0) {
        fuzz_step();
        return;
    }
    char* line = take_line();
    if (line == NULL) {
        ESP_LOGI(TAG, "Script done");
        return;
    }
    ESP_LOGI(TAG, "%s", line);
    int ms = 0;
    if (sscanf(line, "wait %d", &ms) == 1) {
        wait_until_us = esp_timer_get_time() + (int64_t)ms * 1000;
    } else if (strncmp(line, "key ", 4) == 0) {
        key_to_release = key_by_name(line + 4);
        pop_events_inject_key(key_to_release, true);
        wait_until_us = esp_timer_get_time() + 100000;
    } else if (strncmp(line, "down ", 5) == 0) {
        pop_events_inject_key(key_by_name(line + 5), true);
    } else if (strncmp(line, "up ", 3) == 0) {
        pop_events_inject_key(key_by_name(line + 3), false);
    } else if (sscanf(line, "fuzz %d %u", &ms, (unsigned*)&fuzz_random) == 2) {
        fuzz_until_us = esp_timer_get_time() + (int64_t)ms * 1000;
    } else if (strncmp(line, "panel ", 6) == 0) {
        save_panel(line + 6);
    } else if (strcmp(line, "mem") == 0) {
        ESP_LOGI(TAG, "internal %u free, PSRAM %u free, volume %d", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), tpk_audio_get_volume());
    } else if (strcmp(line, "cardtest") == 0) {
#ifndef POP_HOST
        cardtest_run(POP_GAME_DIR);
#endif
    } else if (strcmp(line, "quit") == 0) {
        next_line = NULL;
        pop_tanmatsu_leave();
    }
}

#endif
