# Turtles in Time PS5 — v1.1.3

Fixes the launch-screen overlay introduced by the v1.1.2 title art.

## The bug

v1.1.2 added `sce_sys/pic1.dds`, the PS5 launch/loading background. The console
shows that image over the application until the title calls
`sceSystemServiceHideSplashScreen()`. v1.1.2 did not call it, so on launch the
new background stayed on top of the running game: the game was audible and
presenting frames, but the picture was hidden behind the launch image.

## The fix

`src/main_ps5.c` now calls `sceSystemServiceHideSplashScreen()` once, after the
first successful Vulkan present. It logs the return value as
`launch picture hidden (0x...)`. This is the standard splash-dismiss call used by
the PS5 native title template; the title art (tile, selected-app background and
launch background) is unchanged from v1.1.2.

## Verification

- v1.1.3 built with the call linked. The new binary SHA-256 is
  `8a495918001a7b5599d49e3c29e2a80d0d7dd189c76a26a15cb78de76b74c11c`.
- Installed and launched on the PS5 at 10.0.0.213. The log reports
  `launch picture hidden (0x0)` after the first presented frame, then continues
  presenting the title screen at 60 fps. The title is left running at the title
  screen.
- v1.0.0's original defect (background wide but sprites cut off at 256 pixels)
  remains fixed by the v1.1.1 code; the ROM and `tmnt.ini` were not changed.
- The home-screen tile and both background DDS files remain registered for the
  title.

## Upgrading

Replace the title files in your `PPSA99452` folder, keeping your
`rom/tmnt4.sfc` and `tmnt.ini`, and refresh/register the folder title. Anyone
who installed v1.1.2 should update to v1.1.3. No ROM is included.

Title ID `PPSA99452`; version 1.1.3; contentVersion `01.013.000`.
