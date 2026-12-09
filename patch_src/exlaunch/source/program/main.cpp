#include "lib.hpp"
#include "lib/patch/patcher_impl.hpp"

#include "program/config.hpp"
#include "program/camera_visibility.hpp"
#include "program/coop_guide.hpp"
#include "program/p0_test_lab.hpp"
#include "program/player_health.hpp"
#include "program/player_ownership.hpp"
#include "program/player_context.hpp"
#include "program/warp_window.hpp"
#include "program/transition_policy.hpp"
#include "program/metro_victory.hpp"
#include "program/interaction_policy.hpp"
#include "program/air_bubble_ownership.hpp"
#include "program/wardrobe_policy.hpp"
#include "program/wardrobe_journal.hpp"
#include "program/recovery_policy.hpp"
#include "program/diagnostics.hpp"
#include "program/diagnostics_profile.hpp"
#include "program/loggers.hpp"

#include "nn/fs/fs_files.hpp"
#include "nn/fs/fs_mount.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

/*
 * OCoopMod — local co-op for Super Mario Odyssey 1.0.0 (0100000000010000).
 *
 * Milestone 1 (AGENTS.md): two PlayerActorHakoniwa instances in one
 * StageScene, each bound to its own controller port.
 */

/* Target game version: 100 = Odyssey 1.0.0, 130 = the executable shared by 1.3.0 and 1.4.1 on Switch.
 * Set via OCOOP_GAME in config.mk / `make OCOOP_GAME=130`. */
#ifndef OCOOP_GAME
#define OCOOP_GAME 100
#endif
#if OCOOP_GAME != 100 && OCOOP_GAME != 130
#error "OCOOP_GAME must be 100 (SMO 1.0.0) or 130 (SMO 1.3.0)"
#endif

#if OCOOP_GAME == 130
#include "program/offsets_v130.hpp"
#define OCOOP_GAME_VERSION_STRING "v1.4.1 (original Switch executable)"
#include "program/motion_runtime.hpp"
#else
#define OCOOP_GAME_VERSION_STRING "v1.0.0"
/* NSO .text offsets for Odyssey 1.0.0, from OdysseyDecomp data/file_list.yml.
 * Ghidra VA = NSO offset + 0x7100000000. */
namespace PatchOffsets {
    constexpr ptrdiff_t AlIsInWater = 0x9576e8;  // al::isInWater(const al::LiveActor*); file_list.yml + Ghidra 20260722-205650
    /* PATCH-0024: exact change-world scene boundary. file_list.yml identifies
     * DemoChangeWorldScene::exeTalk at 0x4a7070. Ghidra run
     * 20260717-093857 proves the entry instruction is
     * `stp x20,x19,[sp,#-0x20]!`, so it is safe for an inline hook. */
    constexpr ptrdiff_t DemoChangeWorldSceneExeTalk = 0x4a7070;

    /* StageScene */
    constexpr ptrdiff_t StageSceneInit = 0x4c861c;                    // StageScene::init — player creation happens in here

     
    constexpr ptrdiff_t SceneInitPlayerCountInsn = 0x4c89f0;          // mov w4,#0x4 — already >= 2, no patch required
    constexpr ptrdiff_t SceneInitLiveActorKitCall = 0x4c8a04;         // bl initLiveActorKitWithGraphics inside StageScene::init

     
    constexpr ptrdiff_t PlayerActorHakoniwaCtorC2 = 0x41b168;         // base-object ctor(const char*)
    constexpr ptrdiff_t PlayerActorHakoniwaCtorC1 = 0x41b250;         // complete-object ctor — what the factory calls
    constexpr ptrdiff_t PlayerActorHakoniwaInitPlayer = 0x41b334;     
    constexpr ptrdiff_t CreatePlayerFunctionHakoniwa = 0x4b5dc8;      // PlayerActorBase* createPlayerFunction<PlayerActorHakoniwa>(const char*) — new(0x508)+C1
    constexpr ptrdiff_t RsInitPlayerActorInfo = 0x56f1c4;             // rs::initPlayerActorInfo(PlayerActorBase*, const PlayerInitInfo&) — copies +0x08→actor+0x110 (viewMtx), +0x10→actor+0x118 (portNo), pose from +0x28/+0x34
    constexpr ptrdiff_t AlCreatePadRumbleKeeper = 0x86b710;           // al::createPadRumbleKeeper(const al::LiveActor*, s32 port)

     
    constexpr ptrdiff_t P1InitPlayerVCall = 0x4c9fa4;                 // blr vtable+0xe0: x0=P1, x1=&ActorInitInfo(sp+0x108), x2=&PlayerInitInfo(sp+0x508) — capture here (runtime-confirmed 2026-07-07)
    constexpr ptrdiff_t P1RegisterPlayerCall = 0x4c9fd4;              // bl alPlayerFunction::registerPlayer(P1, keeper)
    constexpr ptrdiff_t P1PostRegisterInsn = 0x4c9fd8;                

     
    constexpr ptrdiff_t AlGetPlayerControllerPort = 0x85bfec;         // al::getPlayerControllerPort(s32 npadOrder) — Matching; returns -1 if that Npad doesn't exist
    constexpr ptrdiff_t AlGetMainControllerPort = 0x85bfb0;           // al::getMainControllerPort() = getPlayerControllerPort(0) — Matching
    constexpr ptrdiff_t AlIsPadConnected = 0x863340;                  // al::isPadConnected(s32 port) — NO bounds check: caller must ensure port >= 0
    constexpr ptrdiff_t AlGetDisplayName = 0x99eb28;                  // al::getDisplayName(const char** out, const al::ActorInitInfo&) — Matching; what StageScene::init used for P1's name

     
    constexpr ptrdiff_t GameDataHolderSetSeparatePlay = 0x531678;     // GameDataHolder::setSeparatePlay(bool) — Matching
    constexpr ptrdiff_t RsIsSeparatePlay = 0x575af4;                  // rs::isSeparatePlay(const al::IUseSceneObjHolder*)
    constexpr ptrdiff_t RsChangeSeparatePlayMode = 0x575b18;          // rs::changeSeparatePlayMode()
    constexpr ptrdiff_t PauseMenuAppearSeparateReturn = 0x4ea274;     // LR after rs::isSeparatePlay BL @ 0x4ea270 in StageSceneStatePauseMenu::appear
    constexpr ptrdiff_t PauseMenuSetNormalSeparateReturn = 0x4eab30;  // LR after rs::isSeparatePlay BL @ 0x4eab2c in StageSceneStatePauseMenu::setNormal
    constexpr ptrdiff_t PauseMenuWaitLabelSeparateReturn = 0x4ead70;  // LR after rs::isSeparatePlay BL @ 0x4ead6c in StageSceneStatePauseMenu::exeWait
    constexpr ptrdiff_t PauseMenuWaitGuardSeparateReturn = 0x4eaee8;  // LR after rs::isSeparatePlay BL @ 0x4eaee4 in StageSceneStatePauseMenu::exeWait
    constexpr ptrdiff_t PauseMenuWaitBranchSeparateReturn = 0x4eaf08; // LR after rs::isSeparatePlay BL @ 0x4eaf04 in StageSceneStatePauseMenu::exeWait
    constexpr ptrdiff_t PauseMenuExeAppear = 0x4ea8b0;                // StageSceneStatePauseMenu::exeAppear() — Matching source + file_list.yml
    constexpr ptrdiff_t PauseMenuSetNormal = 0x4eaa7c;                // StageSceneStatePauseMenu::setNormal() — Matching source + file_list.yml
    constexpr ptrdiff_t PauseMenuCodeEnd = 0x4ebb30;                  // StageSceneStatePauseMenu dtor boundary — file_list.yml
    constexpr ptrdiff_t RequestGraphicsPresetAndCubeMapPause = 0x4d32c8; // rs::requestGraphicsPresetAndCubeMapPause(Scene const*) — file_list.yml + Ghidra 20260727-182505
    constexpr ptrdiff_t RequestUpdateMaterialInfo = 0x875f34;         // alGraphicsFunction::requestUpdateMaterialInfo(Scene*) — file_list.yml + Ghidra 20260727-182505
    constexpr ptrdiff_t GraphicsPresetDirectorRequestPreset = 0x876ff0; // al::GraphicsPresetDirector::requestPreset(...) — file_list.yml + Ghidra 20260727-194249
    constexpr ptrdiff_t GraphicsPresetDirectorUpdate = 0x876890;      // al::GraphicsPresetDirector::update() — file_list.yml + Ghidra 20260727-204921
    constexpr ptrdiff_t MaterialCategoryKeeperRequestParam = 0x8c027c; // al::MaterialCategoryKeeper::requestParam(...) — file_list.yml + Ghidra 20260727-210418
    constexpr ptrdiff_t HdrComposeRequestParam = 0x9add40;            // al::HdrCompose::requestParam(...) — file_list.yml + Ghidra 20260727-210418
    constexpr ptrdiff_t GraphicsParamRequesterRequestParam = 0xa5268c; // al::GraphicsParamRequesterImpl::requestParam(...) — file_list.yml + Ghidra 20260727-210418
    constexpr ptrdiff_t ProgramTextureKeeperRequestParam = 0xa29508;  // al::ProgramTextureKeeper::requestParam(...) — file_list.yml + Ghidra 20260727-210418
    constexpr ptrdiff_t FogDirectorRequestFogParam = 0x8a5694;        // al::FogDirector::requestFogParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t FogDirectorRequestYFogParam = 0x8a569c;       // al::FogDirector::requestYFogParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t BloomDirectorRequestParam = 0x8bcb38;         // al::BloomDirector::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t DepthOfFieldRequestParam = 0x9a751c;          // al::DepthOfFieldDrawer::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t FlareFilterRequestParam = 0x9a7e48;           // al::FlareFilterDirector::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t GodRayRequestParam = 0x9a9110;                // al::GodRayDirector::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t LightStreakRequestParam = 0x9b5f50;           // al::LightStreakDirector::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t VignettingRequestParam = 0x9bdcb0;            // al::VignettingDrawer::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t ShaderMirrorRequestParam = 0xa07ed0;          // al::ShaderMirrorDirector::requestParam(...) — file_list.yml + Ghidra 20260727-221126
    constexpr ptrdiff_t ShadowDirectorRequestDepthParam = 0xa1e57c;   // al::ShadowDirector::requestParam(...DepthShadowParam...) — file_list.yml + Ghidra 20260727-223235
    constexpr ptrdiff_t ShadowDirectorRequestClipParam = 0xa1e584;    // al::ShadowDirector::requestParam(...DepthShadowClipParam...) — file_list.yml + Ghidra 20260727-223235
    constexpr ptrdiff_t PauseGraphicsPresetName = 0x184c2a3;          // "Pause" preset name used by requestGraphicsPresetAndCubeMapPause — Ghidra 20260727-194326
    constexpr ptrdiff_t PausePresetSharedReturn = 0x4d2fb0;           // instruction after shared wrapper's requestPreset BL — Ghidra 20260727-194326
    constexpr ptrdiff_t PausePresetNoFixedReturn = 0x4d3324;          // instruction after PauseNoFixedAngle requestPreset BL — Ghidra 20260727-194326
    constexpr ptrdiff_t RsSetSeparatePlayMode = 0x575b90;             // rs::setSeparatePlayMode(al::Scene*, bool) — sole caller StageScene::init+0x2a7c @ 0x4cb098
    constexpr ptrdiff_t IsSeparatePlaySingleJoy = 0x44fe3c;           // PlayerInputFunction::isSeparatePlaySingleJoy(const al::LiveActor*, s32)

    /* Scene-UI input family (Ghidra runs 20260724-200445/200614/200720/200758).
     * Every one of these
     * branches on GameDataHolder+0x245: main controller only when clear, both
     * player ports when set. rs::tryOpenMap 0x4d2bb4 gates the map transition
     * solely on RsIsTriggerMapOpen. */
    constexpr ptrdiff_t RsIsTriggerMapOpen = 0x576a04;                // rs::isTriggerMapOpen(const al::IUseSceneObjHolder*) — file_list.yml, size 168
    /* Native dual-port map-open acceptor: the branch rs::isTriggerMapOpen TAIL-
     * CALLS when GameDataHolder+0x245 is set (Ghidra run 20260725-192932).
     * bool()(void): minus from getPlayerControllerPort(0) OR (1), and plus from
     * port(1) in the Joy-Con-pair layouts. No symbol (FUN_), no bounds checks —
     * callers must guard both ports >= 0 before calling it. */
    constexpr ptrdiff_t RsMapOpenDualPortTrigger = 0x576d1c;          // tail-call target of rs::isTriggerMapOpen's SeparatePlay branch
    constexpr ptrdiff_t AlIsPadTriggerMinus = 0x85d26c;               // al::isPadTriggerMinus(s32 port) — file_list.yml; NO bounds check, caller guards port >= 0
    constexpr ptrdiff_t AlIsPadTriggerUp = 0x85c8d8;                  // al::isPadTriggerUp(s32 port) — file_list.yml; NO bounds check

    /* Map-SCREEN input path (Ghidra runs 20260726-115954/120038/120342/120628).
     * StageSceneStateStageMap is the state rs::tryOpenMap enters. Its cursor pan
     * (sub_4f0f08 -> MapLayout::scroll), zoom (MapLayout::addSize) and confirm
     * all read the SAME rs:: helpers, and every one of them branches on
     * GameDataHolder+0x245 exactly like rs::isTriggerMapOpen: main controller
     * only when clear, port(0) with a port(1) fallback when set. */
    constexpr ptrdiff_t RsGetUiLeftStick = 0x576afc;                  // rs::getUiLeftStick(const al::IUseSceneObjHolder*) — file_list.yml, size 256; returns sead::Vector2f in s0/s1 (listing 0x576be4..0x576bf8). Map cursor pan.
    constexpr ptrdiff_t RsGetUiRightStick = 0x576bfc;                 // rs::getUiRightStick(const al::IUseSceneObjHolder*) — file_list.yml; returns sead::Vector2f in s0/s1 (listing 0x576d04..0x576d18). Map zoom.
    constexpr ptrdiff_t RsIsTriggerUiDecide = 0x575ba8;               // rs::isTriggerUiDecide(const al::IUseSceneObjHolder*) — file_list.yml, size 80; A from main port, or from port(0) OR port(1) when +0x245 is set
    constexpr ptrdiff_t StageMapTryCheckpointWarp = 0x4f161c;         // StageSceneStateStageMap::tryCheckpointWarp(GameDataHolderAccessor, const MapIconInfo*) — file_list.yml; pure predicate, gates solely on RsIsTriggerUiDecide
    constexpr ptrdiff_t AlGetSceneObj = 0x9cf008;                     // al::getSceneObj(const al::IUseSceneObjHolder*, int id) — file_list.yml, size 44
    constexpr ptrdiff_t AlIsNearZeroVec2 = 0x91ddec;                  // al::isNearZero(const sead::Vector2f&, f32) — file_list.yml, size 32; (x0 = &vec, s0 = threshold)
    constexpr int SceneObjIdGameDataHolder = 0x12;                    // the getSceneObj id every rs:: UI-input helper uses to reach the SeparatePlay byte
    constexpr ptrdiff_t GameDataHolderSeparatePlay = 0x245;           // GameDataHolder+0x245, written by GameDataHolder::setSeparatePlay 0x531678

    /* NPC talk path (Ghidra runs 20260726-172347/172433/172508/172615/172731).
     * Plain talkable NPCs never reach rs::checkTriggerDecideWithRequestIcon (that
     * is the Closet/CollectionList/HintPhoto shape). Their prompt AND their start
     * both come out of EventFlowNodeMessageBalloon::exeWait, which measures the
     * balloon-to-player distance with rs::getPlayerPos, tests eligibility with
     * rs::isPlayerEnableTalkGround/Swim and reads the button with
     * rs::isPlayerInputTriggerStartTalk — every one of them resolving
     * al::getPlayerActor(actor, 0). Once the conversation is open, advancing and
     * closing it goes through TalkMessage, gated on the SeparatePlay family. */
    constexpr ptrdiff_t EventFlowNodeMessageBalloonExeWait = 0x1b79ec;// al::EventFlowNodeMessageBalloon::exeWait() — file_list.yml, size 880; the whole plain-NPC prompt+start gate
    constexpr ptrdiff_t EventFlowNodeActorField = 0x18;               // al::EventFlowNode::mActor — decomp lib/al/Library/Event/EventFlowNode.h, confirmed by the decompiled uses (al::isInWater / calcFrontDir / multVecPose on this field)
    constexpr ptrdiff_t TalkMessageExeTextAnim = 0x20de5c;            // TalkMessage::exeTextAnim() — file_list.yml, size 372; skips the text animation on decide/cancel
    constexpr ptrdiff_t TalkMessageExeIconWait = 0x20e068;            // TalkMessage::exeIconWait() — file_list.yml, size 176; advances the page on decide/cancel
    constexpr ptrdiff_t TalkMessageSceneObjHolder = 0x38;             // TalkMessage's IUseSceneObjHolder subobject: both states call rs::isTriggerUiDecide(this + 0x38)
    /* Input aggregation root cause (Ghidra run 20260709-202240, PATCH-0005):
     * changeSinglePlayMode sets NpadController[port(0)]+0x178 = -1 = "index
     * controller mode -1" = the FIRST Npad controller aggregates input from ANY
     * physical pad (vanilla any-controller-drives-Mario). That is exactly the
     * observed one-way bleed: P2's pad also drives P1; P1's pad does not drive
     * P2. changeMultiPlayMode(gps, players, n) loops i=0..players-1 calling
     * al::NpadController::setIndexControllerMode(controller[port(i)], i) —
     * pinning pad i to player i. Native 2P (connectControllerSeparatePlay
     * 0x5775d0) calls changeMultiPlayMode(gps,2,2) on applet success. We call
     * ONLY that — NOT rs::changeSeparatePlayMode 0x575b18, which additionally
     * sets GameDataHolder+0x245 (isSeparatePlay) and would reroute Mario's CAP
     * to port(1) (P2's pad would drive Cappy — worse bleed). */
    constexpr ptrdiff_t GamePadSystemChangeMultiPlayMode = 0x85a548;  // al::GamePadSystem::changeMultiPlayMode(int players, int n) — Eii, verified vs file_list + Ghidra
    constexpr ptrdiff_t GamePadSystemChangeSinglePlayMode = 0x85a27c; // al::GamePadSystem::changeSinglePlayMode() — sets first Npad to aggregate mode (-1)
    constexpr ptrdiff_t ConnectControllerSeparatePlay = 0x5775d0;     // ControllerAppletFunction::connectControllerSeparatePlay(al::GamePadSystem*) — native 2P recipe (reference)
    constexpr ptrdiff_t PlayerInputGetSeparatePlay1P = 0x44cf14;      // PlayerInput::getSeparatePlay1P() = getPlayerControllerPort(0) — dynamic, NOT "port 0"
    constexpr ptrdiff_t PlayerInputGetSeparatePlay2P = 0x44c3b4;      // PlayerInput::getSeparatePlay2P() = getPlayerControllerPort(1) — dynamic, NOT "port 1"
    constexpr ptrdiff_t PlayerFunctionGetPlayerInputPort = 0x447da0;  // PlayerFunction::getPlayerInputPort(const al::LiveActor*) — tail-call actor vtable+0xe8 getPortNo

    /* al engine — all verified against file_list.yml; the values the AGENTS.md
     * draft table carried for this cluster (0x71e0xx / 0x725bac) were fabricated. */
    constexpr ptrdiff_t SceneInitLiveActorKit = 0x9ce73c;             // al::Scene::initLiveActorKit(const SceneInitInfo&, s32 maxActors, s32 maxPlayers, s32 maxCameras) — Matching
    constexpr ptrdiff_t SceneInitLiveActorKitImpl = 0x9ce824;         // al::Scene::initLiveActorKitImpl(...) — Matching
    constexpr ptrdiff_t SceneInitLiveActorKitWithGraphics = 0x9ce8c0; // al::Scene::initLiveActorKitWithGraphics(const GraphicsInitArg&, const SceneInitInfo&, s32, s32, s32) — Matching
    constexpr ptrdiff_t PlayerHolderRegisterPlayer = 0x9a3db4;        // al::PlayerHolder::registerPlayer(al::LiveActor*, al::PadRumbleKeeper*)
    constexpr ptrdiff_t AlPlayerFunctionRegisterPlayer = 0x9a4fe4;    // alPlayerFunction::registerPlayer(al::LiveActor*, al::PadRumbleKeeper*)

     
    constexpr ptrdiff_t RecoveryIsEnableRecovery = 0x460cfc;          // PlayerRecoverySafetyPoint::isEnableRecovery() const -> bool (gate; mActor at this+0x00, no vtable, sizeof 0xb8)
    constexpr ptrdiff_t RecoveryIsValid = 0x460c90;                   // PlayerRecoverySafetyPoint::isValid() const = isEnableRecovery() && hasSafety
    constexpr ptrdiff_t PreMovementRecoveryIsValidReturn = 0x41feb8; // LR after BL isValid at 0x41feb4 in PlayerActorHakoniwa::executePreMovementNerveChange; Ghidra 20260715-072109
    constexpr ptrdiff_t RecoverySetSafetyPoint = 0x460508;            // PlayerRecoverySafetyPoint::setSafetyPoint(pos, normal, areaObj) — destination override (float-to-partner lever)
    constexpr ptrdiff_t RecoveryStartRecovery = 0x460f0c;             // PlayerRecoverySafetyPoint::startRecovery(f32) — spawns/animates the TractorBubble; destination read later, so override the safety point here
    constexpr ptrdiff_t RecoveryGetSafetyPoint = 0x460d48;            // PlayerRecoverySafetyPoint::getSafetyPoint() const -> const Vector3f& (returns mDefaultSafetyPos if set!)
    constexpr ptrdiff_t PlayerStateAbyssAppear = 0x466b54;            // PlayerStateAbyss::appear() — abyss-fall trigger; reads isValid() to pick Recovery(bubble) vs Fall(death)
    constexpr ptrdiff_t AlSetNerve = 0x959af4;                        // al::setNerve(al::IUseNerve*, const al::Nerve*) — Matching/file_list.yml
    constexpr ptrdiff_t RecoveryDeadExeRecovery = 0x479884;           // PlayerStateRecoveryDead::exeRecovery() — reads getSafetyPoint at first step, hard-places at it at the end; state+0x18=actor, state+0x20=PlayerRecoverySafetyPoint* (Ghidra 20260709-221256)
    constexpr ptrdiff_t RecoveryDeadExeFall = 0x47a25c;               // PlayerStateRecoveryDead::exeFall() — ends the state ONLY via vtable+0x28 when rs::isOnGround; file_list.yml + Ghidra 20260714-180854
    constexpr ptrdiff_t RecoveryDeadExitStepReturn = 0x47a200;        // LR after BL al::isGreaterEqualStep @ 0x47a1fc in exeRecovery; Ghidra 20260720-233521
    constexpr ptrdiff_t AlSetTrans = 0x8ee364;                        // al::setTrans(al::LiveActor*, const sead::Vector3f&) — file_list.yml
    constexpr ptrdiff_t AlIsGreaterEqualStep = 0x959c24;              // al::isGreaterEqualStep(const al::IUseNerve*, int) — file_list.yml; exeRecovery itself calls it on the state
    constexpr ptrdiff_t PlayerActorHakoniwaGetPlayerCollision = 0x42241c; // PlayerActorHakoniwa::getPlayerCollision() const — returns actor+0x170; file_list.yml + Ghidra 20260721-182023
    constexpr ptrdiff_t RsIsOnGround = 0x568788;                     // rs::isOnGround(const al::LiveActor*, const IUsePlayerCollision*) — per-player ground/velocity test; Ghidra 20260721-182002
    constexpr ptrdiff_t AlIsExistActorCollider = 0x8d7da4;           // al::isExistActorCollider(const al::LiveActor*) — file_list.yml Matching
    constexpr ptrdiff_t AlIsOnGround = 0x8d8074;                     // al::isOnGround(const al::LiveActor*, u32) — file_list.yml Matching; call only after collider exists
    constexpr ptrdiff_t DimensionKeeperValidate = 0x54168c;           // ActorDimensionKeeper::validate() — file_list.yml + Matching decomp (sets mIsValid; control's driver 0x420b58 never validates, only invalidates)

    /* Partner lookup + pose helpers (all Matching, verified vs file_list.yml). */
    constexpr ptrdiff_t AlGetPlayerActor = 0x9a3f70;                  // al::getPlayerActor(const al::LiveActor*, s32) -> al::LiveActor* (walks actor->getSceneInfo()->playerHolder; live, no caching)
    constexpr ptrdiff_t PlayerHolderTryGetPlayer = 0x9a3df4;          // al::PlayerHolder::tryGetPlayer(s32) const — Matching, 56-byte entry; shared scoped selector
    constexpr ptrdiff_t AlGetTrans = 0x8ee66c;                        // al::getTrans(const al::LiveActor*) -> const sead::Vector3f& (returns &vec3 in x0)
    constexpr ptrdiff_t AlGetGravity = 0x8ee64c;                      // al::getGravity(const al::LiveActor*) -> const sead::Vector3f&
    constexpr ptrdiff_t AlGetVelocity = 0x8e2a34;                     // al::getVelocity(const al::LiveActor*) -> const sead::Vector3f&; file_list.yml Matching
    constexpr ptrdiff_t PlayerJudgeDead = 0x458e14;
    constexpr ptrdiff_t PlayerJudgeDrawForward = 0x459418;
    constexpr ptrdiff_t ActorIsDead = 0x8d9980;
    constexpr ptrdiff_t DeathTypeDrawForward = 0x458ee8;
    constexpr ptrdiff_t PlayerFunctionIsPlayerHitPointOne = 0x447bdc; // PlayerFunction::isPlayerHitPointOne(const al::LiveActor*) - file_list.yml + Ghidra caller analysis 20260719
    constexpr ptrdiff_t CameraPoserFollowLimitCalcDistanceRaw = 0x0c8b9c; // CameraPoserFollowLimit::calcDistanceRaw() const; Ghidra 20260709-215339, direct distance producer
    constexpr ptrdiff_t CameraPoserFollowLimitCalcCameraPose = 0x0caa60; // CameraPoserFollowLimit::calcCameraPose(sead::LookAtCamera*) const; Ghidra 20260709-224232, final LookAtCamera output consumer
    constexpr ptrdiff_t CameraPoserGetFovyDegree = 0x833030;          // al::CameraPoser::getFovyDegree() const; file_list.yml + Ghidra 20260723-205653
    constexpr ptrdiff_t AlGetClippingRadius = 0x8d729c;               // al::getClippingRadius(const al::LiveActor*); file_list.yml + Ghidra 20260723-205807
    constexpr ptrdiff_t AlGetClippingCenterPos = 0x8d7370;            // al::getClippingCenterPos(const al::LiveActor*); file_list.yml + Ghidra 20260723-205913

     
    constexpr ptrdiff_t ActorCameraTargetCalcTrans = 0x971fd8;        // al::ActorCameraTarget::calcTrans(sead::Vector3f* out) const — Matching; out = trackedActor world pos + offsets

     
    constexpr ptrdiff_t PlayerCameraCalcCameraMoveInput = 0x57309c;   // PlayerCameraFunction::calcCameraMoveInput(sead::Vector2f*, const al::LiveActor*) - file_list.yml (size 92) + Ghidra 20260717-223949
    constexpr ptrdiff_t AlTryGetPlayerActor = 0x9a3fe4;               // al::tryGetPlayerActor(const al::LiveActor*, s32) - file_list.yml; bounds-checked, returns nullptr (Ghidra 20260717-223949)
    constexpr ptrdiff_t PlayerInputGetStickCameraRaw = 0x44def4;      // PlayerInput::getStickCameraRaw() const -> const sead::Vector2f& - file_list.yml; honours input-disabled flag +0x98

     
    constexpr ptrdiff_t PlayerHakoniwaControl = 0x420630;             // PlayerActorHakoniwa::control() — per-frame per-player hook site (file_list.yml)
    constexpr ptrdiff_t PlayerForceRecoveryHelper = 0x4273f4;         // unnamed(player, hackCap, carryKeeper, bindKeeper, equipUser, stateAbyss) — prepareRecovery + setNerve(NrvAbyss); no HP cost
    constexpr ptrdiff_t ForceRecoveryCliffReturn = 0x4273ec;          // LR after checkDeathArea BL sub_4273f4 @ 0x4273e8; fresh Ghidra 20260720-102845
    constexpr ptrdiff_t P1DirectDeadSetNervePreCall = 0x427380;       // str w20,[x8,#0x18] immediately before BL al::setNerve @ 0x427384; x0=actor, x1=NrvAbyss; Ghidra 20260720-134150
    constexpr ptrdiff_t NrvPlayerActorHakoniwaDamage = 0x1d789b0;     // .data Nerve object selected by ordinary damage in executePreMovementNerveChange; Ghidra 20260720-091442
    constexpr ptrdiff_t NrvPlayerActorHakoniwaAbyss = 0x1d789f0;      // .data Nerve object passed to al::setNerve by checkDeathArea + 0x4273f4 (Ghidra decomp)
    constexpr ptrdiff_t PlayerFunctionIsPlayerDeadStatus = 0x447c18;  // PlayerFunction::isPlayerDeadStatus(const al::LiveActor*) — file_list.yml
    constexpr ptrdiff_t CameraStopJudgeIsStop = 0x839cac;             // al::CameraStopJudge::isStop() const - file_list.yml Matching + Ghidra 20260720-182129
    constexpr ptrdiff_t PlayerStateDamageLifeExeDead = 0x469e10;     // PlayerStateDamageLife::exeDead() — file_list.yml + Ghidra 20260710-235537
    constexpr ptrdiff_t PlayerAnimatorIsAnimEnd = 0x42a630;          // PlayerAnimator::isAnimEnd() const — file_list.yml
    constexpr ptrdiff_t AlIsNerve = 0x959c58;                         // al::isNerve(const al::IUseNerve*, const al::Nerve*) — file_list.yml; checkDeathArea passes the player actor directly
    constexpr ptrdiff_t AlIsClipped = 0x8d79d0;                       // al::isClipped(const al::LiveActor*) — 12-byte flag getter; logged to evaluate as v2 "out of view" selector
     
    constexpr ptrdiff_t PlayerDamageKeeperDamage = 0x43f154;         // PlayerDamageKeeper::damage(s32)
    constexpr ptrdiff_t PlayerDamageKeeperDamageForce = 0x43f304;    // PlayerDamageKeeper::damageForce(s32)
    constexpr ptrdiff_t PlayerDamageKeeperDead = 0x43f390;           // PlayerDamageKeeper::dead()
    constexpr ptrdiff_t GameDataHolderAccessorCtor = 0x5316ec;      // GameDataHolderAccessor::C2(const al::IUseSceneObjHolder*)
    constexpr ptrdiff_t GameDataRestartStage = 0x527db4;            // GameDataFunction::restartStage(GameDataHolderWriter) — file_list.yml + Ghidra 20260727-000915
    constexpr ptrdiff_t GameDataHolderGetNextStageName = 0x52f814;  // GameDataHolder::getNextStageName() const — file_list.yml Matching; Ghidra exePlayStage 20260727-000950
    constexpr ptrdiff_t StageSceneKill = 0x4cc73c;                  // StageScene::kill() — file_list.yml + Ghidra 20260728-115712; calls al::Scene::kill then native exit cleanup
    constexpr ptrdiff_t GameDataNormalMax = 0x5286a8;
    constexpr ptrdiff_t GameDataGetPlayerHitPoint = 0x528678;        // GameDataFunction::getPlayerHitPoint(GameDataHolderAccessor)
    constexpr ptrdiff_t GameDataGetPlayerHitPointMaxCurrent = 0x528690; // GameDataFunction::getPlayerHitPointMaxCurrent(GameDataHolderAccessor)
    constexpr ptrdiff_t GameDataRecoveryPlayerMax = 0x528780;        
    constexpr ptrdiff_t GameDataRecoveryPlayerMaxForSystem = 0x5287e0; // GameDataFunction::recoveryPlayerMaxForSystem(const GameDataHolder*)
    constexpr ptrdiff_t GameDataGetLifeMaxUpItem = 0x528630;         // GameDataFunction::getLifeMaxUpItem(const al::LiveActor*) — sole semantic max-up acquisition funnel; file_list.yml + Ghidra 20260712-213429
    constexpr ptrdiff_t StageSceneStateMissCheckMiss = 0x4e3594;     // StageSceneStateMiss::checkMiss() const — sole global miss selector; Ghidra 20260712-211024
     
    constexpr ptrdiff_t StageSceneLayoutCtor = 0x20c570;
    constexpr ptrdiff_t StageSceneLayoutStart = 0x20ca20;
    constexpr ptrdiff_t StageSceneLayoutEnd = 0x20ccb8;
    constexpr ptrdiff_t StageSceneLayoutEndWithoutCoin = 0x20cc58;    
    constexpr ptrdiff_t CounterLifeCtor = 0x1e53c4;
    constexpr ptrdiff_t CounterLifeAppear = 0x1e5504;
    constexpr ptrdiff_t CounterLifeKill = 0x1e5530;
    constexpr ptrdiff_t CounterLifeSetCount = 0x1e5734;
    constexpr ptrdiff_t CounterLifeStart = 0x1e5750;
    constexpr ptrdiff_t CompassAppear = 0x1e3c9c;       
    constexpr ptrdiff_t CompassEnd = 0x1e3e78;          
    constexpr ptrdiff_t AlIsActiveLayout = 0x8b1ef8;                  // al::isActive(const al::LayoutActor*) — file_list.yml; 8-byte flag read
    constexpr ptrdiff_t CounterLifeEnd = 0x1e57dc;      
    constexpr ptrdiff_t AlLayoutActorKill = 0x8b1acc;   
    constexpr ptrdiff_t RsIsActiveDemoActor = 0x5508d4;  // _ZN2rs12isActiveDemoEPKN2al9LiveActorE — file_list.yml (24 B leaf); PATCH-0014 v8 demo-end restore gate
    /* PATCH-0019 native coin-score HUD. StageSceneLayout C1 allocates every
     * CoinCounter as 0x150 bytes (Ghidra run 20260715-184705). Matching C1
     * proves mIsUpdateCount at +0x14c; clearing it prevents these duplicate
     * counters from polling the shared GameData economy. */
    constexpr ptrdiff_t CoinCounterCtor = 0x1de5a8;
    constexpr ptrdiff_t CoinCounterUpdatePanel = 0x1de4f8;
    constexpr ptrdiff_t CoinCounterKill = 0x1de73c;
    constexpr ptrdiff_t CoinCounterTryStart = 0x1de774;
    /* PATCH-0019 combined competition HUD. Ghidra run
     * 20260715-202346 proves LayoutActor is 0x130 bytes, its IUseLayout and
     * IUseSceneObjHolder subobjects are +0x08/+0x38, initLayoutActor resolves
     * LayoutData/<name>, and base appear/kill only toggle the actor lifecycle.
     * The GameData getters below are Matching/file_list.yml and receive the
     * one-pointer GameDataHolderAccessor value produced from layout+0x38. */
    constexpr ptrdiff_t LayoutActorCtor = 0x8b1924;
    constexpr ptrdiff_t LayoutActorAppear = 0x8b1a78;
    constexpr ptrdiff_t LayoutActorInit = 0x8b51c4;
    constexpr ptrdiff_t LayoutShowPane = 0x8b2a24;
    constexpr ptrdiff_t LayoutHidePane = 0x8b2a68;
    constexpr ptrdiff_t ShineCounterKill = 0x202b10;
    constexpr ptrdiff_t GameDataGetCoinCollectNum = 0x529b50;
    constexpr ptrdiff_t GameDataGetCoinCollectNumMax = 0x529b68;
    constexpr ptrdiff_t GameDataGetCoinNum = 0x529c24;
    constexpr ptrdiff_t GameDataGetTotalShineNum = 0x528a64;
    /* PATCH-0026: Matching GameDataFunction::getGotShineNum at 0x528974
     * calls GameDataFile::getShineNum() for file_id -1. Ghidra run
     * 20260718-142945 proves that no-argument getter reads currentWorldId at
     * GameDataFile+0x9f0 and indexes mShineNum at +0x858. Unlike
     * getTotalShineNum, this is the current-kingdom collected count. */
    constexpr ptrdiff_t GameDataGetGotShineNum = 0x528974;
    /* PATCH-0020 persistence keys. file_list.yml + Ghidra runs
     * 20260716-093941/-094248/-094343 prove these Matching accessors read the
     * active GameDataFile's stable save-data ID (+0x478) and current world ID
     * (+0x9f0). Normal saves copy the stable ID into the write field; only a
     * save-slot copy generates a new write ID. */
    constexpr ptrdiff_t GameDataGetSaveDataIdForPrepo = 0x527a30;
    constexpr ptrdiff_t GameDataGetCurrentWorldId = 0x528358;
    /* PATCH-0023 save:/ serialization gate. Matching decomp source proves
     * isDoneSaveDataSequence returns true only after the shared native
     * SaveDataDirector has no running sequence. OCoop journal writes execute
     * synchronously on the main thread, so an idle result prevents a native
     * save request from starting until the journal handle is closed. */
    constexpr ptrdiff_t AlIsDoneSaveDataSequence = 0x9cdb28;

    /* Metro boss -> main-Shine -> City wipe/save trace support.
     * Every offset is Odyssey 1.0.0 file_list.yml ground truth; the Metro and
     * City state bodies were decompiled in Ghidra runs
     * 20260725-231722 and 20260725-231827. */
    constexpr ptrdiff_t MofumofuExeDemoBattleEndBefore = 0x0b0cf8;
    constexpr ptrdiff_t MofumofuExeDemoBattleEnd = 0x0b0db4;
    constexpr ptrdiff_t MofumofuExeDemoBattleEndDieAfter = 0x0b1114;
    constexpr ptrdiff_t StageSceneStateGetShineMainExeDemoGetStart = 0x4de320;
    constexpr ptrdiff_t StageSceneStateGetShineMainExeDemoWipeClose = 0x4dea28;
    constexpr ptrdiff_t StageSceneStateGetShineMainExeDemoWipeWait = 0x4deae8;
    constexpr ptrdiff_t StageSceneStateGetShineMainExeDemoEnd = 0x4df1bc;
    constexpr ptrdiff_t StageSceneStateGetShineMainExeDemoEndCity = 0x4df2a0;
    constexpr ptrdiff_t GameDataFileSetGotShine = 0x51eb88;
    constexpr ptrdiff_t SaveDataAccessSequenceStartWrite = 0x539e9c;
    constexpr ptrdiff_t SaveDataAccessSequenceIsDoneSave = 0x53b398;
    constexpr ptrdiff_t RsGetPlayerActorFromScene = 0x4d2d48;
    constexpr ptrdiff_t RsIsActionEndDemoPlayer = 0x56a93c;
    constexpr ptrdiff_t AlGetNerveStep = 0x959c8c;
    constexpr ptrdiff_t AlWipeSimpleIsCloseEnd = 0x99e340;

    /* Sequence-level liveness trace support. HakoniwaSequence is the state
     * machine ABOVE the scene: it keeps ticking while a scene is destroyed,
     * loaded and rebuilt, which is exactly the window where every scene-scoped
     * OCoop hook goes silent. All offsets are Odyssey 1.0.0 file_list.yml
     * ground truth (symbols _ZN16HakoniwaSequence*); update() decompiled in
     * Ghidra run 20260726-225849. */
    constexpr ptrdiff_t HakoniwaSequenceUpdate = 0x50f030;             // size 332
    constexpr ptrdiff_t HakoniwaSequenceExeLoadWorldResource = 0x50f3c4;
    constexpr ptrdiff_t HakoniwaSequenceExeLoadStage = 0x50f548;
    constexpr ptrdiff_t HakoniwaSequenceExePlayStage = 0x50f90c;    // file_list.yml + Ghidra 20260727-000950
    constexpr ptrdiff_t HakoniwaSequenceExeDemoWorldWarp = 0x51008c;
    constexpr ptrdiff_t HakoniwaSequenceExeDestroy = 0x5101bc;
    constexpr ptrdiff_t HakoniwaSequenceExeMiss = 0x51058c;
    constexpr ptrdiff_t HakoniwaSequenceExeMissCoinSub = 0x5107dc;
    constexpr ptrdiff_t HakoniwaSequenceExeMissEnd = 0x5108dc;
    constexpr ptrdiff_t HakoniwaSequenceExeWaitWriteData = 0x510a60;
    constexpr ptrdiff_t HakoniwaSequenceExeWaitLoadData = 0x510ab8;

    /* HakoniwaSequence field offsets. OdysseyDecomp src/Sequence/HakoniwaSequence.h
     * gives the member order; the al::Sequence base size of 0xb0 is pinned by the
     * Ghidra decompile of update(), where the accessor is param_1[0x17] = 0xb8,
     * mLayoutKit is [0x1f] = 0xf8 and mWipeHolder is [0x36] = 0x1b0, and the
     * decomp's own placeholder members _100 and _1a4 land exactly on the
     * mStageName / mNextScenarioNum boundaries. */
    constexpr ptrdiff_t HakoniwaSequenceCurrentScene = 0xb0;
    constexpr ptrdiff_t HakoniwaSequenceStageNameTop = 0x110;  // sead::SafeString::mStringTop
    constexpr ptrdiff_t HakoniwaSequenceNextScenarioNum = 0x1a0;


    constexpr ptrdiff_t ShineReceiveMsg = 0x1cfb68;
    constexpr ptrdiff_t ShineIsGot = 0x1d06a8;       // Shine::isGot() const; file_list.yml + Ghidra 20260716-103146, native GameData lookup by shine+0x290 index
    constexpr ptrdiff_t RsIsMsgShineGet = 0x58f20c;
    constexpr ptrdiff_t RsIsMsgShineGet2D = 0x58f294;
     
    constexpr ptrdiff_t ShineTowerTryLevelUp = 0x30e0f8;

    /* Capture-aware bubble (Ghidra run 20260713-155149): cancelHackArea is the
     * game's own no-hack-area eject — sends CancelHackArea to the creature's
     * sensor (keeper+0x70) from the player's body sensor (keeper+0x50), falls
     * back to CancelHack + a hit reaction. Sole BL caller is
     * PlayerActorHakoniwa::exeHack, i.e. it is designed to run from the hacked
     * player's own per-frame context — exactly our control() hook. */
    constexpr ptrdiff_t PlayerHackKeeperCancelHackArea = 0x4496bc;    // PlayerHackKeeper::cancelHackArea() — file_list.yml + decompile
    constexpr ptrdiff_t LayoutGetActionFrameMax = 0x8b0ce0;
    constexpr ptrdiff_t LayoutSetPaneLocalTrans2 = 0x8b264c;
    constexpr ptrdiff_t LayoutSetPaneString = 0x8b3820;
    constexpr ptrdiff_t DamageForceTagPreMove = 0x41ffd0;
    constexpr ptrdiff_t DamageForceTagDeathArea = 0x4273bc;
    constexpr ptrdiff_t DamageForceTagCollisionA = 0x42976c;
    constexpr ptrdiff_t DamageForceTagCollisionB = 0x429794;
    constexpr ptrdiff_t DamageForceTagCollisionC = 0x4297b4;

     
    constexpr ptrdiff_t DoorWarpStageChangeReceiveMsg = 0x2629f4;     // DoorWarpStageChange::receiveMsg(SensorMsg*, other, self) — file_list.yml
    constexpr ptrdiff_t DoorWarpReceiveMsg = 0x260bd4;                // DoorWarp::receiveMsg — same gate shape, controller also at +0x108
    constexpr ptrdiff_t PictureStageChangeReceiveMsg = 0x2dfda0;      // PictureStageChange::receiveMsg — file_list.yml + Ghidra 20260722-213217
    constexpr ptrdiff_t AlIsMsgBindStart = 0x8f965c;                  // al::isMsgBindStart(const al::SensorMsg*) — file_list.yml
    constexpr ptrdiff_t AlIsMsgBindInit = 0x8f96e4;                   // al::isMsgBindInit(const al::SensorMsg*) — file_list.yml
    constexpr ptrdiff_t AlGetSensorHost = 0x8f1ec0;                   // al::getSensorHost(const al::HitSensor*) -> LiveActor* — file_list.yml
    constexpr ptrdiff_t AlIsSensorPlayer = 0x8fda50;                  // al::isSensorPlayer(const al::HitSensor*) — file_list.yml
    constexpr ptrdiff_t RsIsPlayerOnGround = 0x571224;                // rs::isPlayerOnGround(const al::LiveActor*) — file_list.yml

     
    constexpr ptrdiff_t AlSendMsgPlayerItemGet = 0x8f3b74;
    constexpr ptrdiff_t CoinExeCountUp = 0x1bc624;                   // Coin::exeCountUp(); Matching + Ghidra entry listing 20260715-194350
    constexpr ptrdiff_t Coin2DReceiveMsg = 0x1bd348;
    constexpr ptrdiff_t RsIsMsgItemGet2D = 0x58efec;
    constexpr ptrdiff_t GameDataAddCoin = 0x529c10;                  // GameDataFunction::addCoin(GameDataHolderWriter, s32); file_list.yml + Ghidra 20260715-193359
    constexpr ptrdiff_t ProjectItemDirectorAppearItem = 0x4c0094;    // ProjectItemDirector::appearItem(..., const al::HitSensor*); file_list.yml + Ghidra 20260718-180615
    constexpr ptrdiff_t BlockQuestion2DReceiveMsg = 0x21eff0;        // BlockQuestion2D::receiveMsg(...); Matching source + file_list.yml
    constexpr ptrdiff_t BlockTransparent2DReceiveMsg = 0x220ff0;     // BlockTransparent2D::receiveMsg(...); file_list.yml + Ghidra 20260718-204409/204706
    constexpr ptrdiff_t BlockBrick2DReceiveMsg = 0x21c518;           // BlockBrick2D::receiveMsg(...); file_list.yml + Ghidra 20260718-211707 (single-item state attacker provenance)
    constexpr ptrdiff_t RsIsMsgPlayerUpperPunch2D = 0x589e64;       // rs::isMsgPlayerUpperPunch2D(const al::SensorMsg*); Matching source + file_list.yml
    constexpr ptrdiff_t RsIsMsgPlayerObjUpperPunch2D = 0x589eec;    // rs::isMsgPlayerObjUpperPunch2D(const al::SensorMsg*); Matching source + file_list.yml
    constexpr ptrdiff_t RsSendPlayerCollisionUpperPunchMsg = 0x55b940; // rs::sendPlayerCollisionUpperPunchMsg(...); file_list.yml + Ghidra 20260718-210040/210212
    constexpr ptrdiff_t RsTryGetCollidedCeilingSensor = 0x566154;    // rs::tryGetCollidedCeilingSensor(const IUsePlayerCollision*); file_list.yml

     
    constexpr ptrdiff_t TryChangeNextStageEntry2 = 0x527a48;          // GameDataFunction::tryChangeNextStage entry+4 — file_list.yml 0x527a44 + Ghidra listing 20260711-193754
    constexpr ptrdiff_t GameDataHolderChangeNextStage = 0x52f6f4;     // GameDataHolder::changeNextStage(const ChangeStageInfo*, s32) — file_list.yml; entry insn str x19 (safe)

     
    constexpr ptrdiff_t RsTryChangeNextStage = 0x4d2c54;              // rs::tryChangeNextStage(GameDataHolder*, al::Scene*) — 14 BL callers (StageScene states)
    constexpr ptrdiff_t RsIsInChangeStageArea = 0x544de0;             // rs::isInChangeStageArea(const al::LiveActor*, const sead::Vector3f*) — null pos = use actor trans
    constexpr ptrdiff_t GameDataFindAreaAndChangeNextStage = 0x527c50;// GameDataFunction::findAreaAndChangeNextStage(writer, actor, pos) — builds ChangeStageInfo from the area placement
    constexpr ptrdiff_t AlGetScenePlayerHolder = 0x9cf374;            // al::getScenePlayerHolder(const al::Scene*)
    constexpr ptrdiff_t AlGetPlayerActorFromHolder = 0x9a3f98;        // al::getPlayerActor(const al::PlayerHolder*, s32)

     
    constexpr ptrdiff_t PlayerHakoniwaStartDemoPuppetable = 0x421b84;  // PlayerActorHakoniwa::startDemoPuppetable() — file_list.yml; vcall-only (0 BL callers)
    constexpr ptrdiff_t PlayerHakoniwaEndDemoPuppetable = 0x421e2c;    // PlayerActorHakoniwa::endDemoPuppetable() — file_list.yml; vcall-only (0 BL callers)

    /* PATCH-0039: KillerStateHack::receiveMsgHackStart. file_list.yml verifies
     * NSO 0x149740; Ghidra run 20260720-200252 proves the single owner slot at
     * state+0x20; runtime logging confirmed the live P2->P1 overwrite there. */
    constexpr ptrdiff_t KillerStateHackReceiveMsgHackStart = 0x149740;

    /* PATCH-0013 (cap returns to its owner; Ghidra runs 20260712-104312 /
     * -104354 / -104703, chain re-derived at instruction level in run
     * 20260712-151606 after the v1 crash). rs::getPlayerHeadPos (76 B, full
     * listing):
     *   player = al::getPlayerActor(actor, HARDCODED 0)   // mov w1,wzr @0x56f624
     *   info   = player->vcall(vtable+0x1a8)              // getPlayerInfo() -> PlayerInfo*
     *   if (info && *(info+0x78))                         // ldr x0,[x0,#0x78] @0x56f640
     *       return getHeadPos(*(info+0x78));              // receiver = info->mFormSensorCollisionArranger
     *   else return al::getTrans(actor);                  // mov x0,x19 @0x56f650 — the CAP, not the player
     * PlayerInfo+0x78 = mFormSensorCollisionArranger confirmed by decomp
     * PlayerInfo.h field order (16th pointer; sizeof(PlayerInfo)==0x150).
     * v1 CRASHED by calling getHeadPos ON THE PlayerInfo (it read info+0x00 /
     * info+0x20 as actor/form enums -> wild sensor lookup). Used as the cap
     * RETURN TARGET by HackCap::exeReturn (BL 0x4070a4, per return frame) and
     * HackCap::calcReturnTargetPos (BL 0x4076d8) — so P2's thrown cap flies to
     * and tracks MARIO's head. Entry insns str/stp/add/mov — verified
     * non-PC-relative (run 20260712-104703). 29 BL callers total; the
     * owner-match discriminator (keeper+0x08 == queried actor) limits the
     * redirect to actual HackCaps. */
    constexpr ptrdiff_t RsGetPlayerHeadPos = 0x56f618;                 // rs::getPlayerHeadPos(const al::LiveActor*) -> const sead::Vector3f* — file_list.yml
    constexpr ptrdiff_t ArrangerGetHeadPos = 0x44394c;                 // PlayerFormSensorCollisionArranger::getHeadPos() const — file_list.yml

     
    constexpr ptrdiff_t PlayerHakoniwaStartDemoShineGet = 0x422060;     // PlayerActorHakoniwa::startDemoShineGet() — entry sub sp,sp,#0x40
    constexpr ptrdiff_t PlayerHakoniwaEndDemoShineGet = 0x422194;       // PlayerActorHakoniwa::endDemoShineGet() — entry str x19,[sp,#-0x20]!
    constexpr ptrdiff_t PlayerHakoniwaStartDemoMainShineGet = 0x422218; // PlayerActorHakoniwa::startDemoMainShineGet() — entry str x19,[sp,#-0x20]!
    constexpr ptrdiff_t PlayerHakoniwaEndDemoMainShineGet = 0x422248;   // PlayerActorHakoniwa::endDemoMainShineGet() — entry ldr x8,[x0]
    constexpr ptrdiff_t DemoDirectorRequestShineMainGet = 0x0d5fc8;     // ProjectDemoDirector::requestStartDemoShineMainGet(Shine*, const char*) — entry mov x8,x2
    constexpr ptrdiff_t DemoDirectorRequestShineGrandGet = 0x0d6080;    // ProjectDemoDirector::requestStartDemoShineGrandGet(Shine*, const char*) — entry mov x8,x2

     
    constexpr ptrdiff_t DokanReceiveMsg = 0x2578e4;                     // Dokan::receiveMsg(const SensorMsg*, other, self) — file_list.yml (804 B); entry sub sp,sp,#0x50 (non-PC-relative, listing 20260714-232207)
    /* v2 (2026-07-15): the original six inline hooks AT the helpers'
     * `mov w1,wzr` sites (0x570a24 0x56f724 0x56fa78 0x57228c 0x572340
     * 0x572384) were architectural NO-OPS — exlaunch inline hooks execute the
     * relocated original instruction AFTER the callback (inline_impl.cpp entry:
     * BL impl, then B trampoline holding the original insn), so the mov wiped
     * the redirected index every time. Run 2 proved the consequence: BINDSTART
     * idx=1 arrived and the judge rejected 100% (helpers still judged P1).
     * Replacement: ONE trampoline on al::getPlayerActor itself (entry
     * `str x19,[sp,#-0x20]!`, non-PC-relative, listing 20260715-072157) that
     * rewrites index 0 -> sQueryIdx only inside the receiveMsg scope. */

    /* PATCH-0017 discriminator upgrade (2026-07-15): the first valve run came
     * back all `idx=1 ret=0` with no way to tell WHICH msgs those were. The
     * bind gate only runs for al::isMsgBindStart traffic, and the sender is
     * player-side (PlayerBindKeeper::sendStartMsg 0x42d948, sole BL from
     * PlayerActorHakoniwa::executePreMovementNerveChange 0x41fb34 — no index-0
     * in that chain; Ghidra run 20260715-065050/-065143). Classify the msg in
     * the existing trampoline to separate "BindStart never sent for P2" from
     * "BindStart sent but judge rejects". AlIsMsgBindStart/AlIsMsgBindInit
     * already exist above; only FloorTouch is new (file_list.yml Matching). */
    constexpr ptrdiff_t AlIsMsgPlayerFloorTouch = 0x8f6ea4;             // al::isMsgPlayerFloorTouch(const al::SensorMsg*) — file_list.yml (136 B, Matching)
    /* PlayerInfo field offsets (PlayerActorBase::getPlayerInfo, vtable +0x1a8). */
    constexpr ptrdiff_t PlayerInfoFormSensorCollisionArranger = 0x78;  // rs::getPlayerHeadPos: ldr x0,[x0,#0x78] @0x56f640
    constexpr ptrdiff_t PlayerInfoInput = 0x80;                        // PlayerInfo::mInput
}
#endif  // OCOOP_GAME

 
#define PATCH_0001_ENABLED 1

/* PATCH-0001b: give P2 a distinct costume so the two players are visually
 * different. Odyssey builds the player model from ObjectData/<name>, where
 * <name> = rs::getInitPlayerModelName(PlayerInitInfo) = the string at
 * PlayerInitInfo+0x18 (body) / +0x20 (cap). The init worker (0x444028) loads
 * that archive ON DEMAND via al::findOrCreateActorResourceWithAnimResource
 * (confirmed in Ghidra, and the exact approach SMOO's initMarioModelPuppet
 * uses), so the costume need NOT be equipped/resident in the save — any romfs
 * ObjectData/<name> works. We only override P2's COPY of the struct; P1 is
 * untouched. Name must be a real 1.0.0 costume archive (see SMOO costumeNames):
 * MarioColorLuigi / MarioColorWario / MarioColorWaluigi are the classic 2P
 * looks; MarioPeach is the unused in-files Peach dress+wig costume (1.0.0
 * ships the archives — "MarioPeach"/"MarioPeachHead" strings present in this
 * binary's rodata per OdysseyDecomp data_strings.csv; SMOO's puppet path uses
 * it as both body and cap name). Set to "" to keep P2 identical to P1. */
#define PATCH_0001_P2_COSTUME_ENABLED 1

 
#define PATCH_0002_ENABLED 1

 
#define PATCH_0003_ENABLED 1
#define PATCH_0003_POP_UP_OFFSET 500.0f

 
#define PATCH_0004_ENABLED 1

 
#define PATCH_0005_ENABLED 1

 
#define PATCH_0007_ENABLED 0
#define PATCH_0007_BASE_ZOOM 1.12f
#define PATCH_0007_MAX_ZOOM  1.65f
#define PATCH_0007_SEP_START 500.0f
#define PATCH_0007_SEP_FULL  2500.0f
#define PATCH_0007_LERP      0.05f

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_001.inc"
#endif

// PATCH-0008: Final camera-pose zoom. The follow-limit raw-distance return
// path (PATCH-0007) is live but does not change the rendered framing. This
// hook instead scales the final LookAtCamera eye-to-target vector after the
// poser has composed its output. The values below are fallback defaults only;
// the user-facing values live in content:/OCoop/settings.ini and are reloaded
// at each StageScene init, so camera tuning does not require a rebuild.
#define PATCH_0008_ENABLED 1

 
#define PATCH_0006_ENABLED 1

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_002.inc"
#endif

 
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_003.inc"
#endif

 
#define PATCH_0011_ENABLED 1

 
#define PATCH_0012_ENABLED 1

/* PATCH-0039: refuse a second StartHack while a Bullet Bill already has an
 * owner. This prevents the target-side last-owner overwrite before a second
 * per-player keeper can be started. */
#define PATCH_0039_ENABLED 1

 
#define PATCH_0013_ENABLED 1

/* PATCH-0014: independent fixed-corner P2 CounterLife HUD. It receives only
 * PATCH-0009 sidecar-health transitions; the stock P1 CounterLifeCtrl and its
 * GameData-backed HUD remain exactly untouched. */
#define PATCH_0014_ENABLED 1
 
#define PATCH_0014_CAPTURE_RESTORE_ENABLED 0

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_004.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_005.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_006.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_007.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_008.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_009.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_010.inc"
#endif

 
#define PATCH_0009_MOON_HEAL_ENABLED 1

/* PATCH-0009: experimental P2-only health isolation. P1 keeps Odyssey's
 * native GameData health. P2 gets a non-persistent three-heart sidecar. */
#define PATCH_0009_ENABLED 1
#define PATCH_0009_P2_HEALTH_MAX 3

/* PATCH-0016 v2: un-stick cross-dimension bubbles, BOTH directions. exeFall
 * 0x47a25c ends the recovery state ONLY on rs::isOnGround (Ghidra
 * 20260714-180854): a 3D-form player has no ground at a 2D plane, and a
 * 2D-form player (2D-only collision filter) has no ground in the 3D world —
 * both hang in NrvAbyss forever, where control's dimension reconciliation is
 * nerve-gated off. v1 proved force-land works (exit at dist=0, in2D flipped
 * to 1) but the keeper stayed invalid: control's transition driver 0x420b58
 * only ever INVALIDATES the keeper (2D exit); nothing in the per-frame path
 * validates it (Ghidra 20260714-191142), so P2 stayed 3D. v2 fires on any
 * form mismatch and, for the to-2D direction, calls the native
 * ActorDimensionKeeper::validate on the landed player: the next control tick
 * then runs the native trio (keeper update sets mIs2D from the already-true
 * in2D, model changer swaps, driver snap2DGravityPoseWithRotateCenter fixes
 * pose/gravity). The to-3D direction needs no help: valid+is2D with in2D=0
 * flips to 3D natively (driver pushOutFrom2DArea + invalidate). */
#define PATCH_0016_ENABLED 1

 
#define PATCH_0017_ENABLED 1

/* PATCH-0047: PictureStageChange binds the touching player but hardcodes index
 * 0 in its receiveMsg-side position, on-actor, and ground queries. Route those
 * nested lookups to the actual sender for the dynamic extent of receiveMsg.
 * This reuses PATCH-0017's proven scoped selector at the shared
 * PlayerHolder::tryGetPlayer producer used by both actor and position helpers.
 * Disable for a one-line A/B. */
#define PATCH_0047_ENABLED 1

/* PATCH-0048: P2 can open the shared map. Runtime verification confirmed the
 * selector: at baseline separatePlay=0, P1's
 * lone minus press logged native=1 and opened the map, P2's lone minus press
 * logged p2 minus=1 with native=0 and opened nothing. rs::tryOpenMap produces no
 * request at all when the trigger is false, so the fix belongs at the trigger.
 *
 * Mechanism: trampoline rs::isTriggerMapOpen and, only when the native result is
 * false, delegate to the game's OWN dual-port acceptor 0x576d1c — the branch the
 * native SeparatePlay path takes. That gives exact native two-player semantics
 * (including the Joy-Con-pair plus/minus layouts) for map-open alone, instead of
 * setting GameDataHolder+0x245, which PATCH-0005's analysis shows also reroutes
 * Mario's cap to port(1). Map-SCREEN navigation stays P1-only (same as native
 * two-player); either player's press toggles the shared screen. */
#define PATCH_0048_ENABLED 1

/* PATCH-0049: P2 can NAVIGATE the shared map (BUG-P2-MAP-NAVIGATION). With
 * PATCH-0048 P2 opens the map but its stick does nothing. Ghidra (runs
 * 20260726-115954/120038/120342/120628) localizes the whole map-screen input
 * path to StageSceneStateStageMap and three rs:: helpers:
 *   pan     sub_4f0f08 -> rs::getUiLeftStick 0x576afc  -> MapLayout::scroll
 *   zoom    exeWait/exeScroll/exeIconSelectMove/exeWaitAdsorb
 *                        -> rs::getUiRightStick 0x576bfc -> MapLayout::addSize
 *   confirm tryCheckpointWarp 0x4f161c -> rs::isTriggerUiDecide 0x575ba8
 * (close already works: rs::isTriggerMapClose 0x576db8 delegates to
 * rs::isTriggerMapOpen, widened by PATCH-0048.)
 *
 * All three have the SAME shape as rs::isTriggerMapOpen: GameDataHolder+0x245
 * clear -> al::getMainControllerPort() only; set -> port(0) with a port(1)
 * fallback, including the Joy-Con single/hold-X layouts. Unlike map-open there
 * is no separate dual-port subroutine to delegate to (the branch is inlined),
 * so the equivalent minimal move is to run the NATIVE dual-port branch by
 * setting that byte for the dynamic extent of one call and restoring it — the
 * scoped-selector idiom PATCH-0017/PATCH-0047 already use. Nothing else can
 * observe the byte inside those calls (each only reads pads / save flags), so
 * Mario's cap is NOT rerouted the way rs::changeSeparatePlayMode would.
 *
 * P1 stays bit-for-bit vanilla: every hook calls Orig() first and returns that
 * result unchanged whenever P1 actually produced input (stick outside the
 * native 0.001 dead zone, or the confirm predicate already true). The scoped
 * second call happens only on frames P1 was neutral, and only when both
 * controller ports resolve >= 0. Disable for a one-line A/B. */
#define PATCH_0049_ENABLED 1

/* PATCH-0050: P2 can talk to NPCs (BUG-P2-NPC-TALK-INTERACTION). Ghidra runs
 * 20260726-172347/172433/172508/172615/172731 replace the earlier guess that the
 * plain-NPC path runs through rs::checkTriggerDecideWithRequestIcon: it does not
 * (that one has four callers, all Closet/CollectBgmSpeaker/CollectionList/
 * HintPhoto). The plain path is al::EventFlowNodeMessageBalloon::exeWait
 * 0x1b79ec, and it is BOTH the prompt and the start gate:
 *   distance  al::multVecPose(npc) vs rs::getPlayerPos      -> getPlayerActor(.,0)
 *   eligible  rs::isPlayerEnableTalkGround / ...TalkSwim    -> getPlayerActor(.,0)
 *   prompt    rs::requestNpcEventTalkBalloonMessageWithEnableButtonA
 *   start     rs::isPlayerInputTriggerStartTalk             -> getPlayerActor(.,0)
 * So the NPC measures its distance to P1, judges P1's state and reads P1's pad.
 * P2 standing at the NPC is invisible to all three — exactly the reported "no
 * prompt AND no reaction to A", and one selector explains both halves.
 *
 * Part 1 (prompt + start): trampoline exeWait and, for the extent of that ONE
 * native call, redirect the shared player-index selector to whichever player is
 * actually nearer the NPC, using the already-shipped PATCH-0017/PATCH-0047
 * scoped al::PlayerHolder::tryGetPlayer redirect. Nearest-player is what makes
 * the balloon behave like the single-player game for whoever walked up. When P1
 * is nearer (or P2 does not exist) nothing is set and the call is bit-for-bit
 * native. Note exeWait has side effects (it requests the balloon), so unlike
 * PATCH-0049 it is called exactly ONCE — the index is chosen before the call.
 *
 * Part 2 (advance/close the dialogue): TalkMessage::exeTextAnim 0x20de5c and
 * ::exeIconWait 0x20e068 gate on rs::isTriggerUiDecide / rs::isTriggerUiCancel,
 * the same GameDataHolder+0x245 family PATCH-0049 just fixed for the map. Scope
 * that byte across the whole state call, which covers decide and cancel in one
 * move, so either pad can page through a conversation the other one started.
 * Requires PATCH_0049_ENABLED for the shared scope helpers. */
#define PATCH_0050_ENABLED 1

/* PATCH-0051: retired. Suppressing completed "Pause" preset reapplications
 * reduced repeat latency, but the permanent-build test changed Mario/Cappy
 * rendering and therefore disproved this as a safe fix. Keep the code behind
 * its kill switch as historical recovery evidence only. */
#define PATCH_0051_ENABLED 0

/* PATCH-0052: menu-controlled OCoop lifecycle. Native SeparatePlay cannot stay
 * enabled because it changes Mario/Cappy input and camera semantics. Capture
 * Start/One Player requests into a private mode, force native SeparatePlay
 * false, rebuild the current StageScene through its native kill/sequence path,
 * and expose the private bit only to the five Ghidra-proven PauseMenu queries.
 * PATCH-0001 and co-op HUD construction consume this private mode at scene
 * initialization. Confirmed across two complete activation/deactivation cycles. */
#define PATCH_0052_ENABLED 1

#if PATCH_0052_ENABLED
namespace patch0052 {
static bool sTwoPlayer = false;
static bool sKillPending = false;
static unsigned sRequests = 0;
static unsigned sMenuQueries = 0;

static bool IsTwoPlayer() {
    return sTwoPlayer;
}

static bool IsPauseMenuSeparatePlayReturn(uintptr_t lr) {
    const uintptr_t base =
        (uintptr_t)exl::util::modules::GetTargetOffset(0);
    if (lr < base)
        return false;
    const uintptr_t nso = lr - base;
    return nso == (uintptr_t)PatchOffsets::PauseMenuAppearSeparateReturn ||
           nso == (uintptr_t)PatchOffsets::PauseMenuSetNormalSeparateReturn ||
           nso == (uintptr_t)PatchOffsets::PauseMenuWaitLabelSeparateReturn ||
           nso == (uintptr_t)PatchOffsets::PauseMenuWaitGuardSeparateReturn ||
#if OCOOP_GAME == 130
           /* 1.3.0 added two more pause-menu isSeparatePlay queries. */
           nso == (uintptr_t)PatchOffsets::PauseMenuWaitSelectSeparateReturn ||
           nso == (uintptr_t)PatchOffsets::PauseMenuAfterTitleSeparateReturn ||
#endif
           nso == (uintptr_t)PatchOffsets::PauseMenuWaitBranchSeparateReturn;
}

#if OCOOP_GAME == 130
/* GameDataFunction::restartStage / GameDataFile::restartStage were dead code in
 * 1.0.0 (only this mod called them) and are gone from 1.3.0. This replays the
 * body 1.3.0 still inlines at the end of GameDataFile::missAndRestartStage
 * (0x4c95e4..0x4c9658), which is the 1.0.0 restartStage body with 1.3.0 field
 * offsets plus one new guard byte. */
static void RestartStageV130(void* holder) {
    const uintptr_t base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
    const uintptr_t file =
        *(const uintptr_t*)((uintptr_t)holder + PatchOffsets::GameDataHolderFile);
    *(unsigned char*)(file + PatchOffsets::GameDataFileRestartFlag) = 0;

    const char nullChar =
        **(const char* const*)(base + PatchOffsets::SeadNullCharGotSlot);
    if (**(const char* const*)(file + PatchOffsets::GameDataFileStageNameA) == nullChar)
        return;
    **(char**)(file + PatchOffsets::GameDataFileStageNameB) = nullChar;
    **(char**)(file + PatchOffsets::GameDataFileStageNameC) = nullChar;

    const uintptr_t fileHolder =
        *(const uintptr_t*)(file + PatchOffsets::GameDataFileHolder);
    if (*(const unsigned char*)(fileHolder + PatchOffsets::GameDataHolderRestartGuard) != 0)
        return;

    void* str = (void*)(file + PatchOffsets::GameDataFileRestartString);
    auto slot = *(void (**)(void*))(*(uintptr_t*)str + 0x18);
    slot(str);

    auto format = reinterpret_cast<void (*)(void*, const char*, ...)>(
        base + PatchOffsets::SeadBufferedSafeStringFormat);
    format((void*)(file + PatchOffsets::GameDataFileRestartDest), "%s",
           *(const char* const*)(file + PatchOffsets::GameDataFileRestartSource));
}
#endif
}
#endif
#define PATCH_0016_FALL_TIMEOUT_FRAMES 120
/* v3: the to-3D direction CYCLES instead of stalling (run 20-22-39: three
 * startRecovery fires ~4 s apart in ONE Abyss episode): the 2D-form player
 * falls through the 3D world into a death/abyss area, which restarts the
 * recovery before the fall reaches 120 frames (~90 per cycle), so v2's
 * force-land never fired. There is no native landing to wait for in this
 * direction (2D-only collision filter, no 3D ground), so fire early. */
#define PATCH_0016_FALL_TIMEOUT_TO3D_FRAMES 45

/* PATCH-0010: per-player terminal death + delayed individual respawn. The
 * user-facing delay is loaded from settings.ini; the game tick rate remains an
 * internal conversion invariant. The countdown starts only after the native
 * PlayerStateDamageLife death animation completes. */
#define PATCH_0010_ENABLED 1

/* PATCH-0033: redirect the terminal cliff route before Abyss can appear and
 * execute its inner Recovery state. The hook is caller-specific so PATCH-0010's
 * later delayed-respawn call to the same helper retains native recovery. */
#define PATCH_0033_ENABLED 1

/* PATCH-0034: P1's native zero-health cliff branch bypasses the helper used by
 * PATCH-0033 and queues NrvAbyss directly. Replace only that direct terminal
 * P1 selector with the same native Damage nerve. */
#define PATCH_0034_ENABLED 1

/* PATCH-0035: P1's native death lifecycle clears its recorded 3D safety point.
 * At the delayed-respawn boundary, seed that native recovery object from the
 * still-live partner before asking isValid(), then let PATCH-0003 keep tracking
 * the partner through the ordinary recovery state. */
#define PATCH_0035_ENABLED 1

/* PATCH-0038: hand the shared camera target fully to surviving P2 when P1 is
 * terminal, and slightly before the death-area boundary when one-heart P1 is
 * genuinely falling away below P2 along local gravity. The same experiment
 * retains PATCH-0037's proven pose-liveness prerequisite, but supersedes that
 * standalone patch after its exact-build visual disproof. */
#define PATCH_0038_ENABLED 1
constexpr float PATCH_0038_FALL_BELOW_PARTNER = 300.0f;
constexpr float PATCH_0038_FALL_SPEED = 1.0f;

/* PATCH-0040: extend PATCH-0038's proven early-fall target handoff to every P1
 * health state. Health does not identify an abyss fall; the existing
 * gravity-relative separation and downward-speed gates remain the bounded
 * signal. Disabling this switch restores PATCH-0038's confirmed one-heart
 * behavior exactly. */
#define PATCH_0040_ENABLED 1

/* PATCH-0041: keep PATCH-0038/0040's surviving-P2 camera ownership through
 * P1's complete native NrvAbyss recovery. Matching PlayerStateAbyss source and
 * Ghidra recovery-exit analysis from 20260714 proves that the outer actor nerve
 * remains Abyss through bubble travel and recovery fall, then ends only after
 * landing. Disabling this switch restores PATCH-0040 exactly. */
#define PATCH_0041_ENABLED 1

/* PATCH-0042: mirror the confirmed P1 fall/recovery camera policy for P2.
 * While P1 remains live, exclude falling, terminal, or outer-NrvAbyss P2 from
 * midpoint and zoom production by retaining ActorCameraTarget's stock complete
 * P1 output and feeding zero separation to PATCH-0008. The same shared fall
 * gates and landing-state boundary apply; disabling restores PATCH-0041. */
#define PATCH_0042_ENABLED 1

/* PATCH-0046: require Odyssey's live PlayerColliderHakoniwa to report no
 * reachable ground before PATCH-0040/0042 may perform an early cliff-camera
 * handoff. Runtime comparison proved the false lower-platform episode had
 * isAboveGround=1 at the decision frame while the real abyss had
 * isAboveGround=0. Invalid collider state fails closed; native terminal/Abyss
 * camera handling remains unchanged. */
#define PATCH_0046_ENABLED 1

/* PATCH-0043: do not start PATCH-0006's distance bubble unless the destination
 * partner is currently grounded and not controlling another actor. Disabling
 * this switch restores PATCH-0006's exact trigger behavior. */
#define PATCH_0043_ENABLED 1

/* PATCH-0044: hold PlayerStateRecoveryDead's final bubble-pop transition while
 * its live destination partner is airborne or controlling another actor. The
 * step-helper trampoline is restricted to exeRecovery's unique LR 0x47a200. */
#define PATCH_0044_ENABLED 1

/* PATCH-0045: arm camera exclusion at PATCH-0006's exact forced-distance
 * bubble producer. P2's outer NrvAbyss does not become visible until late in
 * bubble travel. v2 gives an armed P2 bubble priority over PATCH-0040's P1-fall
 * handoff. v3 begins that priority at PATCH-0043's capture/rocket hold, before
 * rocket-exit motion can start interpolation toward the idle player, and carries
 * it through FIRE and the confirmed outer-Abyss exit boundary. */
#define PATCH_0045_ENABLED 1

 
#define PATCH_0018_ENABLED 1
constexpr unsigned PATCH_0010_GAME_TICKS_PER_SECOND = 60;

/* PATCH-0019: Recommendation A + Tier A coin-race core. Scores are private,
 * display-only sidecars; Odyssey's native shared coin economy is untouched.
 * The first player to the configured target gets a visual winner marker, but
 * gameplay and native coin spending continue normally. */
#define PATCH_0019_ENABLED 1

/* PATCH-0020: promote the runtime-confirmed ShineGet sender selector to
 * permanent per-player moon crediting and persist scores per native save ID
 * and world ID in a checksummed two-slot journal beside Odyssey's save. */
#define PATCH_0020_ENABLED 1

/* PATCH-0021: extend PATCH-0020's crash-safe per-save/per-world journal to
 * the private coin scoreboard. A version-2 journal stores both competition
 * rows and migrates all moon records from PATCH-0020's version-1 files. */
#define PATCH_0021_ENABLED 1

/* PATCH-0022: classify accepted ShineGet before native setGotShine. Repeat
 * moons award five coins to the known collector and never increment a moon
 * sidecar. Coalesce burst credits before touching the save:/ journal. */
#define PATCH_0022_ENABLED 1

/* PATCH-0023: never touch OCoop's direct save:/ journal while Odyssey's
 * SaveDataDirector owns an asynchronous read/write/commit sequence. Two
 * independent crashes reached NinSaveFileDevice::tryCommit on the native save
 * thread after sidecar persistence was introduced; the 2026-07-17 hardware
 * fatal aborted inside nn::fs::CreateFile below CommitSaveData while the HUD
 * showed Saving.... Busy writes remain dirty and retry after PATCH-0022's
 * existing coalescing interval. */
#define PATCH_0023_ENABLED 1

/* PATCH-0024: DemoChangeWorldScene deliberately continues executing player
 * movement after the retiring StageScene is gone. Detach our cached
 * StageSceneLayout-owned HUD pointers at the exact change-world talk entry so
 * PATCH-0006's per-player callback cannot dereference freed layout actors. */
#define PATCH_0024_ENABLED 1

/* PATCH-0025: one shared camera, controllable by either player's right stick.
 * Native calcCameraMoveInput stays authoritative for P1; mirror P2's exact
 * PlayerInfo->mInput->getStickCameraRaw read and replace the output only when
 * P2's deflection is larger (P1 wins ties; both-neutral stays neutral - no
 * drift, no double speed). Solo play: tryGetPlayerActor(.,1) is nullptr ->
 * bit-identical native. Camera reset (L/R) and zoom (ZL/ZR) stay P1-only in v1
 * by design. */
#define PATCH_0025_ENABLED 1

/* PATCH-0026: the custom shared MoonTotal pane follows the current kingdom.
 * The prior getTotalShineNum(holder,-1) was save-wide, so Cascade's count was
 * carried into Sand. Use the native current-world getGotShineNum producer. */
#define PATCH_0026_ENABLED 1

/* PATCH-0027: Grand Shines credit three private competition moons. Ghidra run
 * 20260718-142945 proves Shine::setGrandShine writes 2 to Shine+0x1a0 and
 * Shine::receiveMsg branches on that same typed field. Read it before Orig;
 * PATCH-0022's existing pre-Orig isGot selector still suppresses repeats. */
#define PATCH_0027_ENABLED 1

/* PATCH-0028: preserve the punching player's sensor when BlockBrick2D accepts
 * PlayerUpperPunch2D. Native BlockStateSingleItem stores the block's own
 * receiver sensor at +0x28 before appearItemFromObj consumes it as attacker
 * provenance. Replace only that proven field after Orig. Coin2D's automatic
 * CountUp path bypasses PATCH-0019's existing Coin2D::receiveMsg hook. The
 * exact binary 2D-item initializer enables ItemType::Coin (0), not Coin2D (1),
 * for this brick; accepted type 0 therefore receives one private score credit.
 * Odyssey remains solely responsible for the native total and item spawn. */
#define PATCH_0028_ENABLED 1

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_011.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_012.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_013.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_014.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_015.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_016.inc"
#endif

/* PATCH-0015: preserve the stock full miss only when both registered players
 * are simultaneously terminal. A replace hook uses no trampoline record. */
#define PATCH_0015_ENABLED 1

static bool IsPtr8(uintptr_t p) {
    return p > 0x10000 && p < 0x8000000000UL && (p & 7) == 0;
}

/* Resolve a game function pointer from its NSO offset (exlaunch adds the base). */
template <typename T>
static T OcoopFn(ptrdiff_t nso) {
    return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(nso));
}

// Borrow native scene identities on demand: no actor/holder cache survives
// an event, stage teardown or controller reconnect. Game update thread only.
namespace players {
using namespace ocoop::ownership;
static QueryFrame sQuery;
static EventFrame sEvent;
// Accepted Moon correlation; only the exact build-checked GetShine adapter
// may use it to select the animation actor. Never assign boss ownership.
static EventFrame sLastAcceptedMoon;
static ocoop::interaction::MoonLedger sMoonLedger{};
#if OCOOP_GAME == 130
static void ResetTransition();
static bool TransitionActive();
static ocoop::metro::Victory sMetro{};
static bool MetroActive() { return sMetro.Active(sQuery.generation, patch0052::IsTwoPlayer()); }
static void MetroObserve(ocoop::metro::Phase phase) {
    if (sMetro.Observe(sQuery.generation, patch0052::IsTwoPlayer(), phase))
        Logging.Log("[OCoop] METRO phase=%u gen=%u", static_cast<unsigned>(phase), sQuery.generation);
}
#endif
static void SceneBoundary(const char* reason) {
#if OCOOP_GAME == 130
    motionassist::Suspend();
    if (MetroActive())
        Logging.Log("[OCoop] METRO scene boundary phase=%u gen=%u reason=%s",
                    static_cast<unsigned>(sMetro.phase), sQuery.generation, reason);
    sMetro.Reset();
    ResetTransition();
#endif
    if (ocoop::config::Get().storyOwnershipTrace || ocoop::config::Get().debugMenuEnabled)
        Logging.Log("[OCoop] CONTEXT boundary reason=%s generation=%u->%u event=%u owner=%d",
                    reason, sQuery.generation, sQuery.generation+1,
                    static_cast<unsigned>(sEvent.kind), sEvent.owner.slot);
    Invalidate(sQuery);
    sEvent = {};
    sEvent.generation = sQuery.generation;
    sMoonLedger.Reset();
    sLastAcceptedMoon = {};
    sLastAcceptedMoon.generation = sQuery.generation;
}
static void TraceEvent(const EventFrame& event, bool accepted) {
    if (!ocoop::config::Get().debugMenuEnabled && !ocoop::config::Get().storyOwnershipTrace) return;
    static unsigned counts[static_cast<unsigned>(EventKind::Talk) + 1]{};
    const unsigned kind = static_cast<unsigned>(event.kind);
    if (kind == 0 || kind >= sizeof(counts) / sizeof(counts[0]) || counts[kind] >= 48) return;
    ++counts[kind];
    Logging.Log("[OCoop] OWNER event=%u owner=%d source=%u generation=%u accepted=%d stale=%d",
                kind, event.owner.slot, static_cast<unsigned>(event.owner.source),
                event.generation, static_cast<int>(accepted),
                static_cast<int>(event.generation != sQuery.generation));
}
static void TraceDemo(int participant, const char* phase, uintptr_t caller) {
    if (!ocoop::config::Get().storyOwnershipTrace) return;
    static unsigned count = 0;
    if (count++ >= 96) return;
    const uintptr_t base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
    const uintptr_t offset = exl::util::GetMainModuleInfo().m_Text.InRange(caller) ? caller - base : 0;
    const int recentMoon = sLastAcceptedMoon.kind == EventKind::Moon
        ? AcceptedSlot(sLastAcceptedMoon, sQuery.generation, true) : kUnknown;
    Logging.Log("[OCoop] STORY cinematic phase=%s participant=%d event=%u initiator=%d lastMoon=%d generation=%u caller=0x%lx",
                phase, participant, static_cast<unsigned>(sEvent.kind), sEvent.owner.slot,
                recentMoon, sQuery.generation, (unsigned long)offset);
}
static void* ActorAt(const void* anchor, int slot, const void** holder = nullptr) {
    if (holder) *holder = nullptr;
    if (!IsPtr8((uintptr_t)anchor) || !ValidSlot(slot)) return nullptr;
    const unsigned generation = sQuery.generation;
    const QueryScope raw(sQuery, {nullptr, kUnknown, true, holder});
    auto lookup = OcoopFn<void* (*)(const void*, int)>(PatchOffsets::AlTryGetPlayerActor);
    void* actor = lookup(anchor, slot);
    if (generation != sQuery.generation) {
        if (holder) *holder = nullptr;
        return nullptr;
    }
    return IsPtr8((uintptr_t)actor) ? actor : nullptr;
}
static void* ActorFromHolder(const void* holder, int slot) {
    if (!IsPtr8((uintptr_t)holder) || !ValidSlot(slot)) return nullptr;
    // PATCH-0015 established the registered count at PlayerHolder+0x0c.
    const int count = *(const int*)((uintptr_t)holder + 0x0c);
    if (count < 0 || count > kSlotCount || slot >= count) return nullptr;
    const unsigned generation = sQuery.generation;
    const QueryScope raw(sQuery, {nullptr, kUnknown, true, nullptr});
    auto lookup = OcoopFn<void* (*)(const void*, int)>(PatchOffsets::AlGetPlayerActorFromHolder);
    void* actor = lookup(holder, slot);
    return generation == sQuery.generation && IsPtr8((uintptr_t)actor) ? actor : nullptr;
}
using ocoop::context::PlayerContext;
static PlayerContext ActorContext(const void* anchor, const void* actor, int count = 2) {
    const unsigned generation = sQuery.generation;
    return ocoop::context::ResolveContext(sQuery.generation, [&] {
        if (!IsPtr8((uintptr_t)actor)) return Owner{};
        return DirectOwner(ResolveSlot(actor, count, [anchor, generation](int slot) {
            return generation == sQuery.generation ? ActorAt(anchor, slot) : nullptr;
        }));
    });
}
static int SlotOf(const void* anchor, const void* actor, int count = 2) {
    return ActorContext(anchor, actor, count).Slot(sQuery.generation);
}
// Bounded trace, independent of existing story diagnostics. No raw pointers.
static void TraceContext(const char* path, PlayerContext context, ocoop::context::Effect effect) {
    if (!ocoop::config::Get().debugMenuEnabled && !ocoop::config::Get().storyOwnershipTrace) return;
    static unsigned counts[4]{};
    const unsigned index = std::strcmp(path, "damage") == 0 ? 0 :
        std::strcmp(path, "heart") == 0 ? 1 : std::strcmp(path, "oxygen") == 0 ? 2 : 3;
    if (counts[index] >= 64) return;
    ++counts[index];
    Logging.Log("[OCoop] CONTEXT path=%s slot=%d source=%u generation=%u current=%u effect=%u",
                path, context.owner.slot, static_cast<unsigned>(context.owner.source),
                context.generation, sQuery.generation, static_cast<unsigned>(effect));
}
// One capture identity layout, used only with a registered player or
// a native PlayerHackKeeper callback. A nonzero sensor is the native active flag.
struct CaptureView {
    uintptr_t keeper = 0, sensor = 0;
    const void* cap = nullptr;
    const void* controlled = nullptr;
};
static CaptureView CaptureFromKeeper(uintptr_t keeper) {
    if (!IsPtr8(keeper)) return {};
    CaptureView view{};
    view.keeper = keeper;
    view.sensor = *reinterpret_cast<const uintptr_t*>(keeper + 0x70);
    const uintptr_t cap = *reinterpret_cast<const uintptr_t*>(keeper + 0x08);
    if (IsPtr8(cap)) view.cap = reinterpret_cast<const void*>(cap);
    if (view.sensor) {
        const uintptr_t controlled = *reinterpret_cast<const uintptr_t*>(keeper + 0x68);
        if (IsPtr8(controlled)) view.controlled = reinterpret_cast<const void*>(controlled);
    }
    return view;
}
static CaptureView CaptureOf(const void* player) {
    if (!IsPtr8((uintptr_t)player)) return {};
    return CaptureFromKeeper(*reinterpret_cast<const uintptr_t*>((uintptr_t)player + 0x208));
}
static PlayerContext SensorContext(const void* anchor, const void* sensor, int count = 2,
                                   bool requirePlayerSensor = false, bool allowAliases = false) {
    const unsigned generation = sQuery.generation;
    return ocoop::context::ResolveContext(sQuery.generation, [&] {
        if (!IsPtr8((uintptr_t)anchor) || !IsPtr8((uintptr_t)sensor)) return Owner{};
        if (requirePlayerSensor &&
            !OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsSensorPlayer)(sensor)) return Owner{};
        if (generation != sQuery.generation) return Owner{};
        const void* host = OcoopFn<void* (*)(const void*)>(PatchOffsets::AlGetSensorHost)(sensor);
        if (!IsPtr8((uintptr_t)host) || generation != sQuery.generation) return Owner{};
#if OCOOP_GAME == 130
        if (allowAliases) return ResolveRelated(host, count, [anchor, generation](int slot) {
            if (generation != sQuery.generation) return ActorIdentity{};
            const void* actor = ActorAt(anchor, slot);
            const auto capture = CaptureOf(actor);
            return ActorIdentity{actor, capture.cap, capture.controlled};
        });
#else
        (void)allowAliases;
#endif
        return ActorContext(anchor, host, count).owner;
    });
}
static int SenderSlot(const void* anchor, const void* sensor, int count = 2,
                      bool requirePlayerSensor = false) {
    return SensorContext(anchor, sensor, count, requirePlayerSensor).Slot(sQuery.generation);
}
#if OCOOP_GAME == 130
static PlayerContext SenderContext(const void* anchor, const void* sensor) {
    return SensorContext(anchor, sensor, 2, false, true);
}
#endif
static auto RosterAt(const void* anchor, int count = kSlotCount) {
    return ocoop::context::ReadRoster<void*>(sQuery.generation, count,
        [anchor](int slot) { return ActorAt(anchor, slot); });
}
static auto RosterFromHolder(const void* holder) {
    return ocoop::context::ReadRoster<void*>(sQuery.generation, 2,
        [holder](int slot) { return ActorFromHolder(holder, slot); });
}
static const void* HolderFromScene(const void* scene) {
    if (!IsPtr8((uintptr_t)scene)) return nullptr;
    const unsigned generation = sQuery.generation;
    const auto holder = OcoopFn<const void* (*)(const void*)>(PatchOffsets::AlGetScenePlayerHolder)(scene);
    return generation == sQuery.generation && IsPtr8((uintptr_t)holder) ? holder : nullptr;
}
static PlayerContext NearestContext(const void* anchor, bool requireBoth, float* outD1 = nullptr,
                                    float* outD2 = nullptr) {
    const auto roster = RosterAt(anchor, 2);
    const unsigned generation = roster.generation;
    if (!roster.valid || generation != sQuery.generation || !IsPtr8((uintptr_t)anchor))
        return {{}, generation};
    auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
    auto valid = [](const float* p) { const auto v = (uintptr_t)p;
        return v > 0x10000 && v < 0x8000000000UL && (v & 3) == 0; };
    const float* origin = getTrans(anchor);
    if (!valid(origin) || generation != sQuery.generation) return {{}, generation};
    const float pos[3] = {origin[0], origin[1], origin[2]};
    float dist[2]{};
    bool found[2]{};
    for (int slot = 0; slot < 2; ++slot) {
        void* actor = roster.At(slot, sQuery.generation);
        if (!actor) continue;
        const float* p = getTrans(actor);
        if (!valid(p) || generation != sQuery.generation) continue;
        const float dx = p[0]-pos[0], dy = p[1]-pos[1], dz = p[2]-pos[2];
        found[slot] = true;
        dist[slot] = dx*dx + dy*dy + dz*dz;
    }
    if (generation != sQuery.generation) return {{}, generation};
    if (outD1 && found[0]) *outD1 = dist[0];
    if (outD2 && found[1]) *outD2 = dist[1];
    return ocoop::context::Nearest(generation, found[0], dist[0], found[1], dist[1], requireBoth);
}
static int ControllerPort(int slot) {
    if (!ValidSlot(slot)) return -1;
    return OcoopFn<int (*)(int)>(PatchOffsets::AlGetPlayerControllerPort)(slot);
}
static ocoop::context::Ports ControllerPorts() {
    const unsigned generation = sQuery.generation;
    const int first = ControllerPort(0), second = ControllerPort(1);
    return {first, second, generation};
}
static QueryFrame FrameFor(const void* anchor, int slot) {
    const void* holder = nullptr;
    if (slot > 0 && ValidSlot(slot)) {
        const unsigned generation = sQuery.generation;
        void* p = ActorAt(anchor, slot);
        if (!p || generation != sQuery.generation) return {};
        // Confirm both identities against the observed holder, rather than
        // assuming any nested native lookup necessarily used this scene.
        void* p1 = ActorAt(anchor, 0, &holder);
        if (generation != sQuery.generation) return {};
        if (p1 && p1 != p && IsPtr8((uintptr_t)holder) &&
            ActorFromHolder(holder, 0) == p1 &&
            generation == sQuery.generation &&
            ActorFromHolder(holder, slot) == p &&
            generation == sQuery.generation)
            return {holder, slot, false, nullptr};
#if OCOOP_GAME == 130
        // Same proven SceneInfo chain used by the existing Spark Pylon hook.
        // Some native lookups may bypass the trampoline; corroborate the
        // scene holder against both registered actor identities before use.
        if (p1) {
            auto getSceneInfo = OcoopFn<const void* (*)(const void*)>(
                PatchOffsets::AlGetActorSceneInfo);
            const auto* info = static_cast<const unsigned char*>(getSceneInfo(anchor));
            if (generation == sQuery.generation && IsPtr8((uintptr_t)info)) {
                const void* candidate = *reinterpret_cast<const void* const*>(info + 0x58);
                if (p1 != p && generation == sQuery.generation &&
                    ActorFromHolder(candidate, 0) == p1 &&
                    generation == sQuery.generation &&
                    ActorFromHolder(candidate, slot) == p &&
                    generation == sQuery.generation)
                    return {candidate, slot, false, nullptr};
            }
        }
#endif
        static unsigned missed = 0;
        if (missed < 12) {
            ++missed;
            Logging.Log("[OCoop] OWNER no native holder observed slot=%d generation=%u",
                        slot, sQuery.generation);
        }
    }
    return {};
}
static QueryFrame FrameFor(const void* anchor, PlayerContext context) {
    if (!context.Current(sQuery.generation)) return {};
    const auto frame = FrameFor(anchor, context.Slot(sQuery.generation));
    return context.Current(sQuery.generation) ? frame : QueryFrame{};
}
} // namespace players

// Discovery only. No routing, native save mutations, or actor refreshes.
// Layout initialization may execute on a loader thread; publish the setting
// atomically at the stage boundary and bound log volume across the session.
#if OCOOP_GAME == 130
namespace crazycap {
static std::atomic<unsigned> confirmedEquip{0};
static bool p2Closet = false;
static uintptr_t requestType = 0, equipType = 0, learnedCloset = 0;
static unsigned recoverGeneration = 0, healthyFrames = 0, elapsed = 0;
static ocoop::wardrobe::Name oldHat, oldBody;
static std::atomic<int> shopPort{-1};
static int talkPort = -1;
static unsigned talkGeneration = 0;
static players::PlayerContext talkOwner{};
static int talkOwnerPort = -1;
static unsigned talkGrace = 0;
static bool talkDemoSeen = false;
static void ClearTalkOwner() {
    talkPort = -1;
    talkOwner = {};
    talkOwnerPort = -1;
    talkGrace = 0;
    talkDemoSeen = false;
}
static const void* shopLayout = nullptr;

static unsigned lastButtons = 0, quietTicks = 2;
static bool closetDemoSeen = false;
static bool inventoryChecked = false;
static bool luigiOwned = false;
static bool wardrobeMapped = false;
static uintptr_t capList, bodyList, stringType;
static void* activeHolder;
static void* spawningP1;
static uint64_t saveKey;
static uint32_t sequence;
static unsigned p2EquipGeneration;
static ocoop::wardrobe::Outfit outfit;
static ocoop::wardrobe::Name pendingHat;
static ocoop::wardrobe::Outfit shopSelection;
static bool shopSelectionPending, shopSelectionValid;
constexpr char kLuigi[] = "MarioColorLuigi";
constexpr uintptr_t kTriggerA = 0x5cfbd0; // SMO Practice, SMOVER 130, al/util.hpp

static bool Connected(int port) {
    return port >= 0 && OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected)(port);
}
static bool PressedA(int port) {
    return Connected(port) && OcoopFn<bool (*)(int)>(kTriggerA)(port);
}

// Called at the game's talk-demo transition, including deferred NPC starts.
// Explicit physical ports also distinguish overlaps between the two players.
static void TalkStarted() {
    const auto ports = players::ControllerPorts();
    const int p1 = ports.first, p2 = ports.second;
    const bool first = PressedA(p1), second = PressedA(p2);
    const unsigned now = unsigned(first) | (unsigned(second) << 1);
    const unsigned buttons = now ? now : (quietTicks <= 1 ? lastButtons : 0u);
    const auto owner = ocoop::interaction::TalkOwner(ports, players::sQuery.generation,
                                                      buttons, Connected(p1), Connected(p2));
    talkOwner = owner;
    talkOwnerPort = ports.PortFor(owner, players::sQuery.generation);
    talkGrace = 2;
    talkDemoSeen = false;
    talkPort = owner.Slot(players::sQuery.generation) == 1 ? p2 : -1;
    talkGeneration = owner.generation;
    players::TraceEvent(ocoop::context::Event(owner, players::EventKind::Talk), talkOwnerPort >= 0);
    Logging.Log("[OCoop] CRAZYCAP talk start A=%d/%d chosen-port=%d", first, second, talkPort);
}
static bool Writable(uintptr_t address, size_t length) {
    if (!IsPtr8(address)) return false;
    MemoryInfo info{};
    u32 page = 0;
    return svcQueryMemory(&info, &page, address) == 0 && (info.perm & Perm_Rw) == Perm_Rw &&
           address >= info.addr && address - info.addr < info.size &&
           length <= info.size - (address - info.addr);
}
static constexpr size_t kStringStride = 0x58;
static const char* StringData(uintptr_t object, uintptr_t type) {
    if (type != *reinterpret_cast<const uintptr_t*>(object)) return nullptr;
    const auto data = *reinterpret_cast<const uintptr_t*>(object + 8);
    // Depending on ABI padding, the inline buffer starts at +0x14 or +0x18.
    if ((data != object + 0x14 && data != object + 0x18) ||
        *reinterpret_cast<const int*>(object + 0x10) != 64) return nullptr;
    const auto str = reinterpret_cast<const char*>(data);
    return std::memchr(str, 0, 64) ? str : nullptr;
}
struct InventoryPart {
    uintptr_t empty = 0;
    bool owned = false;
};
static bool InspectPart(uintptr_t array, uintptr_t type, const char* equipped, InventoryPart& part) {
    if (!Writable(array, 64*kStringStride)) return false;
    // The closet seeds its first Mario row before applying its owned-item
    // predicates to the remaining catalog. Early saves can omit that row.
    bool hasEquipped = std::strcmp(equipped, "Mario") == 0;
    for (unsigned i = 0; i < 64; ++i) {
        const auto object = array + i*kStringStride;
        const auto name = StringData(object, type);
        if (!name) return false;
        if (!*name && !part.empty) part.empty = object;
        if (std::strcmp(name, equipped) == 0) hasEquipped = true;
        if (std::strcmp(name, kLuigi) == 0) part.owned = true;
    }
    return hasEquipped && (part.owned || part.empty);
}
static bool Owns(uintptr_t list, const char* name) {
    if (!list || !name || !*name) return false;
    if (std::strcmp(name, "Mario") == 0) return true;
    for (unsigned i = 0; i < 64; ++i) {
        const auto entry = StringData(list + i*kStringStride, stringType);
        if (entry && !std::strcmp(entry, name)) return true;
    }
    return false;
}
using Journal = ocoop::wardrobe::Journal;
static bool wardrobeSdMounted = false;
static void JournalPath(char* path, unsigned slot, bool legacy = false) {
    const char* prefix = legacy ? "save:/OCoopCloset" : "ocoop:/OCoopCloset";
    unsigned n = std::strlen(prefix);
    std::memcpy(path, prefix, n);
    for (int shift = 60; shift >= 0; shift -= 4)
        path[n++] = "0123456789abcdef"[(saveKey >> shift) & 15];
    path[n++] = slot ? 'B' : 'A';
    std::memcpy(path+n, ".bin", 5);
}
static bool ReadOutfit(unsigned slot, Journal& record, bool legacy = false) {
    char path[48];
    JournalPath(path, slot, legacy);
    nn::fs::FileHandle handle{};
    if (nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Read)) return false;
    long size = 0;
    bool ok = !nn::fs::GetFileSize(&size, handle) && size == sizeof(record) &&
              !nn::fs::ReadFile(handle, 0, &record, sizeof(record));
    nn::fs::CloseFile(handle);
    return ok && record.Valid(saveKey) && Owns(bodyList, record.outfit.body.text) &&
           Owns(capList, record.outfit.hat.text);
}
static void LoadOutfit() {
    if (!wardrobeSdMounted) {
        const Result result = nn::fs::MountSdCardForDebug("ocoop");
        wardrobeSdMounted = result == 0;
        Logging.Log("[OCoop] CRAZYCAP wardrobe SD mount result=0x%x", unsigned(result));
    }
    Journal latest{};
    for (unsigned slot = 0; slot < 2; ++slot) {
        Journal candidate{};
        if (ReadOutfit(slot, candidate, true) && candidate.sequence > latest.sequence)
            latest = candidate;
        if (wardrobeSdMounted && ReadOutfit(slot, candidate) && candidate.sequence >= latest.sequence)
            latest = candidate;
    }
    if (latest.sequence) {
        sequence = latest.sequence;
        outfit = latest.outfit;
    } else {
        sequence = 0;
        const auto& cfg = ocoop::config::Get();
        outfit.body.Assign(Owns(bodyList, cfg.p2Body) ? cfg.p2Body : kLuigi);
        outfit.hat.Assign(Owns(capList, cfg.p2Cap) ? cfg.p2Cap : kLuigi);
    }
    Logging.Log("[OCoop] CRAZYCAP P2 wardrobe loaded revision=%u body=%s hat=%s",
                sequence, outfit.body.text, outfit.hat.text);
}
static bool StoreOutfit(const ocoop::wardrobe::Outfit& selected) {
    if (!wardrobeSdMounted || !saveKey || sequence == UINT32_MAX) return false;
    Journal record{};
    record.key = saveKey;
    record.sequence = sequence + 1;
    record.outfit = selected;
    record.checksum = record.Hash();
    char path[48];
    const unsigned slot = record.sequence & 1u;
    JournalPath(path, slot);
    nn::fs::FileHandle handle{};
    if (nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Write)) {
        if (nn::fs::CreateFile(path, sizeof(record)) ||
            nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Write)) return false;
    }
    const auto flush = nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush);
    const auto result = nn::fs::WriteFile(handle, 0, &record, sizeof(record), flush);
    nn::fs::CloseFile(handle);
    Journal check{};
    if (result || !ReadOutfit(slot, check) || check.checksum != record.checksum) return false;
    sequence = record.sequence;
    outfit = selected;
    return true;
}
static void EnsureStarter(void* actor) {
    if (inventoryChecked) return;
    inventoryChecked = true;
    if (!wardrobeMapped || !actor) return;
    auto skip = [](const char* reason) { Logging.Log("[OCoop] CRAZYCAP starter skipped: %s", reason); };
    void* holder = nullptr;
    OcoopFn<void (*)(void**, const void*)>(PatchOffsets::GameDataHolderAccessorCtor)(
        &holder, static_cast<const char*>(actor) + 0x20);
    if (!IsPtr8((uintptr_t)holder)) return skip("holder");
    const auto file = *reinterpret_cast<const uintptr_t*>((uintptr_t)holder + PatchOffsets::GameDataHolderFile);
    constexpr uintptr_t capField = 0x6f8;
    const auto current = capField + 4*sizeof(uintptr_t);
    if (!Writable(file, std::max<size_t>(current + 2*kStringStride, PatchOffsets::GameDataFileHolder + 8)) ||
        *reinterpret_cast<void* const*>(file + PatchOffsets::GameDataFileHolder) != holder ||
        !OcoopFn<int64_t (*)(void*)>(PatchOffsets::GameDataGetSaveDataIdForPrepo)(holder)) return skip("active save");

    const auto type = *reinterpret_cast<const uintptr_t*>(file + current);
    const auto& main = exl::util::GetMainModuleInfo();
    if (!main.m_Data.InRange(type) && !main.m_Rodata.InRange(type)) return skip("equipment type");
    const char* body = StringData(file + current, type);
    const char* hat = StringData(file + current + kStringStride, type);
    ocoop::wardrobe::Name bodyName, hatName;
    if (!bodyName.Assign(body) || !hatName.Assign(hat)) return skip("equipped names");
    const auto caps = *reinterpret_cast<const uintptr_t*>(file + capField);
    const auto clothes = *reinterpret_cast<const uintptr_t*>(file + 0x700);
    InventoryPart cap, cloth;
    if ((caps < clothes ? clothes-caps : caps-clothes) < 64*kStringStride ||
        !InspectPart(caps, type, hat, cap) || !InspectPart(clothes, type, body, cloth)) return skip("typed inventory");
    // Both typed, pre-allocated inventory slots have passed validation.
    // No shop transaction, currency call or equipment write is involved.
    auto format = OcoopFn<void (*)(void*, const char*, ...)>(PatchOffsets::SeadBufferedSafeStringFormat);
    if (!cap.owned) format(reinterpret_cast<void*>(cap.empty), "%s", kLuigi);
    if (!cloth.owned) format(reinterpret_cast<void*>(cloth.empty), "%s", kLuigi);
    InventoryPart verifiedCap, verifiedBody;
    auto ownsHat = OcoopFn<bool (*)(void*, const char*)>(0x4f2920);
    auto ownsBody = OcoopFn<bool (*)(void*, const char*)>(0x4f2910);
    luigiOwned = ownsHat(holder, kLuigi) && ownsBody(holder, kLuigi) && InspectPart(caps, type, hat, verifiedCap) && verifiedCap.owned &&
                InspectPart(clothes, type, body, verifiedBody) && verifiedBody.owned;
    if (!luigiOwned) {
        if (!cap.owned) format(reinterpret_cast<void*>(cap.empty), "%s", "");
        if (!cloth.owned) format(reinterpret_cast<void*>(cloth.empty), "%s", "");
    } else {
        capList = caps;
        bodyList = clothes;
        stringType = type;
        activeHolder = holder;
        saveKey = OcoopFn<int64_t (*)(void*)>(PatchOffsets::GameDataGetSaveDataIdForPrepo)(holder);
        LoadOutfit();

    }
    Logging.Log("[OCoop] CRAZYCAP Luigi starter verified=%d already-owned hat=%d body=%d", luigiOwned, cap.owned, cloth.owned);
}
static void SceneStart() {
    quietTicks = 2;
    lastButtons = 0;
    closetDemoSeen = inventoryChecked = luigiOwned = false;
    shopSelectionPending = false;
    activeHolder = spawningP1 = nullptr;
    capList = bodyList = saveKey = 0;
    outfit = {};
    pendingHat = {};
    shopPort.store(-1);
    ClearTalkOwner();
    talkGeneration = recoverGeneration = healthyFrames = elapsed = 0;
    shopLayout = nullptr;
    requestType = 0;
    p2Closet = false;
}
static void Spawn(const ocoop::wardrobe::Name& body, const ocoop::wardrobe::Name& hat) {
    const auto previous = confirmedEquip.exchange(0);
    const auto gen = players::sQuery.generation;
    if (previous && gen == previous + 1 && oldBody.Present() && oldHat.Present() &&
        body.Present() && hat.Present() && (p2EquipGeneration == previous || std::strcmp(oldBody.text, body.text) ||
                                             std::strcmp(oldHat.text, hat.text)))
    {
        recoverGeneration = gen;
        if (equipType) learnedCloset = equipType;
    }
    p2EquipGeneration = 0;
    equipType = 0;
    oldHat = hat;
    oldBody = body;
}
static void Control(void* p1, void* p2) {
    const auto demo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
    const unsigned buttons = unsigned(PressedA(players::ControllerPort(0))) |
                             (unsigned(PressedA(players::ControllerPort(1))) << 1);
    if (buttons) { lastButtons = buttons; quietTicks = 0; }
    else if (quietTicks < 2) ++quietTicks;
    EnsureStarter(p1);
    if (p2Closet) {
        if (demo(p1) || demo(p2)) closetDemoSeen = true;
        else if (closetDemoSeen) {
            p2Closet = closetDemoSeen = false;
            shopPort.store(-1);
        }
    }
    if (talkOwnerPort >= 0 && !shopLayout) {
        const bool active = demo(p1) || demo(p2);
        if (active) talkDemoSeen = true;
        else if (talkDemoSeen || !talkGrace) {
            ClearTalkOwner();
            if (!p2Closet) shopPort.store(-1);
        } else --talkGrace;
    }
    if (!recoverGeneration || recoverGeneration != players::sQuery.generation) return;
    if (++elapsed > 900) { recoverGeneration = 0; return; }
    const auto nerve = OcoopFn<bool (*)(const void*, const void*)>(PatchOffsets::AlIsNerve);
    const auto stuck = OcoopFn<const void*>(0x12b2ee8);
    const bool p2Ready = nerve(p2, OcoopFn<const void*>(0x12b2e20)) ||
                         nerve(p2, OcoopFn<const void*>(0x12b2e30));
    if (demo(p1) || demo(p2) || !p2Ready || !nerve(p1, stuck)) {
        healthyFrames = 0;
        return;
    }
    if (++healthyFrames < 90) return;
    recoverGeneration = 0;
    // The successful wardrobe cancel reached the native end-demo routine
    // (0x3c4b84 inside 0x3c4aa0). Let it perform its own state cleanup.
    OcoopFn<void (*)(void*)>(PatchOffsets::PlayerHakoniwaEndDemoPuppetable)(p1);
    Logging.Log("[OCoop] CRAZYCAP post-equip cleanup still-in-state=%d", int(nerve(p1, stuck)));
}
static void ShopOpen(void* actor, uintptr_t caller) {
    if (caller != (uintptr_t)exl::util::modules::GetTargetOffset(0x2d6abc)) return;
    shopLayout = actor;
    const auto ports = players::ControllerPorts();
    if (talkGeneration != players::sQuery.generation ||
        ports.Resolve(talkPort, players::sQuery.generation).Slot(players::sQuery.generation) != 1) return;
    shopPort.store(talkPort);
    Logging.Log("[OCoop] CRAZYCAP shop input owner=P2 port=%d", talkPort);
}
static bool P2Shop() {
    return shopLayout && talkPort >= 0 && shopPort.load() == talkPort &&
           talkGeneration == players::sQuery.generation;
}
static void ShopClose(void* actor) {
    if (!actor || actor != shopLayout) return;
    shopLayout = nullptr;
    shopSelectionPending = false;
    shopPort.store(-1);
    ClearTalkOwner();
}
} // namespace crazycap
#endif

namespace wardrobe_trace {
static std::atomic<bool> sEnabled{false};
#if OCOOP_GAME == 130
// Main-thread synchronous scope; no actor pointer outlives the native call.
static players::GenerationValue<bool> sClosetOpen{};
#endif
static std::atomic<unsigned> sGeneration{0};
static std::atomic_flag sTraceLock = ATOMIC_FLAG_INIT;
static ocoop::wardrobe::TraceBudget<256, 1> sLayouts;
static ocoop::wardrobe::TraceBudget<128, 3> sDecides;
static ocoop::wardrobe::TraceBudget<128, 2> sSticks;
static std::uint64_t Key(const char* label, uintptr_t offset) {
    std::uint64_t key = 14695981039346656037ULL;
    for (; *label; ++label) {
        key ^= static_cast<unsigned char>(*label);
        key *= 1099511628211ULL;
    }
    return key ^ (static_cast<std::uint64_t>(offset) * 1099511628211ULL);
}
template<unsigned Capacity, unsigned Samples>
static bool Allow(ocoop::wardrobe::TraceBudget<Capacity, Samples>& budget,
                  std::uint64_t key) {
    // Loader and main thread can call different probes concurrently. Drop a
    // contended diagnostic event rather than block game execution.
    if (sTraceLock.test_and_set(std::memory_order_acquire)) return false;
    const bool allowed = budget.Allow(key);
    sTraceLock.clear(std::memory_order_release);
    return allowed;
}
static uintptr_t Caller(uintptr_t lr) {
    if (!exl::util::GetMainModuleInfo().m_Text.InRange(lr)) return 0;
    return lr - (uintptr_t)exl::util::modules::GetTargetOffset(0);
}
#if OCOOP_GAME == 130
// Compare identities only. Never dereference a cached actor. The loader can
// initialize layouts while the main thread is sampling, so publish atomically.
static const char* const kWatch[] = {"P1", "P2", "Closet", "ClosetHead", "ClosetBody",
                                     "Shop", "ShopBG", "TalkMessageShop"};
static constexpr unsigned kCount = sizeof(kWatch) / sizeof(kWatch[0]);
static std::atomic<const void*> sWatch[kCount]{};
static ocoop::wardrobe::TraceBudget<256, 4> sTransitions;
static std::atomic<unsigned> sMarkerTicks{0};
static ocoop::wardrobe::TraceBudget<96, 1> sMarkedQueries;
static ocoop::wardrobe::TraceBudget<128, 1> sPowerupNerves;
static void ResetWatch() {
    sMarkerTicks.store(0);
    for (auto& ptr : sWatch) ptr.store(nullptr);
    // Old budgets are keyed by generation. Clear under the same lock used by
    // trace producers, once per stage while the player pair is being rebuilt.
    while (sTraceLock.test_and_set(std::memory_order_acquire)) {}
    sMarkedQueries.Reset();
    sPowerupNerves.Reset();
    sTransitions.Reset();
    sDecides.Reset();
    sSticks.Reset();
    sTraceLock.clear(std::memory_order_release);
}
static void WatchLayout(const void* actor, const char* name) {
    if (!sEnabled.load() || !actor || !name) return;
    for (unsigned i = 2; i < kCount; ++i)
        if (std::strcmp(kWatch[i], name) == 0) sWatch[i].store(actor);
}
static void Transition(const char* event, const void* actor, uintptr_t lr, const void* state = nullptr) {
    if (!sEnabled.load(std::memory_order_relaxed) || !actor) return;
    for (unsigned i = 0; i < kCount; ++i) {
        if (sWatch[i].load(std::memory_order_relaxed) != actor) continue;
        const auto caller = Caller(lr);
        const auto raw = reinterpret_cast<uintptr_t>(state);
        const auto& mod = exl::util::GetMainModuleInfo();
        const auto offset = mod.m_Total.InRange(raw) ? raw - mod.m_Text.m_Start : 0;
        if (caller && Allow(sTransitions, Key(event, caller) ^ offset ^ (std::uint64_t(i) << 56)))
            Logging.Log("[OCoop] WARDROBE event=%s subject=%s caller=0x%lx state=0x%lx generation=%u",
                        event, kWatch[i], (unsigned long)caller, (unsigned long)offset, sGeneration.load());
        return;
    }
}
// Opt-in, bounded discovery of native state transitions around a manual
// pickup marker. Record identities and module offsets only, never actor fields.
static void PowerupProbe(const void* actor, uintptr_t lr, const void* nerve) {
    if (!sEnabled.load(std::memory_order_relaxed) ||
        !ocoop::config::Get().storyOwnershipTrace || !sMarkerTicks.load() || !actor) return;
    const auto caller = Caller(lr);
    const auto raw = reinterpret_cast<uintptr_t>(nerve);
    const auto& mod = exl::util::GetMainModuleInfo();
    if (!caller || !mod.m_Total.InRange(raw)) return;
    const auto offset = raw - mod.m_Text.m_Start;
    const unsigned slot = actor == sWatch[0].load() ? 1 : actor == sWatch[1].load() ? 2 : 0;
    if (Allow(sPowerupNerves, Key("powerup", caller) ^ offset ^ (std::uint64_t(slot) << 56)))
        Logging.Log("[OCoop] POWERUP-PROBE caller=0x%lx nerve=0x%lx player=%u generation=%u",
                    (unsigned long)caller, (unsigned long)offset, slot, sGeneration.load());
}
static void Marker(void* self, int slot) {
    sWatch[slot].store(self, std::memory_order_relaxed);
    if (slot == 0 && sMarkerTicks.load()) --sMarkerTicks;
    const int port = players::ControllerPort(slot);
    if (port < 0 || !OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected)(port) ||
        !OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadTriggerUp)(port)) return;
    const float* pos = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans)(self);
    while (sTraceLock.test_and_set(std::memory_order_acquire)) {}
    sMarkedQueries.Reset();
    sPowerupNerves.Reset();
    sTraceLock.clear(std::memory_order_release);
    sMarkerTicks.store(ocoop::config::Get().storyOwnershipTrace ? 300 : 120);
    if (pos) Logging.Log("[OCoop] WARDROBE marker=P%d port=%d generation=%u pos=(%.0f,%.0f,%.0f)",
                         slot+1, port, sGeneration.load(), pos[0], pos[1], pos[2]);
}
#endif
[[maybe_unused]] static void Layout(const char* archive, uintptr_t lr) {
    if (!sEnabled.load(std::memory_order_relaxed) || !archive) return;
    ocoop::wardrobe::Name name;
    if (!name.Assign(archive)) return;
    const auto caller = Caller(lr);
    if (!Allow(sLayouts, Key(name.text, caller))) return;
    Logging.Log("[OCoop] WARDROBE layout=%s caller=0x%lx generation=%u",
                name.text, (unsigned long)caller, sGeneration.load(std::memory_order_relaxed));
}
static void Input(const char* type, uintptr_t lr) {
    if (!sEnabled.load(std::memory_order_relaxed)) return;
    const auto caller = Caller(lr);
    const auto key = Key(type, caller);
    const bool decide = std::strcmp(type, "decide") == 0;
    if (!(decide ? Allow(sDecides, key) : Allow(sSticks, key))) return;
    Logging.Log("[OCoop] WARDROBE input=%s caller=0x%lx generation=%u",
                type, (unsigned long)caller, sGeneration.load(std::memory_order_relaxed));
}
#if OCOOP_GAME == 130
// Same PlayerInfo -> PlayerInput chain as PATCH-0025. The camera-stick
// getter's known input-disabled byte (+0x98) is a read-only candidate for
// explaining a live actor that does not move. Never write it from diagnostics.
static int InputDisabled(void* actor) {
    const auto address = (uintptr_t)actor;
    if (!IsPtr8(address)) return -1;
    const auto vt = *reinterpret_cast<const uintptr_t*>(address);
    if (!IsPtr8(vt)) return -1;
    const auto getter = *reinterpret_cast<void* (*const*)(uintptr_t)>(vt + 0x1a8);
    if (!exl::util::GetMainModuleInfo().m_Text.InRange((uintptr_t)getter)) return -1;
    const auto info = (uintptr_t)getter(address);
    if (!IsPtr8(info)) return -1;
    const auto input = *reinterpret_cast<const uintptr_t*>(info + PatchOffsets::PlayerInfoInput);
    if (!IsPtr8(input)) return -1;
    const unsigned value = *reinterpret_cast<const unsigned char*>(input + 0x98);
    return value <= 1 ? (int)value : -1;
}
#endif
static void Control(void* self, int slot, void* partner, int partnerSlot) {
    if (!sEnabled.load(std::memory_order_relaxed) || slot < 0 || slot > 1 ||
        partnerSlot != 1 - slot) return;
    static unsigned generation = 0, counts[2]{}, samples = 0;
    static unsigned lastDemo = 4;
    if (generation != players::sQuery.generation) {
        generation = players::sQuery.generation;
        counts[0] = counts[1] = samples = 0;
        lastDemo = 4;
    }
#if OCOOP_GAME == 130
    Marker(self, slot);
#endif
    ++counts[slot];
    auto demo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
    const unsigned bits = (demo(slot == 0 ? self : partner) ? 1u : 0u) |
                          (demo(slot == 1 ? self : partner) ? 2u : 0u);
    // P2 can provide the heartbeat even if the P1 control path is absent.
    // Log transitions and the first 12 seconds of each stage's control ticks.
    if (bits != lastDemo || (slot == 1 && counts[1] % 60 == 0 && samples < 12)) {
        if (bits == lastDemo) ++samples;
        lastDemo = bits;
        Logging.Log("[OCoop] WARDROBE control generation=%u p1ticks=%u p2ticks=%u demo1=%u demo2=%u port1=%d port2=%d",
                    generation, counts[0], counts[1], bits & 1u, (bits >> 1) & 1u,
                    players::ControllerPort(0), players::ControllerPort(1));
#if OCOOP_GAME == 130
        void* p1 = slot == 0 ? self : partner;
        void* p2 = slot == 1 ? self : partner;
        Logging.Log("[OCoop] WARDROBE input-state generation=%u disabled1=%d disabled2=%d",
                    generation, InputDisabled(p1), InputDisabled(p2));
#endif
    }
}
} // namespace wardrobe_trace

#if PATCH_0046_ENABLED
namespace cliffcamera {
/* PlayerActorHakoniwa::getPlayerCollision proves actor+0x170 is the concrete
 * PlayerColliderHakoniwa*. Ghidra run 20260722-162927 proves +0x40 is the
 * collision-authored isAboveGround result. Require a valid live chain and
 * explicit no-ground result; ambiguity must not remove a player from camera. */
static bool HasNoReachableGround(const void* actor) {
    const uintptr_t actorAddr = (uintptr_t)actor;
    if (!IsPtr8(actorAddr))
        return false;
    const uintptr_t collider = *(const uintptr_t*)(actorAddr + 0x170);
    if (!IsPtr8(collider))
        return false;
    return !*(const bool*)(collider + 0x40);
}
}  // namespace cliffcamera
#endif

#if PATCH_0043_ENABLED || PATCH_0044_ENABLED
namespace bubblesafety {
struct DestinationState {
    bool valid;
    bool dead;
    bool abyss;
    bool keeperValid;
    bool captured;
    bool colliderValid;
    bool grounded;
    bool inWater;

    bool IsSafe() const {
        return ocoop::recovery::CanAnchor({
            valid, dead, abyss, false, keeperValid, colliderValid,
            grounded, inWater, ocoop::config::Get().bubbleWaterCountsAsGround
        });
    }
};

/* The hidden player actor can retain stale collision state during capture, so
 * captured destinations use the controlled LiveActor at PlayerHackKeeper+0x68.
 * The 20260722 capture-ground runtime comparison proves the guarded generic
 * collider predicate distinguishes a landed frog from an airborne rocket.
 * Uncaptured players retain their player-specific collision authority below. */
static DestinationState Evaluate(const void* partner) {
    DestinationState out = {};
    const uintptr_t player = (uintptr_t)partner;
    if (!IsPtr8(player))
        return out;

    out.valid = true;
    auto isDeadStatus = OcoopFn<bool (*)(const void*)>(
        PatchOffsets::PlayerFunctionIsPlayerDeadStatus);
    auto isNerve = OcoopFn<bool (*)(const void*, const void*)>(
        PatchOffsets::AlIsNerve);
    const void* nrvAbyss = (const void*)exl::util::modules::GetTargetOffset(
        PatchOffsets::NrvPlayerActorHakoniwaAbyss);
    out.dead = isDeadStatus(partner);
    out.abyss = isNerve(partner, nrvAbyss);
    if (out.dead || out.abyss)
        return out;

    const auto capture = players::CaptureOf(partner);
    out.keeperValid = capture.keeper != 0;
    if (!out.keeperValid)
        return out;
    out.captured = capture.sensor != 0;
    if (out.captured) {
        const uintptr_t controlledActor = (uintptr_t)capture.controlled;
        if (!IsPtr8(controlledActor))
            return out;

        auto isExistActorCollider = OcoopFn<bool (*)(const void*)>(
            PatchOffsets::AlIsExistActorCollider);
        out.colliderValid =
            isExistActorCollider((const void*)controlledActor);
        if (!out.colliderValid)
            return out;

        auto isOnGround = OcoopFn<bool (*)(const void*, unsigned)>(
            PatchOffsets::AlIsOnGround);
        out.grounded = isOnGround((const void*)controlledActor, 0);
        auto isInWater = OcoopFn<bool (*)(const void*)>(
            PatchOffsets::AlIsInWater);
        out.inWater = isInWater((const void*)controlledActor);
        return out;
    }

    /* PlayerActorHakoniwa does not use LiveActor::getCollider() as its normal
     * ground authority (P2 commonly returns null there while standing). Use
     * the actor's own IUsePlayerCollision interface instead: the getter is the
     * proven +0x170 field accessor, and rs::isOnGround is Odyssey's native
     * player-specific ground/velocity predicate. */
    auto getPlayerCollision = OcoopFn<void* (*)(const void*)>(
        PatchOffsets::PlayerActorHakoniwaGetPlayerCollision);
    void* playerCollision = getPlayerCollision(partner);
    out.colliderValid = IsPtr8((uintptr_t)playerCollision);
    if (!out.colliderValid)
        return out;

    auto isOnGround = OcoopFn<bool (*)(const void*, const void*)>(
        PatchOffsets::RsIsOnGround);
    out.grounded = isOnGround(partner, playerCollision);
    return out;
}
}  // namespace bubblesafety
#endif

#if PATCH_0045_ENABLED
namespace distancebubblecamera {
/* Indices, not actor pointers, survive between callbacks. The holder is
 * resolved live by each producer; StageScene init resets any interrupted
 * episode before a new holder can reuse these slots. */
static bool sActive[2] = {false, false};
static bool sCapturePending[2] = {false, false};
static bool sSawAbyss[2] = {false, false};

static void ResetAll() {
    sActive[0] = sActive[1] = false;
    sCapturePending[0] = sCapturePending[1] = false;
    sSawAbyss[0] = sSawAbyss[1] = false;
}

static void BeginCapturePending(int playerIdx) {
    if (playerIdx < 0 || playerIdx >= 2 || sActive[playerIdx] ||
        sCapturePending[playerIdx])
        return;
    sCapturePending[playerIdx] = true;
    Logging.Log("[OCoop] PATCH-0045 capture-pending camera priority begin idx=%d",
                playerIdx);
}

static void CancelCapturePending(int playerIdx) {
    if (playerIdx < 0 || playerIdx >= 2 || !sCapturePending[playerIdx])
        return;
    sCapturePending[playerIdx] = false;
    Logging.Log("[OCoop] PATCH-0045 capture-pending camera priority cancelled idx=%d",
                playerIdx);
}

static void Arm(int playerIdx) {
    if (playerIdx < 0 || playerIdx >= 2)
        return;
    sCapturePending[playerIdx] = false;
    sActive[playerIdx] = true;
    sSawAbyss[playerIdx] = false;
    Logging.Log("[OCoop] PATCH-0045 forced-distance camera hold armed idx=%d",
                playerIdx);
}

/* Return true for the current callback even on the exit edge so that the
 * first non-Abyss frame is still survivor-owned. The following callback
 * resumes normal midpoint/zoom production. */
static bool Update(int playerIdx, bool isAbyss) {
    if (playerIdx < 0 || playerIdx >= 2)
        return false;
    if (sCapturePending[playerIdx])
        return true;
    if (!sActive[playerIdx])
        return false;
    if (isAbyss) {
        sSawAbyss[playerIdx] = true;
    } else if (sSawAbyss[playerIdx]) {
        sActive[playerIdx] = false;
        sSawAbyss[playerIdx] = false;
        Logging.Log("[OCoop] PATCH-0045 forced-distance camera hold released after Abyss exit idx=%d",
                    playerIdx);
    }
    return true;
}
}  // namespace distancebubblecamera
#endif

#if PATCH_0014_ENABLED
/* Scene-owned, fixed-corner P2 CounterLife. This is intentionally event-driven:
 * PATCH-0009 calls NotifyHealth only when the private sidecar changes; there is
 * no per-frame health poll or player-follow position calculation. */
namespace p2hud {
constexpr size_t kCounterLifeSize = 0x140;  // CounterLifeCtrl ctor allocation, Ghidra 20260711-200209

struct Vec2 { float x, y; };
static void* sCounter = nullptr;
static void* sOwner = nullptr;
static int sPendingHealth = PATCH_0009_P2_HEALTH_MAX;
static int sPendingNormalMax = PATCH_0009_P2_HEALTH_MAX;
static int sPendingMaxHealth = PATCH_0009_P2_HEALTH_MAX;
static float sGaugeMax = 0.0f;

/* Blue bonus tier (CounterLifeUp). P1's native CounterLifeCtrl builds a SECOND
 * CounterLife from the same LayoutInitInfo with resName "CounterLifeUp" (a
 * distinct archive that renders the blue hearts above the green three) and shows
 * it only when hp exceeds the normal max of 3. We mirror that exactly so P2's
 * six-heart HUD matches P1. Zero extra hooks: this rides inside the existing
 * PATCH-0014 ctor/end lifecycle. The green tier below now uses the NORMAL max (3)
 * as its gauge denominator so it saturates full at hp>=3 and the surplus shows on
 * the blue overlay — the stock CounterLifeCtrl behaviour. (Ghidra + decomp
 * OdysseyDecomp\src\Layout\CounterLifeCtrl.cpp: setCount / calcLifeUpCount /
 * isActiveCounterLifeUp; CounterLife.cpp: the "CounterLifeUp" resName branch.) */
static void* sCounterUp = nullptr;
static float sGaugeMaxUp = 0.0f;
static bool sUpVisible = false;
 
static bool sHiddenBySceneEnd = false;

static void* AsIUseLayout(void* counter) {
    /* LayoutActor's IUseLayout subobject. CounterLifeCtrl C1 passes
     * counter+0x08 to getPaneLocalTrans (Ghidra 20260712-205638). */
    return IsPtr8((uintptr_t)counter) ? (void*)((uintptr_t)counter + 0x08) : nullptr;
}

static void* AsIUseLayoutAction(void* counter) {
    /* Separate multiple-inheritance base: CounterLife::setEmpty passes
     * counter+0x10 to getActionFrameMax (Ghidra 20260712-205638). Using +0x08
     * here calls through IUseLayout's vtable and produced the v3 null crash. */
    return IsPtr8((uintptr_t)counter) ? (void*)((uintptr_t)counter + 0x10) : nullptr;
}

static const char16_t* HealthText(int hp) {
    static constexpr char16_t k0[] = u"0";
    static constexpr char16_t k1[] = u"1";
    static constexpr char16_t k2[] = u"2";
    static constexpr char16_t k3[] = u"3";
    static constexpr char16_t k4[] = u"4";
    static constexpr char16_t k5[] = u"5";
    static constexpr char16_t k6[] = u"6";
    switch (hp) {
    case 0: return k0;
    case 1: return k1;
    case 2: return k2;
    case 3: return k3;
    case 4: return k4;
    case 5: return k5;
    case 6: return k6;
    case 7: return u"7";
    case 8: return u"8";
    default: return u"9";
    }
}

/* Blue bonus overlay: the hearts ABOVE the normal three, on their own gauge of
 * max 3. Appears only while hp>3 and is killed back to hidden at hp<=3, matching
 * P1's isActiveCounterLifeUp gate. sUpVisible tracks the appear/kill edge so we
 * do not re-appear or re-kill every health tick. Fully self-contained: if the up
 * counter failed to construct (null), this is a no-op and the green tier still
 * works exactly as the verified PATCH-0014 did. */
static void ApplyBonus(int hp) {
    if (!IsPtr8((uintptr_t)sCounterUp) || sGaugeMaxUp <= 0.0f)
        return;
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeAppear);
    auto start = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeStart);
    auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeKill);
    auto setCount = OcoopFn<void (*)(void*, float)>(PatchOffsets::CounterLifeSetCount);
    auto setPaneString = OcoopFn<void (*)(void*, const char*, const char16_t*)>(
        PatchOffsets::LayoutSetPaneString);
    if (hp > sPendingNormalMax) {
        int bonus = hp - sPendingNormalMax;
        if (bonus > 3) bonus = 3;
        /* v8: while the scene-layout end has the HUD demo-hidden, keep feeding
         * gauge/text (native-sanctioned on killed layouts — the stock ctrl ctor
         * does the same) but do not appear the blue tier mid-demo; the restore
         * path clears the flag and re-runs ApplyHealth. */
        if (!sUpVisible && !sHiddenBySceneEnd) {
            appear(sCounterUp);
            start(sCounterUp);
            sUpVisible = true;
        }
        const float frame = sGaugeMaxUp - sGaugeMaxUp * (float)bonus / 3.0f;
        setCount(sCounterUp, frame);
        /* The up overlay renders ON TOP of the green counter, so its TxtLife is
         * the numeral the player sees. Native CounterLifeCtrl::setCount writes
         * the TOTAL count to every counter's TxtLife (Matching source line 88);
         * writing the bonus here showed "3" at six hearts (user screenshot
         * 2026-07-14). */
        setPaneString(AsIUseLayout(sCounterUp), "TxtLife", HealthText(hp));
    } else if (sUpVisible) {
        kill(sCounterUp);
        sUpVisible = false;
    }
}

static void ApplyHealth(int hp) {
    if (!IsPtr8((uintptr_t)sCounter) || sGaugeMax <= 0.0f)
        return;
    if (hp < 0) hp = 0;
    if (sPendingMaxHealth < PATCH_0009_P2_HEALTH_MAX)
        sPendingMaxHealth = PATCH_0009_P2_HEALTH_MAX;
    if (sPendingMaxHealth > 9)
        sPendingMaxHealth = 9;
    if (hp > sPendingMaxHealth) hp = sPendingMaxHealth;
    /* Green normal tier: the first three hearts. Denominator is the NORMAL max
     * (3), so the gauge saturates full at hp>=3 (frame clamps at 0) and any
     * surplus is shown by the blue overlay — not squeezed into the green bar.
     * For the verified hp<=3 case this is identical to the old hp/max formula. */
    int greenHp = hp;
    if (greenHp > sPendingNormalMax) greenHp = sPendingNormalMax;
    const float frame = sGaugeMax - sGaugeMax * (float)greenHp / (float)sPendingNormalMax;
    auto setCount = OcoopFn<void (*)(void*, float)>(PatchOffsets::CounterLifeSetCount);
    auto setPaneString = OcoopFn<void (*)(void*, const char*, const char16_t*)>(
        PatchOffsets::LayoutSetPaneString);
    setCount(sCounter, frame);
    setPaneString(AsIUseLayout(sCounter), "TxtLife", HealthText(hp));
    ApplyBonus(hp);
}

static void NotifyHealth(int hp, int maxHealth, int normalMax) {
    sPendingNormalMax = normalMax;
    sPendingHealth = hp;
    sPendingMaxHealth = maxHealth;
    ApplyHealth(hp);
}

 
#if PATCH_0014_CAPTURE_RESTORE_ENABLED
static void RestoreAfterCapture(unsigned ticks) {
    if (!IsPtr8((uintptr_t)sCounter))
        return;
    auto isActive = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsActiveLayout);
    const bool activeBefore = isActive(sCounter);
    if (activeBefore) {
        Logging.Log("[OCoop] PATCH-0014 capture check activeBefore=1 applied=0 hp=%d ticks=%u",
                    sPendingHealth, ticks);
        return;
    }
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeAppear);
    auto start = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeStart);
    appear(sCounter);
    start(sCounter);
    sUpVisible = false;
    ApplyHealth(sPendingHealth);
    Logging.Log("[OCoop] PATCH-0014 capture check activeBefore=0 applied=1 hp=%d ticks=%u",
                sPendingHealth, ticks);
}
#endif

static void DetachForSceneReset() {
    /* A full-miss reload can bypass StageSceneLayout::end. The old layout and
     * CounterLife then belong to the retiring scene even though their numeric
     * addresses still pass IsPtr8. Drop the handles at the proven new-scene
     * boundary before ResetP2Health publishes the next scene's pending value. */
    if (sCounter != nullptr || sOwner != nullptr) {
        Logging.Log("[OCoop] PATCH-0014 HUD detached for scene reset counter=%p up=%p owner=%p",
                    sCounter, sCounterUp, sOwner);
    }
    sCounter = nullptr;
    sCounterUp = nullptr;
    sOwner = nullptr;
    sGaugeMax = 0.0f;
    sGaugeMaxUp = 0.0f;
    sUpVisible = false;
    sHiddenBySceneEnd = false;
}

static void Create(void* owner, const void* layoutInitInfo) {
    if (!IsPtr8((uintptr_t)owner) || !IsPtr8((uintptr_t)layoutInitInfo))
        return;
    /* Scene end clears the old pointer. Never touch a previous-scene HUD here. */
    sCounter = ::operator new(kCounterLifeSize);
    if (!sCounter)
        return;
    auto ctor = OcoopFn<void (*)(void*, const char*, const char*, const void*)>(
        PatchOffsets::CounterLifeCtor);
    auto getFrameMax = OcoopFn<float (*)(const void*, const char*, const char*)>(
        PatchOffsets::LayoutGetActionFrameMax);
    auto setPaneTrans = OcoopFn<void (*)(void*, const char*, const Vec2&)>(
        PatchOffsets::LayoutSetPaneLocalTrans2);
    ctor(sCounter, "[OCoop]P2Life", "CounterLife", layoutInitInfo);
    sOwner = owner;
    sGaugeMax = getFrameMax(AsIUseLayoutAction(sCounter), "Gauge", "Gauge");
    /* Last runtime-confirmed visible placement. Editable HUD offsets are
     * retired until a stable two-axis layout lever is proven. */
    const Vec2 fixedCorner = {460.0f, 0.0f};
    setPaneTrans(AsIUseLayout(sCounter), "All", fixedCorner);

    /* Blue bonus overlay, built from the SAME LayoutInitInfo with the
     * "CounterLifeUp" archive (P1's CounterLifeCtrl constructs its three counters
     * from one info the same way). Same fixed corner as the green tier — the blue
     * hearts sit above the green inside the archive's own pane layout, exactly as
     * P1 overlays them. Start hidden; ApplyBonus reveals it only when hp>3. */
    sCounterUp = ::operator new(kCounterLifeSize);
    sGaugeMaxUp = 0.0f;
    sUpVisible = false;
    sHiddenBySceneEnd = false;
    if (IsPtr8((uintptr_t)sCounterUp)) {
        ctor(sCounterUp, "[OCoop]P2LifeUp", "CounterLifeUp", layoutInitInfo);
        sGaugeMaxUp = getFrameMax(AsIUseLayoutAction(sCounterUp), "Gauge", "Gauge");
        setPaneTrans(AsIUseLayout(sCounterUp), "All", fixedCorner);
        auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeKill);
        kill(sCounterUp);  // hidden until a bonus tier exists
    }

    Logging.Log("[OCoop] PATCH-0014 HUD created counter=%p up=%p owner=%p gaugeMax=%.1f/%.1f fixedPane=(%.0f,%.0f)",
                sCounter, sCounterUp, owner, (double)sGaugeMax, (double)sGaugeMaxUp,
                (double)fixedCorner.x, (double)fixedCorner.y);
    ApplyHealth(sPendingHealth);
    Logging.Log("[OCoop] PATCH-0014 HUD initialized health=%d", sPendingHealth);
}

static void Appear(void* owner) {
    if (owner != sOwner || !IsPtr8((uintptr_t)sCounter))
        return;
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeAppear);
    auto start = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeStart);
    appear(sCounter);
    start(sCounter);
    ApplyHealth(sPendingHealth);
}

/* v6 capture-hide fix. Ghidra run 20260713-155149: scene demos (the capture
 * cinematic among them) hide the gameplay HUD via StageSceneLayout::endWithoutCoin
 * (15 demo-director callers), and the game restores its stock layouts in
 * StageSceneLayout::start 0x20ca20 (CounterLifeCtrl::appear, MapMini, coin
 * counter, ...). P1's counter therefore returns after every capture demo while
 * our unmanaged counter stayed hidden — nothing re-appeared it. Restore ours at
 * the exact same boundary. The isActive gate keeps the normal scene start (and
 * any start() where nothing hid us) a no-op, and doubles as the discriminator:
 * if the user still sees no HUD while this logs active=1, the hide is not
 * actor-level and the next lever must be found. */
static void OnLayoutStart(void* owner) {
    if (owner != sOwner || !IsPtr8((uintptr_t)sCounter))
        return;
    auto isActive = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsActiveLayout);
    bool active = isActive(sCounter);
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_017.inc"
#endif
    if (active)
        return;
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeAppear);
    auto start = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeStart);
    appear(sCounter);
    start(sCounter);
    /* The demo hid the blue tier too (if shown). Reset the edge flag so
     * ApplyBonus re-appears it when hp is still above the normal max. */
    sUpVisible = false;
    sHiddenBySceneEnd = false;
    ApplyHealth(sPendingHealth);
    Logging.Log("[OCoop] PATCH-0014 HUD reappear after demo hide hp=%d", sPendingHealth);
}

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_018.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_019.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_020.inc"
#endif

 
static void End(void* owner) {
    if (owner != sOwner)
        return;
    auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeKill);
    if (IsPtr8((uintptr_t)sCounter))
        kill(sCounter);
    if (IsPtr8((uintptr_t)sCounterUp))
        kill(sCounterUp);
    sUpVisible = false;
    sHiddenBySceneEnd = true;
    Logging.Log("[OCoop] PATCH-0014 v8 HUD hidden by scene-layout end (kept for demo restore) hp=%d",
                sPendingHealth);
}

 
static void TickDemoRestore(void* anyPlayer) {
    if (!sHiddenBySceneEnd || !IsPtr8((uintptr_t)sCounter) || !IsPtr8((uintptr_t)anyPlayer))
        return;
    auto isActiveDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
    if (isActiveDemo(anyPlayer))
        return;
    auto isActive = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsActiveLayout);
    if (isActive(sCounter)) {
        /* Something else already re-appeared it (scene-start restore). */
        sHiddenBySceneEnd = false;
        return;
    }
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeAppear);
    auto start = OcoopFn<void (*)(void*)>(PatchOffsets::CounterLifeStart);
    appear(sCounter);
    start(sCounter);
    sUpVisible = false;  /* ApplyHealth re-appears the blue tier if hp>3 */
    sHiddenBySceneEnd = false;
    ApplyHealth(sPendingHealth);
    Logging.Log("[OCoop] PATCH-0014 v8 HUD restore after demo hp=%d", sPendingHealth);
}
}

#if PATCH_0019_ENABLED
/* Scoreboard-only coin race. The two counters are real Odyssey
 * CounterCollectCoin layouts, but +0x14c mIsUpdateCount is cleared so neither
 * reads or mirrors the native shared economy. Only Credit() mutates the
 * display-side sidecars. */
namespace coinrace {
constexpr size_t kLayoutActorSize = 0x130;
constexpr int kMaxDisplayScore = 999;
constexpr uintptr_t kNativeCoinOffset = 0x18;
constexpr uintptr_t kNativeShineOffset = 0x28;
constexpr uintptr_t kNativePurpleOffset = 0x30;

struct Vec2 { float x, y; };
static int sScores[2] = {0, 0};
static int sMoonScores[2] = {0, 0};
static int sWinner = -1;
static int sMoonWinner = -1;
static void* sHud = nullptr;
static void* sOwner = nullptr;
static bool sHiddenBySceneEnd = false;
static int sCountUpPlayer = -1;
static unsigned sCountUpDepth = 0;
static unsigned sCountUpGeneration = 0;
static unsigned sSharedPollDivider = 0;
static int sLastSharedCoin = -1;
static int sLastPurple = -1;
static int sLastPurpleMax = -1;
static int sLastSharedMoon = -1;
#if PATCH_0022_ENABLED
constexpr int kRepeatMoonCoinReward = 5;
constexpr unsigned kRepeatMoonRewardTimeoutTicks = 360;
static int sRepeatMoonPlayer = -1;
static unsigned sRepeatMoonGeneration = 0;
static int sRepeatMoonCoinsRemaining = 0;
static unsigned sRepeatMoonRewardTicks = 0;
#endif

static char16_t sCoinText[2][8] = {};
static char16_t sMoonMultiplierText[2][12] = {};
static char16_t sSharedCoinText[12] = {};
static char16_t sPurpleText[12] = {};
static char16_t sSharedMoonText[8] = {};

#if PATCH_0020_ENABLED
static bool sCompetitionPersistReady = false;
static void LoadCompetitionScoresForActiveWorld();
static bool SaveCompetitionScoresForActiveWorld();
#if PATCH_0022_ENABLED
static void MarkCompetitionPersistenceDirty();
static bool FlushCompetitionPersistence(const char* reason);
static void TickCompetitionPersistence();
static void TickRepeatMoonReward();
#endif
#endif

static void* AsIUseLayout(void* counter) {
    return IsPtr8((uintptr_t)counter)
        ? (void*)((uintptr_t)counter + 0x08) : nullptr;
}

static int ClampDisplay(int value, int maxValue) {
    if (value < 0)
        return 0;
    return value > maxValue ? maxValue : value;
}

/* Native counters render values without zero padding; text panes are
 * left-aligned (Txt1Pane LineAlign::Left), so shorter strings only free
 * trailing space and cannot overlap a neighbour. Returns the length. */
static int FormatUnpadded(char16_t* out, int value, int maxValue) {
    value = ClampDisplay(value, maxValue);
    char16_t reversed[8];
    int len = 0;
    do {
        reversed[len++] = (char16_t)(u'0' + value % 10);
        value /= 10;
    } while (value > 0);
    for (int i = 0; i < len; ++i)
        out[i] = reversed[len - 1 - i];
    out[len] = 0;
    return len;
}

static void FormatSharedCoin(int value) {
    value = ClampDisplay(value, 999999);
    if (value < 1000) {
        FormatUnpadded(sSharedCoinText, value, 999);
        return;
    }
    const int len = FormatUnpadded(sSharedCoinText, value / 1000, 999);
    sSharedCoinText[len] = u',';
    char16_t* tail = sSharedCoinText + len + 1;
    const int rem = value % 1000;
    tail[0] = (char16_t)(u'0' + (rem / 100) % 10);
    tail[1] = (char16_t)(u'0' + (rem / 10) % 10);
    tail[2] = (char16_t)(u'0' + rem % 10);
    tail[3] = 0;
}

static void FormatPurple(int current, int maximum) {
    const int len = FormatUnpadded(sPurpleText, current, 999);
    sPurpleText[len] = u'/';
    FormatUnpadded(sPurpleText + len + 1, maximum, 999);
}

static void FormatMultiplier(int idx, int value) {
    char16_t* out = sMoonMultiplierText[idx];
    out[0] = u'x';
    out[1] = u' ';
    value = ClampDisplay(value, 999);
    int cursor = 2;
    if (value >= 100)
        out[cursor++] = (char16_t)(u'0' + (value / 100) % 10);
    if (value >= 10)
        out[cursor++] = (char16_t)(u'0' + (value / 10) % 10);
    out[cursor++] = (char16_t)(u'0' + value % 10);
    out[cursor] = 0;
}

static void SetText(const char* pane, const char16_t* text) {
    if (!IsPtr8((uintptr_t)sHud))
        return;
    auto setPaneString = OcoopFn<void (*)(void*, const char*, const char16_t*)>(
        PatchOffsets::LayoutSetPaneString);
    setPaneString(AsIUseLayout(sHud), pane, text);
}

static void SetTextShadowed(const char* pane, const char* shadowPane,
                            const char16_t* text) {
    SetText(shadowPane, text);
    SetText(pane, text);
}

static void SetVisible(const char* pane, bool visible) {
    if (!IsPtr8((uintptr_t)sHud))
        return;
    auto setVisible = OcoopFn<void (*)(void*, const char*)>(
        visible ? PatchOffsets::LayoutShowPane : PatchOffsets::LayoutHidePane);
    setVisible(AsIUseLayout(sHud), pane);
}

static void SetVisibleShadowed(const char* pane, const char* shadowPane,
                               bool visible) {
    SetVisible(shadowPane, visible);
    SetVisible(pane, visible);
}

static void ApplyStaticText() {
    SetText("IconGoldCoin", u"@");
    SetText("IconPurpleCoin", u"@");
    SetText("IconP1Coin", u"@");
    SetText("IconP2Coin", u"@");
    SetText("IconMoonTotal", u"p");
    static constexpr const char* kMoonPanes[2][5] = {
        {"MoonP1_1", "MoonP1_2", "MoonP1_3", "MoonP1_4", "MoonP1_5"},
        {"MoonP2_1", "MoonP2_2", "MoonP2_3", "MoonP2_4", "MoonP2_5"}
    };
    for (int player = 0; player < 2; ++player)
        for (int slot = 0; slot < 5; ++slot)
            SetText(kMoonPanes[player][slot], u"p");
}

static void ApplyPlayerScores() {
    /* User-removed 2026-07-16: no winner marker on the labels. sWinner /
     * sMoonWinner stay tracked (WINNER log lines + journal fields unchanged). */
    SetTextShadowed("LblPlayer1", "LblPlayer1Sh", u"P1:");
    SetTextShadowed("LblPlayer2", "LblPlayer2Sh", u"P2:");
    for (int idx = 0; idx < 2; ++idx)
        FormatUnpadded(sCoinText[idx], sScores[idx], 999);
    SetTextShadowed("CoinP1", "CoinP1Sh", sCoinText[0]);
    SetTextShadowed("CoinP2", "CoinP2Sh", sCoinText[1]);

    static constexpr const char* kMoonPanes[2][5] = {
        {"MoonP1_1", "MoonP1_2", "MoonP1_3", "MoonP1_4", "MoonP1_5"},
        {"MoonP2_1", "MoonP2_2", "MoonP2_3", "MoonP2_4", "MoonP2_5"}
    };
    static constexpr const char* kCountPanes[2] = {"MoonP1Count", "MoonP2Count"};
    for (int player = 0; player < 2; ++player) {
        const int count = sMoonScores[player];
        const bool collapsed = count >= 6;
        const int visibleIcons = collapsed ? 1 : count;
        for (int slot = 0; slot < 5; ++slot)
            SetVisible(kMoonPanes[player][slot], slot < visibleIcons);
        if (collapsed) {
            FormatMultiplier(player, count);
            static constexpr const char* kCountShadowPanes[2] = {
                "MoonP1CountSh", "MoonP2CountSh"
            };
            SetTextShadowed(kCountPanes[player], kCountShadowPanes[player],
                            sMoonMultiplierText[player]);
            SetVisibleShadowed(kCountPanes[player], kCountShadowPanes[player], true);
        } else {
            static constexpr const char* kCountShadowPanes[2] = {
                "MoonP1CountSh", "MoonP2CountSh"
            };
            SetVisibleShadowed(kCountPanes[player], kCountShadowPanes[player], false);
        }
    }
}

static void* ResolveGameDataHolder() {
    if (!IsPtr8((uintptr_t)sHud))
        return nullptr;
    void* holder = nullptr;
    auto ctor = OcoopFn<void (*)(void**, const void*)>(
        PatchOffsets::GameDataHolderAccessorCtor);
    ctor(&holder, (const void*)((uintptr_t)sHud + 0x38));
    return IsPtr8((uintptr_t)holder) ? holder : nullptr;
}

static void ApplySharedTotals(bool force) {
    void* holder = ResolveGameDataHolder();
    if (!holder)
        return;
    auto getCoin = OcoopFn<int (*)(void*)>(PatchOffsets::GameDataGetCoinNum);
    auto getPurple =
        OcoopFn<int (*)(void*)>(PatchOffsets::GameDataGetCoinCollectNum);
    auto getPurpleMax =
        OcoopFn<int (*)(void*)>(PatchOffsets::GameDataGetCoinCollectNumMax);
#if PATCH_0026_ENABLED
    auto getMoon =
        OcoopFn<int (*)(void*, int)>(PatchOffsets::GameDataGetGotShineNum);
#else
    auto getMoon =
        OcoopFn<int (*)(void*, int)>(PatchOffsets::GameDataGetTotalShineNum);
#endif
    const int coin = getCoin(holder);
    const int purple = getPurple(holder);
    const int purpleMax = getPurpleMax(holder);
    const int moon = getMoon(holder, -1);
#if PATCH_0026_ENABLED
    auto getWorld =
        OcoopFn<int (*)(void*)>(PatchOffsets::GameDataGetCurrentWorldId);
    const int world = getWorld(holder);
    static int lastLoggedWorld = -999;
    static unsigned logCount = 0;
    if (logCount < 8 && world != lastLoggedWorld) {
        ++logCount;
        lastLoggedWorld = world;
        Logging.Log("[OCoop] PATCH-0026 kingdom moon total world=%d moon=%d",
                    world, moon);
    }
#endif
    if (force || coin != sLastSharedCoin) {
        FormatSharedCoin(coin);
        SetTextShadowed("CoinTotal", "CoinTotalSh", sSharedCoinText);
        sLastSharedCoin = coin;
    }
    if (force || purple != sLastPurple || purpleMax != sLastPurpleMax) {
        FormatPurple(purple, purpleMax);
        SetTextShadowed("PurpleTotal", "PurpleTotalSh", sPurpleText);
        sLastPurple = purple;
        sLastPurpleMax = purpleMax;
    }
    if (force || moon != sLastSharedMoon) {
        FormatUnpadded(sSharedMoonText, moon, 999);
        SetTextShadowed("MoonTotal", "MoonTotalSh", sSharedMoonText);
        sLastSharedMoon = moon;
    }
}

static void ApplyAll() {
    ApplyStaticText();
    ApplyPlayerScores();
    ApplySharedTotals(true);
}

static void HideNativeCounters() {
    if (!IsPtr8((uintptr_t)sOwner))
        return;
    /* Keep the native counter actors alive. StageSceneStateGetShine drives the
     * moon-get demo through StageSceneLayout::startShineCountAnim() and waits
     * on isEndShineCountAnim(); killing mShineCounter for presentation can
     * therefore leave the demo waiting forever. Hide only each layout's root
     * pane so native nerves/actions continue to advance behind OCoop's panel. */
    auto hidePane = OcoopFn<void (*)(void*, const char*)>(
        PatchOffsets::LayoutHidePane);
    void* coin = *(void**)((uintptr_t)sOwner + kNativeCoinOffset);
    void* shine = *(void**)((uintptr_t)sOwner + kNativeShineOffset);
    void* purple = *(void**)((uintptr_t)sOwner + kNativePurpleOffset);
    if (IsPtr8((uintptr_t)coin))
        hidePane(AsIUseLayout(coin), "All");
    if (IsPtr8((uintptr_t)purple))
        hidePane(AsIUseLayout(purple), "All");
    if (IsPtr8((uintptr_t)shine))
        hidePane(AsIUseLayout(shine), "All");
}

static void DetachForSceneReset() {
    if (sHud != nullptr || sOwner != nullptr) {
        Logging.Log("[OCoop] PATCH-0019 combined HUD detached for scene reset hud=%p owner=%p",
                    sHud, sOwner);
    }
    sHud = nullptr;
    sOwner = nullptr;
    sHiddenBySceneEnd = false;
    sSharedPollDivider = 0;
    sLastSharedCoin = -1;
    sLastPurple = -1;
    sLastPurpleMax = -1;
    sLastSharedMoon = -1;
}

static void ResetRound() {
#if PATCH_0022_ENABLED
    FlushCompetitionPersistence("scene-reset");
    sRepeatMoonPlayer = -1;
    sRepeatMoonCoinsRemaining = 0;
    sRepeatMoonRewardTicks = 0;
#endif
    DetachForSceneReset();
#if PATCH_0020_ENABLED
    sCompetitionPersistReady = false;
#endif
    sScores[0] = 0;
    sScores[1] = 0;
    sMoonScores[0] = 0;
    sMoonScores[1] = 0;
    sWinner = -1;
    sMoonWinner = -1;
    Logging.Log("[OCoop] PATCH-0019 scene state cleared pending persistent load coin-target=%d moon-target=%d enabled=%d/%d",
                ocoop::config::Get().coinRaceTarget,
                ocoop::config::Get().moonRaceTarget,
                ocoop::config::Get().coinRaceEnabled ? 1 : 0,
                ocoop::config::Get().moonRaceEnabled ? 1 : 0);
}

static void Create(void* owner, const void* layoutInitInfo) {
    const auto& settings = ocoop::config::Get();
    if ((!settings.coinRaceEnabled && !settings.moonRaceEnabled) ||
        !IsPtr8((uintptr_t)owner) || !IsPtr8((uintptr_t)layoutInitInfo))
        return;

    sOwner = owner;
    sHud = ::operator new(kLayoutActorSize);
    if (!IsPtr8((uintptr_t)sHud))
        return;
    auto ctor = OcoopFn<void (*)(void*, const char*)>(PatchOffsets::LayoutActorCtor);
    auto init = OcoopFn<void (*)(void*, const void*, const char*, const char*)>(
        PatchOffsets::LayoutActorInit);
    auto setPaneTrans = OcoopFn<void (*)(void*, const char*, const Vec2&)>(
        PatchOffsets::LayoutSetPaneLocalTrans2);
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::LayoutActorAppear);
    ctor(sHud, "[OCoop] Competition Scoreboard");
    init(sHud, layoutInitInfo, "OCoopScoreBoard", nullptr);
    const Vec2 pos = {settings.competitionHudX, settings.competitionHudY};
    setPaneTrans(AsIUseLayout(sHud), "All", pos);
#if PATCH_0020_ENABLED
    LoadCompetitionScoresForActiveWorld();
#endif
    ApplyAll();
    appear(sHud);
    HideNativeCounters();
    Logging.Log("[OCoop] PATCH-0019 combined HUD created hud=%p owner=%p panel=(%.0f,%.0f) native-panes-hidden actors-live",
                sHud, owner, (double)settings.competitionHudX,
                (double)settings.competitionHudY);
}

static void End(void* owner) {
    if (owner != sOwner)
        return;
    auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::AlLayoutActorKill);
    if (IsPtr8((uintptr_t)sHud))
        kill(sHud);
    sHiddenBySceneEnd = true;
    Logging.Log("[OCoop] PATCH-0019 combined HUD hidden by scene-layout end coin=%d:%d moon=%d:%d",
                sScores[0], sScores[1], sMoonScores[0], sMoonScores[1]);
}

static void Restore() {
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::LayoutActorAppear);
    if (IsPtr8((uintptr_t)sHud))
        appear(sHud);
    sHiddenBySceneEnd = false;
    ApplyAll();
    HideNativeCounters();
}

static void OnLayoutStart(void* owner) {
    if (owner != sOwner || !IsPtr8((uintptr_t)sHud))
        return;
    HideNativeCounters();
    auto isActive = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsActiveLayout);
    if (isActive(sHud)) {
        sHiddenBySceneEnd = false;
        return;
    }
    Restore();
    Logging.Log("[OCoop] PATCH-0019 combined HUD restored by scene-layout start");
}

static void TickDemoRestore(void* anyPlayer) {
    if (!IsPtr8((uintptr_t)sHud) || !IsPtr8((uintptr_t)anyPlayer))
        return;
#if PATCH_0022_ENABLED
    TickCompetitionPersistence();
    TickRepeatMoonReward();
#endif
    HideNativeCounters();
    if (!sHiddenBySceneEnd) {
        if (++sSharedPollDivider >= 4) {
            sSharedPollDivider = 0;
            ApplySharedTotals(false);
        }
        return;
    }
    auto isActiveDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
    if (isActiveDemo(anyPlayer))
        return;
    auto isActive = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsActiveLayout);
    if (isActive(sHud)) {
        sHiddenBySceneEnd = false;
        return;
    }
    Restore();
    Logging.Log("[OCoop] PATCH-0019 combined HUD restored after demo coin=%d:%d moon=%d:%d",
                sScores[0], sScores[1], sMoonScores[0], sMoonScores[1]);
}

static int ResolvePlayerIndex(const void* anchor, const void* sensor) {
    return players::SenderSlot(anchor, sensor);
}
static int NearestPlayerIndex(const void* coin) {
    return players::NearestContext(coin, false).Slot(players::sQuery.generation);
}

static void NoteIgnored(const char* source, const void* sender) {
    static unsigned logged = 0;
    if (logged >= 12)
        return;
    logged++;
    Logging.Log("[OCoop] PATCH-0019 coin ignored source=%s sender=%p reason=no-registered-player",
                source, sender);
}

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_021.inc"
#endif

static void Credit(int idx, int amount, const char* source) {
    if (!ocoop::config::Get().coinRaceEnabled || idx < 0 || idx > 1 || amount <= 0)
        return;
#if PATCH_0021_ENABLED
    if (!sCompetitionPersistReady)
        LoadCompetitionScoresForActiveWorld();
#endif
    int next = sScores[idx] + amount;
    if (next > kMaxDisplayScore)
        next = kMaxDisplayScore;
    sScores[idx] = next;
    if (sWinner < 0 && sScores[idx] >= ocoop::config::Get().coinRaceTarget) {
        sWinner = idx;
        Logging.Log("[OCoop] PATCH-0019 WINNER p=%d score=%d:%d target=%d",
                    idx + 1, sScores[0], sScores[1],
                    ocoop::config::Get().coinRaceTarget);
    }
    bool persistenceQueued = false;
#if PATCH_0022_ENABLED
    MarkCompetitionPersistenceDirty();
    persistenceQueued = sCompetitionPersistReady;
#elif PATCH_0021_ENABLED
    persistenceQueued = SaveCompetitionScoresForActiveWorld();
#endif
    ApplyAll();
    Logging.Log("[OCoop] PATCH-0019 coin source=%s idx=%d add=%d score=%d:%d target=%d winner=%d persistence-queued=%d",
                source, idx, amount, sScores[0], sScores[1],
                ocoop::config::Get().coinRaceTarget, sWinner,
                persistenceQueued ? 1 : 0);
}

#if PATCH_0020_ENABLED
/* OCoop owns this sidecar; Odyssey's GameData pools and GameData.bin are never
 * modified. Two fixed-size journal slots make an interrupted write fall back
 * to the last checksummed generation. The native save-data ID partitions SMO
 * save slots, and currentWorldId partitions kingdoms inside each save.
 * PATCH-0021 uses new version-2 files and imports PATCH-0020's version-1 moon
 * files without modifying them. */
constexpr uint32_t kLegacyMoonPersistMagic = 0x504d434f;  // "OCMP"
constexpr uint16_t kLegacyMoonPersistVersion = 1;
constexpr uint32_t kCompetitionPersistMagic = 0x5043434f;  // "OCCP"
constexpr uint16_t kCompetitionPersistVersion = 2;
constexpr int kCompetitionPersistSaveCount = 8;
constexpr int kCompetitionPersistWorldCount = 32;
constexpr const char* kLegacyMoonPersistPathA = "save:/OCoopMoonScoresA.bin";
constexpr const char* kLegacyMoonPersistPathB = "save:/OCoopMoonScoresB.bin";
constexpr const char* kCompetitionPersistPathA = "save:/OCoopCompetitionA.bin";
constexpr const char* kCompetitionPersistPathB = "save:/OCoopCompetitionB.bin";

struct LegacyMoonWorldScore {
    int32_t score[2];
    int32_t winner;
};

struct LegacyMoonSaveScore {
    int64_t saveId;
    LegacyMoonWorldScore world[kCompetitionPersistWorldCount];
};

struct LegacyMoonPersistState {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t generation;
    uint32_t checksum;
    LegacyMoonSaveScore save[kCompetitionPersistSaveCount];
};

struct CompetitionWorldScore {
    int32_t coinScore[2];
    int32_t coinWinner;
    int32_t moonScore[2];
    int32_t moonWinner;
};

struct CompetitionSaveScore {
    int64_t saveId;
    CompetitionWorldScore world[kCompetitionPersistWorldCount];
};

struct CompetitionPersistState {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t generation;
    uint32_t checksum;
    CompetitionSaveScore save[kCompetitionPersistSaveCount];
};

static CompetitionPersistState sCompetitionPersist = {};
static int sCompetitionPersistSaveIndex = -1;
static int sCompetitionPersistWorldIndex = -1;
static int64_t sCompetitionPersistSaveId = 0;
#if PATCH_0023_ENABLED
static bool sCompetitionNativeSaveBusy = false;
static unsigned sCompetitionNativeSaveDeferrals = 0;
#endif
#if PATCH_0022_ENABLED
constexpr unsigned kCompetitionPersistCoalesceTicks = 180;
static bool sCompetitionPersistDirty = false;
static unsigned sCompetitionPersistDelayTicks = 0;
#endif

static uint32_t CalcCompetitionPersistChecksum(const CompetitionPersistState& state) {
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&state);
    const size_t checksumOffset = offsetof(CompetitionPersistState, checksum);
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < sizeof(CompetitionPersistState); ++i) {
        if (i >= checksumOffset && i < checksumOffset + sizeof(state.checksum))
            continue;
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

static uint32_t CalcLegacyMoonPersistChecksum(const LegacyMoonPersistState& state) {
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&state);
    const size_t checksumOffset = offsetof(LegacyMoonPersistState, checksum);
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < sizeof(LegacyMoonPersistState); ++i) {
        if (i >= checksumOffset && i < checksumOffset + sizeof(state.checksum))
            continue;
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

static void InitEmptyCompetitionPersist() {
    sCompetitionPersist = {};
    sCompetitionPersist.magic = kCompetitionPersistMagic;
    sCompetitionPersist.version = kCompetitionPersistVersion;
    sCompetitionPersist.size =
        static_cast<uint16_t>(sizeof(CompetitionPersistState));
    for (int save = 0; save < kCompetitionPersistSaveCount; ++save) {
        for (int world = 0; world < kCompetitionPersistWorldCount; ++world) {
            sCompetitionPersist.save[save].world[world].coinWinner = -1;
            sCompetitionPersist.save[save].world[world].moonWinner = -1;
        }
    }
    sCompetitionPersist.checksum =
        CalcCompetitionPersistChecksum(sCompetitionPersist);
}

static bool IsValidCompetitionPersist(const CompetitionPersistState& state) {
    return state.magic == kCompetitionPersistMagic &&
           state.version == kCompetitionPersistVersion &&
           state.size == sizeof(CompetitionPersistState) &&
           state.checksum == CalcCompetitionPersistChecksum(state);
}

static bool IsValidLegacyMoonPersist(const LegacyMoonPersistState& state) {
    return state.magic == kLegacyMoonPersistMagic &&
           state.version == kLegacyMoonPersistVersion &&
           state.size == sizeof(LegacyMoonPersistState) &&
           state.checksum == CalcLegacyMoonPersistChecksum(state);
}

static bool ReadCompetitionPersist(const char* path,
                                   CompetitionPersistState* out) {
    nn::fs::FileHandle handle = {};
    if (nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Read) != 0)
        return false;
    long fileSize = 0;
    Result result = nn::fs::GetFileSize(&fileSize, handle);
    if (result == 0 &&
        fileSize == static_cast<long>(sizeof(CompetitionPersistState)))
        result = nn::fs::ReadFile(handle, 0, out,
                                  static_cast<ulong>(sizeof(CompetitionPersistState)));
    nn::fs::CloseFile(handle);
    return result == 0 &&
           fileSize == static_cast<long>(sizeof(CompetitionPersistState)) &&
           IsValidCompetitionPersist(*out);
}

static bool ReadLegacyMoonPersist(const char* path,
                                  LegacyMoonPersistState* out) {
    nn::fs::FileHandle handle = {};
    if (nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Read) != 0)
        return false;
    long fileSize = 0;
    Result result = nn::fs::GetFileSize(&fileSize, handle);
    if (result == 0 &&
        fileSize == static_cast<long>(sizeof(LegacyMoonPersistState)))
        result = nn::fs::ReadFile(handle, 0, out,
                                  static_cast<ulong>(sizeof(LegacyMoonPersistState)));
    nn::fs::CloseFile(handle);
    return result == 0 &&
           fileSize == static_cast<long>(sizeof(LegacyMoonPersistState)) &&
           IsValidLegacyMoonPersist(*out);
}

static bool WriteCompetitionPersist(const char* path) {
    nn::fs::FileHandle handle = {};
    Result result = nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Write);
    if (result != 0) {
        result = nn::fs::CreateFile(
            path, static_cast<long>(sizeof(CompetitionPersistState)));
        if (result != 0)
            return false;
        result = nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Write);
        if (result != 0)
            return false;
    }
    const nn::fs::WriteOption option = nn::fs::WriteOption::CreateOption(
        nn::fs::WriteOptionFlag_Flush);
    result = nn::fs::WriteFile(handle, 0, &sCompetitionPersist,
                               sizeof(CompetitionPersistState), option);
    nn::fs::CloseFile(handle);
    if (result != 0)
        return false;
    static CompetitionPersistState verify = {};
    return ReadCompetitionPersist(path, &verify) &&
           verify.generation == sCompetitionPersist.generation;
}

static int FindCompetitionSave(int64_t saveId, bool create) {
    int empty = -1;
    for (int i = 0; i < kCompetitionPersistSaveCount; ++i) {
        if (sCompetitionPersist.save[i].saveId == saveId)
            return i;
        if (empty < 0 && sCompetitionPersist.save[i].saveId == 0)
            empty = i;
    }
    if (!create || empty < 0)
        return -1;
    sCompetitionPersist.save[empty].saveId = saveId;
    return empty;
}

static bool ResolveCompetitionPersistKey(int64_t* saveId, int* worldId) {
    void* holder = ResolveGameDataHolder();
    if (!holder)
        return false;
    auto getSaveId = OcoopFn<int64_t (*)(void*)>(
        PatchOffsets::GameDataGetSaveDataIdForPrepo);
    auto getWorldId = OcoopFn<int (*)(void*)>(
        PatchOffsets::GameDataGetCurrentWorldId);
    *saveId = getSaveId(holder);
    *worldId = getWorldId(holder);
    return *saveId != 0 && *worldId >= 0 &&
           *worldId < kCompetitionPersistWorldCount;
}

static bool ImportLegacyMoonPersist(const char** source) {
    static LegacyMoonPersistState stateA = {};
    static LegacyMoonPersistState stateB = {};
    const bool validA = ReadLegacyMoonPersist(kLegacyMoonPersistPathA, &stateA);
    const bool validB = ReadLegacyMoonPersist(kLegacyMoonPersistPathB, &stateB);
    const LegacyMoonPersistState* legacy = nullptr;
    if (validA && (!validB ||
        static_cast<int32_t>(stateA.generation - stateB.generation) > 0)) {
        legacy = &stateA;
        *source = "legacy-A";
    } else if (validB) {
        legacy = &stateB;
        *source = "legacy-B";
    }
    if (!legacy)
        return false;

    InitEmptyCompetitionPersist();
    sCompetitionPersist.generation = legacy->generation;
    for (int save = 0; save < kCompetitionPersistSaveCount; ++save) {
        sCompetitionPersist.save[save].saveId = legacy->save[save].saveId;
        for (int world = 0; world < kCompetitionPersistWorldCount; ++world) {
            CompetitionWorldScore& dst =
                sCompetitionPersist.save[save].world[world];
            const LegacyMoonWorldScore& src = legacy->save[save].world[world];
            dst.moonScore[0] = src.score[0];
            dst.moonScore[1] = src.score[1];
            dst.moonWinner = src.winner;
        }
    }
    sCompetitionPersist.checksum = 0;
    sCompetitionPersist.checksum =
        CalcCompetitionPersistChecksum(sCompetitionPersist);
    return true;
}

static void LoadCompetitionScoresForActiveWorld() {
    sCompetitionPersistReady = false;
#if PATCH_0022_ENABLED
    sCompetitionPersistDirty = false;
    sCompetitionPersistDelayTicks = 0;
#endif
    sCompetitionPersistSaveIndex = -1;
    sCompetitionPersistWorldIndex = -1;
    sCompetitionPersistSaveId = 0;
    int64_t saveId = 0;
    int worldId = -1;
    if (!ResolveCompetitionPersistKey(&saveId, &worldId)) {
        Logging.Log("[OCoop] PATCH-0021 persistence load skipped invalid key save=0x%llx world=%d",
                    (unsigned long long)saveId, worldId);
        return;
    }

    static CompetitionPersistState stateA = {};
    static CompetitionPersistState stateB = {};
    const bool validA = ReadCompetitionPersist(kCompetitionPersistPathA, &stateA);
    const bool validB = ReadCompetitionPersist(kCompetitionPersistPathB, &stateB);
    const char* source = "new";
    bool migrated = false;
    if (validA && (!validB ||
        static_cast<int32_t>(stateA.generation - stateB.generation) > 0)) {
        sCompetitionPersist = stateA;
        source = "A";
    } else if (validB) {
        sCompetitionPersist = stateB;
        source = "B";
    } else {
        migrated = ImportLegacyMoonPersist(&source);
        if (!migrated)
            InitEmptyCompetitionPersist();
    }

    const int saveIndex = FindCompetitionSave(saveId, true);
    if (saveIndex < 0) {
        Logging.Log("[OCoop] PATCH-0021 persistence load failed save table full save=0x%llx",
                    (unsigned long long)saveId);
        return;
    }
    CompetitionWorldScore& score =
        sCompetitionPersist.save[saveIndex].world[worldId];
    sScores[0] = ClampDisplay(score.coinScore[0], kMaxDisplayScore);
    sScores[1] = ClampDisplay(score.coinScore[1], kMaxDisplayScore);
    sWinner = score.coinWinner >= -1 && score.coinWinner <= 1
        ? score.coinWinner : -1;
    sMoonScores[0] = ClampDisplay(score.moonScore[0], kMaxDisplayScore);
    sMoonScores[1] = ClampDisplay(score.moonScore[1], kMaxDisplayScore);
    sMoonWinner = score.moonWinner >= -1 && score.moonWinner <= 1
        ? score.moonWinner : -1;
    sCompetitionPersistReady = true;
    sCompetitionPersistSaveIndex = saveIndex;
    sCompetitionPersistWorldIndex = worldId;
    sCompetitionPersistSaveId = saveId;
    Logging.Log("[OCoop] PATCH-0021 persistence loaded source=%s gen=%u save=0x%llx world=%d coin=%d:%d coin-winner=%d moon=%d:%d moon-winner=%d",
                source, sCompetitionPersist.generation,
                (unsigned long long)saveId, worldId,
                sScores[0], sScores[1], sWinner,
                sMoonScores[0], sMoonScores[1], sMoonWinner);
    if (migrated) {
        const bool verified = SaveCompetitionScoresForActiveWorld();
        Logging.Log("[OCoop] PATCH-0021 legacy moon journal migrated source=%s verified=%d",
                    source, verified ? 1 : 0);
    }
}

static bool SaveCompetitionScoresForActiveWorld() {
    if (!sCompetitionPersistReady || sCompetitionPersistSaveIndex < 0 ||
        sCompetitionPersistWorldIndex < 0)
        return false;
#if PATCH_0023_ENABLED
    auto isDoneSaveDataSequence = OcoopFn<bool (*)()>(
        PatchOffsets::AlIsDoneSaveDataSequence);
    if (!isDoneSaveDataSequence()) {
        ++sCompetitionNativeSaveDeferrals;
        if (!sCompetitionNativeSaveBusy) {
            sCompetitionNativeSaveBusy = true;
            Logging.Log("[OCoop] PATCH-0023 persistence deferred: native save sequence busy");
        }
        return false;
    }
    if (sCompetitionNativeSaveBusy) {
        Logging.Log("[OCoop] PATCH-0023 persistence resumed after native save deferrals=%u",
                    sCompetitionNativeSaveDeferrals);
        sCompetitionNativeSaveBusy = false;
        sCompetitionNativeSaveDeferrals = 0;
    }
#endif
    CompetitionWorldScore& score = sCompetitionPersist
        .save[sCompetitionPersistSaveIndex].world[sCompetitionPersistWorldIndex];
    score.coinScore[0] = sScores[0];
    score.coinScore[1] = sScores[1];
    score.coinWinner = sWinner;
    score.moonScore[0] = sMoonScores[0];
    score.moonScore[1] = sMoonScores[1];
    score.moonWinner = sMoonWinner;
    ++sCompetitionPersist.generation;
    sCompetitionPersist.checksum = 0;
    sCompetitionPersist.checksum =
        CalcCompetitionPersistChecksum(sCompetitionPersist);
    const char* path = (sCompetitionPersist.generation & 1u) != 0
        ? kCompetitionPersistPathB : kCompetitionPersistPathA;
    const bool verified = WriteCompetitionPersist(path);
    Logging.Log("[OCoop] PATCH-0021 persistence write slot=%c gen=%u save=0x%llx world=%d coin=%d:%d moon=%d:%d verified=%d",
                path == kCompetitionPersistPathA ? 'A' : 'B',
                sCompetitionPersist.generation,
                (unsigned long long)sCompetitionPersistSaveId,
                sCompetitionPersistWorldIndex,
                sScores[0], sScores[1], sMoonScores[0], sMoonScores[1],
                verified ? 1 : 0);
    return verified;
}

#if PATCH_0022_ENABLED
static void MarkCompetitionPersistenceDirty() {
    if (!sCompetitionPersistReady)
        return;
    sCompetitionPersistDirty = true;
    sCompetitionPersistDelayTicks = kCompetitionPersistCoalesceTicks;
}

static bool FlushCompetitionPersistence(const char* reason) {
    if (!sCompetitionPersistDirty)
        return true;
    const bool verified = SaveCompetitionScoresForActiveWorld();
    if (verified) {
        sCompetitionPersistDirty = false;
        sCompetitionPersistDelayTicks = 0;
    } else {
        sCompetitionPersistDelayTicks = kCompetitionPersistCoalesceTicks;
    }
    Logging.Log("[OCoop] PATCH-0022 persistence flush reason=%s verified=%d dirty=%d",
                reason, verified ? 1 : 0,
                sCompetitionPersistDirty ? 1 : 0);
    return verified;
}

static void TickCompetitionPersistence() {
    if (!sCompetitionPersistDirty)
        return;
    if (sCompetitionPersistDelayTicks > 0) {
        --sCompetitionPersistDelayTicks;
        return;
    }
    FlushCompetitionPersistence("coalesced");
}

static void BeginRepeatMoonReward(int idx) {
    sRepeatMoonPlayer = idx;
    sRepeatMoonGeneration = players::sQuery.generation;
    sRepeatMoonCoinsRemaining = kRepeatMoonCoinReward;
    sRepeatMoonRewardTicks = kRepeatMoonRewardTimeoutTicks;
    Logging.Log("[OCoop] PATCH-0022 repeat moon collector idx=%d expected-coins=%d moon-credit=0",
                idx, kRepeatMoonCoinReward);
}

static int ResolveCountUpPlayer(const void* coin) {
    if (sRepeatMoonGeneration == players::sQuery.generation && sRepeatMoonPlayer >= 0 && sRepeatMoonPlayer <= 1 &&
        sRepeatMoonCoinsRemaining > 0 && sRepeatMoonRewardTicks > 0)
        return sRepeatMoonPlayer;
    return NearestPlayerIndex(coin);
}

static void ConsumeRepeatMoonCoins(int player, int amount) {
    if (sRepeatMoonGeneration != players::sQuery.generation || player != sRepeatMoonPlayer || amount <= 0 ||
        sRepeatMoonCoinsRemaining <= 0)
        return;
    sRepeatMoonCoinsRemaining -= amount;
    if (sRepeatMoonCoinsRemaining > 0)
        return;
    Logging.Log("[OCoop] PATCH-0022 repeat moon reward complete idx=%d coins=%d",
                player, kRepeatMoonCoinReward);
    sRepeatMoonPlayer = -1;
    sRepeatMoonCoinsRemaining = 0;
    sRepeatMoonRewardTicks = 0;
}

static void TickRepeatMoonReward() {
    if (sRepeatMoonPlayer < 0 || sRepeatMoonCoinsRemaining <= 0)
        return;
    if (sRepeatMoonRewardTicks > 0) {
        --sRepeatMoonRewardTicks;
        return;
    }
    Logging.Log("[OCoop] PATCH-0022 repeat moon reward timeout idx=%d remaining=%d",
                sRepeatMoonPlayer, sRepeatMoonCoinsRemaining);
    sRepeatMoonPlayer = -1;
    sRepeatMoonCoinsRemaining = 0;
}
#endif

static void CreditMoon(int idx, int amount, const char* source) {
    if (!ocoop::config::Get().moonRaceEnabled || idx < 0 || idx > 1 ||
        amount < 1)
        return;
    if (!sCompetitionPersistReady)
        LoadCompetitionScoresForActiveWorld();
    int next = sMoonScores[idx] + amount;
    if (next > kMaxDisplayScore)
        next = kMaxDisplayScore;
    sMoonScores[idx] = next;
    if (sMoonWinner < 0 &&
        sMoonScores[idx] >= ocoop::config::Get().moonRaceTarget) {
        sMoonWinner = idx;
        Logging.Log("[OCoop] PATCH-0020 MOON WINNER p=%d score=%d:%d target=%d",
                    idx + 1, sMoonScores[0], sMoonScores[1],
                    ocoop::config::Get().moonRaceTarget);
    }
#if PATCH_0022_ENABLED
    MarkCompetitionPersistenceDirty();
    const bool persistenceQueued = sCompetitionPersistReady;
#else
    const bool persistenceQueued = SaveCompetitionScoresForActiveWorld();
#endif
    ApplyAll();
    Logging.Log("[OCoop] PATCH-0020 moon source=%s idx=%d amount=%d score=%d:%d world=%d persistence-queued=%d",
                source, idx, amount, sMoonScores[0], sMoonScores[1],
                sCompetitionPersistWorldIndex, persistenceQueued ? 1 : 0);
}
#endif
}  // namespace coinrace

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_022.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_023.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_058.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_060.inc"
#endif

#if PATCH_0028_ENABLED
HOOK_DEFINE_TRAMPOLINE(Patch0028BlockBrick2DCoin) {
    static bool Callback(void* block, const void* message,
                         void* other, void* selfSensor) {
        const unsigned generation = players::sQuery.generation;
        bool isPlayerUpperPunch = false;
        int idx = -1;
        int itemType = -1;
        void* singleItemState = nullptr;
        void* tenCoinState = nullptr;

        if (IsPtr8((uintptr_t)block) && IsPtr8((uintptr_t)message) &&
            IsPtr8((uintptr_t)other)) {
            auto isMsgPlayerUpperPunch2D =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsMsgPlayerUpperPunch2D);
            isPlayerUpperPunch = isMsgPlayerUpperPunch2D(message);
            if (isPlayerUpperPunch) {
                idx = coinrace::ResolvePlayerIndex(block, other);
                itemType = *reinterpret_cast<const int*>((uintptr_t)block + 0x128);
                if (itemType == 8)
                    tenCoinState = *reinterpret_cast<void**>((uintptr_t)block + 0x118);
                else if (itemType >= 0)
                    singleItemState = *reinterpret_cast<void**>((uintptr_t)block + 0x120);
            }
        }

        const bool accepted = Orig(block, message, other, selfSensor);
        if (generation != players::sQuery.generation ||
            !accepted || !isPlayerUpperPunch || idx < 0)
            return accepted;

        bool repaired = false;
        if (IsPtr8((uintptr_t)singleItemState) && IsPtr8((uintptr_t)other)) {
            *reinterpret_cast<void**>((uintptr_t)singleItemState + 0x28) = other;
            repaired = true;
        } else if (IsPtr8((uintptr_t)tenCoinState) && IsPtr8((uintptr_t)other)) {
            *reinterpret_cast<void**>((uintptr_t)tenCoinState + 0x30) = other;
            repaired = true;
        }

        const bool credited = itemType == 0 || itemType == 8;
        if (credited)
            coinrace::Credit(idx, 1, itemType == 8 ? "brick2d-ten" : "brick2d");

        static unsigned logged = 0;
        if (logged < 24) {
            ++logged;
            Logging.Log("[OCoop] PATCH-0028 BlockBrick2D accepted idx=%d itemType=%d state=%p attackerRepaired=%d coinCredit=%d",
                        idx, itemType, singleItemState,
                        repaired ? 1 : 0, credited ? 1 : 0);
        }
        return accepted;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0028BlockQuestion2DCoin) {
    static bool Callback(void* block, const void* message,
                         void* other, void* selfSensor) {
        const unsigned generation = players::sQuery.generation;
        bool isPlayerUpperPunch = false;
        int idx = -1;
        int itemType = -1;
        void* singleItemState = nullptr;
        void* tenCoinState = nullptr;

        if (IsPtr8((uintptr_t)block) && IsPtr8((uintptr_t)message) &&
            IsPtr8((uintptr_t)other)) {
            auto isMsgPlayerUpperPunch2D =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsMsgPlayerUpperPunch2D);
            isPlayerUpperPunch = isMsgPlayerUpperPunch2D(message);
            if (isPlayerUpperPunch) {
                idx = coinrace::ResolvePlayerIndex(block, other);
                itemType = *reinterpret_cast<const int*>((uintptr_t)block + 0x110);
                if (itemType == 8)
                    tenCoinState = *reinterpret_cast<void**>((uintptr_t)block + 0x118);
                else if (itemType >= 0)
                    singleItemState = *reinterpret_cast<void**>((uintptr_t)block + 0x120);
            }
        }

        const bool accepted = Orig(block, message, other, selfSensor);
        if (generation != players::sQuery.generation ||
            !accepted || !isPlayerUpperPunch || idx < 0)
            return accepted;

        bool repaired = false;
        if (IsPtr8((uintptr_t)singleItemState) && IsPtr8((uintptr_t)other)) {
            *reinterpret_cast<void**>((uintptr_t)singleItemState + 0x28) = other;
            repaired = true;
        } else if (IsPtr8((uintptr_t)tenCoinState) && IsPtr8((uintptr_t)other)) {
            *reinterpret_cast<void**>((uintptr_t)tenCoinState + 0x30) = other;
            repaired = true;
        }

        const bool credited = itemType == 0 || itemType == 8;
        if (credited)
            coinrace::Credit(idx, 1, itemType == 8 ? "question2d-ten" : "question2d");

        static unsigned logged = 0;
        if (logged < 24) {
            ++logged;
            Logging.Log("[OCoop] PATCH-0028 BlockQuestion2D accepted idx=%d itemType=%d state=%p attackerRepaired=%d coinCredit=%d",
                        idx, itemType, singleItemState,
                        repaired ? 1 : 0, credited ? 1 : 0);
        }
        return accepted;
    }
};
#endif

HOOK_DEFINE_TRAMPOLINE(Patch0019DirectCoin3D) {
    static bool Callback(void* receiver, void* sender) {
        const unsigned generation = players::sQuery.generation;
        int idx = -1;
        if (IsPtr8((uintptr_t)receiver) && IsPtr8((uintptr_t)sender)) {
            auto getSensorHost = OcoopFn<void* (*)(const void*)>(PatchOffsets::AlGetSensorHost);
            idx = coinrace::ResolvePlayerIndex(getSensorHost(receiver), sender);
        }
        bool accepted = Orig(receiver, sender);
        if (!accepted || generation != players::sQuery.generation ||
            !IsPtr8((uintptr_t)receiver) || !IsPtr8((uintptr_t)sender))
            return accepted;
        if (idx >= 0) {
            coinrace::Credit(idx, 1, "direct3d");
        } else {
            coinrace::NoteIgnored("direct3d", sender);
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_024.inc"
#endif
        }
        return accepted;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0019DirectCoin2D) {
    static bool Callback(void* coin, const void* message, void* other, void* selfSensor) {
        const unsigned generation = players::sQuery.generation;
        bool itemGet = false;
        int idx = -1;
        if (IsPtr8((uintptr_t)coin) && IsPtr8((uintptr_t)message) && IsPtr8((uintptr_t)other)) {
            auto isMsgItemGet2D = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsMsgItemGet2D);
            itemGet = isMsgItemGet2D(message);
            if (itemGet) idx = coinrace::ResolvePlayerIndex(coin, other);
        }
        bool accepted = Orig(coin, message, other, selfSensor);
        if (!accepted || !itemGet || generation != players::sQuery.generation)
            return accepted;
        if (idx >= 0) {
            coinrace::Credit(idx, 1, "direct2d");
        } else {
            coinrace::NoteIgnored("direct2d-family", other);
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_025.inc"
#endif
        }
        return accepted;
    }
};

/* Multi-coin/NPC rewards enter Coin::exeCountUp without a collector sensor.
 * Publish the nearest registered player only for this producer's dynamic
 * extent. The addCoin observer measures each actual native increment, so a
 * CountUpFive credits five without parsing nerve pointers. */
HOOK_DEFINE_TRAMPOLINE(Patch0019CoinCountUpScope) {
    static void Callback(void* coin) {
        const unsigned generation = players::sQuery.generation;
        const unsigned previousGeneration = coinrace::sCountUpGeneration;
        const int previousPlayer = coinrace::sCountUpPlayer;
        const unsigned previousDepth = previousGeneration == generation ? coinrace::sCountUpDepth : 0;
        coinrace::sCountUpGeneration = generation;
#if PATCH_0022_ENABLED
        coinrace::sCountUpPlayer = coinrace::ResolveCountUpPlayer(coin);
#else
        coinrace::sCountUpPlayer = coinrace::NearestPlayerIndex(coin);
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_026.inc"
#endif
        coinrace::sCountUpDepth = previousDepth + 1;
        Orig(coin);
        if (generation == players::sQuery.generation) {
            coinrace::sCountUpGeneration = previousGeneration;
            coinrace::sCountUpDepth = previousDepth;
            coinrace::sCountUpPlayer = previousPlayer;
        }
    }
};

HOOK_DEFINE_INLINE(Patch0019ScopedAddCoin) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        const int amount = (int)ctx->W[1];
        if (coinrace::sCountUpGeneration == players::sQuery.generation &&
            coinrace::sCountUpDepth > 0 && coinrace::sCountUpPlayer >= 0) {
            coinrace::Credit(coinrace::sCountUpPlayer, amount, "countup3d");
#if PATCH_0022_ENABLED
            coinrace::ConsumeRepeatMoonCoins(coinrace::sCountUpPlayer, amount);
#endif
        }
    }
};

#if PATCH_0020_ENABLED
 
#if OCOOP_GAME == 130
// The two GetShine scene states use this slot-zero getter for the actor
// performing the animation, and for its pose, camera target and cleanup.
// Each state receives its state object, with the StageScene at +0x18.
// Keep the holder scoped through nested animation, model, pose and camera
// helpers. Several helpers discard the incoming actor and request index zero.
HOOK_DEFINE_TRAMPOLINE(MetroVictoryStart) {
    static void Callback(void* boss) {
        if (IsPtr8((uintptr_t)boss) &&
            players::sMetro.Begin(players::sQuery.generation, patch0052::IsTwoPlayer(), (uintptr_t)boss)) {
            players::ResetTransition(); // cancel only mod-owned entrance coordination
            motionassist::Suspend();
            Logging.Log("[OCoop] METRO victory guard armed gen=%u", players::sQuery.generation);
        }
        Orig(boss);
    }
};
HOOK_DEFINE_TRAMPOLINE(MetroCityEnd) {
    static void Callback(void* state) {
        if (players::MetroActive()) {
            players::MetroObserve(ocoop::metro::Phase::CityEnd);
            const players::QueryScope native(players::sQuery, {nullptr, players::kUnknown, true, nullptr});
            Orig(state);
            return;
        }
        Orig(state);
    }
};
template<ptrdiff_t Entry>
struct MoonState : exl::hook::impl::TrampolineHook<MoonState<Entry>> {
    static void Callback(void* state) {
        const auto generation = players::sQuery.generation;
        if (players::MetroActive()) {
            // The story's native Main Shine handoff must keep one consistent
            // scripted actor. Score attribution remains with the actual collector.
            if constexpr (Entry == PatchOffsets::StageSceneStateGetShineMainExeDemoGetStart)
                players::MetroObserve(ocoop::metro::Phase::MainMoon);
            if constexpr (Entry == PatchOffsets::StageSceneStateGetShineMainExeDemoWipeClose)
                players::MetroObserve(ocoop::metro::Phase::WipeClose);
            if constexpr (Entry == PatchOffsets::StageSceneStateGetShineMainExeDemoWipeWait)
                players::MetroObserve(ocoop::metro::Phase::WipeWait);
            const players::QueryScope native(players::sQuery, {nullptr, players::kUnknown, true, nullptr});
            MoonState::Orig(state);
            return;
        }
        if (patch0052::IsTwoPlayer() && players::sMoonLedger.HasP2(generation) && IsPtr8((uintptr_t)state)) {
            void* scene = *reinterpret_cast<void**>((uintptr_t)state + 0x18);
            if (IsPtr8((uintptr_t)scene)) {
                const void* moon = OcoopFn<const void* (*)(void*)>(0x479b60)(scene);
                const auto context = players::sMoonLedger.Find((uintptr_t)moon, generation);
                if (generation == players::sQuery.generation && context.Slot(generation) == 1 &&
                    IsPtr8((uintptr_t)moon)) {
                    const auto frame = players::FrameFor(moon, context);
                    if (frame.holder && context.Current(players::sQuery.generation)) {
                        const players::EventScope event(players::sEvent, players::sQuery.generation,
                            ocoop::context::Event(context, players::EventKind::Moon));
                        const players::QueryScope route(players::sQuery, frame);
                        static unsigned reports = 0;
                        if (reports++ < 8) Logging.Log("[OCoop] INTERACTION moon animation P2 entry=0x%lx gen=%u",
                            (unsigned long)Entry, generation);
                        MoonState::Orig(state);
                        return;
                    }
                }
            }
        }
        MoonState::Orig(state);
    }
};
struct MoonDemoPlayer {
    static void* Callback(void* scene) {
        const unsigned generation = players::sQuery.generation;
        // Resolve the original slot without inheriting a cinematic query scope.
        const players::QueryScope raw(players::sQuery, {nullptr, players::kUnknown, true, nullptr});
        void* native = OcoopFn<void* (*)(void*)>(PatchOffsets::RsGetPlayerActorFromScene)(scene);
        if (!native || players::MetroActive() || !patch0052::IsTwoPlayer() || !IsPtr8((uintptr_t)scene) ||
            generation != players::sQuery.generation || !players::sMoonLedger.HasP2(generation)) return native;
        const void* moon = OcoopFn<const void* (*)(void*)>(0x479b60)(scene);
        if (!IsPtr8((uintptr_t)moon) || generation != players::sQuery.generation) return native;
        const auto owner = players::sMoonLedger.Find((uintptr_t)moon, generation);
        if (owner.Slot(generation) != 1) return native;
        const auto holder = players::HolderFromScene(scene);
        const auto frame = players::FrameFor(moon, 1);
        if (!holder || holder != frame.holder || generation != players::sQuery.generation) return native;
        void* first = players::ActorFromHolder(holder, 0);
        if (generation != players::sQuery.generation) return native;
        void* collector = players::ActorFromHolder(holder, 1);
        if (!ocoop::interaction::RouteMoonGetter(owner, generation, players::sQuery.generation,
            (uintptr_t)holder, (uintptr_t)frame.holder, (uintptr_t)native,
            (uintptr_t)first, (uintptr_t)collector)) return native;
        static unsigned reports = 0;
        if (reports++ < 32)
            Logging.Log("[OCoop] MOON-ROUTE direct getter selected=P2 caller=0x%lx generation=%u",
                        (unsigned long)wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0)), generation);
        return collector;
    }
    static void Install() {
        // Both state functions must match the known 1.4.1 callsites before
        // modifying either. Never leave only half a cinematic redirected.
        constexpr uintptr_t sites[] = {
            0x488484, 0x4886ac, 0x488750, 0x488764, 0x4887cc, 0x4887dc,
            0x488b90, 0x488bf0, 0x488bfc, 0x488c08, 0x488d64, 0x488e30,
            0x488eb4, 0x488ec0, 0x489070, 0x4890c0, 0x489148,
            0x4897e4, 0x489904, 0x489980, 0x489990, 0x489bf8, 0x489c50,
            0x489c5c, 0x489c68, 0x489e68, 0x489f84, 0x489f90, 0x48a0a0,
            0x48a0ac, 0x48a0b8, 0x48a0dc, 0x48a0ec, 0x48a180, 0x48a29c,
            0x48a2bc, 0x48a398, 0x48a4ac, 0x48a540, 0x48a5a8, 0x48a5b4,
            0x48a5c0, 0x48a5cc, 0x48a6e4, 0x48a740
        };
        const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const intptr_t target = reinterpret_cast<intptr_t>(&Callback);
        for (const uintptr_t pc : sites) {
            const auto instruction = *reinterpret_cast<const uint32_t*>(base + pc);
            const intptr_t delta = target - intptr_t(base + pc);
            if (!ocoop::wardrobe::IsDirectCall(instruction) ||
                !ocoop::wardrobe::BranchTargets(instruction, pc, PatchOffsets::RsGetPlayerActorFromScene) ||
                delta < -(1 << 27) || delta >= (1 << 27) || (delta & 3)) {
                Logging.Log("[OCoop] Moon celebration signature mismatch; native retained");
                return;
            }
        }
        for (const uintptr_t pc : sites) {
            exl::patch::CodePatcher patch(pc);
            patch.BranchLinkInstRel(target - intptr_t(base + pc));
        }
        Logging.Log("[OCoop] MOON-ROUTE exact scene getter callsites installed");
    }
};

template<ptrdiff_t... Entries>
static void InstallMoonStates() {
    (MoonState<Entries>::InstallAtOffset(Entries), ...);
}

#endif

HOOK_DEFINE_TRAMPOLINE(Patch0020ShineCollector) {
    static bool Callback(void* shine, const void* message,
                         void* other, void* selfSensor) {
        bool get3d = false;
        bool get2d = false;
        bool wasAlreadyGot = false;
        int rewardAmount = 1;
        int shineType = -1;
        if (IsPtr8((uintptr_t)shine) && IsPtr8((uintptr_t)message)) {
            auto isShineGet =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsMsgShineGet);
            auto isShineGet2D =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsMsgShineGet2D);
            get3d = isShineGet(message);
            get2d = isShineGet2D(message);
#if PATCH_0022_ENABLED
            if (get3d || get2d) {
                auto isGot =
                    OcoopFn<bool (*)(const void*)>(PatchOffsets::ShineIsGot);
                wasAlreadyGot = isGot(shine);
            }
#endif
#if PATCH_0027_ENABLED
            if ((get3d || get2d) && !wasAlreadyGot) {
                shineType = *(const int*)((uintptr_t)shine + 0x1a0);
                if (shineType == 2)
                    rewardAmount = 3;
            }
#endif
        }
        if (!get3d && !get2d)
            return Orig(shine, message, other, selfSensor);
        // Only native-accepted ShineGet messages can create a Moon owner.
        // 3D captures/caps are accepted aliases; 2D keeps the reviewed direct rule.
        const auto context = players::SensorContext(shine, other, 2, false, get3d);
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Moon);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        bool accepted = Orig(shine, message, other, selfSensor);
        players::TraceEvent(snapshot, accepted);
        if (!accepted || snapshot.generation != players::sQuery.generation)
            return accepted;
        const int idx = ocoop::context::Accepted(snapshot, players::sQuery.generation, accepted).Slot(players::sQuery.generation);
        players::sLastAcceptedMoon = snapshot;
        if (patch0052::IsTwoPlayer())
            players::sMoonLedger.Remember((uintptr_t)shine, snapshot, players::sQuery.generation, accepted, get3d && !wasAlreadyGot);
        if (idx >= 0) {
#if PATCH_0022_ENABLED
            if (wasAlreadyGot) {
                coinrace::BeginRepeatMoonReward(idx);
                return accepted;
            }
#endif
#if PATCH_0027_ENABLED
            static unsigned cardinalityLogCount = 0;
            if (cardinalityLogCount < 12) {
                ++cardinalityLogCount;
                Logging.Log("[OCoop] PATCH-0027 moon cardinality type=%d amount=%d kind=%s idx=%d",
                            shineType, rewardAmount,
                            get2d ? "2d" : "3d", idx);
            }
#endif
            coinrace::CreditMoon(idx, rewardAmount,
                                 get2d ? "direct2d" : "direct3d");
        } else {
            Logging.Log("[OCoop] PATCH-0020 moon ignored kind=%s reason=no-registered-player",
                        get2d ? "2d" : "3d");
        }
        return accepted;
    }
};
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_027.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_028.inc"
#endif
#endif

namespace p0debug {
static void Create(void*, const void*);
static void End(void*);
static void OnLayoutStart(void*);
static void DetachForSceneReset();
static void Tick(void*);
static bool InterceptMapOpen();
} // namespace p0debug

/* StageSceneLayout C1: (this, name, LayoutInitInfo&, PlayerHolder*,
 * SubCameraRenderer*), verified by file_list.yml and Ghidra. */
HOOK_DEFINE_TRAMPOLINE(Patch0014P2HudLayoutCtor) {
    static void Callback(void* self, const char* name, const void* layoutInitInfo,
                         const void* playerHolder, const void* subCameraRenderer) {
        Orig(self, name, layoutInitInfo, playerHolder, subCameraRenderer);
#if OCOOP_GAME == 130
        motionassist::Resume();
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_144.inc"
#endif
#if PATCH_0052_ENABLED
        if (!patch0052::IsTwoPlayer()) {
            Logging.Log("[OCoop] PATCH-0052 solo StageSceneLayout: co-op HUDs skipped");
            return;
        }
#endif
        /* Reload before constructing OCoop's scene-owned HUD. All later scene
         * systems (P2 creation, camera, bubble, respawn) consume this same
         * immutable settings snapshot. */
        ocoop::config::Reload();
        p2hud::Create(self, layoutInitInfo);
        p2hud::Appear(self);
#if PATCH_0019_ENABLED
        coinrace::Create(self, layoutInitInfo);
#endif
        p0debug::Create(self, layoutInitInfo);
    }
};
HOOK_DEFINE_TRAMPOLINE(Patch0014P2HudLayoutEnd) {
    static void Callback(void* self) {
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_029.inc"
#endif
#if PATCH_0019_ENABLED
        coinrace::End(self);
#endif
        p2hud::End(self);
        p0debug::End(self);
#if OCOOP_GAME == 130
        motionassist::Suspend();
#endif
        Orig(self);
    }
};
/* StageSceneLayout::start @ 0x20ca20 — the native post-demo HUD restore
 * boundary (also runs at normal scene start, where the isActive gate makes
 * OnLayoutStart a no-op). */
HOOK_DEFINE_TRAMPOLINE(Patch0014P2HudLayoutStart) {
    static void Callback(void* self) {
        Orig(self);
        p2hud::OnLayoutStart(self);
#if OCOOP_GAME == 130
        motionassist::Resume();
#endif
        p0debug::OnLayoutStart(self);
#if PATCH_0019_ENABLED
        coinrace::OnLayoutStart(self);
#endif
    }
};

#if PATCH_0024_ENABLED
/* DemoChangeWorldScene::exeTalk entry @ 0x4a7070. The callback only compares
 * cached pointer values and clears them; it never dereferences the retiring
 * scene. The pointer-presence edge makes this one-shot per world transition,
 * while a later StageSceneLayout ctor naturally arms the next transition. */
HOOK_DEFINE_INLINE(Patch0024ChangeWorldDetach) {
    static void Callback(exl::hook::InlineCtx*) {
        p0debug::DetachForSceneReset();
#if OCOOP_GAME == 130
        motionassist::Suspend();
#endif
        bool hadP2Hud = false;
        bool hadCompetitionHud = false;
#if PATCH_0014_ENABLED
        hadP2Hud = p2hud::sCounter != nullptr || p2hud::sOwner != nullptr;
#endif
#if PATCH_0019_ENABLED
        hadCompetitionHud = coinrace::sHud != nullptr || coinrace::sOwner != nullptr;
#endif
        if (!hadP2Hud && !hadCompetitionHud)
            return;
#if PATCH_0014_ENABLED
        p2hud::DetachForSceneReset();
#endif
#if PATCH_0019_ENABLED
        coinrace::DetachForSceneReset();
#endif
        Logging.Log("[OCoop] PATCH-0024 change-world detach p2hud=%d competition=%d",
                    hadP2Hud ? 1 : 0, hadCompetitionHud ? 1 : 0);
    }
};
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_030.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_031.inc"
#endif
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_032.inc"
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_033.inc"
#endif

#if PATCH_0007_ENABLED
namespace patch0007 {
    static float sTargetFactor = 1.0f;
    static float sAppliedFactor = 1.0f;
    static float sSeparation = -1.0f;
    static unsigned sFreshRawCalls = 0;

    static void ObserveHorizontalSeparation(float dx, float dz) {
        float separation = __builtin_sqrtf(dx * dx + dz * dz);
        if (!(separation >= 0.0f) || separation > 100000.0f)
            return;

        float t = (separation - PATCH_0007_SEP_START) /
                  (PATCH_0007_SEP_FULL - PATCH_0007_SEP_START);
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;

        sSeparation = separation;
        sTargetFactor = PATCH_0007_BASE_ZOOM +
                        t * (PATCH_0007_MAX_ZOOM - PATCH_0007_BASE_ZOOM);
        /* Scalar snapshot only: refreshed by PATCH-0004 from live actor poses.
         * If the player-target path stops, raw calls fade smoothly to vanilla. */
        sFreshRawCalls = 180;
    }

    static float ScaleRawDistance(float distance, void* poser) {
        if (!(distance > 0.0f) || distance > 1000000.0f)
            return distance;

        if (sFreshRawCalls > 0)
            --sFreshRawCalls;
        else {
            sTargetFactor = 1.0f;
            sSeparation = -1.0f;
        }

        sAppliedFactor += (sTargetFactor - sAppliedFactor) * PATCH_0007_LERP;
        if (sAppliedFactor < 1.0f)
            sAppliedFactor = 1.0f;
        else if (sAppliedFactor > PATCH_0007_MAX_ZOOM)
            sAppliedFactor = PATCH_0007_MAX_ZOOM;

        static unsigned calls = 0;
        static unsigned logged = 0;
        if ((calls++ % 120) == 0 && logged < 40) {
            logged++;
            Logging.Log("[OCoop] PATCH-0007 zoom poser=%p raw=%.0f sep=%.0f target=%.2f applied=%.2f out=%.0f",
                        poser, distance, sSeparation, sTargetFactor, sAppliedFactor,
                        distance * sAppliedFactor);
        }
        return distance * sAppliedFactor;
    }
}
#endif

#if PATCH_0008_ENABLED
namespace patch0008 {
    static float sTargetFactor = 1.0f;
    static float sAppliedFactor = 1.0f;
    static float sSeparation = -1.0f;
    static unsigned sFreshPoseCalls = 0;
    static bool sSharedTarget = false;
    static ocoop::camera::View sView;
    static unsigned sViewTicks = 0;

    static float BaseZoom() { return ocoop::config::Get().cameraBaseZoom; }
    static float MaxZoom() { return ocoop::config::Get().cameraMaxZoom; }
    static float SeparationStart() { return ocoop::config::Get().cameraSeparationStart; }
    static float SeparationFull() { return ocoop::config::Get().cameraSeparationFull; }
    static float Lerp() { return ocoop::config::Get().cameraLerp; }

    static void Reset() {
        sTargetFactor = 1.0f;
        sAppliedFactor = 1.0f;
        sSeparation = -1.0f;
        sFreshPoseCalls = 0;
        sSharedTarget = false;
        sViewTicks = 0;
    }

    static void ObserveSeparation(float dx, float dy, float dz, bool sharedTarget = true) {
        const float vertical = dy * 0.65f;
        const float separation = __builtin_sqrtf(dx * dx + vertical * vertical + dz * dz);
        if (!(separation >= 0.0f) || separation > 100000.0f)
            return;

        const auto& settings = ocoop::config::Get();
        float t = (separation - settings.cameraSeparationStart) /
                  (settings.cameraSeparationFull - settings.cameraSeparationStart);
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;

        sSeparation = separation;
        sTargetFactor = settings.cameraBaseZoom +
                        t * (settings.cameraMaxZoom - settings.cameraBaseZoom);
        // Briefly bridge call-order gaps without carrying zoom into another shot.
        sFreshPoseCalls = 8;
        sSharedTarget = sharedTarget;
        if (!sharedTarget)
            sViewTicks = 0;
    }

    static void CaptureView(const float* eye, const float* at, const float* up, const void* poser) {
        if (!sSharedTarget || !sFreshPoseCalls) {
            sViewTicks = 0;
            return;
        }

        const auto fovy = OcoopFn<float (*)(const void*)>(PatchOffsets::CameraPoserGetFovyDegree);
        const bool valid = sView.Set({eye[0], eye[1], eye[2]}, {at[0], at[1], at[2]},
                                     {up[0], up[1], up[2]}, fovy(poser));
        // Both player hooks can evaluate the same sample, with a short allowance
        // for camera/actor update order. An inactive poser quickly loses authority.
        sViewTicks = valid ? 4 : 0;
    }

    static void ScaleFinalPose(float* eye, const float* at, void* poser) {
        if (eye == nullptr || at == nullptr)
            return;

        if (sFreshPoseCalls > 0)
            --sFreshPoseCalls;
        else {
            sTargetFactor = 1.0f;
            sSeparation = -1.0f;
        }

        const auto& settings = ocoop::config::Get();
        // Make room quickly as players separate and ease back in when they reunite.
        const float outwardLerp = settings.cameraLerp * 2.0f;
        const float lerp = sTargetFactor > sAppliedFactor
                         ? (outwardLerp < 1.0f ? outwardLerp : 1.0f)
                         : settings.cameraLerp;
        sAppliedFactor += (sTargetFactor - sAppliedFactor) * lerp;
        if (sAppliedFactor < 1.0f)
            sAppliedFactor = 1.0f;
        else if (sAppliedFactor > settings.cameraMaxZoom)
            sAppliedFactor = settings.cameraMaxZoom;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_073.inc"
#endif

        float dx = eye[0] - at[0];
        float dy = eye[1] - at[1];
        float dz = eye[2] - at[2];
        float before = __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
        if (!(before > 0.0f) || before > 1000000.0f)
            return;

        eye[0] = at[0] + dx * sAppliedFactor;
        eye[1] = at[1] + dy * sAppliedFactor;
        eye[2] = at[2] + dz * sAppliedFactor;

        static unsigned calls = 0;
        static unsigned logged = 0;
        if ((calls++ % 120) == 0 && logged < 40) {
            logged++;
            Logging.Log("[OCoop] PATCH-0008 zoom final poser=%p sep=%.0f target=%.2f applied=%.2f d=%.0f->%.0f",
                        poser, sSeparation, sTargetFactor, sAppliedFactor,
                        before, before * sAppliedFactor);
        }
    }
}
#endif

#if PATCH_0009_ENABLED
namespace patch0009 {
    static int sP2NormalMax = PATCH_0009_P2_HEALTH_MAX;
    static int sP2Health = PATCH_0009_P2_HEALTH_MAX;
    static int sP2MaxHealth = PATCH_0009_P2_HEALTH_MAX;
    static bool sP2HealthValid = false;
    static bool sP1Terminal = false;
    static bool sP1DelayActive = false;
    static unsigned sP1DownFrames = 0;
    static bool sP1DeadStateSeen = false;
    static bool sP2Terminal = false;
    static bool sP2DelayActive = false;
    static unsigned sP2DownFrames = 0;
    static bool sP2DeadStateSeen = false;

    static uintptr_t GetGameDataHolder(void* actor) {
        uintptr_t player = (uintptr_t)actor;
        if (!IsPtr8(player))
            return 0;
        uintptr_t holder = 0;
        auto makeAccessor = OcoopFn<void (*)(void*, const void*)>(
            PatchOffsets::GameDataHolderAccessorCtor);
        /* PlayerDamageKeeper uses the same proven IUseSceneObjHolder +0x20. */
        makeAccessor(&holder, (const void*)(player + 0x20));
        return IsPtr8(holder) ? holder : 0;
    }

    static int ReadNormalMaxHealth(void* actor) {
        uintptr_t holder = GetGameDataHolder(actor);
        if (!IsPtr8(holder))
            return PATCH_0009_P2_HEALTH_MAX;
        auto getMax = OcoopFn<int (*)(uintptr_t)>(
            PatchOffsets::GameDataNormalMax);
        int maxHealth = getMax(holder);
        if (maxHealth < PATCH_0009_P2_HEALTH_MAX)
            maxHealth = PATCH_0009_P2_HEALTH_MAX;
        if (maxHealth > 6)
            maxHealth = 6;
        return maxHealth;
    }

    static void ResetP2Health(void* actor) {
        sP2NormalMax = ReadNormalMaxHealth(actor);
        sP2MaxHealth = sP2NormalMax;
        sP2Health = sP2MaxHealth;
        sP2HealthValid = true;
#if PATCH_0014_ENABLED
        p2hud::NotifyHealth(sP2Health, sP2MaxHealth, sP2NormalMax);
#endif
    }

    static void ResetSceneHealthState(void* p2) {
#if PATCH_0014_ENABLED
        p2hud::DetachForSceneReset();
#endif
        sP1Terminal = false;
        sP1DelayActive = false;
        sP1DownFrames = 0;
        sP1DeadStateSeen = false;
        sP2Terminal = false;
        sP2DelayActive = false;
        sP2DownFrames = 0;
        sP2DeadStateSeen = false;
        ResetP2Health(p2);
    }

    static void ResetSoloSceneState() {
#if PATCH_0014_ENABLED
        p2hud::DetachForSceneReset();
#endif
        sP2Health = PATCH_0009_P2_HEALTH_MAX;
        sP2MaxHealth = PATCH_0009_P2_HEALTH_MAX;
        sP2HealthValid = false;
        sP1Terminal = false;
        sP1DelayActive = false;
        sP1DownFrames = 0;
        sP1DeadStateSeen = false;
        sP2Terminal = false;
        sP2DelayActive = false;
        sP2DownFrames = 0;
        sP2DeadStateSeen = false;
        Logging.Log("[OCoop] PATCH-0009 solo scene state reset P2-valid=0");
    }

    static void GrantP2LifeUp() {
        if (!sP2HealthValid || sP2Terminal)
            return;
        int oldMax = sP2MaxHealth;
        sP2MaxHealth = sP2NormalMax + ocoop::health::BonusHearts;
        sP2Health = sP2MaxHealth;
        sP2HealthValid = true;
#if PATCH_0014_ENABLED
        p2hud::NotifyHealth(sP2Health, sP2MaxHealth, sP2NormalMax);
#endif
        Logging.Log("[OCoop] PATCH-0009 p2 Life-Up event %d->%d hp=%d",
                    oldMax, sP2MaxHealth, sP2Health);
    }

     
    static void HealP2Full(const char* route, bool touchHud) {
        if (!sP2HealthValid || sP2Terminal)
            return;
        int before = sP2Health;
        sP2Health = sP2MaxHealth;
#if PATCH_0014_ENABLED
        if (touchHud)
            p2hud::NotifyHealth(sP2Health, sP2MaxHealth, sP2NormalMax);
#endif
        Logging.Log("[OCoop] PATCH-0009 moon-heal route=%s p2 %d->%d/%d hud=%d",
                    route, before, sP2Health, sP2MaxHealth, touchHud ? 1 : 0);
    }

    static bool IsP2(void* actor) {
        if (!IsPtr8((uintptr_t)actor))
            return false;
        return players::ActorContext(actor, actor).Slot(players::sQuery.generation) == 1;
    }

    static bool IsP1(void* actor) {
        if (!IsPtr8((uintptr_t)actor))
            return false;
        return players::ActorContext(actor, actor).Slot(players::sQuery.generation) == 0;
    }

    static bool IsTerminalPartner(void* actor) {
        return (sP1Terminal && IsP1(actor)) ||
               (sP2Terminal && IsP2(actor));
    }

#if PATCH_0035_ENABLED && PATCH_0003_ENABLED
    static bool SeedP1DelayedRecoverySafety(void* actor, void* recovery) {
        if (!sP1Terminal || !IsP1(actor) || !IsPtr8((uintptr_t)recovery))
            return false;

        const auto roster = players::RosterAt(actor);
        void* partner = roster.At(roster.PartnerSlot(actor, players::sQuery.generation),
                                   players::sQuery.generation);
        if (!IsPtr8((uintptr_t)partner)) {
            Logging.Log("[OCoop] PATCH-0035 p1 delayed recovery seed pending: no live partner actor=%p",
                        actor);
            return false;
        }
        // A terminal/airborne P2 is not a valid seed for P1's delayed recovery.
        // Leave Odyssey's existing safety point untouched when no safe anchor exists.
        if (sP2Terminal || !bubblesafety::Evaluate(partner).IsSafe()) {
            Logging.Log("[OCoop] P0-RECOVERY p1 seed deferred: partner not grounded or terminal");
            return false;
        }

        auto getTrans =
            OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
        auto getGravity =
            OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetGravity);
        const float* pos = getTrans(partner);
        const float* grav = getGravity((const void*)actor);
        if (pos == nullptr || grav == nullptr)
            return false;

        float up[3] = {-grav[0], -grav[1], -grav[2]};
        float dst[3] = {pos[0] + up[0] * PATCH_0003_POP_UP_OFFSET,
                        pos[1] + up[1] * PATCH_0003_POP_UP_OFFSET,
                        pos[2] + up[2] * PATCH_0003_POP_UP_OFFSET};
        auto setSafetyPoint =
            OcoopFn<void (*)(void*, const void*, const void*, const void*)>(
                PatchOffsets::RecoverySetSafetyPoint);
        setSafetyPoint(recovery, dst, up, nullptr);
        Logging.Log("[OCoop] PATCH-0035 p1 delayed recovery safety seeded actor=%p partner=%p pos=(%.1f,%.1f,%.1f)",
                    actor, partner, pos[0], pos[1], pos[2]);
        return true;
    }
#endif

#if PATCH_0018_ENABLED
    static bool IsP2AtLastPrivateHeart(void* actor) {
        return sP2HealthValid && !sP2Terminal && sP2Health == 1 &&
               IsP2(actor);
    }
#endif

    static bool StartPlayerRecovery(void* actor, const char* reason,
                                    bool restoreGlobalHealth) {
        uintptr_t player = (uintptr_t)actor;
        if (!IsPtr8(player))
            return false;

        auto isNerve = OcoopFn<bool (*)(const void*, const void*)>(PatchOffsets::AlIsNerve);
        const void* nrvAbyss =
            (const void*)exl::util::modules::GetTargetOffset(PatchOffsets::NrvPlayerActorHakoniwaAbyss);
        if (isNerve(actor, nrvAbyss))
            return true;

        uintptr_t recovery = *(uintptr_t*)(player + 0x270);
        auto recoveryIsValid = OcoopFn<bool (*)(void*)>(PatchOffsets::RecoveryIsValid);
        bool recoveryValid = IsPtr8(recovery) && recoveryIsValid((void*)recovery);
#if PATCH_0035_ENABLED && PATCH_0003_ENABLED
        if (!recoveryValid && restoreGlobalHealth &&
            SeedP1DelayedRecoverySafety(actor, (void*)recovery)) {
            recoveryValid = recoveryIsValid((void*)recovery);
        }
#endif
        if (!recoveryValid) {
            Logging.Log("[OCoop] PATCH-0010 p%d recovery skip reason=%s recovery=%p",
                        IsP2(actor) ? 2 : 1, reason, (void*)recovery);
            return false;
        }

        uintptr_t hackCap = *(uintptr_t*)(player + 0x148);
        uintptr_t bindKeeper = *(uintptr_t*)(player + 0x1f0);
        uintptr_t carryKeeper = *(uintptr_t*)(player + 0x1f8);
        uintptr_t equipUser = *(uintptr_t*)(player + 0x200);
        uintptr_t stateAbyss = *(uintptr_t*)(player + 0x3b8);
        if (!IsPtr8(hackCap) || !IsPtr8(bindKeeper) || !IsPtr8(carryKeeper) ||
            !IsPtr8(equipUser) || !IsPtr8(stateAbyss)) {
            Logging.Log("[OCoop] PATCH-0009 p2 recovery bad fields reason=%s cap=%p bind=%p carry=%p equip=%p abyss=%p",
                        reason, (void*)hackCap, (void*)bindKeeper, (void*)carryKeeper,
                        (void*)equipUser, (void*)stateAbyss);
            return false;
        }

        if (restoreGlobalHealth) {
            uintptr_t holder = GetGameDataHolder(actor);
            if (!IsPtr8(holder)) {
                Logging.Log("[OCoop] PATCH-0010 p1 recovery missing gameData actor=%p",
                            actor);
                return false;
            }
            auto recoverMax = OcoopFn<void (*)(const void*)>(
                PatchOffsets::GameDataRecoveryPlayerMaxForSystem);
            recoverMax((const void*)holder);
        }

        auto forceRecovery = OcoopFn<void (*)(void*, void*, void*, void*, void*, void*)>(
            PatchOffsets::PlayerForceRecoveryHelper);
        forceRecovery(actor, (void*)hackCap, (void*)carryKeeper,
                      (void*)bindKeeper, (void*)equipUser, (void*)stateAbyss);
        Logging.Log("[OCoop] PATCH-0010 p%d recovery start reason=%s actor=%p",
                    IsP2(actor) ? 2 : 1, reason, actor);
        return true;
    }

#if PATCH_0010_ENABLED
    static void BeginP1Terminal(void* actor, const char* reason) {
        if (sP1Terminal)
            return;
        sP1Terminal = true;
        sP1DelayActive = false;
        sP1DownFrames = 0;
        sP1DeadStateSeen = false;
        Logging.Log("[OCoop] PATCH-0010 p1 terminal begin reason=%s actor=%p",
                    reason, actor);
    }

    static void BeginP2Terminal(void* actor, const char* reason) {
        if (sP2Terminal)
            return;
        sP2Terminal = true;
        sP2DelayActive = false;
        sP2DownFrames = 0;
        sP2DeadStateSeen = false;
        Logging.Log("[OCoop] PATCH-0010 p2 terminal begin reason=%s actor=%p hp=%d",
                    reason, actor, sP2Health);
    }

#if PATCH_0018_ENABLED
    /* The native pre-movement last-heart branch calls dead(), not
     * damageForce(). Mirror its terminal health transition into the private
     * P2 sidecar before suppressing the shared GameData kill in the existing
     * Patch0009P2Dead trampoline. */
    static void BeginP2TerminalFromDead(void* actor, const char* reason) {
        if (sP2Terminal)
            return;
        if (!sP2HealthValid)
            ResetP2Health(actor);
        int before = sP2Health;
        sP2Health = 0;
#if PATCH_0014_ENABLED
        p2hud::NotifyHealth(sP2Health, sP2MaxHealth, sP2NormalMax);
#endif
        Logging.Log("[OCoop] PATCH-0018 p2 direct-dead hp=%d->0 reason=%s actor=%p",
                    before, reason, actor);
        BeginP2Terminal(actor, reason);
    }
#endif

    static void NoteDeadState(void* state, bool animationEnded) {
        uintptr_t self = (uintptr_t)state;
        void* actor = IsPtr8(self) ? *(void**)(self + 0x18) : nullptr;
        if (sP1Terminal && IsP1(actor)) {
            if (!sP1DeadStateSeen) {
                sP1DeadStateSeen = true;
                Logging.Log("[OCoop] PATCH-0010 p1 native dead-state entered state=%p actor=%p",
                            state, actor);
            }
            if (animationEnded && !sP1DelayActive) {
                sP1DelayActive = true;
                sP1DownFrames = 0;
                Logging.Log("[OCoop] PATCH-0010 p1 native death complete; delayed respawn starts seconds=%.2f frames=%u",
                            ocoop::config::Get().respawnDelaySeconds,
                            ocoop::config::RespawnDelayFrames());
            }
        } else if (sP2Terminal && IsP2(actor)) {
            if (!sP2DeadStateSeen) {
                sP2DeadStateSeen = true;
                Logging.Log("[OCoop] PATCH-0010 p2 native dead-state entered state=%p actor=%p",
                            state, actor);
            }
            if (animationEnded && !sP2DelayActive) {
                sP2DelayActive = true;
                sP2DownFrames = 0;
                Logging.Log("[OCoop] PATCH-0010 p2 native death complete; delayed respawn starts seconds=%.2f frames=%u",
                            ocoop::config::Get().respawnDelaySeconds,
                            ocoop::config::RespawnDelayFrames());
            }
        }
    }

    /* Called from the already-installed per-player control hook. It receives a
     * live actor every call and never keeps a scene heap pointer across frames. */
    static void TickTerminal(void* actor) {
        const unsigned downFrames = ocoop::config::RespawnDelayFrames();
        bool p1 = IsP1(actor);
        bool p2 = !p1 && IsP2(actor);
        if (!p1 && !p2)
            return;
#if OCOOP_GAME == 130
        if (patch0052::IsTwoPlayer() && (p1 ? sP1Terminal : sP2Terminal)) {
            const unsigned generation = players::sQuery.generation;
            const auto inDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
            void* partner = players::ActorAt(actor, p1 ? 1 : 0);
            if (generation != players::sQuery.generation) return;
            const bool selfDemo = inDemo(actor);
            if (generation != players::sQuery.generation) return;
            const bool partnerDemo = partner && inDemo(partner);
            if (generation != players::sQuery.generation) return;
            const bool transition = players::TransitionActive();
            if (ocoop::interaction::RecoveryDeferred(true, true, selfDemo, partnerDemo, transition)) {
                static unsigned reports = 0;
                if (reports < 12 && (ocoop::config::Get().storyOwnershipTrace || ocoop::config::Get().debugMenuEnabled)) {
                    ++reports;
                    Logging.Log("[OCoop] INTERACTION recovery deferred slot=%d demo=%d/%d transition=%d gen=%u",
                                p1 ? 0 : 1, selfDemo, partnerDemo, transition, generation);
                }
                return;
            }
        }
#endif

        if (p1 && sP1Terminal && sP1DelayActive) {
            ++sP1DownFrames;
            if (sP1DownFrames % PATCH_0010_GAME_TICKS_PER_SECOND == 0 &&
                sP1DownFrames < downFrames) {
                Logging.Log("[OCoop] PATCH-0010 p1 delayed respawn %u/%u",
                            sP1DownFrames, downFrames);
            }
            if (sP1DownFrames < downFrames)
                return;
            if (!StartPlayerRecovery(actor, "tunable-delay-respawn", true)) {
                sP1DownFrames = downFrames > PATCH_0010_GAME_TICKS_PER_SECOND
                                    ? downFrames - PATCH_0010_GAME_TICKS_PER_SECOND
                                    : 0;
                Logging.Log("[OCoop] PATCH-0010 p1 delayed respawn retry pending");
                return;
            }
            sP1Terminal = false;
            sP1DelayActive = false;
            sP1DeadStateSeen = false;
            Logging.Log("[OCoop] PATCH-0010 p1 respawn recovery started; native health restored");
            return;
        }

        // A victory transition can preempt the native death animation before
        // its first update. Allow recovery after the normal gameplay delay.
        if (p2 && sP2Terminal && !sP2DeadStateSeen && !sP2DelayActive &&
            !sP1Terminal) {
            auto inDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
            if (inDemo(actor) || ++sP2DownFrames < downFrames)
                return;
            sP2DelayActive = true;
            Logging.Log("[OCoop] P2 recovery after interrupted death entry");
        }

        if (p2 && sP2Terminal && sP2DelayActive) {
            ++sP2DownFrames;
            if (sP2DownFrames % PATCH_0010_GAME_TICKS_PER_SECOND == 0 &&
                sP2DownFrames < downFrames) {
                Logging.Log("[OCoop] PATCH-0010 p2 delayed respawn %u/%u",
                            sP2DownFrames, downFrames);
            }
            if (sP2DownFrames < downFrames)
                return;
            if (!StartPlayerRecovery(actor, "tunable-delay-respawn", false)) {
                sP2DownFrames = downFrames > PATCH_0010_GAME_TICKS_PER_SECOND
                                    ? downFrames - PATCH_0010_GAME_TICKS_PER_SECOND
                                    : 0;
                Logging.Log("[OCoop] PATCH-0010 p2 delayed respawn retry pending");
                return;
            }
            sP2Terminal = false;
            sP2DelayActive = false;
            sP2DeadStateSeen = false;
            ResetP2Health(actor);
            Logging.Log("[OCoop] PATCH-0010 p2 respawn recovery started; health reset=%d max=%d",
                        sP2Health, sP2MaxHealth);
        }
    }
#endif
    /* Reproduces the matching PlayerDamageKeeper local bookkeeping, excluding
     * only its shared GameDataFunction::damagePlayer write. Fields are proven
     * by Ghidra 20260710-082838: actor +0x00, invalid +0x10/+0x14,
     * prevent +0x1c, kids-mode cache +0x24/+0x28/+0x2c. */
    static bool HandleDamage(void* keeper, int damageInvalid, bool force
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_034.inc"
#endif
    ) {
        uintptr_t self = (uintptr_t)keeper;
        if (!IsPtr8(self))
            return false;
        void* actor = *(void**)self;
        const auto context = players::ActorContext(actor, actor);
        const auto effect = ocoop::context::Personal(context, players::sQuery.generation);
        players::TraceContext("damage", context, effect);
        if (effect == ocoop::context::Effect::Skip)
            return true; // native callback belongs to a retired scene
        if (effect != ocoop::context::Effect::PrivateP2)
            return false;

        *(unsigned char*)(self + 0x10) = 1;
        *(int*)(self + 0x14) = damageInvalid;
#if OCOOP_GAME == 130
        auto blocksDamage = OcoopFn<bool (*)(const void*)>(PatchOffsets::DamagePreventionGate);
        if (blocksDamage((const unsigned char*)actor + 0x20))
            return true;
#endif
        if (!force && *(unsigned char*)(self + 0x1c) != 0)
            return true;

        if (!sP2HealthValid)
            ResetP2Health(actor);
        if (sP2Terminal)
            return true;
        int before = sP2Health;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_035.inc"
#endif
        sP2Health = ocoop::health::AfterHit(sP2Health);
        int maximum = ocoop::health::MaxAfterHit(sP2Health, sP2NormalMax, sP2MaxHealth);
        if (maximum != sP2MaxHealth) {
            sP2MaxHealth = maximum;
            Logging.Log("[OCoop] PATCH-0009 p2 bonus tier consumed; max=%d hp=%d",
                        sP2MaxHealth, sP2Health);
        }

        *(int*)(self + 0x24) = sP2Health;
        *(int*)(self + 0x28) = 0;
        if (*(int*)(self + 0x2c) < 120)
            *(int*)(self + 0x2c) = 0;
#if PATCH_0014_ENABLED
        p2hud::NotifyHealth(sP2Health, sP2MaxHealth, sP2NormalMax);
#endif

        Logging.Log("[OCoop] PATCH-0009 p2 %s hp=%d->%d actor=%p",
                    force ? "damageForce" : "damage", before, sP2Health, actor);
        if (sP2Health == 0) {
#if PATCH_0010_ENABLED
            BeginP2Terminal(actor, force ? "damageForce-zero" : "damage-zero");
#else
            if (StartPlayerRecovery(actor, "health-zero", false)) {
                ResetP2Health(actor);
                Logging.Log("[OCoop] PATCH-0009 p2 health reset=%d after recovery start",
                            sP2Health);
            } else {
                /* Keep P2 at one heart if recovery cannot safely start; this
                 * avoids converting an uncertain edge case into global death. */
                sP2Health = 1;
                *(int*)(self + 0x24) = sP2Health;
            }
#endif
        }
        return true;
    }
}
#endif


#if PATCH_0043_ENABLED || PATCH_0044_ENABLED
namespace bubblesafety {
/* A recovery anchor must be both physically safe and outside the private
 * terminal-death lifecycle. The native status query can lag our P1/P2 flags
 * during death transitions; checking both closes that window. */
static bool IsEligibleAnchor(const void* partner) {
    if (!IsPtr8((uintptr_t)partner))
        return false;
#if PATCH_0009_ENABLED && PATCH_0010_ENABLED
    if (patch0009::IsTerminalPartner((void*)partner))
        return false;
#endif
    return Evaluate(partner).IsSafe();
}
}  // namespace bubblesafety
#endif

namespace players {
static Availability ActorStatus(const void* actor, int slot) {
    if (!actor) return Availability::Missing;
    bool initialized = true;
    bool down = OcoopFn<bool (*)(const void*)>(PatchOffsets::ActorIsDead)(actor);
#if PATCH_0009_ENABLED
    if (slot == 0) down = down || patch0009::sP1Terminal;
    if (slot == 1) {
        initialized = patch0009::sP2HealthValid;
        down = down || (initialized &&
            (patch0009::sP2Terminal || patch0009::sP2Health <= 0));
    }
#endif
    return Classify(true, initialized, down);
}
static Availability Status(const void* anchor, int slot) {
    return ActorStatus(ActorAt(anchor, slot), slot);
}
static const char* StatusName(Availability state) {
    switch (state) {
        case Availability::Missing: return "MISSING";
        case Availability::Uninitialized: return "UNINITIALIZED";
        case Availability::Down: return "DOWN";
        case Availability::Active: return "ACTIVE";
    }
    return "UNKNOWN";
}
} // namespace players

#if OCOOP_GAME == 130
namespace uproot {
// Reserve one independently constructed Senobi during placement, on the
// stage heap. The native generator likewise initializes its child, parks it
// with makeActorDead and later calls Senobi::rebirth. No live actor is copied.
static std::atomic<void*> reserve{nullptr};
static std::atomic_flag allocated = ATOMIC_FLAG_INIT;
HOOK_DEFINE_TRAMPOLINE(StageInit) {
    static void Callback(void* scene, const void* info) {
        reserve.store(nullptr, std::memory_order_release);
        allocated.clear(std::memory_order_release);
        Orig(scene, info);
    }
};
HOOK_DEFINE_TRAMPOLINE(Initialize) {
    static void Callback(void* actor, const void* info) {
        Orig(actor, info);
        if (allocated.test_and_set(std::memory_order_acq_rel)) return;
        auto create = OcoopFn<void* (*)(const char*)>(0x460260);
        auto initUnplaced = OcoopFn<void (*)(void*, const void*)>(0x661240);
        void* spare = create("Senobi");
        if (!spare) return;
        // Mirror SenobiGeneratePoint::init's child (no placement respawner).
        *reinterpret_cast<unsigned char*>((uintptr_t)spare + 0x144) = 0;
        initUnplaced(spare, info);
        OcoopFn<void (*)(void*)>(0x163bd0)(spare);
        reserve.store(spare, std::memory_order_release);
    }
};
static void Summon(const players::CaptureView& source, void* recipient) {
    void* spare = reserve.load(std::memory_order_acquire);
    if (!spare || !source.controlled || !source.sensor || source.controlled == spare) return;
    const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
    // Match the actual Uproot vtable from its native actor factory.
    if (*static_cast<const uintptr_t*>(source.controlled) != base + 0x11ecdf0) return;
    auto sceneInfo = OcoopFn<const void* (*)(const void*)>(PatchOffsets::AlGetActorSceneInfo);
    const auto* recipientScene = static_cast<const unsigned char*>(sceneInfo(recipient));
    const auto* spareScene = static_cast<const unsigned char*>(sceneInfo(spare));
    if (!recipientScene || !spareScene ||
        *reinterpret_cast<const void* const*>(recipientScene + 0x58) !=
        *reinterpret_cast<const void* const*>(spareScene + 0x58)) return;
    const float* pos = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans)(recipient);
    const float* rotation = OcoopFn<const float* (*)(const void*)>(0x66dc00)(recipient);
    if (!pos || !rotation) return;
    if (OcoopFn<bool (*)(const void*)>(PatchOffsets::ActorIsDead)(spare)) {
        OcoopFn<void (*)(void*, const float*, const float*)>(0x1646b0)(spare, pos, rotation);
    } else {
        // Reuse the spare after release. Both live capture keepers are checked
        // at the caller before a spare can move.
        OcoopFn<void (*)(void*, const float*)>(PatchOffsets::AlSetTrans)(spare, pos);
    }
    Logging.Log("[OCoop] Uproot summoned for independent capture");
}
} // namespace uproot

namespace partywarp {
// Native BindInit commits one rider. Give the partner time to join before
// advancing either the entrance nerve or its single-rider puppet controller.
static void* entrance = nullptr;
static void* controller = nullptr;
static ocoop::transition::Engine engine{};
static bool stageRequestSeen = false;
using ocoop::transition::Phase;
using ocoop::transition::Result;
static std::atomic<void*> waitingEntrance{nullptr}, waitingController{nullptr};
static void ClearWait() {
    waitingEntrance.store(nullptr, std::memory_order_release);
    waitingController.store(nullptr, std::memory_order_release);
}
static void Reset(Result why) {
    ClearWait();
    entrance = controller = nullptr;
    engine.Clear(why);
    if (why == Result::SceneReset) stageRequestSeen = false;
}
static bool Current() { return engine.Active(players::sQuery.generation); }
static bool Join(void* actor, int slot) {
    return actor == entrance && engine.Join(players::sQuery.generation, slot);
}
static void Start(void* actor, int slot, bool pipe) {
    if (slot < 0 || slot > 1 || Current() || players::MetroActive() || stageRequestSeen || !patch0052::IsTwoPlayer()) return;
    if (pipe) {
        // Preserve independent native 2D valve behavior.
        const auto src = *reinterpret_cast<const uintptr_t*>((uintptr_t)actor + 0x118);
        const auto dst = *reinterpret_cast<const uintptr_t*>((uintptr_t)actor + 0x110);
        if (!IsPtr8(src) || !IsPtr8(dst)) return;
        const auto info = *reinterpret_cast<const uintptr_t*>(dst + 0x118);
        if (!IsPtr8(info) || *reinterpret_cast<const int*>(src + 12) != 0 ||
            *reinterpret_cast<const int*>(info + 12) != 0) return;
    }
    void* nativeController = *reinterpret_cast<void**>((uintptr_t)actor + (pipe ? 0x120 : 0x108));
    if (!IsPtr8((uintptr_t)nativeController) ||
        players::Status(actor, 1-slot) != players::Availability::Active ||
        !engine.Start(players::sQuery.generation, slot, true)) return;
    entrance = actor;
    controller = nativeController;
    waitingController.store(controller, std::memory_order_release);
    waitingEntrance.store(entrance, std::memory_order_release);
    Logging.Log("[OCoop] TRANSITION start rider=%d pipe=%d gen=%u", slot, pipe, engine.generation);
}
static void ObserveStage(bool requested) {
    if (requested && patch0052::IsTwoPlayer()) {
        if (!stageRequestSeen) {
            Reset(Result::None);
            stageRequestSeen = true;
            engine.ObserveStage(players::sQuery.generation, true, true);
            Logging.Log("[OCoop] TRANSITION native stage requested gen=%u", players::sQuery.generation);
        }
    } else {
        stageRequestSeen = false;
        if (engine.phase == Phase::StageRequested) Reset(Result::Invalid);
    }
}
static void Watchdog() {
    const auto result = engine.Watchdog(players::sQuery.generation);
    if (result == Result::Timeout) {
        Logging.Log("[OCoop] TRANSITION watchdog expired; releasing mod coordination only");
        Reset(result);
    }
}
static bool Place(void* rider, void* follower) {
    if (!rider || !follower || players::CaptureOf(follower).sensor) return false;
    const auto* pos = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans)(rider);
    if (!pos) return false;
    OcoopFn<void (*)(void*, const float*)>(PatchOffsets::AlSetTrans)(follower, pos);
    return true;
}
HOOK_DEFINE_TRAMPOLINE(UpdateNerve) {
    static void Callback(void* keeper) {
        void* host = *static_cast<void**>(keeper);
        if ((host == waitingEntrance.load(std::memory_order_acquire) ||
             host == waitingController.load(std::memory_order_acquire)) &&
            host && Current() && engine.phase == Phase::Joining) {
            if (host == controller) return;
            if (host == entrance) {
                if (!engine.TickEntrance(players::sQuery.generation)) return;
                ClearWait();
                void* follower = players::ActorAt(host, 1-engine.rider);
                if (players::ActorStatus(follower, 1-engine.rider) == players::Availability::Active)
                    Place(players::ActorAt(host, engine.rider), follower);
                Logging.Log("[OCoop] TRANSITION native release rider=%d", engine.rider);
            }
        }
        Orig(keeper);
    }
};
static bool Control(int slot, void* self, void* partner) {
    if (players::MetroActive()) return true;
    if (!Current()) return false;
    if (!patch0052::IsTwoPlayer()) { Reset(Result::Invalid); return false; }
    if (engine.phase == Phase::StageRequested) return true;
    // Keep the native rider in control; the free actor observes bind release.
    if (slot == engine.rider) return true;
    const int rider = engine.rider;
    const bool valid = players::ActorStatus(self, slot) == players::Availability::Active &&
        players::ActorStatus(partner, rider) == players::Availability::Active;
    bool bound = false;
    if (valid) {
        const auto keeper = *reinterpret_cast<const uintptr_t*>((uintptr_t)partner + 0x1f0);
        bound = IsPtr8(keeper) && *reinterpret_cast<const void* const*>(keeper + 8);
    }
    const auto result = engine.Tick(players::sQuery.generation, valid, bound);
    if (result != Result::None) {
        if (result == Result::Exit) Place(partner, self);
        Logging.Log("[OCoop] TRANSITION end rider=%d result=%u", rider, static_cast<unsigned>(result));
        Reset(result);
    }
    return Current() || result == Result::Exit;
}
} // namespace partywarp
namespace players {
static void ResetTransition() { partywarp::Reset(ocoop::transition::Result::SceneReset); }
static bool TransitionActive() { return partywarp::Current() || MetroActive(); }
}

// The native carry controller calls calcPlayerHoldMtx with the sender
// sensor retained by its accepted hold message. Its nested calcPlayerHoldPos
// uses the same holder, including on the last pose before release.
HOOK_DEFINE_TRAMPOLINE(CarryPose) {
    static void Callback(void* matrix, const void* sensor) {
        if (!patch0052::IsTwoPlayer() || !IsPtr8((uintptr_t)sensor)) { const players::QueryScope native(players::sQuery, {}); Orig(matrix, sensor); return; }
        const unsigned generation = players::sQuery.generation;
        const void* host = OcoopFn<const void* (*)(const void*)>(PatchOffsets::AlGetSensorHost)(sensor);
        if (!IsPtr8((uintptr_t)host) || generation != players::sQuery.generation) { const players::QueryScope native(players::sQuery, {}); Orig(matrix, sensor); return; }
        const auto context = players::ActorContext(host, host);
        const auto frame = players::FrameFor(host, context);
        if (!frame.holder || !context.Current(players::sQuery.generation)) { const players::QueryScope native(players::sQuery, {}); Orig(matrix, sensor); return; }
        const players::EventScope event(players::sEvent, players::sQuery.generation,
            ocoop::context::Event(context, players::EventKind::Carry));
        const players::QueryScope scope(players::sQuery, frame);
        static unsigned reports = 0;
        if (reports++ < 12) Logging.Log("[OCoop] INTERACTION carry pose P2 gen=%u", generation);
        Orig(matrix, sensor);
    }
};

// Native shared sunglasses visibility predicate. Its two slot-zero actor
// lookups tail-call the existing scoped PlayerHolder trampoline. Only the
// verified direct callers are patched; no new capture-state writes or hooks.
struct SharedSunglasses {
    static constexpr uintptr_t kPredicate = 0x514ae0;
    static bool Callback(const void* anchor) {
        auto native = OcoopFn<bool (*)(const void*)>(kPredicate);
        const unsigned generation = players::sQuery.generation;
        const players::QueryScope raw(players::sQuery, {});
        if (native(anchor)) return true;
        if (generation != players::sQuery.generation ||
            !patch0052::IsTwoPlayer() || !IsPtr8((uintptr_t)anchor) ||
            players::Status(anchor, 1) != players::Availability::Active) return false;
        const auto frame = players::FrameFor(anchor, 1);
        if (!frame.holder || generation != players::sQuery.generation) return false;
        const players::QueryScope select(players::sQuery, frame);
        const bool visible = native(anchor);
        if (generation != players::sQuery.generation) return false;
        if (visible) {
            static unsigned logged = 0;
            if (logged++ < 16)
                Logging.Log("[OCoop] SUNGLASSES reveal by P2 generation=%u", generation);
        }
        return visible;
    }
    static void Install() {
        constexpr uintptr_t sites[] = {
            0x1a1d5c, 0x1a2018, 0x1f8c10, 0x1f8cb0, 0x2280e4,
            0x284878, 0x284908, 0x284a24, 0x284bd0, 0x284ca8,
            0x284cf4, 0x284ec8, 0x284fe8, 0x285118, 0x285184, 0x47338c
        };
        const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const intptr_t target = reinterpret_cast<intptr_t>(&Callback);
        auto matches = [base](uintptr_t pc, uintptr_t expected) {
            const auto word = *reinterpret_cast<const uint32_t*>(base + pc);
            return ocoop::wardrobe::IsDirectCall(word) &&
                   ocoop::wardrobe::BranchTargets(word, pc, expected);
        };
        if (!matches(0x514af4, PatchOffsets::AlGetPlayerActor) ||
            !matches(0x514b2c, PatchOffsets::AlGetPlayerActor)) {
            Logging.Log("[OCoop] SUNGLASSES predicate mismatch; native retained");
            return;
        }
        for (const auto pc : sites) {
            const intptr_t delta = target - intptr_t(base + pc);
            if (!matches(pc, kPredicate) || delta < -(1 << 27) ||
                delta >= (1 << 27) || (delta & 3)) {
                Logging.Log("[OCoop] SUNGLASSES callsite mismatch; native retained");
                return;
            }
        }
        for (const auto pc : sites) {
            exl::patch::CodePatcher patch(pc);
            patch.BranchLinkInstRel(target - intptr_t(base + pc));
        }
        Logging.Log("[OCoop] SUNGLASSES shared visibility candidate installed");
    }
};

namespace airbubble {
static ocoop::air_bubble::PendingPickups<128> sPending;

static bool IsCollecting(const void* bubble) {
    auto isNerve = OcoopFn<bool (*)(const void*, const void*)>(PatchOffsets::AlIsNerve);
    return isNerve(bubble, OcoopFn<const void*>(PatchOffsets::AirBubbleCollectNerveA)) ||
           isNerve(bubble, OcoopFn<const void*>(PatchOffsets::AirBubbleCollectNerveB));
}

HOOK_DEFINE_TRAMPOLINE(Receive) {
    static bool Callback(void* bubble, const void* msg, void* other, void* self) {
        if (!IsPtr8((uintptr_t)bubble) || IsCollecting(bubble))
            return Orig(bubble, msg, other, self);

        const auto context = players::SenderContext(bubble, other);
        const unsigned generation = context.generation;
        if (generation != players::sQuery.generation) return false;
        // Reused bubble actors must not retain a collector from a previous spawn.
        sPending.Forget(bubble, generation);
        const bool accepted = Orig(bubble, msg, other, self);
        // The native message handler only changes nerve. Both collection
        // nerves invoke the refill helper on a subsequent frame.
        if (generation == players::sQuery.generation && IsCollecting(bubble)) {
            const auto owner = context.owner;
            if (sPending.RememberAccepted(bubble, context))
                Logging.Log("[OCoop] AIR BUBBLE accepted collector slot+1=%d item=%p",
                            owner.slot + 1, bubble);
            else
                Logging.Log("[OCoop] AIR BUBBLE unresolved collector=%d item=%p",
                            owner.slot, bubble);
        }
        return accepted;
    }
};

HOOK_DEFINE_TRAMPOLINE(RecoverOxygen) {
    static void Callback(const void* bubble) {
        const auto caller = (uintptr_t)__builtin_return_address(0);
        if (caller != (uintptr_t)exl::util::modules::GetTargetOffset(
                          PatchOffsets::AirBubbleOxygenReturnA) &&
            caller != (uintptr_t)exl::util::modules::GetTargetOffset(
                          PatchOffsets::AirBubbleOxygenReturnB)) {
            Orig(bubble);
            return;
        }
        const unsigned generation = players::sQuery.generation;
        bool accepted = false;
        const auto context = sPending.TakeContext(bubble, generation, &accepted);
        const bool coop = patch0052::IsTwoPlayer();
        if (generation != players::sQuery.generation) return;
        const auto effect = ocoop::context::Oxygen(context, generation, coop, accepted);
        players::TraceContext("oxygen", context, effect);
        if (effect == ocoop::context::Effect::Native) {
            Orig(bubble);
            return;
        }
        if (effect != ocoop::context::Effect::Shared) {
            Logging.Log("[OCoop] AIR BUBBLE refill skipped: stale or missing award");
            return;
        }
        unsigned mask = 0;
        // Resolve each recipient afresh; no resurrection or stale actor writes.
        for (int slot = 0; slot < 2; ++slot) {
            if (generation != players::sQuery.generation) break;
            void* recipient = players::ActorAt(bubble, slot);
            if (generation != players::sQuery.generation ||
                !ocoop::context::OxygenEligible(players::ActorStatus(recipient, slot)) ||
                generation != players::sQuery.generation) continue;
            const uintptr_t actor = (uintptr_t)recipient;
            const uintptr_t vtable = *reinterpret_cast<const uintptr_t*>(actor);
            if (!IsPtr8(vtable)) continue;
            auto getPlayerInfo = *reinterpret_cast<void* (**)(uintptr_t)>(vtable + 0x1a8);
            const uintptr_t info = (uintptr_t)getPlayerInfo(actor);
            if (!IsPtr8(info) || generation != players::sQuery.generation) continue;
            void* oxygen = *reinterpret_cast<void**>(info + 0x8);
            if (!IsPtr8((uintptr_t)oxygen)) continue;
            OcoopFn<void (*)(void*)>(PatchOffsets::PlayerOxygenReset)(oxygen);
            mask |= 1u << slot;
        }
        Logging.Log("[OCoop] AIR BUBBLE shared refill collector=%d recipients=%u generation=%u",
                    context.Slot(generation), mask, generation);
    }
};

static void Install() {
    using namespace PatchOffsets;
    const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
    const auto word = [base](uintptr_t pc) { return *reinterpret_cast<const uint32_t*>(base + pc); };
    const auto calls = [&](uintptr_t pc, uintptr_t target) {
        return ocoop::wardrobe::IsDirectCall(word(pc)) &&
            ocoop::wardrobe::BranchTargets(word(pc), pc, target);
    };
    // Verify the receive entry, both nerve transitions, both delayed callers,
    // and the native oxygen helper's lookup, field access, and reset branch.
    if (word(AirBubbleReceiveMsg) != 0xa9be4ff4u ||
        word(RsRecoveryPlayerOxygen) != 0xa9bf7bfdu ||
        !calls(0x1eaad4, AlSetNerve) || !calls(0x1eab48, AlSetNerve) ||
        !calls(AirBubbleOxygenReturnA - 4, RsRecoveryPlayerOxygen) ||
        !calls(AirBubbleOxygenReturnB - 4, RsRecoveryPlayerOxygen) ||
        !calls(0x515f2c, AlGetPlayerActor) ||
        word(0x515f34) != 0xf940d508u ||
        word(0x515f40) != 0xf9400400u ||
        !ocoop::wardrobe::BranchTargets(word(0x515f4c), 0x515f4c, PlayerOxygenReset)) {
        Logging.Log("[OCoop] AIR BUBBLE adapter skipped: executable mismatch");
        return;
    }
    Receive::InstallAtOffset(AirBubbleReceiveMsg);
    RecoverOxygen::InstallAtOffset(RsRecoveryPlayerOxygen);
    Logging.Log("[OCoop] AIR BUBBLE shared oxygen refill installed");
}
} // namespace airbubble
#endif

/* Developer P0 Test Lab. Separate scene-owned layout using the existing
 * custom scoreboard asset to avoid bundling proprietary game UI. All actions
 * are gated behind debug.menu.enabled=1 and only run from P1 control(). */
namespace p0debug {
using ocoop::p0lab::Menu;
using ocoop::p0lab::Command;
static Menu sMenu{};
static void* sHud = nullptr;
static void* sOwner = nullptr;
static bool sHiddenBySceneEnd = false;
struct Vec2 { float x, y; };
struct Anchor {
    bool valid = false;
    float pos[2][3] = {};
};
static Anchor sAnchors[ocoop::p0lab::kAnchorCount] = {};
static const char* kNames[ocoop::p0lab::kMenuCount] = {
    "METRO BOSS", "LAKE PAINT", "P2 LAVA 1HP", "DOUBLE FALL", "PLAYER CONTEXT", "RELOAD CHECK", "TRANSITION CHECK", "INTERACTION CHECK", "METRO CHECK"
};
static const int kIssue[ocoop::p0lab::kMenuCount] = {2, 3, 4, 5, 0, 0, 0, 0, 2};
static const char* sMessage = "UP NEXT, A ARM";
static char16_t sNameText[48] = {};
static char16_t sMsgText[48] = {};
static char16_t sIssueText[12] = {};

static void ToUtf16(char16_t* out, unsigned cap, const char* str) {
    if (!out || cap == 0) return;
    unsigned idx = 0;
    while (str && str[idx] && idx + 1 < cap) {
        out[idx] = static_cast<unsigned char>(str[idx]);
        ++idx;
    }
    out[idx] = 0;
}
static void SetText(const char* pane, const char16_t* value) {
    if (!IsPtr8((uintptr_t)sHud)) return;
    auto set = OcoopFn<void (*)(void*, const char*, const char16_t*)>(
        PatchOffsets::LayoutSetPaneString);
    set((void*)((uintptr_t)sHud + 0x08), pane, value);
}
static void SetTextPair(const char* a, const char* b, const char16_t* value) {
    SetText(a, value); SetText(b, value);
}
static void Render() {
    if (!IsPtr8((uintptr_t)sHud) || !sMenu.visible) return;
    ToUtf16(sNameText, 48, kNames[sMenu.selected]);
    ToUtf16(sMsgText, 48, sMenu.armed ? "A CONFIRM!" : sMessage);
    if (sMenu.selected >= ocoop::p0lab::kContextCheck)
        ToUtf16(sIssueText, 12, "CORE");
    else {
        sIssueText[0] = u'#';
        sIssueText[1] = u'0' + kIssue[sMenu.selected];
        sIssueText[2] = 0;
    }
    SetTextPair("LblPlayer1", "LblPlayer1Sh", u"P0 TEST LAB");
    SetTextPair("LblPlayer2", "LblPlayer2Sh", sIssueText);
    SetTextPair("CoinP1", "CoinP1Sh", sNameText);
    SetTextPair("CoinP2", "CoinP2Sh", sMsgText);
}
static void HideDecorations() {
    if (!IsPtr8((uintptr_t)sHud)) return;
    auto hide = OcoopFn<void (*)(void*, const char*)>(PatchOffsets::LayoutHidePane);
    void* layout = (void*)((uintptr_t)sHud + 0x08);
    const char* panes[] = {
        "IconGoldCoin", "IconPurpleCoin", "IconP1Coin", "IconP2Coin",
        "IconMoonTotal", "MoonP1_1", "MoonP1_2", "MoonP1_3", "MoonP1_4", "MoonP1_5",
        "MoonP2_1", "MoonP2_2", "MoonP2_3", "MoonP2_4", "MoonP2_5"
    };
    for (const char* pane : panes) hide(layout, pane);
}
static void Create(void* owner, const void* initInfo) {
    // The previous StageScene may have been destroyed without a layout end;
    // never retain its layout pointer or scene-local markers across rebuilds.
    DetachForSceneReset();
    if (!ocoop::config::Get().debugMenuEnabled ||
        !IsPtr8((uintptr_t)owner) || !IsPtr8((uintptr_t)initInfo))
        return;
    sMenu = {};
    for (auto& anchor : sAnchors) anchor.valid = false;
    sMessage = "UP NEXT, A ARM";
    sOwner = owner;
    sHud = ::operator new(0x130);
    if (!IsPtr8((uintptr_t)sHud)) { sOwner = nullptr; return; }
    auto ctor = OcoopFn<void (*)(void*, const char*)>(PatchOffsets::LayoutActorCtor);
    auto init = OcoopFn<void (*)(void*, const void*, const char*, const char*)>(
        PatchOffsets::LayoutActorInit);
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::LayoutActorAppear);
    auto setPaneTrans = OcoopFn<void (*)(void*, const char*, const Vec2&)>(
        PatchOffsets::LayoutSetPaneLocalTrans2);
    ctor(sHud, "[OCoop] Developer P0 Test Lab");
    init(sHud, initInfo, "OCoopScoreBoard", nullptr);
    const Vec2 pos = {-340.0f, -160.0f};
    setPaneTrans((void*)((uintptr_t)sHud + 0x08), "All", pos);
    HideDecorations();
    Render();
    appear(sHud);
    sHiddenBySceneEnd = false;
    Logging.Log("[OCoop] P0-LAB created. One-scene checkpoint menu: UP cycle, A twice execute, MINUS toggle.");
}
static void DetachForSceneReset() {
    sMenu.armed = false;
    sOwner = nullptr; sHud = nullptr;
    sHiddenBySceneEnd = false;
    for (auto& anchor : sAnchors) anchor.valid = false;
}
static void End(void* owner) {
    if (owner != sOwner) return;
    if (IsPtr8((uintptr_t)sHud)) {
        auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::AlLayoutActorKill);
        kill(sHud);
    }
    sHiddenBySceneEnd = true;
}
static void OnLayoutStart(void* owner) {
    if (owner != sOwner || !IsPtr8((uintptr_t)sHud) || !sHiddenBySceneEnd) return;
    auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::LayoutActorAppear);
    if (sMenu.visible) appear(sHud);
    sHiddenBySceneEnd = false;
    Render();
}
static bool InterceptMapOpen() {
    return ocoop::config::Get().debugMenuEnabled && IsPtr8((uintptr_t)sHud);
}
static bool ResolvePlayers(void* self, void** p1, void** p2) {
    if (!IsPtr8((uintptr_t)self)) return false;
    const auto roster = players::RosterAt(self, 2);
    *p1 = roster.At(0, players::sQuery.generation);
    *p2 = roster.At(1, players::sQuery.generation);
    return IsPtr8((uintptr_t)*p1) && IsPtr8((uintptr_t)*p2) && *p1 == self;
}
static bool SafeToMove(void* p1, void* p2) {
    if (!IsPtr8((uintptr_t)p1) || !IsPtr8((uintptr_t)p2)) return false;
    if (patch0009::sP1Terminal || patch0009::sP2Terminal) return false;
    return bubblesafety::Evaluate(p1).IsSafe() &&
           bubblesafety::Evaluate(p2).IsSafe();
}
static void SetupHealthP2() {
    if (patch0009::sP2Terminal || !patch0009::sP2HealthValid) {
        sMessage = "P2 TERMINAL";
        return;
    }
    patch0009::sP2Health = 1;
    p2hud::NotifyHealth(1, patch0009::sP2MaxHealth, patch0009::sP2NormalMax);
    sMessage = "P2 HP IS 1";
    Logging.Log("[OCoop] P0-LAB issue=%d P2 private health prepared 1/%d",
                kIssue[sMenu.selected], patch0009::sP2MaxHealth);
}
static void Execute(void* p1, void* p2) {
    if (sMenu.selected == ocoop::p0lab::kMetroCheck) {
        const bool ok = ocoop::metro::CheckPolicy();
#if OCOOP_GAME == 130
        const bool active = players::MetroActive();
        sMessage = active ? "METRO VICTORY ACTIVE" : (ok ? "METRO POLICY PASS" : "METRO POLICY FAIL");
        Logging.Log("[OCoop] P0-LAB METRO policy=%d active=%d phase=%u ticks=%u gen=%u",
                    ok, active, static_cast<unsigned>(players::sMetro.phase),
                    players::sMetro.ticks, players::sQuery.generation);
#else
        sMessage = ok ? "POLICY PASS (HOST ONLY)" : "METRO POLICY FAIL";
#endif
        return;
    }
    if (sMenu.selected == ocoop::p0lab::kInteractionCheck) {
        const unsigned generation = players::sQuery.generation;
        const auto demo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
        const bool firstDemo = demo(p1);
        const bool secondDemo = generation == players::sQuery.generation && demo(p2);
        const bool ok = ocoop::interaction::CheckPolicy() && generation == players::sQuery.generation;
        sMessage = ok ? "INTERACTION PASS" : "INTERACTION FAIL";
        Logging.Log("[OCoop] P0-LAB INTERACTION policy=%d demo=%d/%d terminal=%d/%d gen=%u",
                    ok, firstDemo, secondDemo, patch0009::sP1Terminal, patch0009::sP2Terminal, generation);
        return;
    }
    if (sMenu.selected == ocoop::p0lab::kTransitionCheck) {
        const bool ok = ocoop::transition::CheckPolicy();
#if OCOOP_GAME == 130
        const bool busy = partywarp::Current();
        Logging.Log("[OCoop] P0-LAB TRANSITION policy=%d active=%d phase=%u last=%u gen=%u",
                    ok, busy, static_cast<unsigned>(partywarp::engine.phase),
                    static_cast<unsigned>(partywarp::engine.last), players::sQuery.generation);
        sMessage = busy ? "TRANSITION ACTIVE" : (ok ? "TRANSITION PASS" : "TRANSITION FAIL");
#else
        sMessage = ok ? "POLICY PASS (HOST ONLY)" : "TRANSITION FAIL";
#endif
        return;
    }
#if OCOOP_GAME == 130
    if (players::TransitionActive()) { sMessage = "TRANSITION ACTIVE"; return; }
#endif
    if (sMenu.selected == ocoop::p0lab::kReloadCheck) {
        // Read-only preflight. Native same-stage reload remains disabled
        // until the previously failing scene teardown path is reproduced.
        const unsigned generation = players::sQuery.generation;
        const bool coop = patch0052::IsTwoPlayer();
        const bool safe = SafeToMove(p1, p2);
        const bool saveIdle = OcoopFn<bool (*)()>(PatchOffsets::AlIsDoneSaveDataSequence)();
        const bool pending = patch0052::sKillPending;
        const bool ready = ocoop::p0lab::ReloadReady(generation, players::sQuery.generation,
                                                   coop, safe, saveIdle, pending);
        sMessage = ready ? "PREFLIGHT PASS (NO RELOAD)" : "PREFLIGHT BLOCKED";
        Logging.Log("[OCoop] P0-LAB reload preflight=%d coop=%d safe=%d saveIdle=%d pending=%d generation=%u",
                    ready, coop, safe, saveIdle, pending, generation);
        return;
    }
    if (sMenu.selected == ocoop::p0lab::kContextCheck) {
        const unsigned generation = players::sQuery.generation;
        const auto first = players::ActorContext(p1, p1);
        const auto second = players::ActorContext(p1, p2);
        const auto reverse = players::ActorContext(p2, p1);
        const auto p1Status = players::Status(p1, 0);
        const auto p2Status = players::Status(p1, 1);
        const auto roster = players::RosterAt(p1, 2);
        const auto ports = players::ControllerPorts();
        const auto one = players::CaptureOf(p1);
        const auto two = players::CaptureOf(p2);
        const bool partnerOk = roster.PartnerSlot(p1, generation) == 1 &&
                               roster.PartnerSlot(p2, generation) == 0;
        const bool portOk = ports.Distinct(generation) &&
                            ports.Resolve(ports.first, generation).Slot(generation) == 0 &&
                            ports.Resolve(ports.second, generation).Slot(generation) == 1;
        const bool aliasOk = (!one.controlled || one.controlled != two.controlled) &&
                             (!one.cap || one.cap != two.cap);
        const bool ok = generation == players::sQuery.generation &&
            first.Slot(generation) == 0 && second.Slot(generation) == 1 &&
            reverse.Slot(generation) == 0 && p1 != p2 && partnerOk && portOk && aliasOk &&
            p1Status == players::Availability::Active &&
            p2Status == players::Availability::Active &&
            ocoop::context::CheckPolicy() && ocoop::warp::CheckJoinWindow();
        Logging.Log("[OCoop] P0-LAB RESOLVER partners=%d ports=%d aliases=%d captures=%d/%d gen=%u",
                    partnerOk, portOk, aliasOk, one.sensor != 0, two.sensor != 0, generation);
        sMessage = ok ? "CONTEXT PASS" : "CONTEXT FAIL";
        Logging.Log("[OCoop] P0-LAB CONTEXT %s generation=%u slots=%d/%d/%d states=%s/%s",
                    ok ? "PASS" : "FAIL", generation, first.Slot(generation),
                    second.Slot(generation), reverse.Slot(generation),
                    players::StatusName(p1Status), players::StatusName(p2Status));
        return;
    }
    if (!SafeToMove(p1, p2)) {
        sMessage = "NEED SAFE GROUND";
        Logging.Log("[OCoop] P0-LAB action blocked: player ungrounded/captured/terminal");
        return;
    }
    const unsigned idx = sMenu.selected;
    if (!ocoop::p0lab::UsesAnchor(idx)) return;
    auto getTrans = OcoopFn<const float* (*)(const void*)>(
        PatchOffsets::AlGetTrans);
    auto setTrans = OcoopFn<void (*)(void*, const float*)>(
        PatchOffsets::AlSetTrans);
    Anchor& a = sAnchors[idx];
    if (!a.valid) {
        const float* p[2] = {getTrans(p1), getTrans(p2)};
        if (!p[0] || !p[1]) { sMessage = "INVALID POSITION"; return; }
        for (int n = 0; n < 2; ++n)
            for (int d = 0; d < 3; ++d)
                a.pos[n][d] = p[n][d];
        a.valid = true;
        sMessage = "MARKED - A REPLAY";
    } else {
        // Same-scene only; no persistent pointers and no save/quest mutation.
        setTrans(p1, a.pos[0]);
        setTrans(p2, a.pos[1]);
        sMessage = "POSITION REPLAY";
    }
    if (idx >= 2) SetupHealthP2();
    Logging.Log("[OCoop] P0-LAB issue=%d %s p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                kIssue[idx], a.valid ? "mark/replay" : "rejected",
                a.pos[0][0], a.pos[0][1], a.pos[0][2],
                a.pos[1][0], a.pos[1][1], a.pos[1][2]);
}
static void Tick(void* actor) {
    if (!ocoop::config::Get().debugMenuEnabled ||
        !IsPtr8((uintptr_t)sHud) || !IsPtr8((uintptr_t)actor)) return;
    void* p1 = nullptr;
    void* p2 = nullptr;
    if (!ResolvePlayers(actor, &p1, &p2)) return;
    const int port = players::ControllerPort(0);
    if (port < 0) return;
    auto minus = OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadTriggerMinus);
    auto up = OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadTriggerUp);
    auto decide = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsTriggerUiDecide);
    const bool toggle = minus(port);
    if (toggle) {
        ocoop::p0lab::Apply(sMenu, Command::Toggle);
        if (sMenu.visible) {
            const int p2Port = players::ControllerPort(1);
            auto connected = OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected);
            Logging.Log("[OCoop] OWNER generation=%u P1=%s port=%d connected=%d P2=%s port=%d connected=%d distinct=%d",
                        players::sQuery.generation, players::StatusName(players::Status(p1, 0)),
                        port, static_cast<int>(connected(port)),
                        players::StatusName(players::Status(p1, 1)), p2Port,
                        static_cast<int>(p2Port >= 0 && connected(p2Port)),
                        static_cast<int>(p2Port >= 0 && port != p2Port));
            auto appear = OcoopFn<void (*)(void*)>(PatchOffsets::LayoutActorAppear);
            appear(sHud);
            sMessage = "UP NEXT, A ARM";
        } else {
            auto kill = OcoopFn<void (*)(void*)>(PatchOffsets::AlLayoutActorKill);
            kill(sHud);
        }
        Render();
        return;
    }
    if (!sMenu.visible) return;
    if (up(port)) {
        ocoop::p0lab::Apply(sMenu, Command::Next);
        sMessage = !ocoop::p0lab::UsesAnchor(sMenu.selected) ? "A RUN CHECK" :
            (sAnchors[sMenu.selected].valid ? "A REPLAY" : "A MARK");
        Render();
    } else if (decide((const void*)((uintptr_t)p1 + 0x20))) {
        if (ocoop::p0lab::Apply(sMenu, Command::Confirm).execute)
            Execute(p1, p2);
        Render();
    }
}
} // namespace p0debug

/* char* fields need no alignment; statically known to be C strings
 * (rs::getInitPlayerModelName / getInitCapTypeName read them as such). */
static bool IsStrPtr(uintptr_t p) {
    return p > 0x10000 && p < 0x8000000000UL;
}

#if OCOOP_GAME == 130
namespace pylon {
// The wire owns its native stage request. The area filter, and later the
// stage poll that saves the traveling capture, both query holder index zero.
static bool sLoggedDeathAreaProtection = false;
static bool sLoggedPreMovementProtection = false;
static unsigned sAbyssTraceCount = 0;
static struct {
    const void* gameData;
    const void* playerHolder;
    const void* rider;
    players::PlayerContext context;
} sPendingExit{};

static void Reset() {
    sPendingExit = {};
    sLoggedDeathAreaProtection = false;
    sLoggedPreMovementProtection = false;
    sAbyssTraceCount = 0;
}

class ScopedRiderLookup {
public:
    explicit ScopedRiderLookup(const void* holder)
        : mScope(players::sQuery, {holder, 1, false, nullptr}) {}

private:
    players::QueryScope mScope;
};

static const void* CapturedWireFromKeeper(uintptr_t keeper) {
    const auto capture = players::CaptureFromKeeper(keeper);
    const uintptr_t actor = (uintptr_t)capture.controlled;
    if (!actor)
        return nullptr;
    const auto vtableSymbol =
        *OcoopFn<const uintptr_t*>(PatchOffsets::ElectricWireVtableGotSlot);
    if (!IsPtr8(vtableSymbol) || *reinterpret_cast<const uintptr_t*>(actor) != vtableSymbol + 0x18)
        return nullptr;
    return reinterpret_cast<const void*>(actor);
}

static const void* CapturedWire(const void* player) {
    if (!IsPtr8(reinterpret_cast<uintptr_t>(player)))
        return nullptr;
    return CapturedWireFromKeeper(players::CaptureOf(player).keeper);
}

static bool IsScriptedWire(const void* wire) {
    // ElectricWire::init reads ElectricWireStartDemo into this field.
    return wire && *(static_cast<const unsigned char*>(wire) + 0x2eb) == 1;
}

static unsigned long CallerOffset(uintptr_t address) {
    const auto base = reinterpret_cast<uintptr_t>(exl::util::modules::GetTargetOffset(0));
    return exl::util::GetMainModuleInfo().m_Text.InRange(address) ? address - base : 0;
}

static bool StageChangeRequested(const void* gameData) {
    return *(static_cast<const unsigned char*>(gameData) + 0x49) != 0;
}
}  // namespace pylon
#endif

#if PATCH_0006_ENABLED
namespace separationbubble {
    struct State {
        ocoop::recovery::SeparationGrace grace;
        ocoop::recovery::SeparationGrace outsideGrace;
        unsigned cooldown;
        bool destinationBlocked;
        bool bumpersHeld;
        bool triggersHeld;
        bool manualAfterUncapture;
        float previousPosition[3];
        bool hasPreviousPosition;
        float speed;
    };

    static State sPlayers[4]{};
}
#endif

#if PATCH_0001_ENABLED
namespace patch0001 {
     
    static bool sCaptureValid = false;
    static uintptr_t sActorInitInfo = 0;
    alignas(16) static unsigned char sPiiCopy[0x48];

    template <typename T>
    static T fn(ptrdiff_t nso) {
        return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(nso));
    }
}

/* Hook A: the `blr x8` that virtually calls P1's initPlayer. Register-indirect
 * branch — relocation-safe (the never-hook rule is about PC-relative `bl`).
 * Runs BEFORE the call: x1=&ActorInitInfo, x2=&PlayerInitInfo, both stack-live. */
HOOK_DEFINE_INLINE(Patch0001CaptureInitInfo) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        /* Keep the confirmed early reload boundary: StageSceneLayout is not
         * constructed until BL 0x4ca55c, after P2 spawn at 0x4c9fd8. Costume
         * settings must therefore load here; the later layout reload makes HUD
         * placement consume the same file for the new scene. */
        players::SceneBoundary("player-init");
        ocoop::config::Reload();
        wardrobe_trace::sGeneration.store(players::sQuery.generation, std::memory_order_relaxed);
        wardrobe_trace::sEnabled.store(ocoop::config::Get().wardrobeTrace, std::memory_order_relaxed);
#if OCOOP_GAME == 130
        crazycap::SceneStart();
        crazycap::spawningP1 = (void*)ctx->X[0];
        wardrobe_trace::ResetWatch();
        pylon::Reset();
#endif
#if PATCH_0008_ENABLED
        patch0008::Reset();
#endif
#if PATCH_0006_ENABLED
        for (auto& state : separationbubble::sPlayers)
            state = {};
#endif
#if PATCH_0045_ENABLED
        distancebubblecamera::ResetAll();
#endif
        patch0001::sCaptureValid = false;
        uintptr_t aii = ctx->X[1];
        uintptr_t pii = ctx->X[2];
        if (!IsPtr8(aii) || !IsPtr8(pii)) {
            Logging.Log("[OCoop] PATCH-0001 A: pointer guard failed aii=%p pii=%p",
                        (void*)aii, (void*)pii);
            return;
        }
        for (unsigned i = 0; i < sizeof(patch0001::sPiiCopy); i++)
            patch0001::sPiiCopy[i] = ((unsigned char*)pii)[i];
        patch0001::sActorInitInfo = aii;
        patch0001::sCaptureValid = true;
        if (ocoop::config::Get().wardrobeTrace || ocoop::config::Get().wardrobeInputExperiment) {
            const char* body = *(const char**)(pii + 0x18);
            const char* cap = *(const char**)(pii + 0x20);
            ocoop::wardrobe::Name b, h;
            const bool validBody = IsStrPtr((uintptr_t)body) && b.Assign(body);
            const bool validHat = IsStrPtr((uintptr_t)cap) && h.Assign(cap);
#if OCOOP_GAME == 130
            if (ocoop::config::Get().wardrobeInputExperiment) crazycap::Spawn(b, h);
#endif
            Logging.Log("[OCoop] WARDROBE spawn generation=%u p1body=%s p1hat=%s",
                        players::sQuery.generation, validBody ? b.text : "UNKNOWN",
                        validHat ? h.text : "UNKNOWN");
        }
        Logging.Log("[OCoop] PATCH-0001 A: captured aii=%p p1port=%d",
                    (void*)aii, *(int*)(pii + 0x10));
    }
};

/* Hook B: first instruction after P1's registerPlayer (`orr w0,wzr,#0x30`,
 * verified not PC-relative). StageScene::init's frame — and with it the
 * captured ActorInitInfo — is still live here. Replays P1's construction
 * recipe for P2 with only the controller port changed. */
HOOK_DEFINE_INLINE(Patch0001SpawnP2) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!patch0001::sCaptureValid) {
            Logging.Log("[OCoop] PATCH-0001 B: no capture, skip");
            return;
        }
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_138.inc"
#include "program/diagnostics_private/fragment_142.inc"
#endif
#if PATCH_0052_ENABLED
        if (!patch0052::IsTwoPlayer()) {
#if PATCH_0009_ENABLED
            patch0009::ResetSoloSceneState();
#endif
#if PATCH_0019_ENABLED
            coinrace::ResetRound();
#endif
            patch0001::sCaptureValid = false;
            Logging.Log("[OCoop] PATCH-0052 StageScene gate mode=1P P2=skip cleanup=1");
            return;
        }
        Logging.Log("[OCoop] PATCH-0052 StageScene gate mode=2P P2=allow");
#endif
        patch0001::sCaptureValid = false;  // one spawn per capture

        auto isPadConnected =
            patch0001::fn<bool (*)(int)>(PatchOffsets::AlIsPadConnected);
        auto getDisplayName =
            patch0001::fn<void (*)(const char**, const void*)>(PatchOffsets::AlGetDisplayName);
        auto createPlayer =
            patch0001::fn<void* (*)(const char*)>(PatchOffsets::CreatePlayerFunctionHakoniwa);
        auto createPadRumbleKeeper =
            patch0001::fn<void* (*)(const void*, int)>(PatchOffsets::AlCreatePadRumbleKeeper);
        auto registerPlayer =
            patch0001::fn<void (*)(void*, void*)>(PatchOffsets::AlPlayerFunctionRegisterPlayer);

        int p1port = *(int*)(patch0001::sPiiCopy + 0x10);
        int p2port = players::ControllerPort(1);
        if (p2port < 0) {
            Logging.Log("[OCoop] PATCH-0001 B: no second Npad (p2port=%d) — "
                        "configure two controllers; skip", p2port);
            return;
        }
        if (p2port == p1port) {
            Logging.Log("[OCoop] PATCH-0001 B: p2port==p1port==%d, skip", p2port);
            return;
        }
        bool connected = isPadConnected(p2port);  // p2port >= 0 guaranteed above

        const char* name = nullptr;
        getDisplayName(&name, (const void*)patch0001::sActorInitInfo);
        if (!IsStrPtr((uintptr_t)name)) {
            Logging.Log("[OCoop] PATCH-0001 B: bad display name %p, skip", (const void*)name);
            return;
        }
        Logging.Log("[OCoop] PATCH-0001 B: p1port=%d p2port=%d connected=%d name=\"%s\"",
                    p1port, p2port, (int)connected, name);

        void* p2 = createPlayer(name);
        if (!IsPtr8((uintptr_t)p2)) {
            Logging.Log("[OCoop] PATCH-0001 B: createPlayer failed %p", p2);
            return;
        }
        Logging.Log("[OCoop] PATCH-0001 B: P2 constructed %p", p2);

        *(int*)(patch0001::sPiiCopy + 0x10) = p2port;

#if PATCH_0001_P2_COSTUME_ENABLED
        /* Override P2's body/cap model names (PlayerInitInfo +0x18/+0x20).
         * getInitPlayerModelName/getInitCapTypeName return these pointers
         * verbatim; the init worker loads ObjectData/<name> on demand. The
         * settings arrays live in this module's static storage, so the pointers
         * stay valid for the whole synchronous init. Empty string = leave the
         * corresponding P1 model pointer unchanged. */
        {
            const auto& settings = ocoop::config::Get();
            if (settings.p2Body[0] != '\0')
                *(const char**)(patch0001::sPiiCopy + 0x18) = settings.p2Body;
            if (settings.p2Cap[0] != '\0')
                *(const char**)(patch0001::sPiiCopy + 0x20) = settings.p2Cap;
#if OCOOP_GAME == 130
            if (settings.wardrobeInputExperiment && IsPtr8((uintptr_t)crazycap::spawningP1)) {
                crazycap::EnsureStarter(crazycap::spawningP1);
                if (crazycap::luigiOwned) {
                    *(const char**)(patch0001::sPiiCopy + 0x18) = crazycap::outfit.body.text;
                    *(const char**)(patch0001::sPiiCopy + 0x20) = crazycap::outfit.hat.text;
                } else {
                    crazycap::inventoryChecked = false; // Retry when the scene enters control.
                }
            }
#endif
            Logging.Log("[OCoop] PATCH-0001 B: P2 costume body=\"%s\" cap=\"%s\"",
                        *(const char**)(patch0001::sPiiCopy + 0x18),
                        *(const char**)(patch0001::sPiiCopy + 0x20));
        }
#endif

        uintptr_t vt = *(uintptr_t*)p2;
        if (!IsPtr8(vt)) {
            Logging.Log("[OCoop] PATCH-0001 B: bad P2 vtable %p", (void*)vt);
            return;
        }
        auto initPlayer = reinterpret_cast<void (*)(void*, const void*, const void*)>(
            *(uintptr_t*)(vt + 0xe0));
        initPlayer(p2, (const void*)patch0001::sActorInitInfo, patch0001::sPiiCopy);
        Logging.Log("[OCoop] PATCH-0001 B: P2 initPlayer done");

        void* keeper = createPadRumbleKeeper(p2, p2port);
        registerPlayer(p2, keeper);
        Logging.Log("[OCoop] PATCH-0001 B: P2 registered port=%d keeper=%p", p2port, keeper);
#if PATCH_0019_ENABLED && PATCH_0014_ENABLED
        coinrace::ResetRound();
#endif
#if PATCH_0009_ENABLED
        patch0009::ResetSceneHealthState(p2);
        Logging.Log("[OCoop] PATCH-0009 p2 health initialized=%d max=%d",
                    patch0009::sP2Health, patch0009::sP2MaxHealth);
#endif
         

#if PATCH_0005_ENABLED
        /* De-aggregate the pads: in single-play mode the first NpadController
         * has index mode -1 (= reads ANY pad), so P2's controller also drove
         * P1. changeMultiPlayMode(gps, 2, 2) pins pad i -> player i — the same
         * call native 2P mode makes. gps = al::GamePadSystem* captured at
         * PlayerInitInfo+0x00 (hook A); only reached when a second Npad exists
         * (guards above), so solo play keeps vanilla any-pad input. */
        uintptr_t gps = *(uintptr_t*)(patch0001::sPiiCopy + 0x00);
        if (IsPtr8(gps)) {
            auto changeMultiPlayMode =
                patch0001::fn<void (*)(void*, int, int)>(PatchOffsets::GamePadSystemChangeMultiPlayMode);
            changeMultiPlayMode((void*)gps, 2, 2);
            Logging.Log("[OCoop] PATCH-0005 multi-play pad mode set (gps=%p, pads pinned 0->P1, 1->P2)",
                        (void*)gps);
        } else {
            Logging.Log("[OCoop] PATCH-0005 bad GamePadSystem ptr %p, skip", (void*)gps);
        }
#endif
    }
};
#endif

#if PATCH_0002_ENABLED
/* Trampoline on PlayerRecoverySafetyPoint::isValid() const @ 0x460c90.
 * self (x0) = PlayerRecoverySafetyPoint*; mActor is its first member (+0x00 —
 * no vtable, sizeof 0xb8), mSafety3D.hasSafety is a byte at self+0x40 (per the
 * Ghidra decompile of isValid). We force the ENABLE gate on but keep the
 * hasSafety requirement: return orig || hasSafety3D. That makes a fall bubble-
 * recover only after the player has recorded a safe point (stood on ground) —
 * so no recover-to-origin and no spawn-time effect. Applies to both players.
 * Per-player log-on-change (max 2 actors tracked) confirms which players'
 * recovery path is queried (i.e. that P2 ticks the abyss/recovery state). */
HOOK_DEFINE_TRAMPOLINE(Patch0002ForceRecovery) {
    static bool Callback(void* self) {
        bool orig = Orig(self);

        uintptr_t s = (uintptr_t)self;
        uintptr_t actor = IsPtr8(s) ? *(uintptr_t*)s : 0;
        int port = IsPtr8(actor) ? *(int*)(actor + 0x118) : -1;
        bool hasSafety3D = IsPtr8(s) ? (*(unsigned char*)(s + 0x40) != 0) : false;
        bool forced = orig || hasSafety3D;

#if PATCH_0018_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
        /* executePreMovementNerveChange asks isValid at 0x41feb4, then asks
         * stock isPlayerHitPointOne. That stock helper sees shared P1 health,
         * not the P2 sidecar; with a false result it calls damageForce and
         * immediately tail-calls forceRecovery (0x420018), overwriting the
         * terminal route. At P2's private last heart, return false ONLY to this
         * caller. Native control then takes its adjacent dead() branch, which
         * Patch0009P2Dead already isolates from shared GameData health. */
        const uintptr_t base =
            (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        const uintptr_t callerNso = lr >= base ? lr - base : 0;
        if (callerNso ==
                (uintptr_t)PatchOffsets::PreMovementRecoveryIsValidReturn &&
            patch0009::IsP2AtLastPrivateHeart((void*)actor)) {
            forced = false;
            Logging.Log("[OCoop] PATCH-0018 pre-movement last-heart selector actor=%p port=%d orig=%d hasSafety=%d -> recoveryValid=0",
                        (void*)actor, port, (int)orig, (int)hasSafety3D);
        }
#endif

        static uintptr_t sActors[2] = {0, 0};
        static int sLast[2] = {-2, -2};
        for (int i = 0; i < 2; i++) {
            if (sActors[i] == 0)
                sActors[i] = actor;
            if (sActors[i] == actor) {
                int state = (orig ? 1 : 0) | (hasSafety3D ? 2 : 0) | (forced ? 4 : 0);
                if (sLast[i] != state) {
                    sLast[i] = state;
                    Logging.Log("[OCoop] PATCH-0002 isValid actor=%p port=%d orig=%d hasSafety=%d -> %d",
                                (void*)actor, port, (int)orig, (int)hasSafety3D, (int)forced);
                }
                break;
            }
        }
        return forced;
    }
};
#endif

#if PATCH_0003_ENABLED
/* Trampoline on PlayerRecoverySafetyPoint::startRecovery(f32 height) @ 0x460f0c.
 * self (x0) = PlayerRecoverySafetyPoint*, mActor at self+0x00. Before the native
 * recovery runs, point the safety point at the partner so the bubble returns the
 * fallen player to the OTHER player. Trampoline (not inline) so the float `height`
 * arg is preserved across the call. */
HOOK_DEFINE_TRAMPOLINE(Patch0003RecoverToPartner) {
    static void Callback(void* self, float height) {
        uintptr_t s = (uintptr_t)self;
        uintptr_t actor = IsPtr8(s) ? *(uintptr_t*)s : 0;
#if OCOOP_GAME == 130
        if (players::MetroActive()) { Orig(self, height); return; }
#endif
        if (IsPtr8(actor)) {
            auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
            auto getGravity = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetGravity);
            auto setSafetyPoint = OcoopFn<void (*)(void*, const void*, const void*, const void*)>(
                PatchOffsets::RecoverySetSafetyPoint);

            const auto roster = players::RosterAt((const void*)actor);
            void* partner = roster.At(roster.PartnerSlot((void*)actor, players::sQuery.generation),
                                       players::sQuery.generation);

            // Never overwrite the native recovery point with an airborne,
            // captured-but-ungrounded, Abyss or terminal teammate position.
            // If no safe teammate exists, Orig retains Odyssey's own destination.
            if (bubblesafety::IsEligibleAnchor(partner)) {
                const float* pos = getTrans(partner);
                const float* grav = getGravity((const void*)actor);
                if (pos && grav) {
                    float up[3] = {-grav[0], -grav[1], -grav[2]};
                    /* v4: pop above the partner, never at feet level (gravity
                     * is a unit vector, so the offset is in game units). */
                    float dst[3] = {pos[0] + up[0] * PATCH_0003_POP_UP_OFFSET,
                                    pos[1] + up[1] * PATCH_0003_POP_UP_OFFSET,
                                    pos[2] + up[2] * PATCH_0003_POP_UP_OFFSET};
                    setSafetyPoint(self, dst, up, nullptr);
                    Logging.Log("[OCoop] PATCH-0003 recover->partner actor=%p partner=%p pos=(%.1f,%.1f,%.1f) up-off=%.0f",
                                (void*)actor, partner, pos[0], pos[1], pos[2],
                                PATCH_0003_POP_UP_OFFSET);
                }
            } else {
                static unsigned blocked = 0;
                if (blocked < 16) {
                    ++blocked;
                    Logging.Log("[OCoop] P0-RECOVERY start native destination kept: no safe partner actor=%p count=%u",
                                (void*)actor, blocked);
                }
            }
        }
        Orig(self, height);
    }
};

 
HOOK_DEFINE_TRAMPOLINE(Patch0003ReassertDestination) {
    static void Callback(void* state) {
#if OCOOP_GAME == 130
        if (players::MetroActive()) { Orig(state); return; }
#endif
        uintptr_t st = (uintptr_t)state;
        uintptr_t recovery = 0;
        bool tracking = false;
        static float sTrackPos[4][3];
        if (IsPtr8(st)) {
            uintptr_t actor = *(uintptr_t*)(st + 0x18);
            recovery = *(uintptr_t*)(st + 0x20);
            if (IsPtr8(actor) && IsPtr8(recovery)) {
                auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
                auto getGravity = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetGravity);
                auto getSafetyPoint = OcoopFn<const float* (*)(void*)>(PatchOffsets::RecoveryGetSafetyPoint);
                auto setSafetyPoint = OcoopFn<void (*)(void*, const void*, const void*, const void*)>(
                    PatchOffsets::RecoverySetSafetyPoint);

                const auto roster = players::RosterAt((const void*)actor);
                const int selfIdx = roster.ContextFor((void*)actor, players::sQuery.generation).Slot(players::sQuery.generation);
                void* partner = roster.At(roster.PartnerSlot((void*)actor, players::sQuery.generation),
                                           players::sQuery.generation);
                if (selfIdx >= 0 && selfIdx < 4 &&
                    bubblesafety::IsEligibleAnchor(partner)) {
                    const float* pre = getSafetyPoint((void*)recovery);
                    const float* pos = getTrans(partner);
                    const float* grav = getGravity((const void*)actor);
                    if (pre && pos && grav) {
                        /* pre points INTO the recovery struct — copy BEFORE the
                         * overwrite or the log prints the new value (aliasing
                         * bug caught in the 2026-07-10 06-50 log). */
                        float preCopy[3] = {pre[0], pre[1], pre[2]};
                        float up[3] = {-grav[0], -grav[1], -grav[2]};
                        /* v4: same above-the-partner offset as startRecovery —
                         * the final hard-place must never be at feet level. */
                        float dst[3] = {pos[0] + up[0] * PATCH_0003_POP_UP_OFFSET,
                                        pos[1] + up[1] * PATCH_0003_POP_UP_OFFSET,
                                        pos[2] + up[2] * PATCH_0003_POP_UP_OFFSET};
                        /* Keeps mSafety3D (pos + gravity) fresh for the final
                         * landing; clears +0xb0, which we re-point below. */
                        setSafetyPoint((void*)recovery, dst, up, nullptr);
                        sTrackPos[selfIdx][0] = dst[0];
                        sTrackPos[selfIdx][1] = dst[1];
                        sTrackPos[selfIdx][2] = dst[2];
                        *(float**)(recovery + 0xb0) = sTrackPos[selfIdx];
                        tracking = true;
                        static unsigned n = 0;
                        n++;
                        if (n <= 6 || (n % 300) == 0) {
                            Logging.Log("[OCoop] PATCH-0003b exeRecovery #%u pre=(%.1f,%.1f,%.1f) -> partner=(%.1f,%.1f,%.1f) track=1",
                                        n, preCopy[0], preCopy[1], preCopy[2], pos[0], pos[1], pos[2]);
                        }
                    }
                }
            }
        }
        Orig(state);
        /* Drop the pointer to our buffer once the frame's native reads are
         * done — the next frame re-establishes it; nothing dangles after the
         * recovery episode ends. */
        if (tracking && IsPtr8(recovery))
            *(uintptr_t*)(recovery + 0xb0) = 0;
    }
};
#endif

#if PATCH_0044_ENABLED
/* PlayerStateRecoveryDead::exeRecovery calls al::isGreaterEqualStep exactly
 * once at 0x47a1fc, then immediately performs the native bubble pop and moves
 * to NrvFall. Return false only to that caller while the live partner is not a
 * safe destination. Other callers and no-partner/terminal-team cases remain
 * stock so this gate cannot create a permanent solo or both-down recovery. */
HOOK_DEFINE_TRAMPOLINE(Patch0044HoldBubblePopForSafePartner) {
    static bool Callback(const void* state, int step) {
        const uintptr_t base =
            (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        const uintptr_t callerNso = lr >= base ? lr - base : 0;
        const bool stock = Orig(state, step);
#if OCOOP_GAME == 130
        if (players::MetroActive()) return stock;
#endif
        if (!stock || callerNso !=
                          (uintptr_t)PatchOffsets::RecoveryDeadExitStepReturn)
            return stock;

        const uintptr_t st = (uintptr_t)state;
        if (!IsPtr8(st))
            return true;
        const uintptr_t actor = *(uintptr_t*)(st + 0x18);
        if (!IsPtr8(actor))
            return true;

        const auto roster = players::RosterAt((const void*)actor);
        const int selfIdx = roster.ContextFor((void*)actor, players::sQuery.generation).Slot(players::sQuery.generation);
        void* partner = roster.At(roster.PartnerSlot((void*)actor, players::sQuery.generation),
                                   players::sQuery.generation);
        if (selfIdx < 0 || selfIdx >= 4 || !IsPtr8((uintptr_t)partner))
            return true;

        static bool sHolding[4] = {false, false, false, false};
        const bubblesafety::DestinationState destination =
            bubblesafety::Evaluate(partner);
        /* A terminal/Abyss partner belongs to the existing miss/respawn
         * lifecycle. Fail open there instead of holding both players forever. */
        if (destination.dead || destination.abyss ||
            patch0009::IsTerminalPartner(partner)) {
            sHolding[selfIdx] = false;
            return true;
        }
        if (!destination.IsSafe()) {
            if (!sHolding[selfIdx]) {
                sHolding[selfIdx] = true;
                Logging.Log("[OCoop] PATCH-0044 pop HELD idx=%d partner=%p ground=%d capture=%d keeper=%d collider=%d",
                            selfIdx, partner, destination.grounded ? 1 : 0,
                            destination.captured ? 1 : 0,
                            destination.keeperValid ? 1 : 0,
                            destination.colliderValid ? 1 : 0);
            }
            return false;
        }
        if (sHolding[selfIdx]) {
            sHolding[selfIdx] = false;
            Logging.Log("[OCoop] PATCH-0044 pop RELEASE idx=%d partner=%p ground=1 capture=0",
                        selfIdx, partner);
        }
        return true;
    }
};
#endif

#if PATCH_0016_ENABLED
 
HOOK_DEFINE_TRAMPOLINE(Patch0016ForceLandIn2D) {
    static void Callback(void* state) {
        Orig(state);
        uintptr_t st = (uintptr_t)state;
        if (!IsPtr8(st))
            return;
        uintptr_t actor = *(uintptr_t*)(st + 0x18);
        if (!IsPtr8(actor))
            return;
        const auto roster = players::RosterAt((const void*)actor);
        const int selfIdx = roster.ContextFor((void*)actor, players::sQuery.generation).Slot(players::sQuery.generation);
        const uintptr_t partner = (uintptr_t)roster.At(
            roster.PartnerSlot((void*)actor, players::sQuery.generation), players::sQuery.generation);
        if (!IsPtr8(partner) || selfIdx < 0)
            return;
        uintptr_t dimSelf = *(uintptr_t*)(actor + 0x150);
        uintptr_t dimPart = *(uintptr_t*)(partner + 0x150);
        if (!IsPtr8(dimSelf) || !IsPtr8(dimPart))
            return;
        const bool partner2D = (*(unsigned char*)(dimPart + 0x08) & 1) != 0 &&
                               (*(unsigned char*)(dimPart + 0x09) & 1) != 0;
        const bool self2D = (*(unsigned char*)(dimSelf + 0x08) & 1) != 0 &&
                            (*(unsigned char*)(dimSelf + 0x09) & 1) != 0;
        if (partner2D == self2D)
            return;
        /* to-2D waits the proven 120 fall frames for a possible native
         * landing; to-3D cannot land natively and the death-plane restart
         * cycle resets the fall after ~90 frames, so fire early. */
        const int timeoutFrames = partner2D ? PATCH_0016_FALL_TIMEOUT_FRAMES
                                            : PATCH_0016_FALL_TIMEOUT_TO3D_FRAMES;
        auto isGreaterEqualStep = OcoopFn<bool (*)(const void*, int)>(
            PatchOffsets::AlIsGreaterEqualStep);
        if (!isGreaterEqualStep(state, timeoutFrames))
            return;
        auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
        auto setTrans = OcoopFn<void (*)(void*, const float*)>(PatchOffsets::AlSetTrans);
        const float* pp = getTrans((const void*)partner);
        if (pp == nullptr)
            return;
        float dst[3] = {pp[0], pp[1], pp[2]};
        setTrans((void*)actor, dst);
        if (partner2D) {
            /* to-2D: hand the native trio a valid keeper; keeper update then
             * sets mIs2D (in2D is already true at the partner), the model
             * changer swaps, and driver 0x420b58 snaps pose to the plane. */
            auto validate = OcoopFn<void (*)(void*)>(PatchOffsets::DimensionKeeperValidate);
            validate((void*)dimSelf);
        }
        uintptr_t vtable = *(uintptr_t*)st;
        if (!IsPtr8(vtable))
            return;
        /* The exact call exeFall's on-ground branch makes to end the state. */
        auto finish = *(void (**)(void*))(vtable + 0x28);
        static unsigned sFired = 0;
        if (sFired < 20) {
            sFired++;
            Logging.Log("[OCoop] PATCH-0016 v3 force-land idx=%d dir=%s after %d fall frames pos=(%.1f,%.1f,%.1f)",
                        selfIdx, partner2D ? "to2D" : "to3D",
                        timeoutFrames, dst[0], dst[1], dst[2]);
        }
        finish(state);
    }
};
#endif

#if PATCH_0017_ENABLED
/* 2D valve (Dokan) enter/exit for P2 — see the kill-switch comment for the
 * full mechanism. sQueryIdx is set ONLY for the dynamic extent of a
 * Dokan::receiveMsg whose `other` sensor host is a non-index-0 player; the
 * getPlayerActor trampoline below rewrites index 0 to it inside that scope and
 * is bit-identical to native everywhere else (sQueryIdx < 0, or an explicit
 * non-zero index, e.g. our own holder scans). receiveMsg runs on the game
 * update thread; the save/restore keeps nesting safe. v2 replaces the six
 * mov-w1 inline hooks, which exlaunch's execute-original-after-callback order
 * made no-ops (see PatchOffsets comment). */
HOOK_DEFINE_TRAMPOLINE(Patch0017TryGetPlayerRedirect) {
    static void* Callback(const void* holder, int idx) {
        const int selected = players::Select(players::sQuery, holder, idx);
#if OCOOP_GAME == 130
        if (selected != idx && players::sEvent.kind == players::EventKind::Moon) {
            static unsigned reports = 0;
            if (reports++ < 32) Logging.Log("[OCoop] MOON-ROUTE holder requested=%d selected=%d generation=%u",
                                            idx, selected, players::sQuery.generation);
        }
        if (wardrobe_trace::sMarkerTicks.load(std::memory_order_relaxed)) {
            const auto caller = wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0));
            if (caller && wardrobe_trace::Allow(wardrobe_trace::sMarkedQueries,
                    wardrobe_trace::Key("holder", caller) ^ (std::uint64_t(unsigned(selected)) << 32)))
                Logging.Log("[OCoop] WARDROBE marked-query caller=0x%lx requested=%d selected=%d",
                            (unsigned long)caller, idx, selected);
        }
#endif
        return Orig(holder, selected);
    }
};

#if OCOOP_GAME == 130
HOOK_DEFINE_TRAMPOLINE(Patch0053PylonDeathArea) {
    static bool Callback(void* keeper) {
        if (!patch0052::IsTwoPlayer())
            return Orig(keeper);
        const void* wire = pylon::CapturedWireFromKeeper(reinterpret_cast<uintptr_t>(keeper));
        if (!pylon::IsScriptedWire(wire))
            return Orig(keeper);

        void* rider = *static_cast<void**>(keeper);
        if (!patch0009::IsP2(rider))
            return Orig(keeper);

        if (!pylon::sLoggedDeathAreaProtection) {
            pylon::sLoggedDeathAreaProtection = true;
            Logging.Log("[OCoop] Spark Pylon blocked native death-area recovery rider=P2");
        }
        return false;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0053PylonPreMovementRecovery) {
    static bool Callback(const void* checker, void** area, const void* position) {
        const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
        if (caller != reinterpret_cast<uintptr_t>(exl::util::modules::GetTargetOffset(
                          PatchOffsets::PreMovementCheckRecoveryAreaReturn)) ||
            !patch0052::IsTwoPlayer())
            return Orig(checker, area, position);

        void* rider = *static_cast<void* const*>(checker);
        if (!pylon::IsScriptedWire(pylon::CapturedWire(rider)) || !patch0009::IsP2(rider))
            return Orig(checker, area, position);

        // This caller only reads the boolean. True skips both cancelHack
        // and forceRecovery and returns without reading the area output.
        if (!pylon::sLoggedPreMovementProtection) {
            pylon::sLoggedPreMovementProtection = true;
            Logging.Log("[OCoop] Spark Pylon blocked pre-movement recovery rider=P2");
        }
        return true;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0053PylonTraceCapture) {
    static bool Callback(void* keeper, void* captureSensor, void* parentSensor, void* actor) {
        void* rider = IsPtr8((uintptr_t)keeper) ? *static_cast<void**>(keeper) : nullptr;
        const auto context = players::ActorContext(rider, rider);
        const int slot = context.Slot(players::sQuery.generation);
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Capture);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        const bool captured = Orig(keeper, captureSensor, parentSensor, actor);
        if (captured) players::TraceEvent(snapshot, true);
        if (snapshot.generation != players::sQuery.generation) return captured;
        if (captured && patch0052::IsTwoPlayer()) {
            const void* wire = pylon::CapturedWireFromKeeper(reinterpret_cast<uintptr_t>(keeper));
            if (wire) {
                Logging.Log("[OCoop] Spark Pylon captured rider=%s scripted=%d",
                            slot == 1 ? "P2" : slot == 0 ? "P1" : "UNKNOWN",
                            static_cast<int>(pylon::IsScriptedWire(wire)));
            }
        }
        return captured;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0053PylonTraceCaptureEnd) {
    static bool Callback(void* keeper, const void* params) {
        const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
        const bool wire = patch0052::IsTwoPlayer() &&
            pylon::CapturedWireFromKeeper(reinterpret_cast<uintptr_t>(keeper));
        void* rider = IsPtr8((uintptr_t)keeper) ? *static_cast<void**>(keeper) : nullptr;
        const auto context = players::ActorContext(rider, rider);
        const int slot = context.Slot(players::sQuery.generation);
        const auto snapshot = ocoop::context::Event(context, players::EventKind::CaptureEnd);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        const bool ended = Orig(keeper, params);
        if (ended) players::TraceEvent(snapshot, true);
        if (wire)
            Logging.Log("[OCoop] Spark Pylon capture end rider=%s nativeCaller=0x%lx result=%d",
                        slot == 1 ? "P2" : slot == 0 ? "P1" : "UNKNOWN",
                        pylon::CallerOffset(caller), static_cast<int>(ended));
        return ended;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0053PylonTraceAbyss) {
    static void Callback(void* actor, const void* nerve) {
        const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
        if (ocoop::config::Get().wardrobeInputExperiment &&
            caller == (uintptr_t)exl::util::modules::GetTargetOffset(0xc7cf4) &&
            nerve == OcoopFn<const void*>(0x12b2f00) && patch0052::IsTwoPlayer() &&
            players::SlotOf(actor, actor) == 0) crazycap::TalkStarted();
        wardrobe_trace::Transition("set-nerve", actor, caller, nerve);
#if OCOOP_GAME == 130
        wardrobe_trace::PowerupProbe(actor, caller, nerve);
#endif
        if (nerve == OcoopFn<const void*>(PatchOffsets::NrvPlayerActorHakoniwaAbyss) &&
            pylon::sAbyssTraceCount < 8 && patch0052::IsTwoPlayer() &&
            patch0009::IsP2(actor)) {
            auto isActiveDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
            const void* wire = pylon::CapturedWire(actor);
            ++pylon::sAbyssTraceCount;
            Logging.Log("[OCoop] Spark Pylon trace P2 Abyss nativeCaller=0x%lx wire=%p demo=%d",
                        pylon::CallerOffset(caller), wire, static_cast<int>(isActiveDemo(actor)));
        }
        Orig(actor, nerve);
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0053PylonExit) {
    static void Callback(void* wire) {
        if (!patch0052::IsTwoPlayer()) {
            Orig(wire);
            return;
        }

        auto getSceneInfo = OcoopFn<const void* (*)(const void*)>(
            PatchOffsets::AlGetActorSceneInfo);
        const auto* sceneInfo = static_cast<const unsigned char*>(getSceneInfo(wire));
        if (!IsPtr8(reinterpret_cast<uintptr_t>(sceneInfo))) {
            Orig(wire);
            return;
        }
        // al::getPlayerActor(LiveActor*, index) loads this same holder.
        const void* holder = *reinterpret_cast<const void* const*>(sceneInfo + 0x58);
        const auto roster = players::RosterFromHolder(holder);
        void* p2 = roster.At(1, players::sQuery.generation);
        const auto context = roster.ContextFor(p2, players::sQuery.generation);
        if (pylon::CapturedWire(p2) != wire) {
            Orig(wire);
            return;
        }

        auto makeAccessor = OcoopFn<void (*)(void*, const void*)>(
            PatchOffsets::GameDataHolderAccessorCtor);
        const void* gameData = nullptr;
        makeAccessor(&gameData, static_cast<const unsigned char*>(wire) + 0x20);
        if (!IsPtr8(reinterpret_cast<uintptr_t>(gameData))) {
            Orig(wire);
            return;
        }

        const bool alreadyRequested = pylon::StageChangeRequested(gameData);
        if (context.Slot(players::sQuery.generation) != 1) { Orig(wire); return; }
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Transition);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        const pylon::ScopedRiderLookup useP2(holder);
        Orig(wire);
        if (context.Current(players::sQuery.generation) &&
            !alreadyRequested && pylon::StageChangeRequested(gameData)) {
            pylon::sPendingExit = {gameData, holder, p2, context};
            players::TraceEvent(snapshot, true);
            Logging.Log("[OCoop] Spark Pylon requested native stage change rider=P2");
        }
    }
};
#endif

#if PATCH_0047_ENABLED
HOOK_DEFINE_TRAMPOLINE(Patch0047PictureReceiveMsg) {
    static unsigned long Callback(void* self, void* msg, void* other, void* target) {
        const auto context = players::SensorContext(self, other, 4, true);
        const int idx = context.Slot(players::sQuery.generation);
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Painting);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        unsigned long ret;
        {
            const players::QueryScope scope(players::sQuery, players::FrameFor(self, context));
            ret = Orig(self, msg, other, target);
        }
        if (snapshot.generation != players::sQuery.generation) {
            players::TraceEvent(snapshot, (ret & 1) != 0);
            return ret;
        }

        // P0 #3: do not hide unrecognized painting senders. An idx=-1
        // bind is exactly the missing-ownership evidence we need for Lake.
        // Bound logging even if a failed bind is retried every frame.
        const char* kind = nullptr;
        if (IsPtr8((uintptr_t)msg)) {
            auto isBindStart =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindStart);
            auto isBindInit =
                OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindInit);
            if (isBindStart(msg)) kind = "BINDSTART";
            else if (isBindInit(msg)) kind = "BINDINIT";
        }
        if (kind) {
            players::TraceEvent(snapshot, (ret & 1) != 0);
            static unsigned sLogged = 0;
            if (sLogged < 32) {
                ++sLogged;
                Logging.Log("[OCoop] PATCH-0047 P0-STORY picture %s idx=%d accepted=%d other=%p self=%p count=%u",
                            kind, idx, (int)(ret & 1), other, self, sLogged);
            }
        }
        return ret;
    }
};
#endif

#if OCOOP_GAME == 130
// Candidate door entry points are version-specific and gated by the verified
// executable build ID. The adapter remains native unless explicitly enabled.
template<ptrdiff_t Address>
struct ExperimentalDoor : exl::hook::impl::TrampolineHook<ExperimentalDoor<Address>> {
    static bool Callback(void* door, const void* msg, void* sender, void* receiver) {
        const auto& config = ocoop::config::Get();
        if ((!config.experimentalDoorOwnership && !config.storyOwnershipTrace) ||
            !IsPtr8((uintptr_t)door) || !IsPtr8((uintptr_t)msg))
            return ExperimentalDoor::Orig(door, msg, sender, receiver);
        auto bindStart = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindStart);
        auto bindInit = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindInit);
        const bool bind = bindStart(msg) || bindInit(msg);
        if (!bind) return ExperimentalDoor::Orig(door, msg, sender, receiver);
        const auto context = players::SensorContext(door, sender, 2, true);
        const auto owner = context.owner;
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Door);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        if (bindStart(msg) && partywarp::Join(door, context.Slot(players::sQuery.generation)))
            return false;
        bool accepted;
        if (context.Current(players::sQuery.generation) && players::RouteDoor(config.experimentalDoorOwnership, bind, owner)) {
            const players::QueryScope route(players::sQuery, players::FrameFor(door, context));
            accepted = ExperimentalDoor::Orig(door, msg, sender, receiver);
        } else {
            const players::QueryScope native(players::sQuery, {});
            accepted = ExperimentalDoor::Orig(door, msg, sender, receiver);
        }
        if (accepted && bindInit(msg) && context.Current(players::sQuery.generation))
            partywarp::Start(door, context.Slot(players::sQuery.generation), false);
        players::TraceEvent(snapshot, accepted);
        return accepted;
    }
    static void InstallCandidate() {
        const auto address = (uintptr_t)exl::util::modules::GetTargetOffset(Address);
        if (!exl::util::GetMainModuleInfo().m_Text.InRange(address)) return;
        const auto instruction = *reinterpret_cast<const uint32_t*>(address);
        if (!players::CandidateDoorEntry(instruction)) {
            Logging.Log("[OCoop] OWNER door candidate skipped offset=0x%lx entry=0x%08x",
                        (unsigned long)Address, instruction);
            return;
        }
        ExperimentalDoor::InstallAtOffset(Address);
        Logging.Log("[OCoop] OWNER door candidate installed offset=0x%lx (routing opt-in)",
                    (unsigned long)Address);
    }
};
#endif

HOOK_DEFINE_TRAMPOLINE(Patch0017DokanReceiveMsg) {
    static unsigned long Callback(void* self, void* msg, void* other, void* target) {
        const auto context = players::SensorContext(self, other, 4, true);
        const int idx = context.Slot(players::sQuery.generation);
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Pipe);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
#if OCOOP_GAME == 130
        if (partywarp::Current() && IsPtr8((uintptr_t)msg) &&
            OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindStart)(msg) &&
            partywarp::Join(self, idx)) return 0;
#endif
        unsigned long ret;
        {
            const players::QueryScope scope(players::sQuery, players::FrameFor(self, context));
            ret = Orig(self, msg, other, target);
        }
        if (snapshot.generation != players::sQuery.generation) {
            players::TraceEvent(snapshot, (ret & 1) != 0);
            return ret;
        }
#if OCOOP_GAME == 130
        if ((ret & 1) && IsPtr8((uintptr_t)msg) &&
            OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindInit)(msg))
            partywarp::Start(self, idx, true);
#endif
        if (idx <= 0 && IsPtr8((uintptr_t)msg) &&
            ocoop::config::Get().debugMenuEnabled) {
            auto bindStart = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindStart);
            auto bindInit = OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindInit);
            if (bindStart(msg) || bindInit(msg))
                players::TraceEvent(snapshot, (ret & 1) != 0);
        }
        if (idx > 0) {
            /* Discriminator log v2 (2026-07-15): classify the msg so a rejected
             * run separates "BindStart never arrives for P2" (sender-side gate)
             * from "BindStart arrives, judge rejects" (index-0 leftover). Bind
             * traffic is rare — log it unthrottled; FloorTouch and the generic
             * remainder keep the sparse throttle. */
            const char* kind = nullptr;
            if (IsPtr8((uintptr_t)msg)) {
                auto isBindStart =
                    OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindStart);
                auto isBindInit =
                    OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgBindInit);
                if (isBindStart(msg)) kind = "BINDSTART";
                else if (isBindInit(msg)) kind = "BINDINIT";
            }
            if (kind) {
                players::TraceEvent(snapshot, (ret & 1) != 0);
                Logging.Log("[OCoop] PATCH-0017 dokan %s idx=%d ret=%d",
                            kind, idx, (int)(ret & 1));
            } else {
                bool floorTouch = false;
                if (IsPtr8((uintptr_t)msg)) {
                    auto isFloorTouch =
                        OcoopFn<bool (*)(const void*)>(PatchOffsets::AlIsMsgPlayerFloorTouch);
                    floorTouch = isFloorTouch(msg);
                }
                static unsigned nFloor = 0, n = 0;
                unsigned& c = floorTouch ? nFloor : n;
                c++;
                if (c <= 8 || (c % 240) == 0)
                    Logging.Log("[OCoop] PATCH-0017 dokan %s idx=%d ret=%d n=%u",
                                floorTouch ? "FLOORTOUCH" : "msg", idx,
                                (int)(ret & 1), c);
            }
        }
        return ret;
    }
};
#endif

#if PATCH_0004_ENABLED
/* Trampoline on al::ActorCameraTarget::calcTrans(sead::Vector3f* out) const
 * @ 0x971fd8. self (x0) = ActorCameraTarget*, out (x1) = Vector3f* the caller
 * fills with the tracked actor's world position. Both are pointers — no float
 * regs at this boundary. After Orig, out holds the tracked player's pos; we
 * center the horizontal target between the players and apply a bounded
 * vertical adjustment for players at different heights. */
HOOK_DEFINE_TRAMPOLINE(Patch0004CoopCameraMidpoint) {
    static void Callback(void* self, float* out) {
        Orig(self, out);

        uintptr_t s = (uintptr_t)self;
        if (!IsPtr8(s) || out == nullptr)
            return;
        uintptr_t tracked = *(uintptr_t*)(s + 0x10);  // mActor
        if (!IsPtr8(tracked))
            return;

        auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);

        /* Confirm the tracked actor is a scene player and find the partner. If
         * getPlayerActor(tracked, i) ever returns `tracked`, it's in the holder
         * (a real player); the first other player is the partner. This gate
         * leaves non-player special cameras untouched. */
        const auto roster = players::RosterAt((const void*)tracked);
        const bool trackedIsPlayer = roster.ContextFor((void*)tracked, players::sQuery.generation).Slot(players::sQuery.generation) >= 0;
        void* partner = roster.At(roster.PartnerSlot((void*)tracked, players::sQuery.generation),
                                   players::sQuery.generation);
        if (!trackedIsPlayer || !IsPtr8((uintptr_t)partner))
            return;

        const auto isActiveDemo =
            OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
#if OCOOP_GAME == 130
        if (partywarp::Current()) {
#if PATCH_0008_ENABLED
            patch0008::Reset();
#endif
            return;
        }
#endif
        if (isActiveDemo((const void*)tracked) || isActiveDemo(partner)) {
#if PATCH_0008_ENABLED
            patch0008::Reset();
#endif
            return;
        }

        const float* tp = getTrans((const void*)tracked);
        const float* pp = getTrans((const void*)partner);
        if (tp == nullptr || pp == nullptr)
            return;

#if PATCH_0038_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
        /* Exact joined PATCH-0037 evidence identifies tracked as P1 while P2
         * survives, and proves the poser remains live after CameraStopArea is
         * suppressed. Route the complete target to P2 during that terminal
         * interval. Before the death-area boundary, make the same handoff for
         * P1 falling substantially below P2 along P1's local gravity. With
         * PATCH-0040 disabled, retain PATCH-0038's confirmed one-heart gate.
         * PATCH-0041 keeps that P2 ownership through P1's outer NrvAbyss
         * recovery and releases it only when the actor exits the state. */
        const bool p1Tracked = patch0009::IsP1((void*)tracked);
        const bool p2Live = patch0009::sP2HealthValid &&
                            !patch0009::sP2Terminal;
        const bool p2IsPlayer = patch0009::IsP2(partner);
        bool p1Abyss = false;
        bool p2Abyss = false;
#if PATCH_0041_ENABLED || PATCH_0042_ENABLED
        {
            auto isNerve = OcoopFn<bool (*)(const void*, const void*)>(
                PatchOffsets::AlIsNerve);
            const void* nrvAbyss =
                (const void*)exl::util::modules::GetTargetOffset(
                    PatchOffsets::NrvPlayerActorHakoniwaAbyss);
            p1Abyss = p1Tracked && isNerve((const void*)tracked, nrvAbyss);
            p2Abyss = p2IsPlayer && isNerve((const void*)partner, nrvAbyss);
        }
#endif
        const bool terminalHandoff = p1Tracked && p2Live &&
                                     patch0009::sP1Terminal;
        bool recoveryHandoff = false;
#if PATCH_0045_ENABLED
        const bool forcedDistanceP1 =
            p1Tracked && p2Live && distancebubblecamera::Update(0, p1Abyss);
        const bool forcedDistanceP2 =
            p2IsPlayer && distancebubblecamera::Update(1, p2Abyss);
#else
        const bool forcedDistanceP1 = false;
        const bool forcedDistanceP2 = false;
#endif

#if PATCH_0045_ENABLED
        /* This priority must precede PATCH-0038/0040's P1 falling branch. The
         * exact v1 disproof logged that branch during rocket exit, so its early
         * return prevented the armed P2 bubble from ever reaching the later P2
         * exclusion block. Orig already produced P1's complete target. */
        const bool forcedDistanceP2Priority =
            forcedDistanceP2 && p1Tracked && !patch0009::sP1Terminal &&
            !p1Abyss;
        static bool loggedForcedDistanceP2Priority = false;
        if (forcedDistanceP2Priority) {
            if (!loggedForcedDistanceP2Priority) {
                loggedForcedDistanceP2Priority = true;
                Logging.Log("[OCoop] PATCH-0045 P2 forced-distance camera priority keeps live P1 target begin p1=%p p2=%p",
                            (void*)tracked, partner);
            }
#if PATCH_0008_ENABLED
            patch0008::ObserveSeparation(0.0f, 0.0f, 0.0f, false);
#endif
            return;
        }
        if (loggedForcedDistanceP2Priority) {
            loggedForcedDistanceP2Priority = false;
            Logging.Log("[OCoop] PATCH-0045 P2 forced-distance camera priority released p1=%p p2=%p",
                        (void*)tracked, partner);
        }
#endif
#if PATCH_0041_ENABLED
        recoveryHandoff = p1Tracked && p2Live &&
                          (p1Abyss || forcedDistanceP1);
#endif
        bool oneHeart = false;
        bool fallingHandoff = false;
        float belowPartner = 0.0f;
        float fallingSpeed = 0.0f;
        if (p1Tracked && p2Live && !patch0009::sP1Terminal) {
            auto isHitPointOne = OcoopFn<bool (*)(const void*)>(
                PatchOffsets::PlayerFunctionIsPlayerHitPointOne);
            oneHeart = isHitPointOne((const void*)tracked);
            bool fallGateEligible = oneHeart;
#if PATCH_0040_ENABLED
            fallGateEligible = true;
#endif
            if (fallGateEligible) {
                auto getGravity = OcoopFn<const float* (*)(const void*)>(
                    PatchOffsets::AlGetGravity);
                auto getVelocity = OcoopFn<const float* (*)(const void*)>(
                    PatchOffsets::AlGetVelocity);
                const float* gravity = getGravity((const void*)tracked);
                const float* velocity = getVelocity((const void*)tracked);
                if (gravity != nullptr && velocity != nullptr) {
                    belowPartner = (tp[0] - pp[0]) * gravity[0] +
                                   (tp[1] - pp[1]) * gravity[1] +
                                   (tp[2] - pp[2]) * gravity[2];
                    fallingSpeed = velocity[0] * gravity[0] +
                                   velocity[1] * gravity[1] +
                                   velocity[2] * gravity[2];
                    fallingHandoff =
                        belowPartner >= PATCH_0038_FALL_BELOW_PARTNER &&
                        fallingSpeed >= PATCH_0038_FALL_SPEED;
#if PATCH_0046_ENABLED
                    fallingHandoff =
                        fallingHandoff &&
                        cliffcamera::HasNoReachableGround((const void*)tracked);
#endif
                }
            }
        }

        static bool loggedEarlyHandoff = false;
        static bool loggedTerminalHandoff = false;
        static bool loggedRecoveryHandoff = false;
        if (!fallingHandoff)
            loggedEarlyHandoff = false;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_062.inc"
#endif
        if (!patch0009::sP1Terminal)
            loggedTerminalHandoff = false;
#if PATCH_0041_ENABLED
        if (recoveryHandoff && !loggedRecoveryHandoff) {
            loggedRecoveryHandoff = true;
            Logging.Log("[OCoop] PATCH-0041 P1 Abyss recovery camera hold on live P2 begin p1=%p p2=%p",
                        (void*)tracked, partner);
        } else if (!recoveryHandoff && loggedRecoveryHandoff) {
            loggedRecoveryHandoff = false;
            Logging.Log("[OCoop] PATCH-0041 P1 Abyss recovery camera hold released after state exit p1=%p p2=%p",
                        (void*)tracked, partner);
        }
#endif

        if (terminalHandoff || fallingHandoff || recoveryHandoff) {
            out[0] = pp[0];
            out[1] = pp[1];
            out[2] = pp[2];
#if PATCH_0008_ENABLED
            patch0008::ObserveSeparation(0.0f, 0.0f, 0.0f, false);
#endif
            if (fallingHandoff && !loggedEarlyHandoff) {
                loggedEarlyHandoff = true;
#if PATCH_0040_ENABLED
#if PATCH_0046_ENABLED
                Logging.Log("[OCoop] PATCH-0046 native no-ground P1 cliff-camera handoff to P2 oneHeart=%d below=%.1f fallSpeed=%.1f p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            oneHeart ? 1 : 0, belowPartner, fallingSpeed,
                            tp[0], tp[1], tp[2], pp[0], pp[1], pp[2]);
#else
                Logging.Log("[OCoop] PATCH-0040 health-independent P1 cliff-camera handoff to P2 oneHeart=%d below=%.1f fallSpeed=%.1f p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            oneHeart ? 1 : 0, belowPartner, fallingSpeed,
                            tp[0], tp[1], tp[2], pp[0], pp[1], pp[2]);
#endif
#else
                Logging.Log("[OCoop] PATCH-0038 early P1 cliff-camera handoff to P2 below=%.1f fallSpeed=%.1f p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            belowPartner, fallingSpeed, tp[0], tp[1], tp[2],
                            pp[0], pp[1], pp[2]);
#endif
            }
            if (terminalHandoff && !loggedTerminalHandoff) {
                loggedTerminalHandoff = true;
                Logging.Log("[OCoop] PATCH-0038 terminal P1 camera target handed to live P2 p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            tp[0], tp[1], tp[2], pp[0], pp[1], pp[2]);
            }
            return;
        }

#if PATCH_0042_ENABLED
        /* ActorCameraTarget tracks P1, so symmetric P2 exclusion does not need
         * to replace `out`: Orig already produced P1's complete target. Merely
         * skip midpoint composition and remove P2 from separation/zoom while
         * P2 is falling, terminal, or in the outer Abyss recovery state. */
        const bool p1LiveForP2 = p1Tracked && !patch0009::sP1Terminal &&
                                 !p1Abyss;
        const bool p2TerminalExclusion = p1LiveForP2 && p2IsPlayer &&
                                          patch0009::sP2Terminal;
        const bool p2RecoveryExclusion = p1LiveForP2 && p2IsPlayer && p2Abyss;
        bool p2FallingExclusion = false;
        float p2BelowP1 = 0.0f;
        float p2FallingSpeed = 0.0f;
        if (p1LiveForP2 && p2IsPlayer && !patch0009::sP2Terminal &&
            !p2Abyss) {
            auto getGravity = OcoopFn<const float* (*)(const void*)>(
                PatchOffsets::AlGetGravity);
            auto getVelocity = OcoopFn<const float* (*)(const void*)>(
                PatchOffsets::AlGetVelocity);
            const float* gravity = getGravity((const void*)partner);
            const float* velocity = getVelocity((const void*)partner);
            if (gravity != nullptr && velocity != nullptr) {
                p2BelowP1 = (pp[0] - tp[0]) * gravity[0] +
                            (pp[1] - tp[1]) * gravity[1] +
                            (pp[2] - tp[2]) * gravity[2];
                p2FallingSpeed = velocity[0] * gravity[0] +
                                 velocity[1] * gravity[1] +
                                 velocity[2] * gravity[2];
                p2FallingExclusion =
                    p2BelowP1 >= PATCH_0038_FALL_BELOW_PARTNER &&
                    p2FallingSpeed >= PATCH_0038_FALL_SPEED;
#if PATCH_0046_ENABLED
                p2FallingExclusion =
                    p2FallingExclusion &&
                    cliffcamera::HasNoReachableGround((const void*)partner);
#endif
            }
        }

        static bool loggedP2FallExclusion = false;
        static bool loggedP2TerminalExclusion = false;
        static bool loggedP2RecoveryExclusion = false;
        if (!p2FallingExclusion)
            loggedP2FallExclusion = false;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_063.inc"
#endif
        if (!patch0009::sP2Terminal)
            loggedP2TerminalExclusion = false;
        if (p2RecoveryExclusion && !loggedP2RecoveryExclusion) {
            loggedP2RecoveryExclusion = true;
            Logging.Log("[OCoop] PATCH-0042 P2 Abyss recovery excluded from live-P1 camera begin p1=%p p2=%p",
                        (void*)tracked, partner);
        } else if (!p2RecoveryExclusion && loggedP2RecoveryExclusion) {
            loggedP2RecoveryExclusion = false;
            Logging.Log("[OCoop] PATCH-0042 P2 Abyss recovery camera exclusion released after state exit p1=%p p2=%p",
                        (void*)tracked, partner);
        }

        if (p2FallingExclusion || p2TerminalExclusion || p2RecoveryExclusion) {
#if PATCH_0008_ENABLED
            patch0008::ObserveSeparation(0.0f, 0.0f, 0.0f, false);
#endif
            if (p2FallingExclusion && !loggedP2FallExclusion) {
                loggedP2FallExclusion = true;
#if PATCH_0046_ENABLED
                Logging.Log("[OCoop] PATCH-0046 native no-ground P2 excluded from live-P1 camera below=%.1f fallSpeed=%.1f p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            p2BelowP1, p2FallingSpeed, tp[0], tp[1], tp[2],
                            pp[0], pp[1], pp[2]);
#else
                Logging.Log("[OCoop] PATCH-0042 P2 cliff fall excluded from live-P1 camera below=%.1f fallSpeed=%.1f p1=(%.0f,%.0f,%.0f) p2=(%.0f,%.0f,%.0f)",
                            p2BelowP1, p2FallingSpeed, tp[0], tp[1], tp[2],
                            pp[0], pp[1], pp[2]);
#endif
            }
            if (p2TerminalExclusion && !loggedP2TerminalExclusion) {
                loggedP2TerminalExclusion = true;
                Logging.Log("[OCoop] PATCH-0042 terminal P2 excluded from live-P1 camera p1=%p p2=%p",
                            (void*)tracked, partner);
            }
            return;
        }
#endif
#endif

        const float dx = (pp[0] - tp[0]) * 0.5f;
        const float dz = (pp[2] - tp[2]) * 0.5f;
        float heightOffset = (pp[1] - tp[1]) * 0.25f;
        if (heightOffset < -300.0f)
            heightOffset = -300.0f;
        else if (heightOffset > 300.0f)
            heightOffset = 300.0f;
        out[0] += dx;
        out[1] += heightOffset;
        out[2] += dz;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_067.inc"
#include "program/diagnostics_private/fragment_069.inc"
#include "program/diagnostics_private/fragment_072.inc"
#include "program/diagnostics_private/fragment_076.inc"
#endif

#if PATCH_0008_ENABLED
        /* Feed only scalar, current-frame separation to the final-pose hook.
         * No actor pointer survives this callback. */
        patch0008::ObserveSeparation(pp[0] - tp[0], pp[1] - tp[1], pp[2] - tp[2]);
#endif

        static unsigned calls = 0;
        static unsigned logged = 0;
        if ((calls++ % 120) == 0 && logged < 40) {
            logged++;
            Logging.Log("[OCoop] PATCH-0004 midpoint tracked=%p partner=%p tp=(%.0f,%.0f) pp=(%.0f,%.0f) d=(%.0f,%.0f)",
                        (void*)tracked, partner, tp[0], tp[2], pp[0], pp[2], dx, dz);
        }
    }
};
#endif

#if PATCH_0025_ENABLED
/* Shared-camera stick merge - see the kill-switch comment. Call-boundary
 * trampoline, so float use is safe. vtable+0x1a8 = PlayerActorBase::
 * getPlayerInfo (decomp virtual order; the native body reads the same slot);
 * PlayerInfo+0x80 = mInput (17th pointer, OdysseyDecomp PlayerInfo.h,
 * sizeof 0x150). Logging: 4 liveness samples + 16 override samples per boot,
 * zero steady-state log traffic. */
HOOK_DEFINE_TRAMPOLINE(Patch0025CameraStickP2) {
    static void Callback(float* out, const void* anchor) {
        Orig(out, anchor);
        if (out == nullptr || !IsPtr8((uintptr_t)anchor))
            return;
        uintptr_t p2 = (uintptr_t)players::ActorAt(anchor, 1);
        if (!IsPtr8(p2))
            return;  /* solo play or P2 not registered: native behavior */
        uintptr_t vt = *(uintptr_t*)p2;
        if (!IsPtr8(vt))
            return;
        auto getPlayerInfo = *(void* (**)(uintptr_t))(vt + 0x1a8);
        uintptr_t info = (uintptr_t)getPlayerInfo(p2);
        if (!IsPtr8(info))
            return;
        uintptr_t input = *(uintptr_t*)(info + PatchOffsets::PlayerInfoInput);
        if (!IsPtr8(input))
            return;
        auto getStickCameraRaw =
            OcoopFn<const float* (*)(uintptr_t)>(PatchOffsets::PlayerInputGetStickCameraRaw);
        const float* s2 = getStickCameraRaw(input);
        if (s2 == nullptr)
            return;
        float m1 = out[0] * out[0] + out[1] * out[1];
        float m2 = s2[0] * s2[0] + s2[1] * s2[1];
        static unsigned sLive = 0, sP2 = 0;
        if (sLive < 4) {
            sLive++;
            Logging.Log("[OCoop] PATCH-0025 camera stick consumer live p1=(%.2f,%.2f) p2=(%.2f,%.2f)",
                        out[0], out[1], s2[0], s2[1]);
        }
        constexpr float kDeadzoneSq = 0.01f;  /* |stick| > 0.1 */
        if (m2 > kDeadzoneSq && m2 > m1) {
            out[0] = s2[0];
            out[1] = s2[1];
            if (sP2 < 16) {
                sP2++;
                Logging.Log("[OCoop] PATCH-0025 camera stick src=p2 |p1|2=%.3f |p2|2=%.3f n=%u",
                            m1, m2, sP2);
            }
        }
    }
};
#endif

#if PATCH_0007_ENABLED
/* Trampoline on CameraPoserFollowLimit::calcDistanceRaw() const @ 0x0c8b9c.
 * Orig keeps Odyssey's native curve/request/collision behavior; this only
 * scales the final raw distance returned to the existing FollowLimit movement. */
HOOK_DEFINE_TRAMPOLINE(Patch0007CoopCameraZoom) {
    static float Callback(void* self) {
        float distance = Orig(self);
        return patch0007::ScaleRawDistance(distance, self);
    }
};
#endif

#if PATCH_0008_ENABLED
 
HOOK_DEFINE_TRAMPOLINE(Patch0008CoopCameraFinalZoom) {
    static void Callback(void* self, void* camera) {
        Orig(self, camera);

        uintptr_t out = (uintptr_t)camera;
        if (!IsPtr8(out))
            return;

        float* eye = (float*)(out + 0x38);
        const float* at = (const float*)(out + 0x44);
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_070.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS && (DIAG_0044_ENABLED || DIAG_0045_ENABLED)
        const float diagNativeEye[3] = {eye[0], eye[1], eye[2]};
#endif
#if OCOOP_GAME == 130
        if (players::MetroActive()) { patch0008::sViewTicks = 0; return; }
#endif
        patch0008::ScaleFinalPose(eye, at, self);
        patch0008::CaptureView(eye, at, reinterpret_cast<const float*>(out + 0x50), self);
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_075.inc"
#endif
    }
};
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_036.inc"
#endif

#if PATCH_0006_ENABLED
/* Trampoline on PlayerActorHakoniwa::control() @ 0x420630 — runs once per
 * player per frame. All player fields used here are Ghidra-proven pointer
 * chains from the checkDeathArea decompilation (run 20260709-215354):
 * +0x148 HackCap*, +0x1f0 PlayerBindKeeper*, +0x1f8 PlayerCarryKeeper*,
 * +0x200 PlayerEquipmentUser*, +0x208 PlayerHackKeeper* (+0x70 = current
 * hack), +0x270 PlayerRecoverySafetyPoint*, +0x3b8 PlayerStateAbyss*. */
HOOK_DEFINE_TRAMPOLINE(Patch0006OutOfViewBubble) {
    static void Callback(void* self) {
        Orig(self);

        uintptr_t player = (uintptr_t)self;
        if (!IsPtr8(player))
            return;

        p0debug::Tick(self);

#if PATCH_0010_ENABLED
        /* PATCH-0010 uses this existing live per-player control path as its
         * frame counter source. This runs before PATCH-0006's bubble selector
         * and changes none of that selector's behavior. */
        patch0009::TickTerminal(self);
#endif

#if PATCH_0014_ENABLED
        /* v8 demo-end HUD restore: level-triggered on "no demo active while
         * the scene-layout end hid our counter". No hook of its own. */
        p2hud::TickDemoRestore(self);
#endif
#if PATCH_0019_ENABLED && PATCH_0014_ENABLED
        coinrace::TickDemoRestore(self);
#endif

        auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
        auto isDeadStatus = OcoopFn<bool (*)(const void*)>(PatchOffsets::PlayerFunctionIsPlayerDeadStatus);
        auto isNerve = OcoopFn<bool (*)(const void*, const void*)>(PatchOffsets::AlIsNerve);
        auto recoveryIsValid = OcoopFn<bool (*)(void*)>(PatchOffsets::RecoveryIsValid);
        const void* nrvAbyss =
            (const void*)exl::util::modules::GetTargetOffset(PatchOffsets::NrvPlayerActorHakoniwaAbyss);

#if PATCH_0014_ENABLED && PATCH_0014_CAPTURE_RESTORE_ENABLED
        /* Capture-scoped one-shot restore at the proven always-live entry,
         * before any holder/partner early return. Scan all holder slots because
         * the captured player's own callback is not a reliable anchor. */
        {
            static bool sPrevAnyHack = false;
            static unsigned sTicksSinceStart = 0;
            static bool sRestoreChecked = false;
            uintptr_t slotHack[4] = {0, 0, 0, 0};
            for (int hi = 0; hi < 4; hi++) {
                void* hp = players::ActorAt((const void*)player, hi);
                if (!IsPtr8((uintptr_t)hp))
                    continue;
                slotHack[hi] = players::CaptureOf(hp).sensor;
            }
            const bool anyHack = slotHack[0] != 0 || slotHack[1] != 0 ||
                                 slotHack[2] != 0 || slotHack[3] != 0;
            if (anyHack && !sPrevAnyHack) {
                sTicksSinceStart = 0;
                sRestoreChecked = false;
            } else if (anyHack && sTicksSinceStart < 240) {
                sTicksSinceStart++;
            } else if (!anyHack) {
                sTicksSinceStart = 0;
                sRestoreChecked = false;
            }
            if (anyHack && !sRestoreChecked && sTicksSinceStart >= 240) {
                sRestoreChecked = true;
                p2hud::RestoreAfterCapture(sTicksSinceStart);
            }
            sPrevAnyHack = anyHack;
        }
#endif

        /* Locate self in the holder + find the partner (live, never cached). */
        const auto roster = players::RosterAt(self);
        const int selfIdx = roster.ContextFor(self, players::sQuery.generation).Slot(players::sQuery.generation);
        const int partnerIdx = roster.PartnerSlot(self, players::sQuery.generation);
        void* partner = roster.At(partnerIdx, players::sQuery.generation);

#if OCOOP_GAME == 130
        // FullKey emulated controllers must use the standard player 1/2 Npad
        // ordering. Fail closed on composite, reordered or ambiguous ports.
        if (selfIdx >= 0 && selfIdx < 2) {
            const auto motionPorts = players::ControllerPorts();
            const bool solo = !patch0052::IsTwoPlayer() && selfIdx == 0;
            const bool portsOk = ocoop::motion::StandardPorts(motionPorts.first, motionPorts.second, solo) &&
                (solo || motionPorts.Distinct(players::sQuery.generation));
            const bool active = portsOk && !players::TransitionActive() && (!ocoop::config::Get().debugMenuEnabled || !p0debug::sMenu.visible) &&
                crazycap::shopPort.load(std::memory_order_relaxed) < 0 &&
                !crazycap::p2Closet &&
                players::ActorStatus(self, selfIdx) == players::Availability::Active &&
                !OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor)(self) &&
                !isDeadStatus(self) && !isNerve(self, nrvAbyss) &&
                wardrobe_trace::InputDisabled(self) == 0;
            motionassist::Tick(selfIdx, active, motionPorts.first, motionPorts.second);
        }
#endif
        if (selfIdx < 0 || selfIdx >= 4 || partnerIdx < 0 || partnerIdx >= 4 ||
            !IsPtr8((uintptr_t)partner))
            return;

#if OCOOP_GAME == 130
        if (selfIdx == 0 && partnerIdx == 1 && ocoop::config::Get().wardrobeInputExperiment)
            crazycap::Control(self, partner);
#endif
        wardrobe_trace::Control(self, selfIdx, partner, partnerIdx);
        auto& state = separationbubble::sPlayers[selfIdx];
        auto& partnerState = separationbubble::sPlayers[partnerIdx];
#if PATCH_0008_ENABLED
        const bool viewFresh = patch0008::sViewTicks > 0;
        if (viewFresh)
            --patch0008::sViewTicks;
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_037.inc"
#endif

        const auto& settings = ocoop::config::Get();
        bool manual = false;
#if OCOOP_GAME == 130
        const auto ports = players::ControllerPorts();
        const int port = selfIdx == 0 ? ports.first : ports.second;
        const bool connected = selfIdx < 2 && ports.Distinct(players::sQuery.generation) &&
            OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected)(port);
        const bool held = connected && OcoopFn<bool (*)(int)>(0x5d0fd0)(port) && OcoopFn<bool (*)(int)>(0x5d1080)(port);
        manual = held && !state.bumpersHeld;
        state.bumpersHeld = held;
        const bool triggers = connected && OcoopFn<bool (*)(int)>(0x5d0e70)(port) &&
            OcoopFn<bool (*)(int)>(0x5d0f20)(port);
        const bool summon = triggers && !state.triggersHeld;
        state.triggersHeld = triggers;
#endif
        const unsigned holdFrames = ocoop::config::BubbleHoldFrames();
        const unsigned cooldownFrames = ocoop::config::BubbleCooldownFrames();
        if (state.cooldown > 0)
            state.cooldown--;

        const auto selfCapture = players::CaptureOf(self);
        const auto partnerCapture = players::CaptureOf(partner);
        uintptr_t hackKeeper = selfCapture.keeper;
        uintptr_t selfHack = selfCapture.sensor;
        uintptr_t partnerHack = partnerCapture.sensor;
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_038.inc"
#endif

        // Leave scripted demos in control and avoid starting a second recovery
        // when either player is dead or already in the native Abyss state.
        const auto isActiveDemo =
            OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
#if OCOOP_GAME == 130
        // An ElectricWire is a single capture and can intentionally move its
        // rider out of range. Don't cancel it or bubble either player for
        // separation while the wire is in control.
        const bool transit = partywarp::Control(selfIdx, self, partner);
        const bool wireTravel = transit || pylon::CapturedWire(self) || pylon::CapturedWire(partner);
#else
        constexpr bool wireTravel = false;
#endif
        if (wireTravel || isActiveDemo(self) || isActiveDemo(partner) ||
            isDeadStatus(self) || isDeadStatus(partner) ||
            isNerve((const void*)player, nrvAbyss) || isNerve(partner, nrvAbyss)) {
            state.grace.frames = 0;
            state.outsideGrace.frames = 0;
            state.manualAfterUncapture = false;
            state.hasPreviousPosition = false;
            state.speed = 0.0f;
#if PATCH_0045_ENABLED
            distancebubblecamera::CancelCapturePending(selfIdx);
#endif
#if PATCH_0043_ENABLED
            state.destinationBlocked = false;
#endif
            return;
        }
         
#if OCOOP_GAME == 130
        if (summon && !manual && (bool(selfHack) != bool(partnerHack)) &&
            players::ActorStatus(self, selfIdx) == players::Availability::Active &&
            players::ActorStatus(partner, partnerIdx) == players::Availability::Active)
            uproot::Summon(selfHack ? selfCapture : partnerCapture, selfHack ? partner : self);
#endif
        (void)partnerHack;

        const float* sp = getTrans((const void*)player);
        const float* pp = getTrans(partner);
        if (sp == nullptr || pp == nullptr) {
            state.grace.frames = 0;
            state.outsideGrace.frames = 0;
            return;
        }

        /* Update own speed EMA every frame (units/frame; running ~10-25).
         * Skip teleport artifacts (bubble placement, scene warp). */
        if (state.hasPreviousPosition) {
            float mx = sp[0] - state.previousPosition[0];
            float my = sp[1] - state.previousPosition[1];
            float mz = sp[2] - state.previousPosition[2];
            float step = __builtin_sqrtf(mx * mx + my * my + mz * mz);
            if (step < 500.0f)
                state.speed += (step - state.speed) * 0.01f;
        }
        state.previousPosition[0] = sp[0];
        state.previousPosition[1] = sp[1];
        state.previousPosition[2] = sp[2];
        state.hasPreviousPosition = true;

        float dx = sp[0] - pp[0], dy = sp[1] - pp[1], dz = sp[2] - pp[2];
        float dist2 = dx * dx + dy * dy + dz * dz;
        bool apart = dist2 > settings.bubbleDistance * settings.bubbleDistance;

        /* Throttled status line (only from the non-primary player's hook so
         * the pair is logged once): distance + both players' speed EMAs (the
         * v2 idle-selector inputs). */
        if (selfIdx != 0) {
            static unsigned calls = 0;
            static unsigned logged = 0;
            if (apart && (calls++ % 120) == 0 && logged < 60) {
                logged++;
                Logging.Log("[OCoop] PATCH-0006 status dist=%.0f hold=%u cooldown=%u emaSelf=%.1f emaPartner=%.1f",
                            __builtin_sqrtf(dist2), state.grace.frames, state.cooldown,
                            state.speed, partnerState.speed);
            }
        }

        // The earlier recovery path only runs when the shared follow camera
        // clearly sees one player and the other is entirely outside its bounds.
        bool selfOutside = false;
        bool partnerOutside = false;
#if PATCH_0008_ENABLED
        const float minScreenDistance = settings.bubbleDistance * 0.45f;
        if (viewFresh && dist2 > minScreenDistance * minScreenDistance &&
            selfHack == 0 && partnerHack == 0) {
            using ocoop::camera::Visibility;
            const auto selfView = patch0008::sView.Classify({sp[0], sp[1], sp[2]});
            const auto partnerView = patch0008::sView.Classify({pp[0], pp[1], pp[2]});
            selfOutside = selfView == Visibility::Outside && partnerView == Visibility::Inside;
            partnerOutside = partnerView == Visibility::Outside && selfView == Visibility::Inside;
        }
#endif
        const bool selfIdle = state.speed * 2.0f < partnerState.speed;
        const bool partnerIdle = partnerState.speed * 2.0f < state.speed;
        const bool electedByDistance = selfIdx == 0 ? selfIdle : !partnerIdle;
        // When the camera identifies the lagging player, don't bubble the
        // visible teammate just because their movement happens to be slower.
        const bool distanceEligible = apart && (selfOutside || (!partnerOutside && electedByDistance));
        const bool ready = state.cooldown == 0;
        constexpr unsigned outsideGraceFrames = 27; // 450 ms at Odyssey's 60 Hz.
        const bool distanceElapsed = state.grace.Tick(ready && distanceEligible, holdFrames);
        const bool outsideElapsed = state.outsideGrace.Tick(ready && selfOutside, outsideGraceFrames);
        manual = manual || (state.manualAfterUncapture && !selfHack);
        state.manualAfterUncapture = false;
        const bool eligible = manual || (ready && (distanceEligible || selfOutside));
        if (!eligible) {
#if PATCH_0045_ENABLED
            distancebubblecamera::CancelCapturePending(selfIdx);
#endif
#if PATCH_0043_ENABLED
            state.destinationBlocked = false;
#endif
            return;
        }
#if PATCH_0043_ENABLED
        const bubblesafety::DestinationState destination =
            bubblesafety::Evaluate(partner);
        if (!destination.IsSafe() ||
            patch0009::IsTerminalPartner(partner)) {
#if PATCH_0045_ENABLED
            /* The confirmed disturbing shift begins during rocket exit, before
             * FIRE. Start priority only from the unambiguous capture signal and
             * retain it across the later airborne/grounded countdown states. */
            if (destination.captured)
                distancebubblecamera::BeginCapturePending(selfIdx);
#endif
            if (!state.destinationBlocked) {
                state.destinationBlocked = true;
                Logging.Log("[OCoop] PATCH-0043 trigger HELD idx=%d partner=%p ground=%d water=%d capture=%d keeper=%d collider=%d",
                            selfIdx, partner, destination.grounded ? 1 : 0,
                            destination.inWater ? 1 : 0,
                            destination.captured ? 1 : 0,
                            destination.keeperValid ? 1 : 0,
                            destination.colliderValid ? 1 : 0);
            }
            return;
        }
        if (state.destinationBlocked) {
            state.destinationBlocked = false;
            Logging.Log("[OCoop] PATCH-0043 trigger gate OPEN idx=%d partner=%p grace=%u/%u",
                        selfIdx, partner, state.grace.frames, holdFrames);
        }
#endif
        if (!manual && !distanceElapsed && !outsideElapsed)
            return;
        state.grace.frames = 0;
        state.outsideGrace.frames = 0;

         
        if (selfHack != 0) {
#if PATCH_0045_ENABLED
            distancebubblecamera::CancelCapturePending(selfIdx);
#endif
            auto cancelHackArea =
                OcoopFn<bool (*)(void*)>(PatchOffsets::PlayerHackKeeperCancelHackArea);
            bool ok = IsPtr8(hackKeeper) ? cancelHackArea((void*)hackKeeper) : false;
            Logging.Log("[OCoop] PATCH-0006 v3 unhack-for-bubble idx=%d dist=%.0f ok=%d",
                        selfIdx, __builtin_sqrtf(dist2), ok ? 1 : 0);
            state.manualAfterUncapture = manual && ok;
            state.cooldown = ok ? 120 : cooldownFrames;
            return;
        }

        /* Recovery must be valid (PATCH-0002-forced enable + hasSafety), or
         * the Abyss state's appear() would take the Fall path and KILL the
         * player instead of bubbling. */
        uintptr_t recovery = *(uintptr_t*)(player + 0x270);
        if (!IsPtr8(recovery) || !recoveryIsValid((void*)recovery)) {
#if PATCH_0045_ENABLED
            distancebubblecamera::CancelCapturePending(selfIdx);
#endif
            Logging.Log("[OCoop] PATCH-0006 skip: recovery not valid (recovery=%p)", (void*)recovery);
            state.cooldown = cooldownFrames;
            return;
        }

        uintptr_t hackCap = *(uintptr_t*)(player + 0x148);
        uintptr_t bindKeeper = *(uintptr_t*)(player + 0x1f0);
        uintptr_t carryKeeper = *(uintptr_t*)(player + 0x1f8);
        uintptr_t equipUser = *(uintptr_t*)(player + 0x200);
        uintptr_t stateAbyss = *(uintptr_t*)(player + 0x3b8);
        if (!IsPtr8(hackCap) || !IsPtr8(bindKeeper) || !IsPtr8(carryKeeper) ||
            !IsPtr8(equipUser) || !IsPtr8(stateAbyss)) {
#if PATCH_0045_ENABLED
            distancebubblecamera::CancelCapturePending(selfIdx);
#endif
            Logging.Log("[OCoop] PATCH-0006 skip: bad player fields cap=%p bind=%p carry=%p equip=%p abyss=%p",
                        (void*)hackCap, (void*)bindKeeper, (void*)carryKeeper,
                        (void*)equipUser, (void*)stateAbyss);
            state.cooldown = cooldownFrames;
            return;
        }

        auto forceRecovery = OcoopFn<void (*)(void*, void*, void*, void*, void*, void*)>(
            PatchOffsets::PlayerForceRecoveryHelper);
        Logging.Log("[OCoop] PATCH-0006 FIRE idx=%d reason=%s dist=%.0f emaSelf=%.1f emaPartner=%.1f player=%p partner=%p",
                    selfIdx, manual ? "manual" : outsideElapsed ? "outside-frame" : "distance",
                    __builtin_sqrtf(dist2), state.speed, partnerState.speed,
                    (void*)player, partner);
#if PATCH_0045_ENABLED
        distancebubblecamera::Arm(selfIdx);
#endif
        forceRecovery((void*)player, (void*)hackCap, (void*)carryKeeper,
                      (void*)bindKeeper, (void*)equipUser, (void*)stateAbyss);
        state.cooldown = cooldownFrames;
        partnerState.grace.frames = 0;
        partnerState.outsideGrace.frames = 0;
    }
};
#endif

#if PATCH_0009_ENABLED
/* P2-only gates. P1 always reaches Orig and retains exact vanilla health,
 * invulnerability, HUD, and global game-over behavior. */
HOOK_DEFINE_TRAMPOLINE(Patch0009P2Damage) {
    static void Callback(void* self, int damageInvalid) {
        if (patch0009::HandleDamage(self, damageInvalid, false
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_039.inc"
#endif
        ))
            return;
        Orig(self, damageInvalid);
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0009P2DamageForce) {
    static void Callback(void* self, int damageInvalid) {
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_040.inc"
#endif
        if (patch0009::HandleDamage(self, damageInvalid, true
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_041.inc"
#endif
        ))
            return;
        Orig(self, damageInvalid);
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0009P2Dead) {
    static void Callback(void* self) {
        uintptr_t keeper = (uintptr_t)self;
        void* actor = IsPtr8(keeper) ? *(void**)keeper : nullptr;
        if (!patch0009::IsP2(actor)) {
            Orig(self);
            return;
        }

        /* Fail-safe for P2 paths that call dead() directly (press/sink/etc.).
         * Never let them poison P1's shared GameData life counter. */
#if PATCH_0010_ENABLED
#if PATCH_0018_ENABLED
        patch0009::BeginP2TerminalFromDead(actor, "keeper-dead");
#else
        patch0009::BeginP2Terminal(actor, "keeper-dead");
#endif
#else
        patch0009::StartPlayerRecovery(actor, "dead", false);
#endif
    }
};
#endif

#if PATCH_0038_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
/* Ghidra 20260720-182129/183454: CameraStopJudge::isStop returns true for
 * CameraStopArea (+0x08) or death-stop (+0x09), except invalid-demo (+0x0a)
 * forces false. CameraPoseUpdater::exeActive enters Stop on true, and exeStop
 * remains there while true. PATCH-0037 proved suppressing the observed tuple
 * keeps poser output live but does not retarget it. PATCH-0038 retains this
 * prerequisite while its calcTrans route supplies surviving P2 as subject. */
HOOK_DEFINE_TRAMPOLINE(Patch0038P1SurvivorCameraStopArea) {
    static bool Callback(const void* self) {
        const bool stock = Orig(self);
        static bool loggedThisEpisode = false;
        if (!patch0009::sP1Terminal) {
            loggedThisEpisode = false;
            return stock;
        }
        if (!stock || !patch0009::sP2HealthValid ||
            patch0009::sP2Terminal || !IsPtr8((uintptr_t)self))
            return stock;

        const unsigned char* judge = (const unsigned char*)self;
        const bool inArea = judge[8] != 0;
        const bool deathStop = judge[9] != 0;
        const bool invalidDemo = judge[10] != 0;
        if (!inArea || deathStop || invalidDemo)
            return stock;

        if (!loggedThisEpisode) {
            loggedThisEpisode = true;
            Logging.Log("[OCoop] PATCH-0038 p1 terminal CameraStopArea suppressed for live-P2 target handoff");
        }
        return false;
    }
};
#endif

#if PATCH_0010_ENABLED
/* Static evidence (Ghidra 20260710-234848): the stock helper resolves player
 * index 0 even when its actor argument is P2. Override only the P2 terminal
 * episode so PlayerStateDamageLife can select its own native Dead nerve; every
 * non-P2 call retains the exact stock result. */
HOOK_DEFINE_TRAMPOLINE(Patch0010P2DeadStatus) {
    static bool Callback(const void* actor) {
        if (patch0009::IsP2((void*)actor))
            return patch0009::sP2Terminal;
        bool stock = Orig(actor);
        bool p1 = stock && patch0009::IsP1((void*)actor);
        if (p1)
            patch0009::BeginP1Terminal((void*)actor, "native-dead-status");
        return stock;
    }
};

/* Ghidra 20260710-235537: state+0x18 is its actor and state+0x38 is the
 * PlayerAnimator. The game itself ends this state when isAnimEnd() becomes
 * true, so sample that exact predicate before calling Orig. */
HOOK_DEFINE_TRAMPOLINE(Patch0010P2DamageLifeDead) {
    static void Callback(void* state) {
        uintptr_t self = (uintptr_t)state;
        uintptr_t actor = IsPtr8(self) ? *(uintptr_t*)(self + 0x18) : 0;
        uintptr_t animator = IsPtr8(self) ? *(uintptr_t*)(self + 0x38) : 0;
        bool animationEnded = false;
        bool tracked = IsPtr8(actor) &&
            ((patch0009::sP1Terminal && patch0009::IsP1((void*)actor)) ||
             (patch0009::sP2Terminal && patch0009::IsP2((void*)actor)));
        if (tracked && IsPtr8(animator)) {
            auto isAnimEnd = OcoopFn<bool (*)(const void*)>(PatchOffsets::PlayerAnimatorIsAnimEnd);
            animationEnded = isAnimEnd((const void*)animator);
        }
        patch0009::NoteDeadState(state, animationEnded);
        Orig(state);
    }
};
#endif

#if PATCH_0033_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
/* Fresh Ghidra 20260720-102845: checkDeathArea calls sub_4273f4 at 0x4273e8.
 * Orig performs cap/bind/carry/equipment cleanup, prepareRecovery, and finally
 * queues NrvAbyss. Preserve all cleanup, then replace only that terminal P2
 * caller's queued nerve with the verified native Damage nerve. Other native
 * callers and PATCH-0010's subsdk delayed-respawn call retain Orig unchanged. */
HOOK_DEFINE_TRAMPOLINE(Patch0033P2TerminalForceRecoveryToDamage) {
    static void Callback(void* actor, void* hackCap, void* carryKeeper,
                         void* bindKeeper, void* equipUser, void* stateAbyss) {
        const uintptr_t base =
            (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        const uintptr_t callerNso = lr >= base ? lr - base : 0;

        Orig(actor, hackCap, carryKeeper, bindKeeper, equipUser, stateAbyss);

        if (callerNso != (uintptr_t)PatchOffsets::ForceRecoveryCliffReturn ||
            !patch0009::sP2Terminal || !patch0009::IsP2(actor))
            return;

        auto setNerve = OcoopFn<void (*)(void*, const void*)>(PatchOffsets::AlSetNerve);
        const void* damageNerve = (const void*)exl::util::modules::GetTargetOffset(
            PatchOffsets::NrvPlayerActorHakoniwaDamage);
        setNerve(actor, damageNerve);
        Logging.Log("[OCoop] PATCH-0033 p2 terminal producer Abyss->Damage caller_nso=0x%lx actor=%p hp=%d",
                    (unsigned long)callerNso, actor, patch0009::sP2Health);
    }
};
#endif

#if PATCH_0034_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
/* Fresh Ghidra listing 20260720-134150: after PlayerDamageKeeper::dead at
 * 0x427330, checkDeathArea prepares x1=NrvAbyss, x0=actor, executes the safe
 * non-PC-relative str at 0x427380, then BL al::setNerve at 0x427384. The hook
 * runs before the str; changing x1 survives that instruction into the BL. This
 * site is reached only by the direct terminal-death branch, so no health-sidecar
 * gate is needed and all P2/helper recovery behavior remains separate. */
HOOK_DEFINE_INLINE(Patch0034P1DirectDeadToDamage) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        void* actor = (void*)ctx->X[0];
        if (!patch0009::IsP1(actor))
            return;

        const uintptr_t abyssNerve = ctx->X[1];
        const uintptr_t damageNerve =
            (uintptr_t)exl::util::modules::GetTargetOffset(
                PatchOffsets::NrvPlayerActorHakoniwaDamage);
        ctx->X[1] = damageNerve;
        Logging.Log("[OCoop] PATCH-0034 p1 direct-dead producer Abyss->Damage actor=%p nerve=%p->%p",
                    actor, (void*)abyssNerve, (void*)damageNerve);
    }
};
#endif

#if PATCH_0015_ENABLED
/* StageSceneStateMiss::checkMiss is the sole selector that enters the global
 * miss state. Native code checks only holder index 0. Preserve vanilla behavior
 * when no P2 is registered; in co-op allow the miss only while P1's native dead
 * status overlaps P2's private terminal episode. HOOK_DEFINE_REPLACE does not
 * allocate an original-instruction trampoline, keeping inventory at 19/20. */
HOOK_DEFINE_REPLACE(Patch0015TeamMissGate) {
    static bool Callback(const void* self) {
        uintptr_t state = (uintptr_t)self;
        if (!IsPtr8(state))
            return false;
        uintptr_t scene = *(uintptr_t*)(state + 0x18);
        if (!IsPtr8(scene))
            return false;

        auto isDeadStatus = OcoopFn<bool (*)(const void*)>(
            PatchOffsets::PlayerFunctionIsPlayerDeadStatus);
        const void* holder = players::HolderFromScene((const void*)scene);
        if (!IsPtr8((uintptr_t)holder))
            return false;
        const auto roster = players::RosterFromHolder(holder);
        void* p1 = roster.At(0, players::sQuery.generation);
        if (!IsPtr8((uintptr_t)p1))
            return false;

        bool p1Dead = isDeadStatus(p1);
        /* PlayerHolder +0x0c is the proven registered player count. Preserve
         * vanilla single-player behavior without an out-of-range index read. */
        int playerNum = *(const int*)((uintptr_t)holder + 0x0c);
        if (playerNum < 2)
            return p1Dead;
        void* p2 = roster.At(1, players::sQuery.generation);
        if (!IsPtr8((uintptr_t)p2))
            return p1Dead;
        bool teamDead = p1Dead && patch0009::sP2Terminal;

        static int lastGate = -1;
        int gate = !p1Dead ? 0 : (teamDead ? 2 : 1);
        if (gate != lastGate) {
            lastGate = gate;
            if (gate == 1) {
                Logging.Log("[OCoop] PATCH-0015 full miss suppressed p1Down=1 p2Down=0 delaySeconds=%.2f",
                            ocoop::config::Get().respawnDelaySeconds);
            } else if (gate == 2) {
                Logging.Log("[OCoop] PATCH-0015 full miss allowed p1Down=1 p2Down=1");
            }
        }
        return teamDead;
    }
};
#endif

#if PATCH_0009_ENABLED
// These native judges consult the save-file life counter before the
// actor-specific death animation. Preserve each judge's second condition.
HOOK_DEFINE_TRAMPOLINE(PlayerDeadJudge) {
    static bool Callback(const void* judge) {
        void* actor = static_cast<void* const*>(judge)[1];
        if (!patch0009::sP2HealthValid || !patch0009::IsP2(actor))
            return Orig(judge);
        auto actorDead = OcoopFn<bool (*)(const void*)>(PatchOffsets::ActorIsDead);
        return ocoop::health::IsDown(patch0009::sP2Health, patch0009::sP2Terminal)
            || actorDead(actor);
    }
};
HOOK_DEFINE_TRAMPOLINE(PlayerDeathDrawJudge) {
    static bool Callback(const void* judge) {
        auto fields = static_cast<void* const*>(judge);
        if (!patch0009::sP2HealthValid || !patch0009::IsP2(fields[1]))
            return Orig(judge);
        auto draw = OcoopFn<bool (*)(const void*)>(PatchOffsets::DeathTypeDrawForward);
        return ocoop::health::IsDown(patch0009::sP2Health, patch0009::sP2Terminal)
            && draw(fields[2]);
    }
};
HOOK_DEFINE_TRAMPOLINE(PlayerLastHeart) {
    static bool Callback(const void* actor) {
        if (patch0009::sP2HealthValid && patch0009::IsP2((void*)actor))
            return ocoop::health::IsLastHeart(patch0009::sP2Health);
        return Orig(actor);
    }
};

#if OCOOP_GAME == 130
namespace heartpickup {
// The receiving item owns the scope. Nested collisions restore their caller.
static players::GenerationValue<const void*> sP2Item;
static players::GenerationValue<bool> sP2AssistUpdate;
static const void* ActiveItem() { return sP2Item.Get(players::sQuery.generation); }
static bool ActiveAssist() { return sP2AssistUpdate.Get(players::sQuery.generation); }

HOOK_DEFINE_TRAMPOLINE(AssistRecovery) {
    static void Callback(void* keeper, bool canRecover) {
        const void* actor = patch0009::sP2HealthValid && IsPtr8((uintptr_t)keeper)
            ? *static_cast<void**>(keeper) : nullptr;
        const auto context = players::ActorContext(actor, actor);
        const auto effect = ocoop::context::Personal(context, players::sQuery.generation);
        if (effect == ocoop::context::Effect::Skip) return;
        const bool p2 = patch0009::sP2HealthValid && effect == ocoop::context::Effect::PrivateP2;
        const players::GenerationScope<bool> scope(sP2AssistUpdate, players::sQuery.generation, p2);
        Orig(keeper, canRecover);
    }
};

template<ptrdiff_t Address>
struct Receive : exl::hook::impl::TrampolineHook<Receive<Address>> {
    static bool Callback(void* item, const void* msg, void* other, void* self) {
        const auto context = patch0009::sP2HealthValid ? players::SenderContext(item, other)
            : players::PlayerContext{{}, players::sQuery.generation};
        const auto effect = ocoop::context::Personal(context, players::sQuery.generation);
        players::TraceContext("heart", context, effect);
        if (effect == ocoop::context::Effect::Skip) return false;
        const bool p2 = patch0009::sP2HealthValid && effect == ocoop::context::Effect::PrivateP2;
        if (p2 && patch0009::sP2Terminal)
            return false;
        const players::GenerationScope<const void*> scope(sP2Item, players::sQuery.generation, p2 ? item : nullptr);
        return Receive::Orig(item, msg, other, self);
    }
};

static uintptr_t Offset(void* address) {
    return (uintptr_t)address - (uintptr_t)exl::util::modules::GetTargetOffset(0);
}
HOOK_DEFINE_TRAMPOLINE(IsFull) {
    static bool Callback(uintptr_t holder) {
        const auto caller = Offset(__builtin_return_address(0));
        if (ActiveAssist() && caller == PatchOffsets::AssistFullReturn)
            return patch0009::sP2Health >= patch0009::sP2MaxHealth;
        if (ActiveItem() && (caller == PatchOffsets::HeartFullReturn ||
                        caller == PatchOffsets::Heart2DFullReturn))
            return patch0009::sP2Health >= patch0009::sP2MaxHealth;
        return Orig(holder);
    }
};
HOOK_DEFINE_TRAMPOLINE(IsFullWithLifeUp) {
    static bool Callback(uintptr_t holder) {
        const auto caller = Offset(__builtin_return_address(0));
        if (patch0009::sP2HealthValid && !patch0009::sP2Terminal &&
            (caller == PatchOffsets::LifeUpFullReturn ||
                        caller == PatchOffsets::LifeUp2DFullReturn))
            return Orig(holder) && patch0009::sP2Health >=
                patch0009::sP2NormalMax + ocoop::health::BonusHearts;
        return Orig(holder);
    }
};
HOOK_DEFINE_TRAMPOLINE(LifeUpRoute) {
    static int Callback(uintptr_t holder) {
        const auto caller = Offset(__builtin_return_address(0));
        if (ActiveAssist() && (caller == PatchOffsets::AssistReadReturn ||
            caller == PatchOffsets::AssistChangedReturn || caller == PatchOffsets::AssistHealedReturn))
            return patch0009::sP2Health;
        // These two results are used only to choose the immediate award or
        // the deferred single-player cutscene. The immediate path preserves
        // the original item effects and still has the collecting sensor.
        if (patch0009::sP2HealthValid && (caller == PatchOffsets::LifeUpRouteReturn ||
                        caller == PatchOffsets::LifeUp2DRouteReturn))
            return patch0009::sP2NormalMax + ocoop::health::BonusHearts + 1;
        return Orig(holder);
    }
};
HOOK_DEFINE_TRAMPOLINE(RecoverOne) {
    static void Callback(const void* actor) {
        if (actor && (actor == ActiveItem() || (patch0009::sP2HealthValid &&
                                          patch0009::IsP2((void*)actor)))) {
            if (!patch0009::sP2Terminal) {
                patch0009::sP2Health = ocoop::health::AfterHeart(
                    patch0009::sP2Health, patch0009::sP2MaxHealth);
#if PATCH_0014_ENABLED
                p2hud::NotifyHealth(patch0009::sP2Health, patch0009::sP2MaxHealth, patch0009::sP2NormalMax);
#endif
            }
            return;
        }
        Orig(actor);
    }
};
}
#endif
HOOK_DEFINE_TRAMPOLINE(Patch0009LifeMaxUpAcquire) {
    static void Callback(const void* actor) {
        // The native award updates P1's game data. P2 keeps a separate counter.
        const unsigned generation = players::sQuery.generation;
        Orig(actor);
        if (ocoop::context::SharedP2(generation, players::sQuery.generation,
                                    patch0009::sP2HealthValid, patch0009::sP2Terminal))
            patch0009::GrantP2LifeUp();
    }
};
#endif

#if PATCH_0009_MOON_HEAL_ENABLED && PATCH_0009_ENABLED
/* Non-demo moon path: Shine::exeGot calls this actor wrapper on first step
 * only when rs::isActiveDemo(shine) is false (runtime-confirmed lr 0x1d2de0). */
HOOK_DEFINE_TRAMPOLINE(Patch0009MoonHealActorMax) {
    static void Callback(const void* actor) {
#if OCOOP_GAME == 130
        if (heartpickup::Offset(__builtin_return_address(0)) == PatchOffsets::PersonalFullHealReturn) {
            if (patch0009::IsP2((void*)actor))
                patch0009::HealP2Full("personal", true);
            else
                Orig(actor);
            return;
        }
#endif
        const unsigned generation = players::sQuery.generation;
        Orig(actor);
        if (ocoop::context::SharedP2(generation, players::sQuery.generation,
                                    patch0009::sP2HealthValid, patch0009::sP2Terminal))
            patch0009::HealP2Full("actor-max", true);
    }
};

 
HOOK_DEFINE_TRAMPOLINE(Patch0009MoonHealSystemMax) {
    static void Callback(const void* holder) {
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        const unsigned generation = players::sQuery.generation;
        Orig(holder);
        if (!ocoop::context::SharedP2(generation, players::sQuery.generation,
                                     patch0009::sP2HealthValid, patch0009::sP2Terminal)) return;
        const uintptr_t base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
        // Mod-initiated restores (including P1 partner respawn) are personal.
        if (!exl::util::GetMainModuleInfo().m_Text.InRange(lr))
            return;
        const uintptr_t lrNso = (lr >= base) ? lr - base : 0;
#if OCOOP_GAME == 130
        const bool sceneAlive = lrNso == PatchOffsets::MoonDemoHealReturn;
#else
        const bool sceneAlive = lrNso == 0x4dc6b4;
#endif
        if (!sceneAlive) {
            Logging.Log("[OCoop] PATCH-0009 moon-heal system-max sequence-level lr_nso=0x%lx hud-skip",
                        (unsigned long)lrNso);
        }
        patch0009::HealP2Full("system-max", sceneAlive);
    }
};
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_042.inc"
#endif

#if PATCH_0011_ENABLED
/* Trampoline on rs::tryChangeNextStage(GameDataHolder*, al::Scene*): after the
 * native P1-only poll, run the identical check for player index 1. Field
 * provenance: holder+0x49 = change-requested flag (GameDataHolder::
 * changeNextStage decompile, run 20260711-193754); actor+0x20 =
 * IUseSceneObjHolder sub-object handed to GameDataHolderAccessor::C2 (the
 * native P1 branch does exactly this, run 20260711-201724). */
HOOK_DEFINE_TRAMPOLINE(Patch0011P2AreaChangeStage) {
    static unsigned long Callback(void* holder, void* scene) {
#if OCOOP_GAME == 130
        if (!players::MetroActive() && pylon::sPendingExit.gameData == holder && pylon::sPendingExit.rider) {
            const auto pending = pylon::sPendingExit;
            pylon::sPendingExit = {};
            if (pending.context.Slot(players::sQuery.generation) == 1 &&
                patch0052::IsTwoPlayer() && IsPtr8(reinterpret_cast<uintptr_t>(scene)) &&
                pylon::StageChangeRequested(holder) &&
                players::HolderFromScene(scene) == pending.playerHolder &&
                players::ActorFromHolder(pending.playerHolder, 1) == pending.rider &&
                pending.context.Current(players::sQuery.generation)) {
                const pylon::ScopedRiderLookup useP2(pending.playerHolder);
                const auto ret = Orig(holder, scene);
                if (pending.context.Current(players::sQuery.generation)) partywarp::ObserveStage(pylon::StageChangeRequested(holder));
                Logging.Log("[OCoop] Spark Pylon native stage handoff rider=P2 result=%lu", ret);
                return ret;
            }
        }
#endif
        const unsigned generation = players::sQuery.generation;
        unsigned long ret = Orig(holder, scene);
        if (generation != players::sQuery.generation) return ret;
        uintptr_t h = (uintptr_t)holder;
        if (!IsPtr8(h) || !IsPtr8((uintptr_t)scene))
            return ret;
#if OCOOP_GAME == 130
        partywarp::ObserveStage(*(char*)(h + 0x49) != 0);
        partywarp::Watchdog();
        if (players::MetroActive() && *(char*)(h + 0x49) != 0)
            players::MetroObserve(ocoop::metro::Phase::StageRequested);
#endif
        if (*(char*)(h + 0x49) != 0) { /* change already requested this frame */
            // P0 #2/#3: differentiate a native stage-change request from
            // the additional P2 area-poll path below. Existing hook only
            // logged successful P2 requests, hiding native P1 transitions.
            static unsigned sNativeChangesLogged = 0;
            if (sNativeChangesLogged < 16) {
                ++sNativeChangesLogged;
                Logging.Log("[OCoop] PATCH-0011 P0-STORY native stage-change requested ret=%lu scene=%p count=%u",
                            ret, scene, sNativeChangesLogged);
                players::TraceDemo(-1, "stage-request", (uintptr_t)__builtin_return_address(0));
                Logging.Log("[OCoop] LIFECYCLE native-request p1Terminal=%d p2Terminal=%d generation=%u",
                            patch0009::sP1Terminal, patch0009::sP2Terminal, generation);
            }
            return ret;
        }
#if OCOOP_GAME == 130
        if (players::MetroActive()) return ret; // native stage request already ran
#endif
        auto isInChangeStageArea = OcoopFn<bool (*)(const void*, const void*)>(PatchOffsets::RsIsInChangeStageArea);
        auto isDeadStatus = OcoopFn<bool (*)(const void*)>(PatchOffsets::PlayerFunctionIsPlayerDeadStatus);
        auto accessorCtor = OcoopFn<void (*)(void*, const void*)>(PatchOffsets::GameDataHolderAccessorCtor);
        auto findAreaAndChange = OcoopFn<void (*)(uintptr_t, const void*, const void*)>(
            PatchOffsets::GameDataFindAreaAndChangeNextStage);

        const void* playerHolder = players::HolderFromScene(scene);
        if (!IsPtr8((uintptr_t)playerHolder))
            return ret;
        const auto roster = players::RosterFromHolder(playerHolder);
        void* p2 = roster.At(1, players::sQuery.generation);
        if (!IsPtr8((uintptr_t)p2) || isDeadStatus(p2)) return ret;
        auto inDemo = OcoopFn<bool (*)(const void*)>(PatchOffsets::RsIsActiveDemoActor);
        void* p1 = roster.At(0, players::sQuery.generation);
        if (generation != players::sQuery.generation) return ret;
        const bool demo = !p1 || inDemo(p1) || inDemo(p2);
        if (!ocoop::context::StagePollAllowed(generation, players::sQuery.generation,
                patch0052::IsTwoPlayer(), *(char*)(h + 0x49) != 0,
                players::ActorStatus(p2, 1), demo)) return ret;
        if (!isInChangeStageArea(p2, nullptr) || generation != players::sQuery.generation)
            return ret;
        uintptr_t accessor = 0;
        accessorCtor(&accessor, (void*)((uintptr_t)p2 + 0x20));
        if (!IsPtr8(accessor) || generation != players::sQuery.generation ||
            *(char*)(h + 0x49) != 0) return ret;
        const auto context = roster.ContextFor(p2, players::sQuery.generation);
        if (context.Slot(players::sQuery.generation) != 1) return ret;
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Transition);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        findAreaAndChange(accessor, p2, nullptr);
        if (!context.Current(players::sQuery.generation)) return ret;
#if OCOOP_GAME == 130
        partywarp::ObserveStage(*(char*)(h + 0x49) != 0);
#endif
        players::TraceEvent(snapshot, *(char*)(h + 0x49) != 0);
        static unsigned n = 0;
        if (n < 8) {
            n++;
            Logging.Log("[OCoop] PATCH-0011 P0-STORY p2 area-enter -> stage change requested (p2=%p flag=%d)",
                        p2, (int)*(char*)(h + 0x49));
        }
        return ret;
    }
};
#endif

#if PATCH_0039_ENABLED
HOOK_DEFINE_TRAMPOLINE(Patch0039RejectOccupiedKillerCapture) {
    static bool Callback(void* state, const void* message, void* other,
                         void* selfSensor) {
        const uintptr_t stateAddr = (uintptr_t)state;
        if (IsPtr8(stateAddr)) {
            const uintptr_t owner = *(const uintptr_t*)(stateAddr + 0x20);
            if (owner != 0) {
                static unsigned logged = 0;
                if (logged < 16) {
                    ++logged;
                    const uintptr_t target =
                        *(const uintptr_t*)(stateAddr + 0x18);
                    Logging.Log("[OCoop] PATCH-0039 reject occupied Bullet Bill state=%p target=%p owner=%p other=%p",
                                state, (void*)target, (void*)owner, other);
                }
                return false;
            }
        }
        return Orig(state, message, other, selfSensor);
    }
};
#endif

#if PATCH_0012_ENABLED
/* Capture-revert shield. Both hooks are trampolines at function entry (entry
 * instructions verified non-PC-relative, Ghidra run 20260711-234031). Player
 * fields: +0x208 PlayerHackKeeper* (same chain PATCH-0006 uses); keeper
 * +0x70 hack sensor (mid-hack test), +0x5a mIsHackDemoStarted (bool, decomp
 * PlayerHackKeeper.h). sShielded is OUR bookkeeping keyed by holder index
 * (generation + opaque capture sensor identity, never dereferenced).
 * Duplicate starts preserve a shield only for the same live capture. */
namespace patch0012 {
static ocoop::interaction::DemoShield sShielded[4]{};

static int HolderIdxOf(uintptr_t player) {
    return players::SlotOf((const void*)player, (const void*)player, 4);
}
}  // namespace patch0012

HOOK_DEFINE_TRAMPOLINE(Patch0012DemoShieldStart) {
    static void Callback(void* self) {
        uintptr_t player = (uintptr_t)self;
        if (IsPtr8(player)) {
            int idx = patch0012::HolderIdxOf(player);
            players::TraceDemo(idx, "start", (uintptr_t)__builtin_return_address(0));
            if (ocoop::config::Get().storyOwnershipTrace) {
                static unsigned logged = 0;
                if (logged++ < 48)
                    Logging.Log("[OCoop] LIFECYCLE demo-start slot=%d p1Down=%d p2Down=%d generation=%u",
                                idx, patch0009::sP1Terminal, patch0009::sP2Terminal,
                                players::sQuery.generation);
            }
            if (idx >= 0) {
                const unsigned generation = players::sQuery.generation;
                const auto capture = players::CaptureOf(self);
                const uintptr_t keeper = capture.keeper;
                auto& record = patch0012::sShielded[idx];
                bool shield = keeper && record.Owns(generation, capture.sensor) &&
                    *(unsigned char*)(keeper + 0x5a) != 0;
                if (!shield && keeper && capture.sensor != 0 &&
                    *(unsigned char*)(keeper + 0x5a) == 0) {
                    /* Mid-hack bystander candidate: shield only if some OTHER
                     * player's keeper is in its hack-start demo right now. */
                    for (int i = 0; i < 4 && !shield; i++) {
                        uintptr_t other = (uintptr_t)players::ActorAt((const void*)player, i);
                        if (!IsPtr8(other) || other == player)
                            continue;
                        uintptr_t otherKeeper = players::CaptureOf((const void*)other).keeper;
                        if (IsPtr8(otherKeeper) && *(unsigned char*)(otherKeeper + 0x5a) != 0)
                            shield = true;
                    }
                    if (shield && generation == players::sQuery.generation) {
                        *(unsigned char*)(keeper + 0x5a) = 1;
                        static unsigned n = 0;
                        if (n < 40) {
                            n++;
                            Logging.Log("[OCoop] PATCH-0012 shield ON idx=%d (partner hack-start demo)", idx);
                        }
                    }
                }
                if (generation == players::sQuery.generation) {
                    if (shield) record.Begin(generation, capture.sensor);
                    else record.Clear();
                }
            }
        }
        Orig(self);
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0012DemoShieldEnd) {
    static void Callback(void* self) {
        /* Orig first: with +0x5a still 1 it early-returns and KEEPS the hack
         * state. Then drop our injected flag so exeHackDemoPuppetable's next
         * tick returns the player to the plain Hack nerve natively. */
        const unsigned generation = players::sQuery.generation;
        if (ocoop::config::Get().storyOwnershipTrace && IsPtr8((uintptr_t)self))
            players::TraceDemo(patch0012::HolderIdxOf((uintptr_t)self), "end",
                               (uintptr_t)__builtin_return_address(0));
        Orig(self);
        if (generation != players::sQuery.generation) return;
        uintptr_t player = (uintptr_t)self;
        if (!IsPtr8(player))
            return;
        int idx = patch0012::HolderIdxOf(player);
        if (generation != players::sQuery.generation || idx < 0) return;
        const auto capture = players::CaptureOf(self);
        if (!patch0012::sShielded[idx].Release(generation, capture.sensor)) return;
        const uintptr_t keeper = capture.keeper;
        if (IsPtr8(keeper))
            *(unsigned char*)(keeper + 0x5a) = 0;
        static unsigned n = 0;
        if (n < 40) {
            n++;
            Logging.Log("[OCoop] PATCH-0012 shield OFF idx=%d (demo end, hack kept)", idx);
        }
    }
};
#endif

#if PATCH_0013_ENABLED
/* Cap-return owner fix (v2). Trampoline at rs::getPlayerHeadPos entry
 * (verified non-PC-relative, run 20260712-104703). When the queried actor is
 * a HackCap owned by a player other than index 0 (owner scan:
 * al::getPlayerActor live each call, keeper = player+0x208, keeper+0x08 =
 * mHackCap per decomp PlayerHackKeeper.h), replay the native chain on the
 * OWNER, corrected per the instruction-level listing (run 20260712-151606):
 * vcall vtable+0x1a8 -> PlayerInfo*, receiver = *(info+0x78)
 * (mFormSensorCollisionArranger) -> getHeadPos(); native fallback =
 * getTrans(CAP) (mov x0,x19 @0x56f650). v1 crashed by calling getHeadPos on
 * the PlayerInfo itself. Every non-cap caller (28 others) and player-0 caps
 * fall through to Orig. */
HOOK_DEFINE_TRAMPOLINE(Patch0013CapReturnOwner) {
    static const float* Callback(const void* actor) {
        uintptr_t cap = (uintptr_t)actor;
        if (IsPtr8(cap)) {
            const auto roster = players::RosterAt(actor);
            const auto context = ocoop::context::ResolveContext(players::sQuery.generation, [&] {
                return players::ResolveRelated(actor, 4, [&](int slot) {
                    const void* player = roster.At(slot, players::sQuery.generation);
                    return players::ActorIdentity{player, players::CaptureOf(player).cap, nullptr};
                });
            });
            const int i = context.Slot(players::sQuery.generation);
            if (i > 0 && context.owner.source == players::Source::Cap) {
                const uintptr_t player = (uintptr_t)roster.At(i, players::sQuery.generation);
                if (!IsPtr8(player)) return Orig(actor);
                static unsigned n = 0;
                if (n < 20) {
                    n++;
                    Logging.Log("[OCoop] PATCH-0013 cap-return owner idx=%d cap=%p", i,
                                (void*)cap);
                }
                uintptr_t vt = *(uintptr_t*)player;
                if (IsPtr8(vt)) {
                    auto getPlayerInfo =
                        reinterpret_cast<void* (*)(const void*)>(*(uintptr_t*)(vt + 0x1a8));
                    uintptr_t info = (uintptr_t)getPlayerInfo((const void*)player);
                    if (IsPtr8(info)) {
                        uintptr_t arranger = *(uintptr_t*)(
                            info + PatchOffsets::PlayerInfoFormSensorCollisionArranger);
                        if (IsPtr8(arranger)) {
                            auto getHeadPos =
                                OcoopFn<const float* (*)(const void*)>(PatchOffsets::ArrangerGetHeadPos);
                            return getHeadPos((const void*)arranger);
                        }
                    }
                }
                /* Native fallback shape: getTrans on the queried CAP. */
                auto getTrans = OcoopFn<const float* (*)(const void*)>(PatchOffsets::AlGetTrans);
                return getTrans(actor);
            }
        }
        return Orig(actor);
    }
};
#endif

#if PATCH_0048_ENABLED
/* Accept a map-open request from P2's controller. Runs every frame (13 callers),
 * so the fast path is the native result; the extra work happens only on frames
 * the native trigger rejected. Ports are re-resolved every call: they are
 * dynamic and al::getPlayerControllerPort returns -1 for an absent Npad, which
 * the pad-trigger family would happily index. */
HOOK_DEFINE_TRAMPOLINE(Patch0048P2MapOpenTrigger) {
    static bool Callback(const void* sceneObjHolder) {
        if (p0debug::InterceptMapOpen())
            return false; // Minus belongs to the dev lab while enabled.
        if (Orig(sceneObjHolder))
            return true;

        const auto ports = players::ControllerPorts();
        const int p1Port = ports.first;
        const int p2Port = ports.second;
        if (!ports.Distinct(players::sQuery.generation))
            return false;

#if OCOOP_GAME == 130
        /* 1.3.0's helper takes (holder, bool); rs::isTriggerMapOpen tail-calls
         * it with w1=1 (0x51e694..0x51e6a0), so mirror that native call. */
        auto dualPortTrigger =
            OcoopFn<bool (*)(const void*, bool)>(PatchOffsets::RsMapOpenDualPortTrigger);
        if (!dualPortTrigger(sceneObjHolder, true))
            return false;
#else
        auto dualPortTrigger =
            OcoopFn<bool (*)()>(PatchOffsets::RsMapOpenDualPortTrigger);
        if (!dualPortTrigger())
            return false;
#endif

        static unsigned logged = 0;
        if (logged < 20) {
            ++logged;
            Logging.Log("[OCoop] PATCH-0048 map-open accepted from second port p1port=%d p2port=%d",
                        p1Port, p2Port);
        }
        return true;
    }
};
#endif

#if PATCH_0049_ENABLED
namespace patch0049 {

/* sead::Vector2f as the AArch64 ABI sees it: a 2-float HFA returned in s0/s1,
 * which is exactly how rs::getUiLeftStick / getUiRightStick return (listing
 * 0x576be4 fmov s0,w20 / 0x576bf0 fmov s1,w21 and 0x576d04 ldr s0 / ldr s1). */
struct Vec2f {
    float x;
    float y;
};

/* The native dead zone both helpers test against (0x3a83126f at 0x576b84 /
 * 0x576c94). */
constexpr float kStickDeadZone = 0.001f;

static bool IsStickNeutral(const Vec2f& v) {
    auto isNearZero = OcoopFn<bool (*)(const Vec2f*, float)>(PatchOffsets::AlIsNearZeroVec2);
    return isNearZero(&v, kStickDeadZone);
}

/* al::getPlayerControllerPort returns -1 for an absent Npad and the pad helpers
 * behind the dual-port branch have no bounds check, so both ports must resolve
 * before the native branch may run. Re-resolved every call: ports are dynamic. */
static bool AreBothPortsPresent() {
    return players::ControllerPorts().Distinct(players::sQuery.generation);
}

/* The SeparatePlay byte, reached exactly the way the rs:: helpers reach it. */
static unsigned char* FindSeparatePlayFlag(const void* sceneObjHolder) {
    if (!IsPtr8((uintptr_t)sceneObjHolder))
        return nullptr;
    auto getSceneObj = OcoopFn<void* (*)(const void*, int)>(PatchOffsets::AlGetSceneObj);
    uintptr_t holder = (uintptr_t)getSceneObj(sceneObjHolder,
                                              PatchOffsets::SceneObjIdGameDataHolder);
    if (!IsPtr8(holder))
        return nullptr;
    return (unsigned char*)(holder + PatchOffsets::GameDataHolderSeparatePlay);
}

/* Set the byte for the dynamic extent of one native call, then put back exactly
 * what was there. Inactive when the flag could not be resolved or the game is
 * already in SeparatePlay mode (then the native path is dual-port anyway). */
class SeparatePlayScope {
public:
    explicit SeparatePlayScope(unsigned char* flag) : mFlag(nullptr), mPrev(0) {
        if (flag != nullptr && *flag == 0) {
            mFlag = flag;
            mPrev = *flag;
            *flag = 1;
        }
    }
    ~SeparatePlayScope() {
        if (mFlag != nullptr)
            *mFlag = mPrev;
    }
    bool isActive() const { return mFlag != nullptr; }

private:
    unsigned char* mFlag;
    unsigned char mPrev;
};

static unsigned sLoggedPan = 0;
static unsigned sLoggedZoom = 0;
static unsigned sLoggedDecide = 0;

}  // namespace patch0049

/* Map cursor pan. Hot on the map screen only; the fast path is the native
 * result, and the extra work happens only on frames P1's stick was neutral. */
HOOK_DEFINE_TRAMPOLINE(Patch0049UiLeftStick) {
    static patch0049::Vec2f Callback(const void* sceneObjHolder) {
        patch0049::Vec2f native = Orig(sceneObjHolder);
        if (!patch0049::IsStickNeutral(native)) {
            wardrobe_trace::Input("left-stick-native", (uintptr_t)__builtin_return_address(0));
            return native;
        }
        if (!patch0049::AreBothPortsPresent())
            return native;

        patch0049::SeparatePlayScope scope(patch0049::FindSeparatePlayFlag(sceneObjHolder));
        if (!scope.isActive())
            return native;

        patch0049::Vec2f dual = Orig(sceneObjHolder);
        if (patch0049::IsStickNeutral(dual))
            return native;
        wardrobe_trace::Input("left-stick-dual", (uintptr_t)__builtin_return_address(0));
        if (patch0049::sLoggedPan < 20) {
            ++patch0049::sLoggedPan;
            Logging.Log("[OCoop] PATCH-0049 map pan from second port x=%d y=%d (milli)",
                        (int)(dual.x * 1000.0f), (int)(dual.y * 1000.0f));
        }
        return dual;
    }
};

/* Map zoom. Same shape; this helper also serves a few non-map UI consumers,
 * which the Orig()-first fast path leaves untouched while P1 is providing
 * input, and which native two-player mode routes dual-port anyway. */
HOOK_DEFINE_TRAMPOLINE(Patch0049UiRightStick) {
    static patch0049::Vec2f Callback(const void* sceneObjHolder) {
        patch0049::Vec2f native = Orig(sceneObjHolder);
        if (!patch0049::IsStickNeutral(native))
            return native;
        if (!patch0049::AreBothPortsPresent())
            return native;

        patch0049::SeparatePlayScope scope(patch0049::FindSeparatePlayFlag(sceneObjHolder));
        if (!scope.isActive())
            return native;

        patch0049::Vec2f dual = Orig(sceneObjHolder);
        if (patch0049::IsStickNeutral(dual))
            return native;
        if (patch0049::sLoggedZoom < 20) {
            ++patch0049::sLoggedZoom;
            Logging.Log("[OCoop] PATCH-0049 map zoom from second port x=%d y=%d (milli)",
                        (int)(dual.x * 1000.0f), (int)(dual.y * 1000.0f));
        }
        return dual;
    }
};

/* Map confirm (checkpoint warp). tryCheckpointWarp is a pure predicate — it
 * reads the decide trigger plus save flags and returns bool with no side effects
 * (Ghidra run 20260726-120342) — so calling it a second time under the scope is
 * safe. Its GameDataHolderAccessor argument is a single GameDataHolder* (decomp
 * src/System/GameDataHolderAccessor.h), i.e. the object carrying +0x245. */
// Only widen the native input predicate inside a validated closet-control
// scope. V3's broad caller-based predicate accepted P2 input but didn't
// select the interacting actor. Orig executes exactly once.
HOOK_DEFINE_TRAMPOLINE(WardrobeTraceDecide) {
    static bool Callback(const void* sceneObjHolder) {
        const auto lr = (uintptr_t)__builtin_return_address(0);
        bool accepted = false;
#if OCOOP_GAME == 130
        if (wardrobe_trace::sClosetOpen.Get(players::sQuery.generation) &&
            IsPtr8((uintptr_t)sceneObjHolder)) {
            const auto ports = players::ControllerPorts();
            const int p1 = ports.first, p2 = ports.second;
            auto connected = OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected);
            if (ports.Distinct(players::sQuery.generation) && connected(p1) && connected(p2)) {
                accepted = crazycap::PressedA(p2) && !crazycap::PressedA(p1);
                if (accepted) wardrobe_trace::Input("decide", lr);
                return accepted;
            }
        }
#endif
#if OCOOP_GAME == 130
        const auto caller = wardrobe_trace::Caller(lr);
        if (crazycap::p2Closet && caller == 0x482718) {
            crazycap::pendingHat = {};
            return crazycap::luigiOwned && crazycap::wardrobeSdMounted &&
                crazycap::PressedA(players::ControllerPort(1));
        }
        if (crazycap::talkOwner.Slot(players::sQuery.generation) >= 0 &&
            (caller == 0x1e8e54 || caller == 0x1e8d70 || caller == 0x1cb26c)) {
            const auto ports = players::ControllerPorts();
            const auto route = ocoop::interaction::RouteTalk(crazycap::talkOwner, crazycap::talkOwnerPort,
                ports, players::sQuery.generation, crazycap::Connected(crazycap::talkOwnerPort));
            if (route != ocoop::interaction::TalkRoute::Native)
                return route == ocoop::interaction::TalkRoute::Owner && crazycap::PressedA(crazycap::talkOwnerPort);
        }
#endif
        accepted = Orig(sceneObjHolder);
        if (accepted) wardrobe_trace::Input("decide", lr);
#if OCOOP_GAME == 130
        if (accepted && ocoop::config::Get().wardrobeInputExperiment &&
            wardrobe_trace::Caller(lr) == 0x482718)
        {
            crazycap::equipType = crazycap::requestType;
            crazycap::confirmedEquip.store(players::sQuery.generation);
        }
        if (!accepted && wardrobe_trace::sMarkerTicks.load(std::memory_order_relaxed)) {
            const auto caller = wardrobe_trace::Caller(lr);
            if (caller && wardrobe_trace::Allow(wardrobe_trace::sMarkedQueries,
                    wardrobe_trace::Key("declined", caller)))
                Logging.Log("[OCoop] WARDROBE marked-decide caller=0x%lx accepted=0", (unsigned long)caller);
        }
#endif
        return accepted;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0049MapConfirm) {
    static bool Callback(void* self, void* gameDataHolder, const void* iconInfo) {
        const unsigned generation = players::sQuery.generation;
        if (Orig(self, gameDataHolder, iconInfo)) {
            players::TraceEvent({players::EventKind::Map, {}, generation}, true);
            if (ocoop::config::Get().storyOwnershipTrace)
                Logging.Log("[OCoop] LIFECYCLE map confirm native generation=%u p1Down=%d p2Down=%d",
                            players::sQuery.generation, patch0009::sP1Terminal, patch0009::sP2Terminal);
            return true;
        }
        if (generation != players::sQuery.generation || !patch0049::AreBothPortsPresent())
            return false;
        if (!IsPtr8((uintptr_t)gameDataHolder))
            return false;

        patch0049::SeparatePlayScope scope(
            (unsigned char*)((uintptr_t)gameDataHolder +
                             PatchOffsets::GameDataHolderSeparatePlay));
        if (!scope.isActive())
            return false;

        if (!Orig(self, gameDataHolder, iconInfo))
            return false;
        players::TraceEvent({players::EventKind::Map, {}, generation}, true);
        if (patch0049::sLoggedDecide < 20) {
            ++patch0049::sLoggedDecide;
            Logging.Log("[OCoop] PATCH-0049 map confirm accepted from second port");
        }
        return true;
    }
};
#endif

#if PATCH_0050_ENABLED
#if !PATCH_0049_ENABLED || !PATCH_0017_ENABLED
#error "PATCH-0050 reuses patch0049's SeparatePlay scope and PATCH-0017's tryGetPlayer redirect"
#endif
namespace patch0050 {

static unsigned sLoggedPick = 0;
static unsigned sLoggedAdvance = 0;

/* Which player is nearer this NPC, or -1 to leave the call native. Index 0 also
 * returns -1: the native selector already resolves player 0, so there is nothing
 * to redirect and P1's talks stay bit-for-bit vanilla. Everything is re-derived
 * from the NPC each call — no cached actors, no cached positions. */
static players::PlayerContext NearerContext(const void* npc, float* outD1, float* outD2) {
    return players::NearestContext(npc, true, outD1, outD2);
}

}  // namespace patch0050

/* Prompt + start. Runs once per talk-balloon node per frame; the added cost when
 * P1 is nearer is two tryGetPlayerActor calls and three getTrans reads. */
HOOK_DEFINE_TRAMPOLINE(Patch0050BalloonWait) {
    static void Callback(void* self) {
        players::PlayerContext context{{}, players::sQuery.generation};
        float d1 = 0.0f;
        float d2 = 0.0f;
        const void* npc = nullptr;
        if (IsPtr8((uintptr_t)self)) {
            npc = *(const void**)((uintptr_t)self + PatchOffsets::EventFlowNodeActorField);
            if (IsPtr8((uintptr_t)npc))
                context = patch0050::NearerContext(npc, &d1, &d2);
        }
        const int idx = context.Slot(players::sQuery.generation);
        {
            const players::QueryScope scope(players::sQuery, players::FrameFor(npc, context));
            Orig(self);
        }
        if (idx <= 0) return;

        if (patch0050::sLoggedPick < 20) {
            ++patch0050::sLoggedPick;
            Logging.Log("[OCoop] PATCH-0050 talk balloon resolved to player %d d1=%d d2=%d (sq)",
                        idx, (int)d1, (int)d2);
        }
    }
};

#if OCOOP_GAME == 130
// Request-icon helper on the build-gated 1.4.1 image. Record a receiver
// type only after native acceptance. Promote it to a closet only after
// the wardrobe confirmation and an actual outfit change on scene rebuild.
HOOK_DEFINE_TRAMPOLINE(WardrobeRequestIcon) {
    static bool Callback(void* actor, const void* position, float radius) {
        if (!ocoop::config::Get().wardrobeInputExperiment || !patch0052::IsTwoPlayer() ||
            !IsPtr8((uintptr_t)actor)) return Orig(actor, position, radius);
        const auto type = *static_cast<const uintptr_t*>(actor);
        const auto caller = wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0));
        if (caller == 0x220d18) crazycap::learnedCloset = type;
        const bool candidate = type && type == crazycap::learnedCloset && patch0049::AreBothPortsPresent();
        const auto context = candidate ? patch0050::NearerContext(actor, nullptr, nullptr)
                                       : players::PlayerContext{{}, players::sQuery.generation};
        const bool p2 = context.Slot(players::sQuery.generation) == 1;
        const auto snapshot = ocoop::context::Event(context, players::EventKind::Wardrobe);
        const players::EventScope event(players::sEvent, players::sQuery.generation, snapshot);
        bool accepted;
        bool routedP2 = false;
        if (p2) {
            const auto frame = players::FrameFor(actor, context);
            routedP2 = frame.holder != nullptr;
            const players::QueryScope lookup(players::sQuery, frame);
            const players::GenerationScope<bool> activation(wardrobe_trace::sClosetOpen,
                                        players::sQuery.generation, frame.holder != nullptr);
            accepted = Orig(actor, position, radius);
        } else {
            accepted = Orig(actor, position, radius);
        }
        if (accepted && context.Current(players::sQuery.generation)) {
            players::TraceEvent(snapshot, accepted);
            crazycap::requestType = type;
            if (type == crazycap::learnedCloset) {
                crazycap::p2Closet = routedP2;
                crazycap::closetDemoSeen = false;
                crazycap::shopPort.store(routedP2 ? players::ControllerPorts().PortFor(context, players::sQuery.generation) : -1);
            }
            Logging.Log("[OCoop] CRAZYCAP request accepted caller=0x%lx p2-scope=%d",
                        (unsigned long)wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0)), p2);
        }
        return accepted;
    }
    // Read-only discovery, executed once at startup on the build-gated
    // target. Report offsets/decoded control flow, not game binary contents.
    static void DescribeExecutable() {
        using namespace ocoop::wardrobe;
        const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const auto& code = exl::util::GetMainModuleInfo().m_Text;
        const uintptr_t returns[] = {0x4ffa30, 0x482718, 0x1cb26c, 0x1e8e54, 0x1e8d70, 0x2d6728};
        Logging.Log("[OCoop] WARDROBE V5 executable discovery; V4 candidate retired");
        for (auto ret : returns) {
            const uintptr_t call = base + ret - 4;
            if (!code.InRange(call)) continue;
            const auto insn = *reinterpret_cast<const uint32_t*>(call);
            const auto dest = DirectBranchTarget(insn, call);
            Logging.Log("[OCoop] WARDROBE MAP observed-return=0x%lx direct-call=%d target=0x%lx",
                        (unsigned long)ret, IsDirectCall(insn),
                        (unsigned long)(dest && code.InRange(dest) ? dest - base : 0));
            // A nearby prologue is only a candidate, not a proved function
            // boundary. Stop searching backwards across a native return.
            uintptr_t candidate = 0;
            for (unsigned back = 4; back <= 0x300; back += 4) {
                if (call < base + back || !code.InRange(call - back)) break;
                const auto word = *reinterpret_cast<const uint32_t*>(call - back);
                if (IsReturn(word)) break;
                if (players::CandidateDoorEntry(word)) { candidate = call - back; break; }
            }
            Logging.Log("[OCoop] WARDROBE MAP return=0x%lx frame-candidate=0x%lx",
                        (unsigned long)ret, (unsigned long)(candidate ? candidate - base : 0));
            const uintptr_t first = candidate ? candidate : call - 0x100;
            unsigned count = 0;
            for (uintptr_t pc = first; pc <= call + 0x100 && count < 48; pc += 4) {
                if (!code.InRange(pc)) break;
                const auto word = *reinterpret_cast<const uint32_t*>(pc);
                if (pc > call && IsReturn(word)) break;
                if (!IsDirectCall(word)) continue;
                const auto target = DirectBranchTarget(word, pc);
                if (!target || !code.InRange(target)) continue;
                ++count;
                Logging.Log("[OCoop] WARDROBE MAP return=0x%lx call=0x%lx target=0x%lx",
                            (unsigned long)ret, (unsigned long)(pc-base), (unsigned long)(target-base));
            }
            if (!candidate || code.m_Size > 0x2000000) continue;
            // Find direct callers of the candidate frame entry. This is a
            // bounded static search; no guessed address is executed.
            unsigned refs = 0;
            const uintptr_t begin = code.m_Start;
            const uintptr_t end = begin + code.m_Size;
            for (uintptr_t pc = begin; pc + 4 <= end && refs < 32; pc += 4) {
                const auto word = *reinterpret_cast<const uint32_t*>(pc);
                if (!BranchTargets(word, pc, candidate)) continue;
                ++refs;
                Logging.Log("[OCoop] WARDROBE MAP candidate=0x%lx xref=0x%lx link=%d",
                            (unsigned long)(candidate-base), (unsigned long)(pc-base), IsDirectCall(word));
            }
        }
    }
    static void InstallCandidate() {
        const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
        const auto& code = exl::util::GetMainModuleInfo().m_Text;
        constexpr uintptr_t entry = 0x4ff990, decideCall = 0x4ffa2c;
        if (!code.InRange(base + entry) || !code.InRange(base + decideCall) ||
            !players::CandidateDoorEntry(*reinterpret_cast<const uint32_t*>(base + entry)) ||
            !ocoop::wardrobe::BranchTargets(*reinterpret_cast<const uint32_t*>(base + decideCall),
                base + decideCall, base + PatchOffsets::RsIsTriggerUiDecide)) return;
        WardrobeRequestIcon::InstallAtOffset(entry);
    }
};
#endif

/* Advance / skip the running conversation. The scope covers the whole state so
 * rs::isTriggerUiDecide AND rs::isTriggerUiCancel both see the native dual-port
 * branch; the byte is restored before the call returns. P1 is unaffected: port(0)
 * is accepted either way. */
HOOK_DEFINE_TRAMPOLINE(Patch0050TalkTextAnim) {
    static void Callback(void* self) {
        if (!IsPtr8((uintptr_t)self) || !patch0049::AreBothPortsPresent()) {
            Orig(self);
            return;
        }
        patch0049::SeparatePlayScope scope(patch0049::FindSeparatePlayFlag(
            (const void*)((uintptr_t)self + PatchOffsets::TalkMessageSceneObjHolder)));
        if (scope.isActive() && patch0050::sLoggedAdvance < 10) {
            ++patch0050::sLoggedAdvance;
            Logging.Log("[OCoop] PATCH-0050 talk message dual-port scope active");
        }
        Orig(self);
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0050TalkIconWait) {
    static void Callback(void* self) {
        if (!IsPtr8((uintptr_t)self) || !patch0049::AreBothPortsPresent()) {
            Orig(self);
            return;
        }
        patch0049::SeparatePlayScope scope(patch0049::FindSeparatePlayFlag(
            (const void*)((uintptr_t)self + PatchOffsets::TalkMessageSceneObjHolder)));
        Orig(self);
    }
};
#endif

#if PATCH_0051_ENABLED
namespace patch0051 {
static bool IsExactPausePresetCall(uintptr_t lr, const char* presetName,
                                   int priority) {
    const uintptr_t base =
        (uintptr_t)exl::util::modules::GetTargetOffset(0);
    if (lr < base)
        return false;
    const uintptr_t nso = lr - base;
    const char* expectedName = reinterpret_cast<const char*>(
        exl::util::modules::GetTargetOffset(
            PatchOffsets::PauseGraphicsPresetName));
    const bool knownReturn =
        nso == (uintptr_t)PatchOffsets::PausePresetSharedReturn ||
        nso == (uintptr_t)PatchOffsets::PausePresetNoFixedReturn;
    return knownReturn && presetName == expectedName && priority == 1000;
}

static void* sDirector = nullptr;
static bool sForwardedForDirector = false;
static unsigned sSuppressedForDirector = 0;
}

HOOK_DEFINE_TRAMPOLINE(Patch0051CoalesceCompletedPausePreset) {
    static void Callback(void* director, const char* presetName, int priority,
                         int arg3, int arg4, const void* lookDirection) {
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        if (!patch0051::IsExactPausePresetCall(lr, presetName, priority)) {
            Orig(director, presetName, priority, arg3, arg4, lookDirection);
            return;
        }

        if (patch0051::sDirector != director) {
            patch0051::sDirector = director;
            patch0051::sForwardedForDirector = false;
            patch0051::sSuppressedForDirector = 0;
        }

        if (patch0051::sForwardedForDirector) {
            ++patch0051::sSuppressedForDirector;
            if (patch0051::sSuppressedForDirector <= 4)
                Logging.Log("[OCoop] PATCH-0051 suppress completed Pause reapply=%u director=%p",
                            patch0051::sSuppressedForDirector, director);
            return;
        }

        patch0051::sForwardedForDirector = true;
        Logging.Log("[OCoop] PATCH-0051 forward first Pause director=%p",
                    director);
        Orig(director, presetName, priority, arg3, arg4, lookDirection);
    }
};
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_043.inc"
#include "program/diagnostics_private/fragment_079.inc"
#include "program/diagnostics_private/fragment_081.inc"
#include "program/diagnostics_private/fragment_085.inc"
#include "program/diagnostics_private/fragment_091.inc"
#include "program/diagnostics_private/fragment_093.inc"
#include "program/diagnostics_private/fragment_095.inc"
#include "program/diagnostics_private/fragment_097.inc"
#include "program/diagnostics_private/fragment_099.inc"
#include "program/diagnostics_private/fragment_101.inc"
#include "program/diagnostics_private/fragment_103.inc"
#include "program/diagnostics_private/fragment_105.inc"
#include "program/diagnostics_private/fragment_107.inc"
#include "program/diagnostics_private/fragment_109.inc"
#include "program/diagnostics_private/fragment_111.inc"
#include "program/diagnostics_private/fragment_113.inc"
#include "program/diagnostics_private/fragment_115.inc"
#include "program/diagnostics_private/fragment_117.inc"
#include "program/diagnostics_private/fragment_119.inc"
#include "program/diagnostics_private/fragment_121.inc"
#include "program/diagnostics_private/fragment_123.inc"
#include "program/diagnostics_private/fragment_125.inc"
#include "program/diagnostics_private/fragment_136.inc"
#include "program/diagnostics_private/fragment_137.inc"
#include "program/diagnostics_private/fragment_140.inc"
#include "program/diagnostics_private/fragment_141.inc"
#endif

#if PATCH_0052_ENABLED
HOOK_DEFINE_TRAMPOLINE(Patch0052PauseMenuPrivateMode) {
    static bool Callback(const void* sceneObjHolder) {
        const bool native = Orig(sceneObjHolder);
        const uintptr_t lr = (uintptr_t)__builtin_return_address(0);
        if (!patch0052::IsPauseMenuSeparatePlayReturn(lr))
            return native;

        ++patch0052::sMenuQueries;
        if (patch0052::sMenuQueries <= 20) {
            const uintptr_t base =
                (uintptr_t)exl::util::modules::GetTargetOffset(0);
            const uintptr_t nso = lr >= base ? lr - base : 0;
            Logging.Log("[OCoop] PATCH-0052 pause selector call=%u lr=0x%lx native=%d private=%d",
                        patch0052::sMenuQueries, (unsigned long)nso,
                        (int)native, (int)patch0052::sTwoPlayer);
        }
        return patch0052::sTwoPlayer;
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0052RequestModeAndRestart) {
    static void Callback(void* scene, bool enabled) {
        ++patch0052::sRequests;
        Orig(scene, false);

        if (!IsPtr8((uintptr_t)scene)) {
            Logging.Log("[OCoop] PATCH-0052 request=%d bad scene=%p call=%u",
                        (int)enabled, scene, patch0052::sRequests);
            return;
        }

        const uintptr_t sceneObjHolder = (uintptr_t)scene + 0x20;
        auto getSceneObj =
            OcoopFn<void* (*)(const void*, int)>(PatchOffsets::AlGetSceneObj);
        void* holder = getSceneObj((const void*)sceneObjHolder,
                                   PatchOffsets::SceneObjIdGameDataHolder);
        if (!IsPtr8((uintptr_t)holder)) {
            Logging.Log("[OCoop] PATCH-0052 request=%d bad holder=%p scene=%p call=%u",
                        (int)enabled, holder, scene, patch0052::sRequests);
            return;
        }

        patch0052::sTwoPlayer = enabled;
#if OCOOP_GAME == 130
        patch0052::RestartStageV130(holder);
#else
        auto restartStage =
            OcoopFn<void (*)(void*)>(PatchOffsets::GameDataRestartStage);
        restartStage(holder);
#endif
        patch0052::sKillPending = true;
        Logging.Log("[OCoop] PATCH-0052 request call=%u mode=%s nativeApplied=0 restartReturned=1 killPending=1",
                    patch0052::sRequests, enabled ? "2P" : "1P");
    }
};

HOOK_DEFINE_TRAMPOLINE(Patch0052SequenceKillSceneForRestart) {
    static void Callback(void* sequence) {
#if OCOOP_GAME == 130
        if (players::sMetro.Tick(players::sQuery.generation, patch0052::IsTwoPlayer()))
            Logging.Log("[OCoop] METRO stalled phase=%u ticks=%u gen=%u (native progression untouched)",
                        static_cast<unsigned>(players::sMetro.phase), players::sMetro.ticks, players::sQuery.generation);
#endif
        if (!patch0052::sKillPending) {
            Orig(sequence);
            return;
        }
        patch0052::sKillPending = false;

        void* scene = nullptr;
        void* holder = nullptr;
        const char* next = nullptr;
        if (IsPtr8((uintptr_t)sequence)) {
            scene = *(void**)((uintptr_t)sequence + 0xb0);
            holder = *(void**)((uintptr_t)sequence + 0xb8);
        }
        if (IsPtr8((uintptr_t)holder)) {
            auto getNextStageName =
                OcoopFn<const char* (*)(const void*)>(
                    PatchOffsets::GameDataHolderGetNextStageName);
            next = getNextStageName(holder);
        }

        if (!IsPtr8((uintptr_t)scene) || !IsStrPtr((uintptr_t)next)) {
            Logging.Log("[OCoop] PATCH-0052 sequence guard failed seq=%p scene=%p holder=%p next=%p kill=0",
                        sequence, scene, holder, next);
            Orig(sequence);
            return;
        }

        const unsigned aliveBefore = *((unsigned char*)scene + 0x28);
        players::SceneBoundary("mode-rebuild");
        p0debug::DetachForSceneReset();
        auto killStageScene =
            OcoopFn<void (*)(void*)>(PatchOffsets::StageSceneKill);
        if (aliveBefore != 0)
            killStageScene(scene);
        const unsigned aliveAfter = *((unsigned char*)scene + 0x28);
        Logging.Log("[OCoop] PATCH-0052 sequence kill scene=%p next=\"%s\" alive=%u->%u",
                    scene, next, aliveBefore, aliveAfter);
        Orig(sequence);
        Logging.Log("[OCoop] PATCH-0052 exePlayStage returned after kill");
    }
};
#endif

#if OCOOP_GAME == 130
namespace guide {
struct LayoutMessages {
    char16_t text[ocoop::guide::kMaxMessageUnits + 1];
    unsigned fields = 0;
};

static std::atomic<uintptr_t> sLayoutThread{0};
static LayoutMessages* sMessages = nullptr;

static uintptr_t CurrentThread() {
    uintptr_t tls;
    asm("mrs %0, tpidrro_el0" : "=r"(tls));
    return tls;
}

class ScopedLayoutMessages {
public:
    explicit ScopedLayoutMessages(LayoutMessages& messages) {
        uintptr_t free = 0;
        mActive = sLayoutThread.compare_exchange_strong(free, CurrentThread(),
                                                        std::memory_order_acquire);
        if (mActive)
            sMessages = &messages;
    }

    ~ScopedLayoutMessages() {
        if (mActive) {
            sMessages = nullptr;
            sLayoutThread.store(0, std::memory_order_release);
        }
    }

    ScopedLayoutMessages(const ScopedLayoutMessages&) = delete;
    ScopedLayoutMessages& operator=(const ScopedLayoutMessages&) = delete;

private:
    bool mActive = false;
};
} // namespace guide

HOOK_DEFINE_INLINE(ReplaceCoopGuideText) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        const uintptr_t thread = guide::sLayoutThread.load(std::memory_order_relaxed);
        if (!thread || thread != guide::CurrentThread() || !guide::sMessages)
            return;

        // Native layout loading has resolved the UTF-16 text into x20 and
        // its length into w0. The original instruction copies the length to w22.
        const auto* original = reinterpret_cast<const char16_t*>(ctx->X[20]);
        if (!original)
            return;
        auto& messages = *guide::sMessages;
        std::size_t newLength = 0;
        const unsigned fields = ocoop::guide::Rewrite(
            {original, static_cast<std::size_t>(ctx->W[0])}, messages.text, newLength);
        if (!fields)
            return;
        ctx->X[20] = reinterpret_cast<uintptr_t>(messages.text);
        ctx->W[0] = static_cast<uint32_t>(newLength);
        messages.fields |= fields;
    }
};

#if OCOOP_GAME == 130
template<bool Hat>
struct ClosetClearFlag : exl::hook::impl::TrampolineHook<ClosetClearFlag<Hat>> {
    static void Callback(void* holder) {
        const auto caller = wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0));
        if (crazycap::p2Closet && caller == (Hat ? 0x482734u : 0x48274cu)) return;
        if (crazycap::P2Shop() && caller == (Hat ? 0x2d89dcu : 0x2d89b0u)) return;
        ClosetClearFlag::Orig(holder);
    }
};
template<bool Hat>
struct ClosetWear : exl::hook::impl::TrampolineHook<ClosetWear<Hat>> {
    static void Callback(void* holder, const char* name) {
        using namespace crazycap;
        const auto caller = wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0));
        const bool shopWrite = Hat ? (caller == 0x2d83c0 || caller == 0x2d9134) :
                                     (caller == 0x2d8394 || caller == 0x2d9108);
        if (shopWrite && P2Shop()) {
            if (!shopSelectionPending) {
                shopSelection = outfit;
                shopSelectionValid = true;
                shopSelectionPending = true;
            }
            auto& part = Hat ? shopSelection.hat : shopSelection.body;
            if (!luigiOwned || holder != activeHolder || !part.Assign(name)) shopSelectionValid = false;
            return;
        }
        if (!p2Closet || caller != (Hat ? 0x482790u : 0x4827d0u)) {
            ClosetWear::Orig(holder, name);
            return;
        }
        if (!luigiOwned || holder != activeHolder ||
            !Owns(Hat ? capList : bodyList, name)) return;
        if constexpr (Hat) {
            pendingHat.Assign(name);
        } else {
            ocoop::wardrobe::Outfit selected{};
            selected.hat = pendingHat;
            pendingHat = {};
            const bool stored = selected.hat.Present() && selected.body.Assign(name) && StoreOutfit(selected);
            // Native wear has already been accepted and will rebuild the scene.
            p2EquipGeneration = players::sQuery.generation;
            confirmedEquip.store(p2EquipGeneration);
            Logging.Log("[OCoop] CRAZYCAP P2 equip body=%s hat=%s verified=%d",
                        selected.body.text, selected.hat.text, stored);
        }
    }
};
HOOK_DEFINE_INLINE(ShopCompleteWear) {
    static void Callback(exl::hook::InlineCtx*) {
        using namespace crazycap;
        if (!shopSelectionPending) return;
        shopSelectionPending = false;
        const bool ok = P2Shop() && shopSelectionValid && Owns(bodyList, shopSelection.body.text) &&
            Owns(capList, shopSelection.hat.text) && StoreOutfit(shopSelection);
        Logging.Log("[OCoop] CRAZYCAP P2 shop equip body=%s hat=%s verified=%d",
                    shopSelection.body.text, shopSelection.hat.text, ok);
    }
};
template<bool Hat>
struct ClosetEquipment : exl::hook::impl::TrampolineHook<ClosetEquipment<Hat>> {
    static const char* Callback(void* holder) {
        using namespace crazycap;
        const auto caller = wardrobe_trace::Caller((uintptr_t)__builtin_return_address(0));
        const bool closetRead = Hat ? (caller == 0x480ff4 || caller == 0x482388) :
                                      (caller == 0x480fc0 || caller == 0x482510);
        if (closetRead && p2Closet && luigiOwned && holder == activeHolder) {
            const auto name = Hat ? outfit.hat.text : outfit.body.text;
            static unsigned messages = 0;
            if (messages < 8) {
                ++messages;
                Logging.Log("[OCoop] CRAZYCAP P2 preview %s=%s", Hat ? "hat" : "body", name);
            }
            return name;
        }
        return ClosetEquipment::Orig(holder);
    }
};
// Only native pad readers and UI helpers inside a P2-owned shop receive
// the owner's port. Actor input, pad enumeration and the mod's explicit
// per-player lookups continue to use their original physical assignments.
static int CrazyCapMenuPort(int native, uintptr_t lr) {
    const int owner = crazycap::shopPort.load(std::memory_order_relaxed);
    if (owner < 0 || native < 0) return native;
    const auto caller = wardrobe_trace::Caller(lr);
    const bool padReader = caller >= PatchOffsets::AlGetPlayerControllerPort + 0x40 &&
                           caller < PatchOffsets::AlIsPadTriggerMinus + 0x40;
    const bool uiReader = caller >= PatchOffsets::RsIsTriggerUiDecide &&
                          caller <= PatchOffsets::RsGetUiRightStick + 0x100;
    const bool shopReader = caller >= 0x2d6560 && caller <= 0x2d9080;
    const bool closetReader = crazycap::p2Closet && caller >= 0x481870 && caller <= 0x4827e8;
    if (!(padReader || uiReader || shopReader || closetReader)) return native;
    if (!OcoopFn<bool (*)(int)>(PatchOffsets::AlIsPadConnected)(owner)) {
        crazycap::shopPort.store(-1);
        return native;
    }
    static unsigned reports = 0;
    if (reports < 12) {
        ++reports;
        Logging.Log("[OCoop] CRAZYCAP input port=%d caller=0x%lx", owner, (unsigned long)caller);
    }
    return owner;
}
HOOK_DEFINE_TRAMPOLINE(CrazyCapMainPort) {
    static int Callback() {
        return CrazyCapMenuPort(Orig(), (uintptr_t)__builtin_return_address(0));
    }
};
HOOK_DEFINE_TRAMPOLINE(CrazyCapOrderedPort) {
    static int Callback(int order) {
        const int native = Orig(order);
        return order == 0 ? CrazyCapMenuPort(native, (uintptr_t)__builtin_return_address(0)) : native;
    }
};
HOOK_DEFINE_TRAMPOLINE(WardrobeLayoutAppear) {
    static void Callback(void* actor) {
        crazycap::ShopOpen(actor, (uintptr_t)__builtin_return_address(0));
        wardrobe_trace::Transition("appear", actor, (uintptr_t)__builtin_return_address(0));
        Orig(actor);
    }
};
HOOK_DEFINE_TRAMPOLINE(WardrobeLayoutKill) {
    static void Callback(void* actor) {
        crazycap::ShopClose(actor);
        wardrobe_trace::Transition("kill", actor, (uintptr_t)__builtin_return_address(0));
        Orig(actor);
    }
};
#endif

// Boot and TitleMenuScene each construct BootLoading. Hide the first copy
// only, leaving the title background and both native state machines active.
HOOK_DEFINE_TRAMPOLINE(ControllerGuideLayoutInit) {
    static void Callback(void* actor, const void* init, const char* archive, const char* suffix) {
#if OCOOP_GAME == 130
        wardrobe_trace::WatchLayout(actor, archive);
#endif
        wardrobe_trace::Layout(archive, (uintptr_t)__builtin_return_address(0));
        if (archive && std::strcmp(archive, "ControllerGuideMulti") == 0) {
            guide::LayoutMessages messages;
            const guide::ScopedLayoutMessages scope(messages);
            Orig(actor, init, archive, suffix);
            Logging.Log("[OCoop] ControllerGuideMulti English fields=0x%02x", messages.fields);
            return;
        }
        Orig(actor, init, archive, suffix);
        if (!archive || std::strcmp(archive, "BootLoading") != 0 ||
            !IsPtr8(reinterpret_cast<uintptr_t>(actor)))
            return;

        // Startup and title layout initialization can run on different threads.
        static std::atomic<bool> bootLayoutSeen{false};
        if (bootLayoutSeen.exchange(true, std::memory_order_relaxed))
            return;

        // This is the same IUseLayout lookup used by setPaneLocalAlpha.
        // The resulting pointer is the root Pane on which FindPaneByName runs.
        constexpr uintptr_t kLayoutInterface = 0x08;
        const auto layoutInterface = reinterpret_cast<uintptr_t>(actor) + kLayoutInterface;
        const auto interfaceTable = *reinterpret_cast<const uintptr_t*>(layoutInterface);
        if (!IsPtr8(interfaceTable))
            return;
        const auto getKeeper =
            *reinterpret_cast<uintptr_t (*const*)(uintptr_t)>(interfaceTable + 0x08);
        const auto keeper = getKeeper(layoutInterface);
        if (!IsPtr8(keeper))
            return;
        const auto inner = *reinterpret_cast<const uintptr_t*>(keeper + 0x10);
        if (!IsPtr8(inner))
            return;
        const auto root = *reinterpret_cast<const uintptr_t*>(inner + 0x18);
        constexpr uintptr_t kPaneParentOffset = 0x18;
        if (!IsPtr8(root) || !IsPtr8(*reinterpret_cast<const uintptr_t*>(root)) ||
            *reinterpret_cast<const uintptr_t*>(root + kPaneParentOffset) != 0) {
            Logging.Log("[OCoop] BootLoading root pane unavailable");
            return;
        }

        // Pane::SetVisible(false): clear only the visibility bit.
        constexpr uintptr_t kPaneFlagsOffset = 0x58;
        constexpr uint8_t kVisible = 0x01;
        auto& flags = *reinterpret_cast<uint8_t*>(root + kPaneFlagsOffset);
        flags &= static_cast<uint8_t>(~kVisible);
        Logging.Log("[OCoop] BootLoading root pane hidden");
    }
};

static bool MatchesUpdatedSwitchExecutable() {
    const auto& rodata = exl::util::GetMainModuleInfo().m_Rodata;
    // The NSO container header is not mapped. The linker build ID is also
    // present after the GNU note name in the executable's read-only segment.
    constexpr unsigned char expectedNote[] = {
        'G', 'N', 'U', 0,
        0xb4, 0x24, 0xbe, 0x15, 0x0a, 0x8e, 0x7d, 0x78,
        0x70, 0x1c, 0xbe, 0x7a, 0x43, 0x9d, 0x9e, 0xbf,
    };
    if (rodata.m_Start == 0 || rodata.m_Size < sizeof(expectedNote))
        return false;

    const auto* begin = reinterpret_cast<const unsigned char*>(rodata.m_Start);
    const auto* end = begin + rodata.m_Size;
    return std::search(begin, end, expectedNote, expectedNote + sizeof(expectedNote)) != end;
}
#endif

extern "C" void exl_main(void* x0, void* x1) {
#if OCOOP_GAME == 130
    if (!MatchesUpdatedSwitchExecutable()) {
        Logging.Log("[OCoop] Expected main build ID b424be150a8e7d78701cbe7a439d9ebf missing from read-only data, co-op hooks skipped");
        return;
    }
#endif
    exl::hook::Initialize();
    exl::patch::impl::InitPatcherImpl();
    ocoop::diagnostics::Initialize();
    Logging.Log("[OCoop] init (OCoopMod, target 0100000000010000 " OCOOP_GAME_VERSION_STRING ")");
#if OCOOP_GAME == 130
    motionassist::Install();
    CrazyCapMainPort::InstallAtOffset(PatchOffsets::AlGetMainControllerPort);
    CrazyCapOrderedPort::InstallAtOffset(PatchOffsets::AlGetPlayerControllerPort);
    WardrobeLayoutAppear::InstallAtOffset(PatchOffsets::LayoutActorAppear);
    WardrobeLayoutKill::InstallAtOffset(PatchOffsets::AlLayoutActorKill);
    ControllerGuideLayoutInit::InstallAtOffset(PatchOffsets::LayoutActorInit);
    ReplaceCoopGuideText::InstallAtOffset(PatchOffsets::LayoutResolvedMessageLength);
#endif

#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_080.inc"
#include "program/diagnostics_private/fragment_082.inc"
#include "program/diagnostics_private/fragment_086.inc"
#include "program/diagnostics_private/fragment_092.inc"
#include "program/diagnostics_private/fragment_094.inc"
#include "program/diagnostics_private/fragment_096.inc"
#include "program/diagnostics_private/fragment_098.inc"
#include "program/diagnostics_private/fragment_100.inc"
#include "program/diagnostics_private/fragment_102.inc"
#include "program/diagnostics_private/fragment_104.inc"
#include "program/diagnostics_private/fragment_106.inc"
#include "program/diagnostics_private/fragment_108.inc"
#include "program/diagnostics_private/fragment_110.inc"
#include "program/diagnostics_private/fragment_112.inc"
#include "program/diagnostics_private/fragment_114.inc"
#include "program/diagnostics_private/fragment_116.inc"
#include "program/diagnostics_private/fragment_118.inc"
#include "program/diagnostics_private/fragment_120.inc"
#include "program/diagnostics_private/fragment_122.inc"
#include "program/diagnostics_private/fragment_124.inc"
#include "program/diagnostics_private/fragment_126.inc"
#include "program/diagnostics_private/fragment_139.inc"
#include "program/diagnostics_private/fragment_143.inc"
#endif

#if PATCH_0052_ENABLED
    Patch0052PauseMenuPrivateMode::InstallAtOffset(
        PatchOffsets::RsIsSeparatePlay);
    Patch0052RequestModeAndRestart::InstallAtOffset(
        PatchOffsets::RsChangeSeparatePlayMode);
    Patch0052SequenceKillSceneForRestart::InstallAtOffset(
        PatchOffsets::HakoniwaSequenceExePlayStage);
    Logging.Log("[OCoop] PATCH-0052 installed (private menu selector + bidirectional scene lifecycle)");
#endif

#if PATCH_0001_ENABLED
    Patch0001CaptureInitInfo::InstallAtOffset(PatchOffsets::P1InitPlayerVCall);
    Patch0001SpawnP2::InstallAtOffset(PatchOffsets::P1PostRegisterInsn);
    Logging.Log("[OCoop] PATCH-0001 installed (A capture @ 0x4c9fa4, B spawn @ 0x4c9fd8)");
#endif
#if PATCH_0002_ENABLED
    Patch0002ForceRecovery::InstallAtOffset(PatchOffsets::RecoveryIsValid);
    Logging.Log("[OCoop] PATCH-0002 installed (force recovery via isValid @ 0x460c90)");
#endif
#if PATCH_0003_ENABLED
    Patch0003RecoverToPartner::InstallAtOffset(PatchOffsets::RecoveryStartRecovery);
    Patch0003ReassertDestination::InstallAtOffset(PatchOffsets::RecoveryDeadExeRecovery);
    Logging.Log("[OCoop] PATCH-0003 installed (recover-to-partner @ 0x460f0c + v2 re-assert @ 0x479884)");
#endif
#if PATCH_0044_ENABLED
    Patch0044HoldBubblePopForSafePartner::InstallAtOffset(
        PatchOffsets::AlIsGreaterEqualStep);
    Logging.Log("[OCoop] PATCH-0044 installed (hold recovery pop until live partner grounded/unhacked; caller LR 0x47a200)");
#endif
#if PATCH_0016_ENABLED
    Patch0016ForceLandIn2D::InstallAtOffset(PatchOffsets::RecoveryDeadExeFall);
    Logging.Log("[OCoop] PATCH-0016 v3 installed (cross-dimension bubble force-land, to2D=%d / to3D=%d fall frames)",
                PATCH_0016_FALL_TIMEOUT_FRAMES, PATCH_0016_FALL_TIMEOUT_TO3D_FRAMES);
#endif
#if PATCH_0017_ENABLED
    Patch0017DokanReceiveMsg::InstallAtOffset(PatchOffsets::DokanReceiveMsg);
    Patch0017TryGetPlayerRedirect::InstallAtOffset(
        PatchOffsets::PlayerHolderTryGetPlayer);
#if OCOOP_GAME == 130
    uproot::StageInit::InstallAtOffset(PatchOffsets::StageSceneInit);
    uproot::Initialize::InstallAtOffset(0x163410);
    partywarp::UpdateNerve::InstallAtOffset(0x6c7650);
    CarryPose::InstallAtOffset(0x516ad0);
    airbubble::Install();
    SharedSunglasses::Install();
    Patch0053PylonExit::InstallAtOffset(PatchOffsets::ElectricWireExeLightningEndToMove);
    Patch0053PylonDeathArea::InstallAtOffset(PatchOffsets::PlayerHackKeeperSendMarioDeathArea);
    Patch0053PylonPreMovementRecovery::InstallAtOffset(PatchOffsets::PlayerAreaCheckerIsInRecovery);
    Patch0053PylonTraceCapture::InstallAtOffset(PatchOffsets::PlayerHackKeeperSetupHack);
    Patch0053PylonTraceCaptureEnd::InstallAtOffset(PatchOffsets::PlayerHackKeeperEndHack);
    Patch0053PylonTraceAbyss::InstallAtOffset(PatchOffsets::AlSetNerve);
    ExperimentalDoor<PatchOffsets::DoorWarpReceiveMsg>::InstallCandidate();
    ExperimentalDoor<PatchOffsets::DoorWarpStageChangeReceiveMsg>::InstallCandidate();
    Logging.Log("[OCoop] Spark Pylon rider-aware exit installed");
    Logging.Log("[OCoop] Spark Pylon Test 3: scripted rider guards and capture/recovery trace installed");
#endif
    Logging.Log("[OCoop] PATCH-0017 v3 installed (2D valve P2 enter/exit; receiveMsg scope + shared PlayerHolder::tryGetPlayer redirect)");
#if PATCH_0047_ENABLED
    Patch0047PictureReceiveMsg::InstallAtOffset(
        PatchOffsets::PictureStageChangeReceiveMsg);
    Logging.Log("[OCoop] PATCH-0047 v2 installed (painting sender selector; shared tryGetPlayer redirect during receiveMsg)");
#endif
#endif
#if PATCH_0019_ENABLED && PATCH_0014_ENABLED
#if PATCH_0028_ENABLED
    Patch0028BlockBrick2DCoin::InstallAtOffset(PatchOffsets::BlockBrick2DReceiveMsg);
    Patch0028BlockQuestion2DCoin::InstallAtOffset(PatchOffsets::BlockQuestion2DReceiveMsg);
    Logging.Log("[OCoop] PATCH-0028 installed (BlockBrick2D + BlockQuestion2D P1/P2 attribution; exact type-0 singles + one-per-accepted-hit type-8 multi; native total untouched)");
#endif
    Patch0019DirectCoin3D::InstallAtOffset(PatchOffsets::AlSendMsgPlayerItemGet);
    Patch0019DirectCoin2D::InstallAtOffset(PatchOffsets::Coin2DReceiveMsg);
    Patch0019CoinCountUpScope::InstallAtOffset(PatchOffsets::CoinExeCountUp);
    Patch0019ScopedAddCoin::InstallAtOffset(PatchOffsets::GameDataAddCoin);
    Logging.Log("[OCoop] PATCH-0019 combined COINS/MOONS HUD installed (coin target=%d moon target=%d native pools untouched)",
                ocoop::config::Get().coinRaceTarget,
                ocoop::config::Get().moonRaceTarget);
#if PATCH_0020_ENABLED
#if OCOOP_GAME == 130
    MetroVictoryStart::InstallAtOffset(PatchOffsets::MofumofuExeDemoBattleEndBefore);
    MetroCityEnd::InstallAtOffset(PatchOffsets::StageSceneStateGetShineMainExeDemoEndCity);
    Logging.Log("[OCoop] METRO native victory guard installed (1.4.1 mapped entries)");
    MoonDemoPlayer::Install();
    InstallMoonStates<0x488430, 0x488bd0, 0x488e10, 0x488f90, 0x489050,
                      0x4896a0, PatchOffsets::StageSceneStateGetShineMainExeDemoGetStart, 0x489ea0, 0x489f20, 0x48a000, 0x48a080,
                      0x48a420, 0x48a580, 0x48a6c0>();
#endif
    Patch0020ShineCollector::InstallAtOffset(PatchOffsets::ShineReceiveMsg);
    Logging.Log("[OCoop] PATCH-0020 installed (per-player ShineGet crediting; native moon progression untouched)");
#if PATCH_0021_ENABLED
    Logging.Log("[OCoop] PATCH-0021 installed (persistent per-save/per-world coin+moon scores; v1 moon migration; two-slot journal)");
#if PATCH_0022_ENABLED
    Logging.Log("[OCoop] PATCH-0022 installed (native first-vs-repeat Shine selector; repeat five-coin ownership; coalesced persistence)");
#endif
#endif
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_044.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_045.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_046.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_047.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_048.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_059.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_061.inc"
#endif
#endif
#if PATCH_0004_ENABLED
    Patch0004CoopCameraMidpoint::InstallAtOffset(PatchOffsets::ActorCameraTargetCalcTrans);
    Logging.Log("[OCoop] PATCH-0004 installed (co-op camera midpoint @ 0x971fd8)");
#endif
#if PATCH_0005_ENABLED
    /* No hook of its own — rides in PATCH-0001 hook B (changeMultiPlayMode
     * after P2 registers). Logged here for build-identity checks. */
    Logging.Log("[OCoop] PATCH-0005 armed (multi-play pad mode on P2 spawn)");
#endif
#if PATCH_0006_ENABLED
    Patch0006OutOfViewBubble::InstallAtOffset(PatchOffsets::PlayerHakoniwaControl);
    Logging.Log("[OCoop] PATCH-0006 installed (out-of-view bubble via control @ 0x420630, dist=%.0f)",
                (double)ocoop::config::Get().bubbleDistance);
#if PATCH_0043_ENABLED
    Logging.Log("[OCoop] PATCH-0043 v5 armed (controlled actor ground/water selector)");
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_049.inc"
#endif
#endif
#if PATCH_0024_ENABLED
    Patch0024ChangeWorldDetach::InstallAtOffset(PatchOffsets::DemoChangeWorldSceneExeTalk);
    Logging.Log("[OCoop] PATCH-0024 installed (change-world HUD detach @ 0x4a7070)");
#endif
#if PATCH_0025_ENABLED
    Patch0025CameraStickP2::InstallAtOffset(PatchOffsets::PlayerCameraCalcCameraMoveInput);
    Logging.Log("[OCoop] PATCH-0025 installed (shared-camera stick merge @ 0x57309c; P2 via tryGetPlayerActor)");
#endif
#if PATCH_0026_ENABLED
    Logging.Log("[OCoop] PATCH-0026 armed (custom MoonTotal uses current-kingdom getGotShineNum @ 0x528974)");
#endif
#if PATCH_0027_ENABLED
    Logging.Log("[OCoop] PATCH-0027 armed (Grand Shine type 2 credits three private moons; repeat selector preserved)");
#endif
#if PATCH_0009_ENABLED
    PlayerDeadJudge::InstallAtOffset(PatchOffsets::PlayerJudgeDead);
    PlayerDeathDrawJudge::InstallAtOffset(PatchOffsets::PlayerJudgeDrawForward);
    PlayerLastHeart::InstallAtOffset(PatchOffsets::PlayerFunctionIsPlayerHitPointOne);
#if OCOOP_GAME == 130
    using namespace heartpickup;
    AssistRecovery::InstallAtOffset(PatchOffsets::AssistRecoveryUpdate);
    Receive<PatchOffsets::HeartReceive>::InstallAtOffset(PatchOffsets::HeartReceive);
    Receive<PatchOffsets::Heart2DReceive>::InstallAtOffset(PatchOffsets::Heart2DReceive);
    Receive<PatchOffsets::LifeUpReceive>::InstallAtOffset(PatchOffsets::LifeUpReceive);
    Receive<PatchOffsets::LifeUp2DReceive>::InstallAtOffset(PatchOffsets::LifeUp2DReceive);
    IsFull::InstallAtOffset(PatchOffsets::HealthIsFull);
    IsFullWithLifeUp::InstallAtOffset(PatchOffsets::HealthIsFullWithLifeUp);
    LifeUpRoute::InstallAtOffset(PatchOffsets::GameDataGetPlayerHitPoint);
    RecoverOne::InstallAtOffset(PatchOffsets::RecoverOneHeart);
#endif
    Patch0009P2Damage::InstallAtOffset(PatchOffsets::PlayerDamageKeeperDamage);
    Patch0009P2DamageForce::InstallAtOffset(PatchOffsets::PlayerDamageKeeperDamageForce);
    Patch0009P2Dead::InstallAtOffset(PatchOffsets::PlayerDamageKeeperDead);
    Patch0009LifeMaxUpAcquire::InstallAtOffset(PatchOffsets::GameDataGetLifeMaxUpItem);
    Logging.Log("[OCoop] PATCH-0009 installed (P2 private health, event-driven Life-Up, base max=%d)",
                PATCH_0009_P2_HEALTH_MAX);
#endif
#if PATCH_0009_MOON_HEAL_ENABLED && PATCH_0009_ENABLED
    Patch0009MoonHealActorMax::InstallAtOffset(PatchOffsets::GameDataRecoveryPlayerMax);
    Patch0009MoonHealSystemMax::InstallAtOffset(
        PatchOffsets::GameDataRecoveryPlayerMaxForSystem);
    Logging.Log("[OCoop] PATCH-0009 moon-heal broadcast installed (actor+system full-recovery wrappers)");
#endif
#if PATCH_0010_ENABLED
    Patch0010P2DeadStatus::InstallAtOffset(PatchOffsets::PlayerFunctionIsPlayerDeadStatus);
    Patch0010P2DamageLifeDead::InstallAtOffset(PatchOffsets::PlayerStateDamageLifeExeDead);
    Logging.Log("[OCoop] PATCH-0010 installed (symmetric native death + delayed respawn seconds=%.2f frames=%u)",
                ocoop::config::Get().respawnDelaySeconds,
                ocoop::config::RespawnDelayFrames());
#endif
#if PATCH_0033_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
    Patch0033P2TerminalForceRecoveryToDamage::InstallAtOffset(
        PatchOffsets::PlayerForceRecoveryHelper);
    Logging.Log("[OCoop] PATCH-0033 installed (P2 terminal checkDeathArea producer -> native Damage @ helper 0x4273f4)");
#endif
#if PATCH_0034_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
    Patch0034P1DirectDeadToDamage::InstallAtOffset(
        PatchOffsets::P1DirectDeadSetNervePreCall);
    Logging.Log("[OCoop] PATCH-0034 installed (P1 direct terminal cliff producer -> native Damage @ 0x427380)");
#endif
#if PATCH_0035_ENABLED && PATCH_0003_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
    Logging.Log("[OCoop] PATCH-0035 armed (P1 delayed recovery seeds native safety point from live P2)");
#endif
#if PATCH_0038_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
    Patch0038P1SurvivorCameraStopArea::InstallAtOffset(
        PatchOffsets::CameraStopJudgeIsStop);
    Logging.Log("[OCoop] PATCH-0038 installed (confirmed one-heart cliff + terminal survivor camera handoff to P2)");
#if PATCH_0040_ENABLED
    Logging.Log("[OCoop] PATCH-0040 armed (health-independent gravity-relative P1 cliff-camera handoff to P2)");
#endif
#if PATCH_0041_ENABLED
    Logging.Log("[OCoop] PATCH-0041 armed (hold P2 camera ownership through P1 native Abyss recovery landing)");
#endif
#if PATCH_0042_ENABLED
    Logging.Log("[OCoop] PATCH-0042 armed (exclude P2 cliff fall, terminal delay, and Abyss recovery from live-P1 camera)");
#endif
#if PATCH_0046_ENABLED
    Logging.Log("[OCoop] PATCH-0046 armed (early cliff-camera handoff requires native PlayerColliderHakoniwa no-ground state)");
#endif
#if PATCH_0045_ENABLED
    Logging.Log("[OCoop] PATCH-0045 v3 armed (capture-hold through FIRE camera priority over cliff handoff)");
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_064.inc"
#include "program/diagnostics_private/fragment_068.inc"
#include "program/diagnostics_private/fragment_071.inc"
#include "program/diagnostics_private/fragment_074.inc"
#include "program/diagnostics_private/fragment_077.inc"
#include "program/diagnostics_private/fragment_078.inc"
#endif
#endif
#if PATCH_0018_ENABLED && PATCH_0002_ENABLED && PATCH_0009_ENABLED && PATCH_0010_ENABLED
    Logging.Log("[OCoop] PATCH-0018 armed (P2 pre-movement last-heart terminal selector; zero new hooks)");
#endif
#if PATCH_0015_ENABLED
    Patch0015TeamMissGate::InstallAtOffset(PatchOffsets::StageSceneStateMissCheckMiss);
    Logging.Log("[OCoop] PATCH-0015 installed (full miss only when both players down; replace/no trampoline)");
#endif
#if PATCH_0014_ENABLED
    Patch0014P2HudLayoutCtor::InstallAtOffset(PatchOffsets::StageSceneLayoutCtor);
    Patch0014P2HudLayoutEnd::InstallAtOffset(PatchOffsets::StageSceneLayoutEnd);
    Patch0014P2HudLayoutStart::InstallAtOffset(PatchOffsets::StageSceneLayoutStart);
    Logging.Log("[OCoop] PATCH-0014 v8 installed (P2 CounterLife HUD; demo-aware scene-layout end + isActiveDemo restore)");
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_050.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_051.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_052.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_053.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_054.inc"
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_055.inc"
#endif
#if PATCH_0007_ENABLED
    Patch0007CoopCameraZoom::InstallAtOffset(PatchOffsets::CameraPoserFollowLimitCalcDistanceRaw);
    Logging.Log("[OCoop] PATCH-0007 installed (co-op FollowLimit zoom @ 0x0c8b9c, base=%.2f max=%.2f)",
                (double)PATCH_0007_BASE_ZOOM, (double)PATCH_0007_MAX_ZOOM);
#endif
#if PATCH_0008_ENABLED
    Patch0008CoopCameraFinalZoom::InstallAtOffset(PatchOffsets::CameraPoserFollowLimitCalcCameraPose);
    Logging.Log("[OCoop] PATCH-0008 installed (final-pose co-op zoom @ 0x0caa60; defaults base=%.2f max=%.2f start=%.0f full=%.0f lerp=%.3f; LayeredFS config reloads each stage)",
                patch0008::BaseZoom(), patch0008::MaxZoom(),
                patch0008::SeparationStart(), patch0008::SeparationFull(),
                patch0008::Lerp());
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_056.inc"
#endif
#if PATCH_0011_ENABLED
    Patch0011P2AreaChangeStage::InstallAtOffset(PatchOffsets::RsTryChangeNextStage);
    Logging.Log("[OCoop] PATCH-0011 installed (P2 ChangeStage-area poll @ 0x4d2c54)");
#endif
#if PATCH_0012_ENABLED
    Patch0012DemoShieldStart::InstallAtOffset(PatchOffsets::PlayerHakoniwaStartDemoPuppetable);
    Patch0012DemoShieldEnd::InstallAtOffset(PatchOffsets::PlayerHakoniwaEndDemoPuppetable);
    Logging.Log("[OCoop] PATCH-0012 installed (capture shield @ 0x421b84/0x421e2c)");
#endif
#if PATCH_0039_ENABLED
    Patch0039RejectOccupiedKillerCapture::InstallAtOffset(PatchOffsets::KillerStateHackReceiveMsgHackStart);
    Logging.Log("[OCoop] PATCH-0039 installed (reject occupied Bullet Bill capture @ 0x149740)");
#endif
#if PATCH_0013_ENABLED
    Patch0013CapReturnOwner::InstallAtOffset(PatchOffsets::RsGetPlayerHeadPos);
    Logging.Log("[OCoop] PATCH-0013 v2 installed (cap-return owner @ 0x56f618)");
#endif
#if PATCH_0048_ENABLED
    Patch0048P2MapOpenTrigger::InstallAtOffset(PatchOffsets::RsIsTriggerMapOpen);
    Logging.Log("[OCoop] PATCH-0048 installed (P2 map-open via native dual-port acceptor @ 0x576a04 -> 0x576d1c)");
#endif

#if PATCH_0049_ENABLED
    Patch0049UiLeftStick::InstallAtOffset(PatchOffsets::RsGetUiLeftStick);
#if OCOOP_GAME == 130
    // Exact executable build gate already applies to this installation block.
    WardrobeTraceDecide::InstallAtOffset(PatchOffsets::RsIsTriggerUiDecide);
#endif
    Patch0049UiRightStick::InstallAtOffset(PatchOffsets::RsGetUiRightStick);
    Patch0049MapConfirm::InstallAtOffset(PatchOffsets::StageMapTryCheckpointWarp);
    Logging.Log("[OCoop] PATCH-0049 installed (P2 map navigation: pan @ 0x576afc, zoom @ 0x576bfc, confirm @ 0x4f161c)");
#endif

#if PATCH_0050_ENABLED
    Patch0050BalloonWait::InstallAtOffset(PatchOffsets::EventFlowNodeMessageBalloonExeWait);
#if OCOOP_GAME == 130
    const auto base = (uintptr_t)exl::util::modules::GetTargetOffset(0);
    const auto word = [base](uintptr_t pc) { return *reinterpret_cast<const uint32_t*>(base+pc); };
    const auto calls = [&](uintptr_t pc, uintptr_t target) {
        return ocoop::wardrobe::IsDirectCall(word(pc)) &&
            ocoop::wardrobe::BranchTargets(word(pc), pc, target);
    };
    crazycap::wardrobeMapped = word(0x4c4d3c) == (0xf9400394u | (0x6f8u/8 << 10)) &&
        word(0x4c4da0) == (0xf9400394u | (0x700u/8 << 10)) &&
        word(0x4c4ec8) == (0x91000380u | (0x718u << 10)) &&
        word(0x4c4ef0) == (0x91000380u | (0x770u << 10)) &&
        calls(0x482730, 0x4d7080) && calls(0x482748, 0x4d70b0) &&
        calls(0x48278c, 0x4d6960) && calls(0x4827cc, 0x4d6890) &&
        calls(0x480fbc, 0x4d67f0) && calls(0x48250c, 0x4d67f0) &&
        calls(0x480ff0, 0x4d6840) && calls(0x482384, 0x4d6840) &&
        word(0x4d6814) == 0xf9439294 && word(0x4d6864) == 0xf943be94 &&
        calls(0x2d8390, 0x4d6890) && calls(0x2d83bc, 0x4d6960) &&
        calls(0x2d9104, 0x4d6890) && calls(0x2d9130, 0x4d6960) &&
        calls(0x2d89ac, 0x4d70b0) && calls(0x2d89d8, 0x4d7080) &&
        word(0x2d83c0) == 0xf9413e68 && word(0x2d9164) == 0xa9427bfd;
    if (crazycap::wardrobeMapped) {
        ClosetEquipment<false>::InstallAtOffset(0x4d67f0);
        ClosetEquipment<true>::InstallAtOffset(0x4d6840);
        ShopCompleteWear::InstallAtOffset(0x2d83c0);
        ShopCompleteWear::InstallAtOffset(0x2d9164);
        ClosetClearFlag<true>::InstallAtOffset(0x4d7080);
        ClosetClearFlag<false>::InstallAtOffset(0x4d70b0);
        ClosetWear<true>::InstallAtOffset(0x4d6960);
        ClosetWear<false>::InstallAtOffset(0x4d6890);
        Logging.Log("[OCoop] CRAZYCAP wardrobe mapped cap=0x6f8 cloth=0x700 preview-sites=4");
    } else Logging.Log("[OCoop] CRAZYCAP wardrobe executable mismatch");
    WardrobeRequestIcon::DescribeExecutable();
    WardrobeRequestIcon::InstallCandidate();
#endif
    Patch0050TalkTextAnim::InstallAtOffset(PatchOffsets::TalkMessageExeTextAnim);
    Patch0050TalkIconWait::InstallAtOffset(PatchOffsets::TalkMessageExeIconWait);
    Logging.Log("[OCoop] PATCH-0050 installed (P2 NPC talk: balloon @ 0x1b79ec nearest-player, message @ 0x20de5c/0x20e068 dual-port)");
#endif
#if PATCH_0051_ENABLED
    Patch0051CoalesceCompletedPausePreset::InstallAtOffset(
        PatchOffsets::GraphicsPresetDirectorRequestPreset);
    Logging.Log("[OCoop] PATCH-0051 installed (forward first exact Pause preset per director; suppress completed reapplications)");
#endif
#if OCOOP_DEV_DIAGNOSTICS
#include "program/diagnostics_private/fragment_057.inc"
#endif
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
