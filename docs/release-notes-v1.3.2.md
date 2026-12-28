# Turtles in Time PS5 — v1.3.2

v1.3.2 adds the two remaining Video-page conveniences: integer scaling for
square-pixel wide scenes and a Restart Title action that applies geometry
changes without quitting the game.

## Integer scaling

`IntegerScale = 1` fits the wide frame in whole source-pixel multiples. It is
intended for the 398x224 square-pixel geometry (`SquarePixels = 1`): the 4K
picture becomes a centered 3582x2016 integer scale with narrow side bars,
instead of a fractional nearest-neighbour stretch. It is off by default.

- The Video page shows `INTEGER SCALING`; it saves live to `tmnt.ini`.
- At a 340x224 launch it has no effect and the row shows `ON (SQUARE)` until
  the square-pixel geometry is active.
- 4:3 title, cutscene and scene-card frames still use their 4:3 fit.

## Restart Title

The Video page now ends with `RESTART TITLE`. Press Cross, then Cross again
(the status line asks for confirmation) to re-exec the title through
`sceSystemServiceLoadExec("/app0/eboot.bin")`. This applies `Widescreen` and
`SquarePixels` changes without closing the app from the home screen. If the
re-exec returns instead of restarting, the status line reports the failure.

## Tests

- `tools/host/tmnt_test_video_menu.c` exercises the Video page with a stub
  controller: Square Pixels toggles, Integer Scaling toggles, and the restart
  action calls the host only on the second Cross. It passes.
- The presenter has a new integer-fit rectangle (aspect mode 3). The build and
  PS5 checks are recorded below.

## PS5 verification

On the PS5 at 10.0.0.213:

- v1.3.1 auto-updated to v1.3.2 through the signed updater (24,154,593-byte
  ZIP, signature accepted; appmeta copy 0/3, loader re-register needed). After
  a restart the log reports `version 1.3.2` and `v1.3.2 is the latest`.
- The Video page was set to `SQUARE PIXELS 398x224` and `INTEGER SCALING ON`
  (`docs/video-menu-v1.3.2.png`). Selecting `RESTART TITLE` and pressing Cross
  twice re-executed the title; the new process logged square pixels 1 and
  `widescreen wants 71 extra columns each side (398x224)`.
- A host-generated scene-8 Krang save state was loaded through slot 1; the
  first gameplay frame logged `398x224, widescreen scene` and was captured with
  the integer-fit window: `docs/integer-scale-ps5.png`. The picture has the
  expected narrow side bars and the correct wide background.
- The settings were then set back to Square Pixels 340x224 / Integer Scaling
  OFF and Restart Title re-executed again; the log reports square pixels 0 and
  `widescreen wants 42 extra columns each side (340x224)`. The test save was
  removed, the title re-registered, and the console left at the home screen.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.2.zip`
- SHA-256: `0d04c669af77a2329ef7e61ac91adff27282233ff2515d7cc7a0fec9cd7e493c`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.2.zip.ed25519`
