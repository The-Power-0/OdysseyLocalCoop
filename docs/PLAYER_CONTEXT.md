# Core Player Architecture — alpha.12 test prerelease

Baseline: released alpha.11, commit e63c1bf86670643b46d310ac77ec9e95b4f00ac6.
This is the alpha.12 test prerelease design and regression checklist. Runtime candidates are not validated fixes.
The public main branch was still alpha.10 at the time of this audit.

## Audit and design

| Subsystem | Existing implementation | Alpha.12 decision |
| --- | --- | --- |
| Native identities | `players::ActorAt`, `ActorFromHolder`, `SlotOf`, holder count, raw query bypass | Reuse native registry; generation-check full scans via `ActorContext` |
| Scope and lifecycle | `QueryScope`, `EventScope`, `GenerationScope`, `SceneBoundary` at spawn and guarded stage teardown | Retain, no additional native hook or global actor cache |
| Health | P1 native save HP, P2 private HP, damage/death judges, assist, item-specific heart scopes, shared Life-Up/Moon heals | Resolve direct actor and related sender through value-only context; preserve existing arithmetic and eligible shared awards |
| Oxygen | 1.4.1 guarded AirBubble receive and delayed refill adapter | Snapshot sender before native callback, retain only accepted collector context, consume once, re-resolve both active recipients |
| Capture | Existing verified keeper chain for cap/active capture aliases | Reuse for health/oxygen; scoped native Moe-Eye glasses predicate checks P2 after P1, no capture mutation |
| Wardrobe/shop | Crazy Cap controller port ownership, generation-aware recovery and separate save journal | Leave validated ownership and UI hooks intact |
| Transitions | Scoped pipe/painting routing, Spark Pylon rider handoff, guarded stage boundary, experimental door hook | Keep native and scripted pylon paths; guard additional P2 stage-area polling, trace transitions. No claimed warp or boss fix |
| Moon | Existing semantic ownership and shared heal, prior celebration branch | Build-checked exact GetShine callsites; same-generation accepted Moon identity; candidate only |

`player_context.hpp` centralizes a value-only identity token (slot, source, generation) and pure effect routing; it does not rewrite global native queries. The resolver itself uses no new offsets, trampoline hooks, model files or persistent player pointers; the separate Moon/sunglasses adapters preflight and patch exact 1.4.1 direct calls.

Personal health: known P2 routes to the existing private counter. Ordinary native calls without an attributable player still run the original function (they may not be player events). Stale resolutions are suppressed. A native accepted co-op bubble refills both active players, including when the sender alias is unresolved; missing, duplicate and stale awards are suppressed. Solo awards preserve native behavior. Shared Life-Up/Moon healing retains its original native P1 call and P2 eligibility, with an extra same-generation check.

This is not a general replacement of all native event dispatch. In particular the unknown generic health path, delayed award table saturation, and availability of native actor aliases are runtime validation risks. No new scene or save mutations were added. New logs are bounded per path, enabled by existing debug menu or story ownership setting: `CONTEXT path=... slot=... source=... generation=... current=... effect=...`. Slots: 0=P1, 1=P2, -1=unresolved; effects: 0=native, 1=private P2, 2=skip, 3=shared. Shared heals retain existing PATCH-0009 logs.

## Development Lab and manual regression

Install the alpha.12 1.4.1 Ryujinx test prerelease, and replace both exefs and romfs together. Use a disposable backup of your save and keep the old mod outside the active mod directory. Debug menu is off by default. Enable `debug.menu.enabled=1` in settings.ini and restart. The public alpha.11 lab contains four presets; alpha.12 adds PLAYER CONTEXT and RELOAD CHECK. RELOAD CHECK is read-only and does not invoke the previously failing native reload.

1. Enter a normal stage with both players alive. P1 Minus shows/hides lab; cycle D-pad Up to PLAYER CONTEXT; press A twice. Expect CONTEXT PASS and a log with slots 0/1/0 and ACTIVE/ACTIVE. It is read-only; health and position must remain unchanged. A first press followed by navigation or hiding must cancel confirmation.
2. Repeat after changing stages and after returning to two-player mode. Confirm generation advances. Repeat in a fresh game session.
3. With P1 HP=1 and P2 HP=6, damage P2; only P2 loses one. Reverse roles; P1 takes native damage, P2 remains unchanged. Repeat regular and forced damage, recovery and both-player terminal case.
4. Collect ordinary and 2D hearts with P1 and P2 at different health; repeat with an active capture where possible. Verify Assist personal recovery, max-health gates, and both players receive Life-Up regardless of collector. Confirm personal full heal and shared Moon healing retain alpha.11 behavior.
5. In Lake Kingdom, deplete both oxygen meters, then collect bubbles separately with P1 and P2, including alternating and near-simultaneous collections. Both active players refill on the first bubble; check AIR BUBBLE and CONTEXT traces, with recipients=3 for two active players. Continue swimming, collect additional bubbles, and repeat after stage travel. Confirm solo bubble refill works. A confirmed pickup with an unknown sender still refills both; missing or duplicate awards must never write stale actor state.
6. Run RELOAD CHECK; expect PREFLIGHT PASS (NO RELOAD) only when co-op is active, both players safe, save idle and no mode rebuild pending. Repeat with a player airborne or captured; expect blocked, no scene mutation. Test P2 regular Moon and Multi Moon celebrations and both players wearing Moe-Eye glasses; check native P1 and solo behavior.
7. Regression: Spark Pylon both ways, pipes, paintings, captures (including simultaneous), Crazy Cap and wardrobe P1/P2, stage travel, recovery and camera. Recheck Sand boss completion and warp white screen as existing open defects, not as fixes claimed here.
8. Test 1.0.0 separately before claiming parity; the guarded air-bubble adapter only exists on 1.4.1. Host tests cannot validate native ABI or gameplay.

Attach redacted logs and the exact build SHA, with PASS/FAIL/UNTESTED per step. Do not upload game executables, keys, or save files.
