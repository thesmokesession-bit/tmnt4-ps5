# Host validation — v1.3.0

These tests run the USA ROM on the portable SNES core, not on the PS5. The
console tests are in the v1.3.0 release notes. Host tests need no game data in
the repository; supply your own ROM.

The harnesses are in `tools/host/`:

```sh
tools/host/build.sh
```

## Scene 1, clean input

`tmnt_test_campaign --want 71 --scene 1 --frames 30000` (or `--want 42`)
writes `$82` at turtle select and then uses only game inputs. The bot targets
the nearest active object slot, aligns vertically, attacks and walks right.

- At 398x224 (`want=71`) it cleared scene 1 at play frame 14,382; scene 2
  started at 15,336. The boss bar (`$1BC8`) first became nonzero at frame 9,511
  (`0x5C`) and fell `5C → 4D → 35 → 25 → 11 → 01` before the clear.
- At 340x224 (`want=42`) it also cleared scene 1; the boss bar appeared at
  frame 8,259 and the clear was at frame 14,125.
- The 4:3 control (`want=0`) had the boss bar at frame 10,855 but P1 died at
  the boss with bar `0x2A`; this is a bot route/follow-up, not a wide-mode
  claim.
- Earlier random-bot runs (the old `tmnt_test_bossbar` inputs) ran 41,181
  frames and never set `$1BC8`; the boss bar evidence did not exist because the
  random bot could not finish stage 1.

At the scene-1 boss state the logged values were `$17A4=0x860`,
`$1846=0x0000` and `$1824` bit `$40` set (the scene-end camera lock). Since the
scene-start camera is 0, the left extra has the full 71 columns available, and
the right side is no longer masked. This is the first-level boss room Roly
reported: it is now wide, and the targeted bot can reach and beat it.

## Scene sweep

Ten runs, one per scene, with `--god --keep-p1` and 12,000 frames each:

| Scene | `$82` | boss bar first | max boss HP | cleared |
|---|---:|---:|---:|---|
| 1 | 0 | 9511 | `0x5C` | no (clean run clears at 14,382) |
| 2 | 1 | 10736 | `0x7C` | no |
| 3 | 2 | 6252 | `0x5C` | no |
| 4 | 3 | 8427 | `0x5C` | no |
| 5 | 4 | 11563 | `0x9C` | no |
| 6 | 5 | none | — | no (4:3 also did not clear) |
| 7 | 6 | 9249 | `0xA8` | no |
| 8 | 7 | 6400 | `0x9D` | yes at 9094; scene 9 started at 10698 |
| 9 | 8 | none | — | no |
| 10 | 9 | none | — | play ended 7352; `$82` became 10 at 8000 |

All ten scenes ran with `wideExtra=71` while in play; there were 148 in-play
samples with wide=71 and none with wide=0. Sprites with the OAM X9 (extra-area)
bit were present in every scene. No harness crash occurred.

**Boss-room left edge (fixed in v1.3.1).** Scene 8's boss state logged
`$1846=0x0200` and `$17A4=0x01FE`: the boss room is Mode 7 and the old
`camera - sceneStart` limit was negative, so it clipped the left extra. The
tilemap data was already present. v1.3.1 measures the left extra from the
level origin and NOPs the game-side subtraction; the scene-8 Krang frame now
has clip `-42..298` at 340x224 with the real city background (captured frame:
`docs/boss-krang-wide.png`). The forced stage-1 boss start likewise shows the
left strip; the left wall becomes `24-N` (P1 reached -16 at 340 and -46 at
398). A ten-scene start sweep found no regressions; scene 8 is the only story
start with a nonzero `$1846`.

The full 10-scene campaign was not run from the title. Scene 8 was cleared when
started with the scene hook; scene 10 reached Splinter's lair/ending (`$82=10`)
after being started directly. Those are coverage aid results, not a full
campaign. Scene 6 stalled in both the wide and 4:3 control runs (wide camera
575, 4:3 camera 1159) and needs separate investigation.

## Two-player

`tmnt_test_2p_full --want 71 --scene 1` joins P2 in play (P2 Start → turtle
select → confirm) and checks independent controls:

- Both players holding RIGHT moved from X 128/80 to X 278/263, both beyond 255,
  with `wideExtra=71`.
- P1-only Y left P2's attack state at 0; P2-only Y left P1's attack state at 0.
- Both attacking cleared the sampled enemy's health.
- `tmnt_test_2pjoin` also joined P2 in play and moved P2 to X 277.
- P2 joining at the turtle-select screen before play did not activate P2; the
  in-game P2 Start route is the working one.

The two-pad menu opener test passes with simulated controllers: P2 opens the
menu (`active_pad=1`), held buttons do not re-open it, and P1 opens it at 0.

A physical second controller was not available. A PS5 Play Together test guest
joined as player 2 but stayed at the console's "Who's using this controller?"
profile picker: the console has one signed-in profile, and seating a guest on
the host profile needs owner access, which was not enabled. That test was
cleaned up without enabling owner access.

## Not achieved

- Starting at the title and clearing all ten scenes in one automated run.
- Boss-script player-X comparisons: several bosses use unsigned thresholds
  that are not biased by the wide patch; a forced alternate stage-1 boss that
  hovers at X=-52/-71 is still beyond the widened wall. Boss scripts are
  untouched.
- Beating every boss; the scene 2 boss was reached but not defeated.
- Preloading the left columns of a boss room that the game never loaded
  (scene 8).
- P2 gameplay on a physical console.
