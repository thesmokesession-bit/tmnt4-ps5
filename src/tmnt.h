#ifndef TMNT_H
#define TMNT_H

#include <stdint.h>
#include <stdbool.h>
#include "snes.h"

/* Game state and widescreen decisions for Teenage Mutant Ninja Turtles IV:
 * Turtles in Time (USA).
 *
 * The game keeps its playfield in 64-tile-wide tilemaps and streams new
 * columns in ahead of the screen.  This table holds what the port has learned
 * about when a scene is being played and which world columns are safe to
 * show outside the 256-pixel view.  Observed from RAM; see docs/GAME-NOTES.md.
 */

#define TMNT_RAM_MODE     0x0032 /* 6 while a scene is being played */
#define TMNT_RAM_TRANSIT  0x0068 /* 0 while a scene is played, 1 between scenes */
#define TMNT_RAM_SELECT   0x0072 /* 5 = turtle select is waiting for the choice */
#define TMNT_RAM_FRAMES   0x003A /* 16-bit, incremented every frame */
#define TMNT_RAM_STAGE    0x0082 /* 0-9 scenes, 10 Splinter's lair */

#define TMNT_ROM_SIZE 0x100000
#define TMNT_ROM_CRC32 0x5940BD99u

typedef struct {
  Snes* snes;
  int play;
  int prevPlay;
  int prevCam;
  int worldLo;
  int worldHi;
  int activeExtra;
  uint16_t playSince;
  bool haveSince;
} TmntWide;

void tmnt_wide_init(TmntWide* w, Snes* snes);
/* Call once before each emulated frame. want: extra pixels each side the user
 * has asked for (0 = classic 4:3).  Sets the PPU's wide state for the frame. */
void tmnt_wide_before_frame(TmntWide* w, int want);
int tmnt_wide_active(const TmntWide* w);
/* After a save state / restart: the camera history is unknown, trust the whole
 * 512-pixel tilemap ring until the next jump. */
void tmnt_wide_state_loaded(TmntWide* w);

/* 16-bit unsigned frame counter and mode helpers (readable by test tools). */
bool tmnt_in_play(const uint8_t* ram, bool* raw);

/* CRC-32 of the ROM, with an optional 512-byte copier header accepted. */
bool tmnt_rom_valid(const uint8_t* data, int len, int* outRomLen);

#endif
