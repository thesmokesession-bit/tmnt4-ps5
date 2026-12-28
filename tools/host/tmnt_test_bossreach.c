/* Headless host check for the TMNT IV PS5 port engine.
 *
 * Usage: tmnt_test <usa-rom> [--want N] [--frames N] [--shot NAME] [--boot]
 *
 * Boots the USA ROM the way the PS5 front-end does, walks through the menu to
 * scene 1, plays a little, and writes PPM captures.  Needs no SDL.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "snes.h"
#include "ppu.h"
#include "tmnt.h"
#include "wideplay.h"

enum { BTN_B, BTN_Y, BTN_SELECT, BTN_START, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_A, BTN_X, BTN_L, BTN_R };

static Snes* snes;
static TmntWide wide;
static uint16_t pad1;
static int bestThrowX = -9999;
static int throwFrames = 0;
static void scan_throws(void) {
  if(!snes || snes->ram[0x32] != 6) return;
  for(int a = 0x0400; a < 0x14A0; a += 0x70) {
    if(snes->ram[a + 0x16] == 0x57) {
      int x = (int16_t)(snes->ram[a + 8] | (snes->ram[a + 9] << 8));
      if(x > bestThrowX) bestThrowX = x;
      throwFrames++;
    }
  }
}
static int oam_x9_count(int *left, int *right) {
  int n = 0; *left = 0; *right = 0;
  for(int i = 0; i < 128; i++) {
    uint8_t hi = snes->ram[0x03E0 + (i >> 2)];
    int x9 = (hi >> ((i & 3) * 2)) & 1;
    if(!x9) continue;
    uint8_t lo = snes->ram[0x01E0 + i * 4];
    n++;
    if(lo >= 0xE0) (*left)++;
    if(lo <= 0x60) (*right)++;
  }
  return n;
}

static void press(int player, int btn, bool down) { snes_setButtonState(snes, player, btn, down); }
static void clear_pad(void) {
  for(int b = 0; b < 12; b++) press(1, b, false);
  pad1 = 0;
}
static void run_frame(int want) {
  tmnt_wide_before_frame(&wide, want);
  snes_runFrame(snes);
  scan_throws();
}
static void tap(int player, int btn, int onFrames, int offFrames) {
  for(int i = 0; i < onFrames; i++) run_frame(0);
  press(player, btn, false);
  for(int i = 0; i < offFrames; i++) run_frame(0);
}
static bool wait_tap_start(uint8_t addr, uint8_t value, int maxFrames) {
  for(int f = 0; f < maxFrames; f++) {
    if(snes->ram[addr] == value) {
      press(1, BTN_START, false);
      return true;
    }
    press(1, BTN_START, (f % 40) < 3);
    run_frame(0);
  }
  press(1, BTN_START, false);
  return false;
}
static uint32_t load_le32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint8_t* read_file(const char* path, int* outLen) {
  FILE* f = fopen(path, "rb");
  if(!f) return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t* d = malloc((size_t)n);
  if(!d || fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(d); return NULL; }
  fclose(f);
  *outLen = (int)n;
  return d;
}
static bool write_ppm(const char* name, const uint32_t* pixels, int w, int h, int stride) {
  char path[1024];
  snprintf(path, sizeof path, "%s.ppm", name);
  FILE* f = fopen(path, "wb");
  if(!f) return false;
  fprintf(f, "P6 %d %d 255\n", w, h);
  for(int y = 0; y < h; y++) for(int x = 0; x < w; x++) {
    uint32_t c = pixels[y * stride + x];
    fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f);
  }
  fclose(f);
  printf("wrote %s (%dx%d)\n", path, w, h);
  return true;
}
static uint32_t* snes_frame_rgb(void) {
  static uint32_t out[224 * 256];
  static uint8_t pix[480 * 512 * 4];
  snes_setPixels(snes, pix);
  for(int y = 0; y < 224; y++) {
    const uint8_t* p = pix + ((y * 2 + 16) * 512) * 4;
    for(int x = 0; x < 256; x++, p += 8) out[y * 256 + x] = ((uint32_t)p[3] << 16) | ((uint32_t)p[2] << 8) | p[1];
  }
  return out;
}
static void state_line(const char* tag) {
  const uint8_t* ram = snes->ram;
  printf("%s: frame %u mode %u transit %u select %u stage %u play %d wide %d cam %d clip %d..%d p1 t%d l%d hp%d p2 t%d l%d hp%d\n",
         tag, snes->frames, ram[0x32], ram[0x68], ram[0x72], ram[0x82], wide.play, wide.activeExtra,
         snes->ppu->bgLayer[0].hScroll, snes->ppu->wideClipL, snes->ppu->wideClipR,
         ram[0x1A9A], ram[0x1AA0], ram[0x1AA2], ram[0x1ADA], ram[0x1AE0], ram[0x1AE2]);
  int lx, rx; int x9 = oam_x9_count(&lx, &rx);
  int active = 0; int ex[8], ew[8], et[8], ey[8];
  for(int a = 0x08D0; a < 0x0C50 && active < 8; a += 0x70)
    if(ram[a] && ram[a + 0x16] != 0) {
      ex[active] = (int16_t)(ram[a + 8] | (ram[a + 9] << 8));
      ew[active] = ram[a + 0x16];
      et[active] = ram[a + 0x14];
      ey[active] = (int16_t)(ram[a + 0x0C] | (ram[a + 0x0D] << 8));
      active++;
    }
  printf("    FLAGS 1824=%04X 1834=%04X 1846=%04X 1BC8=%04X 1BCA=%04X 17AA=%04X\n",
         ram[0x1824] | (ram[0x1825] << 8), ram[0x1834] | (ram[0x1835] << 8),
         ram[0x1846] | (ram[0x1847] << 8), ram[0x1BC8] | (ram[0x1BC9] << 8),
         ram[0x1BCA] | (ram[0x1BCB] << 8), ram[0x17AA] | (ram[0x17AB] << 8));
  printf("    P1 X %d, P2 X %d, P1 state %02X, P2 state %02X, camera %d, OAM X9 %d (left %d right %d), throw max %d frames %d\n",
         (int16_t)(ram[0x0408] | (ram[0x0409] << 8)),
         (int16_t)(ram[0x0478] | (ram[0x0479] << 8)),
         ram[0x0416], ram[0x0486], snes->ppu->bgLayer[0].hScroll, x9, lx, rx, bestThrowX, throwFrames);
  printf("    P1_Y %d; spawn_mode %u timer0 %u timer2 %u cap %u page %u lock2 %u, wave_lock %u enemy_count %u spawn_ptr %04X, active enemies %d",
         (int16_t)(ram[0x040C] | (ram[0x040D] << 8)),
         ram[0x19C6], ram[0x19C0], ram[0x19C2], ram[0x19E8], ram[0x19CB], ram[0x19CC],
         ram[0x19D0], ram[0x19DA], ram[0x19C8] | (ram[0x19C9] << 8), active);
  for(int i = 0; i < active; i++) printf(" [x%d y%d t%02X s%02X]", ex[i], ey[i], et[i], ew[i]);
  printf("\n");
}

static const struct { unsigned cpu; unsigned char oldb, newb; } kAiPatches[] = {
  {0x58145,0x90,0x30},{0x58210,0x90,0x30},{0x582FF,0x90,0x30},
  {0x584A8,0x90,0x30},{0x584F0,0x90,0x30},{0x5892F,0xB0,0x10},
};
static int apply_ai_patches(uint8_t* romData) {
  for(unsigned i = 0; i < sizeof kAiPatches / sizeof kAiPatches[0]; i++) {
    int o = 0x28000 + (int)(kAiPatches[i].cpu - 0x58000);
    if(romData[o] != kAiPatches[i].oldb) { fprintf(stderr, "AI mismatch %05X %02X\n", kAiPatches[i].cpu, romData[o]); return 0; }
    romData[o] = kAiPatches[i].newb;
  }
  return 1;
}

int main(int argc, char** argv) {
  if(argc < 2) { fprintf(stderr, "usage: %s <rom> [--want N] [--frames N] [--shot NAME]\n", argv[0]); return 2; }
  int want = 71, frames = 1400;
  const char* shot = NULL;
  for(int i = 2; i + 1 < argc; i += 2) {
    if(!strcmp(argv[i], "--want")) want = atoi(argv[i + 1]);
    else if(!strcmp(argv[i], "--frames")) frames = atoi(argv[i + 1]);
    else if(!strcmp(argv[i], "--shot")) shot = argv[i + 1];
  }
  int len = 0;
  uint8_t* rom = read_file(argv[1], &len);
  if(!rom) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
  int romLen = 0;
  if(!tmnt_rom_valid(rom, len, &romLen)) {
    fprintf(stderr, "not the supported USA ROM (need headerless %.0f bytes, CRC32 5940BD99)\n", (double)TMNT_ROM_SIZE);
    return 1;
  }
  uint8_t *romData = rom + (len - romLen);
  if(getenv("TMNT_FORCE_BOSS")) { romData[0x13B9F] = 0x01; romData[0x13BA0] = 0x00; }
  if(getenv("TMNT_FORCE_ROOM")) { unsigned r = strtoul(getenv("TMNT_FORCE_ROOM"), 0, 0); romData[0x13B9F] = (uint8_t)r; romData[0x13BA0] = 0; }
  if(want > 0 && !tmnt_wideplay_apply(romData, romLen, want)) {
    fprintf(stderr, "wide-playfield patches failed\n");
    return 1;
  }
  if(getenv("TMNT_AI") && !apply_ai_patches(romData)) return 1;
  snes = snes_init();
  if(!snes_loadRom(snes, romData, romLen)) { fprintf(stderr, "snes_loadRom failed\n"); return 1; }
  snes->ppu->wideFrame = calloc((256 + 2 * PPU_WIDE_MAX) * 240, 4);
  tmnt_wide_init(&wide, snes);
  clear_pad();

  /* Title -> 1 player -> turtle select -> the first scene. */
  if(!wait_tap_start(0x32, 6, 12000)) { fprintf(stderr, "never reached mode 6\n"); return 1; }
  if(!wait_tap_start(0x72, 5, 12000)) { fprintf(stderr, "never reached turtle select\n"); return 1; }
  for(int i = 0; i < 20; i++) run_frame(0);
  press(1, BTN_START, true);
  for(int i = 0; i < 4; i++) run_frame(0);
  press(1, BTN_START, false);
  for(int i = 0; i < 400; i++) run_frame(0);
  state_line("after boot");

  /* The same fbot as src/main_ps5.c AutoTest, so the host run follows the
   * path the title's test aid takes into the first scene. */
  {
    static const uint16_t cho[] = {
      (1 << BTN_RIGHT) | (1 << BTN_Y), (1 << BTN_RIGHT) | (1 << BTN_Y),
      1 << BTN_RIGHT, 1 << BTN_RIGHT, 1 << BTN_Y,
      (1 << BTN_UP) | (1 << BTN_Y), (1 << BTN_DOWN) | (1 << BTN_Y),
      (1 << BTN_RIGHT) | (1 << BTN_UP), (1 << BTN_RIGHT) | (1 << BTN_DOWN),
      (1 << BTN_B) | (1 << BTN_Y), (1 << BTN_RIGHT) | (1 << BTN_B),
      (1 << BTN_LEFT) | (1 << BTN_Y), (1 << BTN_Y) | (1 << BTN_B), 1 << BTN_LEFT
    };
    uint32_t rng = 1;
    int segLen = 0, segIndex = 0;
    uint16_t segPad = 0;
    for(int fb = 0; fb < 40000; fb++) {
      if(segLen == 0) {
        rng = rng * 1103515245u + 12345u;
        segLen = 3 + (int)((rng >> 16) % 24);
        rng = rng * 1103515245u + 12345u;
        segPad = cho[(rng >> 16) % (sizeof cho / sizeof cho[0])];
        segIndex = 0;
      }
      uint16_t bb = segPad;
      if((bb & (1 << BTN_Y)) && (segIndex & 4)) bb &= ~(1 << BTN_Y);
      rng = rng * 1103515245u + 12345u;
      if((rng >> 16) % 600 == 0) bb = 1 << BTN_START;
      segIndex++; segLen--;
      for(int bit = 0; bit < 12; bit++) press(1, bit, (bb >> bit) & 1);
      snes->ram[0x1AA2] = 0x10;
      if(snes->ram[0x32] == 6 && snes->ram[0x68] == 0 && snes->ppu->bgLayer[0].hScroll < 950) {
        for(int a = 0x091A; a < 0x1A80; a += 0x70) {
          int base = a - 0x4A;
          if(base >= 0 && snes->ram[base + 0x14] == 0x44 && snes->ram[base + 0x15] == 0x01) continue; /* keep Baxter HP */
          if(snes->ram[a] > 1 && snes->ram[a] <= 0xC0 && !snes->ram[a + 1]) snes->ram[a] = 1;
        }
      }
      run_frame(want);
      if(snes->ram[0x1BC8] != 0) { state_line("BOSS FIRST FRAME"); break; }
      if(fb >= 4500 && (fb % 10) == 0) state_line("bossdiag");
      else if((fb % 1000) == 0) state_line("play");
    }
  }
  state_line("end");
  /* Walk left for a while to exercise the widened left wall and the left
   * extra columns (the camera does not scroll back). */
  for(int f = 0; f < 240; f++) {
    uint16_t bb = 1 << BTN_LEFT;
    for(int bit = 0; bit < 12; bit++) press(1, bit, (bb >> bit) & 1);
    snes->ram[0x1AA2] = 0x10;
    run_frame(want);
    if((f % 30) == 0) state_line("left");
  }
  for(int f = 0; f < 8; f++) {
    clear_pad();
    snes->ram[0x1AA2] = 0x10;
    run_frame(want);
  }
  state_line("after-left");
  if(shot) {
    if(wide.activeExtra > 0) {
      int act = wide.activeExtra;
      int ww = 256 + 2 * act;
      const uint32_t* wb = snes->ppu->wideFrame;
      if(!write_ppm(shot, wb + PPU_WIDE_MAX - act, ww, 224, 256 + 2 * PPU_WIDE_MAX)) return 1;
      char c3[1024]; snprintf(c3, sizeof c3, "%s_4x3", shot);
      write_ppm(c3, wb + PPU_WIDE_MAX, 256, 224, 256 + 2 * PPU_WIDE_MAX);
    } else {
      write_ppm(shot, snes_frame_rgb(), 256, 224, 256);
    }
  }
  return 0;
}
