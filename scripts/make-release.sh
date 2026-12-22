#!/usr/bin/env bash
# Make a title-only release zip from dist/PPSA99452.
# Refuses to package a ROM, save, log or any other user/game data.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
title_id=$(sed -n 's/.*"titleId"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$root/ps5/sce_sys/param.json" | head -1)
version=$(tr -d '[:space:]' < "$root/ps5/version.txt")
src=${1:-"$root/dist/$title_id"}
out=${2:-"$root/releases"}
[ -f "$src/eboot.bin" ] || { echo "missing $src/eboot.bin" >&2; exit 1; }
if find "$src" -type f \( -name '*.sfc' -o -name '*.smc' -o -name '*.zip' -o -name '*.srm' -o -name '*.state' -o -name '*.log' -o -name '*.ppm' \) | grep -q .; then
  echo "refusing: $src contains ROM, save, log or capture files" >&2
  exit 1
fi
mkdir -p "$out"
name="TMNTIV-TurtlesInTime-PS5-$version.zip"
(cd "$(dirname "$src")" && rm -f "$out/$name" && zip -q -r -X "$out/$name" "$(basename "$src")" -x '*.DS_Store')
echo "$out/$name"
ls -l "$out/$name"
