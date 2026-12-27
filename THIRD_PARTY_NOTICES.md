# Third-party notices and credits

This repository is a PS5 fan port of *Teenage Mutant Ninja Turtles IV: Turtles in
Time* (SNES). Files written for this port are MIT (see `LICENSE`); third-party
files keep their own licences. No game code, ROM, extracted game data or audio
is included. The title tile/background art is supplied packaging, not extracted
game data (see "Game content").

## Credits

- **T-Man** — [TMNT4pcport](https://github.com/tman-comps/TMNT4pcport), the PC
  port that showed how the game's 64-tile-wide playfields behave, when a scene
  is being played, and how far ahead the tilemaps are streamed. The RAM
  addresses and the widescreen behaviour in this port come from observing that
  work and the game itself. This repository does not copy T-Man's code (his
  repository carries no licence); the SNES core and front-end here are separate
  implementations. Thank you, T-Man.
- **Yoshifanatic** — [TMNT IV Turtles in Time SNES Disassembly](https://github.com/Yoshifanatic1/TMNT-IV---Turtles-In-Time-SNES-Disassembly)
  (GPL-3.0) and his SNES ROM framework, useful reference for the game.
- **angelo_wf and contributors** — [LakeSnes](https://github.com/angelo-wf/LakeSnes)
  (MIT), the SNES CPU/PPU/APU implementation in `src/snes/`. Our widescreen
  additions are in `src/snes/ppu.c`, `src/tmnt.c` and `src/tmnt.h`.
- The PS5 platform layer and the signed updater are adapted from the author's
  [Super Mario World PS5 port](https://github.com/thesmokesession-bit/smw-ps5)
  (MIT); the updater itself follows the Frequency PS5 port's updater. See the
  PS5 platform section below for the upstream projects it in turn credits.
- **font8x8_basic.h** by Daniel Hepper, based on the public-domain IBM VGA
  fonts — public domain. Used for the START MENU text.

## PS5 platform layer

- **jsrf-ps5** (github.com/Marice/jsrf-ps5) — MIT, Copyright (c) 2026 Marice
  Lamain. `ps5/ps5-posix.c`, `ps5/ps5-libc.c`, the linker-script pieces and the
  symbols map are adapted from it. Full text: `ps5/LICENSES/jsrf-ps5-MIT.txt`.
- **Crimson Skies PS5 recompilation** (github.com/sp00nznet/crimsonskies-recomp)
  — MIT, Copyright (c) 2026 Ned Heller / sp00nznet. The PS5 support/POSIX layer
  and Vulkan-loader shim (`ps5/ps5-vk.c`, `ps5/ps5-vk.h`) are adapted from it.
  Full text: `ps5/LICENSES/crimsonskies-recomp-MIT.txt`.
- The remaining `ps5/` files (build scripts, `ps5_support.c`, `vk_present.c`)
  are adapted from the Super Mario World PS5 port and are offered under the
  top-level MIT licence.
- The signed updater in `ps5/ps5_update.c` and `ps5/ps5_update_sig.c` is
  adapted from the Super Mario World PS5 port, which adapted it from the
  Frequency PS5 port. Release ZIPs are signed with Ed25519; the public key is
  `docs/tmnt-update-key.pub`, and the private key is kept outside the
  repository. The updater links **libcurl** (curl licence), **minizip/zlib**
  (zlib licence), **OpenSSL** (OpenSSL licence), **libpsl** (libpsl licence)
  and **zstd** (zstd licence); their texts are in `ps5/LICENSES/` and are
  copied into each release's `licenses/` folder.

## Build stack (not included in this repository)

The build uses the following components on the build machine; their licence
texts are included where they are redistributed with compiled titles.

- **PS5 payload SDK and platform layer** — GPL-3.0. A compiled title links this
  platform layer and must be distributed under GPL-3.0 with corresponding
  source. Text: `ps5/LICENSES/GPL-3.0.txt`.
- **PS5_Vulkan / RADV / Mesa** (github.com/mihawk-99/PS5_Vulkan) — the PS5
  Vulkan/RADV project; GPL-3.0-or-later for the project, with Mesa/RADV and its
  components under their own MIT and other licences. The static RADV archive is
  linked into a built title; see that project's licence files.
- **PS5_Burnout3** (github.com/griches/PS5_Burnout3) — GPL-3.0; the PS5 build
  recipe and link layout follow it. Text: `ps5/LICENSES/PS5_Burnout3-GPL-3.0.txt`.
- **PacBrew** (github.com/ps5-payload-dev/pacbrew-repo) — the PS5 sysroot;
  **SDL2** (zlib, `ps5/LICENSES/Zlib.txt`) and the static **libcurl / minizip /
  libpsl / OpenSSL / zstd** libraries used by the signed updater, built for
  the console. Their licence texts are in `ps5/LICENSES/`.
- **ps5-native-tool** and the SDK toolchain from PS5_Vulkan — used to convert
  and sign the ELF; not included here.

## Game content

Teenage Mutant Ninja Turtles is a trademark of its respective owners;
*Teenage Mutant Ninja Turtles IV: Turtles in Time* is copyright Konami. This
repository does not contain or distribute any ROM, extracted game data, audio,
BIOS, firmware, decryption keys or other game files. Users supply their own
legally obtained ROM. The home-screen tile, selected-app/launch backgrounds and
`docs/title-art-background.png` were supplied by the project owner for this fan
port; they are packaging art, not extracted game data. The title's game screen
is generated at runtime from the user's own ROM.
