# Turtles in Time PS5 — v1.3.4

v1.3.4 extends the signed boss player-X/own-X branch coverage from the 31
sites in v1.3.3 to 59 audited sites. The change is still a set of one-byte
branch-opcode rewrites, with no code cave or RAM. It is a no-op for
nonnegative X, including the right extra.

## Additional sites

- Metalhead: `05:AFA3`, `05:AFCE`, `05:B020`, `05:B04B`, `05:B3BF`, plus the
  optional laser cull `05:B81E`.
- Slash: `05:A00E`.
- Rat King: `05:D521`. The previously shipped `05:D6C9`, `05:D7C9`,
  `05:DC47` are now correctly grouped under Rat King; the earlier list called
  them Rahzar.
- Krang/UFO controller: `05:8DE3`, `05:91CC`, `05:AB32`, `05:9233`.
- Rocksteady: `05:DF0B`, `05:E06B`, `05:E212`, `05:E07C`, `05:E2EF`,
  `05:E2F4`. The earlier `05:E1FF` is complete only with `05:E212`; both are
  included.
- Baxter: `05:8069` (the seventh Baxter site; a seven-site variant was tested).
- Super Shredder: `05:EF87`.
- Bank-2 Shredder: `02:82A0`, `02:82A5`, `02:82AF`, `02:857E`, `02:8586`,
  `02:8645`, `02:82B4`.
- Optional projectile cull: Baxter beam `05:BFD8`.

All 59 old branch bytes matched the expected opcodes. `0x90` becomes `0x30`
(BCC→BMI) and `0xB0` becomes `0x10` (BCS→BPL).

## Verification

- Only the Baxter sites have a live negative-X A/B: forced stage-1 Baxter at
  340x224 gets `$1BC8=0x5B` at frame 15,570 with the seven-site Baxter set.
  Before the Baxter branches it never set the bar in 40,000 frames.
- With the full 59-site set: forced Baxter still gets the bar at 15,570; the
  scene-1 target bot still clears at 398x224 (clear 16,925, bar seen 9,486);
  scene 8/Krang still gets its first bar at frame 8,028 with clip `-42..298`
  and `$1BC8=0x98`.
- The other 52 sites are static-audited candidates; there is still no clean
  boss warp to runtime A/B Bebop/Rahzar/Tokka/etc. They are not claimed as
  runtime-verified.

## Known unpatched / unsafe sites

- Shredder's thrown dagger at `02:8893` does `AND #$FF00; BNE` and rejects both
  X<0 and X>255; it needs a code-cave/range-gate decision, not a branch-opcode
  change.
- The background Krang controller at `03:EF9A` has a separate low-byte test and
  is outside the boss-fight scope.
- Nearby branches at Metalhead `05:AFAE`/`05:B02D` and Rocksteady
  `05:DE25`/`05:DF36` are only safe after their partner patch; they were not
  patched directly.
- Rocksteady's midpoint at `05:E702` is signed-safe as written and is
  intentionally not patched.

## Campaign status

The throw-bot host campaign remains the validation route. The run with the
pre-v1.3.3 branch build cleared scenes 1–8 and stopped in scene 9. The 31-site
branch run and the 59-site branch run both cleared scenes 1–5 and then stalled
in scene 6 at camera `$023F` with no active objects. The campaign remains
route-sensitive and is not claimed as a full title-start campaign.

## PS5 verification

On the PS5 at 10.0.0.213:

- v1.3.3 auto-updated to v1.3.4 through the signed updater (24,155,034-byte
  ZIP, signature accepted; appmeta copy 0/3, loader re-register needed). After
  the restart the log reports `version 1.3.4` and `v1.3.4 is the latest`.
- A host N=42 scene-8 Krang save state was loaded through slot 1; the frame
  logged `340x224, widescreen scene` and rendered full width
  (`docs/boss-krang-wide-v1.3.4-ps5.png`). The branch AI tests remain host
  tests; the PS5 check confirms the update, boot and boss-state path.
- The test save was removed, the title re-registered, appmeta reports
  `01.034.000`, and the console was left at the home screen.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.4.zip`
- SHA-256: `f210ec03b84e921b600150ac63d719f4146b6cee25321cccb85c828a261d154d`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.4.zip.ed25519`
