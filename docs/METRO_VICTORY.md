# Alpha 18 — Metro boss victory handoff (#2)

## Candidate and safety
The reported white screen after the Metro boss is not reproduced in this build environment. The existing 1.4.1 offset map identifies the native Mofumofu victory entry and City-end Main Shine state by anchor match. The experimental adapter arms only on the mapped victory entry in co-op; ordinary Moons and solo retain their existing paths. While active, Main Moon cinematic lookups use the native scripted player, not the accepted collector's slot; accepted Moon credit stays unchanged. This avoids switching the actor mid-handoff. Extra stage-area polling, mod-owned entrance coordination, delayed recovery, recovery partner redirection, separation, motion injection, camera zoom and Lab position replay are gated. Native recovery, damage, team miss, save, wipe and load operations are not forced or skipped.

The phase model is monotonic and scoped to the player scene generation, with duplicate state calls unable to reset the watchdog. Stage rebuild clears it. PlayStage reports a stall after 1,800 and 7,200 ticks without a new observed phase; timeouts do not modify native progression. These are observations, not proof the corresponding native action completed. If the sequence leaves PlayStage before rebuilding, these stall reports may not appear.

## Playtest tonight
1. Back up the player's own pre-boss save (close Ryujinx; use the local fixture manager if desired). Install only Alpha 18 on Odyssey 1.4.1.
2. Defeat Metro's boss with P1 leading. Let any reward, wipe and loading complete without inputs. Check both controllers, the resulting stage and the saved boss victory after restarting.
3. Restore the pre-boss fixture with Ryujinx closed, repeat P2 leading; repeat with a downed partner if safe. Finally repeat solo. Do not use an already-cleared Metro save as a victory reproduction.
4. Check ordinary P2 Moon animations outside this sequence, warp, recovery and motion controls for regressions.
5. Enable Development Lab only when needed. METRO CHECK is read-only; it reports whether the guard is active and the observed phase, not a reproduction or native fix. METRO BOSS remains a scene-local position anchor only.

## Log guide
The default METRO trace is bounded per scene episode:
- `victory guard armed`: native victory entry observed.
- `phase=2`: Main Moon; `3`: wipe close; `4`: wipe wait; `5`: City end; `6`: native stage request.
- `scene boundary`: the current guard was cleared by a scene/player lifecycle boundary.
- `stalled phase=...`: repeated PlayStage ticks without a later landmark.

If it hangs, retain the log and note last phase, last visible screen, initiating player, partner health/capture status, graphics configuration, and whether the victory is saved after reopening. A native stage request is not a successful load or save. Do not close issue #2 until the actual progression and save checks pass. No copyrighted executable or save data belongs in the repository.
