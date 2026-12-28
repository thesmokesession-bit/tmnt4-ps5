/* START MENU, settings pages, save-state actions and remappable bindings for
 * the PS5 port.
 *
 * The menu draws its own 398x224 (square-pixel, 16:9) picture instead of using
 * the SNES frame.  L3+Touchpad on any connected controller opens it, so the
 * game's normal Start and Select stay on Options and the touchpad.  Bindings
 * live in controls.ini; the title's settings live in tmnt.ini.
 */
#include "port_menu.h"
#include "port_settings.h"
#include "font8x8_basic.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#ifndef TMNT_APP_DIR
#define TMNT_APP_DIR "/app0"
#endif

#define CONTROL_PATH TMNT_APP_DIR "/controls.ini"
#define CONTROL_TMP  TMNT_APP_DIR "/controls.ini.tmp"
#define PLAYERS 2
#define ACTIONS 12
#define MAX_OPEN_PADS 4
#define BIND_L2 (-100)
#define BIND_R2 (-101)
#define BIT_TRIGGER_L2 21
#define BIT_TRIGGER_R2 22

/* LakeSnes button order: B, Y, Select, Start, Up, Down, Left, Right, A, X, L, R. */
static const char *const kActionLabels[ACTIONS] = {
  "JUMP (B)", "ATTACK (Y)", "SELECT", "START", "UP", "DOWN", "LEFT", "RIGHT",
  "SPECIAL (A)", "X", "L", "R"
};
static const char *const kActionKeys[ACTIONS] = {
  "Jump", "Attack", "Select", "Start", "Up", "Down", "Left", "Right",
  "Special", "X", "L", "R"
};

typedef struct {
  int value;          /* SDL button enum, or BIND_L2/BIND_R2 */
  int bit;            /* bit in our menu/read mask */
  const char *key;
  const char *label;
} BindButton;

/* Physical buttons offered by the remap page.  Create is reserved for the
 * PS5's capture menu and is not exposed to games by SDL. */
static const BindButton kButtons[] = {
  { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_A, "CROSS", "CROSS" },
  { SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_B, "CIRCLE", "CIRCLE" },
  { SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_X, "SQUARE", "SQUARE" },
  { SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_Y, "TRIANGLE", "TRIANGLE" },
  { SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_START, "OPTIONS", "OPTIONS" },
  { SDL_CONTROLLER_BUTTON_TOUCHPAD, SDL_CONTROLLER_BUTTON_TOUCHPAD, "TOUCHPAD", "TOUCHPAD" },
  { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, "L1", "L1" },
  { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, "R1", "R1" },
  { SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_LEFTSTICK, "L3", "L3" },
  { SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, "R3", "R3" },
  { SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_UP, "DPAD_UP", "D-UP" },
  { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN, "DPAD_DOWN", "D-DOWN" },
  { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT, "DPAD_LEFT", "D-LEFT" },
  { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, "DPAD_RIGHT", "D-RIGHT" },
  { BIND_L2, BIT_TRIGGER_L2, "L2", "L2" },
  { BIND_R2, BIT_TRIGGER_R2, "R2", "R2" },
};
#define NBUTTONS ((int)(sizeof kButtons / sizeof kButtons[0]))

/* Defaults: B jump=Cross, Y attack=Square, Select=Touchpad, Start=Options,
 * A special=Circle, X=Triangle, L/R=L1/R1, movement on the D-pad. */
static const int kDefaults[ACTIONS] = {
  SDL_CONTROLLER_BUTTON_A,
  SDL_CONTROLLER_BUTTON_X,
  SDL_CONTROLLER_BUTTON_TOUCHPAD,
  SDL_CONTROLLER_BUTTON_START,
  SDL_CONTROLLER_BUTTON_DPAD_UP,
  SDL_CONTROLLER_BUTTON_DPAD_DOWN,
  SDL_CONTROLLER_BUTTON_DPAD_LEFT,
  SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
  SDL_CONTROLLER_BUTTON_B,
  SDL_CONTROLLER_BUTTON_Y,
  SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
  SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
};

static int g_bind[PLAYERS][ACTIONS];
static uint32_t g_frame[PORT_MENU_WIDTH * PORT_MENU_HEIGHT];
static char g_version[32] = "dev";
static const PortMenuHost *g_host;
static bool g_combo_latched[MAX_OPEN_PADS];

enum {
  PAGE_MAIN, PAGE_STATES, PAGE_VIDEO, PAGE_AUDIO, PAGE_GAMEPLAY, PAGE_UPDATES,
  PAGE_WHATSNEW, PAGE_CONTROLS, PAGE_CAPTURE
};

static struct {
  bool open;
  int page;
  int player;
  int row;
  int capture_action;
  int active_pad;
  int slot;
  int whats_scroll;
  bool wait_release;
  bool need_sync;
  bool restart_confirm;
  uint32_t prev;
  char status[64];
} g_menu;

static bool g_controls_loaded;

/* ---- text and drawing ---- */

