# Sky-runtime observations

Measures and findings, as recorded.

## FFmpeg player pacing (2026-12-11)

Sky `414e77b2` (before the starving hold, the screen refresh period and the render each refresh)
against `0aeff04e`. Laptop RTX A1000, d3d11va, full screen on a 59.95 Hz display, 26 s runs that
alternate the two builds. The steady 21 s are read (`test/pacing`).

| Media | Before | After |
|---|---|---|
| 1080p60 H.264: frames, holds | 60.00/s, each frame 1 refresh (one run: a 0 and a 2) | 60.00/s, each frame 1 refresh |
| 1080p60: arrival sd, CPU | 0.15 ms, 5.6 s | 0.15 ms, 5.6 to 6.0 s |
| 4K60 HEVC: frames, holds | 60/s, but one run of 4 played at 30/s throughout (each frame 2 refreshes) | 60/s, each frame 1 refresh (one run: a 0 and a 2), 4 runs |
| 4K60: CPU | 11.9 to 13.9 s | 12.7 to 14.6 s, the same once the order is swapped (heat) |
| 23.976 fps film: holds | 1, 2, 3, 4 and 5 refreshes, 55 to 69% off the 3:2 cadence | 2 and 3 (under 1% at 4), 28 to 33% of 3:2 pairs broken |
| 23.976 fps: arrival sd | 13 to 14 ms | 8.6 ms (an exact 3:2 is 8.3 ms) |
| 23.976 fps: swaps, CPU | 25/s, 3.6 s | 62.8/s, 4.1 to 4.3 s |

- **30/s lock in:** the period measured from the swaps could settle on two refreshes when the
  first swaps came every other refresh; frames then timed on it kept the swaps there. The screen
  refresh period removes it.
- **The remaining 3:2 breaks:** at 23.976 fps on 59.95 Hz every other frame is due about halfway
  between two refreshes, so a little jitter of the swap time flips which refresh it rounds to.
- **Swaps** are the window's `frameSwapped`, when Present returns: 62.8/s against a 59.95 Hz
  panel. The holds are counted on them, not on the panel.

## Animations over a slow video (2026-12-14)

The MotionBox expand (F3) was slow while a film played. `sky-animate.sky` animates the player
height over 300 ms each second; the GUI frames of each animation are counted (Qt 6.10.1 and
6.12.1, 1080p window).

| Build | 23.976 fps playing | Paused, or 1080p60 |
|---|---|---|
| `414e77b2` | 18 frames | 18 |
| `0aeff04e` and master, Qt 6.10.1 or 6.12.1 | 9 to 11 frames | 18 |
| master, the update posted to the GUI thread | 18 frames | not run |

- **Cause:** frames slower than the refresh make `onSwapped` request a render each refresh. Asked
  from the render thread it renders without a sync and blocks in Present, so each animation step
  waited one more refresh: about 30 fps. Neither the YUV shader nor Qt 6.12 or FFmpeg 9 played a
  part.
- **The posted update keeps the pacing:** 23.976 fps full screen, Qt 6.12.1, 2 runs each: 62.8
  swaps/s, holds 2 and 3 only (the render thread request had a few 4s), 27 to 33% of 3:2 pairs
  broken, arrival sd 8.35 ms, CPU within noise.

## Git bash without the login (2027-01-01)

On Windows a script took about 0.9 s to start, and 0.2 s once the login is skipped (`bash -c`
instead of `bash -lc`, same laptop). The login reads `/etc/profile`, which starts about 25
processes, and a process is slow to start with Git bash.

- **What the scripts lose:** the login sets the PATH, which Sky does itself from `setPathBash`.
  It also sets `LANG`, `TMPDIR`, `MSYSTEM` and `SSH_ASKPASS`, and reads `~/.bash_profile`: a
  script that needs one of them sets it itself.
- **Only our Git bash:** `loginEnabled` stays true by default in Sky and on macOS and Linux,
  where the login gives bash the PATH of the user.

## Pacing test

- `instrument.py` adds a timing log to a copy of `WDeclarativePlayer.cpp`: `SK_PACE_LOG=<file>`
  writes each swap and each frame the item takes. It's never committed.
- Each build goes in its own copy of the build folder, its exe copied to `bin/sky-<name>.exe`.
- `run.ps1 <exe> <file in media> <name> [qt]` plays full screen and prints the CPU time;
  `analyze.py <fps> <logs>` prints the frames, the holds, the breaks and the arrival spacing.
- `run-animate.ps1 <exe> <file in media> <name> [qt] [pause]` prints each animation's wall time
  and GUI frames, and the video frames taken.
- With Qt 6.12, a script imports `QtQuick` itself: without it `Timer`, `NumberAnimation` and
  `Connections` aren't types (Qt 6.10 resolved them). `bin` needs the MinGW runtime and FFmpeg
  DLLs of the build.
- `test/pacing/media` holds the files: `1080p60.mp4` and `2160p60.mp4` from the ffmpeg
  `testsrc2` and `sine` sources, `1080p24.mp4` 40 s of a film.
- A script picks the UI it runs in from its first line (`// sky-player 3.1.3-0`), and
  `core.path` is the skz bin folder, not `bin`, so the media is passed as a full path.
