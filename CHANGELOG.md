# Changelog

## v0.1.0-alpha.18 — Metro victory handoff candidate

- Arm a generation-scoped guard at the native Metro boss victory entry. Keep scripted Main Moon/City lookups native and defer competing co-op recovery, traversal, motion and camera mutations until scene rebuild.
- Observe wipe, City end and stage request phases; report bounded stalls from native PlayStage without forcing progression or save state.
- Add METRO CHECK in Development Lab and host regressions. Issue #2 remains open pending in-game confirmation.

## v0.1.0-alpha.17 — Motion Assist & Moon ownership

- Release the two Alpha 17 candidates below together. Native gameplay validation remains pending.

## v0.1.0-alpha.17-test.2 — Motion Assist port correction

- Correct the game port 1/2 vs SDK Npad 0/1 mismatch observed in Ryujinx logs. The old gate blocked both enabled players.
- Add fallback read-only raw pad polling when native callbacks are missing, bounded gate/sensor/gesture/injection diagnostics and port/handle regression tests. Native motion recognition still requires playtesting.

## v0.1.0-alpha.17-test.1 — ownership diagnostic candidate

- Combine scene-local Moon ownership scopes with signature-checked direct native scene getter routing; add tests for stale scenes, mismatched holders and actor identities.
- Add opt-in marked native nerve tracing for Rocket Flowers and Bowser’s boxing-glove hat; these two gameplay fixes are not implemented yet.
- Preserve existing transition guards. Native gameplay and graphics-crash diagnosis remain open.

## v0.1.0-alpha.16

- Add scene-scoped accepted Moon ownership, hardened carry routing, idempotent capture shielding, native-demo recovery deferral, guarded talk ownership and a read-only Interaction Check. Gameplay validation pending.

## v0.1.0-alpha.15

- Introduce generation-scoped transition coordination, native stage request observation, bounded watchdog, camera/recovery guards and a read-only Development Lab transition check. Gameplay validation pending.

