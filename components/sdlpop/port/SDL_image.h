// SPDX-FileCopyrightText: 1997-2024 Sam Lantinga <slouken@libsdl.org>
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: Zlib
//
// The part of SDL_image 2.8 that SDLPoP calls, with SDL_image's names.
// port/sdl2_image.c has the functions: PNG only.

#ifndef SDL_IMAGE_H_
#define SDL_IMAGE_H_

#include "SDL.h"
#include "begin_code.h"

#ifdef __cplusplus
extern "C" {
#endif

extern DECLSPEC SDL_Surface* SDLCALL IMG_Load(const char* file);
extern DECLSPEC SDL_Surface* SDLCALL IMG_Load_RW(SDL_RWops* src, int freesrc);
extern DECLSPEC int SDLCALL          IMG_SavePNG(SDL_Surface* surface, const char* file);

#define IMG_SetError SDL_SetError
#define IMG_GetError SDL_GetError

#ifdef __cplusplus
}
#endif
#include "close_code.h"

#endif /* SDL_IMAGE_H_ */
