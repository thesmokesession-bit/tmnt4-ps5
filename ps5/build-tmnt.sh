#!/usr/bin/env bash
# Build the native PS5 Turtles in Time title.
# Runs inside rush2-ps5-build (Linux):  bash ps5/build-tmnt.sh
set -euo pipefail
workspace=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
port="$workspace/ps5"
: "${RADV_ROOT:=/opt/ps5/PS5_Vulkan}"
: "${PACBREW:=/opt/pacbrew/user/homebrew}"
sdk="$RADV_ROOT/.deps/native/ps5-payload-sdk"
export RADV_ROOT PACBREW PS5_PAYLOAD_SDK="$sdk"
TITLE_ID=$(sed -n 's/.*"titleId"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$port/sce_sys/param.json" | head -1)
VERSION=$(tr -d '[:space:]' < "$port/version.txt")
out="$workspace/build-ps5"
obj="$out/obj"
mkdir -p "$obj" "$workspace/dist/$TITLE_ID"
CC="$sdk/bin/prospero-clang"
CFLAGS=(-O2 -fno-strict-aliasing -fwrapv -fno-omit-frame-pointer -Wno-error
        -DSYSTEM_VOLUME_MIXER_AVAILABLE=0
        -DTMNT_VERSION="\"$VERSION\"" -DCURL_STATICLIB
        -Dpthread_create=ps5_pthread_create -Dfflush=ps5_fflush
        -I"$workspace/src" -I"$workspace/src/snes" -I"$port"
        -I"$PACBREW/include" -I"$PACBREW/include/SDL2"
        -I"$RADV_ROOT/.deps/native/radv-release/include")
stamp="$out/cflags.txt"
current_flags="$(printf '%s\n' "${CFLAGS[@]}")"
if [ ! -f "$stamp" ] || [ "$(cat "$stamp")" != "$current_flags" ]; then
  rm -f "$obj"/*.o
  printf '%s\n' "${current_flags[@]}" > "$stamp"
fi
echo "== compiling"
srcs=$(ls "$workspace"/src/snes/*.c)
srcs="$srcs $workspace/src/tmnt.c $workspace/src/wideplay.c $workspace/src/port_settings.c $workspace/src/port_dualsense.c $workspace/src/port_menu.c $workspace/src/main_ps5.c"
srcs="$srcs $port/ps5_update.c $port/ps5_update_sig.c"
srcs="$srcs $port/ps5-posix.c $port/ps5-libc.c $port/ps5_support.c"
srcs="$srcs $port/vk_present.c $port/ps5-vk.c"
objs=()
for src in $srcs; do
  rel=${src#"$workspace"/}
  o="$obj/$(echo "$rel" | tr / _).o"
  objs+=("$o")
  if [ ! -f "$o" ] || [ "$src" -nt "$o" ]; then
    extra=()
    case "$(basename "$src")" in
      ps5-vk.c|vk_present.c) extra=(-include "$port/ps5-vk.h") ;;
    esac
    "$CC" -c "${CFLAGS[@]}" "${extra[@]}" "$src" -o "$o" || { echo "compile failed: $rel"; exit 1; }
  fi
done
echo "== linking ($((${#objs[@]})) objects)"
export PS5_LINK_WORK="$out/ps5-link"
if ! bash "$port/link-tmnt.sh" "$out/tmnt" "${objs[@]}" \
      "$PACBREW/lib/libSDL2.a" "$PACBREW/lib/libiconv.a" \
      "$PACBREW/lib/libcurl.a" "$PACBREW/lib/libminizip.a" "$PACBREW/lib/libpsl.a" \
      "$PACBREW/lib/libssl.a" "$PACBREW/lib/libcrypto.a" "$PACBREW/lib/libzstd.a" \
      > "$out/link.log" 2>&1; then
  tail -60 "$out/link.log"; exit 1
fi
cat "$out/link.log"

echo "== signing"
tool="$RADV_ROOT/build/host/ps5-native-tool"
stubs="$out/ps5-link/stubs"
"$tool" link --in "$out/tmnt" --out "$out/eboot.elf" --stub-dir "$sdk/target/lib" \
    --stub "$stubs/libSceAgc.so" --stub "$stubs/libSceAgcDriver.so" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
"$tool" self --sign --in "$out/eboot.elf" --out "$out/eboot.bin" --magic 0x1D3D154F

echo "== packaging $TITLE_ID"
d="$workspace/dist/$TITLE_ID"
rm -rf "$d"
mkdir -p "$d/sce_sys" "$d/sce_module" "$d/rom" "$d/licenses"
cp -f "$out/eboot.bin" "$d/eboot.bin"
cp -f "$port/sce_sys/param.json" "$d/sce_sys/param.json"
cp -f "$RADV_ROOT/runtime/libc.prx" "$d/sce_module/libc.prx"
cp -f "$port/tmnt.ini" "$d/tmnt.ini"
[ -f "$port/sce_sys/icon0.png" ] && cp -f "$port/sce_sys/icon0.png" "$d/sce_sys/icon0.png"
[ -f "$port/sce_sys/pic0.dds" ] && cp -f "$port/sce_sys/pic0.dds" "$d/sce_sys/pic0.dds"
[ -f "$port/sce_sys/pic1.dds" ] && cp -f "$port/sce_sys/pic1.dds" "$d/sce_sys/pic1.dds"
[ -f "$port/README-PS5.txt" ] && cp -f "$port/README-PS5.txt" "$d/README.txt"
[ -f "$port/whatsnew.txt" ] && cp -f "$port/whatsnew.txt" "$d/whatsnew.txt"
[ -f "$port/cacert.pem" ] && cp -f "$port/cacert.pem" "$d/cacert.pem"
cp -f "$port/rom/README.txt" "$d/rom/README.txt"
cp -f "$workspace/LICENSE" "$d/licenses/LICENSE-project.txt"
cp -f "$workspace/THIRD_PARTY_NOTICES.md" "$d/licenses/THIRD_PARTY_NOTICES.md"
cp -f "$workspace/src/snes/LICENSE.txt" "$d/licenses/LakeSnes-MIT.txt"
cp -f "$port"/LICENSES/* "$d/licenses/" 2>/dev/null || true

echo "dist: $d"
ls -la "$d"
