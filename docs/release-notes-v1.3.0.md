# Turtles in Time PS5 — v1.3.0

v1.3.0 grows the START MENU into a complete settings and QA surface, adds
save states, rewind and scene select, brings in DualSense features, CRT video
options and clearer update handling, and verifies the new path on the PS5.

## Screens

![START MENU](start-menu.png)

*The START MENU on the PS5.*

![Player 1 controls](start-menu-controls.png)

*The Player 1 controls page, including face-button glyphs.*

![Updates page](start-menu-updates.png)

*The Updates page with the released version status.*

![What's New](start-menu-whatsnew.png)

*The scrollable What's New page.*

## START MENU

- The menu is still opened with **L3+Touchpad**, but now either connected pad
  can open it. The pad that opened it drives the menu.
- New pages: **Save / Load**, **Video**, **Audio**, **Gameplay**, **Updates**
  and **What's New**, alongside both players' **Controls** pages.
- L2 and R2 can be used as bindings. The controls page shows small PS5-style
  glyphs beside Cross/Circle/Square/Triangle/Options/Touchpad. **Create** is a
  system button and is not exposed to games by SDL, so it is not remappable.
- The title's options (`Widescreen`, `SquarePixels`, `Volume`, `AutoUpdate`)
  can be edited from the menu and are written back to `tmnt.ini`. Settings are
  still also editable by hand.
- Cross activates/cycles, Left/Right adjusts values, Circle goes back, D-pad
  moves, and Options+Touchpad cancels a rebind. Bindings still go to
  `controls.ini`.

## Save states, rewind and start scene

- Four save-state slots under `/app0/saves/` (`state1.sav` … `state4.sav`).
  States save the whole SNES game, including the current scene. They are
  preserved by updates.
- Holding **L3+R3** in play rewinds through a ring of 150 snapshots, one every
  four frames (about 10 seconds). The title stops feeding game input while the
  ring is stepping, redraws each restored state, and resumes normal recording
  when the chord is released. Loading a save or a scene clears the old ring.
- **START SCENE** (Gameplay page) writes the chosen scene at the turtle-select
  screen for a new game: 0 is off, 1–10 are the game's scenes. It was verified
  on the console by selecting scene 3 and seeing the "SEWER SURFIN'" card.
- Save/load and start-scene actions log to `tmnt.log`.

## DualSense

- Rumble follows health and life loss; the Gameplay toggle also gives a short
  preview buzz when switched on.
- The lightbar uses the selected turtle's colour during play, neutral blue in
  the menu, and is driven through SDL's PS5 joystick LED call for both pads.
- Adaptive L2/R2 resistance is set through the native PS5 trigger-effect API.
  The title tries the current login user's controllers; the console log reports
  one native handle and `resistance on ... 0 errors` at this test.
- Rumble/lightbar physical feel cannot be observed through Remote Play; the
  API calls and return codes were checked instead.

## Video and audio

- `CrtFilter`: off, scanlines, or soft CRT (horizontal softening) plus
  scanlines. `ScanlineStrength` is 0–100. The filter is applied to the SNES
  picture before the 4K nearest-neighbour upscale; the menu itself is not
  filtered.
- Volume is live on the Audio page. Scanlines, CRT, audio and the menu were
  verified on the console.
- Widescreen and square-pixel geometry still need the ROM to be patched at
  launch, so those two settings are marked "next launch".
- HDR output is not implemented; the PS5 tone-maps the SDR 4K picture.

## Auto-updates and What's New

- The updater now exposes a status line: checking, up to date, downloading with
  percentage, installing, ready-to-restart, or an error.
- The Updates page has **Auto-UPDATES**, **Check for Updates** and **What's New**.
  A manual check works with `AutoUpdate = 0`. The updater thread is guarded
  against overlapping checks.
- `whatsnew.txt` ships in the title and is shown, scrollable, on the What's New
  page. The release ZIP includes it.
- After a successful install the updater makes a best-effort copy of
  `icon0.png`, `pic0.dds` and `pic1.dds` into `/user/appmeta/PPSA99452`. The
  title sandbox normally blocks that path; the log says whether it succeeded.
  If it fails, re-register the title with the loader.
- Still no HDR/colour calibration feature and no integer-scaling presenter.

## Verification

- On the PS5 at 10.0.0.213 through Remote Play, v1.3.0:
  - L3+Touchpad opened the menu and showed the expanded main page.
  - Saved and loaded slot 1 (`controls.ini`, `tmnt.ini` and a save file were
    left in place); the log reported `state 1 saved` / `state 1 loaded`.
  - Held L3+R3 and the log reported `rewind: stepped back (149 buffered
    frames)`; before/after frames showed the roll-back.
  - Selected Start Scene 3 at turtle select; the game showed "SEWER SURFIN'".
  - Enabled scanlines and verified the effect; restored CRT to off.
  - Changed volume 80 → 75 → 80 and read the persisted value back.
  - Bound Player 1 L to L2 (and restored defaults); the controls page showed
    L2 after the fix.
  - Toggled adaptive triggers off/on; logs showed `off` and `resistance on`
    with zero errors.
  - Toggled rumble off/on; logs showed `rumble: off` and
    `rumble: enabled (preview)`.
  - Opened both player controls pages; P2's page showed the same 12 defaults.
  - The Updates page showed the latest release status; a manual check ran
    again and logged the result. What's New displayed the notes file.
  - The prior v1.2.0 update already proved the signed ZIP install path.
  - A temporary v1.2.1 build (same v1.3.0 code, version lowered) was installed
    and used to test the new updater against the published v1.3.0 release. The
    Updates page showed 23% → 81% → "Installing v1.3.0...", then
    "v1.3.0 installed - restart to play". The log shows the 24,151,826-byte ZIP
    downloaded, SHA-256 verified, the signature accepted, title files replaced,
    and `appmeta` copy attempted (0 copied, 3 failed; the loader must
    re-register). After restart the log reports `version 1.3.0` and
    `v1.3.0 is the latest (this build is 1.3.0)`.
- Host tests: a two-pad test verified that P2 can open the menu (active pad 1)
  and that the latch does not immediately reopen while held. The existing
  host test covers the two-player join and both players in the wide frame.
- Host follow-up (harnesses in `tools/host/`, results in
  `docs/VALIDATION-host-v1.3.0.md`): a targeted bot cleared scene 1 at both
  340x224 and 398x224 with normal inputs, and the boss bar `$1BC8` was captured
  (first `0x5C` at frame 9,511 at 398x224). All ten scenes were booted through
  the scene hook and ran in wide mode; scenes 8 cleared and scene 10 reached
  the ending transition. Host 2P joins, independent P1/P2 attacks and two-pad
  menu open were also verified.
- Not done: a full-campaign console run, all bosses defeated, and P2 opening
  the menu on a physical second controller (only one controller/profile was
  available). The scene-8 boss still clips its left extra because its scene
  starts at camera 512 and the game never loaded that side; boss scripts and
  unloaded-left boss-room art are still untouched.

## Upgrading

Unzip the release and replace the title files in `PPSA99452`, keeping your
`rom/tmnt4.sfc`, `tmnt.ini`, `controls.ini` and `saves/`. The v1.3.0 ZIP is
signed by the key whose public half is `docs/tmnt-update-key.pub`.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.0.zip`
- SHA-256: `2c0224372315da878db784bc8ddc951edbdc624671eebfd1c922b5e8f44c8bc6`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.0.zip.ed25519`
