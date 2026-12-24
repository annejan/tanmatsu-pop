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
//   mem             log the free memory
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char TAG[] = "pop-autorun";

#define SCRIPT      POP_GAME_DIR "/autorun.txt"
#define SCRIPT_DONE POP_GAME_DIR "/autorun.done.txt"
#define SCRIPT_SIZE 8192

static char*   script;
static char*   next_line;  // NULL: no script runs
static int64_t wait_until_us;
static int     key_to_release;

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
    } else if (strcmp(line, "mem") == 0) {
        ESP_LOGI(TAG, "internal %u free, PSRAM %u free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    } else if (strcmp(line, "quit") == 0) {
        next_line = NULL;
        pop_tanmatsu_leave();
    }
}

#endif
