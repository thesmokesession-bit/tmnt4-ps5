#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H

#include <stdbool.h>

/* Values written by the START MENU and read by the title at launch. */
typedef struct {
  int widescreen;          /* 1 = true wide scenes; 0 = 4:3 (next launch) */
  int square_pixels;       /* 1 = 398x224 square pixels; 0 = 340x224 (next launch) */
  int integer_scale;       /* integer presentation (square-pixel wide scenes) */
  int volume;              /* 0..100 */
  int auto_update;         /* check GitHub once at startup */
  int auto_test;           /* development aid only */
  int crt_filter;          /* 0 off, 1 scanlines, 2 soft CRT + scanlines */
  int scanline_strength;   /* 0..100 */
  int rumble;              /* DualSense vibration */
  int rewind;              /* L3+R3 snapshot rewind */
  int adaptive_triggers;   /* DualSense L2/R2 resistance */
  int start_scene;         /* 0 off, 1..10 at turtle select */
} PortSettings;

extern PortSettings g_settings;

void PortSettings_Default(void);
void PortSettings_Load(void);
int PortSettings_Save(void);

#endif
