# OdysseyTogether

**Two full players. One shared adventure.**

OdysseyTogether is a shared-screen local co-op mod for Super Mario Odyssey. Play as two independently controlled characters with a second controller, rather than the game's standard Mario-and-Cappy mode.

[Download the latest prerelease](https://github.com/The-Power-0/OdysseyLocalCoop/releases) · [Changelog](CHANGELOG.md) · [Report a bug](https://github.com/The-Power-0/OdysseyLocalCoop/issues)

## Features

- Two independently controlled characters with configurable P2 appearance.
- Two-player Crazy Cap shops and wardrobes. The player who opens a menu controls it. P2 starts with the Luigi cap and outfit and can change either piece independently.
- Shared camera with adaptive zoom and partner-directed recovery bubbles. Press **L + R (LB + RB on Xbox)** to request manual recovery.
- Experimental group travel through 3D pipes and doors, including a partner join window and generation-scoped transition coordination (Alpha 15). See [transition validation](docs/TRANSITION_ENGINE.md).
- Experimental Uproot assistance with **ZL + ZR (LT + RT on Xbox)** to summon a second Uproot for normal capture.
- Separate player health, damage and recovery systems.
- Shared underwater oxygen refills: one air bubble replenishes both active players. Shared Life-Up Hearts. (Alpha.12 candidates; gameplay retest pending.)
- Native pause-menu switching between one and two players.
- Metro boss victory handoff protection candidate (Alpha 18; [playtest plan](docs/METRO_VICTORY.md)).
- Motion Assist game-port correction and direct Moon cinematic actor routing (Alpha 17; [test plan](docs/ALPHA17_TEST.md)).
- Experimental interaction/cinematic ownership and capture protection (Alpha 16; [validation plan](docs/INTERACTION_ENGINE.md)).
- Experimental independent Motion Assist shortcuts for emulated Pro Controllers (Alpha 14; opt-in).
- Optional coin/Moon competition and development diagnostics.

Individual interactions and story sequences are still undergoing regression testing.

## Installation

**Target:** Super Mario Odyssey **1.4.1** on Ryujinx, using the original Switch executable.

1. Configure two controllers and confirm the game version is 1.4.1.
2. Right-click Odyssey in Ryujinx and select **Open Mods Directory**.
3. Back up your saves and disable or remove previous co-op mods, including the standalone OCoop Guide.
4. Extract the Ryujinx ZIP from [Releases](https://github.com/The-Power-0/OdysseyLocalCoop/releases). The mods directory should contain one `OdysseyTogether` folder with `exefs` and `romfs` inside.
5. Launch the game, enter a stage and select **Two Players** from the pause menu.

To upgrade, replace the previous mod folder rather than layering multiple versions. Save your customized settings separately before replacing it.

## Configuration

Edit the installed `OdysseyTogether/romfs/OCoop/settings.ini` with Ryujinx closed. Settings control camera behavior, P2 appearance, recovery timing, optional competitions and developer tools. Two-player Crazy Cap is enabled by default. The development menu and detailed wardrobe tracing are off. Alpha.13 enables experimental door ownership by default in the bundled settings. See the [interaction regression checklist](docs/PLAYER_CONTEXT_COMPLETION.md) for current gameplay validation.

### Motion Assist (experimental)

Hold **L3 + R3** for two seconds on either controller during normal gameplay, then release both sticks. Enablement is independent for P1 and P2. Motion Assist starts off; you can also set `motion.assist.p1=1` or `motion.assist.p2=1` in the INI before first use. The stick-click toggle takes precedence when saved. See the [Motion Assist checks and controls](docs/MOTION_ASSIST.md).

### Transferring a save

For a move to another Ryujinx installation, copy the game save and the matching `OCoopCloset*.bin` files from the root of the emulated SD card. Those files store P2’s equipment. Older wardrobe records in the game save are still read when upgrading.

## Compatibility

| Target | Status |
| --- | --- |
| Odyssey 1.4.1 / Ryujinx | Primary release target |
| Odyssey 1.0.0 | Inherited development build; not the current release target |
| Odyssey 1.3.0 | Not a supported release target |
| Physical Switch / Atmosphere | Experimental; not fully validated |
| Online multiplayer, split-screen, 3–4 players | Not supported |

**Alpha software:** back up your saves. Full campaign compatibility is not established. Metro boss, Lake painting, Lost Kingdom recovery and other story edge cases remain under investigation. Avoid switching modes between defeating Topper and reaching Cascade; see [known issues](KNOWN_ISSUES.md) and [#11](https://github.com/The-Power-0/OdysseyLocalCoop/issues/11) for the Cap Kingdom workaround.

## Development

The priority is a dependable two-player campaign before expanding multiplayer features. Current work centers on story progression, player ownership, health and recovery, captures, bosses and cinematics, followed by camera and interface polish.

- [Progress and roadmap](PROGRESS.md)
- [Open issues](https://github.com/The-Power-0/OdysseyLocalCoop/issues)
- [Development Test Lab](docs/P0_TEST_LAB.md)
- [Contributing](CONTRIBUTING.md)
- [Build and package workflow](.github/workflows/build.yml)

<details>
<summary>Build from source</summary>

Clone the repository with its pinned ExLaunch submodule:

```powershell
git clone --recurse-submodules https://github.com/The-Power-0/OdysseyLocalCoop.git
Set-Location OdysseyLocalCoop
.\scripts\build.ps1 -UseDocker -GameVersion 1.4.1
.\scripts\package.ps1
.\scripts\verify.ps1
```

The build scripts also support a local devkitPro installation. Outputs are written to `artifacts/`. Passing compilation and package verification does not certify native gameplay behavior.

</details>

## Credits & license

Based on [Gudui's Odyssey Local Co-op](https://github.com/Gudui/OdysseyLocalCoop), with executable compatibility work from [Colbster937](https://github.com/colbster937/OdysseyLocalCoopPlus) and [ExLaunch](https://github.com/shadowninja108/exlaunch). See [credits](CREDITS.md), [third-party notices](THIRD_PARTY_NOTICES.md) and the [GPL-2.0-only license](LICENSE).

OdysseyTogether is an unofficial fan project, not affiliated with Nintendo. Do not submit game executables, ROM dumps, keys, firmware or private game assets.
