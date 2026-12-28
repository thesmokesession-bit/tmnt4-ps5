# Host validation harnesses

These are development-only tests.  They run the supported USA ROM on the
portable LakeSnes core and do not use SDL or the PS5.  They contain no game
data; supply your own ROM.

Build:

```sh
tools/host/build.sh
```

Run:

```sh
/tmp/tmnt_test_campaign "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc" \
  --want 71 --scene 1 --frames 30000 --log-every 1000
/tmp/tmnt_test_fullcamp "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc" \
  --want 71 --title --frames 400000 --god --keep-p1 --immortal --weak --log-every 5000
/tmp/tmnt_test_2p_full "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc" \
  --want 71 --select-2p
/tmp/tmnt_test_throwbot "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc" \
  --want 71 --title --frames 250000 --weak --god --keep-p1 --immortal --stop-ending
TMNT_FORCE_BOSS=1 /tmp/tmnt_test_bossreach "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc" \
  --want 42 --frames 40000
/tmp/tmnt_test_dagger_gate "rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc"
/tmp/tmnt_test_menu_two_pads
/tmp/tmnt_test_video_menu
```

`tmnt_test_campaign` writes `$82` at the turtle-select screen to choose a
scene, then drives a targeted beat-'em-up bot by reading the object slots.  It
logs mode, stage, camera, scene-start, boss health (`$1BC8`), object health and
the wide-extra width.  `--god --keep-p1` are coverage aids; the clean scene-1
run needs neither.  `tmnt_test_2p_full` joins a second player in play and
checks both players' independent movement and attacks; `--select-2p` covers
the 2 PLAYERS title choice and turtle-select join.  `tmnt_test_throwbot` adds
the Technodrome grab/throw policy and campaign log; `tmnt_test_bossreach` is the
forced stage-1 boss harness used for the signed player-X branch test.
`tmnt_test_dagger_gate` runs the CPU-level range-gate test for Shredder's
thrown dagger.  The two-pad test uses a small SDL stub to simulate two
controllers;
`tmnt_test_video_menu` steps the Video page and checks the two-step restart
callback.

See `docs/VALIDATION-host.md` for the measured results and their limits.
