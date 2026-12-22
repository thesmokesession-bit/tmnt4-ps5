# Turtles in Time PS5 — v1.1.1

Fixes the camera lock in stage 1 by the pizza box.

## The bug

v1.1.0 widened three gameplay safety checks along with the rest of the
wide-playfield patch: the shared off-screen cull, the enemy spawn trigger and
the knocked-victim park clamp. A wave object could then be left alive outside
the camera lock. The game waited forever for it, so the camera stopped and
the stage could not continue. The place where it showed up was the stage-1
pizza-box stop (host camera 846).

## The fix

Those three checks are left at the values the game ships with. The rest of
the wide-playfield patch is unchanged: player bounds and camera bias, the
sprite builder's right overflow, the on-screen tests, the enemy edge/turn/range
checks, the scene-9 two-way room and the PPU clipping.

The original 64-pixel cull margin is already outside the 340x224 picture, so
thrown enemies still leave the visible picture naturally at that width. At
398x224 a thrown enemy can disappear at the last few pixels of the right edge.
Enemies also still appear at the game's original 288-pixel spawn point, which
at 398x224 can be a short way inside the right edge instead of off-screen.
Both are deliberate trade-offs to keep enemy waves and camera progression
sound.

The left extra columns are still limited to what the game has loaded since
the scene start. They can be black at the start of a scene or in a locked boss
room; the left side fills in as the camera advances into the stage. That is
the level's edge, not a renderer fault.

## Verification

- Host harness, 340x224 and 398x224: short 1P runs still reach scene 1. With
  the long stage-1 fight bot, the 340x224 run gets past the old stop and
  reaches camera 969; the 398x224 run also passes it.
- Base PS5, firmware 13.60 (ps5upload 13.1.40), shipped v1.1.1 binary:
  AutoTest at 3840x2160, 59.94 Hz output, 60 fps game pacing, reached scene 1 at
  both 340x224 and 398x224 (camera 272), and wrote the wide and 4:3 frames.
- Base PS5 QA run, 340x224: a temporary build with the AutoTest fight bot
  extended to 7,000 frames passed camera 846 and reached camera 969, then the
  scene ended. That extension is not in the release binary.
- Existing host checks from v1.1.0 still apply to the unchanged parts: player
  movement into both extra areas, the right-overflow sprite path, a two-player
  in-game join, and scene index 9's two-way room.

## Known limits

- Left extra strip at the start of a scene can be black until the camera has
  advanced and those columns have been loaded.
- Enemy spawn pop-in at the original 288-pixel point, as described above.
- Boss scripts are untouched; some bosses may not reach a player in the extra
  strip.
- The HUD/effects layer is a 32x32 tilemap and can repeat in the extra strips.
- Title, cutscenes and scene cards remain 4:3.

## Upgrading

Unzip the release and replace the `PPSA99452` folder (keeping your
`rom/tmnt4.sfc`). The game data in the title is fan-made port code only; the
USA ROM is still required and is not included.

ROM verification: USA, unheadered 1,048,576 bytes, CRC32 `5940BD99`.

Thanks to T-Man for the original port and notes, and to everyone who helped
test the wide playfield.
