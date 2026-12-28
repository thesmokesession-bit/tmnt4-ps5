# Turtles in Time PS5 — v1.3.1

v1.3.1 fixes the remaining black left edge in the high-camera boss rooms and
records the host validation work added after v1.3.0.

## Left extra in boss rooms

The port used to limit the left extra to `camera - scene-start camera`
(`$17A4 - $1846`). That is correct at a room whose camera starts at 0, but not
for scene 8's Krang room, whose scene start is camera `0x200` while its boss
frame is `0x1FE`. The game's tilemap ring already contains the correct city
art on that side; the history mask was hiding it.

- The PPU now limits the left extra to `clamp($17A4, 0, N)` — the level
  origin instead of the room-load camera.
- The game-side left-wall code at bank 5 `$F8A3`–`$F8A8` no longer subtracts
  `$1846` in either code cave. The player can enter the widened strip; the
  tested left wall is `24 - N` (`-18` at 340x224, `-47` at 398x224).
- Every story scene except scene 8 starts with `$1846=0`, where the old and
  new calculations are identical. A scene-start sweep of all ten scenes showed
  no crashes or changes where the camera start was zero.

Evidence:

- Scene 8/Krang at N=42: the boss-bar frame is 8,028 (PPU mode 7,
  `$1BC8=0x98`), and the left clip is now `-42..298` (was `0..298`). The left
  42 pixels show the correct Mode-7 city background. Captured frame:
  `docs/boss-krang-wide.png`.
- Forced stage-1 boss start (initial camera `0x860`): mask-only stops P1 at
  X=25; mask+wall lets P1 reach X=-16 at N=42 and X=-46 at N=71. The hovering
  Baxter at that forced start is still beyond the wall; this is not a fix for
  boss-script AI.
- Scene 8's Krang fight still reaches the same boss-bar frame and HP with the
  fix. The host campaign bot still clears scene 1 normally at 340 and 398.

**Limit:** boss scripts still contain unsigned player-X comparisons that the
wide patch does not bias. A boss that hovers outside the widened left wall can
remain unreachable. A full ten-scene campaign from the title is not yet one
automated run; see `docs/VALIDATION-host.md` for the scene sweep and 2P tests.

## Also in this housekeeping release

- `tools/host/` now ships the targeted campaign bot, the 2P join/attack test
  and the two-pad menu test. They need only a C compiler and the reader's USA
  ROM.
- `docs/VALIDATION-host.md` records the 10-scene sweep, the pure-input scene-1
  clear at both wide widths, boss-bar captures, and host 2P results.

## Verification

- Host: the scene-8 Krang frame and the forced stage-1 wall tests described
  above; all ten scene starts booted without faults. No changes to scene
  starts with `$1846=0`.
- Host title-start campaign: scenes 1–3 were cleared in sequence; the run
  stalled in scene 4's Technodrome Shredder throw fight (`$1BC8` stayed 0) where
  the bot lacks a grab/throw policy. A 4:3 control reaches the same room and also
  stalls; T-Man's port notes the same coverage stop. Scenes 5–10 were not
  reached in one title-start run.
- Host P2 at turtle select works after choosing 2 PLAYERS on the title menu;
  P2 has an independent cursor and stays active. In-game P2 Start join works
  separately.
- PS5: v1.3.0 auto-updated to v1.3.1 through the signed updater (24,152,158-byte
  ZIP, signature passed; appmeta copy 0/3, loader re-register needed). After a
  restart the log reports `version 1.3.1` and `v1.3.1 is the latest`. A host
  save state at the scene-8 Krang boss was loaded through slot 1 on the PS5 and
  the frame showed the widened left background; capture:
  `docs/boss-krang-wide-ps5.png`. The test state was removed, the title
  re-registered, and the console left at the home screen.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.1.zip`
- SHA-256: `cb7e80340c0bedaf99dfc75cdfb5df26ba09f4591249795aff8692fb56d29047`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.1.zip.ed25519`
