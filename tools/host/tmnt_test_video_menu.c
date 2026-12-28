/* Host test for the Video page: integer scaling, square-pixel flag and the
 * two-step restart action.  No PS5 or real controller required. */
#include <stdio.h>
#include <string.h>
#include "port_menu.h"
#include "port_settings.h"

struct SDL_GameController { unsigned buttons[32]; short axes[8]; };
static struct SDL_GameController pad;
static int restart_calls;

void SDL_GameControllerUpdate(void) {}
Uint8 SDL_GameControllerGetButton(SDL_GameController *gc, int b) { return gc && b >= 0 && b < 32 ? (gc->buttons[b] != 0) : 0; }
Sint16 SDL_GameControllerGetAxis(SDL_GameController *gc, int a) { return gc && a >= 0 && a < 8 ? gc->axes[a] : 0; }

static bool fake_restart_title(void) { restart_calls++; return false; }

static void sync_menu(void) { pad.buttons[0] = 0; PortMenu_Update(&pad); }
static void tap(int button) {
  pad.buttons[button] = 1;
  PortMenu_Update(&pad);
  pad.buttons[button] = 0;
  PortMenu_Update(&pad);
}

int main(void) {
  PortSettings_Default();
  PortMenu_Init("test");
  PortMenuHost host; memset(&host, 0, sizeof host);
  host.restart_title = fake_restart_title;
  PortMenu_SetHost(&host);
  PortMenu_Open();
  sync_menu();
  for(int i = 0; i < 4; i++) tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);  /* Video */
  tap(SDL_CONTROLLER_BUTTON_A);
  tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);                            /* Square pixels */
  tap(SDL_CONTROLLER_BUTTON_A);
  for(int i = 0; i < 3; i++) tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);  /* Integer */
  tap(SDL_CONTROLLER_BUTTON_A);
  tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);                            /* Restart */
  tap(SDL_CONTROLLER_BUTTON_A);
  int after_first = restart_calls;
  tap(SDL_CONTROLLER_BUTTON_A);
  int after_second = restart_calls;
  printf("square=%d integer=%d restart_first=%d restart_second=%d\n",
         g_settings.square_pixels, g_settings.integer_scale, after_first, after_second);
  return (g_settings.square_pixels == 1 && g_settings.integer_scale == 1 &&
          after_first == 0 && after_second == 1) ? 0 : 1;
}
