#pragma once

/* Start the PS5 auto-updater.  It checks for a newer signed GitHub release once
 * at startup, in a detached thread, and installs it for the next start.
 * TMNT_UPDATE=0 turns the automatic check off. */
void ps5_update_start(void);

/* Manual check from the START MENU; works even when AutoUpdate = 0. */
void ps5_update_check_now(void);

/* Copy a short, user-facing status line ("Checking...", "Downloading... 43%",
 * "Updated to v1.4.0 - restart to play", ...) into out. */
void ps5_update_status_copy(char *out, int n);
