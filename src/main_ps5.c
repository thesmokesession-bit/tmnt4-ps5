/* Teenage Mutant Ninja Turtles IV: Turtles in Time - PS5 front-end.
 *
 * The game runs on the SNES core in src/snes (MIT).  No game code or data is
 * part of this title: the ROM comes from rom/ when the title starts.  The
 * picture is written by the SNES core into a CPU frame and shown by the
 * Vulkan/RADV presenter at 3840x2160, 60 Hz, nearest-neighbour.
 *
 * Widescreen: while a scene is being played the PPU draws extra columns on
 * both sides from the same 64-tile-wide tilemaps the game streams ahead.
 * The extra columns are part of the game's own picture, not a stretch; title,
 * cutscenes and scene cards stay 4:3.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL.h>
#include "snes.h"
#include "ppu.h"
#include "tmnt.h"
#include "wideplay.h"
#include "vk_present.h"
#include "port_menu.h"
#include "ps5_update.h"

#define APP_DIR "/app0"
#define SAMPLE_RATE 48000
#define GAME_FPS 60.0
#define MAX_PADS 2

enum { BTN_B, BTN_Y, BTN_SELECT, BTN_START, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_A, BTN_X, BTN_L, BTN_R };

static Snes *g_snes;
static TmntWide g_wide;
static uint32_t *g_wide_frame;            /* (256 + 2*PPU_WIDE_MAX) x 240, 0x00RRGGBB */
static uint32_t g_4x3_frame[256 * 224];   /* 0x00RRGGBB */
static uint8_t g_snes_pixels[512 * 480 * 4];
static SDL_GameController *g_pad[MAX_PADS];
static SDL_JoystickID g_pad_id[MAX_PADS] = { -1, -1 };
static SDL_AudioDeviceID g_audio_dev;
static int16_t g_audio_buf[SAMPLE_RATE / 50 * 2];
static int g_audio_rate;
static int cfg_widescreen = 1;
static int cfg_square_pixels = 0;  /* 0: original 7:6 SNES pixels, 1: square */
static int cfg_volume = 80;
static int cfg_autotest = 0;  /* test aid: drive the title with a scripted input sequence */
static int cfg_auto_update = 1;  /* check GitHub once at startup; AutoUpdate = 0 turns it off */

static const char *const kLog = "[TMNT]";

#ifndef TMNT_VERSION
#define TMNT_VERSION "dev"
#endif

static int cfg_int(const char *value, int def, int lo, int hi) {
  char *end = NULL;
  long v = strtol(value, &end, 10);
  if(end == value || v < lo || v > hi) return def;
  return (int)v;
}

static void load_config(void) {
  FILE *f = fopen(APP_DIR "/tmnt.ini", "r");
  if(!f) return;
  char line[512];
  while(fgets(line, sizeof line, f)) {
    char *p = line;
    while(*p == ' ' || *p == '\t') p++;
    if(*p == '#' || *p == ';' || *p == '\n' || *p == '\r' || *p == '\0') continue;
    char *eq = strchr(p, '=');
    if(!eq) continue;
    *eq = 0;
    char *key = p, *val = eq + 1;
    char *ke = eq - 1;
    while(ke >= key && (*ke == ' ' || *ke == '\t')) *ke-- = 0;
    while(*val == ' ' || *val == '\t') val++;
    if(!strcmp(key, "Widescreen")) cfg_widescreen = cfg_int(val, cfg_widescreen, 0, 1);
    else if(!strcmp(key, "SquarePixels")) cfg_square_pixels = cfg_int(val, cfg_square_pixels, 0, 1);
    else if(!strcmp(key, "Volume")) cfg_volume = cfg_int(val, cfg_volume, 0, 100);
    else if(!strcmp(key, "AutoTest")) cfg_autotest = cfg_int(val, cfg_autotest, 0, 1);
    else if(!strcmp(key, "AutoUpdate")) cfg_auto_update = cfg_int(val, cfg_auto_update, 0, 1);
  }
  fclose(f);
}

/* Extra columns per side for 16:9.  With the SNES's intended 4:3 display
 * geometry a 224-line picture is 256*7/6 wide; on a 16:9 screen at the same
 * height it is 224*16/9 wide.  With square pixels it is 398 pixels wide. */
