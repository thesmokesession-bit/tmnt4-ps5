# Game notes: Turtles in Time (USA)

These are the observations the PS5 port relies on. The RAM addresses and the
widescreen behaviour were mapped by T-Man's PC port and by watching the game;
see the credit in the README. No game code or data is in this repository.

## ROM

USA, LoROM, headerless 1,048,576 bytes, CRC32 `5940BD99`,
SHA-1 `4F8FC0F45023E0339E501054B253C33F479A001A`. A 512-byte copier header is
accepted and removed by the title.

## RAM used by the port

| Address | Meaning |
|---|---|
| `$0032` | main mode; 6 while the game part runs (turtle select, cutscenes, scenes) |
| `$0068` | transition; 0 while a scene is played, 1 between scenes |
| `$0072` | turtle-select step; 5 = waiting for the choice |
| `$003A` | 16-bit frame counter |
| `$0082` | scene 0-9, 10 = Splinter's lair |
| `$17A4` | camera X (16-bit) used by the wide patch |
| `$1846` | camera X at the start of the scene; bounds the loaded left extra |
| `$1824` | scene scroll flags; bit `$40` = camera locked at the scene end |
| `$184C` / `$184E` | wide patch's biased copies of P1 / P2 X (X + N) |
| `$1AA2` | player 1 health; the autotest keeps it at 0x10 |
| `$091A` + n*`$70` | object health |
| `$0408` / `$0478` | P1 / P2 object screen X |
| `$08D0`-`$0C50` | enemy slots (stride `$70`); +`$08` X, +`$16` state, +`$30` bit 15 off-screen |

A scene is treated as being played when mode is 6, transition is 0 and the two
have been true for 8 frames. The 8 frames keep the camera/VRAM change at the
start of a scene from widening the picture before the scene is ready.

## Widescreen

- The game keeps its playfield in **64-tile-wide** tilemaps (512 pixels wide)
  and streams new columns in ahead of the screen. The main layer has been
  observed to be loaded at least **88 pixels** beyond the right edge while
  scrolling.
- The PPU in `src/snes/ppu.c` draws the usual 256 columns and can also draw
  up to `PPU_WIDE_MAX` (96) columns on each side from the same tilemaps. This
  is extra game picture, not a stretch.
- Title, cutscenes and scene cards stay 4:3. The wide mode is only enabled in
  scenes.
- **The playfield is widened too.** `src/wideplay.c` applies a byte patch set
  to the user's ROM image in memory before the SNES core loads it. The game's
  own 256-pixel limits are extended by N pixels each side; no game code is in
  this repository. The patch set is specific to the supported USA ROM and is
  built for N=42 (340x224) and N=71 (398x224).
  - The game's player X is copied as X+N into `$184C`/`$184E`; the camera
    reads those biased copies, so its follow point stays where it was on
    screen. The player's right walls move out by N; its left wall is dynamic
    (24 minus the columns loaded since `$1846`). The `$1000` signed-box camera
    is widened too.
  - The sprite builder accepts piece X from `-(N+16)` to `255+N` and sets X9
    for both the negative and the over-255 side. The on-screen tests and the
    enemy edge/turn/range checks use the wider window. The shared off-screen
    cull and its inline copies, the spawn trigger and the knocked-victim park
    clamp are left at the game's original values: widening them can leave a
    wave object alive beyond the camera lock, and the game then waits forever
    (v1.1.0 hit this in stage 1 by the pizza box). With the original cull the
    64-pixel margin is already outside the 340x224 picture; at 398x224 a
    thrown enemy can vanish at the last few pixels of the right edge.
  - Scene index 9's two-way room has its own biased player reads and widened
    thresholds.
  - Since v1.3.1 the left extra is limited to `clamp(camera, 0, N)`; the game
    side now starts from the level origin rather than the room-load camera
    `$1846`, and the wall NOPs at 5:F8A3–F8A8 let the player into the strip.
    Only scene 8 has a nonzero room-load camera in the story path; its Krang
    room shows the correct left art. The right extra is not specially masked at
    the scene-end camera lock (`$1824` bit `$40`); the stage-1 end lock was
    checked and contains real tilemap data in its right strip. Since v1.3.4,
    59 audited boss player-X/own-X branches are signed (BCC→BMI / BCS→BPL).
    Since v1.3.5, Shredder's thrown dagger at 02:8893 is range-gated by a
    55-byte bank-5 cave; the background Krang controller still needs separate
    low-byte logic.
- The HUD's 32x32 BG3 tilemap would wrap every 256 pixels and repeat in the
  extra strips. Since v1.3.6 its top 32 rows are masked outside 0..255; lower
  BG3 effect rows remain wide.

## Aspect options

SNES pixels are not square. The original 256x224 picture was shown on a 4:3
screen, so each pixel is 7:6 wide. At the same height, 16:9 needs
`224 * 16/9` pixels; divided by that pixel shape this is about 341 pixels, so
the port uses **340x224** (42 extra each side) as its default and presents it
on the 16:9 screen with the original 7:6 pixel shape (their sprites keep the
original proportions).

The other option is to treat SNES pixels as square. A 16:9 picture is then
about 398 pixels wide, so the port uses **398x224** (71 extra each side). That
shows 58 more pixels of background across the screen, but the same art is
about 14% narrower relative to its height than a 4:3 TV showed it. Set
`SquarePixels = 1` in `tmnt.ini` to choose it.


## Port front-end additions (v1.3.0)

- **START MENU** is a separate 398x224 frame. Any pad opens it with
  L3+Touchpad; the opener drives the menu. Pages: Save/Load, P1/P2 Controls,
  Video, Audio, Gameplay, Updates and What's New.
- **Bindings:** `controls.ini`, one line per player/SNES button. Face buttons,
  Options, touchpad, L1/R1, L3/R3, D-pad and L2/R2 are allowed. Create is
  system-reserved. The capture code uses negative binding values for L2/R2;
  only `-1` means cancel.
- **Options:** `tmnt.ini` holds Widescreen, SquarePixels, Volume, AutoUpdate,
  CrtFilter, ScanlineStrength, Rumble, Rewind, AdaptiveTriggers, StartScene
  and AutoTest. Widescreen/SquarePixels are read when the ROM is patched, so
  those two are next-launch.
- **Save states:** raw LakeSnes state (264,938 bytes at this ROM/core), one
  file per slot in `/app0/saves/state1.sav`…`state4.sav`. Loading calls
  `tmnt_wide_state_loaded` and clears the rewind ring.
- **Rewind:** 150 snapshots, one every 4 frames (about 10 seconds / 38 MiB).
  Held on L3+R3; while held, a step loads the previous snapshot and runs one
  no-input frame to redraw. No recording happens while the chord is held.
- **Start Scene:** at mode 6/select 5/transition, writes RAM `$82` to scene-1.
  This is the same turtle-select hook T-Man's port uses.
- **Updater UX:** status/progress is stored behind a mutex in
  `ps5_update.c`; the menu polls it. A successful install tries to copy the
  new icon/background DDS files into `/user/appmeta/PPSA99452`; the title
  sandbox normally refuses that, so the loader may need a re-register.
- **Still game-side open:** the background Krang controller's low-byte gate; a
  full-campaign console run is not automated. The left-edge fix is in v1.3.1,
  the 59 signed boss branches are in v1.3.4 and the dagger gate is in v1.3.5.