static void fill_rect(int x, int y, int w, int h, uint32_t color) {
  if(x < 0) { w += x; x = 0; }
  if(y < 0) { h += y; y = 0; }
  if(x + w > PORT_MENU_WIDTH) w = PORT_MENU_WIDTH - x;
  if(y + h > PORT_MENU_HEIGHT) h = PORT_MENU_HEIGHT - y;
  for(int yy = 0; yy < h; yy++)
    for(int xx = 0; xx < w; xx++) g_frame[(y + yy) * PORT_MENU_WIDTH + x + xx] = color;
}

static void put_pixel(int x, int y, uint32_t color) {
  if(x >= 0 && x < PORT_MENU_WIDTH && y >= 0 && y < PORT_MENU_HEIGHT)
    g_frame[y * PORT_MENU_WIDTH + x] = color;
}

static void draw_char(char c, int x, int y, uint32_t color) {
  unsigned char u = (unsigned char)c;
  if(u >= 128) return;
  for(int row = 0; row < 8; row++) {
    unsigned bits = font8x8_basic[u][row];
    for(int col = 0; col < 8; col++)
      if(bits & (1u << col)) put_pixel(x + col, y + row, color);
  }
}

static int text_width(const char *text) { return (int)strlen(text) * 8; }

static void draw_text(const char *text, int x, int y, uint32_t color) {
  for(const char *p = text; *p; p++, x += 8) draw_char(*p, x, y, color);
}

static void draw_text_right(const char *text, int right, int y, uint32_t color) {
  draw_text(text, right - text_width(text), y, color);
}

static uint32_t COL_BG    = 0x081522;
static uint32_t COL_BAR   = 0x112a3d;
static uint32_t COL_LINE  = 0x2f7354;
static uint32_t COL_GREEN = 0x79dc7f;
static uint32_t COL_YELLOW= 0xffd166;
static uint32_t COL_TEXT  = 0xe8eef2;
static uint32_t COL_DIM   = 0x8aabc0;
static uint32_t COL_SEL   = 0xfff1a6;
static uint32_t COL_SELBAR= 0x1b4663;
static uint32_t COL_WARN  = 0xffb36b;

static void draw_background(void) {
  fill_rect(0, 0, PORT_MENU_WIDTH, PORT_MENU_HEIGHT, COL_BG);
  fill_rect(0, 0, PORT_MENU_WIDTH, 9, COL_BAR);
  fill_rect(0, 34, PORT_MENU_WIDTH, 1, COL_LINE);
  fill_rect(0, PORT_MENU_HEIGHT - 26, PORT_MENU_WIDTH, 1, COL_LINE);
  fill_rect(8, 8, 3, 6, COL_GREEN);
}

static void draw_header(const char *page_title) {
  draw_text("TURTLES IN TIME", 18, 7, COL_GREEN);
  char ver[40];
  snprintf(ver, sizeof ver, "V%s", g_version);
  draw_text_right(ver, PORT_MENU_WIDTH - 10, 7, COL_DIM);
  draw_text(page_title, 18, 20, COL_YELLOW);
}

static void draw_highlight(int y, int h) { fill_rect(8, y - 2, PORT_MENU_WIDTH - 16, h, COL_SELBAR); }
static void draw_footer(const char *text) { draw_text(text, 10, PORT_MENU_HEIGHT - 13, COL_DIM); }

static void draw_status(void) {
  if(g_menu.status[0]) draw_text(g_menu.status, 10, PORT_MENU_HEIGHT - 24, COL_YELLOW);
}

/* Small PS button glyphs for the controls page. */
static bool has_glyph(int value) {
  return value == SDL_CONTROLLER_BUTTON_A || value == SDL_CONTROLLER_BUTTON_B ||
         value == SDL_CONTROLLER_BUTTON_X || value == SDL_CONTROLLER_BUTTON_Y ||
         value == SDL_CONTROLLER_BUTTON_START || value == SDL_CONTROLLER_BUTTON_TOUCHPAD;
}

static void draw_glyph(int value, int x, int y, uint32_t color) {
  if(value == SDL_CONTROLLER_BUTTON_A) {
    for(int i = 0; i < 7; i++) {
      put_pixel(x + i, y + i, color);
      put_pixel(x + 6 - i, y + i, color);
      put_pixel(x + i, y + 6 - i, color);
      put_pixel(x + 6 - i, y + 6 - i, color);
    }
  } else if(value == SDL_CONTROLLER_BUTTON_B) {
    for(int yy = 0; yy < 7; yy++)
      for(int xx = 0; xx < 7; xx++) {
        int dx = xx - 3, dy = yy - 3;
        if((dx * dx + dy * dy) >= 7 && (dx * dx + dy * dy) <= 12) put_pixel(x + xx, y + yy, color);
      }
  } else if(value == SDL_CONTROLLER_BUTTON_X) {
    for(int i = 0; i < 7; i++) {
      put_pixel(x + i, y, color); put_pixel(x + i, y + 6, color);
      put_pixel(x, y + i, color); put_pixel(x + 6, y + i, color);
    }
  } else if(value == SDL_CONTROLLER_BUTTON_Y) {
    for(int i = 3; i < 8; i++) {
      put_pixel(x + 3 - (i - 3), y + i, color);
      put_pixel(x + 3 + (i - 3), y + i, color);
      put_pixel(x + 3, y + i, color);
    }
  } else if(value == SDL_CONTROLLER_BUTTON_START) {
    for(int yy = 1; yy < 7; yy += 2) fill_rect(x, y + yy, 7, 1, color);
  } else if(value == SDL_CONTROLLER_BUTTON_TOUCHPAD) {
    for(int i = 0; i < 7; i++) {
      put_pixel(x + i, y + 1, color); put_pixel(x + i, y + 6, color);
      put_pixel(x, y + i, color); put_pixel(x + 6, y + i, color);
    }
  }
}

