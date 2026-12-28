#include <stdio.h>
#include <string.h>
#include "port_menu.h"
struct SDL_GameController { unsigned buttons[32]; short axes[8]; };
static struct SDL_GameController pads[2];
void SDL_GameControllerUpdate(void) {}
Uint8 SDL_GameControllerGetButton(SDL_GameController *gc, int b) { return gc && b >= 0 && b < 32 ? (gc->buttons[b] != 0) : 0; }
Sint16 SDL_GameControllerGetAxis(SDL_GameController *gc, int a) { return gc && a >= 0 && a < 8 ? gc->axes[a] : 0; }
int main(void) {
  PortMenu_Init("test");
  SDL_GameController *arr[2] = { &pads[0], &pads[1] };
  /* P2 holds L3+Touchpad; P1 is idle. */
  pads[1].buttons[SDL_CONTROLLER_BUTTON_LEFTSTICK] = 1;
  pads[1].buttons[SDL_CONTROLLER_BUTTON_TOUCHPAD] = 1;
  int opened = PortMenu_CheckOpenPads(arr, 2);
  printf("p2_open=%d active_pad=%d\n", opened, PortMenu_ActivePad());
  int again = PortMenu_CheckOpenPads(arr, 2);
  printf("held_reopen=%d\n", again);
  memset(pads, 0, sizeof pads);
  PortMenu_CheckOpenPads(arr, 2); /* release resets latch */
  pads[0].buttons[SDL_CONTROLLER_BUTTON_LEFTSTICK] = 1;
  pads[0].buttons[SDL_CONTROLLER_BUTTON_TOUCHPAD] = 1;
  int p1 = PortMenu_CheckOpenPads(arr, 2);
  printf("p1_open=%d active_pad=%d\n", p1, PortMenu_ActivePad());
  return (opened && !again && p1 && PortMenu_ActivePad() == 0) ? 0 : 1;
}
