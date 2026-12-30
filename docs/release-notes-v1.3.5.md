# Turtles in Time PS5 — v1.3.5

v1.3.5 adds the range gate for Shredder's thrown dagger at `02:8893`. The
original `LDA $08,X; AND #$FF00; BNE` check rejects any X outside 0..255, so
the dagger vanished when the player was in the left or right wide extra. The
55-byte bank-5 cave installed in the free space after the existing patch block
now accepts the same range as the host clip:

```text
X >= -min(gameCam, N)   and   X < 256 + N
```

`gameCam` is read with `LDA.l $0017A4`; the cave preserves A, DP `$00` and the
stack. It reads no new RAM. The 59 boss branch rewrites and the dagger cave do
not overlap, and `tmnt_wideplay_apply` succeeds for both N=42 and N=71.

## Verification

- CPU-level harness: 100 boundary cases across N=42 cameras 0/10/42/1000 and
  N=71 cameras 0/10/71/1000; every accept/reject result matched the expected
  range, with DP `$00` and stack preserved. `RESULT: PASS (0 failures)`.
- Scene 8/Krang smoke with the 59 branches plus gate: `BOSS FIRST` at frame
  8,028, `$1BC8=0x98`, identical to before.
- Forced stage-1 Baxter smoke with the gate is recorded with the other boss
  tests; the gate is not in the Baxter path.
- The Shredder fight was not replayed end-to-end with the gate. The CPU-level
  range test and integration smoke are the evidence; a full gameplay dagger
  check is still worthwhile.

## Still open

- The background Krang controller at `03:EF9A` has a separate
  low-byte gate and is outside this change.
- The title-start campaign bot still stalls in scene 6 under the branch
  builds; the pre-branch throwbot cleared scenes 1–8.
- Console two-player: owner access did not provide a free user for Player 2.
  With the user's permission to create a temporary profile, a Play Together
  **One-Time Guest Quick Play** was used instead; it seated Player 2, and P2
  Start joined in-game with the 2P HUD active. The guest's L3+Touchpad chord
  did not open START MENU (the host two-pad test passes), so the console P2
  menu opener is still unverified. Quick Play created temporary Guest1/Guest2
  profiles; deleting them returned `user_signed_in`. A cleanup reboot removed
  those profiles and left only Booloondanga; the user restarted the loader and
  the console was reachable again. The title was left at v1.3.5 at that point
  (then updated to v1.3.6).
- The 59 boss branch sites are static-audited except for the Baxter A/B; the
  gate test is CPU-level.

## PS5 verification

On the PS5 at 10.0.0.213:

- v1.3.4 auto-updated to v1.3.5 through the signed updater (24,156,355-byte
  ZIP, signature accepted; appmeta copy 0/3, loader re-register needed). After
  the restart the log reports `version 1.3.5` and `v1.3.5 is the latest`.
- A host Shredder-room save state was loaded through slot 1; the frame logged
  `340x224, widescreen scene` and rendered the Shredder room. The state had the
  game's debug overlay visible, so it is not used as a clean picture; the load
  confirms the update, boot and a late-game state with the gate patched.
- The test save was removed, the title re-registered, appmeta reports
  `01.035.000`, and the console was left at the home screen.

## Release asset

- ZIP: `TMNTIV-TurtlesInTime-PS5-1.3.5.zip`
- SHA-256: `4b04ebca40253a8209f6476daf7cf9cf7f92a203125ff65dd0377a37241c3bb5`
- Signature: `TMNTIV-TurtlesInTime-PS5-1.3.5.zip.ed25519`
