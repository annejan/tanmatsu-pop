// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Host stand-in, see tools/host/build.sh.
#pragma once
#include <stdlib.h>
#include <stdint.h>
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM 2
#define MALLOC_CAP_8BIT 4
#define heap_caps_malloc(s,c) malloc(s)
#define heap_caps_free free
#define heap_caps_get_free_size(c) (20u<<20)
#ifndef MALLOC_CAP_SPIRAM
#define MALLOC_CAP_SPIRAM 1024
#endif
static inline unsigned heap_caps_get_largest_free_block(int c){return 20u<<20;}
