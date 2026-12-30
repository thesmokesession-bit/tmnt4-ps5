# Teenage Mutant Ninja Turtles IV: Turtles in Time — PS5

A native PS5 homebrew port of the SNES beat-'em-up. It runs at **3840x2160,
60 fps**. In a scene the playfield itself is widened to fill the picture: the
game's player bounds, enemy movement checks, thrown objects and sprite builder
use the extra columns, and the SNES PPU draws those columns from the game's
own 64-tile-wide tilemaps. It is not a stretched 4:3 picture. Title,
cutscenes and scene cards stay 4:3.

The repository contains no game code, audio or ROM data. The title is a PS5
port of the SNES core plus a front-end; you put your own USA ROM in the title's
`rom/` folder.

<p>
  <img src="ps5/sce_sys/icon0.png" width="220" alt="PS5 home-screen tile">
  <img src="docs/title-art-background.png" width="680" alt="PS5 selection and launch background">
</p>

*The supplied title art as the PS5 home-screen tile and the selection/launch
background. The background is stored as a 3840x2160 BC7 DDS; the icon is a
512x512 PNG.*

![4:3 original, 16:9 with the original SNES pixel shape, 16:9 with square pixels](docs/aspect-comparison.png)

*The three geometry options. Left: original 4:3. Middle: the default
340x224 with the original 7:6 SNES pixel shape. Right: 398x224 square pixels,
selectable with `SquarePixels = 1`. Both 16:9 pictures fill the screen by
default; the right one shows more background but makes the same art about 14%
narrower. `IntegerScale` instead centers the 398x224 picture in whole-pixel
multiples with narrow side bars.
More in [docs/GAME-NOTES.md](docs/GAME-NOTES.md).*

![A 340x224 wide-playfield frame written by the PS5 title](docs/screenshot-wide-340.png)

*Actual 340x224 frame written by the PS5 title during its autotest (scene 1).
The player, enemies and the action use the widened playable area; this is not
extra background with the old 256-pixel game inside it.*

![A 398x224 square-pixel frame](docs/screenshot-wide-398.png)

*The 398x224 square-pixel option (71 extra pixels each side) from the PS5
autotest.*

![Two players in the wide playfield](docs/screenshot-2p-398.png)

*Two players after joining in play (host harness, 398x224). Both players and
the enemies are rendered across the wide playfield.*

![Scene 8 Krang boss with the left extra now visible](docs/boss-krang-wide.png)

*Scene 8/Krang at 340x224 after the v1.3.1 left-extra fix. The 42 left pixels
are the game's own Mode-7 city background instead of the former black strip.*

![The same Krang boss room on the PS5](docs/boss-krang-wide-ps5.png)

*The PS5 at 10.0.0.213 showing the same boss room after loading a host save
state through the START MENU. The left background is present.*

![The wide HUD after the v1.3.6 mask](docs/hud-fix-ps5.png)

*The v1.3.6 HUD on the PS5: the status bar stays at its original 256-pixel
positions and the wide side strips show the stage instead of wrapped HUD copies.*

![The v1.3.2 Video page on the PS5](docs/video-menu-v1.3.2.png)

*The new Video page rows: integer scaling and Restart Title, with the applied
398x224 geometry. Restart Title re-executed the title.*

![Integer-scaled 398x224 wide frame on the PS5](docs/integer-scale-ps5.png)

*The 398x224 square-pixel wide frame with integer scaling after loading the
Krang save state. The image is centered with narrow side bars.*

## Status

