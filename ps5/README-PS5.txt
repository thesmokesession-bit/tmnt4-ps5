Teenage Mutant Ninja Turtles IV: Turtles in Time - PS5 port (PPSA99452) - v1.3.6

This is a fan homebrew port of the SNES game for the PlayStation 5. It does not
contain the game. You supply your own USA ROM, placed in the rom/ folder next
to eboot.bin. The title reads it when it starts.

What it does
 - True widescreen gameplay while a scene is being played. The game's player
   bounds, enemy movement checks, thrown objects and sprite builder use the
   extra columns, which are drawn from the level the game has already loaded.
   Title, cutscenes and scene cards stay 4:3.
 - 3840x2160 at 60 Hz, nearest-neighbour, through Vulkan/RADV.
 - v1.3.1: left extra measured from the level origin; scene 8/Krang's loaded
   left background is no longer masked. Boss scripts remain untouched.
 - v1.3.2: IntegerScale for square-pixel 398x224 wide scenes, and Restart
   Title in the Video page to apply Widescreen/SquarePixels without quitting.
 - v1.3.3: signed boss player-X branches for Baxter, Krang body, Tokka, Rahzar,
   Rat King, Rocksteady, Bebop and Super Shredder (31 audited sites), so the
   left extra is seen by those bosses.
 - v1.3.4: expands to 59 audited sites (Metalhead, Slash, Rat King, Krang/UFO,
   Rocksteady, Baxter, Super Shredder, bank-2 Shredder, projectile culls).
 - v1.3.5: range-gates Shredder's thrown dagger (02:8893) with a 55-byte
   bank-5 cave so it accepts the wide extra.
 - v1.3.6: masks BG3's top HUD band in the extra columns, removing repeated
   clipped 1UP/2UP copies while keeping the central HUD.
 - One or two players. In play, press Start on a second controller, choose a
   turtle, then press Start again.
 - Original 4:3 pixel shape by default (340x224 wide picture). Set
   SquarePixels = 1 in tmnt.ini for 398x224 (square pixels, more background).
 - 60 fps game cadence. The game's own slowdown is left as on the SNES.
 - Start and Select are the PS5 Options button (the three lines) and the
   touchpad. The default action buttons are Cross=Jump, Square=Attack,
   Circle=Special, Triangle=X, L1/R1=L/R, D-pad or left stick=Move.
 - L3+Touchpad on either pad opens the START MENU. Pages cover both players'
   controls (L2/R2 can be bound; Create is system-reserved), save/load, video,
   audio, gameplay, updates and What's New.
 - Four save-state slots, L3+R3 rewind (about 10 seconds), and Start Scene 1-10
   at turtle select.
 - Rumble, a turtle-coloured lightbar, and adaptive L2/R2 trigger resistance.
 - CRT/soft-CRT and scanline filters, live volume, and the existing 4:3,
   340x224 and 398x224 geometry choices (geometry needs a restart).
 - A signed auto-updater checks GitHub at startup and installs a newer release
   for the next start. The Updates page shows status, manual Check for Updates
   and download progress. AutoUpdate = 0 turns the automatic check off.
 - PS5 home-screen tile and selection/launch backgrounds from the supplied
   title art. The launch background is dismissed once the first game frame is
   presented.

What you need
 - A PS5 with a homebrew loader, kstuff and ShadowMountPlus (or an equivalent
   folder-title loader), plus ps5upload/FTP/another way to put files in
   /data/homebrew/.
 - Your own USA ROM of Teenage Mutant Ninja Turtles IV: Turtles in Time:
     unheadered, 1,048,576 bytes, CRC32 5940BD99,
     SHA-1 4F8FC0F45023E0339E501054B253C33F479A001A.
   Recommended file name: tmnt4.sfc (tmnt4.smc with a 512-byte copier header is
   also accepted; a .zip is not read).

Install
 1. Unzip the release. You get the PPSA99452 folder.
 2. Put your ROM at PPSA99452/rom/tmnt4.sfc.
 3. Copy the whole PPSA99452 folder to /data/homebrew/PPSA99452 on the PS5.
 4. Register/refresh the homebrew title if your loader needs it, then start
    "Teenage Mutant Ninja Turtles IV: Turtles in Time".
 5. The title logs to /data/homebrew/PPSA99452/tmnt.log.

Settings (tmnt.ini next to eboot.bin)
 - Widescreen = 1 (true wide gameplay in scenes) or 0 (original 4:3, no patches).
 - SquarePixels = 0 (original SNES 7:6 pixels, 340x224) or 1 (square pixels,
   398x224).
 - Volume = 0..100.
 - AutoUpdate = 1 checks GitHub for a newer signed release once at startup and
   installs it for the next start; 0 turns the check off.
 - AutoTest = 1 runs a development input sequence; leave 0 for normal play.
 Edit the file on the PS5 (FTP/ps5upload) and restart the title.

