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

A physical second controller was not available. The host P2 tests above are
not a console 2P result.

The console 2P attempt used Play Together and the user's explicit approvals:

- With owner access alone, Player 2 stayed at the "Who's using this controller?"
  picker. The engine log says the old guest-profile list is no longer used and
  Player 2 has **no free user** (the host's profile is in use); assigning the
  host profile returned `409 host_user`.
- The user then approved a temporary local profile. The PS5 "Add User" screen
  was reached from the guest picker and its **One-Time Guest Quick Play** option
  was selected. Player 2 became a seated controller (the title logged
  `controller 2: 'Booloondanga'` and `"state":"playing"`), P2 Start joined
  in-game, and the 2P HUD (`2UP MIKE` with live counts) was active. The guest
  controller's L3+Touchpad chord did not open START MENU; the host two-pad test
  passes, so this is not yet a console P2 menu-opener result.
- Quick Play created temporary `Guest1` and `Guest2` profiles. Deleting them
  returned `user_signed_in`; the room and guest were closed, owner access was
  cleared, and the virtual/remote pads were released. A cleanup reboot removed
  the temporary guest profiles and left only Booloondanga. The payload loader
  was down after the reboot; after the user restarted the loader, the console
  was reachable again, the title remained installed at v1.3.5, and the console
  was left at home on v1.3.6 after the HUD update.

## Not achieved

- Starting at the title and clearing all ten scenes in one automated run. The
  throw-bot campaign now clears scenes 1–8 and stalls in scene 9 under that
  route; scene 9 clears when started directly.
- Runtime verification of the signed boss branches: only the Baxter sites have
  a live negative-X A/B; the 59-site set includes many static-audited
  candidates. Shredder's thrown-dagger gate at `02:8893` is handled by the
  55-byte v1.3.5 cave (CPU-tested); the background Krang controller at
  `03:EF9A` still needs separate low-byte logic.
- Beating every boss without the campaign aids.
- P2 START MENU opening on the console (the host two-pad test passes; the
  Play Together one-time guest did not deliver/trigger L3+Touchpad). Console
  P2 in-game join itself worked through the one-time guest.
- Guest1/Guest2 profile deletion was resolved by the cleanup reboot; only
  Booloondanga remains, and the loader was restarted by the user.

## Boss player-X branches (v1.3.3, expanded to 59 sites in v1.3.4)

The wide camera/enemy patches already bias many player reads, but boss scripts
compare the player's X or their own X with unsigned branches. At negative X
(left extra) a boss therefore saw a huge off-screen value. The signed branch
rewrites (`BCC`→`BMI`, `BCS`→`BPL`) are a no-op for nonnegative X, including
the right extra. v1.3.3 had 31 bank-5 sites; v1.3.4 adds 28 more (Metalhead,
Slash, Rat King, Krang/UFO, Rocksteady, Baxter, Super Shredder, bank-2
Shredder and two projectile culls) for 59.

- Forced stage-1 Baxter at 340x224: the baseline never set the boss bar in
  40,000 frames; with the seven-site Baxter set `$1BC8=0x5B` first appeared at
  frame 15,570, and Baxter kept moving while P1 reached X=-18.
- Scene 1 target-bot clear at 398x224 with the 59-site set: clear at 16,925,
  boss bar first seen at 9,486. Scene 8/Krang: first boss bar at 8,028, clip
  `-42..298`, `$1BC8=0x98`. All 59 old branch bytes matched before patching.
- The 31-site grouping had `05:D6C9`, `05:D7C9`, `05:DC47` under Rahzar; the
  round-3 audit identifies them as Rat King. They are now labeled correctly.
- Rocksteady's midpoint `05:E702` is signed-safe as written and is not patched;
  the earlier `05:E1FF` requires `05:E212`, and both are now included.
- v1.3.5 adds the 55-byte bank-5 gate for Shredder's thrown dagger at
  `02:8893`. CPU tests cover 100 cases across both widths and low/high cameras;
  the scene-8/Krang smoke remains at frame 8,028 with `$1BC8=0x98`. A complete
  Shredder fight with the dagger was not replayed.

## Title-start campaign (one run, no scene hook)

The original bot had no grab/throw policy. It cleared scenes 1–3 and stalled in
the scene-4 Technodrome Shredder room; a 4:3 control stalled there too. T-Man's
own build notes report the same coverage stop.

The round-2 `tmnt_test_throwbot` implements the actual mechanic: throwable Foot
soldiers are `$0160..$018C`, become grabbable at state `$4E`, and an Attack/Y
grab sets player state `$28`; the throw auto-plays. Hitting at `$4C/$4D` resets
the stun, so the bot stops attacking and waits for `$4E`. The title-start run
`--want 71 --title --frames 250000 --weak --god --keep-p1 --immortal
--stop-ending` then cleared:

| Scene | clear frame |
|---|---:|
| 1 | 12,833 |
| 2 | 20,211 |
| 3 | 28,064 |
| 4 (Shredder) | 41,982 |
| 5 | 51,774 |
| 6 | 59,569 |
| 7 | 66,779 |
| 8 | 75,258 |

Scene 9 started at 75,258 and remained stuck at camera `$17A4=0x0770` with one
object type `$0070`, state 5, HP 1 at X=229; `$1BC8` stayed 0. Starting scene 9
directly with the weak bot cleared it at 11,747 and the final stage ended at
13,899, then returned to the title. Starting scene 9 directly without weak
reached the scene-end camera `$0F80` and boss bar `$74` at 19,363 but did not
clear within 20,000 frames. This is a campaign-route/state blocker, not a
generic wideplay failure; the full title-start campaign is 8/10 scenes clear.
The 8/10 result above used the throwbot built before the v1.3.3 boss branch
set. A rerun with the 31-site branch set stalled earlier, in scene 6 at camera
`$0239` with one type-`$0068` enemy, until 84,000 frames. A rerun with the
59-site branch set also cleared scenes 1–5 and stalled in scene 6, at camera
`$023F` with no active objects. The campaign is route-sensitive and the branch
set can change boss behaviour at negative X; the 8/10 result is therefore
reported as a pre-branch result, not as a final-binary campaign claim. The
public `tmnt_test_fullcamp` harness remains the no-throw version; the
throw-policy harness is `tmnt_test_throwbot`.

All runs kept `wideExtra=71` while in play, with no crash and no wide=0 sample.
The "god" aid refills P1 only; the earlier generic P1/P2 refill was found to
wake the inactive P2 block, so it is not used for the campaign claim.

## P2 at turtle select

The select-screen join works when the title's **2 PLAYERS** option is chosen:
P1 moves Down to 2 PLAYERS, Start, then at turtle select `$56=1` and `$E0=1`;
P2 starts with lives 2 and HP 16, has an independent turtle cursor (P2 Right
changed turtle 1 to 2), and both remain active when P1 confirms the scene. The
earlier failed sequence used the default 1 PLAYER option, where P2 Start at
select does nothing. In-game P2 Start joining works independently.

## Video menu (v1.3.2)

`tmnt_test_video_menu` drives the Video page with a stub controller. It starts
from defaults, navigates to Video, turns Square Pixels and Integer Scaling on,
and confirms that Restart Title calls the host only on the second Cross. The
run printed:

```text
square=1 integer=1 restart_first=0 restart_second=1
```

The presenter's integer-fit mode (aspect 3) is a centered whole-pixel fit; the
PS5 result is recorded in the v1.3.2 release notes.