- Title ID **PPSA99452**, version **1.3.6**. Source:
  [github.com/thesmokesession-bit/tmnt4-ps5](https://github.com/thesmokesession-bit/tmnt4-ps5).
  Release: [v1.3.6](https://github.com/thesmokesession-bit/tmnt4-ps5/releases/tag/v1.3.6).
  [Release notes](docs/release-notes-v1.3.6.md).
- v1.1.2 is the v1.1.1 game build plus the new PS5 tile and background art;
  the gameplay patches and verification below are unchanged. Its title
  metadata and home-screen art were installed and registered on the PS5 at
  10.0.0.213 (previously v1.0.0), keeping the ROM and settings.
- v1.1.3 fixes a launch-screen overlay introduced by the v1.1.2 art: the PS5
  shell keeps its launch background (`pic1.dds`) over the running game until
  the title calls `sceSystemServiceHideSplashScreen()`. The title now hides it
  once the first frame is presented. v1.1.3 was installed and launched on the
  PS5 at 10.0.0.213; its log reports `launch picture hidden (0x0)` and the title
  continues presenting at 60 fps.
- v1.2.0 removes the scene-end right-strip mask after a host check found real
  tilemap data in the stage-1 end lock (the strips there were black before),
  adds the START MENU and per-player button remapping, maps SNES Start/Select
  to PS5 Options/touchpad, and adds signed auto-updates.
- v1.2.0 was installed and launched on the PS5 at 10.0.0.213; its log reports
  `Select=TOUCHPAD Start=OPTIONS` and version 1.2.0. A temporary v1.1.4 build
  updated itself to the published v1.2.0 release on that console: the
  24,138,145-byte ZIP's Ed25519 signature passed, the title files were
  replaced, and after restarting the log reports v1.2.0 is the latest. The
  ROM's CRC32 and the existing `tmnt.ini` were unchanged.
- Verified on the console through Remote Play: L3+Touchpad opened the START
  MENU, Player 1 Controls listed all 12 defaults, Jump was rebound to L3 and
  saved to `controls.ini`, and RESET TO DEFAULTS restored it. Options (Start)
  moved from the attract screen to turtle select and into the level; scene 1
  then rendered at 340x224 widescreen.
- v1.3.0 adds the full menu pages, save/load, rewind, scene select, DualSense
  effects, CRT/scanline video, and the updater status/manual-check UI. On the
  PS5 at 10.0.0.213, Remote Play exercised P1 and P2 controls pages, L2 binding
  (then reset), save/load slot 1, 10-second L3+R3 rewind, start-scene select,
  CRT/scanline and volume changes, rumble/adaptive-trigger toggles, the manual
  update check, and the What's New page. A temporary v1.2.1 build installed the
  published v1.3.0 over itself through the new updater, then reported
  `version 1.3.0` and `v1.3.0 is the latest` after restart. Switching the menu
  to P2 as opener was unit-tested with two simulated pads; only one physical
  pad was available for the console run.
- v1.3.1 fixes the last left-edge boss-room case. The PPU and game-side wall
  now measure the left extra from the level origin instead of the room-load
  camera. Scene 8/Krang's left 42/71 pixels now show the real Mode-7 city
  background; scene 1's boss bar was captured and the scene is clearable with
  normal inputs at both wide widths. Consecutive scene starts with a zero
  room-load camera are unchanged. v1.3.3 later adds the signed boss branches;
  the remaining boss-script holes are listed below. On 10.0.0.213 it
  auto-updated from v1.3.0 to v1.3.1; a host Krang-boss save state loaded
  through the menu showed the left background on the PS5.
- v1.3.2 adds integer scaling for the 398x224 square-pixel wide picture and a
  Restart Title action on the Video page. The action re-execs the title and
  applies Widescreen/SquarePixels settings without quitting; Cross must be
  pressed twice to confirm. CRT/scanline strength and volume remain live. On
  the PS5, v1.3.1 auto-updated to v1.3.2; the Video page set 398x224 and
  integer scaling, Restart Title re-execed, and loading a Krang save state
  showed the integer-fit 398x224 frame. The settings were restored and the
  console left at home.
- v1.3.3 converts 31 unsigned boss player-X comparisons to signed branches.
  A forced stage-1 Baxter now sets its boss bar and fights while the player is
  in the left extra; scene 1 and scene 8 host clears still pass. The 31 sites
  cover Baxter, Krang body, Tokka, Rahzar, Rocksteady, Bebop and Super
  Shredder. v1.3.4 expands this to 59 audited sites, adding Metalhead, Slash,
  Rat King, Krang/UFO, Rocksteady, Baxter, Super Shredder and bank-2 Shredder
  branches plus two projectile culls. v1.3.5 adds the 55-byte code cave that
  range-gates Shredder's thrown dagger (`02:8893`) to the wide clip. v1.3.6
  masks the top BG3 HUD band in the extra columns, removing the repeated and
  clipped 1UP/2UP status bar; the central HUD is preserved. On the PS5, v1.3.5
  auto-updated to v1.3.6 and a loaded Krang state showed the centered HUD with
  no repeated side copies.
- Tested on the base PS5 on firmware 13.60 (ps5upload helper 13.1.40): the
  final **v1.1.1** build selected a 3840x2160 display mode, paced at
  **60.00 fps**, and reached scene 1 at both **340x224** and **398x224**. A
  QA build with the fight bot extended from 1,400 to 7,000 frames reached
  camera 969 on the PS5 (the old stop was 846), then the scene ended; the
  shipped title keeps the normal 1,400-frame AutoTest. Logs and captures are
  in the release notes / history.
- The v1.1.1 camera-lock fix was first found in the host harness (camera 969
  with the fight bot at both widths). Earlier host work also covered player
  movement into both extra areas, the sprite builder's right overflow, a
  two-player in-game join and both players in the wide frame, and scene index
  9's two-way room. The PS5 AutoTest itself covers player 1 only.
- The in-game AutoTest (`AutoTest = 1` in `tmnt.ini`) drives player 1 through
  the menus into scene 1, writes `autotest_wide.ppm` and `autotest_4x3.ppm`
  and then returns the pad. It is only a development test aid.

## Features

- 3840x2160 at 60 fps, nearest-neighbour, via PS5 Vulkan/RADV and a CPU SNES
  frame.
- Custom PS5 home-screen tile and selection/launch backgrounds from the
  supplied title art (4K BC7 DDS backgrounds).
- PS5 Options = SNES Start and the touchpad = SNES Select by default. The
  START MENU (L3+Touchpad on either pad) has pages for controls, save/load,
  video, audio, gameplay, updates and What's New. It remaps every SNES button
  to face buttons, Options, touchpad, shoulders, sticks, D-pad, L2 or R2;
  bindings are saved in `controls.ini`. Create is reserved by the PS5.
- Save/load states: four slots in `saves/`, written from the menu and preserved
  by updates. Rewind: hold L3+R3 for a ring of one snapshot every four frames
  (about 10 seconds). Start Scene: launch a new game at scene 1–10 from the
  turtle-select screen.
- DualSense: rumble on damage/death, a lightbar in the selected turtle's colour,
  and adaptive L2/R2 resistance (both configurable in Gameplay).
- Video: CRT/soft-CRT and scanline filters with adjustable strength, live
  volume, 4:3/340x224/398x224 geometry, integer scaling for the 398x224
  square-pixel wide mode, and a Restart Title action that applies geometry
  changes without quitting. HDR output is not used; the PS5 tone-maps the SDR
  4K image.
- Signed auto-updates: checks GitHub once per launch, verifies the release ZIP
  with Ed25519, and installs it for the next start. The Updates page shows
  current status, a manual Check for Updates action, download progress and a
  What's New screen. The ROM, `tmnt.ini`, `controls.ini`, saves and logs are
  preserved.
- True wide gameplay in scenes: +42 columns each side by default (340x224), or
  +71 each side with square pixels (398x224). 4:3 is selectable
  (`Widescreen = 0`).
- The wide-playfield patch is applied to your own ROM in memory at load time.
  The game's camera keeps its original on-screen follow point, the player's
  walls and the enemy range extend by the extra width, and the sprite builder
  and on-screen checks use the wider screen. The game's original off-screen
  cull, spawn trigger and knocked-victim clamp are kept, because widening
  those can leave an enemy wave waiting beyond the camera lock (the 1.1.0
  stage-1 pizza-box lock).
- Two players: press Start on a second controller in play, choose a turtle,
  then press Start again. Controllers come from SDL2; the PS5 media remote is
  filtered out.
- SNES audio through SDL2 (48 kHz stereo), volume setting in `tmnt.ini`.
- No game data in the repository or the release; the USA ROM is read from
  `rom/tmnt4.sfc` at launch (`.smc` with a 512-byte header is accepted).

## Known limits

- The left extra columns are limited to columns the game has loaded since the
  scene start. At the very start of a scene the left extra can be black, like
  the edge of a level; it fills once the camera has advanced into the stage.
  The right stream lead is rendered at the scene-end camera lock too (the
  stage-1 end lock was checked at 340x224), instead of being masked. Since
  v1.3.1 the left extra is measured from the level origin rather than the
  room-load camera, so scene 8/Krang's already-loaded left art is shown too;
  the only story scene with a nonzero camera start is scene 8. A room that
  genuinely starts at camera 0 still has no left extra.
- Enemies still spawn at the game's original 288-pixel point; at the widest
  setting that can be a short distance inside the picture at the right edge
  instead of hidden off-screen. Keeping the original spawn/cull behavior is
  deliberate: a wider cull could leave a wave object alive after it drifted
  out of range and lock the camera.
- Boss player-X/own-X checks are signed at the 59 audited branches in v1.3.4.
  A forced stage-1 Baxter now activates and fights from the left extra. v1.3.5
  range-gates Shredder's thrown dagger at `02:8893` through a bank-5 code cave.
  The separate background-Krang controller at `03:EF9A` remains unpatched.
- The HUD is on a 32x32 BG3 tilemap; v1.3.6 keeps its top 32 rows inside the
  original 256 pixels so the status bar no longer repeats in the extra strips.
  Lower BG3 effect rows remain wide.
- Title, cutscenes and scene cards are 4:3 by design.
- The 4K picture is a nearest-neighbour upscale of the 224-line SNES image,
  not redrawn 4K art.
- The SNES core is an interpreter (LakeSnes). The public title contains no
  compiled copy of the game. A native recompiled build is possible for a
  personal copy but cannot be published because it would contain game code.
- The game's own slowdown is left as on the SNES; this port does not overclock
  the CPU.
- The automated console test covers player 1 and scene 1. v1.3.0 adds
  menu/state/scene-select/rewind coverage on the console. In the host harness
  a targeted bot cleared scene 1 at both wide widths (the boss bar was
  captured) and all ten scenes were booted through the scene hook; host 2P
  joins, independent attacks, the stage-9 two-way room and two-pad menu open
  were also checked. v1.3.1 restores the scene-8/Krang left background. The
  full campaign, every boss and 2P on the console are still not automated;
  the boss branches cover the audited sites but not every boss. The throw-bot
  host campaign (built before the v1.3.3 branch set) cleared scenes 1–8 from
  the title and stalled in scene 9; scene 9 clears when started directly. The
  31-site and 59-site branch builds each cleared scenes 1–5 and then stalled
  in scene 6. The campaign is route-sensitive; not a full title-start campaign,
  and not an observed wideplay failure. P2 at turtle select works when 2
  PLAYERS is chosen on the title menu. On the console, owner access did not
  give Player 2 a free user; a Play Together One-Time Guest Quick Play seated
  P2 and P2 joined in-game with the 2P HUD active. The guest's L3+Touchpad
  chord did not open the menu, so the console P2 menu opener is unverified
  (the host two-pad test passes). Quick Play created temporary Guest1/Guest2
  profiles; their deletion is pending until the console's loader is restored.
  See [docs/VALIDATION-host.md](docs/VALIDATION-host.md).
- Create is a PS5 system button and is not available for remapping.
- HDR output is not implemented; 4K is a nearest-neighbour upscale of the SDR
  SNES picture. Integer scaling is available for the 398x224 square-pixel wide
  mode in v1.3.2.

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

## Controls and START MENU

Defaults (per player; Player 2 starts on the game's normal Start press):

| SNES function | PS5 default |
|---|---|
| Move | D-pad or left stick |
| Jump (B) | Cross |
| Attack (Y) | Square |
| Special (A) | Circle |
| X | Triangle |
| L / R | L1 / R1 |
| Select | Touchpad |
| Start | Options (the three-line button) |

Press **L3 + Touchpad** on either controller to open the port's START MENU.
It pauses the game and shows a 16:9 menu. The pages are:

- **Save / Load** — slot 1–4, save/load, and the rewind/loaded-art notes.
- **Player 1 / Player 2 Controls** — every SNES button and its PS5 binding.
  L2 and R2 can be bound; Create is reserved by the PS5. Cross starts a rebind;
  press the new button, or Options+Touchpad to cancel. Circle goes back;
  RESET TO DEFAULTS restores that player.
- **Video** — widescreen and square-pixel geometry (next launch), integer
  scaling for square-pixel wide scenes, CRT filter (off/scanlines/soft CRT),
  scanline strength, and Restart Title (Cross twice) to apply geometry now.
- **Audio** — live volume.
- **Gameplay** — rumble, the rewind buffer, adaptive triggers, and start scene
  (off/1–10, applied at turtle select for a new game).
- **Updates** — auto-update on/off, Check for Updates, live status, and
  What's New.

SNES Start/Select remain available to the game: Options is Start and the
touchpad is Select. The menu's own Cross/Circle/D-pad navigation is fixed, so
remapping gameplay buttons cannot trap you in the menu. The left stick always
moves as an extra input. Hold **L3+R3** in play to rewind (about 10 seconds).

![The START MENU](docs/start-menu.png)

*The START MENU (398x224 UI). Open it with L3+Touchpad on either pad.*

![Player 1 controls in the START MENU](docs/start-menu-controls.png)

*The controls page lists all 12 SNES buttons and their current PS5 bindings,
including L2/R2.*

![The Updates page](docs/start-menu-updates.png)

*The Updates page shows the live signed-update status, Check for Updates and
What's New.*

![What's New](docs/start-menu-whatsnew.png)

*What's New is scrollable. The notes ship in `whatsnew.txt`.*

## Auto-updates

The title checks the public GitHub repository
[thesmokesession-bit/tmnt4-ps5](https://github.com/thesmokesession-bit/tmnt4-ps5)
once at startup (in a background thread) and installs a newer release for the
next launch. It accepts only a release with the expected ZIP name and a
matching `.zip.ed25519` signature; the update key's public half is
[docs/tmnt-update-key.pub](docs/tmnt-update-key.pub). The downloaded ZIP is
verified before unpacking. `rom/`, `tmnt.ini`, `controls.ini`, `saves/` and
logs are preserved; `eboot.bin` is replaced last.

Set `AutoUpdate = 0` in `tmnt.ini` to turn the automatic check off. The
Updates page can still run a manual Check for Updates. A manual check is done
in the background; the status line reports checking, download progress,
verification/install, “updated — restart to play”, or an error. What's New
shows the notes shipped in the title. The updater tries to refresh the PS5's
home-screen `/user/appmeta` copy when a release changes the art; if the title's
sandbox refuses that write, the loader must register the title again. Version
1.2.0 was the first release with the updater; install it once by hand, then
later signed releases update automatically.

## Settings

`tmnt.ini` next to `eboot.bin`:

| Key | Meaning |
|---|---|
| `Widescreen` | 1 = true wide gameplay in scenes; 0 = original 4:3 with no patches |
| `SquarePixels` | 0 = 340x224 with original SNES pixel shape; 1 = 398x224 square pixels |
| `IntegerScale` | 1 = integer-fit wide presentation (set SquarePixels = 1; live) |
| `Volume` | 0–100 |
| `AutoUpdate` | 1 = check for a signed update at startup; 0 = off |
| `CrtFilter` | 0 = off, 1 = scanlines, 2 = soft CRT + scanlines |
| `ScanlineStrength` | 0–100 |
| `Rumble` | 1 = vibration on damage/death |
| `Rewind` | 1 = L3+R3 rewind buffer on |
| `AdaptiveTriggers` | 1 = adaptive L2/R2 resistance on |
| `StartScene` | 0 = off, 1–10 = start a new game at that scene |
| `AutoTest` | 1 = development input sequence; leave 0 |

Changing `Widescreen` or `SquarePixels` requires restarting the title so the
ROM is patched for the chosen N. The menu writes these keys to `tmnt.ini`.

## Host test harnesses

The development-only tests in `tools/host/` run the same USA ROM on the
portable core. They include the targeted campaign bot, the 2P join/attack
test, and a two-pad menu test. Build with `tools/host/build.sh`; see
[tools/host/README.md](tools/host/README.md) and
[docs/VALIDATION-host.md](docs/VALIDATION-host.md).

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

## Signing a release

The auto-updater accepts only a release ZIP signed by the TMNT update key.
The public half is [docs/tmnt-update-key.pub](docs/tmnt-update-key.pub); the
private half is kept outside the repository (owner's machine) and must be
backed up. Losing it means the next build must be installed by hand once with
a new key.

```sh
TMNT_UPDATE_KEY=/path/to/tmnt-update.key bash scripts/make-release.sh
```

This writes the title ZIP, its `.sha256` and its `.zip.ed25519` signature.
Upload all three, plus the release notes, to the GitHub release. The updater
needs the `.zip` and `.zip.ed25519` assets to see an update. An unsigned ZIP
is deliberately ignored by installed clients.

The engine in `src/snes/` is portable C (LakeSnes). `src/tmnt.c` has the game
state/widescreen decisions, `src/wideplay.c` the load-time wide-playfield
patches and `src/main_ps5.c` the PS5 front-end (SDL audio/controllers + Vulkan
presenter). `ps5/` is the console platform layer, adapted from the Super Mario
World PS5 port.

## Credits

- **T-Man** — [TMNT4pcport](https://github.com/tman-comps/TMNT4pcport). The
  widescreen behaviour and the RAM facts used here come from that port and
  from watching the game. No code from it is included: his repository has no
  licence. Thanks, T-Man.
- **Yoshifanatic** — [TMNT IV Turtles in Time SNES Disassembly](https://github.com/Yoshifanatic1/TMNT-IV---Turtles-In-Time-SNES-Disassembly).
- The wide-playfield patch set in `src/wideplay.c` was developed from a static
  65816 analysis supplied for this port.
- **angelo_wf and contributors** — [LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT).
- The PS5 platform layer and signed updater are adapted from the author's
  [Super Mario World PS5 port](https://github.com/thesmokesession-bit/smw-ps5),
  which in turn credits jsrf-ps5 and the Crimson Skies PS5 recompilation.
  Full notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

No ROM or game data is included. *Turtles in Time* and its characters are the
property of their respective rights holders. This is an unofficial fan port.
