# OdysseyTogether v0.1.0-alpha.9 — Ownership Core

Experimental stability prerelease for **Super Mario Odyssey 1.4.1 on Ryujinx** (original Switch executable). Builds on the alpha.8 independent health fix. Back up your saves; this is not a campaign-verified build.

## What's new

- Centralized scene-local actor, controller, sensor, Cappy and capture ownership resolution. Explicit identity queries no longer inherit unrelated interaction redirects.
- Generation-scoped ownership and scene-boundary protection for pipes, paintings, Spark Pylon handoffs, NPC prompts, health pickups, capture protection, coin rewards and recovery.
- Moon and capture event attribution is separate from native cinematic control. Shared story progression and existing Moon healing rules are retained.
- **Experimental door bind routing:** candidate adapters for same-stage and stage-changing handle doors on 1.4.1, checked against the known executable build ID and a conservative entry-instruction guard. Native routing remains the default; set `experimental.door_ownership=1` only on a backed-up test save. A skipped candidate is not a fix.
- **Boss/cinematic investigation:** set `debug.story_ownership=1` to log bounded cinematic participant, synchronous event initiator, last accepted Moon correlation and stage-request evidence without enabling the Test Lab. These observations do not yet fix boss-specific control or cinematic framing.
- Includes alpha.8 independent health/Life-Up routing and earlier camera, recovery, guide and startup changes.

See [PR #63](https://github.com/The-Power-0/OdysseyLocalCoop/pull/63) and [ownership architecture/testing](docs/PLAYER_OWNERSHIP.md).

## Install / upgrade

1. Confirm Odyssey 1.4.1 in Ryujinx; configure two controllers and back up the save and previous mod.
2. Right-click Odyssey, choose **Open Mods Directory**. Disable/remove competing co-op mods, including the separate OCoop Guide.
3. Extract the verified Ryujinx ZIP into that directory, leaving one `OdysseyTogether` folder containing `exefs` and `romfs`.
4. Launch, enter a stage, and select **Two Players**. Keep the default door setting for the baseline pass.
5. To test the door candidate, close Ryujinx, edit `OdysseyTogether/romfs/OCoop/settings.ini`, enable `experimental.door_ownership=1` and `debug.story_ownership=1`, then test both initiators and return to defaults if a transition fails.

## Validation and limitations

Publication is gated on ownership/health/recovery host tests, the English guide test, and building, packaging and verifying the 1.4.1 ZIP. This does not establish native gameplay correctness. The alpha.9 architecture and experimental door adapters have not been playtested. The entry guard alone does not prove the door ABI or ownership semantics; candidate hooks can be skipped. Boss-specific cinematic ownership is still diagnostic, not a confirmed fix. Metro boss white-screen, Lake painting, Lost lava and simultaneous death remain open. Issues #39 and #40 remain open pending gameplay validation.

Do not upload Nintendo assets, executable dumps or keys. Unofficial fan project based on Gudui's Odyssey Local Co-op and Colbster937's executable compatibility work; see CREDITS.md and THIRD_PARTY_NOTICES.md.
