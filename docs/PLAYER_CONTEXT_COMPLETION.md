# Player Context Resolver — Alpha.13 regression checklist

Base: alpha.12. Alpha.13 includes the resolver completion and experimental interaction hooks from Context Test 2. Native saving remains enabled.

## Resolver contract

- Value-only context: native slot, ownership source (direct actor / cap / active capture / controller / proximity), scene generation.
- Stack-local native registry snapshots resolve both directions and partner selection; ambiguous or outdated identities are rejected. Never persist player pointers in a registry.
- Direct sensor binding remains restricted to the native player sensor for pipes, paintings and optional door routing. Related capture/cap aliases are only used where reviewed (health, oxygen, new 3D Moon candidate, cap return). Do not equate proximity with accepted ownership.
- Controller ports are mapped to slots with duplicate and stale mappings rejected. Shop/wardrobe input retains existing callsite gating and native persistence.
- Scoped lookup redirection remains restricted to the exact confirmed holder and restores native state on unwind. Event provenance and query routing remain separate.
- Accepted events cannot rebase a stale owner into the new generation. The scripted P2 pylon request retains its validated native route, plus a generation-bound identity.
- Native camera, recovery, health arithmetic and stage progression policies remain in their owning systems: they consume context, not global P2 remapping. Native 1.0.0 compatibility build retains its version guards.

| Subsystem | Candidate ownership change |
| --- | --- |
| Native registry, partner and target selection | common roster lookup for recovery, separation, camera, scene poll and team miss |
| Health, oxygen | alpha.12 policy retained; unified sensor resolution |
| Capture / cap | common keeper view for active capture, sensor, cap and target; exact native demo shield unchanged |
| Moon / coin | accepted context with source; 3D Moon aliases allowed; repeat Moon rewards generation-bound; proximity clearly labeled for native anonymous countups |
| NPC / wardrobe | shared distance policy, holder-verified scoped routing, accepted request generation guard |
| Controllers / shop / map | distinct live port mapping, existing route guards; map owner unknown unless proven |
| Stage / pylon | confirmed native holder + generation-bound transition events; group 3D pipe and door join window; boss and checkpoint progression remain open |
| Development Lab | expanded PLAYER CONTEXT check, fixed RELOAD CHECK indexing; never disables save or performs native reload |

## Install and test

Use the Alpha.13 1.4.1 Ryujinx release ZIP, replace both exefs and romfs together, back up save, and keep alpha.12 available for rollback. Run once with debug menu off (normal play), then enable `debug.menu.enabled=1` and the existing story ownership trace in settings.ini for diagnosis. The bundled settings enable experimental door routing. Test with this setting enabled, and record any comparison with it disabled separately.

Report PASS/FAIL/UNTESTED and attach the Ryujinx log for failures. Avoid uploading game executables, keys or save files.

### A — Boot and lifecycle
- Boot and enter a stage; two players with default equipment. Solo → co-op → solo → co-op, both independent. Manually save and restart, verify native progression and wardrobe persistence.
- In the Lab cycle all six entries (P1 Up; Minus toggles; A twice). PLAYER CONTEXT reports PASS with partners=1 ports=1 aliases=1; RELOAD CHECK reports preflight only. No stage reload, no position/HP mutation. Repeat after stage travel.
- Verify P2 cannot operate lab selection or confirmation. Test RELOAD CHECK while airborne/captured, expected BLOCKED.

### B — Health / oxygen / recovery
- P1 HP=1, P2 HP=6: hit P2; then reverse. Ordinary hearts/Assist stay personal; Life-Up and Moon healing shared as alpha.12. Both players low oxygen: P1 collects a bubble, then P2 collects one; both refill, recipients=3. Test one downed player and solo.
- Both players can recover independently, across 2D/3D, without unsafe airborne destination; camera is shared as before and P2 camera stick works.

### C — Capture and collection
- Both players throw and return caps; both capture independently, release, swap targets. Test active capture and cap-assisted Moon collection, regular 3D Moon and Multi Moon especially P2; also P1 and repeat Moon, no double rewards. Moe-Eye glasses show platforms when either player wears them.
- Test pipe and painting from P1 and P2; Spark Pylon P1 and P2 exit separately. Test stage travel and no stale recovery state.

### D — Shop, wardrobe, controller
- Repeat validated alpha.10 P1/P2 shop owner, wardrobe prompt, opening, navigation, preview, equipment and persistence. Disconnect/reconnect P2 controller while menus are closed and recheck ownership. No partner input steals menu control. P1/P2 talk NPC.

### E — Progression diagnostics
- In normal gameplay warp to a checkpoint with P1 then P2; repeat after a capture and after stage travel.
- Sand boss third stomp with P2 alive first, then P2 down/bubbled before final stomp. Record if animation, victory reward, saving and onward movement finish.
- If white-screen/softlock happens, wait briefly and capture full log from before action through stall; use disposable save backup. These issues are not yet verified fixes. Native reload is diagnostic only.

The completion build is not a stable release until runtime gates pass. The resolver is an ownership layer, not a replacement of the game's native state machine.

### Interaction regression pass for 1.4.1

| Scenario | Expected observation |
| --- | --- |
| Long 3D pipe, then reverse controller roles | Leave the partner behind. The entrance waits about 0.75 seconds, gathers the partner, and both exit together. Confirm the camera follows and both players can move. Repeat with the partner trying to enter during the wait. |
| Lake swimsuit door | With the native outfit requirement met, enter first as P2, then as P1. Check both sides and return through the same door. Also try the locked door before satisfying the requirement. |
| Moon | Collect a new regular Moon and a Multi Moon as P2. Record which model celebrates and which model the camera frames. Repeat as P1 and collect a repeat Moon to check rewards. |
| Wooded seed | Keep P1 still and carry, turn, then throw as P2. The seed should follow P2 and leave from P2's hands. Swap roles. |
| Manual bubble | On separate controllers press L and R together on P1, then on P2. Check one bubble per press and no HP cost. Repeat near one another and with an unsafe landing spot. |
| Compatibility | Check a 2D valve independently as each player, a stage-changing door, solo entry and a scene reload. |

In Wooded, capture the lowest Uproot with either player. Press ZL + ZR together on either controller. The free player should see a second Uproot at their location and can capture it with their own cap. Check independent stretching, release, repeat presses, stage reload and both controller orders. Other captures and automatic takeover remain open.
