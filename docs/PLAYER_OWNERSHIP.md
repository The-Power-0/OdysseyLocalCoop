# Player ownership architecture — issues #39 and #40

## Contract

- A native actor or holder lookup must be borrowed from the current live scene. A registered actor does not establish that it is alive or can accept an interaction.
- Explicit identity scans use `players::ActorAt` or `players::ActorFromHolder` and bypass native query redirection. Controller ports are resolved dynamically, not inferred from player slot numbers.
- Semantic `EventScope` records the initiating slot and source independently of `QueryScope`, which redirects native index-zero queries only in reviewed interaction paths and only for the matching holder. Neither scope may survive a scene generation change.
- Unknown or ambiguous identities stay unresolved; shared game progression is never assigned a new per-player save owner.
- Snapshot the initiator before calling native code. Check the scene generation after return before modifying scene-local actor state or crediting the mod's competition sidecar.
- Capture ownership uses the existing verified 1.4.1 PlayerHackKeeper chain only when the relevant adapter permits cap/captured actor senders.

## Native integration and evidence

| Path | Current integration | Runtime verification |
| --- | --- | --- |
| Dokan pipe / painting | Existing receive-message hooks, exact holder query scope | Both directions, both players; test solo |
| NPC conversation | Existing nearest-player prompt hook, exact holder query scope | Prompt, start, advance, cancel |
| Spark Pylon | Existing scripted exit and stage poll; generation-tagged rider handoff | Both riders, verify travel completes |
| Moon | Existing accepted ShineGet/2D receive-message hook; pre-call owner snapshot; semantic scope only | Regular, repeated and event Moons; native story and healing behavior unchanged |
| Capture setup/end | Existing 1.4.1 keeper hooks; semantic owner trace only | Both players and simultaneous captures |
| Coins / 2D blocks | Existing sender attribution, pre-call snapshot and generation guard | Optional competition score, native coin totals, repeated collections |
| DoorWarp / DoorWarpStageChange | 1.4.1 candidate hooks guarded by build ID and conservative entry shape; P2 direct bind routing opt-in only | Verify actual entry, accepted binds, same-stage and cross-stage doors for each player |
| Boss / cinematic | Existing demo hooks trace participant, synchronous initiator and last accepted Moon correlation; no native boss-control rewrite | Cloud Bowser hat, Wooden boss capture, Metro victory; record actual event initiator and progression |

The semantic Moon/capture scopes do not route native cinematic focus or boss control. They also do not change native Moon healing policy. Do not close #39/#40 based only on CI.

## Runtime diagnostic procedure

Enable the existing Development Lab debug menu in settings.ini. Open the menu after spawning and after changing stage; the log reports scene generation, each player's availability and controller port. The following bounded trace is emitted for observed events:

```text
[OCoop] OWNER event=3 owner=1 source=1 generation=2 accepted=1 stale=0
```

This is an illustrative line, not captured gameplay evidence. Event codes: 1 pipe, 2 painting, 3 Moon, 4 capture, 5 capture end (6 experimental door, 7 boss and 8 cinematic reserved for future reviewed adapters). Owner 0 is P1; 1 is P2; -1 unresolved. Source 0 unknown, 1 actor, 2 cap, 3 active capture. An accepted stale event must not credit the new scene. Traces are limited to 48 per event kind per session; absence of a trace is not proof the interaction did not occur. Pipe bind traces include P1, P2 and unresolved owners when the debug menu or story ownership trace is enabled. The menu also logs controller connectivity and whether the resolved ports are distinct.

Test on a disposable 1.4.1 Ryujinx save before playing the main save. Repeat on 1.0.0 before claiming parity; hardware validation is separate. Report build commit, game version, controller configuration, initiator, expected/actual outcome, and redacted [OCoop] trace. Never attach game dumps, keys or executable files.

### Required regression order

1. Solo boot and two-player mode restart; validate P1 controller, P2 controller, generation changes.
2. P1/P2 mixed HP, hearts, Life-Up and captured pickups (PR #62 baseline).
3. P1/P2 pipe, painting and Spark Pylon transitions. Check both players retain control and return safely.
4. Ordinary capture and release by each player; concurrent captures.
5. Regular, repeated and event Moons; optional competition score and native shared totals.
6. Doors, Cloud Bowser hat, Wooden boss and Metro victory: collect traces, compare both initiators, verify save/reload. No claim of a door or cinematic fix yet.
7. Stage travel, death/recovery, camera, and 1P/2P switch regression.

Host policy tests model nested events, unknown owners, holder reuse, scene invalidation and capture aliases. Native execution still needs gameplay validation.

## Scene-local callback isolation

Health item and assist recovery scopes, capture-demo shield bookkeeping, and competition count-up attribution are generation-gated. Nested calls restore their previous state only within the same scene generation. Native actor lookups discard results if the generation changes, and a scoped redirect requires both registered actor identities to match the selected holder. This does not change the health award rules or add new native entry points.

## Obtaining a test build

Use the successful **Build release package** workflow for the exact commit of PR #63 you intend to test. Download the 1.4.1 Ryujinx artifact, extract the outer GitHub artifact ZIP if needed, and install the enclosed mod's exefs/romfs together, replacing the previous OdysseyTogether mod (do not leave competing copies active). Keep the previous working mod and a disposable save backup outside the active mod directory. Record the commit SHA with your results. Do not mistake a previously successful workflow artifact for the latest revision.

## Alpha.9 experimental door and cinematic investigation

In `romfs/OCoop/settings.ini`, `experimental.door_ownership=0` preserves default native routing. Set it to 1 for backed-up 1.4.1 test saves only; the guarded adapter routes only direct P2 BindStart/BindInit through the validated scene holder. Candidate installation checks the exact supported executable and a conservative AArch64 entry shape, but the full ABI and in-game behavior are unverified. Check boot logs for candidate installed/skipped. No new door hooks are installed on 1.0.0.

Set `debug.story_ownership=1` independently of the Test Lab to see bounded `OWNER event=6` door traces and `STORY cinematic` start/end/stage-request lines. Participant is the actor receiving the native demo call; initiator is only the currently scoped event's known owner, and lastMoon is merely a same-scene correlation, not proof of boss ownership. Do not infer a boss fix or change cinematic focus from these values. Compare P1 and P2 victory sequences in Metro, Cloud and Wooden Kingdom; record whether native progression persists and the exact caller offset. Door-specific behavior and boss/cinematic routing remain runtime-gated.
