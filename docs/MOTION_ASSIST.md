# Motion Assist — Alpha 14

Experimental adapter for Odyssey 1.4.1, standard emulated Pro Controller Npad IDs 0 and 1. No PC bridge or new emulator fork. The adapter resolves SDK input symbols at runtime and does not guess game motion-function offsets. It only augments native connected six-axis samples during a requested impulse. If the required SDK symbols, native samples or player port ordering cannot be confirmed, it leaves the original controls intact.

## Controls

| Xbox | Motion Assist enabled |
|---|---|
| L3 + R3 for 2 seconds, release both | Toggle this player's assist |
| L3 / hold | Single / repeated shake |
| D-pad Up | Upward impulse |
| D-pad Down | Downward impulse |
| D-pad Left | Spin impulse |
| D-pad Right | Homing shake impulse (Cappy already out) |
| R3 + D-pad Down / Right | Native displaced shortcuts |
| R3 | Native camera input |
| LB + RB | Alpha 13 manual bubble |
| LT + RT | Alpha 13 Uproot summon |

When disabled the original bindings remain, except the deliberate two-stick toggle. Gesture directions and strengths are provisional; a recognized impulse is not a guarantee of the requested action. In gameplay, press modifier and direction together, and release fully after the toggle.

## Configuration and diagnostics

The defaults in `romfs/OCoop/settings.ini` are `motion.assist.p1=0` and `motion.assist.p2=0`. The independent runtime choices override these defaults if persisted successfully in `OCoopMotionP1.bin` and `OCoopMotionP2.bin` at the root of the emulated SD card. To reset to INI defaults, close the game and remove only those two files. The regular game save is untouched. If the SD mount fails, the shortcut remains session-only.

Look for `Motion Assist SDK adapter installed`, then `Motion Assist P1=... P2=...`, and `P1 Motion Assist ON (saved)` or `P2 Motion Assist OFF (saved)` in Ryujinx logs. If a sensor is not reported, the adapter will not consume the controls or toggle. Both emulated Pro Controller slots require native six-axis state delivery; try enabling motion in Ryujinx if the controller returns no sensor samples. No physical gyro is required for the impulse math.

## Gameplay validation checklist

Host tests cover the policy only. Test on backed-up saves before declaring gesture recognition or campaign compatibility validated.

- [ ] Boot 1.4.1: no crash; both controllers move independently with assist off.
- [ ] Hold both clicks on P1 for two seconds, release, P1 enables only; then repeat for P2.
- [ ] Toggle off each independently, check saved log and restart persistence.
- [ ] One enabled, one disabled: D-pad and L3 affect only the enabled player's input.
- [ ] Test upward/downward/spin throws, then homing with Cappy already out; note actual gestures.
- [ ] Hold L3 while rolling, climbing, swimming and using a shake-dependent capture; note actual behavior.
- [ ] Test real gyro pass-through with assist off and on.
- [ ] Check pause/map navigation, snapshots, amiibo shortcuts, Crazy Cap, cutscenes, bubbling and Development Lab.
- [ ] Check transition, reconnect and death while held; require release before another gesture.
- [ ] Verify LB+RB manual bubble and LT+RT Uproot summon.
- [ ] Confirm disabled or disconnected sensor does not consume buttons.

Known limitations: sensor delivery, impulse calibration, UI entry guards and standard slot mapping need emulator testing. No new settings screen or on-screen notification is included in this first adapter. Do not treat the host tests as native gameplay validation.
