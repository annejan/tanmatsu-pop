// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL_image for SDLPoP: PNG files, for mods and for game data that was
// unpacked to loose pictures (a folder data/KID/ in place of KID.DAT), and
// for the game's own screenshots.
//
// SDLPoP changes the palette of such a picture (the guards' colours), so a
// PNG with a palette must stay one, as with SDL_image. stb_image only gives
// true colour: load_indexed() below reads the palette kinds, with stb_image's
// zlib decoder. stb_image does the rest, as ARGB8888.

#include <SDL.h>
#include <SDL_image.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "pop_files.h"

static char const TAG[] = "sdl-image";

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#define STBI_ONLY_PNG
#define STBI_NO_GIF  // else its declaration stays without a definition
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#pragma GCC diagnostic pop

static uint32_t be32(const uint8_t* p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// Undoes the PNG line filters in place. One byte a pixel or less.
static bool unfilter(uint8_t* raw, int stride, int height)
{
    const uint8_t* up = NULL;
    for (int y = 0; y < height; y++, raw += stride + 1) {
        uint8_t* line = raw + 1;
        for (int x = 0; x < stride; x++) {
            const int a = x > 0 ? line[x - 1] : 0;
            const int b = up != NULL ? up[x] : 0;
            const int c = x > 0 && up != NULL ? up[x - 1] : 0;
            int       add;
            switch (raw[0]) {
                case 0: add = 0; break;
                case 1: add = a; break;
                case 2: add = b; break;
                case 3: add = (a + b) / 2; break;
                case 4: {
                    const int pa = abs(b - c), pb = abs(a - c), pc = abs(a + b - 2 * c);
                    add = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                    break;
                }
                default: return false;
            }
            line[x] = (uint8_t)(line[x] + add);
        }
        up = line;
    }
    return true;
}

// A PNG with a palette, or plain grey, of 1 to 8 bits a pixel, as an 8-bit
// surface. NULL without an error text: not such a picture.
static SDL_Surface* load_indexed(const uint8_t* png, size_t size)
{
    if (size < 8 + 25 || be32(png + 8) != 13) {
        return NULL;
    }
    const uint32_t w = be32(png + 16), h = be32(png + 20);
    const int      depth = png[24], kind = png[25], interlaced = png[28];
    const bool     palette = kind == 3, grey = kind == 0;
    if ((!palette && !grey) || (depth != 1 && depth != 2 && depth != 4 && depth != 8) || interlaced || w == 0 ||
        h == 0 || w > 4096 || h > 4096) {
        return NULL;
    }

    SDL_Color colors[256];
    int       count = 1 << depth;
    for (int i = 0; i < 256; i++) {
        const Uint8 v = (Uint8)(grey && i < count ? i * 255 / (count - 1) : 0);
        colors[i]     = (SDL_Color){v, v, v, 255};
    }

    // The packed picture is in one or more IDAT chunks: join them.
    uint8_t* packed = malloc(size);
    if (packed == NULL) {
        return NULL;
    }
    size_t packed_size = 0;
    int    transparent = 0, key = -1;
    bool   partly = false;
    for (size_t at = 8; at + 12 <= size;) {
        const uint32_t len  = be32(png + at);
        const uint8_t* type = png + at + 4;
        const uint8_t* data = png + at + 8;
        if (len > size - at - 12) {
            break;
        }
        if (memcmp(type, "PLTE", 4) == 0 && palette) {
            for (uint32_t i = 0; i < len / 3 && i < 256; i++) {
                colors[i].r = data[i * 3];
                colors[i].g = data[i * 3 + 1];
                colors[i].b = data[i * 3 + 2];
            }
        } else if (memcmp(type, "tRNS", 4) == 0 && palette) {
            for (uint32_t i = 0; i < len && i < 256; i++) {
                if (data[i] == 0) {
                    transparent++;
                    key = (int)i;
                } else if (data[i] != 255) {
                    partly = true;
                }
            }
        } else if (memcmp(type, "tRNS", 4) == 0) {
            partly = true;  // grey with a clear shade: leave it to stb_image
        } else if (memcmp(type, "IDAT", 4) == 0) {
            memcpy(packed + packed_size, data, len);
            packed_size += len;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        at += (size_t)len + 12;
    }
    // As SDL_image: one clear colour is a colour key, more need true colour.
    if (partly || transparent > 1) {
        free(packed);
        return NULL;
    }

    const int stride   = (int)((w * (uint32_t)depth + 7) / 8);
    int       raw_size = 0;
    uint8_t*  raw = (uint8_t*)stbi_zlib_decode_malloc((const char*)packed, (int)packed_size, &raw_size);
    free(packed);
    SDL_Surface* s = NULL;
    if (raw != NULL && raw_size >= (stride + 1) * (int)h && unfilter(raw, stride, (int)h)) {
        s = SDL_CreateRGBSurface(0, (int)w, (int)h, 8, 0, 0, 0, 0);
    }
    if (s != NULL) {
        for (uint32_t y = 0; y < h; y++) {
            const uint8_t* in  = raw + y * (uint32_t)(stride + 1) + 1;
            Uint8*         out = (Uint8*)s->pixels + y * (uint32_t)s->pitch;
            for (uint32_t x = 0; x < w; x++) {
                const uint32_t bit = x * (uint32_t)depth;
                out[x]             = (Uint8)(in[bit / 8] >> (8 - depth - (int)(bit % 8)) & (count - 1));
            }
        }
        SDL_SetPaletteColors(s->format->palette, colors, 0, 256);
        if (key >= 0) {
            SDL_SetColorKey(s, SDL_TRUE, (Uint32)key);
        }
    }
    free(raw);
    return s;
}

static SDL_Surface* load_truecolor(const uint8_t* png, size_t size)
{
    int            w, h, channels;
    unsigned char* rgba = stbi_load_from_memory(png, (int)size, &w, &h, &channels, 4);
    if (rgba == NULL) {
        SDL_SetError("PNG: %s", stbi_failure_reason());
        return NULL;
    }
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s != NULL) {
        // stb_image gives R, G, B, A bytes.
        SDL_ConvertPixels(w, h, SDL_PIXELFORMAT_RGBA32, rgba, w * 4, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        // A picture without alpha does not blend, as SDL_image's RGB24.
        if (channels == 1 || channels == 3) {
            SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
        }
    }
    stbi_image_free(rgba);
    return s;
}

SDL_Surface* IMG_Load_RW(SDL_RWops* src, int freesrc)
{
    if (src == NULL) {
        SDL_SetError("Passed a NULL data source");
        return NULL;
    }
    static const uint8_t magic[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    size_t               size     = 0;
    uint8_t*             file     = SDL_LoadFile_RW(src, &size, freesrc);
    SDL_Surface*         s        = NULL;
    if (file == NULL) {
        return NULL;  // the error text is there
    }
    if (size > sizeof(magic) && memcmp(file, magic, sizeof(magic)) == 0) {
        s = load_indexed(file, size);
        if (s == NULL) {
            s = load_truecolor(file, size);
        }
    } else {
        SDL_SetError("Unsupported image format");
    }
    SDL_free(file);
    return s;
}

// light.png is SDLPoP's own file, for Settings > Visuals > "Torch shadows": a
// white disc on black. The DOS game does not have it, so draw it.
#define LIGHT_SIZE 100

static SDL_Surface* draw_light(void)
{
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, LIGHT_SIZE, LIGHT_SIZE, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s != NULL) {
        for (int y = 0; y < LIGHT_SIZE; y++) {
            Uint32* line = (Uint32*)((Uint8*)s->pixels + y * s->pitch);
            for (int x = 0; x < LIGHT_SIZE; x++) {
                const int dx = 2 * x - (LIGHT_SIZE - 1), dy = 2 * y - (LIGHT_SIZE - 1);
                line[x]      = dx * dx + dy * dy <= (LIGHT_SIZE - 1) * LIGHT_SIZE ? 0xFFFFFFFF : 0xFF000000;
            }
        }
    }
    return s;
}

SDL_Surface* IMG_Load(const char* file)
{
    SDL_RWops* src = SDL_RWFromFile(file, "rb");
    if (src == NULL) {
        const char* name = strrchr(file, '/');
        // Else NULL: SDL_RWFromFile has set the error.
        return name != NULL && strcmp(name, "/light.png") == 0 ? draw_light() : NULL;
    }
    SDL_Surface* s = IMG_Load_RW(src, 1);
    if (s == NULL) {
        ESP_LOGW(TAG, "%s: %s", file, SDL_GetError());
    }
    return s;
}

static void write_part(void* context, void* data, int size)
{
    fwrite(data, 1, (size_t)size, (FILE*)context);
}

int IMG_SavePNG(SDL_Surface* surface, const char* file)
{
    // The RGB24 copy, stb_image_write's copy of it, and 4 MB for its tables
    // and output: it aborts when those do not fit. The map of a large level
    // (Shift + F12 with cheats) can need more than the badge has.
    const size_t copy = (size_t)surface->w * (size_t)surface->h * 3;
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 2 * copy + 4 * 1024 * 1024 ||
        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < copy + 64 * 1024) {
        return SDL_SetError("Not enough memory for %s", file);
    }
    SDL_Surface* rgb = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGB24, 0);
    if (rgb == NULL) {
        return -1;
    }
    int   result = -1;
    FILE* f      = pop_fopen(file, "wb");
    if (f != NULL) {
        const int written = stbi_write_png_to_func(write_part, f, rgb->w, rgb->h, 3, rgb->pixels, rgb->pitch);
        // picolibc's fclose() does not report a write that failed.
        const bool ok = written && fflush(f) == 0 && !ferror(f);
        if (fclose(f) == 0 && ok) {
            result = 0;
        } else {
            pop_remove(file);
        }
    }
    SDL_FreeSurface(rgb);
    return result == 0 ? 0 : SDL_SetError("Could not write %s", file);
}
