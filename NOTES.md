# Notes

## The human's answers

- 2026-12-24: port the DOS version of Prince of Persia. The defaults below were
  announced; no objection so far.

## Decisions

- Engine: SDLPoP aa2a17b (1.24 RC), unchanged submodule. Changes are made on
  copies in the build folder: `pop_patch()` in `components/sdlpop/CMakeLists.txt`.
- SDL: its own surfaces, blitters and RWops (2.32.10, as tanmatsu-keen and
  tanmatsu-sc2); window, renderer, events, sound and time in `port/sdl2_*.c`.
- Shared pieces: tanmatsu-port-kit cfabc18. Scaffold from tanmatsu-homm2
  f7dba7e, input and lifecycle from tanmatsu-sc2 b74b850.
- Data: the 21 `.DAT` files (363 KB) in `/sd/pop/data`. Settings, saved games,
  hall of fame, replays, screenshots and the log in `/sd/pop`. The repository and
  the app contain no game data. The SDLPoP submodule has the original's data in
  `data/`: never package it.
- Picture: 320x200 RGB24 to RGB565 on the CPU. Default 4:3, sharp: 640x480 made
  on the CPU, since the PPA's steps of 1/16 give 640x475. "Fuzzy" and "blurry"
  go through the PPA.
- Sound: 44100 Hz. Music on DOSBox's OPL (`components/dbopl`, from tanmatsu-moo)
  in OPL2 mode, not SDLPoP's Nuked OPL3: 780 against 5120 instructions a frame
  on the host.
- Tasks: game on core 0 (priority 5, 128 KB stack in PSRAM); sound (10), input
  (6) and heartbeat (2) on core 1.
- `CONFIG_FREERTOS_HZ=1000`: the engine waits with `SDL_Delay(1)`.
- Fast forward (backquote) keeps the sound at its own speed.
- PRINCE.EXE next to the settings changes the guards' skills (SDLPoP reads its
  tables). Upstream's behaviour, kept; the README asks for the `.DAT` files only.
- Licence: GPL-3.0-or-later as a whole. Slug `com.annejan.pop`.
- 2026-12-24, the human: public repository and a tag. The pull request to the
  app repository waits for one more test, with the binary of the tag.

## Badge protocol

- Claim with the tanmatsu MCP server (`badge_claim`, SD folder `/sd/pop`),
  install with `appfs_install`, release after. Log: `/sd/pop/log.txt`; profile:
  `/sd/pop/profile.bin`.
- When the badge moves to another USB port, `build/.p4_usb_port` is out of date.
- Unattended run: `/sd/pop/autorun.txt` (`port/pop_autorun.c`), debug builds.

## Builds

1. (2026-12-24, not on the badge yet) First build that links: 1,088,784 bytes,
   17 pages of AppFS. The data is on the card, in `/sd/pop/data`.
2. (2026-12-24) After a review by four readers: 18 confirmed findings fixed
   (stall detector started, gamepad no longer turns the arrow keys off, dates of
   SDLPoP.ini, quicksave through a second file, engine messages in the log, key
   repeat in the menu, torch shadows without light.png). 1,090,864 bytes. The
   same code played levels on the host under ASAN without an error.
