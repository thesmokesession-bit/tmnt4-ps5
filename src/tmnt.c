#include <stdlib.h>
#include <string.h>
#include "tmnt.h"

/* How far ahead the main layer has been observed to be loaded beyond the right
 * edge of the 256-pixel view (measured by watching VRAM on the interpreter). */
#define TMNT_AHEAD 88

/* A scene counts as being played once it has been in mode 6 with no
 * transition for 8 frames.  This keeps the camera/VRAM change at the start
 * of a scene from widening for a frame or two. */
bool tmnt_in_play(const uint8_t* ram, bool* rawOut) {
  int raw = ram[TMNT_RAM_MODE] == 6 && ram[TMNT_RAM_TRANSIT] == 0;
  if(rawOut) *rawOut = raw != 0;
  return raw != 0;
}

static bool play_settled(TmntWide* w, bool raw) {
  uint16_t now = (uint16_t)(w->snes->ram[TMNT_RAM_FRAMES] |
                            (w->snes->ram[TMNT_RAM_FRAMES + 1] << 8));
  if(raw && !w->haveSince) {
    w->playSince = now;
    w->haveSince = true;
  }
  if(!raw) w->haveSince = false;
  return raw && w->haveSince && (uint16_t)(now - w->playSince) >= 8;
}

void tmnt_wide_init(TmntWide* w, Snes* snes) {
  memset(w, 0, sizeof *w);
  w->snes = snes;
  w->prevCam = -100000;
  snes->ppu->wideExtra = 0;
}

int tmnt_wide_active(const TmntWide* w) { return w->activeExtra; }

void tmnt_wide_before_frame(TmntWide* w, int want) {
  Ppu* ppu = w->snes->ppu;
  bool raw = false;
  tmnt_in_play(w->snes->ram, &raw);
  int play = play_settled(w, raw);
  w->play = play;
  int cam = ppu->bgLayer[0].hScroll;

  if(!play || !w->prevPlay || abs(cam - w->prevCam) > 32) {
    w->worldLo = cam;
    w->worldHi = cam + 256 + TMNT_AHEAD;
  }
  if(cam < w->worldLo) w->worldLo = cam;
  if(cam + 256 + TMNT_AHEAD > w->worldHi) w->worldHi = cam + 256 + TMNT_AHEAD;
  if(w->worldHi - w->worldLo > 512) {
    if(cam - w->worldLo > w->worldHi - cam - 256) w->worldLo = w->worldHi - 512;
    else w->worldHi = w->worldLo + 512;
  }
  w->prevCam = cam;
  w->prevPlay = play;

  if(want < 0) want = 0;
  if(want > PPU_WIDE_MAX) want = PPU_WIDE_MAX;
  w->activeExtra = play ? want : 0;

  /* Only ask the PPU for the extra columns when they are really wanted.
   *
   * The game-side wide patch ($05F8A0) now measures the left extra from the
   * level origin (game camera $17A4) rather than the room-start camera $1846.
   * The game's tilemap ring holds the level picture on that side in the two
   * tested high-camera boss rooms (scene 8/Krang and the forced stage-1 boss
   * start), so the PPU uses gameCam too.  A true level start at camera 0 still
   * gets no left extra.  The right side is backed by the game's 384-pixel
   * stream lead, including in the scene-end camera lock; do not black it out
   * when $1824 bit $40 is set. */
  if(w->activeExtra > 0) {
    const uint8_t *ram = w->snes->ram;
    int gameCam = ram[0x17A4] | (ram[0x17A5] << 8);
    int leftAvail = gameCam;
    if(leftAvail < 0) leftAvail = 0;
    if(leftAvail > want) leftAvail = want;
    int clipL = -leftAvail;
    int clipR = 256 + want;
    ppu->wideClipL = clipL;
    ppu->wideClipR = clipR;
    ppu->wideExtra = want;
  } else {
    ppu->wideExtra = 0;
  }
}

void tmnt_wide_state_loaded(TmntWide* w) {
  int cam = w->snes->ppu->bgLayer[0].hScroll;
  w->worldLo = cam - 128;
  w->worldHi = w->worldLo + 512;
  w->prevCam = cam;
  w->prevPlay = 0;
  w->haveSince = false;
}

static uint32_t crc_table[256];
static bool crc_ready;

static void crc_init(void) {
  for(uint32_t i = 0; i < 256; i++) {
    uint32_t c = i;
    for(int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(c & 1));
    crc_table[i] = c;
  }
  crc_ready = true;
}

bool tmnt_rom_valid(const uint8_t* data, int len, int* outRomLen) {
  int start = 0;
  if(len == 0x100200) start = 0x200;
  if(len - start != TMNT_ROM_SIZE) return false;
  if(!crc_ready) crc_init();
  uint32_t c = 0xFFFFFFFFu;
  const uint8_t* p = data + start;
  for(int i = 0; i < TMNT_ROM_SIZE; i++) c = (c >> 8) ^ crc_table[(c ^ p[i]) & 0xff];
  c = ~c;
  if(c != TMNT_ROM_CRC32) return false;
  if(outRomLen) *outRomLen = TMNT_ROM_SIZE;
  return true;
}
