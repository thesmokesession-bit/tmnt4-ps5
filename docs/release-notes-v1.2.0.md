# Turtles in Time PS5 — v1.2.0

This release fixes the black right edge at the stage-1 end/boss lock, maps the
PS5 Options button and touchpad to SNES Start and Select, adds a START MENU for
viewing and remapping controls, and adds signed automatic updates.

## Boss-room low edge

The old port masked the right extra strip whenever the game's scene-end camera
lock (`$1824` bit `$40`) was on. That is the lock at the first level's boss
area, so at 340x224 the last 42 pixels turned black while the rest of the
picture stayed wide.

A host capture of the stage-1 end lock showed the difference: with the mask,
the right 42 columns had zero non-black pixels; with the mask removed, 5,391 of
9,408 pixels were real tilemap pixels. v1.2.0 removes that mask. The game's
boss scripts, its off-screen cull and spawn triggers are unchanged. The left
extra is still limited to columns loaded since the scene start, and title,
cutscenes and scene cards still use the 4:3 geometry.

## Options / touchpad and the START MENU

- SNES **Start** is PS5 **Options** (the three-line button) by default. SNES
  **Select** is the **touchpad**. The old build tested
  `SDL_CONTROLLER_BUTTON_TOUCHPAD` with `#ifdef`, but it is an enum, so the
  touchpad mapping was compiled out. It is now used directly.
- The title's START MENU opens with **L3+Touchpad**. It pauses the game and
  draws its own 398x224 16:9 picture. It lists both players' SNES controls and
  their current bindings, and lets every SNES button be remapped. Cross
  changes a binding; press the new button, or Options+Touchpad to cancel.
  Circle goes back; RESET TO DEFAULTS restores that player's defaults.
- Bindings are saved immediately to `controls.ini` next to `eboot.bin` and
  loaded at launch. `controls.ini` is preserved by updates.
- Defaults: Jump (B)=Cross, Attack (Y)=Square, Special (A)=Circle, X=Triangle,
  L/R=L1/R1, movement=D-pad or left stick, Select=Touchpad, Start=Options.

## Signed automatic updates

- Once per launch, in a background thread, the title asks the public GitHub
  repository `thesmokesession-bit/tmnt4-ps5` for its latest release. If the
  tag is newer, it downloads `TMNTIV-TurtlesInTime-PS5-<version>.zip` and its
  `.zip.ed25519` signature.
- The updater checks the Ed25519 signature over the ZIP's SHA-256 before
  unpacking, verifies the ZIP contains the expected title, and installs the
  new title files for the next launch. `eboot.bin` is replaced last.
- Updates preserve `rom/`, `tmnt.ini`, `controls.ini`, `saves/`, logs and the
  RADV shader cache. The PS5's `/user/appmeta` home-screen copy cannot be
  written from inside a title, so a release that changes the tile/background
  still needs a loader re-registration.
- `AutoUpdate = 0` in `tmnt.ini` disables the check. The check needs
  `cacert.pem` (included) and an internet connection.
- Version 1.2.0 is the first release with the updater. Install it by hand once;
  later signed releases update themselves. The update key's public half is
  `docs/tmnt-update-key.pub`.

## Verification

- The menu was rendered at 398x224 from the title's own drawing code on the
  host, and its open/navigation/rebind/save/load paths were exercised in the
  host test.
- The START MENU was verified on the PS5 itself through Remote Play:
  L3+Touchpad opened it, Player 1 Controls showed the 12 defaults, Jump was
  rebound to L3 and written to `controls.ini`, then RESET TO DEFAULTS restored
  it. Options (Start) moved from the attract screen to turtle select and into
  the level; scene 1 rendered at 340x224 widescreen. The console log lists
  `P1 ... Select=TOUCHPAD Start=OPTIONS ...` and version 1.2.0.
- The signed auto-update was tested end to end on the PS5 at 10.0.0.213 with a
  temporary v1.1.4 build. It found the published v1.2.0 release, downloaded
  the 24,138,145-byte ZIP, passed signature verification, replaced the title
  files (eboot last), and showed the PS5 notification. After restart, the log
  reported "v1.2.0 is the latest (this build is 1.2.0)". The ROM (CRC32
  5940BD99) and the existing `tmnt.ini` were unchanged.
- The v1.2.0 ZIP SHA-256 is
  `756b8be1755d66b43f7b17b2787950f7a0bbc565ef44ceb30ffde59bd965df9b`.
  It is signed by the key whose public half is `docs/tmnt-update-key.pub`.

## Upgrading

Unzip the release and replace the title files in `PPSA99452`, keeping your
`rom/tmnt4.sfc`, `tmnt.ini`, and `controls.ini`. From v1.2.0 onward, signed
releases can update themselves. No ROM is included.

Title ID `PPSA99452`; version 1.2.0; contentVersion `01.020.000`.
