## Ownership Core

- Centralized player, controller, Cappy and capture ownership across gameplay systems.
- Added scene-generation checks to prevent stale ownership during transitions, recovery, health pickups and capture demos.
- Separated Moon and capture event attribution from native player-query redirection.
- Added experimental P2 door routing for 1.4.1, disabled by default.
- Added opt-in boss and cinematic ownership diagnostics.

**Validation:** automated build and regression checks passed on the development source. Native gameplay validation is still pending; boss-specific cinematic control is not fixed. Enable `experimental.door_ownership=1` and `debug.story_ownership=1` in the mod's settings only on a backed-up test save.

[Installation and compatibility](https://github.com/The-Power-0/OdysseyLocalCoop#installation) · [PR #63](https://github.com/The-Power-0/OdysseyLocalCoop/pull/63)
