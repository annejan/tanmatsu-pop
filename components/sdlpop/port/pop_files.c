// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The engine's file calls: see pop_files.h.
//
// A relative path is below the game's folder. An absolute path on the card
// stays as it is. Any other absolute path ("/usr/share/SDLPoP", or a home
// folder that does not exist) cannot exist here: the answer is "not there",
// without asking the VFS.

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "pop_port.h"
#include "tpk_crashlog.h"

FILE* pop_fopen(const char* path, const char* mode);
int   pop_stat(const char* path, struct stat* st);
int   pop_access(const char* path, int mode);
int   pop_mkdir(const char* path, mode_t mode);
int   pop_remove(const char* path);
int   pop_chdir(const char* path);
DIR*  pop_opendir(const char* path);

// POP_MAX_PATH is 256 in the engine.
#define PATH_SIZE (256 + sizeof(POP_GAME_DIR) + 1)

#define CLOCK_IS_SET 1704067200  // 2024-01-01

// The path on the card, in `out`; NULL (and errno) when it cannot exist.
static const char* on_card(const char* path, char out[PATH_SIZE])
{
    // The game loads one resource after the other: it is not stuck.
    tpk_crashlog_progress();
    if (path == NULL || path[0] == '\0') {
        errno = ENOENT;
        return NULL;
    }
    int n;
    if (path[0] == '/') {
        if (strncmp(path, POP_SD_MOUNT "/", sizeof(POP_SD_MOUNT)) != 0) {
            errno = ENOENT;
            return NULL;
        }
        n = snprintf(out, PATH_SIZE, "%s", path);
    } else {
        while (path[0] == '.' && path[1] == '/') {
            path += 2;
        }
        if (strcmp(path, ".") == 0) {
            path = "";
        }
        n = snprintf(out, PATH_SIZE, path[0] != '\0' ? "%s/%s" : "%s%s", POP_GAME_DIR, path);
    }
    if (n < 0 || (size_t)n >= PATH_SIZE) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    // FAT refuses a folder name with a slash at its end.
    while (n > 1 && out[n - 1] == '/') {
        out[--n] = '\0';
    }
    return out;
}

// Before a picture that is not in a .DAT file, the engine looks for a loose one
// ("data/VDUNGEON/res217.png"), five times each: hundreds of searches on the
// card for every level, and nearly always the whole folder is not there. So
// remember for each such folder whether it is. Only the game's task asks.
static bool folder_missing(const char* full)
{
    // Twice for each .DAT name, and twice more with a mod. In PSRAM.
    static EXT_RAM_BSS_ATTR struct {
        char path[112];
        bool there;
    } known[96];
    static size_t count;

    const char* name = strrchr(full, '/');
    if (name == NULL || strncmp(name, "/res", 4) != 0) {
        return false;
    }
    const size_t len = (size_t)(name - full);
    if (len >= sizeof(known[0].path)) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (strncmp(known[i].path, full, len) == 0 && known[i].path[len] == '\0') {
            return !known[i].there;
        }
    }
    if (count == sizeof(known) / sizeof(known[0])) {
        return false;
    }
    struct stat st;
    memcpy(known[count].path, full, len);
    known[count].path[len] = '\0';
    known[count].there     = stat(known[count].path, &st) == 0;
    if (!known[count].there && errno != ENOENT) {
        return false;  // the card did not answer: ask again next time
    }
    return !known[count++].there;
}