static int wide_want(void) {
  if(!cfg_widescreen) return 0;
  double pixel = cfg_square_pixels ? 1.0 : (4.0 / 3.0) / (256.0 / 224.0);
  int extra = (int)((16.0 / 9.0 * 224.0 / pixel - 256.0) / 2.0);
  if(extra < 0) extra = 0;
  if(extra > PPU_WIDE_MAX) extra = PPU_WIDE_MAX;
  return extra;
}

static uint8_t *read_file(const char *path, int *outLen) {
  FILE *f = fopen(path, "rb");
  if(!f) return NULL;
  if(fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
  long n = ftell(f);
  if(n <= 0 || n > 4 * 1024 * 1024) { fclose(f); return NULL; }
  if(fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
  uint8_t *d = malloc((size_t)n);
  if(!d) { fclose(f); return NULL; }
  if(fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(d); return NULL; }
  fclose(f);
  *outLen = (int)n;
  return d;
}

static uint8_t *load_rom(int *outLen) {
  static const char *const paths[] = {
    APP_DIR "/rom/tmnt4.sfc",
    APP_DIR "/rom/tmnt4.smc",
    APP_DIR "/rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc",
    APP_DIR "/rom/Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).smc",
    NULL
  };
  for(int i = 0; paths[i]; i++) {
    int len = 0;
    uint8_t *raw = read_file(paths[i], &len);
    if(!raw) continue;
    int romLen = 0;
    if(!tmnt_rom_valid(raw, len, &romLen)) {
      fprintf(stderr, "%s %s exists but is not the supported USA Turtles in Time ROM\n", kLog, paths[i]);
      free(raw);
      continue;
    }
    fprintf(stderr, "%s ROM: %s (%d bytes%s)\n", kLog, paths[i], romLen,
            len != romLen ? ", copier header stripped" : "");
    if(len != romLen) {
      memmove(raw, raw + (len - romLen), (size_t)romLen);
    }
    *outLen = romLen;
    return raw;
  }
  return NULL;
}

static void audio_open(void) {
  SDL_AudioSpec want, have;
  memset(&want, 0, sizeof want);
  want.freq = SAMPLE_RATE;
  want.format = AUDIO_S16;
  want.channels = 2;
  want.samples = 512;
  want.callback = NULL;
  g_audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if(!g_audio_dev) {
    fprintf(stderr, "%s audio: %s (continuing without sound)\n", kLog, SDL_GetError());
    return;
  }
  g_audio_rate = have.freq;
  SDL_PauseAudioDevice(g_audio_dev, 0);
  fprintf(stderr, "%s audio: %d Hz, %d channels, %d frames\n", kLog, have.freq, have.channels, have.samples);
}

static void audio_frame(void) {
  if(!g_audio_dev) return;
  static double acc;
  acc += (double)g_audio_rate / GAME_FPS;
  int n = (int)acc;
  acc -= n;
  if(n <= 0) return;
  if(n > SAMPLE_RATE / 50) n = SAMPLE_RATE / 50;
  snes_setSamples(g_snes, g_audio_buf, n);
  if(cfg_volume != 100) {
    for(int i = 0; i < n * 2; i++) g_audio_buf[i] = (int16_t)(g_audio_buf[i] * cfg_volume / 100);
  }
  Uint32 queued = SDL_GetQueuedAudioSize(g_audio_dev);
  Uint32 frameBytes = (Uint32)n * 4;
  if(queued < frameBytes * 6) SDL_QueueAudio(g_audio_dev, g_audio_buf, frameBytes);
  if(queued < frameBytes * 2) SDL_QueueAudio(g_audio_dev, g_audio_buf, frameBytes);
}

static void pad_open(int deviceIndex) {
  if(!SDL_IsGameController(deviceIndex)) return;
  SDL_GameController *gc = SDL_GameControllerOpen(deviceIndex);
  if(!gc) return;
  const char *name = SDL_GameControllerName(gc);
  if(name && strstr(name, "Remote Control")) {
    fprintf(stderr, "%s ignoring media remote '%s'\n", kLog, name);
    SDL_GameControllerClose(gc);
    return;
  }
  int slot = -1;
  for(int i = 0; i < MAX_PADS; i++) if(!g_pad[i]) { slot = i; break; }
  if(slot < 0) {
    fprintf(stderr, "%s controller '%s' ignored (already two)\n", kLog, name ? name : "?");
    SDL_GameControllerClose(gc);
    return;
  }
  SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc));
  for(int i = 0; i < MAX_PADS; i++) {
    if(g_pad[i] && g_pad_id[i] == id) {
      SDL_GameControllerClose(gc);
      return;
    }
  }
  g_pad[slot] = gc;
  g_pad_id[slot] = id;
  fprintf(stderr, "%s controller %d: '%s' instance %d\n", kLog, slot + 1, name ? name : "?", (int)g_pad_id[slot]);
}

