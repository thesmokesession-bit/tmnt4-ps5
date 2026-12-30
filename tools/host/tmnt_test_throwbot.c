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
static int gStopEnding = 0;  /* stop when the stage byte becomes 10 (ending) */
static int gTitle = 0;       /* run from the title, no $82 warp at all */
static int gImmortal = 0;    /* stronger coverage aid: lives/hp always refilled */
static const char* gLoad = NULL; /* load a saved state instead of booting */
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
static int shredder_fight(void) {
  return snes->ram[0x82] == 3 && snes->ram[0x8A] == 3;
}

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
    if(shredder_fight()) {
      uint16_t ft = rd16(b + OBJ_TYPE);
      if(ft < 0x0160 || ft > 0x018C) continue;  /* only throwable Foot soldiers */
    }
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

static int gStuck, gRecover, gRecoverCycle;
static int gLastP1X = -99999, gLastCam = -99999;
static int gPhaseOffset = 0;
static int gMainFrame = 0;
static int gCamStall = 0, gCamLast = -1;
static int gNudgeFrames = 0, gNudgeMode = 0;
static long gNudgeCount = 0;
static uint16_t nudge_pad(int frameNo, int mode) {
  uint16_t p = 0;
  switch(mode & 3) {
    case 0:  /* forward + repeated jumps */
      p = 1u << BTN_RIGHT;
      if((gNudgeFrames % 24) < 4) p |= 1u << BTN_B;
      if((gNudgeFrames % 60) < 2) p |= 1u << BTN_Y;
      break;
    case 1:  /* backtrack left, up/down */
      p = 1u << BTN_LEFT;
      if(((gNudgeFrames / 40) & 1) == 0) p |= 1u << BTN_UP; else p |= 1u << BTN_DOWN;
      if((gNudgeFrames % 24) < 2) p |= 1u << BTN_B;
      break;
    case 2:  /* forward + vertical sweep */
      p = 1u << BTN_RIGHT;
      if((gNudgeFrames / 80) & 1) p |= 1u << BTN_DOWN; else p |= 1u << BTN_UP;
      if((gNudgeFrames % 30) < 2) p |= 1u << BTN_B;
      break;
    default: /* forward attack */
      p = 1u << BTN_RIGHT;
      if((frameNo % 4) < 2) p |= 1u << BTN_Y;
      if((frameNo % 50) < 2) p |= 1u << BTN_B;
      break;
  }
  return p;
}
static uint16_t bot_pad(int frameNo) {
  const uint8_t* ram = snes->ram;
  int p1x = rds16(0x0408), p1y = rds16(0x040C);
  uint8_t st = ram[0x0416];
  uint16_t pad = 0;
  int ti = pick_target(p1x, p1y);
  target_index = ti;
  int camNow = rd16(0x17A4);
  if(ti < 0) {
    if(camNow == gCamLast) gCamStall++; else { gCamStall = 0; gCamLast = camNow; }
  } else {
    gCamStall = 0; gCamLast = camNow;
    if(gNudgeFrames > 0) gNudgeFrames = 0;
  }
  if(!shredder_fight() && gNudgeFrames <= 0 && gCamStall >= 1800) {
    gCamStall = 0;
    gNudgeCount++;
    gNudgeMode = (int)(gNudgeCount % 4);
    gNudgeFrames = 600;
    gPhaseOffset -= frameNo;       /* next bot frame becomes 1 (fresh phase) */
    gStuck = 0; gRecover = 0; gRecoverCycle = 0;
    gLastP1X = -99999; gLastCam = -99999;
    printf("NUDGE %ld mainf=%d botf=%d mode=%d cam=%04X p1x=%d p1y=%d active=%d\n",
           gNudgeCount, gMainFrame, frameNo, gNudgeMode, camNow, p1x, p1y, ti);
    fflush(stdout);
  }
  if(gNudgeFrames > 0) { gNudgeFrames--; return nudge_pad(frameNo, gNudgeMode); }
  if(ti < 0) {
    /* No active target.  Walk right to bring the next wave in, but if the
     * player and camera are both stuck, try walking back/left (the wave we
     * need may be behind us; this is what the scene-6 stall needed). */
    if(gRecover > 0) {
      gRecover--;
      uint16_t rp = 1u << BTN_LEFT;
      if(((gRecover / 20) & 1) == 0) rp |= 1u << BTN_UP; else rp |= 1u << BTN_DOWN;
      if((frameNo % 8) < 2) rp |= 1u << BTN_Y;
      if((frameNo % 24) < 2) rp |= 1u << BTN_B;
      return rp;
    }
    int cam = rd16(0x17A4);
    if(p1x == gLastP1X && cam == gLastCam) gStuck++; else gStuck = 0;
    gLastP1X = p1x; gLastCam = cam;
    if(gStuck > 150) {
      gStuck = 0;
      gRecover = 240;
      gRecoverCycle++;
    }
    pad = 1u << BTN_RIGHT;
    if((frameNo % 90) < 2) pad |= 1u << BTN_Y;   /* occasional attack for breakables */
    if((frameNo % 150) < 2) pad |= 1u << BTN_B;  /* auto-jump gaps */
    return pad;
  }
  gStuck = 0; gRecover = 0;
  gLastP1X = p1x; gLastCam = rd16(0x17A4);
  int b = OBJ_FIRST + ti * OBJ_STRIDE;
  int tx = rds16(b + OBJ_X), ty = rds16(b + OBJ_Y);
  int dx = tx - p1x, dy = ty - p1y;
  int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
  if(shredder_fight()) {
    /* Throwable Foot soldier in the Technodrome Shredder fight.  It can only
     * be grabbed while its state is exactly $4E; hit it once to start the
     * $4C->$4D->$4E stun, then stop attacking and press Y while facing it. */
    uint8_t tstate = ram[b + OBJ_STATE];
    uint16_t p = 0;
    if(st == 0x26 || st == 0x27 || st == 0x28) return 0;  /* hurt / throwing / holding */
    if(tstate == 0x4E) {
      int wantLeft = dx < 0;
      int facingLeft = (rd16(0x0404) & 0x2020) != 0;
      if(adx > 40 || ady > 7 || (tstate == 0x4E && facingLeft != wantLeft)) {
        if(dx > 6) p |= 1u << BTN_RIGHT; else if(dx < -6) p |= 1u << BTN_LEFT;
        if(dy > 0) p |= 1u << BTN_DOWN; else if(dy < 0) p |= 1u << BTN_UP;
        return p;
      }
      p = (dx >= 0) ? (1u << BTN_RIGHT) : (1u << BTN_LEFT);
      if(dy > 3) p |= 1u << BTN_DOWN; else if(dy < -3) p |= 1u << BTN_UP;
      p |= 1u << BTN_Y;
      return p;
    }
    if(tstate == 0x4C || tstate == 0x4D) {
      /* Let the stun finish; do not hit it again or the state resets to $4C. */
      if(dx > 20) p |= 1u << BTN_RIGHT; else if(dx < -20) p |= 1u << BTN_LEFT;
      if(dy > 7) p |= 1u << BTN_DOWN; else if(dy < -7) p |= 1u << BTN_UP;
      return p;
    }
  }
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
      if((!gImmortal || p != 0) && !b[0x20] && !b[0x22]) continue;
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

int main(int argc, char** argv) {
  if(argc < 2) { fprintf(stderr, "usage: %s <rom> [--want N] [--scene S] [--frames N] [--weak] [--god] [--keep-p1] [--no-input] [--log-every N] [--probe] [--p2join] [--title] [--stop-ending] [--immortal] [--seed N]\n", argv[0]); return 2; }
  int scene = 1, frames = 20000, logEvery = 1000, probe = 0, p2join = 0;
  for(int i = 2; i < argc; i++) {
    if(!strcmp(argv[i], "--want") && i + 1 < argc) gWant = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--scene") && i + 1 < argc) scene = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--log-every") && i + 1 < argc) logEvery = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--weak")) gWeak = 1;
    else if(!strcmp(argv[i], "--god")) gGod = 1;
    else if(!strcmp(argv[i], "--keep-p1")) gKeepP1 = 1;
    else if(!strcmp(argv[i], "--no-input")) gNoInput = 1;
    else if(!strcmp(argv[i], "--probe")) probe = 1;
    else if(!strcmp(argv[i], "--p2join")) p2join = 1;
    else if(!strcmp(argv[i], "--title")) gTitle = 1;
    else if(!strcmp(argv[i], "--stop-ending")) gStopEnding = 1;
    else if(!strcmp(argv[i], "--immortal")) gImmortal = 1;
    else if(!strcmp(argv[i], "--load-state") && i + 1 < argc) gLoad = argv[++i];
    else if(!strcmp(argv[i], "--seed") && i + 1 < argc) gRng = (uint32_t)strtoul(argv[++i], NULL, 0);
    else { fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
  }
  int len = 0;
  uint8_t* rom = read_file(argv[1], &len);
  if(!rom) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
  int romLen = 0;
  if(!tmnt_rom_valid(rom, len, &romLen)) {
    fprintf(stderr, "not the supported USA ROM (need headerless 1048576 bytes, CRC32 5940BD99)\n");
    return 1;
  }
  uint8_t* romData = rom + (len - romLen);
  if(gWant > 0 && !tmnt_wideplay_apply(romData, romLen, gWant)) {
    fprintf(stderr, "wide-playfield patches failed\n");
    return 1;
  }
  snes = snes_init();
  if(!snes_loadRom(snes, romData, romLen)) { fprintf(stderr, "snes_loadRom failed\n"); return 1; }
  snes->ppu->wideFrame = calloc((256 + 2 * PPU_WIDE_MAX) * 240, 4);
  tmnt_wide_init(&wide, snes);
  set_pad(0, 0);

  printf("campaignbot: want=%d scene=%d frames=%d weak=%d god=%d keepP1=%d noInput=%d p2join=%d title=%d immortal=%d stopEnding=%d\n",
         gWant, scene, frames, gWeak, gGod, gKeepP1, gNoInput, p2join, gTitle, gImmortal, gStopEnding);
  if(gLoad) {
    int sn = 0;
    uint8_t* st = read_file(gLoad, &sn);
    if(!st || !snes_loadState(snes, st, sn)) { fprintf(stderr, "cannot load state %s\n", gLoad); return 1; }
    tmnt_wide_state_loaded(&wide);
    uint16_t now = (uint16_t)(snes->ram[0x3A] | (snes->ram[0x3B] << 8));
    wide.haveSince = true;
    wide.playSince = (uint16_t)(now - 9);
    wide.prevPlay = 1;
    wide.prevCam = snes->ppu->bgLayer[0].hScroll;
    wide.play = 1;
    state_line("LOADED PLAY", 0);
  } else {
    if(!boot_to_scene(gTitle ? 0 : scene, 15000)) return 3;
    state_line("BOOT PLAY", 0);
  }
  S.lastStage = snes->ram[0x82];
  S.maxCam = 0;

  int pressedStart = 0;
  for(int f = 1; f <= frames; f++) {
    const uint8_t* ram = snes->ram;
    int playNow = is_play();
    uint16_t pad1 = 0, pad2 = 0;
    if(gNoInput) {
      pad1 = 0;
    } else if(playNow) {
      gMainFrame = f;
      pad1 = bot_pad(f + gPhaseOffset);
    } else {
      /* Outside play: tap Start to move past cutscene text / cards.  Do not
       * press it during the select screen's confirmation (boot handled it). */
      if(ram[0x32] == 6) pad1 = ((f % 40) < 3) ? (1u << BTN_START) : 0;
    }
    if(playNow) {
      S.playFrames++;
      if(!S.firstPlayFrame) { S.firstPlayFrame = f; S.firstPlayRAMFrame = rd16(0x003A); }
      if(!shredder_fight()) poke_weak();  /* never one-hit-kill the throwable soldiers */
      poke_god();
      if(wide.activeExtra > 0) S.sawWide = 1;
      int cam = rd16(0x17A4);
      if(cam > S.maxCam) S.maxCam = cam;
      uint16_t boss = rd16(0x1BC8);
      if(boss && !S.bossSeenAtPlayFrame) {
        S.bossSeenAtPlayFrame = S.playFrames;
        S.maxBossHP = boss;
        state_line("BOSS HP NONZERO", f);
      }
      if(boss > S.maxBossHP) S.maxBossHP = boss;
    }
    if(p2join) {
      /* P2 taps Start in play; then chooses a turtle; then both walk/attack. */
      int t = f;
      if(t < 200 && (t % 40) < 3) pad2 = 1u << BTN_START;
      else if(t < 400) pad2 = ((t % 20) < 2) ? (1u << BTN_START) : 0;
      else if(t < 700) { pad2 = 1u << BTN_RIGHT; pad1 = 1u << BTN_RIGHT; }
      else { pad1 = (uint16_t)(bot_pad(f)); pad2 = (1u << BTN_RIGHT) | (((f % 4) < 2) ? (1u << BTN_Y) : 0); }
    }
    if(gInputScript) { pad1 = gPad1Script; pad2 = gPad2Script; }
    set_pad(pad1, pad2);
    run_frame(gWant);

    /* Event/timeline logging. */
    int playAfter = is_play();
    if(gStopEnding && snes->ram[0x82] == 10 && !playAfter) {
      state_line("ENDING REACHED", f);
      printf("ENDING_REACHED f=%d\n", f);
      break;
    }
    if(playNow && !playAfter) {
      state_line("PLAY END", f);
      S.transitions++;
    }
    if(!playNow && playAfter) {
      state_line("PLAY START", f);
      int st = snes->ram[0x82];
      S.sceneStarts++;
      if(st == S.lastStage + 1) { S.sceneClears++; printf("EVENT scene %d cleared (now stage %d) at f=%d\n", S.lastStage + 1, st, f); }
      S.lastStage = st;
    }
    if(S.bossSeenAtPlayFrame && S.bossSeenAtPlayFrame == S.playFrames) {
      state_line("BOSS SPOTTED", f);
    }
    if(logEvery > 0 && (f % logEvery) == 0) state_line("play", f);
  }
  state_line("END", frames);
  printf("SUMMARY want=%d scene=%d playFrames=%d sceneStarts=%d sceneClears=%d lastStage=%d maxCam=%d sawWide=%d bossSeenPlayFrame=%d maxBossHP=%d transitions=%d\n",
         gWant, scene, S.playFrames, S.sceneStarts, S.sceneClears, S.lastStage, S.maxCam, S.sawWide,
         S.bossSeenAtPlayFrame, S.maxBossHP, S.transitions);
  return 0;
}