// The engine opens its .DAT files again for every level and every quickload, and
// reads them one small picture at a time, which took 3 seconds from the card.
// All of them together are 0.4 MB: keep each in memory from its first use on,
// and remember which ones are not there. Only the game's task asks.
// NULL and *known: the file is not there. NULL and not *known: ask the card.
static FILE* open_dat_in_memory(const char* full, bool* known)
{
    static EXT_RAM_BSS_ATTR struct {
        char   path[112];
        char*  data;  // NULL: not there
        size_t size;
    } dats[96];
    static size_t count;

    *known           = false;
    const size_t len = strlen(full);
    if (len < 4 || len >= sizeof(dats[0].path) || strcasecmp(full + len - 4, ".dat") != 0) {
        return NULL;
    }
    size_t i = 0;
    while (i < count && strcmp(dats[i].path, full) != 0) {
        i++;
    }
    if (i == count) {
        if (count == sizeof(dats) / sizeof(dats[0])) {
            return NULL;
        }
        FILE* f = fopen(full, "rb");
        if (f != NULL) {
            struct stat st;
            char*       data = NULL;
            if (fstat(fileno(f), &st) == 0 && st.st_size > 0) {
                data = heap_caps_malloc((size_t)st.st_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            }
            const bool ok = data != NULL && fread(data, 1, (size_t)st.st_size, f) == (size_t)st.st_size;
            fclose(f);
            if (!ok) {
                heap_caps_free(data);
                return NULL;
            }
            dats[i].data = data;
            dats[i].size = (size_t)st.st_size;
        } else if (errno != ENOENT) {
            return NULL;
        }
        strcpy(dats[i].path, full);
        count++;
    }
    *known = true;
    return dats[i].data != NULL ? fmemopen(dats[i].data, dats[i].size, "rb") : NULL;
}

// The engine asks for the same files and folders again before each picture:
// over a hundred times for one quickload, and one answer from the card takes
// 15 ms. In data/, mods/ and .SDLPoP/ nothing changes while the game runs, so
// remember the answers. A folder with a few loose pictures gives a name for
// each picture that is not in it, hundreds in all: hence the hash.
// Settings, saved games and replays are elsewhere: always ask.
static int stat_remembered(const char* full, struct stat* st)
{
    enum { SLOTS = 2048 };  // a power of two; 0.4 MB of PSRAM
    static EXT_RAM_BSS_ATTR struct {
        char        path[112];  // empty: a free slot
        bool        there;
        struct stat st;
    } known[SLOTS];
    static size_t count;

    const bool fixed = strncmp(full, POP_GAME_DIR "/data/", sizeof(POP_GAME_DIR "/data/") - 1) == 0 ||
                       strncmp(full, POP_GAME_DIR "/mods/", sizeof(POP_GAME_DIR "/mods/") - 1) == 0 ||
                       strncmp(full, POP_GAME_DIR "/.SDLPoP", sizeof(POP_GAME_DIR "/.SDLPoP") - 1) == 0;
    if (!fixed || strlen(full) >= sizeof(known[0].path)) {
        return stat(full, st);
    }
    uint32_t hash = 2166136261u;  // FNV-1a
    for (const char* c = full; *c != '\0'; c++) {
        hash = (hash ^ (uint8_t)*c) * 16777619u;
    }
    size_t i = hash % SLOTS;
    while (known[i].path[0] != '\0' && strcmp(known[i].path, full) != 0) {
        i = (i + 1) % SLOTS;
    }
    if (known[i].path[0] == '\0') {
        if (count >= SLOTS * 3 / 4) {
            return stat(full, st);
        }
        known[i].there = stat(full, &known[i].st) == 0;
        if (!known[i].there && errno != ENOENT) {
            return -1;  // the card did not answer: ask again next time
        }
        strcpy(known[i].path, full);
        count++;
    }
    if (!known[i].there) {
        errno = ENOENT;
        return -1;
    }
    *st = known[i].st;
    return 0;
}

FILE* pop_fopen(const char* path, const char* mode)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    if (p != NULL && strcmp(mode, "rb") == 0) {
        bool  known;
        FILE* f = open_dat_in_memory(p, &known);
        if (known) {
            if (f == NULL) {
                errno = ENOENT;
            }
            return f;
        }
    }
    if (p != NULL && folder_missing(p)) {
        errno = ENOENT;
        return NULL;
    }
    // A loose picture that the folder does not have.
    struct stat st;
    if (p != NULL && strcmp(mode, "rb") == 0 && strstr(p, "/res") != NULL && stat_remembered(p, &st) != 0) {
        return NULL;
    }
    return p != NULL ? fopen(p, mode) : NULL;
}

int pop_stat(const char* path, struct stat* st)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    if (p == NULL || folder_missing(p) || stat_remembered(p, st) != 0) {
        errno = ENOENT;
        // seg009.c, open_dat_from_root_or_data_dir(), looks at st_mode
        // without a look at the result.
        memset(st, 0, sizeof(*st));
        return -1;
    }
    // FAT in ESP-IDF fills st_mtime only; replay.c sorts on st_ctime.
    st->st_ctime = st->st_mtime;
    // The engine drops SDLPoP.cfg (the game's menu) when SDLPoP.ini is newer.
    // A .cfg written while the badge's clock was not set has a date long ago:
    // it was still written after the .ini came from a PC. The .ini keeps its
    // own date, however old.
    const size_t n = strlen(p);
    if (st->st_mtime < CLOCK_IS_SET && n > 4 && strcasecmp(p + n - 4, ".cfg") == 0) {
        st->st_mtime = INT32_MAX;
    }
    return 0;
}

int pop_access(const char* path, int mode)
{
    (void)mode;  // FAT has no owners; a read-only card fails at the write
    struct stat st;
    return pop_stat(path, &st);
}

int pop_mkdir(const char* path, mode_t mode)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    return p != NULL ? mkdir(p, mode) : -1;
}

int pop_remove(const char* path)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    return p != NULL ? unlink(p) : -1;
}

// The engine goes to its own folder only (replay.c): it is there already.
int pop_chdir(const char* path)
{
    (void)path;
    return 0;
}

DIR* pop_opendir(const char* path)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    return p != NULL ? opendir(p) : NULL;
}