static void draw_binding(int value, int right, int y, uint32_t color) {
  const char *label = "?";
  for(int i = 0; i < NBUTTONS; i++) if(kButtons[i].value == value) { label = kButtons[i].label; break; }
  if(has_glyph(value)) draw_glyph(value, right - text_width(label) - 12, y, color);
  draw_text_right(label, right, y, color);
}

/* ---- bindings ---- */

static const BindButton *find_button_by_value(int value) {
  for(int i = 0; i < NBUTTONS; i++) if(kButtons[i].value == value) return &kButtons[i];
  return NULL;
}

static const BindButton *find_button_by_name(const char *name) {
  for(int i = 0; i < NBUTTONS; i++)
    if(strcasecmp(kButtons[i].key, name) == 0 || strcasecmp(kButtons[i].label, name) == 0) return &kButtons[i];
  return NULL;
}

static const char *binding_label(int value) {
  const BindButton *b = find_button_by_value(value);
  return b ? b->label : "?";
}

static bool binding_down(SDL_GameController *gc, int value) {
  if(!gc) return false;
  if(value >= 0) return SDL_GameControllerGetButton(gc, value) != 0;
  if(value == BIND_L2) return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
  if(value == BIND_R2) return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
  return false;
}

static void reset_player(int player) { memcpy(g_bind[player], kDefaults, sizeof kDefaults); }
static void reset_all(void) { for(int p = 0; p < PLAYERS; p++) reset_player(p); }

static bool load_controls(void) {
  FILE *f = fopen(CONTROL_PATH, "r");
  if(!f) return false;
  bool loaded = false;
  char line[256];
  while(fgets(line, sizeof line, f)) {
    char *p = line;
    while(*p && isspace((unsigned char)*p)) p++;
    if(*p == '#' || *p == ';' || *p == '\0') continue;
    char *eq = strchr(p, '=');
    if(!eq) continue;
    *eq = '\0';
    char *key = p, *val = eq + 1;
    char *ke = eq - 1;
    while(ke >= key && isspace((unsigned char)*ke)) *ke-- = '\0';
    while(*val && isspace((unsigned char)*val)) val++;
    char *ve = val + strlen(val);
    while(ve > val && isspace((unsigned char)ve[-1])) *--ve = '\0';
    for(int player = 0; player < PLAYERS; player++)
      for(int a = 0; a < ACTIONS; a++) {
        char full[64];
        snprintf(full, sizeof full, "P%d_%s", player + 1, kActionKeys[a]);
        if(strcasecmp(key, full) == 0) {
          const BindButton *b = find_button_by_name(val);
          if(b) { g_bind[player][a] = b->value; loaded = true; }
        }
      }
  }
  fclose(f);
  return loaded;
}

static bool save_controls(void) {
  FILE *f = fopen(CONTROL_TMP, "w");
  if(!f) {
    fprintf(stderr, "[TMNT] controls: cannot write %s: %s\n", CONTROL_TMP, strerror(errno));
    return false;
  }
  fprintf(f, "# Turtles in Time PS5 controller bindings (the Start Menu edits this).\n");
  fprintf(f, "# Values: CROSS CIRCLE SQUARE TRIANGLE OPTIONS TOUCHPAD L1 R1 L2 R2\n");
  fprintf(f, "#         L3 R3 DPAD_UP DPAD_DOWN DPAD_LEFT DPAD_RIGHT\n");
  for(int player = 0; player < PLAYERS; player++) {
    for(int a = 0; a < ACTIONS; a++) {
      const BindButton *b = find_button_by_value(g_bind[player][a]);
      fprintf(f, "P%d_%s=%s\n", player + 1, kActionKeys[a], b ? b->key : "?");
    }
    fprintf(f, "\n");
  }
  bool ok = fflush(f) == 0;
  if(ok) ok = fclose(f) == 0;
  else fclose(f);
  if(!ok) {
    fprintf(stderr, "[TMNT] controls: write failed: %s\n", strerror(errno));
    remove(CONTROL_TMP);
    return false;
  }
  if(rename(CONTROL_TMP, CONTROL_PATH) != 0) {
    fprintf(stderr, "[TMNT] controls: cannot replace %s: %s\n", CONTROL_PATH, strerror(errno));
    remove(CONTROL_TMP);
    return false;
  }
  return true;
}

