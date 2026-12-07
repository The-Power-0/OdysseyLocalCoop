# Alpha 16 — Interaction & Cinematic Engine

Base: Alpha 15 source 581ba37 (itself based on Alpha 14). Target: SMO 1.4.1 original Switch executable on Ryujinx. This is an experimental prerelease; runtime validation is pending. No new executable offsets or hooks, no save format changes, no proprietary assets added.

## Changes and scope

- The accepted 3D Moon ledger keeps up to four opaque Moon identities and owner tokens per scene. Only accepted fresh 3D events with direct actor/cap/capture provenance are eligible. Unrelated repeat/2D/rejected collections cannot overwrite another Moon's animation owner. Unknown, conflicting or stale identity falls back to native behavior. The existing verified native GetShine state scopes only the matching P2 collector's holder. This is not a proof that every story/Multi Moon ceremony uses these hooks.
- Carry pose routing checks the native sender sensor and live actor identity; P2 routing requires a verified holder and matching generation. Unknown and P1 paths use the original behavior. No proximity-based throw owner or native carry-state writes.
- The capture-demo shield remembers the exact active capture identity and generation. Repeated start callbacks preserve mod-injected protection; end callbacks only clear the corresponding bit. This does not add new capture types or reticles.
- The delayed terminal-recovery path defers while either player is in a native demo or Alpha 15 transition, allowing normal native victory/cinematic logic to finish first. No forced victory, resurrect, save, stage reload, or boss-specific actor substitution. Existing native anchor validation remains authoritative. A native softlock may still prevent progress and must be reported.
- Existing verified talk-start/decide callsites use an unambiguous connected physical-port owner when available. A short startup grace preserves deferred talk start. At these exact decide callsites a disconnected or remapped known owner cannot silently hand control to another player. Unknown start ownership and other callsites remain native; the existing native dual-port cancel and Crazy Cap adapters remain in place.
- Development Lab adds INTERACTION CHECK: policy self-test plus live demo/terminal flags in log. It is read-only and does not manufacture interaction events.

## Validation

Host tests (C++17, strict warnings) cover Moon matching/eviction/rejection, capture shield duplicate callbacks, scene reset, controller ambiguity/reconnect and deferred recovery. Native compile/package and the following Ryujinx gameplay tests are separate gates.

| Scenario | Expected |
| --- | --- |
| P1/P2 regular 3D Moon, Multi Moon, cap-assisted or capture-assisted detection | Native award once; correct model/camera if matching verified state |
| P2 Moon then unrelated repeat or 2D collection | Earlier matching 3D actor remains eligible; no stale owner after stage change |
| Wooded seed carry, rotate, throw with each player | Object follows and leaves correct hands; partner cannot steal pose |
| Both players captured; one starts another capture/demo; duplicate callbacks | Existing capture protected; native control restored after ending |
| Sand boss final stomp while P2 down; reverse where feasible | No mod-forced recovery during either demo; victory, save and both controls verified |
| Metro boss and story subarea | Complete cinematic and progression; report any white screen; not a claimed fix |
| P1/P2 generic NPC and Crazy Cap | Correct verified decide owner, simultaneous input falls back safely, cancel still works; shop/wardrobe remains usable |
| Disconnect/reconnect or remap owner during a talk | No stale decide routing; reconnect and test again |
| Shared sunglasses, Uproot, health, oxygen, moon credit, guide, Motion Assist | No regressions from Alpha 14 |
| All Alpha 15 transition tests | No regressions across doors, pipes, 2D, map, pylon and stage rebuilding |
| Lab menu, P1 Up/Minus/A twice | Eight entries; INTERACTION CHECK displays PASS and logs state; no save or actor changes |

Use a disposable backed-up save. Replace the entire mod directory with the matching verified ZIP (do not stack). Enable `debug.menu.enabled=1` with Ryujinx closed to run the lab; turn it off for normal play. Record redacted log lines containing INTERACTION, OWNER, STORY cinematic and TRANSITION. Roll back to Alpha 14 if a candidate hangs. Report PASS/FAIL/BLOCKED per case.

Open work: actual boss victory ownership and all story scripts need verified native callsites; independent tank aiming, other capture-specific abilities and generic dialogue cancellation ownership are not completed by this candidate. Do not close issue #16, #40, #47 or #53 until runtime evidence supports it.
