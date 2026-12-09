# Known issues

These limitations include historical reports and current open gates for `v0.1.0-alpha.18`. Older reports need retesting; they do not imply a regression in previously validated fixes. They summarize currently observed behavior without exposing private investigation records.

## Alpha 17 runtime validation gates

- Alpha.16 playtesting still showed P1 performing P2's Moon celebration; Alpha 17 adds direct scene getter routing in addition to the existing scoped state callbacks.
- Motion Assist now corrects game-port mapping, with raw input fallback; verify gestures on both controllers.
- Rocket Flowers must share each accepted native boost with both active players and stack normally, regardless of collector. Native grant/stack entry needs verification before writing gameplay state.
- Cloud Kingdom boxing-glove hat remains P1-only; acquire and use must work for either player without creating a duplicate boss hat.
- Latest reported crash ended in Vulkan ErrorDeviceLost after GPU stall and syncpoint timeout; no game CPU exception establishes a mod cause. Test the same sequence with graphics backend/threading changes separately.
- See [Alpha 17 test protocol](docs/ALPHA17_TEST.md) for the opt-in trace.

## Alpha.13 runtime validation gates

- Shared oxygen awards, P2 Moon celebration, Moe-Eye sunglasses visibility and carried-item ownership need in-game verification.
- Group 3D pipe/door travel, the Lake swimsuit door, manual recovery and Uproot summoning need two-controller validation. General capture duplication and automatic takeover remain open.
- Sand boss completion with P2 down and checkpoint warp white-screen freezes remain unresolved. New stage/demo guards and trace logging support investigation but are not confirmed fixes.
- Native Development Lab scenario reload remains disabled after earlier runtime failure; RELOAD CHECK only reports prerequisites.
- Retest previously validated health, wardrobe, capture, Spark Pylon, recovery and mode-switch paths before calling this stable.

## Critical progression issues

- **Defeating the Metro Kingdom boss can enter an endless white loading screen.** The transition never completes, and restarting may not save the boss victory, leaving progression blocked. This has been observed on physical Switch. Alpha 18 includes a scene-scoped victory handoff protection candidate and native phase trace; this is not a confirmed fix. See [Metro playtest plan](docs/METRO_VICTORY.md). Until fixed, keep a backup of the save before the boss.
- **The Lake Kingdom painting can enter an infinite loading loop.** A candidate transition-owner fix exists but still needs verification on the affected save.

## Platform and setup

- **The published alpha.13 package targets the original 1.4.1 Switch executable in Ryujinx.** Other revisions must not use this package.
- **Start co-op from the pause menu.** Choose `Two Players` to add P2 and `One Player` to return to solo play. The mod uses these menu actions but keeps Odyssey's Mario-and-Cappy Separate Play behavior disabled internally.
- **Physical Switch support remains experimental.** The package now installs ExLaunch's generated `main.npdm`, and Cascade-to-Sand travel has completed successfully on actual hardware, but broader hardware coverage is still limited.
- **Competition is optional and disabled by default.** The HUD is bundled, but some scoring paths and persistence behavior remain incomplete.

## Gameplay

- **Lost Kingdom purple lava has two severe recovery failures.** P2 can bubble back at zero health and remain stuck after terminal lava damage; letting P1 die may recover the session. If both players fall into the lava together, they can repeatedly bubble toward each other while airborne and both die instead of returning to safe ground.
- **Recovery destinations are not terrain-safe everywhere.** A bubble can place the returning player below uneven or void-adjacent terrain, causing damage or another recovery. Keep the receiving player away from cliffs, steep slopes, and moving void-adjacent surfaces when possible.
- **A 2D-to-3D bubble transfer can visibly fall through the world once.** The player becomes usable in 3D afterward and no health loss was observed in the verified case; this is currently treated as cosmetic debt.
- **Kingdom-event Moon scenes are still Mario-centric.** Some event Moons can move the bystander and frame P1 rather than the collector. Regular Moon collection is less affected.
- **P2 cap activation of the required Cap Kingdom electrical wire may stall travel.** The report is not yet reproduced on a current release build. Use P1's cap for that wire as a precaution.
- **P2 health events are incomplete.** A heart may convert to coins when P1 is full even if P2 is injured; Power Moon healing may update P1 without updating P2; and a Life-Up collected while captured can leave P2's maximum health out of sync.
- **Cloud Kingdom Bowser-hat control always goes to P1.** Even when P2 strikes Bowser's hat with P2's own hat, P1 receives control.
- **Two captured tanks cannot aim independently.** The game currently does not provide two independently moving crosshairs. A split-screen fallback is being considered but is not implemented.

## Kingdom-specific co-op limitations

- **Wooden Kingdom's boss encounter has only one required NPC/capture target.** If P1 claims it, P2 has no equivalent role. A safe second spawn still needs to be designed.
- **Metro Kingdom has only one bike in the reported area.** The rider can quickly outrun the on-foot partner. A second-bike solution still needs lifecycle and ownership testing.
- **Climbing the long tree grown from a Wooden Kingdom seed can count as collecting coins.** The issue affects both P1 and P2; the exact counter and event source are still being investigated.

## Deferred competition work

The following defects do not affect the default configuration because competition is disabled:

- the custom scoreboard omits Odyssey's remaining-Moons-to-fuel cue; and
- sidecar persistence on physical Switch still needs stronger save-commit validation.

## Reporting something new

Before opening an issue, test on Super Mario Odyssey 1.4.1 with the intended `One Player` or `Two Players` menu state, two configured controllers, and other gameplay mods disabled. Include the mod version, Ryujinx version, exact stage, reproduction steps, expected result, actual result, and a redacted Ryujinx log when available.
