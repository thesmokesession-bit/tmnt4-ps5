Teenage Mutant Ninja Turtles IV: Turtles in Time - PS5 port (PPSA99452) - v1.1.3

This is a fan homebrew port of the SNES game for the PlayStation 5. It does not
contain the game. You supply your own USA ROM, placed in the rom/ folder next
to eboot.bin. The title reads it when it starts.

What it does
 - True widescreen gameplay while a scene is being played. The game's player
   bounds, enemy movement checks, thrown objects and sprite builder use the
   extra columns, which are drawn from the level the game has already loaded.
   Title, cutscenes and scene cards stay 4:3.
 - 3840x2160 at 60 Hz, nearest-neighbour, through Vulkan/RADV.
 - One or two players. In play, press Start on a second controller, choose a
   turtle, then press Start again.
 - Original 4:3 pixel shape by default (340x224 wide picture). Set
   SquarePixels = 1 in tmnt.ini for 398x224 (square pixels, more background).
 - 60 fps game cadence. The game's own slowdown is left as on the SNES.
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
 - AutoTest = 1 runs a development input sequence; leave 0 for normal play.
 Edit the file on the PS5 (FTP/ps5upload) and restart the title.

Known limits
 - The left extra columns are limited to columns the game has loaded since the
   scene start. Extra strips can be black at the start of a scene and in locked
   boss rooms; the left side fills once the camera advances into the stage, and
   the right strip is masked while the scene-end camera lock is on.
 - The game's original off-screen cull, spawn trigger and knocked-victim clamp
   are kept (widening them could leave a wave waiting and lock the camera).
   Enemies can therefore appear a little inside the right edge at the widest
   setting.
 - Boss scripts themselves are untouched. Some bosses may not reach a player
   standing in the extra strip.
 - The HUD/effects layer is a 32x32 tilemap that wraps every 256 pixels, so it
   can repeat in the extra strips. This is a known cosmetic issue.
 - Title, cutscenes and scene cards are 4:3.
 - The 4K picture is a nearest-neighbour upscale of the SNES 224-line image,
   not redrawn 4K art.
 - The SNES core is an interpreter (LakeSnes). There is no game code in this
   release. The title contains the emulation core, not a compiled copy of the
   game.

Files
 - eboot.bin            the title
 - sce_sys/param.json   title metadata (title id PPSA99452, v1.1.3)
 - sce_sys/icon0.png    home-screen tile (512x512 PNG)
 - sce_sys/pic0.dds     selection background (3840x2160 BC7 DDS)
 - sce_sys/pic1.dds     launch background (3840x2160 BC7 DDS)
 - sce_module/libc.prx  PS5 runtime
 - rom/README.txt       where to put your ROM
 - tmnt.ini             settings
 - licenses/            third-party notices and licences

Credits
 T-Man's TMNT4pcport, Yoshifanatic's disassembly, LakeSnes, the Super Mario
 World PS5 platform layer and the PS5 homebrew tools listed in the repository.
 The wide-playfield patch set was developed from a static 65816 analysis
 supplied for this port. No game data is included. Please use your own legally
 obtained ROM.