static void log_bindings(void) {
  for(int p = 0; p < PLAYERS; p++) {
    fprintf(stderr, "[TMNT] controls: P%d", p + 1);
    for(int a = 0; a < ACTIONS; a++) fprintf(stderr, " %s=%s", kActionKeys[a], binding_label(g_bind[p][a]));
    fprintf(stderr, "\n");
  }
  fprintf(stderr, "[TMNT] controls: %s\n", g_controls_loaded ? "loaded controls.ini" : "using defaults");
}

void PortMenu_SetHost(const PortMenuHost *host) { g_host = host; }

void PortMenu_Init(const char *version) {
  if(version && *version) snprintf(g_version, sizeof g_version, "%s", version);
  reset_all();
  g_controls_loaded = load_controls();
  memset(&g_menu, 0, sizeof g_menu);
  memset(g_combo_latched, 0, sizeof g_combo_latched);
  g_menu.slot = 0;
  g_host = NULL;
  log_bindings();
}

bool PortMenu_IsOpen(void) { return g_menu.open; }
int PortMenu_ActivePad(void) { return g_menu.active_pad; }

uint16_t PortMenu_ReadGamepad(SDL_GameController *gc, int player) {
  uint16_t s = 0;
  if(!gc) return 0;
  if(player < 0 || player >= PLAYERS) player = 0;
  SDL_GameControllerUpdate();
  for(int a = 0; a < ACTIONS; a++) if(binding_down(gc, g_bind[player][a])) s |= (uint16_t)(1u << a);
  /* The left stick is an additional, fixed movement input. */
  int x = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX);
  int y = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY);
  if(x < -16000) s |= 1u << 6;
  if(x > 16000) s |= 1u << 7;
  if(y < -16000) s |= 1u << 4;
  if(y > 16000) s |= 1u << 5;
  return s;
}

bool PortMenu_CheckOpenPads(SDL_GameController *const *pads, int count) {
  if(g_menu.open || !pads) return false;
  if(count > MAX_OPEN_PADS) count = MAX_OPEN_PADS;
  SDL_GameControllerUpdate();
  bool opening = false;
  for(int i = 0; i < count; i++) {
    bool both = pads[i] && SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
                SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_TOUCHPAD);
    if(!both) g_combo_latched[i] = false;
    else if(!g_combo_latched[i]) {
      g_combo_latched[i] = true;
      if(!opening) { g_menu.active_pad = i; opening = true; }
    }
  }
  return opening;
}

bool PortMenu_CheckOpen(SDL_GameController *gc) {
  if(g_menu.open || !gc) return false;
  SDL_GameControllerUpdate();
  bool both = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
              SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_TOUCHPAD);
  if(!both) { g_combo_latched[0] = false; return false; }
  if(g_combo_latched[0]) return false;
  g_combo_latched[0] = true;
  g_menu.active_pad = 0;
  return true;
}

void PortMenu_Open(void) {
  g_menu.open = true;
  g_menu.page = PAGE_MAIN;
  g_menu.player = 0;
  g_menu.row = 0;
  g_menu.capture_action = -1;
  g_menu.wait_release = false;
  g_menu.need_sync = true;
  g_menu.restart_confirm = false;
  g_menu.prev = 0;
  g_menu.status[0] = 0;
}

/* ---- menu page helpers ---- */

static void set_status(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g_menu.status, sizeof g_menu.status, fmt, ap);
  va_end(ap);
}

static bool save_tmnt_settings(void) {
  if(PortSettings_Save() != 0) {
    set_status("SETTINGS WRITE FAILED");
    return false;
  }
  return true;
}

static int cycle_int(int v, int delta, int lo, int hi) {
  int n = v + delta;
  if(n < lo) n = hi;
  if(n > hi) n = lo;
  return n;
}

static void start_page(int page) {
  g_menu.page = page;
  g_menu.row = 0;
  g_menu.wait_release = true;
  g_menu.restart_confirm = false;
  g_menu.status[0] = 0;
  if(page == PAGE_WHATSNEW) g_menu.whats_scroll = 0;
}

static void begin_controls(int player) {
  g_menu.page = PAGE_CONTROLS;
  g_menu.player = player;
  g_menu.row = 0;
  g_menu.wait_release = true;
  g_menu.status[0] = 0;
}

static void begin_capture(void) {
  g_menu.capture_action = g_menu.row;
  g_menu.page = PAGE_CAPTURE;
  g_menu.wait_release = true;
}

static void finish_capture(int value) {
  if(value != -1 && g_menu.capture_action >= 0 && g_menu.capture_action < ACTIONS) {
    g_bind[g_menu.player][g_menu.capture_action] = value;
    save_controls();
    fprintf(stderr, "[TMNT] controls: P%d %s=%s\n", g_menu.player + 1,
            kActionKeys[g_menu.capture_action], binding_label(value));
  }
  g_menu.capture_action = -1;
  g_menu.page = PAGE_CONTROLS;
  g_menu.wait_release = true;
}

