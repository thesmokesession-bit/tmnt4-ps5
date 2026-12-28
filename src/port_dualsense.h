#ifndef PORT_DUALSENSE_H
#define PORT_DUALSENSE_H

/* Native DualSense extras that SDL 2.30 does not expose to games:
 * adaptive L2/R2 trigger resistance.  Rumble and the lightbar go through SDL
 * so they work on every connected pad. */
void PortDualSense_Init(void);
void PortDualSense_SetTriggers(int enabled);
void PortDualSense_LogHandles(void);

#endif
