# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# SDLPoP for the Tanmatsu.
#   SDLPoP/   the engine, an unchanged submodule
#   SDL/      SDL 2.32.10: only its surfaces, blitters, RWops and helpers are
#             compiled; port/sdl2_*.c is the rest of SDL
#   stb/      stb_image, for the loose PNG files that SDLPoP can use
#   port/     the Tanmatsu's side
# The few engine files that must differ are changed copies in the build
# folder: see pop_patch() below.

set(POP ${CMAKE_CURRENT_LIST_DIR}/SDLPoP/src)
set(SDL ${CMAKE_CURRENT_LIST_DIR}/SDL)
set(GEN ${CMAKE_CURRENT_BINARY_DIR}/sdlpop_patched)
# <SDL2/SDL.h> and <SDL2/SDL_image.h>: the engine names the folder.
set(SDL_ROOT ${CMAKE_CURRENT_BINARY_DIR}/sdl_include)
set(SDL_INC ${SDL_ROOT}/SDL2)

set(pop_names main data seg000 seg001 seg002 seg003 seg004 seg005 seg006 seg007 seg008 seg009 seqtbl
    replay options lighting screenshot menu midi stb_vorbis)

# ---- Changed copies ----

# pop_patch(<file> <old> <new> [<old> <new>...]): a copy of an engine file with
# each <old> replaced. Every <old> must be there exactly once, so an update of
# the submodule that touches it stops the build. @SEMI@ stands for ";".
set(pop_patched)
function(pop_patch name)
    file(READ ${POP}/${name}.c text)
    set(args ${ARGN})
    # CMake lists: keep the file's own semicolons and brackets out of them.
    while(args)
        list(POP_FRONT args old new)
        string(REPLACE "@SEMI@" ";" old "${old}")
        string(REPLACE "@SEMI@" ";" new "${new}")
        string(FIND "${text}" "${old}" first)
        string(FIND "${text}" "${old}" last REVERSE)
        if(first EQUAL -1 OR NOT first EQUAL last)
            message(FATAL_ERROR "${name}.c: the text to change is not there exactly once: ${old}")
        endif()
        string(REPLACE "${old}" "${new}" text "${text}")
    endwhile()
    # Only when it differs: an unchanged copy is not compiled again.
    set(out ${GEN}/${name}.c)
    set(have "")
    if(EXISTS ${out})
        file(READ ${out} have)
    endif()
    if(NOT "${have}" STREQUAL "${text}")
        file(WRITE ${out} "${text}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${POP}/${name}.c)
    set(pop_patched ${pop_patched} ${name} PARENT_SCOPE)
endfunction()

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    # 4:3, as on a DOS monitor, when there is no SDLPoP.ini. The player can
    # change it in the game's menu.
    pop_patch(options
        "\tuse_correct_aspect_ratio = 0@SEMI@"
        "\tuse_correct_aspect_ratio = 1@SEMI@"
    )
    # The menu's texts as pointers to flash: 320 bytes a setting less of
    # internal RAM, 52 KB in all.
    pop_patch(menu
        "\tchar text[64]@SEMI@\n\tchar explanation[256]@SEMI@"
        "\tconst char* text@SEMI@\n\tconst char* explanation@SEMI@"
    )
    # Music and an effect together can pass 16 bits.
    pop_patch(midi
        "\t\t\t\t\t((short*)stream)[sample] += temp_buffer[sample]@SEMI@"
        "\t\t\t\t\tint sum = ((short*)stream)[sample] + temp_buffer[sample]@SEMI@
\t\t\t\t\t((short*)stream)[sample] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum@SEMI@"
    )
    # A new game over a running one leaked the pictures behind the figures.
    pop_patch(seg000
        "\tis_ending_sequence = false@SEMI@ // added\n\tpeels_count = 0@SEMI@"
        "\tis_ending_sequence = false@SEMI@ // added\n\tfree_peels()@SEMI@"
    )
    # Sounds: allocate what they need, not three times as much (6 MB in place
    # of 2), and free them. Fast forward keeps the sound at its own speed: ten
    # times the synthesizer's work does not fit in a core.
    pop_patch(seg009
        "malloc(sizeof(sound_buffer_type) + expanded_length)"
        "malloc(sizeof(sound_buffer_type))"
        "malloc(sizeof(short) * converted_buffer->converted.length)"
        "malloc(expanded_length)"
        "\t\tfree(buffer->ogg.file_contents)@SEMI@\n\t}"
        "\t\tfree(buffer->ogg.file_contents)@SEMI@\n\t}\n\tif (buffer->type == sound_digi_converted) free(buffer->converted.samples)@SEMI@"
        "\tif (audio_speed > 1) {\n\t\tlen = len_orig * audio_speed@SEMI@"
        "\tif (false) {\n\t\tlen = len_orig * audio_speed@SEMI@"
        "\tif (audio_speed > 1) {\n\n"
        "\tif (false) {\n\n"
    )
endif()

set(pop_srcs)
foreach(name ${pop_names})
    if(name IN_LIST pop_patched)
        list(APPEND pop_srcs ${GEN}/${name}.c)
    else()
        list(APPEND pop_srcs ${POP}/${name}.c)
    endif()
endforeach()

# ---- SDL ----

# SDL's headers with the badge's SDL_config.h: they include it by quotes, from
# their own folder, so the folder is copied.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    file(MAKE_DIRECTORY ${SDL_INC})
    file(GLOB sdl_headers ${SDL}/include/*.h)
    foreach(h ${sdl_headers})
        get_filename_component(name ${h} NAME)
        if(NOT name STREQUAL "SDL_config.h")
            configure_file(${h} ${SDL_INC}/${name} COPYONLY)
        endif()
    endforeach()
    configure_file(${CMAKE_CURRENT_LIST_DIR}/port/SDL_config_tanmatsu.h ${SDL_INC}/SDL_config.h COPYONLY)
    configure_file(${CMAKE_CURRENT_LIST_DIR}/port/SDL_image.h ${SDL_INC}/SDL_image.h COPYONLY)
endif()

set(sdl_srcs)
foreach(f SDL_error SDL_hints SDL_list SDL_log atomic/SDL_atomic atomic/SDL_spinlock cpuinfo/SDL_cpuinfo
        file/SDL_rwops stdlib/SDL_crc16 stdlib/SDL_crc32 stdlib/SDL_getenv stdlib/SDL_iconv stdlib/SDL_malloc
        stdlib/SDL_qsort stdlib/SDL_stdlib stdlib/SDL_string video/SDL_RLEaccel video/SDL_blit video/SDL_blit_0
        video/SDL_blit_1 video/SDL_blit_A video/SDL_blit_N video/SDL_blit_auto video/SDL_blit_copy
        video/SDL_blit_slow video/SDL_bmp video/SDL_fillrect video/SDL_pixels video/SDL_rect video/SDL_stretch
        video/SDL_surface)
    list(APPEND sdl_srcs ${SDL}/src/${f}.c)
endforeach()

set(port_srcs
    port/opl3_dbopl.c
    port/pop_autorun.c
    port/pop_files.c
    port/pop_pad.c
    port/pop_tanmatsu.c
    port/sdl2_audio.c
    port/sdl2_core.c
    port/sdl2_events.c
    port/sdl2_image.c
    port/sdl2_video.c
)

idf_component_register(
    SRCS ${pop_srcs} ${sdl_srcs} ${port_srcs}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS ${SDL_ROOT} ${SDL_INC}
    PRIV_REQUIRES badge-bsp dbopl esp_hw_support esp_pm esp_timer
        tpk_audio tpk_badge_hid tpk_crashlog tpk_display tpk_profiler tpk_sdlog
    LDFRAGMENTS linker.lf
)

# The engine: its file calls go through port/pop_files.c. "char" is signed on
# the machines it is written for; the RISC-V compiler takes it as unsigned.
# gnu17: GCC 15's C23 refuses its older function types.
set_property(SOURCE ${pop_srcs} APPEND PROPERTY COMPILE_OPTIONS
    -std=gnu17 -fsigned-char -I${POP} -include ${CMAKE_CURRENT_LIST_DIR}/port/pop_files.h)
set_property(SOURCE port/opl3_dbopl.c APPEND PROPERTY COMPILE_OPTIONS -I${POP})
set_property(SOURCE ${POP}/main.c APPEND PROPERTY COMPILE_DEFINITIONS main=sdlpop_main)

# SDL's own sources: no dynamic API (SDL_Foo, not SDL_Foo_REAL).
set_property(SOURCE ${sdl_srcs} APPEND PROPERTY COMPILE_DEFINITIONS DYNAPI_NEEDS_DLOPEN
    # Not used by the engine; SDL_blit_slow.c still covers every pair.
    SDL_HAVE_BLIT_AUTO=0 SDL_HAVE_RLE=0)
set_property(SOURCE ${sdl_srcs} APPEND PROPERTY COMPILE_OPTIONS -I${SDL}/src -I${SDL}/src/video)
# SDL_RWFromFile() takes the engine's relative paths too.
set_property(SOURCE ${SDL}/src/file/SDL_rwops.c APPEND PROPERTY COMPILE_OPTIONS
    -include ${CMAKE_CURRENT_LIST_DIR}/port/pop_files.h)
set_property(SOURCE port/sdl2_image.c APPEND PROPERTY COMPILE_OPTIONS -I${CMAKE_CURRENT_LIST_DIR}/stb)
# Other people's code: no warnings.
set_property(SOURCE ${pop_srcs} ${sdl_srcs} APPEND PROPERTY COMPILE_OPTIONS -w)

if(POP_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE POP_RELEASE=1)
endif()

# exit() goes back to the launcher (port/pop_tanmatsu.c).
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=exit")
