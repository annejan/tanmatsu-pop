// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL 2 window, renderer and textures for SDLPoP, on the badge's panel.
//
// The engine draws with SDL's own surfaces (SDL/src/video). update_screen()
// (seg009.c) then hands its 320x200 picture, 24 bits a pixel, to
// SDL_UpdateTexture() and shows it with SDL_RenderCopy() and
// SDL_RenderPresent(). Here SDL_UpdateTexture() notes where the picture is,
// and SDL_RenderPresent() turns it into RGB565 in a free buffer and offers it
// to tpk_display, whose task scales and rotates it onto the panel.
//
// The engine's own display settings (Settings > Visuals in the game's menu)
// choose how the 320x200 become the panel's pixels:
//   aspect ratio   4:3 as on a DOS monitor (640x480), or square pixels (16:10)
//   sharp          each pixel repeated on the CPU, no filter
//   fuzzy          each pixel doubled, then the PPA's smooth scaler
//   blurry         the PPA's smooth scaler alone
// The engine tells a texture's filter with SDL_HINT_RENDER_SCALE_QUALITY at
// the time it makes the texture, as for real SDL.

#include <SDL.h>

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "pop_port.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"

static char const TAG[] = "sdl-video";

#define PANEL_W 800
#define PANEL_H 480
#define GAME_W  320
#define GAME_H  200

struct SDL_Window {
    Uint32 flags;
};
struct SDL_Renderer {
    int dummy;
};
struct SDL_Texture {
    int  w, h;
    bool smooth;
};

static struct SDL_Window   the_window;
static struct SDL_Renderer the_renderer;

// The picture of the last SDL_UpdateTexture(). It is the engine's own surface,
// which does not change before SDL_RenderPresent().
static const Uint8* source;
static int          source_pitch;
static SDL_Texture* render_target;  // NULL: the panel
static SDL_Texture* shown;          // what SDL_RenderCopy() put on the panel

static int  logical_w = GAME_W, logical_h = GAME_H;
static bool four_by_three;

// Three pictures: one on the panel task's desk, one waiting, one to draw in.
#define PICTURES 3
static Uint16* pictures[PICTURES];
static bool    display_ready;

static unsigned frame_number;
static int64_t  convert_us;
static unsigned convert_count;

// ---- Window ----

SDL_Window* SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags)
{
    (void)title;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    the_window.flags = flags | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS;
    return &the_window;
}

Uint32 SDL_GetWindowFlags(SDL_Window* window)
{
    return window != NULL ? window->flags : 0;
}

