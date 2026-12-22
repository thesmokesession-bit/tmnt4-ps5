# Turtles in Time PS5 1.1.0

The PlayStation 5 port of *Teenage Mutant Ninja Turtles IV: Turtles in Time*
(SNES, USA) now widens the **playfield**, not just the picture. The player,
enemies, spawns, culling, thrown objects and the sprite builder use the extra
columns. Title, cutscenes and scene cards stay 4:3.

## What changed

- At load time the title applies a wide-playfield patch set to the user's own
  ROM image in memory (no game code is shipped):
  - the player's right walls move out by the extra width and the left wall is
    limited to the columns loaded since the scene start;
  - the camera reads biased copies of both players' X, so its on-screen follow
    point is preserved;
  - scene index 9's two-way room has its own thresholds and player reads;
  - the sprite builder now keeps X from `-(N+16)` to `255+N` and sets X9 for
    both side overflows, so sprites are no longer cut off at the old edge;
  - the shared off-screen cull and its inline copies, the spawn trigger, the
    knocked-victim park clamp, on-screen tests and enemy edge/turn/range checks
    use the wider window.
- The PPU masks left extra columns using the game's scene-start camera
  (`$1846`) and masks the right strip while the scene-end camera lock is on.
- New wide screenshots: 340x224, 398x224 and a two-player frame.

## Verification

- The C patch implementation produces byte-identical ROM images to the
  validated patch list for both widths (N=42 and N=71).
- Host harness, both widths: the game boots to scene 1, the player can enter
  the loaded left extra (`X = -18` at 340x224, `X = -46` at 398x224), a player
  at `X = 265` at 398x224 is drawn in the right extra, a second player can
  join in play and both are drawn wide, and scene index 9's two-way camera
  runs.
- Base PS5, firmware 13.60: AutoTest reached scene 1 at 60.00 fps and wrote
  `autotest_wide.ppm`:
  - 340x224 (N=42), camera 231;
  - 398x224 (N=71), camera 201.
- Not automated on the console: the full campaign, every boss room and
  two-player mode. The wide patch is applied to the game content you already
  own, so the rest of the game still runs its original code.

## Known limits

- Extra strips can be black at the very start of a scene and in locked boss
  rooms. The right strip is masked while the scene-end camera lock is active.
- Boss scripts are untouched; some bosses may not reach a player standing in
  the extra strip.
- The HUD/effects layer is a 32x32 tilemap that wraps every 256 pixels, so it
  can repeat in the extra strips.
- Title, cutscenes and scene cards are 4:3.
- The 4K picture is a nearest-neighbour upscale of the 224-line SNES image.
- The SNES core is an interpreter. No game code is included in the repository
  or the release.

## Upgrading from 1.0.0

Replace the `PPSA99452` title folder (keep your `rom/`). `Widescreen = 1` in
`tmnt.ini` now enables true wide gameplay; `Widescreen = 0` gives the original
4:3 with no wide patches. Changing `SquarePixels` or `Widescreen` still needs
a title restart. There is no save state format to convert (saves are the
game's own SNES saves).

## Credits

Thanks to T-Man (TMNT4pcport), Yoshifanatic's disassembly, LakeSnes, the Super
Mario World PS5 platform layer and the PS5 homebrew tools. The wide-playfield
patch set was developed from a static 65816 analysis supplied for this port.
No game data is included; please use your own legally obtained ROM.
