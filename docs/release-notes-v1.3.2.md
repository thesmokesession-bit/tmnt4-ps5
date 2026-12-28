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

To be filled in by the release run: the PS5 at 10.0.0.213 will be updated over
the signed updater, the Video page will set Square Pixels + Integer Scaling,
`RESTART TITLE` will re-exec, and a wide scene will be captured.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.2.zip`
- SHA-256: `0d04c669af77a2329ef7e61ac91adff27282233ff2515d7cc7a0fec9cd7e493c`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.2.zip.ed25519`
