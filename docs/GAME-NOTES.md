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
| `$1AA2` | player 1 health; the autotest keeps it at 0x10 |
| `$091A` + n*`$70` | object health |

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
- `src/tmnt.c` watches the main layer's horizontal scroll (the camera) and
  keeps a trusted world interval: at a scene start or a camera jump it trusts
  `[camera, camera + 256 + 88]`, growing as the camera moves, never wider than
  512 pixels. Columns outside that interval are drawn black, like the edge of
  a level.
- Sprite pixels that fall into the extra columns are collected separately so
  the wider picture also shows sprites at its sides. The extra area is drawn
  without the hardware's 32-sprite/34-sliver limits.
- Title, cutscenes and scene cards stay 4:3. The wide mode is only enabled in
  scenes.
- Gameplay, camera, population and spawn logic are untouched: the game simply
  shows more of the level it has already loaded. In particular, the player's
  actor and all enemies still live in the game's original 256-pixel screen
  coordinate space, which the game clamps to about 24..232. The extra columns
  are therefore background-only in v1.0.0; extending the gameplay to them
  means widening the game's own bounds and camera-follow logic.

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
