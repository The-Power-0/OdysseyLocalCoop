## Core Player Architecture — alpha.12 test prerelease

**Target: Super Mario Odyssey 1.4.1, Ryujinx.** This is a test prerelease, not a gameplay-validated stable build.

### What's new

- **Shared air bubbles:** one accepted bubble replenishes both active players' oxygen, whether P1 or P2 collects it. No second bubble is needed. Solo retains native behavior; downed/uninitialized players are not revived by an oxygen award.
- Core Player Context Resolver: generation-aware player ownership, health and oxygen routing, retaining established health, recovery and wardrobe logic.
- Candidate P2 Moon celebration routing and shared Moe-Eye sunglasses visibility. Exact native callsites are checked before patching.
- Extra P2 stage-area transition guards and lifecycle diagnostics.
- Development Lab: read-only PLAYER CONTEXT and RELOAD CHECK options.

### Testing and known limitations

Host regression tests and package verification are required by the publishing workflow. Actual gameplay validation is still pending. The Sand boss victory softlock with P2 down and checkpoint warp freeze remain open. Native scenario reload is disabled; the new preflight is diagnostic only. See [the regression checklist](https://github.com/The-Power-0/OdysseyLocalCoop/blob/release/v0.1.0-alpha.12/docs/PLAYER_CONTEXT.md) and [known issues](https://github.com/The-Power-0/OdysseyLocalCoop/blob/release/v0.1.0-alpha.12/KNOWN_ISSUES.md).

### Installation

Back up your saves. Replace the existing OdysseyTogether mod folder with the folder inside the new Ryujinx ZIP, keeping both exefs and romfs. Do not layer versions. Enable Two Players from the pause menu. Debug menu is off by default.
