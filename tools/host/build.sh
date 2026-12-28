#!/usr/bin/env bash
# Build the host validation harnesses.  Needs a C compiler and the user's ROM
# at the path passed to the harness; no PS5 toolchain is required.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_campaign.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_campaign -lm
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_fullcamp.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_fullcamp -lm
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_2p_full.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_2p_full -lm
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_throwbot.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_throwbot -lm
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_bossreach.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_bossreach -lm
cc -O2 -I"$root/src" -I"$root/src/snes" \
  "$root/tools/host/tmnt_test_dagger_gate.c" "$root"/src/snes/*.c \
  "$root/src/tmnt.c" "$root/src/wideplay.c" -o /tmp/tmnt_test_dagger_gate -lm
cc -O2 -I"$root/src" -I"$root/tools/host/sdlstub" -DTMNT_APP_DIR='"/tmp"' \
  "$root/tools/host/tmnt_test_menu_two_pads.c" "$root/src/port_menu.c" \
  "$root/src/port_settings.c" -o /tmp/tmnt_test_menu_two_pads
cc -O2 -I"$root/src" -I"$root/tools/host/sdlstub" -DTMNT_APP_DIR='"/tmp"' \
  "$root/tools/host/tmnt_test_video_menu.c" "$root/src/port_menu.c" \
  "$root/src/port_settings.c" -o /tmp/tmnt_test_video_menu
echo "Built host tests: campaign, fullcamp, 2p, throwbot, bossreach, dagger gate, menu and video menu"
