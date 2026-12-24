// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDLPoP on the Tanmatsu: what the port's files share with each other.
// port/pop_tanmatsu.c starts the game; port/pop_files.c maps the engine's
// relative paths to the game's folder on the card; port/sdl2_*.c implement
// the part of SDL 2 and SDL_image that the engine calls and that SDL's own
// compiled sources (surfaces, blitters, RWops, hints) do not cover.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// Where the SD card is mounted, and the game's folder on it. The player sees
// it as /pop on the card: data/ holds the DOS game's .DAT files, and the
// settings, saved games and replays go next to it.
#ifndef POP_SD_MOUNT  // tools/host has its own
#define POP_SD_MOUNT "/sd"
#endif
#define POP_FOLDER   "/pop"
#define POP_GAME_DIR POP_SD_MOUNT POP_FOLDER

// ---- port/sdl2_video.c ----

/// How many frames the game has shown.
unsigned pop_video_frame_number(void);

/// The mean time to make one picture since the last call, in microseconds.
unsigned pop_video_take_convert_us(void);

/// Before a restart: wait at most `ms` for the last picture.
void pop_video_stop(uint32_t ms);

// ---- port/sdl2_events.c ----

/// Start the task that takes the badge's input events, once.
void pop_events_start(void);

/// Stop taking the badge's input events, so that the error screen can.
void pop_events_stop(void);

/// Queue SDL_QUIT for the game's next poll. From any task.
void pop_events_push_quit(void);

/// Press or release a key for the game, as if on the keyboard. `scancode` is
/// an SDL_Scancode. From any task (the unattended test uses it).
void pop_events_inject_key(int scancode, bool pressed);

// ---- port/sdl2_core.c ----

/// Call the game's SDL_AddTimer() callbacks that are due. From SDL_PumpEvents().
void pop_core_run_timers(void);

/// Sleep for a tick when the game has not slept for 20 ms.
void pop_core_breathe(void);

// ---- port/pop_pad.c ----

/// USB input: start it, look at the controller (from SDL_PumpEvents()), stop it.
void pop_pad_start(QueueHandle_t bsp_queue);
void pop_pad_poll(void);
void pop_pad_stop(void);

// ---- port/pop_autorun.c, debug builds ----

/// Read the test script from the card: is there one? Then give its next steps
/// to the game.
bool pop_autorun_load(void);
bool pop_autorun_ran(void);
void pop_autorun_poll(void);

/// Words for the engine's command line, from the script's first line. Returns
/// how many. The words stay valid.
int pop_autorun_args(const char** argv, int room);

// ---- port/opl3_dbopl.c ----

/// Make the synthesizer's tables, which takes about half a second, before the
/// first music asks for them.
void pop_music_prepare(unsigned rate);

// ---- port/sdl2_audio.c ----

/// Stop the sound before a restart. Safe when it never started.
void pop_audio_stop(void);

/// Time spent in the game's audio callback since the last call, in
/// microseconds, and the longest single call.
void pop_audio_take_stats(uint32_t* busy_us, uint32_t* longest_us);

// ---- port/pop_tanmatsu.c ----

/// The power button: the first press asks the game to stop (SDL_QUIT). A
/// second one, or a game that has not stopped after five seconds, goes back
/// to the launcher at once.
void pop_tanmatsu_leave(void);

/// Back to the launcher at once. Does not return.
__attribute__((noreturn)) void pop_tanmatsu_quit(void);

/// Shows a message, waits for a key, and goes back to the launcher.
typedef void (*pop_fatal_fn)(const char* message);

/// Start the game on its own task. `fatal` shows an error of the game.
void pop_tanmatsu_start(pop_fatal_fn fatal);