static bool close_menu(void) {
  g_menu.open = false;
  save_controls();
  return true;
}

static const char *const kPageTitles[] = {
  "START MENU", "SAVE / LOAD", "VIDEO", "AUDIO", "GAMEPLAY", "UPDATES",
  "WHAT'S NEW", "PLAYER CONTROLS"
};

/* ---- page drawing ---- */

static void draw_main(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_MAIN]);
  static const char *const rows[] = {
    "RESUME GAME", "SAVE / LOAD", "PLAYER 1 CONTROLS", "PLAYER 2 CONTROLS",
    "VIDEO", "AUDIO", "GAMEPLAY", "UPDATES"
  };
  for(int i = 0; i < 8; i++) {
    int y = 42 + i * 14;
    if(g_menu.row == i) draw_highlight(y, 10);
    draw_text(rows[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
  }
  draw_text("OPTIONS = START   TOUCHPAD = SELECT", 20, 164, COL_GREEN);
  draw_text("OPEN: L3 + TOUCHPAD   REWIND: HOLD L3 + R3", 20, 178, COL_DIM);
  draw_footer("DPAD: MOVE   CROSS: SELECT   CIRCLE: RESUME");
}

static void draw_states(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_STATES]);
  char slot[16];
  snprintf(slot, sizeof slot, "%d", g_menu.slot + 1);
  static const char *const labels[] = { "SLOT", "SAVE STATE", "LOAD STATE" };
  for(int i = 0; i < 3; i++) {
    int y = 48 + i * 20;
    if(g_menu.row == i) draw_highlight(y, 11);
    draw_text(labels[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
    if(i == 0) draw_text_right(slot, PORT_MENU_WIDTH - 24, y, g_menu.row == i ? COL_SEL : COL_DIM);
  }
  draw_text("STATES SAVE THE GAME AND CURRENT SCENE.", 20, 118, COL_DIM);
  draw_text("REWIND: HOLD L3 + R3 (ABOUT 10 SECONDS).", 20, 132, COL_DIM);
  draw_status();
  draw_footer("CROSS: CHANGE   CIRCLE: BACK");
}

static void draw_video(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_VIDEO]);
  static const char *const labels[] = {
    "WIDESCREEN*", "SQUARE PIXELS*", "CRT FILTER", "SCANLINE STRENGTH",
    "INTEGER SCALING", "RESTART TITLE"
  };
  char values[6][28];
  snprintf(values[0], sizeof values[0], "%s", g_settings.widescreen ? "ON" : "OFF");
  snprintf(values[1], sizeof values[1], "%s", g_settings.square_pixels ? "398x224" : "340x224");
  snprintf(values[2], sizeof values[2], "%s",
           g_settings.crt_filter == 0 ? "OFF" : g_settings.crt_filter == 1 ? "SCANLINES" : "SOFT CRT");
  snprintf(values[3], sizeof values[3], "%d%%", g_settings.scanline_strength);
  snprintf(values[4], sizeof values[4], "%s%s", g_settings.integer_scale ? "ON" : "OFF",
           g_settings.integer_scale && !g_settings.square_pixels ? " (SQUARE)" : "");
  snprintf(values[5], sizeof values[5], "%s", "");
  for(int i = 0; i < 6; i++) {
    int y = 40 + i * 16;
    if(g_menu.row == i) draw_highlight(y, 11);
    draw_text(labels[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
    draw_text_right(values[i], PORT_MENU_WIDTH - 24, y, g_menu.row == i ? COL_SEL : COL_DIM);
  }
  draw_text("* NEXT LAUNCH. RESTART TITLE APPLIES IT NOW.", 20, 136, COL_WARN);
  draw_text("INTEGER SCALING NEEDS SQUARE PIXELS.", 20, 150, COL_DIM);
  draw_text("HDR OFF: PS5 TONE MAPS THE SDR 4K PICTURE.", 20, 164, COL_DIM);
  draw_status();
  draw_footer("CROSS/LEFT/RIGHT: CHANGE   CIRCLE: BACK");
}

static void draw_audio(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_AUDIO]);
  char value[16];
  snprintf(value, sizeof value, "%d%%", g_settings.volume);
  int y = 54;
  if(g_menu.row == 0) draw_highlight(y, 11);
  draw_text("VOLUME", 20, y, g_menu.row == 0 ? COL_SEL : COL_TEXT);
  draw_text_right(value, PORT_MENU_WIDTH - 24, y, g_menu.row == 0 ? COL_SEL : COL_DIM);
  draw_text("THE ORIGINAL GAME AUDIO, MIXED ON THE PS5.", 20, 110, COL_DIM);
  draw_text("CHANGES ARE LIVE AND SAVED TO tmnt.ini.", 20, 124, COL_DIM);
  draw_status();
  draw_footer("LEFT/RIGHT: ADJUST   CIRCLE: BACK");
}