Start menu (L3 + Touchpad)
 - The title replaces the paused game picture with its own 16:9 START MENU.
   Either controller can open it; the one that opened drives the menu.
 - Save / Load: four slots in saves/, save/load, and the rewind/state notes.
 - Player 1 / Player 2 Controls list every SNES button's current binding.
   Cross changes a binding, Circle goes back, and D-pad moves. RESET TO
   DEFAULTS restores that player's original bindings.
 - In a binding, press the button you want; L2/R2 are supported. Create is a
   PS5 system button and is not exposed to games. Options+Touchpad cancels.
 - Video: Widescreen and SquarePixels (both need a restart), IntegerScale
   (square-pixel wide scenes), CrtFilter and ScanlineStrength (live), and
   Restart Title (Cross twice) to apply geometry now. Audio: Volume (live).
   Gameplay: Rumble, Rewind, AdaptiveTriggers, StartScene.
 - Updates: AutoUpdate, Check for Updates, live updater status, and What's New.
 - Bindings go to controls.ini next to eboot.bin. The title loads it on every
   launch; a missing or partial file uses the defaults.
 - The menu uses the controller, not the SNES pad: Cross, Circle and D-pad for
   navigation always stay in those roles. Only the game's buttons are remapped.

Auto-updates
 - Once per start the title asks the public GitHub repo
   thesmokesession-bit/tmnt4-ps5 for its latest release. A newer version (for
   example v1.2.0 over v1.1.3) must have the release ZIP and its .zip.ed25519
   signature; the title verifies the signature before installing anything.
 - The download goes to .tmnt-update/ and is unpacked only after the signature
   passes. The new eboot.bin is put in place last. The PS5 notification says the
   title has updated; close and start it again.
 - Updates replace the title files only. rom/, tmnt.ini, controls.ini, saves/
   and logs are preserved. After a successful install the title tries to copy
   the new icon0.png/pic0.dds/pic1.dds to /user/appmeta/PPSA99452; the title
   sandbox usually blocks this, so the loader may still need to register the
   title again.
 - The Updates page reports checking/downloading/installing/ready/up-to-date.
   Manual Check for Updates works even when AutoUpdate = 0.
 - The check needs an internet connection and the cacert.pem file.

Known limits
 - The left extra columns are limited to columns the game has loaded since the
   scene start. Extra strips can be black at the start of a scene; the left
   side fills once the camera advances into the stage. The right extra is not
   masked at the scene-end camera lock: the stage-1 end lock was checked at
   340x224 and contains real tilemap data there.
 - The game's original off-screen cull, spawn trigger and knocked-victim clamp
   are kept (widening them could leave a wave waiting and lock the camera).
   Enemies can therefore appear a little inside the right edge at the widest
   setting.
 - Boss player-X/own-X checks are signed at the 59 audited sites in v1.3.4.
   A forced stage-1 Baxter now activates and fights from the left extra. v1.3.5
   range-gates the thrown dagger at 02:8893; the background Krang controller at
   03:EF9A remains unpatched.
 - The HUD's 32x32 BG3 tilemap is kept inside the original 256 pixels for its
   top 32 rows since v1.3.6; the status bar no longer repeats in the extra
   strips.
 - Title, cutscenes and scene cards are 4:3.
 - The 4K picture is a nearest-neighbour upscale of the SNES 224-line image,
   not redrawn 4K art.
 - The SNES core is an interpreter (LakeSnes). There is no game code in this
   release. The title contains the emulation core, not a compiled copy of the
   game.
 - An aided host title-start campaign (weak enemies/god/immortal plus an
   adaptive stall nudge) cleared all ten scenes and reached the ending; an
   unassisted/no-aid campaign and the console P2 menu opener are still open.
   Console P2 in-game join was exercised with a Play Together One-Time Guest
   Quick Play; the scene-select, save-state and rewind menu aids remain
   available for further validation.
 - Create cannot be bound; HDR output is not implemented.

Files
 - eboot.bin            the title
 - sce_sys/param.json   title metadata (title id PPSA99452, v1.3.6)
 - sce_sys/icon0.png    home-screen tile (512x512 PNG)
 - sce_sys/pic0.dds     selection background (3840x2160 BC7 DDS)
 - sce_sys/pic1.dds     launch background (3840x2160 BC7 DDS)
 - sce_module/libc.prx  PS5 runtime
 - rom/README.txt       where to put your ROM
 - tmnt.ini             settings
 - controls.ini         controller bindings (created by the START MENU)
 - whatsnew.txt         release notes shown on the What's New menu page
 - saves/               save-state slots (created by the START MENU)
 - cacert.pem           CA bundle used by the signed update check
 - licenses/            third-party notices and licences

Credits
 T-Man's TMNT4pcport, Yoshifanatic's disassembly, LakeSnes, the Super Mario
 World PS5 platform layer and the PS5 homebrew tools listed in the repository.
 The wide-playfield patch set was developed from a static 65816 analysis
 supplied for this port. The signed updater follows the author's SMW/Frequency
 PS5 ports. No game data is included. Please use your own legally obtained ROM.