3. (2026-12-24, df8ca92) First runs on the badge, unattended, three times: intro,
   level 1, quicksave, quickload, screenshot, quit to the launcher. 12.0
   pictures a second (the game's own speed), 8.3 ms to make one, music 13 % of
   core 1, 24 MB of PSRAM free. .DAT files and existence checks now stay in
   memory: quickload 2.4 s to 0.1 s, start of a level 2.8 s to 0.5 s. Installed
   on the card in /sd/apps/com.annejan.pop, not in AppFS (Blood needs the room).
   Nobody has looked at the panel or listened yet.
4. (2026-12-24, 9359a28) Tested unattended: all 14 levels with random keys, 8 s each, then the menu: no crash, 12.0
   pictures a second in play, 24.1 MB of PSRAM free at the end as at the start.
   Pictures of the panel's own buffer (levels 1, 4, 7, 12, menu, intro) are
   right. The PC's microphone heard the intro up to 19 dB above the room, and the
   tune matches the PC build's render with no drift over 20 s. Not tested: the
   real keys (Shift with two arrows), a real gamepad.
5. (2026-12-24) After four testers on the host build, each checked by a second:
   14 confirmed defects fixed. A leak of 100 bytes of internal RAM for each
   sprite set, a full card that destroyed the old quicksave and said it was
   saved, a replay that replaced the player's settings, a name question hidden
   behind the menu, tunes cut off at their end, a card error remembered as "not
   there", loose pictures of a mod asked from the card hundreds of times.
   Music: dbopl is within 0.2 dB and 3.4 cents of the Nuked OPL3 it replaces, in
   all 22 tunes.
   On the badge (18b3c47): ten quicksaves and quickloads with the free memory the
   same to the byte, two levels with random keys, the cutscene, a clean quit.
6. (2026-12-24, v0.1.0) Public repository, tag, release by CI. The CI binary
   (933,200 bytes, 15 pages, crc32 0x42a3e21a) is in AppFS and in
   /sd/apps/com.annejan.pop, with metadata.json and LICENSE. On the badge: intro
   music 13 to 18 dB above the room, level 1 with the right picture. Keys were
   set over JTAG, and JTAG also sent it back to the launcher: the power button
   is not tested in the release build. The human then played this
   version: badge keyboard, USB gamepad, quicksave, quickload and the exit through
   the menu all work.
   Pull request: Nicolai-Electronics/app-repository #357, merged on 2026-12-24.

7. (2027-01-01, v0.1.1) Update without new features: port kit v0.4.2, FatFs's
   sector buffers in PSRAM (SD error 0x106), the launcher's volume at the start,
   the stall detector and crash.txt in the release build. Checked by script.
   `cardtest` in a script fills the internal RAM and then uses the card. A run by
   script has its saved games in /pop/test-save.
   On the badge (087b4e4, test build): all eleven pictures as on the PC; in the first
   screen `malloc(512)` gave 0x30100240, in the SPM, and the card test passed, 3 of 3;
   in the level it says SHOWS NOTHING, because the SPM was taken. Internal RAM 64,747
   bytes free at the least, no 0x106, no crash.txt. The release build, 45 s after
   its start: 43 pictures a second, volume 0, the launcher's that night.


Rule from the human (2026-12-24): an app that has a copy in /sd/apps may be
removed from AppFS. Compare the two first (appfs_verify), and tell its session.

## Lessons for the skill

- Hot-plugged gamepad and SDLPoP: do not send SDL_CONTROLLERDEVICEADDED, or the
  arrow keys die (seg009.c sets is_joyst_mode, keeps is_keyboard_mode). Source:
  components/sdlpop/port/pop_pad.c. Badge: no. Belongs: input.md.
- `tpk_crashlog_progress()` does nothing until `tpk_crashlog_watch()` is called;
  the build does not warn. Source: port/pop_tanmatsu.c. Badge: no. Belongs:
  diagnostics.md.
- tpk_profiler samples every tick: at 1000 Hz it keeps 6 s, not a minute, and
  tools/profile_report.py counts it as 60 s. Source: port-kit cfabc18
  tpk_profiler.c. Badge: no. Belongs: diagnostics.md.
- The whole port layer runs on the host in 32 bits with small stubs of the kit and
  FreeRTOS: scripts of key presses, ASAN, pictures. It found more than reading.
  Badge: no. Belongs: diagnostics.md, "Test on the host first".
- SDLPoP takes its path for saved games from an unset buffer when neither
  `SDLPOP_SAVE_PATH` nor `HOME` is set. Source: SDLPoP seg000.c:2476-2485
  (aa2a17b). Badge: no. Belongs: scaffold/patching.md.
- `chdir()` is an ENOSYS stub in ESP-IDF 6.0.2; map relative paths with macros in
  a force-included header. Source: esp_libc/src/realpath.c:120. Badge: no.
  Belongs: scaffold/patching.md.
- `SDL_image` must keep a palette PNG as an 8-bit surface when the game changes
  the palette; stb_image cannot, its zlib decoder can. Source:
  components/sdlpop/port/sdl2_image.c. Badge: no. Belongs: scaffold.md.
- An engine that checks again and again for a folder that is not there pays 15
  to 20 ms each time on the card: SDLPoP asked 111 times in one quickload, 2.1 s.
  `strace -e trace=file` on the host build lists the calls. Source:
  components/sdlpop/port/pop_files.c, stat_remembered() (df8ca92). Badge: yes.
  Belongs: storage-memory.md, "Read speed".
- With the camera dark, the app can save the panel's own frame buffer after the
  PPA: esp_lcd_dpi_panel_get_frame_buffer(), a cache invalidate, turned upright,
  as a PNG on the card. It shows scale, letterbox, rotation and colours. Source:
  components/sdlpop/port/pop_autorun.c, save_panel() (9359a28). Badge: yes.
  Belongs: tanmatsu skill, unattended.md.
- To test sound with nobody there: record the PC's microphone, render the same
  tune in the host build, and match the two spectrograms at each offset. A clear
  peak proves the tune, the same offset for the first and last third proves the
  speed. Badge: yes. Belongs: tanmatsu skill, unattended.md.
- picolibc's fclose() does not report a write that failed: a save of under 8 KB
  is written inside fclose(), and a full card gives an empty file and success.
  Call fflush() and ferror() first. Source: components/sdlpop/CMakeLists.txt,
  pop_patch(seg000). Badge: no (disassembly and a full disk on the host).
  Belongs: storage-memory.md.
- A release build has no log and no autorun, but JTAG still works: p4jtag.sh with
  `halt`, `read_memory` on the ELF's symbols, `write_memory` on the game's own key
  variable to press a key, `dump_image` of the game's surface for a picture (192
  KB in 6 s), `resume`, `shutdown`; badge_recover ends the run. The local release
  ELF fits the CI binary of the same code. Badge: yes (v0.1.0). Belongs: tanmatsu
  skill, unattended.md; release.md, "Run the release build on the badge".
