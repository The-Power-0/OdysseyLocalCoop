## Alpha 15 Test 1 — Transition coordination candidate

Target: Odyssey 1.4.1 on Ryujinx. Generation-scoped 3D party warps, native stage request observation, camera and recovery suppression, poll watchdog, and Development Lab transition check. Existing Alpha 14 motion presets and interaction adapters retained. All ten host test suites pass locally; native package and gameplay validation are pending. Read docs/TRANSITION_ENGINE.md for installation, rollback and regression checklist.

Do not stack installs. Watchdog releases only mod gates; it cannot guarantee recovery from a native loading hang. This is an unpublished test candidate.
