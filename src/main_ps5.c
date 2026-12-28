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
#include <errno.h>
#include <sys/stat.h>
#include <SDL.h>
#include "snes.h"
#include "ppu.h"
#include "tmnt.h"
#include "wideplay.h"
#include "vk_present.h"
#include "port_menu.h"
#include "port_settings.h"
#include "port_dualsense.h"
#include "ps5_update.h"

#define APP_DIR "/app0"
#define SAMPLE_RATE 48000
#define GAME_FPS 60.0
#define MAX_PADS 2

enum { BTN_B, BTN_Y, BTN_SELECT, BTN_START, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_A, BTN_X, BTN_L, BTN_R };

static Snes *g_snes;
static TmntWide g_wide;
static uint32_t *g_wide_frame;            /* (256 + 2*PPU_WIDE_MAX) x 240, 0x00RRGGBB */
static int g_launch_square_pixels;        /* geometry patched at this launch */
static uint32_t g_4x3_frame[256 * 224];   /* 0x00RRGGBB */
static uint8_t g_snes_pixels[512 * 480 * 4];
static SDL_GameController *g_pad[MAX_PADS];
static SDL_JoystickID g_pad_id[MAX_PADS] = { -1, -1 };
static SDL_AudioDeviceID g_audio_dev;
static int16_t g_audio_buf[SAMPLE_RATE / 50 * 2];
static int g_audio_rate;

static const char *const kLog = "[TMNT]";
#ifndef TMNT_VERSION
#define TMNT_VERSION "dev"
#endif
/* Extra columns per side for 16:9.  With the SNES's intended 4:3 display
 * geometry a 224-line picture is 256*7/6 wide; on a 16:9 screen at the same
 * height it is 224*16/9 wide.  With square pixels it is 398 pixels wide. */
static int wide_want(void) {
  if(!g_settings.widescreen) return 0;
  double pixel = g_settings.square_pixels ? 1.0 : (4.0 / 3.0) / (256.0 / 224.0);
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
  if(g_settings.volume != 100) {
    for(int i = 0; i < n * 2; i++) g_audio_buf[i] = (int16_t)(g_audio_buf[i] * g_settings.volume / 100);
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

/* ---- save states, rewind, scene select and menu callbacks ---- */
#define SAVES_DIR APP_DIR "/saves"
#define REWIND_SLOTS 150
#define REWIND_EVERY 4

static uint8_t *g_rw_buf[REWIND_SLOTS];
static int g_rw_len[REWIND_SLOTS];
static int g_rw_head, g_rw_count, g_rw_tick;
static uint8_t *g_state_scratch;
static int g_state_scratch_size;
static char g_whats_buf[4096];
static bool g_whats_loaded;

static void clear_game_buttons(void) {
  for(int p = 0; p < MAX_PADS; p++)
    for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, p + 1, b, false);
}

static int state_size(void) {
  int n = snes_saveState(g_snes, NULL);
  return n > 0 ? n : 0;
}

static bool state_scratch_ready(void) {
  int n = state_size();
  if(n <= 0) return false;
  if(n > g_state_scratch_size) {
    free(g_state_scratch);
    g_state_scratch = malloc((size_t)n);
    g_state_scratch_size = g_state_scratch ? n : 0;
  }
  return g_state_scratch != NULL;
}

static void rewind_clear(void) {
  for(int i = 0; i < REWIND_SLOTS; i++) { free(g_rw_buf[i]); g_rw_buf[i] = NULL; g_rw_len[i] = 0; }
  g_rw_head = g_rw_count = g_rw_tick = 0;
}

static void rewind_record(void) {
  if(!g_settings.rewind) return;
  if(++g_rw_tick % REWIND_EVERY) return;
  int n = state_size();
  if(n <= 0) return;
  uint8_t *buf = g_rw_buf[g_rw_head];
  if(!buf || g_rw_len[g_rw_head] < n) {
    free(buf);
    buf = malloc((size_t)n);
    if(!buf) return;
    g_rw_buf[g_rw_head] = buf;
  }
  snes_saveState(g_snes, buf);
  g_rw_len[g_rw_head] = n;
  g_rw_head = (g_rw_head + 1) % REWIND_SLOTS;
  if(g_rw_count < REWIND_SLOTS) g_rw_count++;
}

static bool rewind_step(void) {
  if(g_rw_count <= 1) return false;
  int prev_head = (g_rw_head + REWIND_SLOTS - 1) % REWIND_SLOTS;
  int i = (prev_head + REWIND_SLOTS - 1) % REWIND_SLOTS;
  if(!g_rw_buf[i] || g_rw_len[i] <= 0) return false;
  if(!snes_loadState(g_snes, g_rw_buf[i], g_rw_len[i])) return false;
  g_rw_head = prev_head;
  g_rw_count--;
  tmnt_wide_state_loaded(&g_wide);
  return true;
}

static bool rewind_held(void) {
  if(!g_settings.rewind) return false;
  SDL_GameControllerUpdate();
  for(int p = 0; p < MAX_PADS; p++) {
    SDL_GameController *gc = g_pad[p];
    if(gc && SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
       SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSTICK)) return true;
  }
  return false;
}

