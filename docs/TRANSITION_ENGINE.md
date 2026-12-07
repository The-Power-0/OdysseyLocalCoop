# Alpha 15 test candidate: shared transition lifecycle

Based on Alpha 14 (c037d10). Primary target: Odyssey 1.4.1 original Switch executable in Ryujinx. No new executable offsets or hooks; existing validated entry points are reused.

## Scope

- 3D doors/pipes: accepted native bind starts a generation-scoped transaction, waits up to 180 entrance updates for the other player (about three seconds at 60 updates/sec), releases early on partner join, then observes native bind completion. Preserve the native 2D pipe path.
- Native stage requests (including the existing P2 Spark Pylon handoff): suppress custom separation recovery, shared camera midpoint and Motion Assist while the request is active. Native stage loading remains authoritative.
- Stage and mode rebuild reset pending actor references and coordination. Poll watchdog releases mod-owned waiting/coordination after 600 poll updates; it does **not** clear native loading flags, force scene reload, resurrect actors or alter saves. Timing depends on native update cadence; a stalled engine may stop polling.
- Existing health, oxygen, carry, moon, wardrobe and capture adapters remain untouched. Captured or down partners are not forcibly moved by the existing placement adapter.
- Development Lab: set debug.menu.enabled=1, open with Minus, cycle D-pad Up to TRANSITION CHECK, press A twice. Displays policy self-check and current phase/result in log. This is read-only, not a gameplay simulation. Existing movement/reload checks are blocked while coordination is active.

## Ryujinx validation (not yet executed)

| Case | Expected |
| --- | --- |
| P1/P2 initiate 3D pipe with partner near/far | Early join or grace expiry; both exit; camera/control restored |
| P1/P2 initiate 3D door, including costume gate | Native eligibility unchanged; partner joins where permitted |
| P2 joins after expiry; simultaneous different doors | No second mod transaction |
| Partner captured/down/bubbled at entrance or during transit | No unsafe placement or capture cancellation by engine; normal recovery afterward |
| Long-distance pipe | No separation bubble during transit; native camera wins |
| 2D valve/pipe | Original behavior unchanged |
| P1/P2 Spark Pylon, checkpoint/painting/world travel | Native stage handoff retained; new scene resets transaction |
| Sand boss with P2 down; Metro victory | No added recovery interference; verify original cinematic and save progression |
| Solo and co-op mode switches | No stale wait or control suppression |
| Motion Assist and LB/RB, LT/RT | No injected motion during coordination; normal behavior afterward |
| Lab context, reload preflight, transition check | Two-confirm actions; no native reload or save mutation |
| Health, oxygen, Crazy Cap, Moon/carry | Alpha 14 regression checks |

Capture redacted logs containing TRANSITION and P0-LAB TRANSITION. Mark PASS/FAIL/BLOCKED per case. If native load hangs, do not interpret watchdog release as successful recovery. Roll back by replacing the candidate mod with Alpha 14, not stacking versions.
