# Prince of Persia for Tanmatsu

[Prince of Persia](https://en.wikipedia.org/wiki/Prince_of_Persia_(1989_video_game))
(1989) on the [Tanmatsu](https://nicolaielectronics.nl/tanmatsu/), with the
[SDLPoP](https://github.com/NagyD/SDLPoP) engine.

In the Tanmatsu app repository as `com.annejan.pop`: install it from the badge's
app store.

The app has no game data. You need your own copy of the DOS game.

Version 0.1.1; [CHANGELOG.md](CHANGELOG.md) has what is new. It was checked on a
Tanmatsu by script, not by hand. 0.1.0 was played by hand, with the data of version 1.4,
with the badge's keyboard and with a USB game controller, with quicksave,
quickload and the way out through the menu. In runs with scripted key presses
all 14 levels start and run at the game's own 12 pictures a second. Not tested
yet: a whole game from start to end, versions 1.0 to 1.3, and a USB keyboard.

## Install the game data

Copy all `.DAT` files of the DOS version (1.0 to 1.4) to the folder
`/pop/data` on the SD card:

```
/pop/data/DIGISND1.DAT   /pop/data/GUARD.DAT      /pop/data/PRINCE.DAT
/pop/data/DIGISND2.DAT   /pop/data/GUARD1.DAT     /pop/data/PV.DAT
/pop/data/DIGISND3.DAT   /pop/data/GUARD2.DAT     /pop/data/SHADOW.DAT
/pop/data/FAT.DAT        /pop/data/KID.DAT        /pop/data/SKEL.DAT
/pop/data/IBM_SND1.DAT   /pop/data/LEVELS.DAT     /pop/data/TITLE.DAT
/pop/data/IBM_SND2.DAT   /pop/data/MIDISND1.DAT   /pop/data/VDUNGEON.DAT
                         /pop/data/MIDISND2.DAT   /pop/data/VIZIER.DAT
                                                  /pop/data/VPALACE.DAT
```

Saved games, the hall of fame, the settings and replays go to `/pop`. After a
crash the next start writes a report to `/pop/crash.txt`.

## Controls

| Key | What |
|---|---|
| Arrows | run, jump, climb, crouch; Up also parries |
| Shift | walk with care, hold on to a ledge, pick up, strike |
| Fn + Left, Fn + Right | jump to the left or right |
| Space | the time that is left |
| Esc | pause and menu |
| Backspace | menu: settings, saved games |
| F6 | quicksave |
| Fn + F3 (F9) | quickload |
| Ctrl + G | save the game, from level 3 |
| Ctrl + L | load the game, in the title screens |
| Ctrl + A | restart the level |
| Fn + F6 (F12) | screenshot to `/pop/screenshots` |
| Ctrl + Tab | start or stop the recording of a replay (`/pop/replays`) |
| Tab | in the title screens: play the replays; during a replay: the next one |
| Volume keys | volume; the game starts at the launcher's |
| Power button | leave the game |

A USB game controller on the USB-A port works too, and a USB keyboard should. On a
controller: X or a trigger for Shift, Y for up, A for down, Start for the menu.

The picture is 4:3, as on a DOS monitor. Settings > Visuals has square pixels
and two smooth ways to enlarge the picture.

## Build

```
git clone --recursive https://github.com/annejan/tanmatsu-pop
make build DEVICE=tanmatsu      # with a log on the card, /pop/log.txt
make build DEVICE=tanmatsu RELEASE=1
make badgelink                  # once
make install DEVICE=tanmatsu    # over BadgeLink
```

It needs ESP-IDF 6.0.2; put its path in `.IDF_PATH`.

`tools/host/build.sh` builds the same code for a PC and plays a script of key
presses, with the compiler's memory checks on.

SDLPoP and SDL are unchanged submodules. `components/sdlpop/CMakeLists.txt`
has the few changes to SDLPoP, made on copies in the build folder.
`components/sdlpop/port` is the Tanmatsu's side.

## Licence

GPL-3.0-or-later as a whole; see [LICENSE](LICENSE) for the parts. Prince of
Persia is a trademark of Ubisoft Entertainment, who have nothing to do with
this port.