int SDL_SetWindowFullscreen(SDL_Window* window, Uint32 flags)
{
    if (window != NULL) {
        window->flags = (window->flags & ~(Uint32)SDL_WINDOW_FULLSCREEN_DESKTOP) | (flags & SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    return 0;
}

void SDL_SetWindowIcon(SDL_Window* window, SDL_Surface* icon)
{
    (void)window;
    (void)icon;
}

int SDL_ShowCursor(int toggle)
{
    (void)toggle;
    return SDL_DISABLE;
}

// ---- Renderer ----

static bool make_display(void)
{
    for (int i = 0; i < PICTURES; i++) {
        pictures[i] = tpk_display_alloc_buffer(PANEL_W, PANEL_H);
        if (pictures[i] == NULL) {
            while (i-- > 0) {
                heap_caps_free(pictures[i]);
                pictures[i] = NULL;
            }
            SDL_OutOfMemory();
            return false;
        }
    }
    const esp_err_t res = tpk_display_init(PANEL_W, PANEL_H);
    if (res != ESP_OK) {
        SDL_SetError("Display set-up failed: %s", esp_err_to_name(res));
        return false;
    }
    return true;
}

SDL_Renderer* SDL_CreateRenderer(SDL_Window* window, int index, Uint32 flags)
{
    (void)window;
    (void)index;
    (void)flags;
    if (!display_ready) {
        display_ready = make_display();
        if (!display_ready) {
            ESP_LOGE(TAG, "%s", SDL_GetError());
            return NULL;
        }
    }
    return &the_renderer;
}

int SDL_GetRendererInfo(SDL_Renderer* renderer, SDL_RendererInfo* info)
{
    if (renderer == NULL || info == NULL) {
        return SDL_SetError("No renderer");
    }
    memset(info, 0, sizeof(*info));
    info->name = "tanmatsu";
    // Target textures: without them the engine doubles the picture itself for
    // "fuzzy", with a slow 24-bit stretch.
    info->flags               = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE;
    info->num_texture_formats = 1;
    info->texture_formats[0]  = SDL_PIXELFORMAT_RGB24;
    info->max_texture_width   = PANEL_W;
    info->max_texture_height  = PANEL_H;
    return 0;
}

int SDL_GetRendererOutputSize(SDL_Renderer* renderer, int* w, int* h)
{
    (void)renderer;
    if (w != NULL) *w = PANEL_W;
    if (h != NULL) *h = PANEL_H;
    return 0;
}

// 320x200 for square pixels, 1600x1200 for 4:3 (apply_aspect_ratio()).
int SDL_RenderSetLogicalSize(SDL_Renderer* renderer, int w, int h)
{
    (void)renderer;
    if (w <= 0 || h <= 0) {
        return SDL_SetError("Bad logical size %dx%d", w, h);
    }
    logical_w     = w;
    logical_h     = h;
    four_by_three = w * 3 == h * 4;
    return 0;
}

void SDL_RenderGetLogicalSize(SDL_Renderer* renderer, int* w, int* h)
{
    (void)renderer;
    if (w != NULL) *w = logical_w;
    if (h != NULL) *h = logical_h;
}

int SDL_RenderSetIntegerScale(SDL_Renderer* renderer, SDL_bool enable)
{
    (void)renderer;
    (void)enable;  // 320x200 at a whole multiple leaves half the panel black
    return 0;
}

// The menu asks where the pointer is in the picture: there is no pointer
// (SDL_GetMouseState()), so plain answers do.
void SDL_RenderGetViewport(SDL_Renderer* renderer, SDL_Rect* rect)
{
    (void)renderer;
    if (rect != NULL) {
        *rect = (SDL_Rect){0, 0, logical_w, logical_h};
    }
}

void SDL_RenderGetScale(SDL_Renderer* renderer, float* scale_x, float* scale_y)
{
    (void)renderer;
    if (scale_x != NULL) *scale_x = 1.0f;
    if (scale_y != NULL) *scale_y = 1.0f;
}

// ---- Textures ----

SDL_Texture* SDL_CreateTexture(SDL_Renderer* renderer, Uint32 format, int access, int w, int h)
{
    (void)renderer;
    (void)access;
    if (format != SDL_PIXELFORMAT_RGB24) {
        SDL_SetError("Only RGB24 textures");
        return NULL;
    }
    SDL_Texture* t = (SDL_Texture*)calloc(1, sizeof(SDL_Texture));
    if (t != NULL) {
        const char* quality = SDL_GetHint(SDL_HINT_RENDER_SCALE_QUALITY);
        t->w                = w;
        t->h                = h;
        t->smooth           = quality != NULL && quality[0] != '0' && quality[0] != '\0';
    }
    return t;
}

int SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect* rect, const void* pixels, int pitch)
{
    if (texture == NULL || rect != NULL || texture->w != GAME_W || texture->h != GAME_H) {
        return SDL_SetError("Only whole %dx%d updates", GAME_W, GAME_H);
    }
    source       = (const Uint8*)pixels;
    source_pitch = pitch;
    return 0;
}

int SDL_SetRenderTarget(SDL_Renderer* renderer, SDL_Texture* texture)
{
    (void)renderer;
    render_target = texture;
    return 0;
}

int SDL_RenderClear(SDL_Renderer* renderer)
{
    (void)renderer;
    return 0;
}

int SDL_RenderCopy(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect* srcrect, const SDL_Rect* dstrect)
{
    (void)renderer;
    (void)srcrect;
    (void)dstrect;
    if (render_target == NULL) {
        shown = texture;
    }
    return 0;
}

// ---- The picture ----

static inline Uint16 rgb565(const Uint8* p)
{
    return (Uint16)(((p[0] & 0xF8) << 8) | ((p[1] & 0xFC) << 3) | (p[2] >> 3));
}

// One line, each pixel once.
static void line_plain(Uint16* out, const Uint8* in)
{
    for (int x = 0; x < GAME_W; x++, in += 3) {
        out[x] = rgb565(in);
    }
}

// One line, each pixel twice.
static void line_double(Uint16* out, const Uint8* in)
{
    uint32_t* q = (uint32_t*)out;  // the pictures are aligned, their lines even
    for (int x = 0; x < GAME_W; x++, in += 3) {
        const uint32_t c = rgb565(in);
        q[x]             = c | (c << 16);
    }
}

// One line of 768 pixels: five pixels become twelve (2 2 3 2 3).
#define SQUARE_W 768
static void line_square(Uint16* out, const Uint8* in)
{
    for (int x = 0; x < GAME_W; x += 5, in += 15, out += 12) {
        const Uint16 a = rgb565(in), b = rgb565(in + 3), c = rgb565(in + 6), d = rgb565(in + 9), e = rgb565(in + 12);
        out[0] = out[1] = a;
        out[2] = out[3] = b;
        out[4] = out[5] = out[6] = c;
        out[7] = out[8] = d;
        out[9] = out[10] = out[11] = e;
    }
}

// Draws the source `width` pixels wide and `height` lines tall.
static void draw(Uint16* picture, int width, int height)
{
    int last = -1;
    for (int y = 0; y < height; y++) {
        Uint16*   out  = picture + y * width;
        const int from = y * GAME_H / height;
        if (from == last) {
            memcpy(out, out - width, (size_t)width * sizeof(Uint16));
            continue;
        }
        last            = from;
        const Uint8* in = source + from * source_pitch;
        if (width == GAME_W) {
            line_plain(out, in);
        } else if (width == GAME_W * 2) {
            line_double(out, in);
        } else {
            line_square(out, in);
        }
    }
}

void SDL_RenderPresent(SDL_Renderer* renderer)
{
    (void)renderer;
    tpk_crashlog_progress();
    if (!display_ready || source == NULL || shown == NULL) {
        return;
    }
    Uint16* picture = NULL;
    while (picture == NULL) {
        for (int i = 0; i < PICTURES && picture == NULL; i++) {
            if (!tpk_display_picture_busy(pictures[i])) {
                picture = pictures[i];
            }
        }
        if (picture == NULL) {
            tpk_display_present_wait();
        }
    }

    const int64_t t0 = esp_timer_get_time();
    int           width, height;
    float         aspect;  // what the PPA still has to stretch
    if (!shown->smooth) {
        width  = four_by_three ? GAME_W * 2 : SQUARE_W;
        height = PANEL_H;
        aspect = 1.0f;
    } else {
        const int times = shown->w / GAME_W;  // 2 for "fuzzy", 1 for "blurry"
        width           = GAME_W * times;
        height          = GAME_H * times;
        aspect          = four_by_three ? 1.2f : 1.0f;
    }
    draw(picture, width, height);
    convert_us += esp_timer_get_time() - t0;
    convert_count++;

    tpk_display_set_pixel_aspect(aspect);
    tpk_display_present_async_sized(picture, width, height, 0);
    frame_number++;
}

unsigned pop_video_frame_number(void)
{
    return frame_number;
}

unsigned pop_video_take_convert_us(void)
{
    const unsigned mean = convert_count ? (unsigned)(convert_us / convert_count) : 0;
    convert_us          = 0;
    convert_count       = 0;
    return mean;
}

void pop_video_stop(uint32_t ms)
{
    if (display_ready) {
        tpk_display_present_wait_ms(ms);
    }
}
