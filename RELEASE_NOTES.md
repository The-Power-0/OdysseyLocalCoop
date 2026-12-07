## Alpha 15 — Unified Transition Engine

**Experimental prerelease for Super Mario Odyssey 1.4.1 on Ryujinx.**

- Coordinates native 3D door and pipe entry with a partner join window and scene-generation-scoped transaction.
- Observes native stage travel while suppressing interfering mod camera/recovery/input behavior; retains native 2D pipe behavior.
- Adds a bounded watchdog for mod-owned coordination and a read-only TRANSITION CHECK in Development Lab.
- Retains Alpha 14 Motion Assist and existing health, oxygen, wardrobe and interaction fixes.

All ten host regression suites pass. Release automation builds and verifies the native package before publishing; in-game verification remains pending. The watchdog cannot repair a native loading hang. See the [transition validation checklist](docs/TRANSITION_ENGINE.md).

Back up your saves, replace the full prior OdysseyTogether mod folder with the attached Ryujinx ZIP (do not stack), and keep Alpha 14 as a rollback.
