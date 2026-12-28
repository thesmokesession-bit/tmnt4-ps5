/* campaignbot: headless host harness for the TMNT IV PS5 port engine.
 *
 * Boots the supported USA ROM, selects a scene at the turtle-select screen
 * (RAM $82), plays with a targeted beat-'em-up bot or a supplied pad script,
 * and logs the game state (mode / stage / camera / flags / boss bar / object
 * slots / wide extra width).  No SDL, no emulator GUI.
 *
 * Build:
 *   cc -O2 -I public/src -I public/src/snes /tmp/cb_campaign.c \
 *      public/src/snes C files public/src/tmnt.c public/src/wideplay.c \
 *      -o /tmp/cb_campaign -lm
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
static int gWant = 71;
static int gWeak = 0;        /* coverage aid: poke object health to 1 */
static int gGod = 0;         /* coverage aid: top up lives / health while playing */
static int gKeepP1 = 0;      /* older autotest aid: hold P1 health at 0x10 */
static int gNoInput = 0;     /* debug: do not drive the bot */
static uint32_t gRng = 1;

/* Object slots: 3 banks of 9, bases 0x08D0 / 0x0CC0 / 0x10B0, stride 0x70.
 * Object health is at +0x4A (so the first slot is 0x091A). */
#define OBJ_FIRST 0x08D0
#define OBJ_STRIDE 0x70
#define OBJ_SLOTS 27
#define OBJ_HP 0x4A
#define OBJ_TYPE 0x14
#define OBJ_STATE 0x16
#define OBJ_X 0x08
#define OBJ_Y 0x0C

static void press(int player, int btn, bool down) { snes_setButtonState(snes, player, btn, down); }
static void clear_pad(void) { for(int b = 0; b < 12; b++) press(1, b, false); for(int b = 0; b < 12; b++) press(2, b, false); }
static uint16_t rd16(int a) { return (uint16_t)(snes->ram[a] | (snes->ram[a + 1] << 8)); }
static int rds16(int a) { return (int16_t)rd16(a); }

