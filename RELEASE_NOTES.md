## Alpha 18 — Metro Kingdom Victory Handoff

**Target: Super Mario Odyssey 1.4.1 on Ryujinx (original Switch executable).** Experimental prerelease based on Alpha 17.

- Candidate for the Metro boss endless white-screen softlock ([#2](https://github.com/The-Power-0/OdysseyLocalCoop/issues/2)): guard the native victory-to-Main-Moon-to-city transfer against competing co-op recovery and traversal operations, and retain the native scripted actor throughout this specific sequence.
- Record boss victory, Main Moon, wipe, City end and native stage request phases. Bounded stall reports never override native save, wipe or loading conditions.
- Add read-only METRO CHECK in the Development Lab and a regression suite covering solo, stale generations, duplicate callbacks, phase progression and stall reporting.
- Retain Alpha 17 Moon ownership and Motion Assist fixes outside the protected Metro victory. Rocket Flowers and Bowser hat changes remain diagnostic only.

[Metro playtest plan](docs/METRO_VICTORY.md). Gameplay validation is pending: issue #2 is not confirmed fixed, and no physical Switch result is claimed. Back up your save, replace the full previous mod folder, and verify progression survives restarting.
