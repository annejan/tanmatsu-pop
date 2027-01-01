# Changes

## 0.1.1 (2027-01-01)

- Reading or writing the SD card could fail when the badge's fast memory was
  full, in 0.1.0 too. The buffers for it are now in the large memory.
- The game starts at the volume that you set in the launcher, for the speaker
  or for headphones. 0.1.0 always started at the loudest, so the game can be a
  lot softer than it was. The volume keys change it while you play; the next start
  takes the launcher's again.
- When the game stands still for 30 seconds, the badge goes back to the launcher
  by itself. In the released 0.1.0 a setting switched this off.
- After a crash or a standstill there is a report in `/pop/crash.txt`, at the next
  start of the game.

Saved games, settings and the files on the card stay as they are. Checked on the
badge by script, not by hand.

## 0.1.0 (2026-12-24)

- The first version.