static bool host_save_state(int slot) {
  if(slot < 0 || slot >= 4) return false;
  if(!state_scratch_ready()) return false;
  int n = snes_saveState(g_snes, g_state_scratch);
  if(n <= 0) return false;
  if(mkdir(SAVES_DIR, 0777) != 0 && errno != EEXIST) {
    fprintf(stderr, "%s state: cannot create %s: %s\n", kLog, SAVES_DIR, strerror(errno));
    return false;
  }
  char path[128], tmp[128];
  snprintf(path, sizeof path, "%s/state%d.sav", SAVES_DIR, slot + 1);
  snprintf(tmp, sizeof tmp, "%s/state%d.tmp", SAVES_DIR, slot + 1);
  FILE *f = fopen(tmp, "wb");
  if(!f) {
    fprintf(stderr, "%s state: cannot write %s: %s\n", kLog, tmp, strerror(errno));
    return false;
  }
  bool ok = fwrite(g_state_scratch, 1, (size_t)n, f) == (size_t)n;
  if(ok) ok = fflush(f) == 0;
  if(fclose(f) != 0) ok = false;
  if(!ok || rename(tmp, path) != 0) {
    fprintf(stderr, "%s state: state %d save failed\n", kLog, slot + 1);
    remove(tmp);
    return false;
  }
  fprintf(stderr, "%s state: state %d saved (%d bytes)\n", kLog, slot + 1, n);
  return true;
}

static bool host_load_state(int slot) {
  if(slot < 0 || slot >= 4) return false;
  char path[128];
  snprintf(path, sizeof path, "%s/state%d.sav", SAVES_DIR, slot + 1);
  int n = 0;
  uint8_t *data = read_file(path, &n);
  if(!data) {
    fprintf(stderr, "%s state: no state in slot %d\n", kLog, slot + 1);
    return false;
  }
  bool ok = snes_loadState(g_snes, data, n);
  free(data);
  if(!ok) {
    fprintf(stderr, "%s state: slot %d could not be loaded\n", kLog, slot + 1);
    return false;
  }
  g_snes->ppu->wideFrame = g_wide_frame;
  tmnt_wide_state_loaded(&g_wide);
  clear_game_buttons();
  rewind_clear();
  if(g_audio_dev) SDL_ClearQueuedAudio(g_audio_dev);
  fprintf(stderr, "%s state: state %d loaded (%d bytes)\n", kLog, slot + 1, n);
  return true;
}

static const char *host_whats_new(void) {
  if(g_whats_loaded) return g_whats_buf;
  g_whats_loaded = true;
  FILE *f = fopen(APP_DIR "/whatsnew.txt", "rb");
  if(f) {
    size_t n = fread(g_whats_buf, 1, sizeof g_whats_buf - 1, f);
    fclose(f);
    g_whats_buf[n] = 0;
  }
  if(!g_whats_buf[0])
    snprintf(g_whats_buf, sizeof g_whats_buf, "NO RELEASE NOTES IN THIS BUILD.\n");
  return g_whats_buf;
}

