# Turtles in Time PS5 — v1.3.3

v1.3.3 makes the audited bosses treat the wide left extra as part of the
screen. The wide patch had biased the camera and enemy checks, but many boss
scripts still compared the player's X with unsigned 16-bit branches. A player
at negative X (in the left extra) therefore looked like a huge off-screen
value. The relevant branch opcodes are now changed from their unsigned form to
the signed form at 31 audited sites, with no effect when X is nonnegative.

## Boss patches

- `BCC` (`0x90`) becomes `BMI` (`0x30`) and `BCS` (`0xB0`) becomes `BPL`
  (`0x10`) where the preceding comparison is the player's X.
- Sites: Baxter (6), Krang body (2), Tokka (4), Rahzar (10), Rocksteady (5),
  Bebop (1), Super Shredder (3). All are in bank 5 and are one-byte changes
  with no code cave or RAM.
- Baxter is the verified case: on a forced stage-1 boss start at 340x224, the
  baseline never set the boss bar in 40,000 frames; with the six Baxter
  branches it set `$1BC8=0x5B` at frame 15,570 while Baxter was at X=166. P1
  then reached X=-18 and the bar stayed active while Baxter kept moving.
- Regression checks with the full 31-site set: the scene-1 target bot still
  clears at 398x224 (clear at 15,262 in the re-run; boss bar seen at 9,486);
  the scene-8/Krang boss bar is still first seen at frame 8,028 with clip
  `-42..298` and `$1BC8=0x98`. All old bytes at the 31 sites matched the
  expected branch opcodes.
- The 31-site set is a no-op for nonnegative X, including the right extra.
  Bebop, Rahzar, Super Shredder and Tokka were static audited candidates and
  were not all exercised on their own boss instances. Metalhead, Slash,
  Rat King, Rocksteady's non-branch midpoint check and some variants are not
  patched.

## Host campaign status

The throw-policy bot now clears the Technodrome Shredder room. The title-start
run used for that result (built before the v1.3.3 branch set) cleared scenes
1–8, then stalled in scene 9 (Starbase) at camera `$0770`; starting scene 9
directly clears it and the final stage ends. That is 8/10 scenes, not a full
campaign. A rerun of the title-start campaign with the v1.3.3 branch set
stalled earlier, in scene 6 at camera `$0239` with a type-`$0068` enemy; it was
stopped after 84,000 frames. The campaign is route-sensitive, and the branch
set changes boss behaviour when the player is at negative X; the 8/10 result is
from the pre-branch throwbot build. The branch tests above do not depend on
that route. Full details and tools are in `tools/host/` and
`docs/VALIDATION-host.md`.

## PS5 verification

On the PS5 at 10.0.0.213:

- v1.3.2 auto-updated to v1.3.3 through the signed updater (24,154,794-byte ZIP,
  signature accepted; appmeta copy 0/3, loader re-register needed). After the
  restart the log reports `version 1.3.3` and `v1.3.3 is the latest`.
- A host-generated N=42 scene-8 Krang save state was loaded through slot 1;
  the first gameplay frame logged `340x224, widescreen scene` and the frame
  showed the full wide boss room (`docs/boss-krang-wide-v1.3.3-ps5.png`). The
  boss-branch AI tests themselves are host tests, listed above; the PS5 check
  confirms the update, boot and boss-state path.
- The test save was removed, the title re-registered, appmeta now reports
  `01.033.000`, and the console was left at the home screen.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.3.zip`
- SHA-256: `0a76de5a6f323b5fcb1328eb1a6a91d3b30d4de47873dc7abd64d97923712ca1`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.3.zip.ed25519`
