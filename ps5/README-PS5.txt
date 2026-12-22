Teenage Mutant Ninja Turtles IV: Turtles in Time - PS5 port (PPSA99452) - v1.0.0

This is a fan homebrew port of the SNES game for the PlayStation 5. It does not
contain the game. You supply your own USA ROM, placed in the rom/ folder next
to eboot.bin. The title reads it when it starts.

What it does
 - True 16:9 widescreen while a scene is being played: extra background
   columns drawn from the level the game has already loaded, not a stretch.
   Title, cutscenes and scene cards stay 4:3.
 - 3840x2160 at 60 Hz, nearest-neighbour, through Vulkan/RADV.
 - One or two players (second player joins with Start on a second controller).
 - Original 4:3 pixel shape by default (340x224 wide picture). Set
   SquarePixels = 1 in tmnt.ini for 398x224 (square pixels, more background).
 - 60 fps game cadence. The game's own slowdown is left as on the SNES.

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
 - Widescreen = 1 (true 16:9 in scenes) or 0 (original 4:3).
 - SquarePixels = 0 (original SNES 7:6 pixels) or 1 (square pixels).
 - Volume = 0..100.
 Edit the file on the PS5 (FTP/ps5upload) and restart the title.

Known limits
 - v1.0.0 is a background-only wide mode. The extra columns are real level
   data, but the game's own playfield is still the original 256 pixels: the
   player, enemies and camera follow are unchanged, and thrown enemies are cut
   off at the original screen edge. A true wide-playfield patch is the next
   milestone.
 - Where the game never loaded any extra columns (left of the start of a scene,
   at the end of a level, some boss rooms), the extra columns are black, like
   the edge of a level.
 - Title, cutscenes and scene cards are 4:3.
 - The 4K picture is a nearest-neighbour upscale of the SNES 224-line image,
   not redrawn 4K art.
 - The SNES core is an interpreter (LakeSnes). There is no game code in this
   release. The title contains the emulation core, not a compiled copy of the
   game.

Files
 - eboot.bin            the title
 - sce_sys/param.json   title metadata (title id PPSA99452, v1.0.0)
 - sce_sys/icon0.png    home-screen icon
 - sce_module/libc.prx  PS5 runtime
 - rom/README.txt       where to put your ROM
 - tmnt.ini             settings
 - licenses/            third-party notices and licences

Credits
 T-Man's TMNT4pcport, Yoshifanatic's disassembly, LakeSnes, the Super Mario
 World PS5 platform layer and the PS5 homebrew tools listed in the repository.
 No game data is included. Please use your own legally obtained ROM.
