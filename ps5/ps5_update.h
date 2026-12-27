#pragma once

/* Start the PS5 auto-updater.  It checks for a newer signed GitHub release once
 * at startup, in a detached thread, and installs it for the next start.
 * TMNT_UPDATE=0 turns the check off. */
void ps5_update_start(void);