static void pad_close(SDL_JoystickID id) {
  for(int i = 0; i < MAX_PADS; i++) {
    if(g_pad[i] && g_pad_id[i] == id) {
      fprintf(stderr, "%s controller %d removed\n", kLog, i + 1);
      SDL_GameControllerClose(g_pad[i]);
      g_pad[i] = NULL;
      g_pad_id[i] = -1;
    }
  }
}

static void pads_open_all(void) {
  int n = SDL_NumJoysticks();
  for(int i = 0; i < n; i++) pad_open(i);
}

static void read_pads(void) {
  for(int p = 0; p < MAX_PADS; p++) {
    uint16_t s = PortMenu_ReadGamepad(g_pad[p], p);
    for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, p + 1, b, (s >> b) & 1);
  }
}

static void compose_4x3(void);

/* ---- test aid: a scripted first-player input sequence ----
 * With AutoTest = 1 in tmnt.ini, player 1's controller is replaced by the
 * same boot taps and beat-'em-up inputs used by tools/tmnt_test.c, so the
 * title reaches a widescreen scene without a human at the pad.  It writes
 * autotest_wide.ppm and autotest_4x3.ppm into the title folder and then hands
 * the pad back.  Not used in normal play. */
static struct {
  int stage;
  int timer;
  int segLen, segIndex;
  uint16_t segPad;
  uint32_t rng;
  int fbotFrames;
  int done;
  int shotTaken;
} g_at;

static uint16_t autotest_fbot(void) {
  static const uint16_t cho[] = {
    (1 << BTN_RIGHT) | (1 << BTN_Y), (1 << BTN_RIGHT) | (1 << BTN_Y), 1 << BTN_RIGHT, 1 << BTN_RIGHT, 1 << BTN_Y,
    (1 << BTN_UP) | (1 << BTN_Y), (1 << BTN_DOWN) | (1 << BTN_Y), (1 << BTN_RIGHT) | (1 << BTN_UP),
    (1 << BTN_RIGHT) | (1 << BTN_DOWN), (1 << BTN_B) | (1 << BTN_Y), (1 << BTN_RIGHT) | (1 << BTN_B),
    (1 << BTN_LEFT) | (1 << BTN_Y), (1 << BTN_Y) | (1 << BTN_B), 1 << BTN_LEFT
  };
  if(g_at.done) return 0;
  if(g_at.segLen == 0) {
    g_at.rng = g_at.rng * 1103515245u + 12345u;
    g_at.segLen = 3 + (int)((g_at.rng >> 16) % 24);
    g_at.rng = g_at.rng * 1103515245u + 12345u;
    g_at.segPad = cho[(g_at.rng >> 16) % (sizeof cho / sizeof cho[0])];
    g_at.segIndex = 0;
  }
  uint16_t bb = g_at.segPad;
  if((bb & (1 << BTN_Y)) && (g_at.segIndex & 4)) bb &= ~(1 << BTN_Y);
  g_at.rng = g_at.rng * 1103515245u + 12345u;
  if((g_at.rng >> 16) % 600 == 0) bb = 1 << BTN_START;
  g_at.segIndex++;
  g_at.segLen--;
  g_at.fbotFrames++;
  if(g_at.fbotFrames >= 1400) {
    g_at.done = 1;
    fprintf(stderr, "%s autotest: input sequence done\n", kLog);
  }
  return bb;
}

