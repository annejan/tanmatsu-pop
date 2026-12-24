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
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_attr.h"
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
    known[count].there = stat(known[count].path, &st) == 0;
    return !known[count++].there;
}

FILE* pop_fopen(const char* path, const char* mode)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    if (p != NULL && folder_missing(p)) {
        errno = ENOENT;
        return NULL;
    }
    return p != NULL ? fopen(p, mode) : NULL;
}

int pop_stat(const char* path, struct stat* st)
{
    char        full[PATH_SIZE];
    const char* p = on_card(path, full);
    if (p == NULL || folder_missing(p) || stat(p, st) != 0) {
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