static void run_frame(int want) {
  tmnt_wide_before_frame(&wide, want);
  snes_runFrame(snes);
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

/* -------- debug logging -------- */
static int active_slots(int* outBases, int max) {
  int n = 0;
  for(int i = 0; i < OBJ_SLOTS && n < max; i++) {
    int b = OBJ_FIRST + i * OBJ_STRIDE;
    if(snes->ram[b + OBJ_TYPE] && snes->ram[b + OBJ_STATE]) outBases[n++] = b;
  }
  return n;
}

static void state_line(const char* tag, int frameNo) {
  const uint8_t* ram = snes->ram;
  int x9 = 0;
  for(int i = 0; i < 128; i++) {
    uint8_t hi = ram[0x03E0 + (i >> 2)];
    if((hi >> ((i & 3) * 2)) & 1) x9++;
  }
  printf("%s f=%d mode=%u trans=%u sel=%u stage=%u play=%d wide=%d cam=%d cam17A4=%04X start=%04X end=%04X flags=%04X boss=%04X/%04X p1l=%u p1hp=%u p2l=%u p2hp=%u\n",
         tag, frameNo, ram[0x32], ram[0x68], ram[0x72], ram[0x82], wide.play, wide.activeExtra,
         snes->ppu->bgLayer[0].hScroll, rd16(0x17A4), rd16(0x1846), rd16(0x1834), rd16(0x1824),
         rd16(0x1BC8), rd16(0x1BCA), ram[0x1AA0], ram[0x1AA2], ram[0x1AE0], ram[0x1AE2]);
  int bases[32]; int n = active_slots(bases, 32);
  printf("    P1 x=%d y=%d st=%02X | P2 x=%d y=%d st=%02X | obj_slots=%d (spawn_mode=%u wave_lock=%u enemy_count=%u spawn_ptr=%04X) x9=%d\n",
         rds16(0x0408), rds16(0x040C), ram[0x0416],
         rds16(0x0478), rds16(0x047C), ram[0x0486],
         n, ram[0x19C6], ram[0x19DA], ram[0x19C8] ? ram[0x19CC] : 0, rd16(0x19C8), x9);
  for(int i = 0; i < n; i++) {
    int b = bases[i];
    printf("      slot %02X: type=%04X state=%02X hp=%u x=%d y=%d f30=%04X\n",
           b, rd16(b + OBJ_TYPE) & 0xFF, ram[b + OBJ_STATE], ram[b + OBJ_HP],
           rds16(b + OBJ_X), rds16(b + OBJ_Y), rd16(b + 0x30));
  }
  fflush(stdout);
}

/* -------- bot -------- */
typedef struct { int x, y, type, base, hp; } Target;
static int target_index = -1;

static bool is_play(void) { return wide.play != 0; }

/* Which slot is the most useful to attack?  Prefer an enemy close in Y and
 * within reach horizontally.  Fall back to the nearest in X. */
static int pick_target(int p1x, int p1y) {
  int best = -1; long bestScore = 1L << 40;
  for(int i = 0; i < OBJ_SLOTS; i++) {
    int b = OBJ_FIRST + i * OBJ_STRIDE;
    uint8_t type = snes->ram[b + OBJ_TYPE];
    uint8_t st = snes->ram[b + OBJ_STATE];
    uint8_t hp = snes->ram[b + OBJ_HP];
    if(!type || !st || !hp) continue;
    /* Skip the boss-bar/effects leftovers if they are clearly non-enemies.
     * We do not know every type, so use distance only; hitting an extra
     * object is harmless. */
    int x = rds16(b + OBJ_X), y = rds16(b + OBJ_Y);
    if(x < -16 && x > 0x400) continue;
    long dx = (long)x - p1x, dy = (long)y - p1y;
    long adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    long score = ady * 4 + adx;
    if(ady > 32) score += 100000;        /* must line up first */
    if(best < 0 || score < bestScore) { best = i; bestScore = score; }
  }
  return best;
}

static uint16_t bot_pad(int frameNo) {
  const uint8_t* ram = snes->ram;
  int p1x = rds16(0x0408), p1y = rds16(0x040C);
  uint8_t st = ram[0x0416];
  uint16_t pad = 0;
  int ti = pick_target(p1x, p1y);
  target_index = ti;
  if(ti < 0) {
    /* No active target: walk right to bring the next wave in. */
    pad = 1u << BTN_RIGHT;
    if((frameNo % 90) < 2) pad |= 1u << BTN_Y;   /* occasional attack for breakables */
    return pad;
  }
  int b = OBJ_FIRST + ti * OBJ_STRIDE;
  int tx = rds16(b + OBJ_X), ty = rds16(b + OBJ_Y);
  int dx = tx - p1x, dy = ty - p1y;
  int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
  /* Face and close the horizontal gap. */
  if(dx > 18) pad |= 1u << BTN_RIGHT;
  else if(dx < -18) pad |= 1u << BTN_LEFT;
  /* Line up vertically. */
  if(dy > 6) pad |= 1u << BTN_DOWN;
  else if(dy < -6) pad |= 1u << BTN_UP;
  /* Attack when roughly level and within reach. */
  int attacking = (st >= 0x02 && st <= 0x0F);
  if(ady <= 14 && adx <= 46) {
    if((frameNo % 4) < 2) pad |= 1u << BTN_Y;
    if(!(pad & (1u << BTN_RIGHT)) && !(pad & (1u << BTN_LEFT))) {
      if(dx >= 0) pad |= 1u << BTN_RIGHT; else pad |= 1u << BTN_LEFT;
    }
  } else if(ady <= 18 && adx <= 120 && !attacking) {
    /* Jump attacks cover a gap, especially at the locked camera. */
    if((frameNo % 16) < 2) pad |= 1u << BTN_B;
    if((frameNo % 16) >= 4 && (frameNo % 16) < 8) pad |= 1u << BTN_Y;
  }
  return pad;
}

/* Coverage aid used by the old harnesses: every object dies in one hit. */
static void poke_weak(void) {
  if(!gWeak) return;
  for(int a = 0x091A; a < 0x1A80; a += 0x70) {
    if(snes->ram[a] > 1 && snes->ram[a] <= 0xC0 && !snes->ram[a + 1]) snes->ram[a] = 1;
  }
}
static void poke_god(void) {
  if(gKeepP1) {
    if(snes->ram[0x1AA0] || snes->ram[0x1AA2]) snes->ram[0x1AA2] = 0x10;
  }
  if(gGod) {
    for(int p = 0; p < 2; p++) {
      uint8_t* b = snes->ram + 0x1A80 + 0x40 * p;
      if(!b[0x20] && !b[0x22]) continue;
      if(b[0x20] < 3) b[0x20] = 3;
      if(b[0x22] < 0x10) b[0x22] = 0x10;
    }
  }
}

static int gInputScript = 0;
/* drive both pads from a simple script for the 2P checks */
static uint16_t gPad1Script, gPad2Script;

static void set_pad(uint16_t p1, uint16_t p2) {
  for(int bit = 0; bit < 12; bit++) {
    press(1, bit, (p1 >> bit) & 1);
    press(2, bit, (p2 >> bit) & 1);
  }
}

/* Boot from power-on to the turtle select, optionally selecting a scene.
 * Returns true once the requested scene is being played (wide.play). */
static bool boot_to_scene(int scene, int framesMax) {
  clear_pad();
  /* title -> mode 6 */
  bool ok = false;
  for(int f = 0; f < 15000; f++) {
    if(snes->ram[0x32] == 6) { ok = true; break; }
    uint16_t pad = ((f % 40) < 3) ? (1u << BTN_START) : 0;
    set_pad(pad, 0);
    run_frame(0);
  }
  if(!ok) { fprintf(stderr, "bot: mode 6 not reached\n"); return false; }
  /* turtle select */
  int f = 0;
  for(; f < 15000; f++) {
    if(snes->ram[0x72] == 5) break;
    set_pad(((f % 40) < 3) ? (1u << BTN_START) : 0, 0);
    run_frame(0);
  }
  if(f >= 15000) { fprintf(stderr, "bot: turtle select not reached\n"); return false; }
  for(int i = 0; i < 20; i++) { set_pad(0, 0); run_frame(0); }
  if(scene > 0) snes->ram[0x82] = (uint8_t)(scene - 1);
  for(int i = 0; i < 4; i++) { set_pad(1u << BTN_START, 0); run_frame(0); }
  /* choice -> cutscene -> card -> play.  Start skips text/cards; it is not
   * pressed once mode 6 / transition 0 indicates play. */
  int waiting = 0;
  for(f = 0; f < framesMax; f++) {
    uint8_t* ram = snes->ram;
    if(scene > 0 && ram[0x32] == 6 && ram[0x72] == 5 && ram[0x68]) ram[0x82] = (uint8_t)(scene - 1);
    if(ram[0x32] == 6 && ram[0x68] == 0) {
      if(is_play()) return true;
      waiting++;
    } else waiting = 0;
    uint16_t pad = 0;
    if(!(ram[0x32] == 6 && ram[0x68] == 0)) pad = ((f % 40) < 3) ? (1u << BTN_START) : 0;
    set_pad(pad, 0);
    run_frame(gWant);
  }
  fprintf(stderr, "bot: play not reached for scene %d (waiting=%d)\n", scene, waiting);
  return false;
}

/* Summary of what happened. */
static struct {
  int playFrames;
  int sceneStarts;
  int sceneClears;
  int lastStage;
  int maxCam;
  int bossSeenAtPlayFrame;
  int maxBossHP;
  int sawWide;
  int firstPlayFrame;
  uint32_t firstPlayRAMFrame;
  int transitions;
} S;


static int active_enemy_count(void) {
  int n = 0;
  for(int i = 0; i < OBJ_SLOTS; i++) {
    int b = OBJ_FIRST + i * OBJ_STRIDE;
    if(snes->ram[b + OBJ_TYPE] && snes->ram[b + OBJ_STATE] && snes->ram[b + OBJ_HP]) n++;
  }
  return n;
}
static int enemy_hp_sum(void) {
  int n = 0;
  for(int i = 0; i < OBJ_SLOTS; i++) {
    int b = OBJ_FIRST + i * OBJ_STRIDE;
    if(snes->ram[b + OBJ_TYPE] && snes->ram[b + OBJ_STATE]) n += snes->ram[b + OBJ_HP];
  }
  return n;
}
static int gSelect2P;
static void step(int frames);

static int boot_title_2p(void) {
  /* Select "2 PLAYERS" in the title menu, then confirm at turtle select.
   * The working title trace alternates 60 frames of Down and 60 frames of
   * Start while mode is 2..5; that leaves $56=1 and $E0=1 at the select. */
  int f = 0;
  for(; f < 40000; f++) {
    int md = snes->ram[0x32];
    uint16_t p1 = 0;
    if(md < 6 && md >= 2) p1 = (((f / 60) % 2) == 0) ? (1u << BTN_DOWN) : (1u << BTN_START);
    else if(md < 2) p1 = ((f % 40) < 3) ? (1u << BTN_START) : 0;
    set_pad(p1, 0);
    run_frame(gWant);
    if(md == 6 && snes->ram[0x72] == 5 && snes->ram[0x68]) break;
  }
  if(f >= 40000) { fprintf(stderr, "2P title select not reached\n"); return 0; }
  printf("P2_SELECT_SCREEN f=%d mode=%u $56=%u $E0=%u P1lives=%u P1hp=%u P2lives=%u P2hp=%u P2turtle=%u\n",
         f, snes->ram[0x32], snes->ram[0x56], snes->ram[0xE0], snes->ram[0x1AA0], snes->ram[0x1AA2],
         snes->ram[0x1AE0], snes->ram[0x1AE2], snes->ram[0x1ADA]);
  /* P2 changes its turtle with the D-pad (proves P2 owns a cursor even before play). */
  for(int i = 0; i < 4; i++) { set_pad(0, 1u << BTN_RIGHT); run_frame(gWant); }
  step(12);
  printf("P2_SELECT_AFTER_RIGHT P2turtle=%u\n", snes->ram[0x1ADA]);
  /* P1 confirms; then tap Start through the scene intro to play. */
  for(int i = 0; i < 4; i++) { set_pad(1u << BTN_START, 0); run_frame(gWant); }
  step(12);
  for(int g = 0; g < 40000; g++) {
    if(snes->ram[0x32] == 6 && snes->ram[0x68] == 0 && wide.play) return 1;
    uint16_t p1 = 0;
    if(snes->ram[0x32] == 6 && snes->ram[0x68] != 0) p1 = ((g % 40) < 3) ? (1u << BTN_START) : 0;
    else if(snes->ram[0x32] < 6) p1 = ((g % 40) < 3) ? (1u << BTN_START) : 0;
    set_pad(p1, 0);
    run_frame(gWant);
  }
  fprintf(stderr, "2P title select did not reach play\n");
  return 0;
}

static void step(int frames) {
  for(int i = 0; i < frames; i++) { set_pad(0, 0); run_frame(gWant); }
}

int main(int argc, char** argv) {
  if(argc < 2) { fprintf(stderr, "usage: %s <rom> [--want N] [--scene S] [--seed N]\n", argv[0]); return 2; }
  int scene = 1;
  for(int i = 2; i < argc; i++) {
    if(!strcmp(argv[i], "--want") && i + 1 < argc) gWant = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--scene") && i + 1 < argc) scene = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--seed") && i + 1 < argc) gRng = (uint32_t)strtoul(argv[++i], NULL, 0);
    else if(!strcmp(argv[i], "--select-2p")) gSelect2P = 1;
    else { fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
  }
  int len = 0; uint8_t* rom = read_file(argv[1], &len);
  if(!rom) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
  int romLen = 0;
  if(!tmnt_rom_valid(rom, len, &romLen)) { fprintf(stderr, "not the supported USA ROM\n"); return 1; }
  uint8_t* romData = rom + (len - romLen);
  if(gWant > 0 && !tmnt_wideplay_apply(romData, romLen, gWant)) { fprintf(stderr, "wide-playfield patches failed\n"); return 1; }
  snes = snes_init();
  if(!snes_loadRom(snes, romData, romLen)) { fprintf(stderr, "snes_loadRom failed\n"); return 1; }
  snes->ppu->wideFrame = calloc((256 + 2 * PPU_WIDE_MAX) * 240, 4);
  tmnt_wide_init(&wide, snes);
  set_pad(0, 0);
  printf("cb_2p: want=%d scene=%d\n", gWant, scene);
  if(gSelect2P) {
    if(!boot_title_2p()) return 3;
    state_line("2P SELECT PLAY", 0);
    printf("P2_AT_PLAY lives=%u hp=%u turtle=%u\n", snes->ram[0x1AE0], snes->ram[0x1AE2], snes->ram[0x1ADA]);
    int pf = 0;
    for(; pf < 400; pf++) { set_pad(bot_pad(pf), 0); run_frame(gWant); }
    state_line("P1 ALONE SELECT2P", pf);
    /* both hold RIGHT */
    int x1a = rds16(0x0408), x2a = rds16(0x0478);
    int sawBoth = 0;
    for(int i = 0; i < 120; i++) {
      set_pad(1u << BTN_RIGHT, 1u << BTN_RIGHT);
      run_frame(gWant);
      if(rds16(0x0408) > 255 && rds16(0x0478) > 255) sawBoth = 1;
    }
    step(20);
    state_line("BOTH RIGHT", pf);
    printf("select2p_move: P1 %d -> %d, P2 %d -> %d, bothX>255 seen=%d, wideExtra=%d\n",
           x1a, rds16(0x0408), x2a, rds16(0x0478), sawBoth, wide.activeExtra);
    /* attack probes */
    for(int i = 0; i < 200; i++) { set_pad(bot_pad(pf + i), 0); run_frame(gWant); }
    pf += 200;
    state_line("BEFORE PROBES", pf);
    step(30);
    int idle1 = snes->ram[0x0416], idle2 = snes->ram[0x0486];
    int p1s06 = 0, p2s06 = 0;
    for(int i = 0; i < 40; i++) {
      uint16_t pad = ((i % 4) < 2) ? (1u << BTN_Y) : 0;
      set_pad(pad, 0);
      run_frame(gWant);
      if(snes->ram[0x0416] == 0x06) p1s06++;
      if(snes->ram[0x0486] == 0x06) p2s06++;
    }
    step(20);
    printf("P1-only Y: P1 state06=%d, P2 state06=%d (idle %02X/%02X)\n", p1s06, p2s06, idle1, idle2);
    p1s06 = p2s06 = 0;
    for(int i = 0; i < 40; i++) {
      uint16_t pad = ((i % 4) < 2) ? (1u << BTN_Y) : 0;
      set_pad(0, pad);
      run_frame(gWant);
      if(snes->ram[0x0416] == 0x06) p1s06++;
      if(snes->ram[0x0486] == 0x06) p2s06++;
    }
    step(20);
    printf("P2-only Y: P1 state06=%d, P2 state06=%d\n", p1s06, p2s06);
    int hp0 = enemy_hp_sum();
    for(int i = 0; i < 300; i++) {
      uint16_t a = (1u << BTN_RIGHT) | (((i % 4) < 2) ? (1u << BTN_Y) : 0);
      uint16_t b = (1u << BTN_RIGHT) | ((((i + 2) % 4) < 2) ? (1u << BTN_Y) : 0);
      set_pad(a, b); run_frame(gWant);
      if(rds16(0x0408) > 255 && rds16(0x0478) > 255) sawBoth = 1;
    }
    state_line("BOTH ATK", pf);
    printf("select2p_both_attack: enemy hp %d -> %d, active %d, bothX>255 seen=%d, wideExtra=%d\n",
           hp0, enemy_hp_sum(), active_enemy_count(), sawBoth, wide.activeExtra);
    printf("select2p_final: P1lives=%u P1hp=%u P2lives=%u P2hp=%u P1turtle=%u P2turtle=%u\n",
           snes->ram[0x1AA0], snes->ram[0x1AA2], snes->ram[0x1AE0], snes->ram[0x1AE2], snes->ram[0x1A9A], snes->ram[0x1ADA]);
    return 0;
  }
  if(!boot_to_scene(scene, 15000)) return 3;
  state_line("BOOT", 0);

  /* Phase 1: P1 alone for a while to bring in enemies and scroll. */
  int f = 0, sawWideBoth = 0, maxP1X = -9999, maxP2X = -9999;
  for(; f < 900; f++) {
    set_pad(bot_pad(f), 0);
    run_frame(gWant);
    int x1 = rds16(0x0408), x2 = rds16(0x0478);
    if(x1 > maxP1X) maxP1X = x1;
  }
  state_line("P1 ALONE", f);

  /* Phase 2: in-game P2 join: P2 Start, pick a turtle, confirm. */
  printf("\n-- in-game P2 join --\n");
  for(int i = 0; i < 4; i++) { set_pad(0, 1u << BTN_START); run_frame(gWant); }
  step(12);
  step(60);
  state_line("P2 START", f);
  for(int i = 0; i < 4; i++) { set_pad(0, 1u << BTN_RIGHT); run_frame(gWant); }
  step(12); step(20);
  state_line("P2 SELECT", f);
  for(int i = 0; i < 4; i++) { set_pad(0, 1u << BTN_START); run_frame(gWant); }
  step(12); step(80);
  state_line("P2 JOINED", f);
  printf("p2_join: lives=%u hp=%u turtle=%u (want >0)\n", snes->ram[0x1AE0], snes->ram[0x1AE2], snes->ram[0x1ADA]);

  /* a) both walk right together */
  printf("\n-- both hold RIGHT --\n");
  int x1a = rds16(0x0408), x2a = rds16(0x0478);
  for(int i = 0; i < 120; i++) {
    set_pad(1u << BTN_RIGHT, 1u << BTN_RIGHT);
    run_frame(gWant);
    if(rds16(0x0408) > maxP1X) maxP1X = rds16(0x0408);
    if(rds16(0x0478) > maxP2X) maxP2X = rds16(0x0478);
    if(rds16(0x0408) > 255 && rds16(0x0478) > 255) sawWideBoth = 1;
  }
  step(20);
  state_line("BOTH RIGHT", f);
  printf("move: P1 %d -> %d, P2 %d -> %d, bothX>255 seen=%d, wideExtra=%d clip=%d..%d\n",
         x1a, rds16(0x0408), x2a, rds16(0x0478), sawWideBoth, wide.activeExtra, snes->ppu->wideClipL, snes->ppu->wideClipR);

  /* b) bring the group near enemies (P1 bot, P2 idle), then attack probes. */
  printf("\n-- P1 fights briefly, P2 idle --\n");
  for(int i = 0; i < 240; i++) {
    set_pad(bot_pad(f + i), 0);
    run_frame(gWant);
  }
  f += 240;
  state_line("NEAR ENEMIES", f);
  printf("enemies active=%d hp_sum=%d\n", active_enemy_count(), enemy_hp_sum());

  /* Control: both idle for 30 frames, record idle states. */
  step(30);
  int idle1 = snes->ram[0x0416], idle2 = snes->ram[0x0486];
  printf("\n-- attack probes: idle P1 st=%02X P2 st=%02X --\n", idle1, idle2);
  /* P1 attack only */
  int p1Atk = 0, p2Atk = 0, p1S06 = 0, p2S06 = 0; uint8_t p1States[256] = {0}, p2States[256] = {0};
  for(int i = 0; i < 40; i++) {
    uint16_t pad = ((i % 4) < 2) ? (1u << BTN_Y) : 0;
    set_pad(pad, 0);
    run_frame(gWant);
    uint8_t a = snes->ram[0x0416], b = snes->ram[0x0486];
    p1States[a] = 1; p2States[b] = 1;
    if(a != idle1) p1Atk++;
    if(b != idle2) p2Atk++;
    if(a == 0x06) p1S06++;
    if(b == 0x06) p2S06++;
  }
  step(20);
  printf("P1-only Y: P1 frames not idle=%d state06=%d (states:", p1Atk, p1S06);
  for(int i = 0; i < 256; i++) if(p1States[i]) printf(" %02X", i);
  printf("), P2 frames not idle=%d state06=%d (states:", p2Atk, p2S06);
  for(int i = 0; i < 256; i++) if(p2States[i]) printf(" %02X", i);
  printf(")\n");
  /* P2 attack only */
  memset(p1States, 0, sizeof p1States); memset(p2States, 0, sizeof p2States);
  p1Atk = p2Atk = 0; p1S06 = p2S06 = 0;
  for(int i = 0; i < 40; i++) {
    uint16_t pad = ((i % 4) < 2) ? (1u << BTN_Y) : 0;
    set_pad(0, pad);
    run_frame(gWant);
    uint8_t a = snes->ram[0x0416], b = snes->ram[0x0486];
    p1States[a] = 1; p2States[b] = 1;
    if(a != idle1) p1Atk++;
    if(b != idle2) p2Atk++;
    if(a == 0x06) p1S06++;
    if(b == 0x06) p2S06++;
  }
  step(20);
  printf("P2-only Y: P2 frames not idle=%d state06=%d (states:", p2Atk, p2S06);
  for(int i = 0; i < 256; i++) if(p2States[i]) printf(" %02X", i);
  printf("), P1 frames not idle=%d state06=%d (states:", p1Atk, p1S06);
  for(int i = 0; i < 256; i++) if(p1States[i]) printf(" %02X", i);
  printf(")\n");

  /* c) both move and attack for a while */
  printf("\n-- both move+attack --\n");
  int hp0 = enemy_hp_sum();
  for(int i = 0; i < 300; i++) {
    uint16_t a = (1u << BTN_RIGHT) | (((i % 4) < 2) ? (1u << BTN_Y) : 0);
    uint16_t b = (1u << BTN_RIGHT) | ((((i + 2) % 4) < 2) ? (1u << BTN_Y) : 0);
    set_pad(a, b);
    run_frame(gWant);
    if(rds16(0x0408) > 255 && rds16(0x0478) > 255) sawWideBoth = 1;
  }
  state_line("BOTH ATK", f);
  printf("both_attack: enemy hp %d -> %d, active %d, bothX>255 seen=%d, wideExtra=%d\n",
         hp0, enemy_hp_sum(), active_enemy_count(), sawWideBoth, wide.activeExtra);
  printf("STATEDUMP p1_lives=%u p1_hp=%u p2_lives=%u p2_hp=%u p1_turtle=%u p2_turtle=%u maxP1X=%d maxP2X=%d\n",
         snes->ram[0x1AA0], snes->ram[0x1AA2], snes->ram[0x1AE0], snes->ram[0x1AE2],
         snes->ram[0x1A9A], snes->ram[0x1ADA], maxP1X, maxP2X);
  state_line("END", f);
  return 0;
}