static uint16_t autotest_pad(void) {
  const uint8_t *ram = g_snes->ram;
  for(;;) {
    switch(g_at.stage) {
    case 0:  /* tap Start until the title menu has been left */
      if(ram[0x32] == 6) { g_at.stage = 1; g_at.timer = 0; continue; }
      g_at.timer++;
      return (g_at.timer % 40) < 3 ? (1u << BTN_START) : 0;
    case 1:  /* tap Start until turtle select is ready */
      if(ram[0x72] == 5) { g_at.stage = 2; g_at.timer = 0; continue; }
      g_at.timer++;
      return (g_at.timer % 40) < 3 ? (1u << BTN_START) : 0;
    case 2:
      if(g_at.timer >= 20) { g_at.stage = 3; g_at.timer = 0; continue; }
      g_at.timer++;
      return 0;
    case 3:
      if(g_at.timer >= 4) { g_at.stage = 4; g_at.timer = 0; continue; }
      g_at.timer++;
      return 1u << BTN_START;
    case 4:
      if(g_at.timer >= 400) { g_at.stage = 5; g_at.timer = 0; g_at.rng = 1; continue; }
      g_at.timer++;
      return 0;
    default:
      return autotest_fbot();
    }
  }
}

static void save_ppm_frame(const char *path, const uint32_t *pixels, int w, int h, int stridePixels) {
  FILE *f = fopen(path, "wb");
  if(!f) { fprintf(stderr, "%s cannot write %s\n", kLog, path); return; }
  fprintf(f, "P6 %d %d 255\n", w, h);
  for(int y = 0; y < h; y++) for(int x = 0; x < w; x++) {
    uint32_t c = pixels[y * stridePixels + x];
    fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f);
  }
  fclose(f);
  fprintf(stderr, "%s autotest: wrote %s (%dx%d)\n", kLog, path, w, h);
}

static void autotest_shot(void) {
  if(g_wide.activeExtra > 0) {
    int act = g_wide.activeExtra;
    int ww = 256 + 2 * act;
    int stride = 256 + 2 * PPU_WIDE_MAX;
    save_ppm_frame(APP_DIR "/autotest_wide.ppm", g_wide_frame + PPU_WIDE_MAX - act, ww, 224, stride);
    save_ppm_frame(APP_DIR "/autotest_4x3.ppm", g_wide_frame + PPU_WIDE_MAX, 256, 224, stride);
  } else {
    snes_setPixels(g_snes, g_snes_pixels);
    compose_4x3();
    save_ppm_frame(APP_DIR "/autotest_4x3.ppm", g_4x3_frame, 256, 224, 256);
  }
}

