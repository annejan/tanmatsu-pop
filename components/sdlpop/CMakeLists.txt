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
        # A line that starts with "=" was read for ever.
        "\t\t\treport(section, name, value)@SEMI@\n\t\t}"
        "\t\t\treport(section, name, value)@SEMI@\n\t\t} else if ((cnt = fgetc(f)) == '=') {
\t\t\tfscanf(f, \"%*[^\\n]\")@SEMI@\n\t\t} else if (cnt != EOF) {\n\t\t\tungetc(cnt, f)@SEMI@\n\t\t}"
    )
    # FAT refuses some characters in a name, and a replay that could not be
    # written was reported as saved.
    pop_patch(replay
        "\tchar full_filename[POP_MAX_PATH] = \"\"@SEMI@\n"
        "\tfor (char* c = input_filename@SEMI@ *c != 0@SEMI@ ++c) if (strchr(\"/\\\\:*?<>|\\\"\", *c)) *c = '_'@SEMI@
\tchar full_filename[POP_MAX_PATH] = \"\"@SEMI@\n"
        "\t\tfclose(replay_fp)@SEMI@\n\t\treplay_fp = NULL@SEMI@\n\t}\n\n\treturn 1@SEMI@"
        "\t\tint ok = fflush(replay_fp) == 0 && !ferror(replay_fp)@SEMI@\n\t\tif (fclose(replay_fp) != 0) ok = 0@SEMI@\n\t\tif (!ok) remove(full_filename)@SEMI@
\t\treplay_fp = NULL@SEMI@\n\t\treturn ok@SEMI@\n\t}\n\n\treturn 0@SEMI@"
        # A replay's options and mod replaced the player's own for good. Tab
        # keeps the replay's pictures: this frame is still drawn with them, and
        # the next replay loads its own.
        "void apply_replay_options(void) {\n"
        "static fixes_options_type stored_fixes@SEMI@\nstatic custom_options_type stored_custom, stored_custom_defaults@SEMI@
