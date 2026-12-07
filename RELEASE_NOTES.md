## Alpha.13 — Player Context & Co-op Interactions

**Target: Super Mario Odyssey 1.4.1 on Ryujinx.** This is an alpha prerelease with gameplay validation pending.

### What's new

- **Player Context Resolver:** extended ownership resolution across health, oxygen, recovery, cameras, captures, pickups, shops, controllers and stage transitions. Added generation-aware regression checks.
- **Group pipes and doors:** 3D transitions now have an approximately 0.75-second join window for the other player, with partner placement at the entrance and exit and suppression of separation bubbles during the transition.
- **P2 door access:** owner-aware door routing is enabled in the bundled settings, including the Lake Kingdom swimsuit door candidate. Native outfit requirements still apply.
- **Moon celebrations:** extended collector-aware routing through nested animation, pose, camera and cleanup helpers for P2 Moon pickups.
- **Carried items:** scoped native hold-matrix and position calculations to the player's carrying sensor, addressing seeds appearing over P1 when carried by P2.
- **Manual recovery:** press **L + R (LB + RB on Xbox)** on either controller to request a bubble toward a safe teammate.
- **Uproot assistance:** press **ZL + ZR (LT + RT on Xbox)** while exactly one player controls an Uproot to summon a second independently initialized Uproot near the free player. Capture it normally with the free player's cap.

### Current limitations

These interaction changes are experimental and still need in-game confirmation in both player orders. Uproot summoning is specific to that capture. Automatic takeover and general capture duplication remain open. Some transitions, including 2D valves and checkpoint warps, use separate native paths. The Sand boss victory softlock and checkpoint warp freeze remain open. Native save functionality is enabled. Development Lab scenario reload remains diagnostic only.

See the [regression checklist](https://github.com/The-Power-0/OdysseyLocalCoop/blob/v0.1.0-alpha.13/docs/PLAYER_CONTEXT_COMPLETION.md) and [known issues](https://github.com/The-Power-0/OdysseyLocalCoop/blob/v0.1.0-alpha.13/KNOWN_ISSUES.md).

### Installation

Back up your saves and customized settings. Extract the Ryujinx ZIP and replace the previous OdysseyTogether folder in the game's mods directory, including both `exefs` and `romfs`. Enable Two Players from the pause menu. The Development Lab is off by default.
