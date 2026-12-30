# Turtles in Time PS5 — v1.3.6

v1.3.6 removes the repeated, clipped HUD copies at the left and right of the
wide playfield.

## Cause

The game's status HUD is on background layer 3 (BG3), installed as a 32x32
tilemap. A 32x32 tilemap is exactly 256 pixels wide, so it wraps every 256
pixels when the port asks the PPU to render the extra 42 or 71 columns on each
side. The game draws the HUD for the original 256-pixel screen, so the extra
columns contained wrapped fragments of it. Those fragments look like repeated
"1UP/2UP" labels cut off at the edges.

## Fix

In the PPU's wide path, BG3's top HUD band (source rows 1–32) is now disabled
outside the original 0..255 pixel columns. The central HUD remains exactly as
the game draws it, the game's background fills the extra strips, and BG3 rows
below the HUD band still render wide for effects. The mask applies only while
wide rendering is active; 4:3 frames are unchanged.

The host 340x224 Krang-boss capture after the fix is
`docs/hud-fix-340.png`; the HUD is centered and the side strips contain the
city and stage beams instead of wrapped labels.

## Verification

- Host scene 8/Krang at 340x224 with the 59 boss branches, dagger gate and HUD
  mask: boss bar still first at frame 8,028, clip `-42..298`, `$1BC8=0x98`.
- The HUD mask removes the side copies while preserving the central 1UP/2UP
  status bar. The title, cutscenes, 4:3 scenes and BG3 rows below the top
  32-pixel band are not masked.
- PS5 verification: to be filled in by the release run.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.6.zip`
- SHA-256: `48d72a9985b413e8ad09ef3f6bf99e9d9f178a00dee6e29e25b7511dcff0bc6d`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.6.zip.ed25519`