static byte stored_use_custom, options_stored, other_resources@SEMI@\nstatic char stored_mod_data_path[POP_MAX_PATH]@SEMI@
extern bool were_settings_changed@SEMI@ // menu.c
void save_ingame_settings(void)@SEMI@\n
void apply_replay_options(void) {\n\tstored_fixes = fixes_saved@SEMI@\n\tstored_custom = custom_saved@SEMI@
\tstored_custom_defaults = custom_defaults@SEMI@\n\tstored_use_custom = use_custom_options@SEMI@
\tmemcpy(stored_mod_data_path, mod_data_path, sizeof(mod_data_path))@SEMI@\n\toptions_stored = 1@SEMI@\n"
        "\treload_resources()@SEMI@\n}\n\nvoid restore_normal_options(void) {\n"
        "\treload_resources()@SEMI@\n\tother_resources = strcmp(levelset_name, stored_levelset_name) != 0@SEMI@\n}\n\nvoid restore_normal_options(void) {\n"
        "\tmemcpy(levelset_name, stored_levelset_name, sizeof(levelset_name))@SEMI@\n\tuse_custom_levelset = (levelset_name[0] == '\\0') ? 0 : 1@SEMI@\n"
        "\tmemcpy(levelset_name, stored_levelset_name, sizeof(levelset_name))@SEMI@\n\tuse_custom_levelset = (levelset_name[0] == '\\0') ? 0 : 1@SEMI@
\tif (options_stored) {\n\t\toptions_stored = 0@SEMI@\n\t\tfixes_saved = stored_fixes@SEMI@\n\t\tcustom_saved = stored_custom@SEMI@
\t\tcustom_defaults = stored_custom_defaults@SEMI@\n\t\tturn_fixes_and_enhancements_on_off(use_fixes_and_enhancements)@SEMI@
\t\tturn_custom_options_on_off(stored_use_custom)@SEMI@\n\t\tmemcpy(mod_data_path, stored_mod_data_path, sizeof(mod_data_path))@SEMI@
\t\tif (were_settings_changed) {\n\t\t\tsave_ingame_settings()@SEMI@\n\t\t\twere_settings_changed = false@SEMI@\n\t\t}\n\t}
\tif (!replaying && other_resources) {\n\t\tother_resources = 0@SEMI@\n\t\tstop_sounds()@SEMI@\n\t\treload_resources()@SEMI@\n\t}\n"
        # The menu, drawn over the picture, hid the question for the name.
        "\t// prompt for replay filename\n"
        "\tif (is_menu_shown) menu_was_closed()@SEMI@\n\t// prompt for replay filename\n"
    )
    # A map of a level that is not there: room -1 and a table's row -1.
    pop_patch(screenshot
        "\tif (!cheats_enabled) return@SEMI@"
        "\tif (!cheats_enabled || start_level < 0 || is_cutscene || is_ending_sequence) return@SEMI@"
    )
    # The menu's texts as pointers to flash: 320 bytes a setting less of
    # internal RAM, 52 KB in all.
    pop_patch(menu
        "\tchar text[64]@SEMI@\n\tchar explanation[256]@SEMI@"
        "\tconst char* text@SEMI@\n\tconst char* explanation@SEMI@"
        # During a replay the options are the replay's: restore_normal_options()
        # saves the player's.
        "\tif (were_settings_changed) {\n\t\tsave_ingame_settings()@SEMI@"
        "\tif (were_settings_changed && !replaying) {\n\t\tsave_ingame_settings()@SEMI@"
        # The engine reads enable_fade nowhere.
        "#ifdef USE_FADE\n\t\t{.id = SETTING_ENABLE_FADE,"
        "#if 0 // does nothing\n\t\t{.id = SETTING_ENABLE_FADE,"
        # Last in SDLPoP.cfg, so that a file without it is still read.
        "\tprocess(custom_saved)@SEMI@\n"
        "\tprocess(custom_saved)@SEMI@\n\tprocess(cheats_enabled)@SEMI@\n"
    )
    # Music and an effect together can pass 16 bits. The flag that starts a tune
    # is set under the audio lock: the compiler moved it before the tune's own
    # state, which the audio task on the other core then reads.
    pop_patch(midi
        "\t\t\t\t\t((short*)stream)[sample] += temp_buffer[sample]@SEMI@"
        "\t\t\t\t\tint sum = ((short*)stream)[sample] + temp_buffer[sample]@SEMI@
\t\t\t\t\t((short*)stream)[sample] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum@SEMI@"
        "\tmidi_playing = 1@SEMI@"
        "\tSDL_LockAudio()@SEMI@\n\tmidi_playing = 1@SEMI@\n\tSDL_UnlockAudio()@SEMI@"
        # The notes that still sound when a tune ends die away under a fade of
        # 250 ms, also when the engine stops all sounds just then. They stopped
        # dead, and an effect that played lost the rest of its block.
        "void midi_callback(void *userdata, Uint8 *stream, int len) {\n"
        "int midi_tail_frames@SEMI@
void midi_tail(short* stream, int frames) {
\tshort buffer[256 * 2]@SEMI@
\twhile (frames > 0 && midi_tail_frames > 0) {
\t\tint n = MIN(MIN(frames, midi_tail_frames), 256)@SEMI@
\t\tOPL3_GenerateStream(&opl_chip, buffer, n)@SEMI@
\t\tfor (int i = 0@SEMI@ i < n * 2@SEMI@ ++i) {
\t\t\tint sum = stream[i]@SEMI@
\t\t\tif (is_sound_on && enable_music) sum += buffer[i] * (midi_tail_frames - i / 2) / (mixing_freq / 4)@SEMI@
\t\t\tstream[i] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum@SEMI@
\t\t}
\t\tstream += n * 2@SEMI@
\t\tframes -= n@SEMI@
\t\tmidi_tail_frames -= n@SEMI@
\t}
}

void midi_callback(void *userdata, Uint8 *stream, int len) {\n"
        "\t\t\t\tSDL_memset(stream, 0, frames_needed * 4)@SEMI@\n"
        "\t\t\t\tmidi_tail_frames = mixing_freq / 4@SEMI@\n\t\t\t\tmidi_tail((short*)stream, frames_needed)@SEMI@\n"
        "\tstop_midi()@SEMI@\n\tif (buffer == NULL) return@SEMI@\n"
        "\tstop_midi()@SEMI@\n\tSDL_LockAudio()@SEMI@\n\tmidi_tail_frames = 0@SEMI@\n\tSDL_UnlockAudio()@SEMI@\n\tif (buffer == NULL) return@SEMI@\n"
    )
    # Room -1, which check_chomped_kid() can pass, was looked up in the table of
    # rooms. It means "no room", as 0 does.
    pop_patch(seg006
        "int find_room_of_tile() {\n\tagain:"
        "int find_room_of_tile() {\n\tif (curr_room < 0) curr_room = 0@SEMI@\n\tagain:"
    )
    # A new game over a running one leaked the pictures behind the figures.
    # The quicksave goes to a second file first, and is read once in full before
    # it changes the game: one bad write cost the old save and mixed two levels.
    # picolibc's fclose() does not report a write that failed, so flush first.
    # Below the last row of y_land[]: keep falling until exit_room() moves him to
    # the room below. check_grab() reads the same table, so return before it.
    pop_patch(seg005
        "\tif ((word)y_land[Char.curr_row + 1] > (word)Char.y) {"
        "\tif (Char.curr_row > 3) return@SEMI@\n\tif ((word)y_land[Char.curr_row + 1] > (word)Char.y) {"
    )
    pop_patch(seg000
        # The menu's cheats setting is in SDLPoP.cfg, read before this.
        "\tcheats_enabled = check_param(\"megahit\") != NULL@SEMI@"
        "\tif (check_param(\"megahit\") != NULL) cheats_enabled = 1@SEMI@"
        "\tis_ending_sequence = false@SEMI@ // added\n\tpeels_count = 0@SEMI@"
        "\tis_ending_sequence = false@SEMI@ // added\n\tfree_peels()@SEMI@"

        "\tquick_fp = fopen(path, \"wb\")@SEMI@\n\tif (quick_fp != NULL) {\n\t\tprocess_save((void*) quick_version, COUNT(quick_version))@SEMI@\n\t\tok = quick_process(process_save)@SEMI@\n\t\tfclose(quick_fp)@SEMI@\n\t\tquick_fp = NULL@SEMI@"
        "\tchar new_path[POP_MAX_PATH + 8]@SEMI@\n\tsnprintf(new_path, sizeof(new_path), \"%s.new\", path)@SEMI@\n\tquick_fp = fopen(new_path, \"wb\")@SEMI@
\tif (quick_fp != NULL) {\n\t\tok = process_save((void*) quick_version, COUNT(quick_version)) && quick_process(process_save)@SEMI@
\t\tif (fflush(quick_fp) != 0) ok = 0@SEMI@\n\t\tif (fclose(quick_fp) != 0) ok = 0@SEMI@\n\t\tquick_fp = NULL@SEMI@
\t\tif (ok) {\n\t\t\tremove(path)@SEMI@\n\t\t\tok = rename(new_path, path) == 0@SEMI@\n\t\t} else {\n\t\t\tremove(new_path)@SEMI@\n\t\t}"

        "\t\tif (fwrite(&hitp_beg_lev, 1, 2, handle) != 2) goto error@SEMI@"
        "\t\tif (fwrite(&hitp_beg_lev, 1, 2, handle) != 2 || fflush(handle) != 0) goto error@SEMI@"

        "int quick_load(void) {"
        "static int process_check(void* data, size_t data_size) {\n\tstatic byte skipped[sizeof(level_type)]@SEMI@
\treturn data_size <= sizeof(skipped) && fread(skipped, data_size, 1, quick_fp) == 1@SEMI@\n}\n\nint quick_load(void) {"

        "\tquick_fp = fopen(path, \"rb\")@SEMI@"
        "\tquick_fp = fopen(path, \"rb\")@SEMI@
\tif (quick_fp == NULL) {\n\t\tchar new_path[POP_MAX_PATH + 8]@SEMI@\n\t\tsnprintf(new_path, sizeof(new_path), \"%s.new\", path)@SEMI@\n\t\tquick_fp = fopen(new_path, \"rb\")@SEMI@\n\t}"

        "\t\tprocess_load(quick_control, COUNT(quick_control))@SEMI@\n\t\tif (strcmp(quick_control, quick_version) != 0) {"
        "\t\tif (!process_load(quick_control, COUNT(quick_control)) || strcmp(quick_control, quick_version) != 0
\t\t\t\t|| !quick_process(process_check) || fseek(quick_fp, COUNT(quick_control), SEEK_SET) != 0) {"
    )
    # Sounds: allocate what they need, not three times as much (6 MB in place
    # of 2), and free them. Fast forward keeps the sound at its own speed: ten
    # times the synthesizer's work does not fit in a core.
    pop_patch(seg009
        # Settings changed during a replay are saved with the player's options.
        "void quit(int exit_code) {\n"
        "void quit(int exit_code) {\n\textern void restore_normal_options(void)@SEMI@\n\tif (replaying) restore_normal_options()@SEMI@\n"
        "malloc(sizeof(sound_buffer_type) + expanded_length)"
        "malloc(sizeof(sound_buffer_type))"
        "malloc(sizeof(short) * converted_buffer->converted.length)"
        "malloc(expanded_length)"
        "\t\tfree(buffer->ogg.file_contents)@SEMI@\n\t}"
        "\t\tfree(buffer->ogg.file_contents)@SEMI@\n\t}\n\tif (buffer->type == sound_digi_converted) free(buffer->converted.samples)@SEMI@"
        # Close the folder also when it has no such file.
        "\t\treturn data@SEMI@\n\t} else {\n\t\tfree(data)@SEMI@"
        "\t\treturn data@SEMI@\n\t} else {\n\t\tif (data->dp != NULL) closedir(data->dp)@SEMI@\n\t\tfree(data)@SEMI@"
        "\tif (audio_speed > 1) {\n\t\tlen = len_orig * audio_speed@SEMI@"
        "\tif (false) {\n\t\tlen = len_orig * audio_speed@SEMI@"
        "\tif (audio_speed > 1) {\n\n"
        "\tif (false) {\n\n"
        # The palette block of every sprite set was never freed.
        "\tset_loaded_palette(pal_ptr)@SEMI@\n\treturn chtab@SEMI@"
        "\tset_loaded_palette(pal_ptr)@SEMI@\n\tfree(shpl)@SEMI@\n\treturn chtab@SEMI@"
        # The end of a tune: see midi above. stop_ogg() ran at every stop of the
        # sounds and paused the device, which silenced that end too.
        "\t\tmidi_callback(userdata, stream, len)@SEMI@\n\t} else if (ogg_playing) {\n\t\togg_callback(userdata, stream, len)@SEMI@\n\t}"
        "\t\tmidi_callback(userdata, stream, len)@SEMI@\n\t} else {\n\t\textern void midi_tail(short* stream, int frames)@SEMI@
\t\tif (ogg_playing) ogg_callback(userdata, stream, len)@SEMI@\n\t\tmidi_tail((short*)stream, len / 4)@SEMI@\n\t}"
        "\tSDL_PauseAudio(1)@SEMI@\n\tif (!ogg_playing) return@SEMI@"
        "\tif (!ogg_playing) return@SEMI@"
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
    port/cardtest.c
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
    PRIV_REQUIRES badge-bsp dbopl esp_hw_support esp_lcd esp_mm esp_pm esp_timer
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
