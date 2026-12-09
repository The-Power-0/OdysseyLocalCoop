## Alpha 17 — Motion Assist & Moon Ownership

**Target: Super Mario Odyssey 1.4.1 on Ryujinx (original Switch executable).** Experimental prerelease.

- Correct Motion Assist's game-port mapping for P1 and P2; poll raw input when the native pad callback is absent, with bounded diagnostic logging.
- Add signature-checked direct scene getter routing for the accepted Moon collector, alongside the Alpha 16 interaction engine.
- Add opt-in native ownership traces for Rocket Flowers and Cloud Kingdom Bowser's boxing-glove hat. These are diagnostic only: shared stacking boosts and P2 boss-hat control are not implemented yet.
- Preserve existing transition, recovery, capture and wardrobe behavior; extend regression tests.

See [Alpha 17 playtest protocol](docs/ALPHA17_TEST.md) and [Motion Assist](docs/MOTION_ASSIST.md). Native gameplay validation remains pending, including Metro boss progression and the reported Vulkan device-loss crash. Back up your save and replace the full previous mod folder; do not stack versions.