int sceSystemServiceLoadExec(const char *path, const char *const *argv);

static bool host_restart_title(void) {
  fprintf(stderr, "%s menu: restarting title for geometry\n", kLog);
  int r = sceSystemServiceLoadExec("/app0/eboot.bin", NULL);
  fprintf(stderr, "%s menu: title restart returned 0x%x\n", kLog, (unsigned)r);
  return false;
}

static void host_check_updates(void) { ps5_update_check_now(); }

static const char *host_update_status(void) {
  static char buffer[48];
  ps5_update_status_copy(buffer, sizeof buffer);
  if(!buffer[0]) snprintf(buffer, sizeof buffer, "Not checked this launch");
  return buffer;
}

static const PortMenuHost g_menu_host = {
  .save_state = host_save_state,
  .load_state = host_load_state,
  .restart_scene = NULL,
  .restart_title = host_restart_title,
  .check_updates = host_check_updates,
  .update_status = host_update_status,
  .whats_new = host_whats_new,
};

static bool game_in_play(void) {
  static uint16_t since; static int was;
  int raw = g_snes->ram[0x32] == 6 && g_snes->ram[0x68] == 0;
  uint16_t now = (uint16_t)(g_snes->ram[0x3A] | g_snes->ram[0x3B] << 8);
  if(raw && !was) since = now;
  was = raw;
  return raw && (uint16_t)(now - since) >= 8;
}

