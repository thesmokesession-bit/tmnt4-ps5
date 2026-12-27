# Turtles in Time PS5 — v1.1.2

Title art update: the home-screen tile and background are now the supplied
TMNT: Turtles in Time for PS5 artwork.

![The new PS5 title art](https://raw.githubusercontent.com/thesmokesession-bit/tmnt4-ps5/main/docs/title-art-background.png)

## What changed

- `sce_sys/icon0.png` is the supplied square art as a 512x512 PNG.
- `sce_sys/pic0.dds` (selected-app background) and `sce_sys/pic1.dds` (launch
  transition) use the supplied 16:9 art, converted to 3840x2160 single-surface
  BC7_UNORM DX10 DDS.
- The build script now packages both background files, and the settings
  comments were corrected.
- No game-code change. The signed `eboot.bin` is byte-identical to v1.1.1
  (SHA-256 `36d49804dbf525d8a219febc5dba6b572c3ae4ab176438b96d0dea1a6d8f94ba`),
  so the v1.1.1 camera-lock fix and true wide playfield are unchanged.

## Verification

- Both DDS files pass the standard PS5 presentation-asset check: single-surface
  3840x2160 BC7, one mip level, straight alpha; the icon is a 512x512 PNG.
- v1.1.2 was built from the same sources and installed on the PS5 at
  10.0.0.213, replacing the old v1.0.0 copy. The title's own `sce_sys` and the
  home-screen `/user/appmeta/PPSA99452` copy were refreshed with the new icon
  and both backgrounds. The existing `rom/tmnt4.sfc` (CRC32 `5940BD99`) and
  `tmnt.ini` settings were left untouched.
- The v1.1.1 gameplay verification still applies because the game binary is
  unchanged.

## Upgrading

Unzip the release and replace the title files in your `PPSA99452` folder,
keeping your `rom/tmnt4.sfc` and `tmnt.ini`. Refresh/register the folder title
so the home screen picks up the new tile and backgrounds. No ROM is included.

Title ID `PPSA99452`; version 1.1.2; contentVersion `01.012.000`.
