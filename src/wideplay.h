#ifndef WIDEPLAY_H
#define WIDEPLAY_H

#include <stdint.h>
#include <stdbool.h>

/* True wide-playfield support for TMNT IV (USA).
 *
 * The wide PPU alone only shows extra background: the game's own screen
 * bounds, camera checks and sprite builder still use its 256-pixel screen.
 * This module applies the wide-playfield byte patches to the user's own ROM
 * image in memory (small instruction operands and a few code blocks).  No
 * game code is shipped; only the supported USA ROM (CRC32 5940BD99) matches.
 * N=42 is the 340x224 picture, N=71 the 398x224 square-pixel picture.
 */
bool tmnt_wideplay_apply(uint8_t *rom, int romLen, int extra);

#endif