static void apply_start_scene(void) {
  uint8_t *ram = g_snes->ram;
  static int logged_scene = -1;
  if(g_settings.start_scene <= 0) { logged_scene = -1; return; }
  int want = g_settings.start_scene - 1;
  /* game_at_turtle_select: the new-game select screen, before the first scene. */
  if(ram[0x32] == 6 && ram[0x72] == 5 && ram[0x68] &&
     (ram[0x82] == 0 || ram[0x82] == (uint8_t)want)) {
    ram[0x82] = (uint8_t)want;
    if(logged_scene != g_settings.start_scene) {
      logged_scene = g_settings.start_scene;
      fprintf(stderr, "%s start scene %d applied at turtle select\n", kLog, g_settings.start_scene);
    }
  } else if(ram[0x32] != 6 || ram[0x72] != 5) {
    logged_scene = -1;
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

/* PS5 build addition: an optional CRT/scanline pass on the SNES picture.
 * Applied before the nearest-neighbour 4K upscale, so the scanlines land on
 * the console's own 224 lines.  The START MENU is never filtered. */
static void apply_video_filter(uint32_t *pixels, int width, int height, int pitch_pixels) {
  if(g_settings.crt_filter == 0) return;
  if(g_settings.crt_filter >= 2 && width <= 398) {
    uint32_t row[398];
    for(int y = 0; y < height; y++) {
      uint32_t *src = pixels + y * pitch_pixels;
      memcpy(row, src, (size_t)width * sizeof(uint32_t));
      for(int x = 1; x + 1 < width; x++) {
        uint32_t c = row[x], l = row[x - 1], r = row[x + 1];
        uint32_t b = ((c & 0xffu) * 2 + (l & 0xffu) + (r & 0xffu)) >> 2;
        uint32_t g = (((c >> 8) & 0xffu) * 2 + ((l >> 8) & 0xffu) + ((r >> 8) & 0xffu)) >> 2;
        uint32_t red = (((c >> 16) & 0xffu) * 2 + ((l >> 16) & 0xffu) + ((r >> 16) & 0xffu)) >> 2;
        src[x] = (c & 0xff000000u) | b | (g << 8) | (red << 16);
      }
    }
  }
  int strength = g_settings.scanline_strength;
  if(strength <= 0) return;
  if(strength > 100) strength = 100;
  uint8_t dim[256];
  for(int i = 0; i < 256; i++) dim[i] = (uint8_t)(i * (100 - strength) / 100);
  for(int y = 1; y < height; y += 2) {
    uint32_t *row = pixels + y * pitch_pixels;
    for(int x = 0; x < width; x++) {
      uint32_t p = row[x];
      row[x] = (p & 0xff000000u) | dim[p & 0xffu] | (dim[(p >> 8) & 0xffu] << 8) |
               (dim[(p >> 16) & 0xffu] << 16);
    }
  }
}

static int player_hp(int p) {
  int h = g_snes->ram[0x1A80 + 0x40 * p + 0x22];
  return h > 0x10 ? 0x10 : h;
}
static int player_lives(int p) { return g_snes->ram[0x1A80 + 0x40 * p + 0x20]; }
static bool player_active(int p) { return player_lives(p) || player_hp(p); }

/* Rumble follows health/life loss, matching the other PS5 ports. */
static void rumble_tick(void) {
  static int last_hp[2] = { -1, -1 }, last_lives[2] = { -1, -1 };
  bool play = game_in_play();
  for(int p = 0; p < 2; p++) {
    bool active = play && player_active(p);
    int hp = player_hp(p), lives = player_lives(p);
    if(g_settings.rumble && active && last_lives[p] >= 0 && g_pad[p]) {
      if(lives < last_lives[p]) SDL_GameControllerRumble(g_pad[p], 0xC000, 0xFFFF, 450);
      else if(last_hp[p] > 0 && hp < last_hp[p]) SDL_GameControllerRumble(g_pad[p], 0x5000, 0x9000, 150);
    }
    last_hp[p] = active ? hp : -1;
    last_lives[p] = active ? lives : -1;
  }
}

/* Give a short buzz when the Gameplay option is switched on (and stop any
 * ongoing vibration when it is switched off). */
static void rumble_setting_tick(void) {
  static int last = -1;
  if(last == g_settings.rumble) return;
  if(last != -1) {
    for(int p = 0; p < MAX_PADS; p++) if(g_pad[p])
      SDL_GameControllerRumble(g_pad[p], g_settings.rumble ? 0x8000 : 0,
                               g_settings.rumble ? 0x8000 : 0,
                               g_settings.rumble ? 180 : 0);
    fprintf(stderr, "%s rumble: %s\n", kLog, g_settings.rumble ? "enabled (preview)" : "off");
  }
  last = g_settings.rumble;
}

/* Turtle-coloured lightbars, with a neutral colour on the title/menus. */
static void lightbar_tick(bool menu_open) {
  static uint8_t last[2][3] = { { 255, 255, 255 }, { 255, 255, 255 } };
  for(int p = 0; p < MAX_PADS; p++) {
    SDL_GameController *gc = g_pad[p];
    if(!gc) continue;
    uint8_t r = 0, g = 100, b = 70;
    if(menu_open) { r = 20; g = 60; b = 120; }
    else if(game_in_play() && player_active(p)) {
      int turtle = g_snes->ram[0x1A80 + 0x40 * p + 0x1A] & 3;
      switch(turtle) {
      case 0: r = 0; g = 80; b = 255; break;    /* Leonardo */
      case 1: r = 255; g = 120; b = 0; break;   /* Michelangelo */
      case 2: r = 140; g = 0; b = 255; break;   /* Donatello */
      default: r = 255; g = 0; b = 40; break;   /* Raphael */
      }
    }
    if(r == last[p][0] && g == last[p][1] && b == last[p][2]) continue;
    if(SDL_GameControllerSetLED(gc, r, g, b) == 0) {
      last[p][0] = r; last[p][1] = g; last[p][2] = b;
    } else {
      static int warned;
      if(!warned) {
        warned = 1;
        fprintf(stderr, "%s lightbar: SDL_GameControllerSetLED failed: %s\n", kLog, SDL_GetError());
      }
    }
  }
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  PortSettings_Load();
  g_launch_square_pixels = g_settings.square_pixels;
  fprintf(stderr, "%s Turtles in Time PS5 - widescreen %d, square pixels %d, volume %d\n",
          kLog, g_settings.widescreen, g_settings.square_pixels, g_settings.volume);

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
  PortMenu_SetHost(&g_menu_host);
  PortDualSense_Init();
  fprintf(stderr, "%s version %s\n", kLog, TMNT_VERSION);
  if(g_settings.auto_update) ps5_update_start();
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
      int active = PortMenu_ActivePad();
      SDL_GameController *mgc = (active >= 0 && active < MAX_PADS) ? g_pad[active] : NULL;
      if(!mgc) for(int i = 0; i < MAX_PADS; i++) if(g_pad[i]) { mgc = g_pad[i]; break; }
      bool close = PortMenu_Update(mgc);
      if(close) {
        if(g_audio_dev) {
          SDL_ClearQueuedAudio(g_audio_dev);
          SDL_PauseAudioDevice(g_audio_dev, 0);
        }
        fprintf(stderr, "%s start menu closed\n", kLog);
        nextTick = SDL_GetPerformanceCounter();
        continue;
      }
      PortDualSense_SetTriggers(g_settings.adaptive_triggers);
      lightbar_tick(true);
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
    if(PortMenu_CheckOpenPads(g_pad, MAX_PADS)) {
      PortMenu_Open();
      if(g_audio_dev) SDL_PauseAudioDevice(g_audio_dev, 1);
      fprintf(stderr, "%s start menu opened (L3+Touchpad, pad %d)\n", kLog, PortMenu_ActivePad() + 1);
      nextTick = SDL_GetPerformanceCounter();
      continue;
    }
    rumble_setting_tick();
    bool rewind_request = rewind_held();
    bool rewinding = false;
    static bool rewind_logged;
    if(rewind_request) {
      if(rewind_step()) {
        rewinding = true;
        if(!rewind_logged) {
          rewind_logged = true;
          fprintf(stderr, "%s rewind: stepped back (%d buffered frames)\n", kLog, g_rw_count);
        }
      } else {
        if(!rewind_logged) {
          rewind_logged = true;
          fprintf(stderr, "%s rewind: no earlier snapshot yet\n", kLog);
        }
      }
      clear_game_buttons();
    } else {
      rewind_logged = false;
      rewind_record();
      if(g_settings.auto_test && !g_at.done) {
        uint16_t state = autotest_pad();
        for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, 1, b, (state >> b) & 1);
        for(int p = 1; p < MAX_PADS; p++) for(int b = 0; b < 12; b++) snes_setButtonState(g_snes, p + 1, b, false);
        if(g_at.fbotFrames > 0) g_snes->ram[0x1AA2] = 0x10; /* test aid: keep player 1 alive */
      } else {
        read_pads();
      }
    }
    apply_start_scene();
    tmnt_wide_before_frame(&g_wide, want);
    snes_runFrame(g_snes);
    audio_frame();
    if(!rewind_request) rumble_tick();
    (void)rewinding;
    if(!rewind_request && g_settings.auto_test && !g_at.shotTaken && g_at.fbotFrames >= 1390 && g_wide.activeExtra > 0) {
      g_at.shotTaken = 1;
      autotest_shot();
      fprintf(stderr, "%s autotest: frame %u mode %u stage %u transit %u select %u camera %d wide %d\n",
              kLog, g_snes->frames, g_snes->ram[0x32], g_snes->ram[0x82], g_snes->ram[0x68],
              g_snes->ram[0x72], g_snes->ppu->bgLayer[0].hScroll, g_wide.activeExtra);
    } else if(!rewind_request && g_settings.auto_test && g_at.fbotFrames > 0 && (g_at.fbotFrames % 250) == 0) {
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
      aspect = (g_settings.integer_scale && g_launch_square_pixels) ? 3 : 0;
      /* 0 = fill; 3 = integer fit for the square-pixel wide geometry. */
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
    if(g_settings.crt_filter != 0) apply_video_filter((uint32_t *)pixels, width, height, pitch / 4);
    PortDualSense_SetTriggers(g_settings.adaptive_triggers);
    lightbar_tick(false);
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