Each entry describes changes introduced in that version. See [GitHub Releases](https://github.com/The-Power-0/OdysseyLocalCoop/releases) for packages and [KNOWN_ISSUES.md](KNOWN_ISSUES.md) for outstanding limitations.

## v0.1.0-alpha.14 — Experimental Motion Assist

- Added a build-checked, opt-in button-to-motion adapter for standard emulated Pro Controllers on Odyssey 1.4.1.
- Independent P1/P2 stick-click toggles, persisted outside the game save when SD storage is available.
- D-pad directional impulse presets and L3 repeated shake; keep native motion data and the Alpha 13 bumper/trigger shortcuts.
- Added host regression tests for independent enablement, gesture scheduling, input filtering and inactive-state handling. Native gesture recognition and controller ownership require Ryujinx validation.

## v0.1.0-alpha.13 — Player Context & Co-op Interactions

- Extended the centralized player context across recovery, camera, captures, pickups, shops, controllers and transitions.
- Added an experimental 3D pipe and door partner join window with entrance/exit placement and separation-bubble suppression.
- Enabled experimental P2 door ownership routing in the bundled settings.
- Scoped nested Moon celebration and carried-item pose helpers to the actual player.
- Added L + R manual bubble requests and ZL + ZR Uproot summoning for independent capture.
- Expanded regression checks. Native gameplay validation is pending.

## v0.1.0-alpha.12 — Core Player Architecture (test prerelease)

- Centralized scene-generation-aware player resolution for health, oxygen and event diagnostics.
- One accepted air bubble refills both active players, regardless of collector; solo remains native.
- Added build-checked P2 Moon celebration and shared Moe-Eye sunglasses visibility candidates.
- Guarded extra P2 stage-area polling against concurrent native requests, terminal players and demos; added lifecycle diagnostics.
- Added read-only PLAYER CONTEXT and RELOAD CHECK Development Lab regressions.
- Boss and checkpoint warp softlocks, native scenario reload, and full gameplay validation remain open.

## v0.1.0-alpha.11 — Underwater co-op and health

- Track the accepted air bubble collector through the delayed oxygen refill.
- Award Life-Up Hearts to both active players.
- Add a recovery fallback for interrupted P2 death entry.
- In-game validation pending.

## v0.1.0-alpha.10 — Two-player Crazy Cap

- Added player-owned shop and wardrobe controls, the Luigi starter outfit, and independent P2 equipment and previews.
- Moved new P2 wardrobe records to the emulated SD card. Repeated outfit changes and persistence passed the Ryujinx retest.

## v0.1.0-alpha.9 — Ownership Core

- Centralized player, controller, cap and capture identity; added scene-generation safety for interaction, pickup and recovery contexts.
- Separated event ownership from native player-query redirection.
- Added experimental opt-in door routing and boss/cinematic diagnostics. Gameplay validation remains pending.

## v0.1.0-alpha.8 — Independent Health

- Corrected per-player damage, death checks, heart pickups, Life-Up Hearts and recovery routing. Gameplay testing reported successful.

## v0.1.0-alpha.7 — Spark Pylon & Co-op Guide

- Added scripted Spark Pylon capture and transition protection; P2-led travel to Cascade succeeded in Ryujinx.
- Integrated the English two-full-player confirmation guide, removing the separate guide patch requirement.

## v0.1.0-alpha.6 — OdysseyTogether

- Introduced the OdysseyTogether prerelease targeting the original Switch 1.4.1 executable in Ryujinx.
- Improved shared camera framing and shortened off-screen recovery when a safe partner is available.
- Hid the Joy-Con startup guide.
- Added development recovery safeguards, story diagnostics and an opt-in Test Lab.
- Introduced the installer-free Ryujinx package.

## v0.1.0-alpha.5

### Added

- Odyssey's pause-menu `Two Players` and `One Player` actions now control the full-player co-op lifecycle. Normal startup remains P1-only; starting co-op rebuilds safely with P2, and ending co-op returns to P1-only without stale player state or co-op HUDs.
- P2 can open the shared map, move its cursor, and confirm checkpoint warps.
- P2 can receive NPC talk prompts, start conversations, and advance dialogue.

### Improved

- Co-op mode keeps Odyssey's native Mario-and-Cappy Separate Play state disabled, preserving independent full-player controller routing.
- Repeated 1P/2P switching cleans up P2 health state and scene-owned HUD objects before rebuilding.

## v0.1.0-alpha.4

### Resolved

- The release package now includes and verifies ExLaunch's generated `main.npdm` beside `subsdk9`, fixing incomplete installer-only Atmosphere deployments.

## v0.1.0-alpha.3

### Resolved

- P1 and P2 now complete independent native death, delayed respawn, health restoration, and partner-directed recovery on the verified ordinary and cliff/abyss paths.
- A surviving player no longer triggers a full miss while only their partner is down.
- The shared camera now follows the surviving player through terminal falls, the respawn delay, bubble travel, and landing for both player roles.
- Two players can no longer claim the same capture target and corrupt its owner state.
- Grounded captured actors can now permit distance recovery while airborne capture travel remains protected.

### Improved

- Cliff-camera handoff now uses Odyssey's native reachable-ground state, reducing false handoffs during lower-platform traversal.
- Distance-bubble camera priority now begins before recovery fires, avoiding focus theft and residual interpolation during capture-assisted recovery.
- Capture-aware recovery now handles grounded and configured in-water destinations separately from unsafe airborne captures.

### Added

- Added `bubble.water_counts_as_ground` to control whether a captured actor in water is a valid recovery destination.

## v0.1.0-alpha.2

- Include the optional competition scoreboard directly in the normal release package.
- Remove the planned user-side stock-file preparation workflow.
- Verify the HUD archive hash and installation path for both Ryujinx and Atmosphere packages.

## v0.1.0-alpha.1

Initial alpha release.

### Added

- Native second-player actor creation with a separate controller and distinct game-provided costume.
- Shared midpoint camera, adaptive separation zoom, and right-stick control from either player.
- Partner-directed recovery bubbles with distance-based recovery.
- P2 support for tested stage-transition areas and 2D valves.
- Tested capture isolation and cap-owner return behavior.
- Independent P2 health display and safer HUD teardown during kingdom changes.
- Runtime configuration for camera, costume, recovery, and future competition settings.
- Reproducible ExLaunch build, deterministic package, checksums, Ryujinx-first installer, and pinned CI dependencies.

### Release limitations

- Super Mario Odyssey 1.0.0 and Ryujinx are the supported combination.
- Competition and its custom HUD are disabled and not distributed.
- Atmosphere support is experimental. Actual-Switch gameplay and Cascade-to-Sand travel are verified with the corrected payload, while clean public packaging of the generated `main.npdm` remains unfinished.
- See [KNOWN_ISSUES.md](KNOWN_ISSUES.md) for gameplay defects and workarounds.
