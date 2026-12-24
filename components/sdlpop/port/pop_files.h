// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Force-included before every engine file (components/sdlpop/CMakeLists.txt).
//
// SDLPoP opens "data/KID.DAT", "SDLPoP.ini" and its saved games relative to
// the current folder. ESP-IDF has no current folder, so the calls that take a
// path go through port/pop_files.c, which puts the game's folder in front.
// The headers come first: the macros must not change their declarations.

#pragma once

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

FILE* pop_fopen(const char* path, const char* mode);
int   pop_stat(const char* path, struct stat* st);
int   pop_access(const char* path, int mode);
int   pop_mkdir(const char* path, mode_t mode);
int   pop_remove(const char* path);
int   pop_chdir(const char* path);
DIR*  pop_opendir(const char* path);

// Function-like, so that "struct stat" stays what it is.
#define fopen(path, mode)  pop_fopen(path, mode)
#define stat(path, st)     pop_stat(path, st)
#define access(path, mode) pop_access(path, mode)
#define mkdir(path, mode)  pop_mkdir(path, mode)
#define remove(path)       pop_remove(path)
#define chdir(path)        pop_chdir(path)
#define opendir(path)      pop_opendir(path)

// The engine's messages go to the log on the card.
int tpk_sdlog_printf(const char* format, ...) __attribute__((format(printf, 1, 2)));

#define printf(...)     tpk_sdlog_printf(__VA_ARGS__)
#define perror(s)       tpk_sdlog_printf("%s: %s\n", (s), strerror(errno))
#define fprintf(f, ...) ((f) == stderr ? tpk_sdlog_printf(__VA_ARGS__) : fprintf((f), __VA_ARGS__))