static void draw_gameplay(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_GAMEPLAY]);
  static const char *const labels[] = { "RUMBLE", "REWIND", "ADAPTIVE TRIGGERS", "START SCENE" };
  char values[4][24];
  snprintf(values[0], sizeof values[0], "%s", g_settings.rumble ? "ON" : "OFF");
  snprintf(values[1], sizeof values[1], "%s", g_settings.rewind ? "ON" : "OFF");
  snprintf(values[2], sizeof values[2], "%s", g_settings.adaptive_triggers ? "ON" : "OFF");
  if(g_settings.start_scene <= 0) snprintf(values[3], sizeof values[3], "OFF");
  else snprintf(values[3], sizeof values[3], "%d", g_settings.start_scene);
  for(int i = 0; i < 4; i++) {
    int y = 48 + i * 20;
    if(g_menu.row == i) draw_highlight(y, 11);
    draw_text(labels[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
    draw_text_right(values[i], PORT_MENU_WIDTH - 24, y, g_menu.row == i ? COL_SEL : COL_DIM);
  }
  draw_text("START SCENE: APPLIED AT TURTLE SELECT.", 20, 134, COL_DIM);
  draw_text("REWIND: HOLD L3+R3.  RUMBLE USES DUALSENSE.", 20, 148, COL_DIM);
  draw_status();
  draw_footer("CROSS/LEFT/RIGHT: CHANGE   CIRCLE: BACK");
}

static void draw_updates(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_UPDATES]);
  static const char *const labels[] = { "AUTO-UPDATES", "CHECK FOR UPDATES", "WHAT'S NEW" };
  char auto_value[32];
  snprintf(auto_value, sizeof auto_value, "%s", g_settings.auto_update ? "ON" : "OFF");
  for(int i = 0; i < 3; i++) {
    int y = 48 + i * 20;
    if(g_menu.row == i) draw_highlight(y, 11);
    draw_text(labels[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
    if(i == 0) draw_text_right(auto_value, PORT_MENU_WIDTH - 24, y, g_menu.row == i ? COL_SEL : COL_DIM);
  }
  const char *status = g_host && g_host->update_status ? g_host->update_status() : NULL;
  if(status && *status) {
    /* The updater's status is kept to one short line. */
    char buf[48];
    snprintf(buf, sizeof buf, "%.46s", status);
    draw_text(buf, 20, 128, COL_GREEN);
  } else {
    draw_text("UPDATE STATUS: NOT CHECKED THIS LAUNCH", 20, 128, COL_DIM);
  }
  draw_text("AUTO-UPDATES ARE CHECKED AT THE NEXT LAUNCH.", 20, 154, COL_DIM);
  draw_text("CHECK NOW RUNS THE SIGNED GITHUB UPDATE.", 20, 168, COL_DIM);
  draw_text("HOME-SCREEN ART MAY NEED A LOADER RE-REGISTER.", 20, 182, COL_WARN);
  draw_status();
  draw_footer("CROSS: SELECT   CIRCLE: BACK");
}

static int count_lines(const char *text) {
  if(!text || !*text) return 0;
  int n = 1;
  for(const char *p = text; *p; p++) if(*p == '\n') n++;
  return n;
}

static void draw_whatsnew(void) {
  draw_background();
  draw_header(kPageTitles[PAGE_WHATSNEW]);
  const char *text = g_host && g_host->whats_new ? g_host->whats_new() : NULL;
  if(!text || !*text) {
    draw_text("NO RELEASE NOTES IN THIS BUILD.", 20, 50, COL_DIM);
  } else {
    int line = 0, draw_line = 0;
    const char *p = text;
    while(*p) {
      const char *e = strchr(p, '\n');
      int len = e ? (int)(e - p) : (int)strlen(p);
      if(len > 46) len = 46;
      if(line >= g_menu.whats_scroll && draw_line < 13) {
        char buf[48];
        memcpy(buf, p, (size_t)len);
        buf[len] = 0;
        draw_text(buf, 12, 40 + draw_line * 12, COL_TEXT);
        draw_line++;
      }
      line++;
      if(!e) break;
      p = e + 1;
    }
  }
  draw_footer("DPAD: SCROLL   CIRCLE: BACK");
}

static void draw_controls(void) {
  draw_background();
  char title[40];
  snprintf(title, sizeof title, "PLAYER %d CONTROLS", g_menu.player + 1);
  draw_header(title);
  int count = ACTIONS + 1;
  for(int i = 0; i < count; i++) {
    int y = 39 + i * 11;
    bool selected = g_menu.row == i;
    if(selected) draw_highlight(y, 10);
    if(i < ACTIONS) {
      draw_text(kActionLabels[i], 20, y, selected ? COL_SEL : COL_TEXT);
      draw_binding(g_bind[g_menu.player][i], PORT_MENU_WIDTH - 24, y, selected ? COL_SEL : COL_DIM);
    } else {
      draw_text("RESET TO DEFAULTS", 20, y, selected ? COL_SEL : COL_WARN);
    }
  }
  if(g_menu.page == PAGE_CAPTURE) {
    char prompt[64];
    snprintf(prompt, sizeof prompt, "PRESS A BUTTON FOR %s", kActionLabels[g_menu.capture_action]);
    draw_text(prompt, 10, PORT_MENU_HEIGHT - 25, COL_YELLOW);
    draw_text("OPTIONS+TOUCHPAD: CANCEL", 10, PORT_MENU_HEIGHT - 13, COL_DIM);
  } else {
    draw_status();
    draw_footer("CROSS: CHANGE   CIRCLE: BACK   DPAD: MOVE");
  }
}

static void draw_menu(void) {
  switch(g_menu.page) {
  case PAGE_MAIN: draw_main(); break;
  case PAGE_STATES: draw_states(); break;
  case PAGE_VIDEO: draw_video(); break;
  case PAGE_AUDIO: draw_audio(); break;
  case PAGE_GAMEPLAY: draw_gameplay(); break;
  case PAGE_UPDATES: draw_updates(); break;
  case PAGE_WHATSNEW: draw_whatsnew(); break;
  case PAGE_CONTROLS: case PAGE_CAPTURE: draw_controls(); break;
  default: draw_main(); break;
  }
}

/* ---- input ---- */

static uint32_t read_buttons(SDL_GameController *gc) {
  uint32_t mask = 0;
  if(!gc) return 0;
  SDL_GameControllerUpdate();
  for(int i = 0; i < NBUTTONS; i++)
    if(binding_down(gc, kButtons[i].value)) mask |= 1u << kButtons[i].bit;
  return mask;
}

static uint32_t bindable_mask(void) {
  static uint32_t mask;
  if(!mask) for(int i = 0; i < NBUTTONS; i++) mask |= 1u << kButtons[i].bit;
  return mask;
}

static void adjust_value(int page, int row, int delta) {
  switch(page) {
  case PAGE_STATES:
    if(row == 0) g_menu.slot = (g_menu.slot + delta + 4) % 4;
    break;
  case PAGE_VIDEO:
    if(row == 0) g_settings.widescreen = !g_settings.widescreen;
    else if(row == 1) g_settings.square_pixels = !g_settings.square_pixels;
    else if(row == 2) g_settings.crt_filter = cycle_int(g_settings.crt_filter, delta, 0, 2);
    else if(row == 3) {
      int step = delta > 0 ? 5 : -5;
      g_settings.scanline_strength += step;
      if(g_settings.scanline_strength < 0) g_settings.scanline_strength = 0;
      if(g_settings.scanline_strength > 100) g_settings.scanline_strength = 100;
    }
    else if(row == 4) g_settings.integer_scale = !g_settings.integer_scale;
    save_tmnt_settings();
    break;
  case PAGE_AUDIO: {
    int step = delta > 0 ? 5 : -5;
    g_settings.volume += step;
    if(g_settings.volume < 0) g_settings.volume = 0;
    if(g_settings.volume > 100) g_settings.volume = 100;
    save_tmnt_settings();
    break;
  }
  case PAGE_GAMEPLAY:
    if(row == 0) g_settings.rumble = !g_settings.rumble;
    else if(row == 1) g_settings.rewind = !g_settings.rewind;
    else if(row == 2) g_settings.adaptive_triggers = !g_settings.adaptive_triggers;
    else if(row == 3) g_settings.start_scene = cycle_int(g_settings.start_scene, delta, 0, 10);
    save_tmnt_settings();
    break;
  case PAGE_UPDATES:
    if(row == 0) { g_settings.auto_update = !g_settings.auto_update; save_tmnt_settings(); }
    break;
  default: break;
  }
}

static int page_rows(int page) {
  switch(page) {
  case PAGE_MAIN: return 8;
  case PAGE_STATES: return 3;
  case PAGE_VIDEO: return 6;
  case PAGE_AUDIO: return 1;
  case PAGE_GAMEPLAY: return 4;
  case PAGE_UPDATES: return 3;
  case PAGE_CONTROLS: return ACTIONS + 1;
  case PAGE_WHATSNEW: return 0;
  default: return 0;
  }
}

static bool close_menu(void);

static void activate_row(void) {
  switch(g_menu.page) {
  case PAGE_MAIN:
    switch(g_menu.row) {
    case 0: close_menu(); break;
    case 1: start_page(PAGE_STATES); break;
    case 2: begin_controls(0); break;
    case 3: begin_controls(1); break;
    case 4: start_page(PAGE_VIDEO); break;
    case 5: start_page(PAGE_AUDIO); break;
    case 6: start_page(PAGE_GAMEPLAY); break;
    case 7: start_page(PAGE_UPDATES); break;
    }
    break;
  case PAGE_STATES:
    if(g_menu.row == 0) adjust_value(PAGE_STATES, 0, 1);
    else if(g_menu.row == 1) {
      bool ok = g_host && g_host->save_state && g_host->save_state(g_menu.slot);
      set_status(ok ? "STATE %d SAVED" : "STATE %d SAVE FAILED", g_menu.slot + 1);
    } else if(g_menu.row == 2) {
      bool ok = g_host && g_host->load_state && g_host->load_state(g_menu.slot);
      set_status(ok ? "STATE %d LOADED" : "STATE %d NOT FOUND", g_menu.slot + 1);
    }
    break;
  case PAGE_CONTROLS:
    if(g_menu.row < ACTIONS) begin_capture();
    else {
      reset_player(g_menu.player);
      save_controls();
      fprintf(stderr, "[TMNT] controls: P%d reset to defaults\n", g_menu.player + 1);
      set_status("DEFAULTS RESTORED");
    }
    break;
  case PAGE_VIDEO:
    if(g_menu.row == 5) {
      if(g_menu.restart_confirm) {
        g_menu.restart_confirm = false;
        if(!g_host || !g_host->restart_title) set_status("RESTART UNAVAILABLE");
        else if(g_host->restart_title()) set_status("RESTARTING...");
        else set_status("RESTART FAILED");
      } else if(g_host && g_host->restart_title) {
        g_menu.restart_confirm = true;
        set_status("PRESS CROSS AGAIN TO RESTART");
      } else {
        set_status("RESTART UNAVAILABLE");
      }
    } else {
      adjust_value(PAGE_VIDEO, g_menu.row, 1);
    }
    break;
  case PAGE_AUDIO:
  case PAGE_GAMEPLAY:
    adjust_value(g_menu.page, g_menu.row, 1);
    break;
  case PAGE_UPDATES:
    if(g_menu.row == 0) adjust_value(PAGE_UPDATES, 0, 1);
    else if(g_menu.row == 1) {
      if(g_host && g_host->check_updates) {
        g_host->check_updates();
        set_status("UPDATE CHECK STARTED");
      } else set_status("UPDATE CHECK UNAVAILABLE");
    } else if(g_menu.row == 2) start_page(PAGE_WHATSNEW);
    break;
  default: break;
  }
}

bool PortMenu_Update(SDL_GameController *gc) {
  if(!g_menu.open) return false;
  uint32_t now = read_buttons(gc);
  if(g_menu.need_sync) {
    g_menu.need_sync = false;
    g_menu.prev = now;
    draw_menu();
    return false;
  }
  uint32_t pressed = now & ~g_menu.prev;
  if(pressed && !(pressed & (1u << SDL_CONTROLLER_BUTTON_A)))
    g_menu.restart_confirm = false;
  if(g_menu.wait_release) {
    if((now & bindable_mask()) == 0) g_menu.wait_release = false;
    g_menu.prev = now;
    draw_menu();
    return false;
  }

  bool close = false;
  if(g_menu.page == PAGE_CAPTURE) {
    uint32_t opt = 1u << SDL_CONTROLLER_BUTTON_START;
    uint32_t tp = 1u << SDL_CONTROLLER_BUTTON_TOUCHPAD;
    bool cancel = (now & (opt | tp)) == (opt | tp) && (g_menu.prev & (opt | tp)) != (opt | tp);
    if(cancel) finish_capture(-1);
    else if(pressed & bindable_mask()) {
      for(int i = 0; i < NBUTTONS; i++)
        if(pressed & (1u << kButtons[i].bit)) { finish_capture(kButtons[i].value); break; }
    }
  } else if(g_menu.page == PAGE_WHATSNEW) {
    const char *text = g_host && g_host->whats_new ? g_host->whats_new() : NULL;
    int lines = count_lines(text);
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP))
      g_menu.whats_scroll = g_menu.whats_scroll > 0 ? g_menu.whats_scroll - 1 : 0;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN)) {
      int max = lines > 13 ? lines - 13 : 0;
      if(g_menu.whats_scroll < max) g_menu.whats_scroll++;
    }
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_B)) {
      g_menu.page = PAGE_UPDATES;
      g_menu.row = 2;
      g_menu.wait_release = true;
    }
  } else {
    int rows = page_rows(g_menu.page);
    if(rows > 0) {
      if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP))
        g_menu.row = (g_menu.row + rows - 1) % rows;
      if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN))
        g_menu.row = (g_menu.row + 1) % rows;
    }
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT))
      adjust_value(g_menu.page, g_menu.row, -1);
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
      adjust_value(g_menu.page, g_menu.row, 1);
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_A)) activate_row();
    else if(pressed & (1u << SDL_CONTROLLER_BUTTON_B)) {
      if(g_menu.page == PAGE_MAIN) close = close_menu();
      else { g_menu.page = PAGE_MAIN; g_menu.row = 0; g_menu.wait_release = true; g_menu.status[0] = 0; }
    }
  }

  g_menu.prev = now;
  draw_menu();
  return close;
}

const uint32_t *PortMenu_Frame(void) { return g_frame; }
