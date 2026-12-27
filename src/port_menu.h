#ifndef PORT_MENU_H
#define PORT_MENU_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>

/* The port's start/settings menu: its own 398x224 square-pixel picture,
 * independent of the SNES frame.  It is opened with L3+Touchpad, leaving
 * Options and Touchpad free for the game's Start and Select. */
#define PORT_MENU_WIDTH 398
#define PORT_MENU_HEIGHT 224

/* Load controls.ini and set up the menu.  version is shown in the header. */
void PortMenu_Init(const char *version);

bool PortMenu_IsOpen(void);

/* Gameplay pad state using this player's stored bindings (0 = player 1). */
uint16_t PortMenu_ReadGamepad(SDL_GameController *gc, int player);

/* Call while the menu is closed, before feeding the game's input.  Returns
 * true on the frame the physical L3+Touchpad chord opens the menu. */
bool PortMenu_CheckOpen(SDL_GameController *gc);

void PortMenu_Open(void);

/* Call once per frame while open.  Returns true when the menu has just
 * closed (Resume, Circle on the top page, or Quit). */
bool PortMenu_Update(SDL_GameController *gc);

/* Valid while the menu is open. */
const uint32_t *PortMenu_Frame(void);

#endif