static void compose_4x3(void) {
  for(int y = 0; y < 224; y++) {
    const uint8_t *p = g_snes_pixels + ((y * 2 + 16) * 512) * 4;
    for(int x = 0; x < 256; x++, p += 8) {
      g_4x3_frame[y * 256 + x] = ((uint32_t)p[3] << 16) | ((uint32_t)p[2] << 8) | p[1];
    }
  }
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  load_config();
  fprintf(stderr, "%s Turtles in Time PS5 - widescreen %d, square pixels %d, volume %d\n",
          kLog, cfg_widescreen, cfg_square_pixels, cfg_volume);

  int romLen = 0;
  uint8_t *rom = load_rom(&romLen);
  if(!rom) {
    fprintf(stderr, "%s no supported ROM found. Put the USA ROM in " APP_DIR
            "/rom/tmnt4.sfc (unheadered, 1,048,576 bytes) and launch again.\n", kLog);
    return 1;
  }

  const int wide_extra = wide_want();
  if(wide_extra > 0) {
    if(!tmnt_wideplay_apply(rom, romLen, wide_extra)) {
      fprintf(stderr, "%s wide-playfield patches could not be applied to this ROM\n", kLog);
      return 1;
    }
    fprintf(stderr, "%s wide gameplay: %d extra pixels each side (%dx224)\n",
            kLog, wide_extra, 256 + 2 * wide_extra);
  }

  g_snes = snes_init();
  if(!g_snes || !snes_loadRom(g_snes, rom, romLen)) {
    fprintf(stderr, "%s snes_loadRom failed\n", kLog);
    return 1;
  }
  g_wide_frame = calloc((256 + 2 * PPU_WIDE_MAX) * 240, sizeof(uint32_t));
  if(!g_wide_frame) {
    fprintf(stderr, "%s out of memory for the wide frame\n", kLog);
    return 1;
  }
  g_snes->ppu->wideFrame = g_wide_frame;
  tmnt_wide_init(&g_wide, g_snes);

  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
    fprintf(stderr, "%s SDL_Init: %s\n", kLog, SDL_GetError());
    return 1;
  }
  fprintf(stderr, "%s SDL video '%s', audio '%s'\n", kLog,
          SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "?",
          SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "?");

  TmntVk vk;
  if(tmnt_vk_present_init(&vk, 60, 3840, 2160) != 0) {
    fprintf(stderr, "%s Vulkan presenter init failed\n", kLog);
    return 1;
  }
  audio_open();
  pads_open_all();
  PortMenu_Init(TMNT_VERSION);
  fprintf(stderr, "%s version %s\n", kLog, TMNT_VERSION);
  if(cfg_auto_update) ps5_update_start();
  else fprintf(stderr, "%s auto-update check disabled by tmnt.ini\n", kLog);

  const int want = wide_extra;
  fprintf(stderr, "%s widescreen wants %d extra columns each side (%dx224)\n",
          kLog, want, 256 + 2 * want);

  /* The PS5 can keep its output at 120 Hz even when the title picks a 60 Hz
   * display mode (seen on a 120 Hz TV), so the SNES cadence is paced here. */
  const uint64_t perfFreq = SDL_GetPerformanceFrequency();
  uint64_t nextTick = SDL_GetPerformanceCounter();
  const double frameTime = 1.0 / GAME_FPS;
  uint32_t logFrames = 0, logStart = SDL_GetTicks();
  int lastWidth = -1;
  bool running = true;
  bool splashHidden = false;

  while(running) {
    SDL_Event ev;
    while(SDL_PollEvent(&ev)) {
      switch(ev.type) {
      case SDL_QUIT: running = false; break;
      case SDL_CONTROLLERDEVICEADDED: pad_open(ev.cdevice.which); break;
      case SDL_CONTROLLERDEVICEREMOVED: pad_close(ev.cdevice.which); break;
      case SDL_CONTROLLERBUTTONDOWN:
        if(ev.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) running = false;
        break;
      default: break;
      }
    }
    if(PortMenu_IsOpen()) {
      bool close = PortMenu_Update(g_pad[0]);
      if(close) {
        if(g_audio_dev) {
          SDL_ClearQueuedAudio(g_audio_dev);
          SDL_PauseAudioDevice(g_audio_dev, 0);
        }
        fprintf(stderr, "%s start menu closed\n", kLog);
        nextTick = SDL_GetPerformanceCounter();
        continue;
      }
      tmnt_vk_present_frame(&vk, PortMenu_Frame(), PORT_MENU_WIDTH, PORT_MENU_HEIGHT,
                            PORT_MENU_WIDTH * 4, 0);
      nextTick += (uint64_t)(frameTime * (double)perfFreq);
      uint64_t nowMenu = SDL_GetPerformanceCounter();
      if(nowMenu < nextTick) {
        double ms = (double)(nextTick - nowMenu) * 1000.0 / (double)perfFreq;
        if(ms > 2.0) SDL_Delay((Uint32)(ms - 1.0));
        while(SDL_GetPerformanceCounter() < nextTick) { }
      } else if(nowMenu - nextTick > perfFreq / 4) {
        nextTick = nowMenu;
      }
      continue;
    }
    if(PortMenu_CheckOpen(g_pad[0])) {
      PortMenu_Open();
      if(g_audio_dev) SDL_PauseAudioDevice(g_audio_dev, 1);
      fprintf(stderr, "%s start menu opened (L3+Touchpad)\n", kLog);
      nextTick = SDL_GetPerformanceCounter();
      continue;
    }
    if(cfg_autotest && !g_at.done) {
      uint16_t state = autotest_pad();
      for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, 1, b, (state >> b) & 1);
      for(int p = 1; p < MAX_PADS; p++) for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, p + 1, b, false);
      if(g_at.fbotFrames > 0) g_snes->ram[0x1AA2] = 0x10; /* test aid: keep player 1 alive */
    } else {
      read_pads();
    }
    tmnt_wide_before_frame(&g_wide, want);
    snes_runFrame(g_snes);
    audio_frame();
    if(cfg_autotest && !g_at.shotTaken && g_at.fbotFrames >= 1390 && g_wide.activeExtra > 0) {
      g_at.shotTaken = 1;
      autotest_shot();
      fprintf(stderr, "%s autotest: frame %u mode %u stage %u transit %u select %u camera %d wide %d\n",
              kLog, g_snes->frames, g_snes->ram[0x32], g_snes->ram[0x82], g_snes->ram[0x68],
              g_snes->ram[0x72], g_snes->ppu->bgLayer[0].hScroll, g_wide.activeExtra);
    } else if(cfg_autotest && g_at.fbotFrames > 0 && (g_at.fbotFrames % 250) == 0) {
      fprintf(stderr, "%s autotest: input %d, mode %u stage %u transit %u camera %d, wide %d\n",
              kLog, g_at.fbotFrames, g_snes->ram[0x32], g_snes->ram[0x82],
              g_snes->ram[0x68], g_snes->ppu->bgLayer[0].hScroll, g_wide.activeExtra);
    }

    const void *pixels;
    int width, height, pitch, aspect;
    if(g_wide.activeExtra > 0) {
      int act = g_wide.activeExtra;
      width = 256 + 2 * act;
      height = 224;
      pitch = (256 + 2 * PPU_WIDE_MAX) * 4;
      pixels = g_wide_frame + (PPU_WIDE_MAX - act);
      aspect = 0;  /* the frame's own pixel geometry already makes it 16:9 */
    } else {
      snes_setPixels(g_snes, g_snes_pixels);
      compose_4x3();
      width = 256;
      height = 224;
      pitch = 256 * 4;
      pixels = g_4x3_frame;
      aspect = 1;  /* 4:3 pillarbox for title, cutscenes and scene cards */
    }
    if(width != lastWidth) {
      fprintf(stderr, "%s frame %dx%d, %s\n", kLog, width, height,
              g_wide.activeExtra > 0 ? "widescreen scene" : "4:3");
      lastWidth = width;
    }
    int r = tmnt_vk_present_frame(&vk, pixels, width, height, pitch, aspect);
    if(!splashHidden && r == 0) {
      /* A launch background (pic1.dds) stays in the shell's splash layer until
       * the title hides it.  With the art now present, not doing this leaves
       * the picture over the running game (audio still plays). */
      extern int sceSystemServiceHideSplashScreen(void);
      int sr = sceSystemServiceHideSplashScreen();
      splashHidden = true;
      fprintf(stderr, "%s launch picture hidden (0x%x)\n", kLog, (unsigned)sr);
    }
    if(r != 0 && r != -2) {
      fprintf(stderr, "%s Vulkan present failed: %d (last %u)\n", kLog, r, vk.last_result);
    }
    logFrames++;
    uint32_t now = SDL_GetTicks();
    if(now - logStart >= 5000) {
      fprintf(stderr, "%s presented %u frames in %u ms (%.2f fps) at %dx%d\n", kLog,
              logFrames, (unsigned)(now - logStart), logFrames * 1000.0 / (double)(now - logStart),
              width, height);
      logFrames = 0;
      logStart = now;
    }
    nextTick += (uint64_t)(frameTime * (double)perfFreq);
    uint64_t nowT = SDL_GetPerformanceCounter();
    if(nowT < nextTick) {
      double ms = (double)(nextTick - nowT) * 1000.0 / (double)perfFreq;
      if(ms > 2.0) SDL_Delay((Uint32)(ms - 1.0));
      while(SDL_GetPerformanceCounter() < nextTick) { }
    } else if(nowT - nextTick > perfFreq / 4) {
      nextTick = nowT;
    }
  }
  tmnt_vk_present_destroy(&vk);
  SDL_Quit();
  return 0;
}
