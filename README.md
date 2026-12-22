# Teenage Mutant Ninja Turtles IV: Turtles in Time — PS5

A native PS5 homebrew port of the SNES beat-'em-up. It runs at **3840x2160,
60 fps** and uses **true 16:9** while a scene is played: the extra columns are
real background from the game's own 64-tile-wide tilemaps, not a stretched
4:3 picture. Title, cutscenes and scene cards stay 4:3.

The repository contains no game code, graphics, audio or ROM. The title is a
PS5 port of the SNES core plus a front-end; you put your own USA ROM in the
title's `rom/` folder.

![4:3 original, 16:9 with the original SNES pixel shape, 16:9 with square pixels](docs/aspect-comparison.png)

*Left: original 4:3. Middle: the default, 340x224 with the original 7:6 SNES
pixel shape. Right: 398x224 square pixels, selectable with `SquarePixels = 1`.
Both 16:9 pictures fill the screen; the right one shows more background but
makes the same art about 14% narrower. More in [docs/GAME-NOTES.md](docs/GAME-NOTES.md).*

![A widescreen frame written by the PS5 build](docs/screenshot-wide-340.png)

*Actual 340x224 frame written by the PS5 title during its autotest (scene 1,
camera at pixel 272).*

## Status

- Title ID **PPSA99452**, version **1.0.0**. Source:
  [github.com/thesmokesession-bit/tmnt4-ps5](https://github.com/thesmokesession-bit/tmnt4-ps5).
  Release: [v1.0.0](https://github.com/thesmokesession-bit/tmnt4-ps5/releases/tag/v1.0.0).
  [Release notes](docs/release-notes-v1.0.0.md).
- Tested on a PS5 on firmware 13.60 (ps5upload helper 13.1.40): the title
  selected a 3840x2160 display mode, paced at **60.00 fps**, and reached a
  widescreen scene with a 340x224 frame and the camera at 272. The log and
  frame are in this repository's history / release notes.
- The in-game auto test (`AutoTest = 1` in `tmnt.ini`) drives player 1 through
  the menus into scene 1, writes `autotest_wide.ppm` and `autotest_4x3.ppm`
  and then returns the pad. It is only a development test aid.

## Features

- 3840x2160 at 60 fps, nearest-neighbour, via PS5 Vulkan/RADV and a CPU SNES
  frame.
- True 16:9 in scenes: +42 columns each side by default (340x224), or +71 each
  side with square pixels (398x224). 4:3 is selectable (`Widescreen = 0`).
- Two players: the second controller joins with Start. Controllers come from
  SDL2; the PS5 media remote is filtered out.
- SNES audio through SDL2 (48 kHz stereo), volume setting in `tmnt.ini`.
- No game data in the repository or the release; the USA ROM is read from
  `rom/tmnt4.sfc` at launch (`.smc` with a 512-byte header is accepted).

## Known limits

- **v1.0.0 is a background-only wide mode.** The SNES PPU draws real extra
  level columns, but the game's own logic still uses its original 256-pixel
  playfield: the player, enemies, camera follow and thrown-object culling are
  unchanged. Characters cannot move or fight in the extra columns and a
  thrown enemy is cut off at the original screen edge. Widening the game's
  screen bounds, camera follow and off-screen checks is the next milestone.
- The extra columns are limited to data the game has streamed. Left of a
  scene's start, at the edge of a level, and in some boss rooms the extra
  columns are black, like the edge of a level.
- Title, cutscenes and scene cards are 4:3 by design.
- The 4K picture is a nearest-neighbour upscale of the 224-line SNES image,
  not redrawn 4K art.
- The SNES core is an interpreter (LakeSnes). The public title contains no
  compiled copy of the game. A native recompiled build is possible for a
  personal copy but cannot be published because it would contain game code.
- The game's own slowdown is left as on the SNES; this port does not overclock
  the CPU.

## Installation

1. Build or download the release ZIP, which contains the `PPSA99452` folder.
2. Put your USA ROM at `PPSA99452/rom/tmnt4.sfc`.
   The ROM must be unheadered, 1,048,576 bytes, CRC32 `5940BD99`.
3. Copy the whole folder to `/data/homebrew/PPSA99452` on the PS5 (ps5upload,
   FTP, or your loader's installer).
4. Register/refresh the title if your loader needs it, then start
   "Teenage Mutant Ninja Turtles IV: Turtles in Time".
5. Logs are in `/data/homebrew/PPSA99452/tmnt.log`.

Homebrew prerequisites are the same as other PS5 folder titles (for example
kstuff and ShadowMountPlus). No game file is ever shipped.

## Settings

`tmnt.ini` next to `eboot.bin`:

| Key | Meaning |
|---|---|
| `Widescreen` | 1 = true 16:9 in scenes; 0 = original 4:3 |
| `SquarePixels` | 0 = 340x224 with original SNES pixel shape; 1 = 398x224 square pixels |
| `Volume` | 0–100 |
| `AutoTest` | 1 = development input sequence; leave 0 |

## Build from source

The PS5 toolchain is provided by the `rush2-ps5-build` Docker image (PS5_Vulkan
/ RADV, ps5-payload-sdk, PacBrew SDL2, ps5-native-tool). The recipe is in
`docker/`; the first build is about 45–75 minutes and 5–6 GB.

```sh
docker build --build-arg JOBS=3 -t rush2-ps5-build docker/
docker run --rm -v "$PWD:$PWD" -w "$PWD" rush2-ps5-build bash ps5/build-tmnt.sh
```

Output is `dist/PPSA99452/`. The build needs no ROM; no game code is generated
or compiled. To test on a console, add your ROM under `dist/PPSA99452/rom/`
and deploy the folder with ps5upload/FTP, then register the folder title.

The engine in `src/snes/` is portable C (LakeSnes). `src/tmnt.c` has the game
state/widescreen logic and `src/main_ps5.c` is the PS5 front-end
(SDL audio/controllers + Vulkan presenter). `ps5/` is the console platform
layer, adapted from the Super Mario World PS5 port.

## Credits

- **T-Man** — [TMNT4pcport](https://github.com/tman-comps/TMNT4pcport). The
  widescreen behaviour and the RAM facts used here come from that port and
  from watching the game. No code from it is included: his repository has no
  licence. Thanks, T-Man.
- **Yoshifanatic** — [TMNT IV Turtles in Time SNES Disassembly](https://github.com/Yoshifanatic1/TMNT-IV---Turtles-In-Time-SNES-Disassembly).
- **angelo_wf and contributors** — [LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT).
- The PS5 platform layer is adapted from the author's
  [Super Mario World PS5 port](https://github.com/thesmokesession-bit/smw-ps5),
  which in turn credits jsrf-ps5 and the Crimson Skies PS5 recompilation.
  Full notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

No ROM or game data is included. *Turtles in Time* and its characters are the
property of their respective rights holders. This is an unofficial fan port.
