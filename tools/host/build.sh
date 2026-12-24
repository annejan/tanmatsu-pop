#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Builds and runs the port on a PC, in 32 bits as on the badge, with the
# address and undefined-behaviour sanitizers. Needs gcc with 32-bit libraries.
#   tools/host/build.sh                          build build/host/pop
#   tools/host/build.sh <data> <script> [args]   build, then play <script> (one
#       of tools/host/scripts/) with the .DAT files in the folder <data>, in a
#       copy under build/host/sd. Pictures go to build/host/out.
# seg006.c:600 always gives a "misaligned address" error: the engine reads its
# table that way, and the badge can.

set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
O=$root/build/host
C=$root/components/sdlpop
D=$root/components/dbopl
K=$root/port-kit/components
BSP=$root/managed_components/badgeteam__badge-bsp
JOBS=${JOBS:-2}
mkdir -p "$O"/{gen,obj,out,inc/SDL2,sd/pop}
# managed_components and SDL's folder come from a first badge build.
test -d "$BSP" || { echo "Run make build DEVICE=tanmatsu first (it fetches the BSP)" >&2; exit 1; }
cp -u "$C"/SDL/include/*.h "$O/inc/SDL2/"
cp "$C/port/SDL_config_tanmatsu.h" "$O/inc/SDL2/SDL_config.h"
cp "$C/port/SDL_image.h" "$O/inc/SDL2/SDL_image.h"
python3 -I tools/host/patch.py "$O/gen"

SAN="-fsanitize=address,undefined"
F="-m32 -g -O1 -w -fno-omit-frame-pointer $SAN -I$root/tools/host/stub -I$O/inc -I$O/inc/SDL2 -I$C/port
   -I$K/tpk_display/include -I$K/tpk_audio/include -I$K/tpk_crashlog/include -idirafter $BSP
   -funsigned-char -DPOP_HOST '-DPOP_SD_MOUNT=\"$O/sd\"'"
{
    for f in "$O"/gen/*.c; do
        n=$(basename "$f" .c)
        echo "gcc $F -std=gnu17 -fsigned-char -I$C/SDLPoP/src -include $C/port/pop_files.h $([ "$n" = main ] && echo -Dmain=sdlpop_main) -c $f -o $O/obj/$n.o"
    done
    for f in SDL_error SDL_hints SDL_list SDL_log atomic/SDL_atomic atomic/SDL_spinlock cpuinfo/SDL_cpuinfo \
        file/SDL_rwops stdlib/SDL_crc16 stdlib/SDL_crc32 stdlib/SDL_getenv stdlib/SDL_iconv stdlib/SDL_malloc \
        stdlib/SDL_qsort stdlib/SDL_stdlib stdlib/SDL_string video/SDL_{RLEaccel,blit,blit_0,blit_1,blit_A,blit_N} \
        video/SDL_{blit_auto,blit_copy,blit_slow,bmp,fillrect,pixels,rect,stretch,surface}; do
        echo "gcc $F -DDYNAPI_NEEDS_DLOPEN -DSDL_HAVE_BLIT_AUTO=0 -DSDL_HAVE_RLE=0 -DSDL_DISABLE_IMMINTRIN_H -mno-sse -mno-mmx $([ $f = file/SDL_rwops ] && echo "-include $C/port/pop_files.h") -I$C/SDL/src -I$C/SDL/src/video -c $C/SDL/src/$f.c -o $O/obj/$(basename $f).o"
    done
    for f in opl3_dbopl pop_files pop_pad pop_autorun sdl2_audio sdl2_core sdl2_events sdl2_image sdl2_video; do
        echo "gcc $F -I$C/stb -I$D/include -idirafter $C/SDLPoP/src -c $C/port/$f.c -o $O/obj/$f.o"
    done
    echo "g++ $F -O2 -I$D/include -I$D -c $D/dbopl_c.cpp -o $O/obj/dbopl_c.o"
    echo "g++ $F -O2 -I$D -c $D/dosbox/dbopl.cpp -o $O/obj/dbopl.o"
    echo "gcc $F -c $root/tools/host/host.c -o $O/obj/host.o"
} | tr -d '\n' | sed 's/gcc -m32/\ngcc -m32/g; s/g++ -m32/\ng++ -m32/g' | sed '/^$/d' | xargs -P"$JOBS" -d '\n' -I{} sh -c '{}'
g++ -m32 $SAN "$O"/obj/*.o -o "$O/pop" -ldl -lm
[ $# -ge 2 ] || exit 0

data=$1 script=$2
shift 2
mkdir -p "$O/sd/pop/data"
cp "$data"/*.DAT "$O/sd/pop/data/"
OUT="$O/out" SCRIPT="$script" ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 "$O/pop" "$@"
