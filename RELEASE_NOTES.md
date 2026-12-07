## Alpha 16 Test 1 — Interaction & Cinematic Engine

**Target: Super Mario Odyssey 1.4.1 on Ryujinx (original Switch executable).** Stacked on the unvalidated Alpha 15 candidate; not a stable or published release.

- Correlate accepted 3D Moon animation ownership with a bounded scene-local identity ledger.
- Guard carried-item pose routing and preserve injected capture-demo shielding across repeated start callbacks.
- Defer delayed terminal recovery during active native demos or coordinated transitions.
- Harden ownership at existing talk-start and decide callsites, with ambiguous input left native.
- Add read-only INTERACTION CHECK in the Development Lab and host-side regression tests.

See [the validation plan](docs/INTERACTION_ENGINE.md). All eleven host suites pass locally; native package and gameplay checks are pending. Boss victory and story softlocks are not yet verified fixed. Back up saves and replace the full previous mod folder; do not stack versions.
