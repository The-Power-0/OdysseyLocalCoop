## Alpha.14 — Experimental Motion Assist

**Target: Super Mario Odyssey 1.4.1 on Ryujinx (original Switch executable).**

This alpha adds an opt-in native button-to-motion adapter without an external controller bridge. Alpha 13 co-op interaction changes are retained.

- Enable or disable Motion Assist on each controller independently: hold **L3 + R3 for two seconds**, then release both.
- **L3** emits a shake impulse; hold it for repeated impulses.
- **D-pad Up / Down / Left / Right** request upward, downward, spin and homing motion patterns, respectively.
- While enabled, use **R3 + Down** or **R3 + Right** for displaced native button shortcuts. R3 alone remains native.
- Native motion samples are retained and augmented only during a requested pulse. Alpha 13's **LB + RB** and **LT + RT** remain unchanged.
- Per-player state is saved separately on the emulated SD card where available. Defaults are off until gameplay calibration is complete.

**Experimental:** The gesture presets and SDK adapter require validation in Ryujinx. There is no guarantee that each preset will produce the intended Odyssey throw or capture action; the Right preset is a shake pattern intended for use with Cappy already out. Use standard Pro Controller slots 1 and 2. If native sensor samples are unavailable, the adapter leaves controls unchanged. The toggle is reported in the emulator log, not in a new pause-menu screen. Existing Alpha 13 campaign limitations remain.

See [the validation checklist and configuration](https://github.com/The-Power-0/OdysseyLocalCoop/blob/v0.1.0-alpha.14/docs/MOTION_ASSIST.md).

### Installation

Back up saves and customized settings. Replace the previous OdysseyTogether folder with the Ryujinx ZIP containing `exefs` and `romfs`; do not stack versions.
