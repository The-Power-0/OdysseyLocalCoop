# Crazy Cap — independent player appearance (#23)

## Implementation status

The first increment adds a host-tested wardrobe transaction policy. It is not yet wired to native menus. A diagnostic-only native UI confirm hook and existing layout/input hooks now support optional tracing. No native shop ownership routing, save writes, purchases, asset loading or runtime outfit changes are enabled.

## Native research

The [OdysseyDecomp GameDataFunction implementation](https://github.com/MonsterDruide1/OdysseyDecomp/blob/master/src/System/GameDataFunction.cpp) shows that getCurrentCostumeTypeName/getCurrentCapTypeName read the current GameDataFile and wearCostume/wearCap write into the same file. A player-query redirect alone cannot give P2 an independent appearance. The decompilation provides source-level evidence, not verified 1.4.1 addresses or ABI.

Our existing PATCH-0001 B constructs P2 with a copy of PlayerInitInfo, replacing body and cap pointers (+0x18/+0x20) before native initPlayer. This is a known spawn-time application path, not a safe live model-reload API. Do not call initPlayer again on a registered actor.

The comments in main.cpp identify rs::checkTriggerDecideWithRequestIcon as a Closet/CollectBgmSpeaker/CollectionList/HintPhoto path on the original executable. The generic NPC balloon hook is different. Determine the exact 1.4.1 closet and shop entrypoints and receiver subobjects before installing a hook. A generic override would affect unrelated UI.

## Planned adapter boundaries

1. Native prompt/open: resolve the actual initiating actor and controller via the ownership core; capture the verified native save slot and current scene generation. Start a ticket only when opening the native menu succeeds.
2. Native menu update: lock to that controller, including navigation, confirm and cancel. Keep scoped UI input separate from gameplay input. Invalidate on actor/port loss, stage rebuild, mode or save-slot change. Never retain native object pointers in the policy.
3. Preview: read native owned/available status; stage body and hat independently. Preview must not write the save or change either live character.
4. Purchase: native prices, inventory and coins remain authoritative. Invoke purchase exactly once, then confirm ownership. Equip-later leaves equipment unchanged. Do not redirect native currency or inventory.
5. Equip: preserve P1 native wear calls; for P2 intercept only the confirmed equip action at a verified callsite and maintain a separate outfit. Confirm how native model rebuild works before enabling this. Cancel reverts only unaccepted preview.
6. Persistence: verify save-slot identity and a writable save mechanism; version records, validate names against owned assets, handle save deletion/copy and account separation. Avoid modifying unknown Nintendo save layouts. Do not use controller port or global settings.ini as a save-slot key.
7. Stage spawn: consume validated P2 outfit for the current save; fallback to the original settings if absent or unavailable. Ensure native solo startup remains untouched.
8. Costume gates and special modes: route actual interacting player, not global equipped P1 data; handle paired costumes, 2D/8-bit, captures and random outfits separately.

## Tests

Host policy tests cover exclusive menu ownership, independent body/hat selection, preview isolation, failed or unowned selections, purchase-without-equip, cancellation, stale tickets, scene changes, save switches, controller reassignment and invalid name syntax. Name syntax alone does not establish a valid or owned game asset. Native adapter must verify that separately.

Runtime acceptance: use a disposable save on 1.4.1. P1 and P2 each open shop and wardrobe, browse, cancel, purchase with both coin types, equip now/later, mix hats and bodies, return to gameplay, travel, die and reload. Compare both models and save inventory/coins after every action. Test same item equipped on both players and switch save files. Confirm single-player and inherited 1.0.0 build are unchanged.

Do not upload proprietary binaries, game assets, keys or save data. Store only reviewed offsets, original integration code and sanitized traces.

## Phase 2: collect actual native menu callsites

The existing competition sidecar uses GameDataFunction::getSaveDataIdForPrepo, returning a signed 64-bit identity (not the visible save-slot index). The upstream decompilation corroborates this return type. The wardrobe policy accepts the full 64-bit nonzero key and stores separate in-memory records without eviction or disk writes. Before persistence, verify the identity's stability on reload and separation on new/copy/delete save operations; it must not be treated as a guaranteed unique slot identifier yet.

On the 1.4.1 test build, set `debug.wardrobe=1` in the installed `romfs/OCoop/settings.ini` while Ryujinx is closed. Boot a disposable save near Crazy Cap and avoid unrelated menus. This enables bounded layout archive/caller and accepted UI decide/left-stick caller traces. Existing controller routing is unchanged. The decide probe uses the existing 1.4.1 mapped native predicate, called exactly once, and is installed only on that executable target; no new native hook addresses were guessed. A caller offset is a return address, not automatically a hookable function entry. A missing trace does not prove the absence of a menu or input path.

1. Start near a wardrobe; open it with P1, move once, select a previously owned item, cancel. Try P2 alone next. Note which controller responds and whether the wardrobe opens.
2. Enter a gold-coin Crazy Cap shop, browse hats/body, cancel without purchasing; repeat the attempt with P2. Optionally repeat at purple-coin shop.
3. Repeat P1 equip with a different already-owned item on a backed-up save and note whether the stage changes or the actor refreshes in place.
4. Share the filtered `[OCoop] WARDROBE` lines from the portable Ryujinx log and the action/outcome sequence. No binary or asset upload is needed. Separate launches reset deduplicated trace budgets; layout and input callsites are now sampled independently.

This discovery step does not make P2 shopping functional. Native prompt/open, menu close and the equip/refresh routines still require verified callsites and runtime testing.

## Discovery run 1 — 1.4.1 Ryujinx

User reported 15 passes, 2 failures, 2 skips: P1 wardrobe works and P2 keeps its configured appearance; P2 gets a wardrobe prompt but cannot open it; P2 can open a shop but P1 controls the menu. P1 loses movement after a clothing change until P2 exits the shop area.

Sanitized observed timeline: native cloth_change_event at 01:52.152, stage exit at 01:53.189, new scene initialization at 01:54.165, P2 reconstructed at 01:54.184, P2 stage-exit request at 02:21.620, another initialization at 02:22.555. Native wardrobe equip rebuilds the stage in this tested scenario. Use this native reload as a candidate for P2 appearance application after independent equipment storage is verified. The actual reason for immobility is still unknown.

The original global trace budget was exhausted before the shop interaction (122 of 128 input lines were the same earlier left-stick caller 0x49d07c; no distinct shop/closet layouts survived). The follow-up build samples distinct layout and UI callsites with separate decide/stick budgets and reports both actors' control callback counts, native demo status and resolved ports, plus P1's native model names at stage initialization. It does not change gameplay routing or unlock movement.

Retest P1 equip and attempt movement immediately after reload; keep P2 moving briefly, then exit shop. Next, open P2 shop and press one navigation/confirm/cancel at a time, with P1 idle. Attempt P2 wardrobe. Send the complete log. Never infer hook entry points from return offsets alone.

## Discovery run 2 — actual wardrobe open and reload

The new trace confirms ClosetHead/ClosetBody/Closet layout initialization, and Shop/ShopBG layout initialization. P1 wardrobe open accepted at caller 0x4ffa30 (generation 5) before both demo flags became true; equip confirmation at 0x482718 immediately preceded the native clothing-change report. Generation 6 rebuilt P1 with MarioCaptain hat and P2 with its existing Luigi configuration. Both control tick counts reached 720 with native demo flags clear, ports 1/2, and P1's position unchanged while P2 moved. This rules out a missing control callback or the observed scene demo flag as the sole cause, not all native input restrictions. Added read-only PlayerInput disable-byte candidate sampling via the existing PlayerInfo chain. The shop conversation used TalkMessage decide callers 0x1e8e54 and 0x1e8d70; later confirmation at 0x1cb26c is not enough to identify exclusive shop navigation.

### V3 test

On a backed-up save, use debug.wardrobe=1 and experimental.wardrobe_input=1. The experimental change widens the native confirm predicate at the observed open caller only, on supported 1.4.1 and with two distinct connected controllers. The underlying request-icon helper may be shared by other objects; this does not establish actor ownership, exclusive navigation, or independent equip. Do not equip or purchase in a P2-initiated session; cancel with P1 if needed. Observe whether P2 can open the wardrobe while P1 stands away. Then P1 equips a different owned hat; test P1 movement and camera immediately, then P2 movement; send complete log. No save writes or forced input-flag changes were added. Disable the experimental setting for normal play.

## Discovery run 3 — activation accepted but wardrobe still closed

V3 confirmed the experiment enabled and the native confirmation predicate accepted repeated presses (01:25, 01:27, 01:33), while the demo did not begin until 01:42. The user reported P2 could not enter; this is consistent with actor selection/eligibility downstream of input, not proof of which predicate fails. On the subsequent costume reload (generation 6), both native demo flags and both sampled PlayerInput disabled bytes were zero, with continuing control ticks and ports 1/2. P1 remained immobile until P2 exited. Do not clear the input byte, force an end-demo, or claim a movement fix from these traces.

### V4 — scoped closet actor candidate

The public OdysseyDecomp file_list.yml maps Closet::control to 0x24e62c (68 bytes), rs::checkTriggerDecideWithRequestIcon to 0x55b2fc and al::isPadTriggerA to 0x85c2e8. The source map also matches established control and UI predicate offsets; this does not prove the entire native ABI. On the supported executable, the adapter requires a valid stack-frame entry and direct B/BL from within the mapped Closet::control function to the shared helper. Otherwise it skips installation. This deliberately replaces the V3 broad caller-based predicate, whose return offset could not be assigned confidently to the named function in the public symbol map.

With experimental.wardrobe_input=1, two distinct connected controllers, P2-only A trigger and P2 closer to the closet, the candidate uses the existing verified scene holder query scope around the native closet control call. Input widening is limited to that synchronous generation-scoped call. Native control executes exactly once; both-button presses, missing actors/holder, P1-nearer, solo and disabled experiments stay native. No persistence or equipment writes are added. Check boot log for candidate installed/skipped and test opening with P2 while P1 stands away; cancel only. A skip is not a gameplay fix. P1 post-equip freeze and shop ownership remain unresolved; next evidence needed is native player input/nerve routing and menu lifecycle, not another broad input override.

## Discovery V4 outcome and V5

The user's V4 boot log explicitly reported `closet candidate skipped edge=0 entry=0xb00088a8`. The proposed mapped address was not verified and the hook never installed; this is an address-validation failure, not a test of the new actor-selection policy. P2 does not receive the actual wardrobe interaction prompt on approach, unlike P1. Therefore an A-press-only scope would also be insufficient: proximity/eligibility/prompt routing needs to run before input. Retire the V4 installation, not relax its guard.

V5 adds a read-only startup map of observed return offsets 0x4ffa30, 0x482718 and 0x1cb26c: direct call destinations, nearby candidate frame starts, bounded nearby direct calls and inbound direct references. These are candidates to correlate with known ABI and native control flow, not automatic hook authorization. It emits only derived control-flow offsets and no game dumps. It does not depend on settings or repeated gameplay. Boot to title, close the emulator and send the lines containing WARDROBE MAP. The next actual adapter must handle the prompt before any press, then constrain activation to the eligible interacting player and preserve P1 behavior. V5 itself does not fix the wardrobe, shop navigation or freeze.

## December 4 gameplay candidate (SMO 1.4.1)

The 19:59 run captured the P2 shop conversation at 03:37, P2's marker at
03:43, Shop appear at 03:50 and kill at 04:12. P1 confirmed MarioCaptain
at 04:21. Both actors entered state 0x12b2ee8 after reload; P2 left it and
P1 remained stationary. Both controller assignments and control callbacks
survived. The same run's successful wardrobe cancel reached the native
end-demo routine on both players.

The experimental build scopes default pad selection to an accepted P2 NPC
interaction that enters a demo and subsequently shows the Shop layout. A
caller filter limits redirection to native UI/pad helpers. A P1 wardrobe
equip followed by an observed hat/body change also teaches the request-icon
adapter the closet receiver type for that launch. P2 proximity can then
participate in the native request. The observed equip confirmation is blocked
in a P2-scoped closet. Purchases and independent P2 equipment are unverified.

After a confirmed equip and changed appearance, the recovery candidate
checks whether P1 remains in the observed state while P2 has returned to
normal movement and both demo flags are clear for 90 consecutive ticks.
It tries native demo cleanup once. It expires after 900 ticks or scene change.

Use a test save. First equip a different owned hat as P1; check movement and
camera after reload. Next try opening the wardrobe as P2 while P1 stands
away, then cancel. Finally have P2 open the shop, try navigating with each
pad separately, and cancel. No marker presses or purchases are needed.

## December 4, 21:59 Ryujinx run

P1 regained control after a wardrobe equip and the native cleanup reported
`still-in-state=0`. P2 got the prompt, opened the wardrobe and saw P1's
menu. P2 could start the clerk conversation; P1 still had to operate the
item list. The shop opened without an ownership event. Frame rate was
outside this test's scope.

The next candidate samples both physical A buttons at the observed native
conversation-start event, with a one-tick grace period. The SMO 1.3.0 port
of SMO Practice identifies al::isPadTriggerA at 0x5cfbd0. A P2-only press
binds P2 for shop confirmation and navigation. A simultaneous press keeps
the native default. The confirmed closet-control caller (0x220d18) can
identify the closet on the first visit.

The starter grant runs once per stage with both player actors present. It
requires one matching native family of cap/body/sticker/gift ownership
queries, a current save, the expected equipped strings, two independent
inventory arrays and agreement with the native membership check. It fills
only missing MarioColorLuigi pieces and verifies both. If validation fails,
the log reports the unresolved mapping or stage check. Native equipment
reads can supply Luigi for a P2 preview only when both getter fields and
both owned pieces verify. Independent P2 equip remains disabled.

For acceptance use a backed-up save with the Luigi pieces still locked.
Before any P1 equip, try P2 wardrobe, check both pieces and preview, then
cancel. Check P1's equipped items. Let P2 open the shop; try P1 input
alone, then P2 navigation and cancel. Compare the coin balance, and after
a normal save and reload check that both pieces remain owned.

## 22:16 gameplay result and offline wardrobe inspection

With build 00bac97, both players independently passed shop open, navigate
and cancel. The non-initiating controller had no control. P2 also opened,
navigated and canceled the wardrobe. The available equipment was Mario
and the Captain hat, with Mario marked equipped. The separate P2 confirm
guard remained active. At boot both inventory field offsets were zero.
The grant skipped before touching inventory and the preview hooks were
not installed. Record the inventory matcher as a failed hypothesis on
this executable. Keep the two-player shop routing as a passing regression.

Open scripts/CrazyCap-Inspect.html in a local browser and select the updated
ExeFS main. The report describes the observed wardrobe callsites, callers,
argument setup, field accesses, and candidate references to item/save keys.
It accepts only the tested build ID prefix and verified call edges. No game
launch or save access is required. Treat report candidates as observations
to validate before connecting inventory or P2 confirm.

## P2 equipment on the 1.4.1 test branch

The verified executable identifies separate owned-hat and owned-clothing lists.
In two-player mode the mod grants missing Luigi pieces and checks each through
the native ownership predicate. The closet reads P2's equipped names at its four
selection call sites. P2 closet confirms store the selected pair under the
active save identity. The two shop wear paths retain the other equipped piece
when only one changes. P2 spawn loads the latest valid equipment record and
checks both names against the current inventory. Native purchases still handle
currency and inventory. Two alternating files in the game's save archive carry
P2 equipment across scene rebuilds and normal game saves.

Use the test profile and open the closet as P2 first. Check which hat and
body have the equipped marker before moving the cursor. Equip the Captain
hat with the Luigi body, check both players' models and movement after the
reload, then reopen each player's closet. If buying a wearable, check the coin
balance and verify the chosen player's appearance after selecting wear now.
Save normally and reload the same slot in this emulator session. The Ryujinx
log records the starter check, P2 preview names, equip verification and loaded
revision.
