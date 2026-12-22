# Turtles in Time PS5 1.0.0

First public release of the PlayStation 5 port of *Teenage Mutant Ninja Turtles IV:
Turtles in Time* (SNES, USA).

> **Note:** v1.0.0 widens the *picture* only. The game's own 256-pixel playfield
> still holds the player, enemies and thrown-object logic, so characters and
> thrown enemies do not use the extra background columns. Extending the gameplay
> to the full width is the next milestone.

## What you get

- Native PS5 homebrew title **PPSA99452**, 3840x2160 at 60 fps.
- **True 16:9** in gameplay: extra background columns from the game's own
  64-tile-wide tilemaps, not a stretched 4:3 picture. Title, cutscenes and scene
  cards stay 4:3.
- Two aspect options in `tmnt.ini`:
  - `SquarePixels = 0` (default): 340x224, the original 7:6 SNES pixel shape.
  - `SquarePixels = 1`: 398x224, square pixels, more background (art about 14%
    narrower than on a 4:3 TV).
- Two players (second controller joins with Start), SDL2 audio and controllers.
- No game code or game data in the release. Put your own USA ROM in
  `PPSA99452/rom/tmnt4.sfc` and copy the folder to
  `/data/homebrew/PPSA99452`.
- `tmnt.log` in the title folder records the ROM, display mode, controller and
  frame pacing.

## Verified

- USA ROM, headerless 1,048,576 bytes, CRC32 `5940BD99`, SHA-1
  `4F8FC0F45023E0339E501054B253C33F479A001A`.
- PS5 firmware 13.60: 3840x2160 display mode, 60.00 fps presentation, true
  16:9 scene reached (scene 1, 340x224, camera at 272) and the actual frame
  saved by the title.
- Title/cutscenes render 4:3.

## Known limits

- Extra columns are limited to level data the game has streamed; some edges
  (scene starts, level ends, some boss rooms) are black. Gameplay, camera and
  enemies are unchanged.
- The SNES core is an interpreter; the title contains no compiled game code.
- No in-game settings menu yet: edit `tmnt.ini` (Widescreen, SquarePixels,
  Volume) and relaunch.
- The game's own slowdown is left as on the SNES.
- Full-campaign widescreen validation beyond scene 1 is still to do.

## Credits

T-Man's TMNT4pcport for showing how the widescreen works and for the RAM facts;
Yoshifanatic's disassembly; LakeSnes (MIT); the Super Mario World PS5 platform
layer; jsrf-ps5 and Crimson Skies PS5 recompilation. No code from T-Man's
unlicensed repository is included.

No ROM, graphics or audio are included. *Turtles in Time* is Konami's.
