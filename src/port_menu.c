/* Start/settings menu and remappable controller bindings for the PS5 port.
 *
 * The menu draws its own 398x224 (square-pixel, 16:9) picture instead of
 * using the SNES frame.  It is opened with L3+Touchpad so the game's normal
 * Start and Select stay on Options and the touchpad.  Bindings are stored in
 * controls.ini next to eboot.bin and are read again on the next launch.
 */
#include "port_menu.h"
#include "font8x8_basic.h"

#include <ctype.h>
#include <errno.h>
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
  int button;
  const char *key;
  const char *label;
} BindButton;

/* Physical buttons offered by the remap page.  The native PS5 SDL driver does
 * not expose a menu/back button, so the Create button is not listed. */
static const BindButton kButtons[] = {
  { SDL_CONTROLLER_BUTTON_A, "CROSS", "CROSS" },
  { SDL_CONTROLLER_BUTTON_B, "CIRCLE", "CIRCLE" },
  { SDL_CONTROLLER_BUTTON_X, "SQUARE", "SQUARE" },
  { SDL_CONTROLLER_BUTTON_Y, "TRIANGLE", "TRIANGLE" },
  { SDL_CONTROLLER_BUTTON_START, "OPTIONS", "OPTIONS" },
  { SDL_CONTROLLER_BUTTON_TOUCHPAD, "TOUCHPAD", "TOUCHPAD" },
  { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, "L1", "L1" },
  { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, "R1", "R1" },
  { SDL_CONTROLLER_BUTTON_LEFTSTICK, "L3", "L3" },
  { SDL_CONTROLLER_BUTTON_RIGHTSTICK, "R3", "R3" },
  { SDL_CONTROLLER_BUTTON_DPAD_UP, "DPAD_UP", "D-UP" },
  { SDL_CONTROLLER_BUTTON_DPAD_DOWN, "DPAD_DOWN", "D-DOWN" },
  { SDL_CONTROLLER_BUTTON_DPAD_LEFT, "DPAD_LEFT", "D-LEFT" },
  { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, "DPAD_RIGHT", "D-RIGHT" },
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

enum { PAGE_MAIN, PAGE_CONTROLS, PAGE_CAPTURE };
static struct {
  bool open;
  int page;
  int player;
  int row;
  int capture_action;
  bool wait_release;
  bool need_sync;
  uint32_t prev;
  bool combo_latched;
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

static void draw_char(char c, int x, int y, uint32_t color) {
  unsigned char u = (unsigned char)c;
  if(u >= 128) return;
  for(int row = 0; row < 8; row++) {
    unsigned bits = font8x8_basic[u][row];
    for(int col = 0; col < 8; col++) {
      if(bits & (1u << col)) {
        int px = x + col, py = y + row;
        if(px >= 0 && px < PORT_MENU_WIDTH && py >= 0 && py < PORT_MENU_HEIGHT)
          g_frame[py * PORT_MENU_WIDTH + px] = color;
      }
    }
  }
}

static int text_width(const char *text) { return (int)strlen(text) * 8; }

static void draw_text(const char *text, int x, int y, uint32_t color) {
  for(const char *p = text; *p; p++, x += 8) draw_char(*p, x, y, color);
}

static void draw_text_right(const char *text, int right, int y, uint32_t color) {
  draw_text(text, right - text_width(text), y, color);
}

/* Simple 0..15 column dark-blue backdrop; the menu is intentionally not
 * overlaid on the SNES picture.  It is a clean 16:9 panel. */
static const uint32_t COL_BG    = 0x081522;
static const uint32_t COL_BAR   = 0x112a3d;
static const uint32_t COL_LINE  = 0x2f7354;
static const uint32_t COL_GREEN = 0x79dc7f;
static const uint32_t COL_YELLOW= 0xffd166;
static const uint32_t COL_TEXT  = 0xe8eef2;
static const uint32_t COL_DIM   = 0x8aabc0;
static const uint32_t COL_SEL   = 0xfff1a6;
static const uint32_t COL_SELBAR= 0x1b4663;
static const uint32_t COL_WARN  = 0xffb36b;

static void draw_background(void) {
  fill_rect(0, 0, PORT_MENU_WIDTH, PORT_MENU_HEIGHT, COL_BG);
  fill_rect(0, 0, PORT_MENU_WIDTH, 9, COL_BAR);
  fill_rect(0, 34, PORT_MENU_WIDTH, 1, COL_LINE);
  fill_rect(0, PORT_MENU_HEIGHT - 26, PORT_MENU_WIDTH, 1, COL_LINE);
  /* A small green corner mark. */
  fill_rect(8, 8, 3, 6, COL_GREEN);
}

static void draw_header(const char *page_title) {
  draw_text("TURTLES IN TIME", 18, 7, COL_GREEN);
  char ver[40];
  snprintf(ver, sizeof ver, "V%s", g_version);
  draw_text_right(ver, PORT_MENU_WIDTH - 10, 7, COL_DIM);
  draw_text(page_title, 18, 20, COL_YELLOW);
}

static const char *binding_label(int button) {
  for(int i = 0; i < NBUTTONS; i++)
    if(kButtons[i].button == button) return kButtons[i].label;
  return "?";
}

static void draw_highlight(int y, int h) {
  fill_rect(8, y - 2, PORT_MENU_WIDTH - 16, h, COL_SELBAR);
}

static void draw_footer(const char *text) {
  draw_text(text, 10, PORT_MENU_HEIGHT - 13, COL_DIM);
}

/* ---- bindings ---- */

static const BindButton *find_button_by_button(int button) {
  for(int i = 0; i < NBUTTONS; i++)
    if(kButtons[i].button == button) return &kButtons[i];
  return NULL;
}

static const BindButton *find_button_by_name(const char *name) {
  for(int i = 0; i < NBUTTONS; i++)
    if(strcasecmp(kButtons[i].key, name) == 0 || strcasecmp(kButtons[i].label, name) == 0)
      return &kButtons[i];
  return NULL;
}

static void reset_player(int player) {
  memcpy(g_bind[player], kDefaults, sizeof kDefaults);
}

static void reset_all(void) {
  for(int p = 0; p < PLAYERS; p++) reset_player(p);
}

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
    char *key = p;
    char *val = eq + 1;
    char *ke = eq - 1;
    while(ke >= key && isspace((unsigned char)*ke)) *ke-- = '\0';
    while(*val && isspace((unsigned char)*val)) val++;
    char *ve = val + strlen(val);
    while(ve > val && isspace((unsigned char)ve[-1])) *--ve = '\0';
    for(int player = 0; player < PLAYERS; player++) {
      for(int a = 0; a < ACTIONS; a++) {
        char full[64];
        snprintf(full, sizeof full, "P%d_%s", player + 1, kActionKeys[a]);
        if(strcasecmp(key, full) == 0) {
          const BindButton *b = find_button_by_name(val);
          if(b) { g_bind[player][a] = b->button; loaded = true; }
        }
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
  fprintf(f, "# Values: CROSS CIRCLE SQUARE TRIANGLE OPTIONS TOUCHPAD L1 R1 L3 R3\n");
  fprintf(f, "#         DPAD_UP DPAD_DOWN DPAD_LEFT DPAD_RIGHT\n");
  for(int player = 0; player < PLAYERS; player++) {
    for(int a = 0; a < ACTIONS; a++) {
      const BindButton *b = find_button_by_button(g_bind[player][a]);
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
    for(int a = 0; a < ACTIONS; a++)
      fprintf(stderr, " %s=%s", kActionKeys[a], binding_label(g_bind[p][a]));
    fprintf(stderr, "\n");
  }
  fprintf(stderr, "[TMNT] controls: %s\n", g_controls_loaded ? "loaded controls.ini" : "using defaults");
}

void PortMenu_Init(const char *version) {
  if(version && *version) snprintf(g_version, sizeof g_version, "%s", version);
  reset_all();
  g_controls_loaded = load_controls();
  memset(&g_menu, 0, sizeof g_menu);
  g_menu.combo_latched = false;
  log_bindings();
}

bool PortMenu_IsOpen(void) { return g_menu.open; }

uint16_t PortMenu_ReadGamepad(SDL_GameController *gc, int player) {
  uint16_t s = 0;
  if(!gc) return 0;
  if(player < 0 || player >= PLAYERS) player = 0;
  SDL_GameControllerUpdate();
  for(int a = 0; a < ACTIONS; a++)
    if(SDL_GameControllerGetButton(gc, g_bind[player][a])) s |= (uint16_t)(1u << a);
  /* The left stick is an additional, fixed movement input. */
  int x = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX);
  int y = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY);
  if(x < -16000) s |= 1u << 6;
  if(x > 16000) s |= 1u << 7;
  if(y < -16000) s |= 1u << 4;
  if(y > 16000) s |= 1u << 5;
  return s;
}

bool PortMenu_CheckOpen(SDL_GameController *gc) {
  if(g_menu.open || !gc) return false;
  SDL_GameControllerUpdate();
  bool both = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
              SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_TOUCHPAD);
  if(!both) { g_menu.combo_latched = false; return false; }
  if(g_menu.combo_latched) return false;
  g_menu.combo_latched = true;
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
  g_menu.prev = 0;
}

/* ---- menu input and drawing ---- */

static uint32_t read_buttons(SDL_GameController *gc) {
  uint32_t mask = 0;
  if(!gc) return 0;
  SDL_GameControllerUpdate();
  for(int i = 0; i < NBUTTONS; i++)
    if(SDL_GameControllerGetButton(gc, kButtons[i].button)) mask |= 1u << kButtons[i].button;
  return mask;
}

static uint32_t bindable_mask(void) {
  static uint32_t mask;
  if(!mask) for(int i = 0; i < NBUTTONS; i++) mask |= 1u << kButtons[i].button;
  return mask;
}

static void draw_main(void) {
  draw_background();
  draw_header("START MENU");
  static const char *const rows[] = { "RESUME GAME", "PLAYER 1 CONTROLS", "PLAYER 2 CONTROLS" };
  for(int i = 0; i < 3; i++) {
    int y = 46 + i * 18;
    if(g_menu.row == i) draw_highlight(y, 10);
    draw_text(rows[i], 20, y, g_menu.row == i ? COL_SEL : COL_TEXT);
  }
  draw_text("DEFAULTS: OPTIONS = START  TOUCHPAD = SELECT", 20, 112, COL_GREEN);
  draw_text("LEFT STICK ALSO MOVES", 20, 126, COL_DIM);
  draw_text("OPEN MENU: L3 + TOUCHPAD", 20, 140, COL_DIM);
  draw_footer("DPAD: MOVE   CROSS: SELECT   CIRCLE: RESUME");
}

static void draw_controls(void) {
  draw_background();
  char title[40];
  snprintf(title, sizeof title, "PLAYER %d CONTROLS", g_menu.player + 1);
  draw_header(title);
  int count = ACTIONS + 1;
  for(int i = 0; i < count; i++) {
    int y = 40 + i * 11;
    bool selected = g_menu.row == i;
    if(selected) draw_highlight(y, 10);
    if(i < ACTIONS) {
      draw_text(kActionLabels[i], 20, y, selected ? COL_SEL : COL_TEXT);
      draw_text_right(binding_label(g_bind[g_menu.player][i]), PORT_MENU_WIDTH - 24, y,
                      selected ? COL_SEL : COL_DIM);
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
    draw_footer("CROSS: CHANGE   CIRCLE: BACK   DPAD: MOVE");
  }
}

static void draw_menu(void) {
  if(g_menu.page == PAGE_MAIN) draw_main();
  else draw_controls();
}

static void begin_controls(int player) {
  g_menu.page = PAGE_CONTROLS;
  g_menu.player = player;
  g_menu.row = 0;
  g_menu.wait_release = true;
}

static void begin_capture(void) {
  g_menu.capture_action = g_menu.row;
  g_menu.page = PAGE_CAPTURE;
  g_menu.wait_release = true;
}

static void finish_capture(int button) {
  if(button >= 0 && g_menu.capture_action >= 0 && g_menu.capture_action < ACTIONS) {
    g_bind[g_menu.player][g_menu.capture_action] = button;
    save_controls();
    fprintf(stderr, "[TMNT] controls: P%d %s=%s\n", g_menu.player + 1,
            kActionKeys[g_menu.capture_action], binding_label(button));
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
    if(cancel) {
      finish_capture(-1);
    } else if(pressed & bindable_mask()) {
      for(int i = 0; i < NBUTTONS; i++) {
        if(pressed & (1u << kButtons[i].button)) {
          finish_capture(kButtons[i].button);
          break;
        }
      }
    }
  } else if(g_menu.page == PAGE_MAIN) {
    static const int rows = 3;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP))
      g_menu.row = (g_menu.row + rows - 1) % rows;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN))
      g_menu.row = (g_menu.row + 1) % rows;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_A)) {
      if(g_menu.row == 0) close = close_menu();
      else begin_controls(g_menu.row - 1);
    } else if(pressed & (1u << SDL_CONTROLLER_BUTTON_B)) {
      close = close_menu();
    }
  } else {
    static const int rows = ACTIONS + 1;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP))
      g_menu.row = (g_menu.row + rows - 1) % rows;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN))
      g_menu.row = (g_menu.row + 1) % rows;
    if(pressed & (1u << SDL_CONTROLLER_BUTTON_A)) {
      if(g_menu.row < ACTIONS) begin_capture();
      else {
        reset_player(g_menu.player);
        save_controls();
        fprintf(stderr, "[TMNT] controls: P%d reset to defaults\n", g_menu.player + 1);
        g_menu.wait_release = true;
      }
    } else if(pressed & (1u << SDL_CONTROLLER_BUTTON_B)) {
      g_menu.page = PAGE_MAIN;
      g_menu.row = 0;
      g_menu.wait_release = true;
    }
  }

  g_menu.prev = now;
  draw_menu();
  return close;
}

const uint32_t *PortMenu_Frame(void) { return g_frame; }
