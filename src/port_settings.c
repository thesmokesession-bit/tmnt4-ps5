/* Settings shared by the title and its START MENU.  tmnt.ini stays the
 * single settings file; the menu rewrites it when a value changes. */
#include "port_settings.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef TMNT_APP_DIR
#define TMNT_APP_DIR "/app0"
#endif
#define SETTINGS_PATH TMNT_APP_DIR "/tmnt.ini"
#define SETTINGS_TMP  TMNT_APP_DIR "/tmnt.ini.tmp"

PortSettings g_settings;

void PortSettings_Default(void) {
  memset(&g_settings, 0, sizeof g_settings);
  g_settings.widescreen = 1;
  g_settings.square_pixels = 0;
  g_settings.integer_scale = 0;
  g_settings.volume = 80;
  g_settings.auto_update = 1;
  g_settings.auto_test = 0;
  g_settings.crt_filter = 0;
  g_settings.scanline_strength = 50;
  g_settings.rumble = 1;
  g_settings.rewind = 1;
  g_settings.adaptive_triggers = 1;
  g_settings.start_scene = 0;
}

static int clamp_int(const char *value, int def, int lo, int hi) {
  char *end = NULL;
  long v = strtol(value, &end, 10);
  if(end == value || v < lo || v > hi) return def;
  return (int)v;
}

void PortSettings_Load(void) {
  PortSettings_Default();
  FILE *f = fopen(SETTINGS_PATH, "r");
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
    if(!strcmp(key, "Widescreen")) g_settings.widescreen = clamp_int(val, g_settings.widescreen, 0, 1);
    else if(!strcmp(key, "SquarePixels")) g_settings.square_pixels = clamp_int(val, g_settings.square_pixels, 0, 1);
    else if(!strcmp(key, "IntegerScale")) g_settings.integer_scale = clamp_int(val, g_settings.integer_scale, 0, 1);
    else if(!strcmp(key, "Volume")) g_settings.volume = clamp_int(val, g_settings.volume, 0, 100);
    else if(!strcmp(key, "AutoTest")) g_settings.auto_test = clamp_int(val, g_settings.auto_test, 0, 1);
    else if(!strcmp(key, "AutoUpdate")) g_settings.auto_update = clamp_int(val, g_settings.auto_update, 0, 1);
    else if(!strcmp(key, "CrtFilter")) g_settings.crt_filter = clamp_int(val, g_settings.crt_filter, 0, 2);
    else if(!strcmp(key, "ScanlineStrength")) g_settings.scanline_strength = clamp_int(val, g_settings.scanline_strength, 0, 100);
    else if(!strcmp(key, "Rumble")) g_settings.rumble = clamp_int(val, g_settings.rumble, 0, 1);
    else if(!strcmp(key, "Rewind")) g_settings.rewind = clamp_int(val, g_settings.rewind, 0, 1);
    else if(!strcmp(key, "AdaptiveTriggers")) g_settings.adaptive_triggers = clamp_int(val, g_settings.adaptive_triggers, 0, 1);
    else if(!strcmp(key, "StartScene")) g_settings.start_scene = clamp_int(val, g_settings.start_scene, 0, 10);
  }
  fclose(f);
}

static int write_settings(const char *path) {
  FILE *f = fopen(path, "w");
  if(!f) return -1;
  fprintf(f,
    "# Teenage Mutant Ninja Turtles IV: Turtles in Time - PS5 port settings\n"
    "# The START MENU (L3+Touchpad) edits these.  Manual edits take effect at\n"
    "# the next launch unless noted otherwise.\n"
    "\n"
    "# True 16:9 gameplay in scenes (1) or original 4:3 (0).  Next launch.\n"
    "Widescreen = %d\n"
    "\n"
    "# 0 = original SNES 7:6 pixel shape (340x224); 1 = square pixels (398x224).\n"
    "# Width is patched into the ROM at launch, so a change needs a restart.\n"
    "SquarePixels = %d\n"
    "\n"
    "# 1 = integer-scaled presentation for square-pixel wide scenes (needs a\n"
    "# 398x224 launch, so set SquarePixels=1 and restart).\n"
    "IntegerScale = %d\n"
    "\n"
    "# Volume: 0..100\n"
    "Volume = %d\n"
    "\n"
    "# 1 = check GitHub once at startup and install a newer signed release for\n"
    "# the next launch; 0 = off.\n"
    "AutoUpdate = %d\n"
    "\n"
    "# 0 = off, 1 = scanlines, 2 = soft CRT look plus scanlines.\n"
    "CrtFilter = %d\n"
    "# Scanline darkness, 0..100.\n"
    "ScanlineStrength = %d\n"
    "\n"
    "# DualSense vibration, the L3+R3 rewind ring, and L2/R2 resistance.\n"
    "Rumble = %d\n"
    "Rewind = %d\n"
    "AdaptiveTriggers = %d\n"
    "\n"
    "# Start a new game at scene 1..10 at the turtle-select screen; 0 = normal.\n"
    "StartScene = %d\n"
    "\n"
    "# Development input sequence.  Leave 0 for normal play.\n"
    "AutoTest = %d\n",
    g_settings.widescreen ? 1 : 0,
    g_settings.square_pixels ? 1 : 0,
    g_settings.integer_scale ? 1 : 0,
    g_settings.volume,
    g_settings.auto_update ? 1 : 0,
    g_settings.crt_filter,
    g_settings.scanline_strength,
    g_settings.rumble ? 1 : 0,
    g_settings.rewind ? 1 : 0,
    g_settings.adaptive_triggers ? 1 : 0,
    g_settings.start_scene,
    g_settings.auto_test ? 1 : 0);
  bool ok = fflush(f) == 0;
  if(ok) ok = fclose(f) == 0;
  else fclose(f);
  return ok ? 0 : -1;
}

int PortSettings_Save(void) {
  int rc = write_settings(SETTINGS_TMP);
  if(rc != 0) {
    fprintf(stderr, "[TMNT] settings: cannot write %s: %s\n", SETTINGS_TMP, strerror(errno));
    remove(SETTINGS_TMP);
    return -1;
  }
  if(rename(SETTINGS_TMP, SETTINGS_PATH) != 0) {
    fprintf(stderr, "[TMNT] settings: cannot replace %s: %s\n", SETTINGS_PATH, strerror(errno));
    remove(SETTINGS_TMP);
    return -1;
  }
  return 0;
}
