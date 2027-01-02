#pragma once
// A8++ v4.0.0 ARM64. Keep model diversity and native texture resolution.
// Only the AI factory and the post-restart roster can populate the scheduler.
#include "a8pp_relays.h"

#include <android/log.h>
#include <dlfcn.h>
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "arm64_hook.h"
#include "a8pp_config.h"
#include "a8pp_mt.h"
#include "a8pp_instancing.h"
#include "a8pp_range_preview.h"

#define ENG_DIAG(...) a8diag::log("A8PP_1024", __VA_ARGS__)
#define ENG_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_1024", __VA_ARGS__)
#define ENG_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_1024", __VA_ARGS__)
#define ENG_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "A8PP_1024", __VA_ARGS__)

namespace a8eng {

// ============================================================================
// Verified libmyAndroid.so (A8++ v4.0.0 arm64-v8a) Offsets
// ============================================================================
static constexpr uint64_t OFF_BULLET_CTOR_INFO         = 0x02225c50; // {512, 512, 0, 0} -> {16384, 16384, 0, 0}
static constexpr uintptr_t OFF_BULLET_WORLD_VT         = 0x028777d0; // BulletPhysicsWorld base vtable (+0x30 StepSync, +0x38 StepAsync)
static constexpr uintptr_t OFF_BULLET_WORLD_SUB_VT     = 0x028778c8; // BulletPhysicsWorld runtime subclass vtable (+0x30 0x190d4d0, +0x38 0x190bf50)
static constexpr uint64_t OFF_DECAL_POOL_LOOP_BRANCH   = 0x00595dcc; // cbnz x0, 0x595d64 (DecalManager kDecalFiles[32] OOB fix)
static constexpr uint64_t OFF_DECAL_POOL_LOOP_START    = 0x00595d64;
static constexpr uint64_t OFF_DECAL_POOL_LOOP_DONE     = 0x00595dd0;
static constexpr uint64_t OFF_CAR_VIS_SET_DECAL        = 0x0043fa64; // CarVisualImpl::SetDecal(self, paintInfo, const JetString* decalName)
static constexpr uint64_t OFF_AI_NAME_POPULATE         = 0x00468dc4; // AiNamePool::Populate(pool) (53 native AI names)
static constexpr uint64_t OFF_AI_NAME_POP              = 0x00468f60; // AiNamePool::PopRandom(pool, carId) [sret in x8]

static constexpr uintptr_t OFF_SETUP_INIT = 0xaff604, OFF_RESTART = 0xb03538;
static constexpr uint64_t OFF_RACESETUP_CREATE_AI      = 0x00b05350; // RaceSetupSP::CreateAIRacer (7 reg args; Car & Bike)
static constexpr uint64_t OFF_AI_POOL_POPULATE         = 0x00546bf4; // AiVehiclePool::Populate(pool, filter, ranksVec, flag, customList)
static constexpr uint64_t OFF_VEH_DEF_GET_TYPE         = 0x0042e408; // GetVehicleType(vehDef) -> 0=Car, 1=Bike
static constexpr uint64_t OFF_GLOBAL_VEH_MGR           = 0x028e3248; // VehicleManager* (+0x08..+0x10 all VehicleDef*)
static constexpr uint64_t OFF_RACESETUP_SHUTDOWN       = 0x00b02aa8; // RaceSetupSP::Shutdown (vtable +0x98, NOT +0x38 Update!)
static constexpr uint64_t OFF_GAMEMODE_UPDATE          = 0x00a42c64; // GameModeBase::Update(self, dt)
static constexpr uint64_t OFF_GAMEMODE_PLAYER_CTRL     = 0x00a44ed8; // GameModeBase::+0x2F0 (PlayerInputController RTTI)
static constexpr uint64_t OFF_GAMEMODE_CHECK_OVERTAKE  = 0x00a44f7c; // GameModeBase::CheckCloseOvertake (+0x2F8, O(N^3) killer!)
static constexpr uint64_t OFF_GAMEMODE_LAP_CHECK       = 0x00a450dc; // GameModeBase::+0x300 (O(N) inner loop on lap change)
static constexpr uint64_t OFF_GAMEMODE_RIVAL_FLAG      = 0x00a453ec; // GameModeBase::+0x308 (AI rival flag RTTI)
static constexpr uint64_t OFF_GAMEMODE_OBJECTIVES      = 0x00a4549c; // GameModeBase::+0x310 (ignores info, 2048x/tick!)
static constexpr uint64_t OFF_GAMEMODE_MISSIONS        = 0x00a459b8; // GameModeBase::+0x328 (ignores info, 2048x/tick!)
static constexpr uintptr_t OFF_QUEUE = 0x9ee640, OFF_GRADE = 0x9ecbf8;
static constexpr uintptr_t OFF_BIKE_VT = 0x27817d8, OFF_VISUAL = 0x4401e8;
static constexpr uintptr_t OFF_SCENE_VT    = 0x0289f018; // Scene (+0xA0 RenderPass 0x1bc5f98)
static constexpr uint64_t  OFF_SCENE_RENDER_PASS       = 0x01bc5f98; // jet::Scene::RenderPass(scene, passId) — also tail-called by A8Scene::RenderPass (0x131ef70)!
static constexpr uint64_t  OFF_SCENE_PASS_BEGIN_CALL   = 0x01bc60a4; // bl 0x1bfaf10 inside Scene::RenderPass (camera & occluders ready)
static constexpr uint64_t  OFF_SCENE_PASS_CULL_CALL    = 0x01bc610c; // bl 0x1bc62a4 (Scene::IsCulled) inside Scene::RenderPass
static constexpr uint64_t  OFF_CAM_IS_DIRTY            = 0x01baffc0; // jet::Camera::IsDirty(cam)
static constexpr uint64_t  OFF_CAM_UPDATE_MATS         = 0x01baf924; // jet::Camera::UpdateMatricesAndFrustum(cam)
static constexpr uint64_t  OFF_FLUSH_SORT_CALL         = 0x01c003b8; // bl 0x1c1e92c (std::sort) inside FlushQueueInternal
static constexpr uint64_t  OFF_FLUSH_CMP_0             = 0x01c008c0; // RenderItem cmp: pass/layer asc, key asc
static constexpr uint64_t  OFF_FLUSH_CMP_1             = 0x01c008f8; // RenderItem cmp: layer asc, dist asc, key asc
static constexpr uint64_t  OFF_FLUSH_CMP_2             = 0x01c00944; // RenderItem cmp: layer asc, dist desc, key asc
static constexpr uintptr_t OFF_RENDERER_VT = 0x028a0278; // Renderer (+0x150 SubmitMesh 0x1c00f9c, +0x158 FlushQueues 0x1c007ac)
static constexpr uint64_t  OFF_MODEL_RENDER            = 0x01bbd39c; // Model::Render(model)
static constexpr uint64_t  OFF_VEC_PTR_PUSH_BACK       = 0x01c1f3e4; // vector<RenderItem*>::push_back(vec, item*)
static constexpr uint64_t  OFF_RENDERER_DRAW_ITEM      = 0x01c02764; // Renderer::DrawRenderItem(rend, item)
static constexpr uint64_t  OFF_DRAW_ITEM_DRAW_CALL     = 0x01c02bf0; // bl 0x1c04e18 (DrawMesh inside DrawRenderItem)
static constexpr uint64_t  OFF_GET_GL_CONTEXT          = 0x01c0df98; // GetGLContext(void** out_ctx)
static constexpr uint64_t  OFF_GAMEMODE_SLOT_2E8       = 0x00a45da4; // GameModeBase::+0x2E8 (calls O(N) vt[+0x100] x 2048!)
static constexpr uint64_t  OFF_GMR_UPDATE              = 0x00a678e4; // GameModeRendererBase::Update(gmr, dt)
static constexpr uint64_t  OFF_GMR_COUNT_ACTIVE        = 0x00a6782c; // GameModeRendererBase::CountActiveRacers (2048-loop/tick!)
static constexpr uint64_t  OFF_GMR_HUDITEMS_CALL       = 0x00a67fc0; // bl 0x00a68a2c (UpdateFlyingHUDItems)
static constexpr uint64_t  OFF_MINIMAP_UPDATE_CAM_CALL = 0x00a68028; // bl 0x00a3d5b4 (Minimap::UpdateCamera)
static constexpr uint64_t  OFF_MINIMAP_COLLECT_DOTS    = 0x00a6b490; // Minimap::CollectRacerDots(gmr, outVec)
static constexpr uint64_t  OFF_MINIMAP_VEC_INSERT      = 0x00a6b8f0; // vector<MinimapDot>::insert(vec, pos, first, last)
static constexpr uint64_t  OFF_CAM_SET_VIEWPORT        = 0x01baf838; // Camera::SetViewport(cam, const int32_t rect[4])
static constexpr uint64_t  OFF_GOT_GL_SHADER_SOURCE    = 0x028c1438;
static constexpr uint64_t  OFF_CAM_GET_ASPECT          = 0x01baf8d8; // Camera::GetAspectRatio(cam)

static constexpr uint64_t  OFF_LOOK_DIR_QUAT           = 0x00438044; // LookDirQuat(lookDir*, upDir*) [sret x8]
static constexpr uint64_t  OFF_GLOBAL_TRACKPOS_MGR     = 0x028e36c8; // TrackPosMgr* (+0x08 = Track*)
static constexpr uint64_t  OFF_GLOBAL_WORLD_MGR        = 0x028e3250; // World* (EntityManager)
static constexpr uint64_t  OFF_WORLD_GET_ENT_COUNT     = 0x01b96d28; // World::GetEntityCount(world)
static constexpr uint64_t  OFF_WORLD_GET_ENT           = 0x01b96d4c; // World::GetEntity(world, idx)
static constexpr uint64_t  OFF_VT_RACEPOINT            = 0x02792b38; // RacePoint primary vtable (+0x48 = world Vec3f)
static constexpr uint64_t  OFF_VT_DECO                 = 0x0278f470; // Deco primary vtable (0x600d48 isType, 0x4d81fc pos+0x48)
static constexpr uint64_t  OFF_RTTI_DECO               = 0x028e3298; // Deco RTTI type_info (used by Minimap::Init 0xa3edf0)
static constexpr uint64_t  OFF_TRACKPOS_UPDATE_CALL    = 0x009eaf90; // bl 0x014a417c (TrackPosMgr::Update)
static constexpr uint64_t  OFF_TRACKPOS_UPDATE_SEG     = 0x014a43d0; // TrackPosMgr::UpdateRacerSegment(mgr, entry, dt)
static constexpr uintptr_t OFF_WHEEL_VT = 0x27859e0, OFF_REMOVE_CTRL = 0x465d1c;
static constexpr uint64_t OFF_GAMEMODE_REMOVE_RACER    = 0x00a43920; // GameModeBase::RemoveRacer(self, racer)
static constexpr uint64_t OFF_GMR_UPDATE_HUD_TEXT      = 0x00a6be90; // GameModeRendererBase::UpdateFlyingHUDText (O(N^2) killer!)

static constexpr uint64_t OFF_AICTRL_UPDATE            = 0x0046a840; // AiInputController::Update(self, dt)
static constexpr uint64_t OFF_AICTRL_UPDATE_RAIL       = 0x004692ec; // AiInputController::UpdateRailMode(self, dt)
static constexpr uint64_t OFF_AICTRL_UPDATE_ROUTE      = 0x0046c5d4; // AiInputController::UpdateRoute(self, dt)
static constexpr uint64_t OFF_MAKE_ROT_DIR_UP          = 0x00438044; // MakeRotationFromDirAndUp(dir*, up*) -> sret Quat4f
static constexpr uint64_t OFF_TRACK_SPLINE_MGR         = 0x028e36c8; // TrackSplineMgr* (+0x08 graph, +0x10 wayMgr)
static constexpr uint64_t OFF_WAYMGR_NEXT_SEG          = 0x014a2664; // WayMgr::NextSegmentOnWay(wayMgr, cursor*) -> RouteCursor
static constexpr uint64_t OFF_WAYMGR_PREV_SEG          = 0x014a2700; // WayMgr::PrevSegmentOnWay(wayMgr, cursor*) -> RouteCursor
static constexpr uint64_t OFF_AICTRL_RAIL_DECISION     = 0x00469850; // ldrb w8, [x25, #0x3d]; cbz w8, 0x469400
static constexpr uint64_t OFF_AICTRL_RAIL_CONT_DST     = 0x00469858;
static constexpr uint64_t OFF_AICTRL_RAIL_DISALLOW_DST = 0x00469400;
static constexpr uint64_t OFF_AICTRL_RAIL_ENTER_DST    = 0x00469878;
static constexpr uint64_t OFF_AICTRL_RAIL_EXIT_DST     = 0x00469408;

static constexpr uint64_t OFF_AIDIR_ADD_INTERACT       = 0x00465c04; // AiDirectorBase::AddRacerForInteraction
static constexpr uint64_t OFF_AIDIR_REM_INTERACT       = 0x00465c6c; // AiDirectorBase::RemoveRacerForInteraction
static constexpr uint64_t OFF_AIDIR_SET_PLAYER_FIN     = 0x00465bd0; // AiDirectorBase::SetPlayerFinished
static constexpr uintptr_t OFF_AIDIR_NORM_VT = 0x277b5c0, OFF_AIDIR_ELIM_VT = 0x277b490;
static constexpr uintptr_t OFF_AIDIR_INF_VT  = 0x277b528, OFF_AIDIR_TKD_VT  = 0x277b658;
static constexpr uint64_t OFF_INFECT_SPREAD_SITE       = 0x00a52428; // ldp x22, x23, [x19, #0xb8] (O(N^2) loop start)
static constexpr uint64_t OFF_INFECT_SPREAD_RESUME     = 0x00a52578; // ldr w8, [x19, #0x17c] (after O(N^2) loop)
static constexpr uint64_t OFF_GAMELEVEL_GET_FOCUSED    = 0x009eae8c; // GameLevel::GetFocusedRacer
static constexpr uint64_t OFF_GAMELEVEL_UPDATE         = 0x009eae9c; // GameLevel::Update(self, dt_us)
static constexpr uint64_t OFF_GAMELEVEL_RESTART        = 0x009ec28c; // GameLevel::Restart(self, arg)
static constexpr uint64_t OFF_GAMELEVEL_RENDER         = 0x009ed1d8; // GameLevel::Render(self)
static constexpr uint64_t OFF_TKD_CREATE_VICTIMS       = 0x00a92e88; // GameModeTakedownSP::CreateVictims(gm, factory)
static constexpr uint64_t OFF_TKD_VICTIM_LOOP_CMP      = 0x00a933c0; // cmp w20, #5 (0x7100169f)
static constexpr uint64_t OFF_TKD_VICTIM_LOOP_CONT     = 0x00a92fd4; // next victim loop head
static constexpr uint64_t OFF_TKD_VICTIM_LOOP_DONE     = 0x00a933c8; // loop exit
static constexpr uint64_t OFF_TKD_SPAWN_VICTIMS        = 0x00a943cc; // GameModeTakedownSP::SpawnVictims(gm)
static constexpr uint64_t OFF_TEXLOADER_GET            = 0x01c43378; // TextureLoader::GetInstance()
static constexpr uint64_t OFF_TEXLOADER_UNLOAD         = 0x01c45434; // TextureLoader::Unload(tl)
static constexpr uint64_t OFF_MODELMGR_SINGLETON       = 0x02910758; // ModelManager*
static constexpr uint64_t OFF_TEXLOADER_SINGLETON      = 0x029135b8; // TextureLoader*
static constexpr uint64_t OFF_VIS_SOUND_BANK           = 0x0043f8f8;
static constexpr uint64_t OFF_CAR_VIS_BOOST_FX         = 0x005524b8; // CarVisual boost/nitro FX controller Update(self, dt, racer)
static constexpr uintptr_t OFF_FRUSTUM_CULL_SPHERE = 0x1bb6720;

static constexpr uint64_t OFF_CAR_SET_RAIL_PHYSICS     = 0x014dee50; // AsphaltCar::SetRailPhysics(bool offBullet)
static constexpr uint64_t OFF_VEH_SET_PHYSICS          = 0x014c7e30; // Vehicle::SetPhysicsEnabled(veh, bool enable)
static constexpr uint64_t OFF_VEH_SET_RAIL_PHYSICS     = 0x014c7efc; // Vehicle::SetRailPhysics(veh, bool isRail)
static constexpr uint64_t OFF_CAR_VIS_UPDATE_POST      = 0x00440518; // VehicleVisualImpl::UpdatePost(self) (e0 particles/FX/infected swap)
static constexpr uint64_t OFF_CAR_VIS_RENDER           = 0x00441e8c; // CarVisualImpl::Render(self, plane)
static constexpr uint64_t OFF_CAR_VIS_SHOULD_BLINK     = 0x00442860; // CarVisualImpl::ShouldBlinkHide(self) (112-byte func -> short replace)
static constexpr uint64_t OFF_CAR_VIS_UPDATE_LIGHT     = 0x004428d0; // CarVisualImpl::UpdateLightAndMaterials(self, tick)
static constexpr uint64_t OFF_CAR_VIS_UPDATE_LOD       = 0x00442c24; // CarVisualImpl::UpdateModelLod(self, model)
static constexpr uint64_t OFF_CAR_VIS_UPDATE_XFORM     = 0x004439d0; // CarVisualImpl::UpdateTransform(self, flag)
static constexpr uint64_t OFF_CAR_VIS_SET_DEF          = 0x00443bb0; // VehicleVisualImpl::SetVisualDef(self, def)
static constexpr uint64_t OFF_BIKE_VIS_SET_DEF         = 0x0051c96c; // BikeVisualImpl::SetVisualDef(self, def)
static constexpr uint64_t OFF_NODE_SET_TRS             = 0x01bbc0e8; // Node::SetTRS(rootNode, pos*, rot*, scale*)
static constexpr uint64_t OFF_NODE_SET_TRS_LOCAL       = 0x01bc433c; // Node::SetTRSLocal(root, pos*, rot*, scale*) (no child walk!)
static constexpr uint64_t OFF_NODE_UPDATE_WORLD_MAT    = 0x01bbc5fc; // Node::UpdateWorldMatrix(node)
static constexpr uint64_t OFF_MODEL_UPDATE_NODE_HIER   = 0x01bbc8b4; // Model::UpdateNodeHierarchy(model, rootNode)
static constexpr uint64_t OFF_CAR_ENTITY_POST_UPDATE   = 0x00b2e670; // CarEntity::PostUpdate(racer) (visual+audio only)
static constexpr uint64_t OFF_BIKE_ENTITY_POST_UPDATE  = 0x00b2d00c; // BikeEntity::PostUpdate(racer)
static constexpr uint64_t OFF_CAR_ENTITY_RENDER        = 0x00b2e73c; // CarEntity::Render(racer) (vt+0x100)
static constexpr uint64_t OFF_BIKE_ENTITY_RENDER       = 0x00b2d0d8; // BikeEntity::Render(racer) (vt+0x100)
static constexpr uint64_t OFF_CAR_E0_THUNK             = 0x00b2f5f0; // CarEntity UpdE0 thunk (sub x0,#0x188; b 0xb2ec10)
static constexpr uint64_t OFF_BIKE_E0_THUNK            = 0x00b2df8c; // BikeEntity UpdE0 thunk (sub x0,#0x188; b 0xb2d5ac)
static constexpr uint64_t OFF_GM_LOOP_AI_HEAD          = 0x00a42ed4; // ldr x23, [x25] (per-RacerInfo loop head)
static constexpr uint64_t OFF_GM_LOOP_AI_TAIL          = 0x00a4307c; // ldr x8, [x19] (7-vcall tail inside GameModeBase::Update)
static constexpr uint64_t OFF_GM_LOOP_AI_NEXT          = 0x00a43118; // add x25, x25, #8 (next RacerInfo*)
static constexpr uint64_t OFF_TRACKPOS_WW_CALL         = 0x014a4254; // bl 0x14a4308 (UpdateWrongWayTimer in TrackPosMgr::Update)
static constexpr uint64_t OFF_TRACKPOS_SORT_CALL       = 0x014a4288; // bl 0x14b9bdc (std::sort 10k entries in TrackPosMgr::Update)
static constexpr uint64_t OFF_INGAME_HUD_UPDATE        = 0x00a2e8a0; // InGameHUD::Update(self, dt)
static constexpr uint64_t OFF_GSLOADING_UPDATE         = 0x00d167c0; // GS_Loading::Update(self) (18-state machine profiler)
static constexpr uint64_t OFF_GSLOADING_DECAL_CALL     = 0x00d18ec8; // bl 0x5944d0 inside GS_Loading::Render
static constexpr uint64_t OFF_A8PP_TAP_STATE           = 0x04160088; // A8++ post-finish tap-to-skip state (.bss)
static constexpr uint64_t OFF_TRAFFIC_POOL_INIT_IMM    = 0x014a4d7c; // orr w1, wzr, #16 (capacity)
static constexpr uint64_t OFF_TRAFFIC_GEN_CALL         = 0x00afd290; // bl 0x14a52b4 (TrafficManager::GenerateAllNodes)
static constexpr uint64_t OFF_TRAFFIC_UPDATE           = 0x014a5798; // TrafficManager::Update(self)
static constexpr uint64_t OFF_TRAFFIC_CAR_SET_PHYS     = 0x0061c56c; // TrafficCar::SetPhysicsEnabled(car, bool enable)
static constexpr uintptr_t OFF_TRAFFIC_CAR_VT          = a8car::TrafficCarVT; // 0x02794048, Render +0x100
static constexpr uint64_t OFF_TRAFFIC_CAR_RENDER       = 0x0061b478; // TrafficCar::Render(car)
static constexpr uint64_t OFF_TRAFFIC_TOO_CLOSE_CALL   = 0x0061f8b4; // bl 0x61fa24 inside TrafficPath::Update
static constexpr uint64_t OFF_TRAFFIC_NODE_VIS         = 0x0061d25c; // TrafficNode::IsVisibleOrNear(payload)
static constexpr uint64_t OFF_OBSTACLE_RENDER_VSLOT    = 0x0278c4d8; // Obstacle vtable slot -> 0x005d4504
static constexpr uint64_t OFF_OBSTACLE_RENDER_FN       = 0x005d4504; // Obstacle::Render(obs)
static constexpr uint64_t OFF_OBSTACLE_DRAW_BASE       = 0x005cff8c; // BaseEntity::Render tail-called by Obstacle::Render
static constexpr uint64_t OFF_TIME_NOW_US_FN           = 0x01ba2ca4; // jet::GetRealTimeUs()
static constexpr uint64_t OFF_GLOBAL_GAME_CLOCK_GOT    = 0x028c38b0; // GOT -> GameClock* (+0x88 = time_us)
static constexpr uint64_t OFF_TRAFFIC_UPDATE_NODE      = 0x0061fbe8; // TrafficPath::UpdateNode(path, node_payload)
static constexpr uint64_t OFF_NITRO_FX_RENDER          = 0x0042ffe8; // NitroEffects::Render(self, level, isPlayer)
static constexpr uint64_t OFF_EXHAUST_FX_RENDER        = 0x0042f16c; // ExhaustFireEffects::Render(self)
static constexpr uint64_t OFF_CAR_LIGHTS_RENDER        = 0x00434024; // CarLightsDelegate::Render(self)
static constexpr uint64_t OFF_RACER_STATS_UPDATE       = 0x014d457c; // RacerStats::Update(stats, dt) (stats+0x58 = racer*)
static constexpr uint64_t OFF_RACE_GET_ELIM_INT_MS     = 0x00625294; // Race::GetEliminationIntervalMs
static constexpr uint64_t OFF_ELIM_ELIMINATE_RACER     = 0x00a49c44; // GameModeEliminationSP::EliminateRacer(gm, info, isElim, flag3)

// Engine singleton globals
static constexpr uint64_t OFF_GLOBAL_RENDERER_PP       = 0x028c1cd0; // Renderer** (rend->vt[+0x88]() = active Camera*)
static constexpr uint64_t OFF_GLOBAL_GAMELEVEL         = 0x028e32a8; // GameLevel* (+0x630 = roadReflection)
static constexpr uint64_t OFF_GLOBAL_GFX_SETTINGS      = 0x028e32c0; // GraphicsSettings*
static constexpr uint64_t OFF_GLOBAL_GARAGE_SCENE      = 0x028e7140; // GarageScene* (non-null in menu/garage, null in-race)
static constexpr uint64_t OFF_RACESETUP_SP_VT          = 0x027de578; // RaceSetupSP primary vtable (+0x50 = 0x00aff544 Release/Shutdown)
static constexpr uint64_t VT_ENTITY_GET_POS            = 0x0a0;
static constexpr uint64_t VT_RACER_IS_WRECKED          = 0x4d8;

struct Vec3f { float x, y, z; };
struct Quat4f { float x, y, z, w; };

enum class SimTier : uint8_t {
    Parked = 0,
    Physical,
    VisibleRail,
    HiddenRail,
    Finished
};

struct AiSlot {
    void*    ctrl;
    void*    racer;
    void*    vis_cached;
    float    dist2;
    uint32_t pending_ms;
    uint32_t stats_pending_ms;
    uint32_t last_switch_ms;
    uint32_t out_frustum_ms, phys_enter_ms, lane_ms, inf_cure_ms;
    float lane_pref, lane_cur, sep_bias, ground_dz;
    Vec3f last_rail_pos;
    bool rail_pos_valid, non_rail, wheels_inited, refresh_transform, rendered, ground_inited, rail_detached;
    uint32_t visual_epoch, paint_epoch; // GT invalidation, sampled between joined worker passes
    bool instanced_last; // transition back to the live node hierarchy
    float inst_dist2;     // camera distance, separate from simulation/LOD distance
    uint32_t native_pose_tick;
    void* native_pose_model;
    uint16_t ordinal;      // 1..N
    uint16_t wave;
    SimTier  tier;
    uint8_t  want_rail;
    uint8_t  in_frustum;
    uint8_t  selected_for_render;
    bool     visible_this_pass; // only affects queue/MT-2, never simulation or map tween
    uint8_t  ever_visible;
    uint8_t  allow_shadow;
    uint8_t  allow_refl;
    uint8_t  allow_fx;
    uint8_t  allow_lights;
    uint8_t  target_lod;   // 1 = high, 2 = med, 5 = lowest baked
    uint8_t  eliminated;   // 1 once eliminated/retired in Elimination mode
    uint8_t  rail_stepped; // 1 on ticks where throttled visible-rail car stepped
    Vec3f    tween_prev_pos;
    Vec3f    tween_curr_pos;
    Quat4f   tween_prev_rot;
    Quat4f   tween_curr_rot;
    Vec3f    tween_scale;
    uint32_t tween_step_ms;
    uint32_t tween_dur_ms;
    uint32_t tween_applied_tick;
    uint8_t  tween_valid;  // 0 = none, 1 = 1 sample, 2 = interpolating prev->curr
    // 60Hz 3D step interpolation for ALL throttled rail cars (minimap + overhead HUD markers + bikes!)
    Vec3f    map_prev_pos;
    Vec3f    map_curr_pos;
    uint32_t map_step_ms;
    uint32_t map_dur_ms;
    uint8_t  map_tween_valid; // 0 = 60Hz native, 1 = 1 sample, 2 = interpolating prev->curr
    uint8_t  light_inited; // 1 once UpdateLightAndMaterials ran at least once
    // Smooth rail spline, 3D magnetic/road-normal orientation & ballistic anti-levitation state
    float    smooth_z;
    float    smooth_vz;
    Vec3f    smooth_off;
    Vec3f    smooth_up;
    Quat4f   smooth_rot;
    uint32_t smooth_ms;
    uint8_t  smooth_valid;
    uint8_t  rail_airborne;
    uint8_t  on_magnetic;
    uint8_t  fade_nocoll;  // 1 once tracking distance fade in no-collision state (rail / invincible)
    float    fade_alpha;   // 1.0 = opaque fast path; (0.0, 1.0) = proximity-fading no-collision vehicle
    uint8_t  is_bike;      // 1 = BikeEntity (0x27e05f8), 0 = CarEntity
    uint8_t  proxy_ready;  // 1 once proxy_def/paint/gi/add cached for this car
    uint8_t  proxy_last;   // hysteresis: 1 if routed to proxy super-batch on previous frame
    uint32_t proxy_vis_ep; // visual_epoch when proxy cache was built
    uint32_t proxy_paint_ep; // paint_epoch when proxy cache was built
    void*    proxy_def;    // model->def pointer (key into ProxyModelTable)
    uint8_t  proxy_paint[4]; // RGB paintColor (UNORM8) + flags
    uint8_t  proxy_gi[4];    // RGB giAreaColor (UNORM8) + ambientIntensity (UNORM8)
    uint8_t  proxy_add[4];   // RGB paintAddColor (UNORM8) + falloff/spec hint (UNORM8)
};

static constexpr int MAX_TRACKED_AI      = 16384;
static constexpr int HASH_CAP            = 32768; // power of 2 (2x load factor for 16384 racers)
static constexpr int LIVE_ENT_CAP        = 65536; // power of 2 (handles 16384 cars + dense track entities like Venice)
static int g_native_grid_spots = 8;
static void* g_player_racer = nullptr;
static void* g_focused_racer = nullptr;
static bool g_in_restart = false;
static bool g_restart_block_non_grid_phys = false;
static int32_t g_cur_race_mode = -1;
static int32_t g_tkd_victim_limit = 6;
static bool    g_tkd_zero_victims = false;
static thread_local bool g_in_tkd_create_victims = false;
static int     g_tkd_victims_spawned = 0;
static uint32_t g_dir_norm_tick, g_dir_norm_dt, g_dir_elim_tick, g_dir_elim_dt;
static uint32_t g_dir_inf_tick, g_dir_inf_dt, g_dir_tkd_tick, g_dir_tkd_dt;
struct LodCache { void* base; uint32_t max, lowest; };
static LodCache g_lods[HASH_CAP];
static constexpr int MAX_VIS_HARD        = 720;
static constexpr float FAR_HORIZON_M     = 3500.0f;

static uintptr_t        g_base             = 0;
static RaceTweaksConfig g_race_cfg{};
static EngineConfig     g_frame_ecfg{};
static bool             g_active_quickrace = false;
static bool             g_race_started     = false;
static bool             g_traffic_started  = false;
static bool             g_traffic_hooked   = false;
static uint64_t         g_traffic_report_ms, g_traffic_update_us;
static unsigned         g_traffic_updates;
static bool             g_player_finished  = false;
static uint32_t         g_race_elapsed_ms  = 0;
static uint32_t         g_sim_tick         = 0;
static uint32_t         g_last_overtake_tick = 0;
static uint32_t         g_last_gm310_tick    = 0;
static uint32_t         g_last_gm328_tick    = 0;
static uint32_t         g_tele_sim_ticks     = 0;
static uint32_t         g_player_prev_rank   = 0;
static int g_in_queue, g_rendered;
static bool g_queue_active;
static uint32_t         g_hud_text_stamp   = 0;
static int              g_spawned_ai_total = 0;
static int              g_ai_count         = 0;
static AiSlot           g_ai[MAX_TRACKED_AI];
// Index caches never own a racer. Reject re-use across registration/removal,
// restart and release, including reuse of the same heap addresses.
static uint32_t g_roster_epoch = 1;
static inline void invalidate_visual(AiSlot& a) { ++a.visual_epoch; }

// O(1) open-addressing hash tables
static void*   g_ctrl_keys[HASH_CAP];
static int32_t g_ctrl_vals[HASH_CAP];
static void*   g_racer_keys[HASH_CAP];
static int32_t g_racer_vals[HASH_CAP];
static void*   g_veh_keys[HASH_CAP];
static int32_t g_veh_vals[HASH_CAP];

// Crash #2 guard: per-frame live entity hash set built from GameLevel+0x140..+0x148
static void*    g_render_level = nullptr;
static bool     g_frame_queued, g_reduce_road, g_reduce_para, g_reduce_shadow;
static bool     g_was_paused = false;
static uint32_t g_upd_since_render = 0;
static uint64_t g_upd_frame_us = 0;
static uint32_t g_upd_ticks = 0;
static uint32_t g_upd_skipped = 0;
static uint64_t g_last_native_overload_ms = 0;
static void*    g_live_ent_keys[LIVE_ENT_CAP];
static uint32_t g_live_ent_stamps[LIVE_ENT_CAP];
static uint32_t g_live_ent_stamp = 0;
static size_t   g_last_ent_count = 0;
static int      g_last_traf_live = 0;
static int      g_last_traf_phys = 0;
static int      g_last_traf_cap  = 0;
static uint8_t  g_last_gl_flags[4] = {};
static uint32_t g_reparked, g_max_sim_dt, g_infections, g_rail_overloads, g_native_overloads;
static uint32_t g_elim_phys_blocked, g_elim_ghost_cleaned;
static uint32_t g_inf_swap_tick = 0, g_inf_swaps_this_tick = 0;
static uint32_t g_inf_vis_swaps = 0, g_inf_vis_defers = 0;

// Bug #3: visual-only invulnerability blink cap (<= 3s), physics untouched
struct BlinkEntry {
    void*    racer;
    uint64_t start_ms;
    uint64_t last_ms;
};
static BlinkEntry g_blink_tab[HASH_CAP];

// Bug #2: post-finish InGameHUD state 3 -> 4 recovery (guarantees Next button shows)
static uint64_t g_hud_state3_ms  = 0;
static int32_t  g_hud_last_state = -1;
static bool     g_hud_auto_shown = false;
static uint32_t g_ai_name_refill_wave = 0;

static thread_local uint32_t g_rail_override;
static thread_local void* g_rail_owner;

// Adaptive frame timing & 3s telemetry
static uint64_t g_last_frame_ms    = 0;
static float    g_ema_frame_ms     = 16.6f;
static float    g_adaptive_max_vis = 720.0f;
static int g_last_fc_out;
static bool g_last_fc_direct;
// Publish settings only on the game thread. JNI already stores the pending
// configuration under g_cfg_mu. Writing this copy from JNI races MT-2.
static bool g_large_snapshot;
static inline void refresh_large_flag() {
    int threshold = g_frame_ecfg.large_race_threshold;
    bool large = g_spawned_ai_total > threshold ||
                 (g_active_quickrace && g_race_cfg.racers > threshold);
    __atomic_store_n(&g_large_snapshot, large, __ATOMIC_RELAXED);
}
static inline void refresh_game_settings() {
    g_frame_ecfg = ecfg_snapshot();
    refresh_large_flag();
    const auto& ec = g_frame_ecfg;
    if (!ec.adaptive_vis_enabled || g_adaptive_max_vis > ec.max_vis_cars)
        g_adaptive_max_vis = (float)ec.max_vis_cars;
    else if (g_adaptive_max_vis < ec.min_vis_cars)
        g_adaptive_max_vis = (float)ec.min_vis_cars;
}

static thread_local bool g_cur_allow_fx     = true;
static thread_local bool g_cur_allow_lights = true;
static uint64_t g_tele_last_ms     = 0;
static uint32_t g_tele_frames      = 0;
static int      g_last_vis_cnt     = 0;
static int      g_last_far_cnt     = 0;
static int      g_last_lod1_cnt    = 0;
static int      g_last_lod2_cnt    = 0;
static int      g_last_lodlow_cnt  = 0;
static int      g_last_fade_cnt    = 0;
static int      g_last_bike_culled = 0;
static int      g_last_traf_fade_cnt = 0;
static uint32_t g_fade_sub_cnt     = 0;
static uint32_t g_fade_draw_cnt    = 0;
static void*    g_fade_ref_racer      = nullptr;
static Vec3f    g_fade_ref_pos        = {0.f, 0.f, 0.f};
static Vec3f    g_fade_ref_prev_pos   = {0.f, 0.f, 0.f};
static bool     g_fade_ref_prev_valid = false;
static Vec3f    g_fade_ref_dir        = {0.f, 1.f, 0.f};
static bool     g_fade_ref_has_dir    = false;
static float    g_fade_ref_spd_mps    = 0.0f;
static float    g_fade_speed_scale    = 1.0f;
static float    g_fade_lead_m         = 0.0f;
static float    g_fade_cam_back_m     = 0.0f;
static bool     g_fade_ref_valid      = false;
static bool     g_in_gamelevel_render = false;
static uint64_t g_fade_last_ms        = 0;
static float    g_fade_dt_sec         = 0.0167f;
static int      g_last_sec_cand[4] = {};
static int      g_last_sec_sel[4]  = {};

// ============================================================================
// Rail Car Smooth Proximity Fade State (Game Thread -> Render Thread)
//  - Main thread tags fading Model*s (stamped O(1) clear per frame), routes
//    their RenderItem*s to the back-to-front Transparent Queue (+0x3400), and
//    publishes (RenderItem*, alpha) into a wait-free 1024x8 set-associative table.
//  - Render thread pops alpha in DrawRenderItem and renders a clean 2-pass
//    depth-prepass + GL_CONSTANT_ALPHA blend via the engine's own GLContext cache.
// ============================================================================
struct ModelFadeEntry {
    void*    model;
    uint32_t stamp;
    float    alpha;
};
static constexpr uint32_t FADE_MODEL_CAP  = 65536u; // 16K cars + riders + 2K traffic
static ModelFadeEntry     g_fade_model_tab[FADE_MODEL_CAP];
static uint32_t           g_fade_model_stamp  = 1u;
static int                g_fade_model_active = 0;

static constexpr uint32_t FADE_ITEM_BUCKETS = 16384u; // 131072 slots, one cache line per bucket
static constexpr uint32_t FADE_ITEM_WAYS    = 8u;
static constexpr uint64_t FADE_PTR_MASK     = 0x0000FFFFFFFFFFFFULL;
static uint64_t           g_fade_item_tab[FADE_ITEM_BUCKETS * FADE_ITEM_WAYS];
static int32_t            g_fade_item_live  = 0;

static thread_local int32_t g_cur_render_pass   = -1;
static thread_local float   g_submit_fade_alpha = 1.0f;
static thread_local float   g_draw_fade_alpha   = 1.0f;

struct EntityFadeState {
    void*    entity;
    float    alpha;
    uint32_t stamp;
    uint8_t  nocoll_locked;
};
static constexpr uint32_t TRAF_FADE_CAP  = 8192u;
static_assert(TRAF_FADE_CAP>=2*a8car::MaxTraffic && !(TRAF_FADE_CAP&(TRAF_FADE_CAP-1)));
static constexpr uint32_t SMALL_FADE_CAP = 128u; // Non-large race AI cap <= 64
static EntityFadeState g_traf_fade_tab[TRAF_FADE_CAP];
static EntityFadeState g_small_fade_tab[SMALL_FADE_CAP];

// Anisotropic forward-corridor capsule distance squared:
// - Lateral (adjacent lanes) & behind-camera distances use EXACT user sliders (never feels empty!).
// - Along the player's driving path, stretches ahead by g_fade_lead_m (additive speed look-ahead,
//   so even 0m/10m settings clear your lane in time at 500..2500+ km/h!) and covers the chase
//   camera blind spot (g_fade_cam_back_m behind the car) so passing cars never flash on the lens.
// - Ahead of the look-ahead tip, compresses longitudinal distance by 1/g_fade_speed_scale so the
//   fade-out transition keeps a smooth multi-frame duration at high speed.
static inline float compute_nocoll_eff_d2(float dx, float dy, float dz, float d2) {
    if (!g_fade_ref_has_dir || (g_fade_lead_m <= 0.01f && g_fade_cam_back_m <= 0.01f && g_fade_speed_scale <= 1.001f)) {
        return d2;
    }
    float along = dx * g_fade_ref_dir.x + dy * g_fade_ref_dir.y + dz * g_fade_ref_dir.z;
    float perp2 = d2 - along * along;
    if (perp2 < 0.0f) perp2 = 0.0f;
    float along_eff;
    if (along > g_fade_lead_m) {
        along_eff = (along - g_fade_lead_m) / g_fade_speed_scale;
    } else if (along < -g_fade_cam_back_m) {
        along_eff = -(along + g_fade_cam_back_m);
    } else {
        along_eff = 0.0f;
    }
    return perp2 + along_eff * along_eff;
}

static inline float compute_nocoll_fade_target(float dx, float dy, float dz, float d2, const EngineConfig& ec) {
    if (!ec.rail_fade_enabled) return 1.0f;
    const float min_m  = (float)ec.rail_min_vis_m;
    const float fade_m = (float)ec.rail_fade_dist_m;
    if (min_m <= 0.0f && fade_m <= 0.0f) return 1.0f;
    const float eff_d2 = compute_nocoll_eff_d2(dx, dy, dz, d2);
    if (fade_m <= min_m) {
        return (min_m > 0.0f && eff_d2 <= min_m * min_m) ? 0.0f : 1.0f;
    }
    if (eff_d2 <= min_m * min_m) return 0.0f;
    if (eff_d2 >= fade_m * fade_m) return 1.0f;
    float d = sqrtf(eff_d2);
    float t = (d - min_m) / (fade_m - min_m);
    float alpha = t * t * (3.0f - 2.0f * t);
    return (alpha < 0.015f) ? 0.0f : alpha;
}

// Tracks distance fade with zero lag while in no-collision state, and smooths
// discrete solid <-> no-collision state transitions (fast enough in dense packs
// at high speed so newly-ghosted cars never linger across the windshield).
static inline float step_nocoll_fade(float prev_alpha, uint8_t& nocoll_locked,
                                     bool cur_nocoll, float target, float dt_sec,
                                     bool allow_down_ramp) {
    if (!cur_nocoll) {
        nocoll_locked = 0;
        if (prev_alpha < 0.995f) {
            float next = prev_alpha + dt_sec * 4.0f;
            return (next >= 0.995f) ? 1.0f : next;
        }
        return 1.0f;
    }
    if (!nocoll_locked && allow_down_ramp && prev_alpha > target + 0.015f) {
        if (target < 0.06f && g_fade_speed_scale >= 1.25f) {
            nocoll_locked = 1;
            return target;
        }
        float rate = 6.0f * g_fade_speed_scale;
        if (target < 0.35f) rate = fmaxf(rate * 2.5f, 18.0f);
        float next = prev_alpha - dt_sec * rate;
        if (next <= target + 0.01f) {
            nocoll_locked = 1;
            return target;
        }
        return next;
    }
    nocoll_locked = 1;
    return target;
}

static inline uint32_t fade_ptr_hash(const void* p) {
    uintptr_t x = (uintptr_t)p;
    x ^= (x >> 16);
    x *= 0x45d9f3bu;
    x ^= (x >> 16);
    return (uint32_t)x;
}

static inline void model_fade_set(void* model, float alpha) {
    if (!model || alpha >= 0.995f) return;
    uint32_t h = fade_ptr_hash(model) & (FADE_MODEL_CAP - 1u);
    for (uint32_t i = 0; i < 32u; ++i) {
        auto& e = g_fade_model_tab[(h + i) & (FADE_MODEL_CAP - 1u)];
        if (e.stamp != g_fade_model_stamp || e.model == model) {
            if (e.stamp != g_fade_model_stamp) ++g_fade_model_active;
            e.model = model;
            e.stamp = g_fade_model_stamp;
            e.alpha = alpha;
            return;
        }
    }
}

static inline float model_fade_get(void* model) {
    if (!model || g_fade_model_active <= 0) return 1.0f;
    uint32_t h = fade_ptr_hash(model) & (FADE_MODEL_CAP - 1u);
    for (uint32_t i = 0; i < 32u; ++i) {
        const auto& e = g_fade_model_tab[(h + i) & (FADE_MODEL_CAP - 1u)];
        if (e.stamp != g_fade_model_stamp) return 1.0f;
        if (e.model == model) return e.alpha;
    }
    return 1.0f;
}

static inline void fade_item_put(void* item, float alpha) {
    if (!item || alpha >= 0.995f) return;
    if (alpha < 0.001f) alpha = 0.001f;
    uint64_t key = (uint64_t)(uintptr_t)item & FADE_PTR_MASK;
    if (!key) return;
    uint32_t a16 = (uint32_t)(alpha * 65534.0f + 0.5f);
    if (a16 < 1u) a16 = 1u;
    if (a16 > 65534u) a16 = 65534u;
    uint64_t packed = ((uint64_t)a16 << 48) | key;

    uint32_t b = fade_ptr_hash(item) & (FADE_ITEM_BUCKETS - 1u);
    uint64_t* base_slot = &g_fade_item_tab[b * FADE_ITEM_WAYS];
    int free_w = -1;
    for (uint32_t w = 0; w < FADE_ITEM_WAYS; ++w) {
        uint64_t cur = __atomic_load_n(&base_slot[w], __ATOMIC_RELAXED);
        if (cur == 0ULL) {
            if (free_w < 0) free_w = (int)w;
        } else if ((cur & FADE_PTR_MASK) == key) {
            __atomic_store_n(&base_slot[w], packed, __ATOMIC_RELEASE);
            return;
        }
    }
    if (free_w >= 0) {
        __atomic_store_n(&base_slot[free_w], packed, __ATOMIC_RELEASE);
        __atomic_fetch_add(&g_fade_item_live, 1, __ATOMIC_RELEASE);
    } else {
        __atomic_store_n(&base_slot[g_sim_tick & (FADE_ITEM_WAYS - 1u)], packed, __ATOMIC_RELEASE);
    }
}

static inline float fade_item_take(void* item) {
    if (!item) return 1.0f;
    uint64_t key = (uint64_t)(uintptr_t)item & FADE_PTR_MASK;
    if (!key) return 1.0f;
    uint32_t b = fade_ptr_hash(item) & (FADE_ITEM_BUCKETS - 1u);
    uint64_t* base_slot = &g_fade_item_tab[b * FADE_ITEM_WAYS];
    for (uint32_t w = 0; w < FADE_ITEM_WAYS; ++w) {
        uint64_t cur = __atomic_load_n(&base_slot[w], __ATOMIC_ACQUIRE);
        if (cur != 0ULL && (cur & FADE_PTR_MASK) == key) {
            __atomic_store_n(&base_slot[w], 0ULL, __ATOMIC_RELAXED);
            int32_t prev = __atomic_fetch_sub(&g_fade_item_live, 1, __ATOMIC_RELAXED);
            if (prev <= 1) __atomic_store_n(&g_fade_item_live, 0, __ATOMIC_RELAXED);
            uint32_t a16 = (uint32_t)(cur >> 48);
            return (float)a16 * (1.0f / 65535.0f);
        }
    }
    return 1.0f;
}


static inline uint64_t mono_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static inline uint64_t mono_us() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000ULL);
}

static uint64_t g_prof_gm_us     = 0;
static uint64_t g_prof_gmr_us    = 0;
static uint64_t g_prof_sched_us  = 0;
static uint64_t g_prof_ai_us     = 0;
static uint64_t g_prof_tpos_us   = 0;
static uint64_t g_prof_bullet_us = 0;
static uint64_t g_prof_frust_us  = 0;
static uint64_t g_prof_qtot_us   = 0;
static uint64_t g_prof_rend_us   = 0;
static uint64_t g_prof_tween_us  = 0;
static uint64_t g_prof_light_us  = 0;
static uint64_t g_prof_rpass_us  = 0;
static uint64_t g_prof_rflush_us = 0;
static uint64_t g_prof_rpcull_us = 0;
static uint64_t g_prof_sort_us   = 0;
static int      g_last_rp_objs   = 0;
static int      g_last_rp_kept   = 0;
static uint64_t g_prof_glrend_us = 0;
static void*    g_minimap_last_gmr = nullptr;
static uint32_t g_gmr_cnt_tick     = 0;

struct MinimapDot {
    uint32_t type;   // +0x00: 0=Player, 1=AI, 2=Wrecked, 3=Infected, 5=Victim
    float    x;      // +0x04
    float    y;      // +0x08
    float    scaleX; // +0x0C
    float    scaleY; // +0x10
    float    angle;  // +0x14
    uint8_t  flag18; // +0x18
    uint8_t  pad[3];
    uint32_t rank;   // +0x1C
    uint32_t color;  // +0x20
};
static_assert(sizeof(MinimapDot) == 0x24, "MinimapDot must be 36 bytes");

struct TrackBoundsCache {
    bool  valid           = false;
    bool  logged          = false;
    bool  has_all_rp      = false;
    bool  has_route       = false;
    int   width = 0, height = 0;
    bool  has_hm_world    = false;
    bool  hud_map_cleaned = false;
    float minX = 0.f, maxX = 0.f, minY = 0.f, maxY = 0.f, minZ = 0.f, maxZ = 0.f;
    float hmMinX = 0.f, hmMaxX = 0.f, hmMinY = 0.f, hmMaxY = 0.f;
};
static TrackBoundsCache g_track_bounds;
struct MinimapVpCache {
    void*   cam      = nullptr;
    int32_t left     = 0;
    int32_t top      = 0;
    int32_t right    = 0;
    int32_t bottom   = 0;
    int32_t screenW  = 0;
    int32_t screenH  = 0;
    int32_t last_pct = -1;
    bool    valid    = false;
};
static MinimapVpCache g_minimap_vp;
static float g_minimap_zoom         = 1.0f;
static bool  g_minimap_was_overview = false;
static uint64_t g_prof_upd_us    = 0;
static uint64_t g_prof_visupd_us = 0;
static uint64_t g_prof_u_vis_us  = 0;
static uint64_t g_prof_u_f8_us   = 0;
static uint64_t g_prof_u_e0_us   = 0;
static uint64_t g_prof_u_fx_us   = 0;
static uint64_t g_prof_u_post_us = 0;
static bool     g_submesh_audit_done = false;
static bool     g_post_audit_done    = false;

static inline uint32_t ptr_hash(const void* p) {
    uintptr_t x = (uintptr_t)p;
    x ^= (x >> 16);
    x *= 0x45d9f3bu;
    x ^= (x >> 16);
    return (uint32_t)(x & (HASH_CAP - 1));
}

static int count_proc_vmas() {
    FILE* f = fopen("/proc/self/maps", "r");
    if (!f) return -1;
    int cnt = 0;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        for (size_t i = 0; i < n; ++i) if (buf[i] == '\n') ++cnt;
    }
    fclose(f);
    return cnt;
}

static int read_rss_mb() {
    FILE* f = fopen("/proc/self/statm", "r");
    if (!f) return -1;
    unsigned long size_pg = 0, rss_pg = 0;
    int ok = fscanf(f, "%lu %lu", &size_pg, &rss_pg);
    fclose(f);
    if (ok != 2) return -1;
    long ps = sysconf(_SC_PAGESIZE);
    if (ps <= 0) ps = 4096;
    return (int)((rss_pg * (unsigned long)ps) >> 20);
}

static int count_loaded_textures() {
    uintptr_t tl = __atomic_load_n((uintptr_t*)(g_base + OFF_TEXLOADER_SINGLETON), __ATOMIC_ACQUIRE);
    if (!tl) return -1;
    uintptr_t b = *(uintptr_t*)(tl + 0x78), e = *(uintptr_t*)(tl + 0x80);
    if (!b || e < b || ((e - b) & 15u) != 0 || (e - b) > 16ULL * 1000000ULL) return -1;
    return (int)((e - b) >> 4);
}

static int count_loaded_models() {
    uintptr_t mm = __atomic_load_n((uintptr_t*)(g_base + OFF_MODELMGR_SINGLETON), __ATOMIC_ACQUIRE);
    if (!mm) return -1;
    uintptr_t b = *(uintptr_t*)(mm + 0x40), e = *(uintptr_t*)(mm + 0x48);
    if (!b || e < b || ((e - b) & 15u) != 0 || (e - b) > 16ULL * 1000000ULL) return -1;
    return (int)((e - b) >> 4);
}

static int read_prime_mhz() {
    FILE* f = fopen("/sys/devices/system/cpu/cpufreq/policy6/scaling_cur_freq", "r");
    if (!f) return -1;
    long khz = -1;
    (void)fscanf(f, "%ld", &khz);
    fclose(f);
    return (khz > 0) ? (int)(khz / 1000L) : -1;
}

static void purge_cross_race_memory(const char* tag) {
    int rss_before = read_rss_mb();
    int tex_before = count_loaded_textures();
    int mdl_before = count_loaded_models();
    void* tl = ((void*(*)())(g_base + OFF_TEXLOADER_GET))();
    if (tl) {
        ((void(*)(void*))(g_base + OFF_TEXLOADER_UNLOAD))(tl);
    }
    // Android Scudo M_PURGE (-101): immediately return freed race pages to OS via MADV_DONTNEED
    (void)mallopt(-101, 0);
    int rss_after = read_rss_mb();
    int tex_after = count_loaded_textures();
    int mdl_after = count_loaded_models();
    ENG_DIAG("MemPurge(%s) rss=%d->%dMB tex=%d->%d mdl=%d->%d",
             tag, rss_before, rss_after, tex_before, tex_after, mdl_before, mdl_after);
}

struct LaneStats {
    double sum;
    float min_w, max_w, max_lane;
    uint32_t samples, invalid, defaults, measured, pending, misses;
};
static LaneStats g_width;

// Track importer 149ebb8: RailPoint.HasRoadWidth==false supplies 200.0f.
// Never convert that sentinel into a 200m road. Cache static geometry by
// segment and quarter. Request creation and release stay on GameModeUpdate.
extern "C" __attribute__((naked,used)) void a8eng_cast_width(
        uintptr_t, void*, void*, const void*, const void*, void*) {
    asm volatile(
        "mov x16, x0\n"
        "mov x8, x1\n"
        "mov x0, x2\n"
        "mov x1, x3\n"
        "mov x2, x4\n"
        "mov w3, #16\n"
        "mov w4, #1\n"
        "br x16\n"
    );
}
struct WidthSample {
    const void* segment;
    unsigned bin;
    Vec3f center, side;
    float left, right;
    bool done;
};
struct Probe {
    WidthSample* sample;
    a8hud::SharedPtr ray[2];
    unsigned issued;
};
static WidthSample widths[8192];
static WidthSample* requests[64];
static unsigned push_width, pop_width;
static Probe active_probes[8];
static bool width_logged[2];

static void release_probe(Probe& p) {
    for (auto& result : p.ray)
        if (result.pn) ((void(*)(void*))(g_base+0x433f2c))(&result);
    p = {};
}
static void reset_probes() {
    for (auto& p : active_probes) release_probe(p);
    memset(widths, 0, sizeof(widths));
    push_width = pop_width = 0;
    width_logged[0] = width_logged[1] = false;
}

// ============================================================================
// 3D Vector Helpers & Verified Bullet Collision Material Classification (0x5e3728)
//  RaycastResult+0x20 material layout:
//    bits 0..7 : base surface (0x00..0x19 = coll_ground_*, 0x1A..0x26 = coll_wall_*, 0x27 = chassis)
//    bit 8  (0x0100) = NOWHEELS   bit 9  (0x0200) = NORAIN   bit 10 (0x0400) = RAMP
//    bit 11 (0x0800) = MAGNET     bit 12 (0x1000) = FLARE    bit 13 (0x2000) = HIGHJUMP
// ============================================================================
static constexpr uint32_t MAT_FLAG_NOWHEELS = 0x0100u;
static constexpr uint32_t MAT_FLAG_RAMP     = 0x0400u;
static constexpr uint32_t MAT_FLAG_MAGNET   = 0x0800u;

static inline bool mat_is_ground_id(uint32_t mat) {
    return (mat & 0xFFu) <= 0x19u;
}
static inline bool mat_is_magnet(uint32_t mat) {
    return (mat & MAT_FLAG_MAGNET) != 0u && (mat & MAT_FLAG_NOWHEELS) == 0u;
}
static inline Vec3f vec3_add(const Vec3f& a, const Vec3f& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
static inline Vec3f vec3_sub(const Vec3f& a, const Vec3f& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
static inline Vec3f vec3_scale(const Vec3f& a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
static inline float vec3_dot(const Vec3f& a, const Vec3f& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static inline Vec3f vec3_cross(const Vec3f& a, const Vec3f& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline Vec3f vec3_norm(const Vec3f& v, const Vec3f& fallback) {
    float l2 = v.x * v.x + v.y * v.y + v.z * v.z;
    if (!isfinite(l2) || l2 < 1e-8f) return fallback;
    float inv = 1.0f / sqrtf(l2);
    return {v.x * inv, v.y * inv, v.z * inv};
}
static inline Vec3f project_onto_plane_3d(const Vec3f& q, const Vec3f& hit_pos,
                                          const Vec3f& normal, float bias) {
    float dn = (hit_pos.x - q.x) * normal.x
             + (hit_pos.y - q.y) * normal.y
             + (hit_pos.z - q.z) * normal.z;
    if (!isfinite(dn)) dn = 0.0f;
    if (dn >  5.5f) dn =  5.5f;
    if (dn < -5.5f) dn = -5.5f;
    float s = dn + bias;
    return {q.x + normal.x * s, q.y + normal.y * s, q.z + normal.z * s};
}
static inline Vec3f blend_unit_vec3(const Vec3f& cur, const Vec3f& target,
                                    float alpha, const Vec3f& axis_hint) {
    float d = vec3_dot(cur, target);
    if (d < -0.92f) {
        Vec3f perp = vec3_norm(vec3_cross(axis_hint, cur), {1.0f, 0.0f, 0.0f});
        float ang = 3.14159265f * fminf(fmaxf(alpha, 0.0f), 1.0f);
        float c = cosf(ang), s = sinf(ang);
        return vec3_norm({cur.x * c + perp.x * s, cur.y * c + perp.y * s, cur.z * c + perp.z * s}, target);
    }
    return vec3_norm({
        cur.x + (target.x - cur.x) * alpha,
        cur.y + (target.y - cur.y) * alpha,
        cur.z + (target.z - cur.z) * alpha
    }, target);
}

// ============================================================================
// Level 1: Segment Centerline 3D Surface Frame Prober (Handles 0..360 deg Magnetic Roads!)
//  - Detects non-horizontal magnetic walls, inverted Mobius ceilings, and circular magnetic tubes
//    (Sector 8, Terra 9, etc.) via a 2-stage prober:
//      Stage A: fast 1-ray check along -hint_up (resolves ~90% of normal flat road segments in 1 ray)
//      Stage B: 8-direction 360-deg radial fan perpendicular to segment tangent (16m range) whenever
//               Stage A misses, hits a wall, hits MAGNET, hits steep surface, or seg[0x3d]==0.
//  - Static per (seg, bin[0..3]) cache -> O(1) zero-raycast lookup for all 2,047 cars forever.
// ============================================================================
static constexpr uint32_t SEG_SURF_CAP = 8192; // power of 2
struct SegSurfSample {
    const void* seg;
    uint32_t    bin;          // 0..3 along segment
    Vec3f       spline_pos;   // centerline anchor
    Vec3f       tangent;      // unit forward tangent T
    Vec3f       hint_up;      // continuity hint (previous bin/car smooth_up)
    Vec3f       hit_pos;      // exact 3D road surface point near centerline
    Vec3f       normal;       // exact 3D outward surface normal (any orientation!)
    uint32_t    material;     // Bullet surface material + flags
    float       hit_dist;     // distance from spline_pos to hit_pos
    bool        done;
    bool        valid;
    bool        is_magnetic;  // true if MAGNET flag or steep non-horizontal surface
    bool        is_tube;      // true if curved magnetic walls wrap around both sides (circular/U tube)
};
struct SegSurfProbe {
    SegSurfSample*   sample;
    uint8_t          stage;   // 0=idle, 1=Stage A (1 ray), 2=Stage B (8-ray 360 fan)
    a8hud::SharedPtr ray_a;
    a8hud::SharedPtr rays_b[8];
    Vec3f            dirs_b[8];
    Vec3f            stage_a_hit;
    Vec3f            stage_a_norm;
    uint32_t         stage_a_mat;
    float            stage_a_dist;
    bool             stage_a_ok;
    uint32_t         issued;
};
static SegSurfSample  g_seg_surf[SEG_SURF_CAP];
static SegSurfSample* g_seg_surf_req[256];
static uint32_t       g_seg_surf_push = 0, g_seg_surf_pop = 0;
static SegSurfProbe   g_seg_surf_probes[8];
static uint32_t       g_mag_segs_found = 0, g_mag_tubes_found = 0;
static uint32_t       g_mag_vert_found = 0, g_mag_inv_found = 0;

static void release_seg_surf_probe(SegSurfProbe& p) {
    if (p.ray_a.pn) ((void(*)(void*))(g_base + 0x433f2c))(&p.ray_a);
    for (auto& r : p.rays_b) {
        if (r.pn) ((void(*)(void*))(g_base + 0x433f2c))(&r);
    }
    p = {};
}

static void reset_seg_surf_probes() {
    for (auto& p : g_seg_surf_probes) release_seg_surf_probe(p);
    memset(g_seg_surf, 0, sizeof(g_seg_surf));
    g_seg_surf_push = g_seg_surf_pop = 0;
    g_mag_segs_found = g_mag_tubes_found = g_mag_vert_found = g_mag_inv_found = 0;
}

static SegSurfSample* seg_surf_lookup(const void* seg, uint32_t bin) {
    if (!seg) return nullptr;
    uint32_t h = (uint32_t)((uintptr_t)seg >> 3) * 2654435761u + bin * 3571u;
    for (uint32_t i = 0; i < 32; ++i) {
        auto& s = g_seg_surf[(h + i) & (SEG_SURF_CAP - 1)];
        if (s.seg == seg && s.bin == bin) return &s;
        if (!s.seg) return nullptr;
    }
    return nullptr;
}

static SegSurfSample* seg_surf_for(const void* seg, float t, const Vec3f& center,
                                   const Vec3f& tangent, const Vec3f& hint_up, bool allow_req) {
    if (!seg) return nullptr;
    uint32_t bin = t >= 1.f ? 3u : (t <= 0.f ? 0u : (uint32_t)(t * 4.f));
    if (bin > 3u) bin = 3u;
    uint32_t h = (uint32_t)((uintptr_t)seg >> 3) * 2654435761u + bin * 3571u;
    for (uint32_t i = 0; i < 32; ++i) {
        auto& s = g_seg_surf[(h + i) & (SEG_SURF_CAP - 1)];
        if (s.seg == seg && s.bin == bin) return &s;
        if (s.seg) continue;
        if (!allow_req || g_seg_surf_push - g_seg_surf_pop >= 256u) return nullptr;
        if (!isfinite(center.x) || !isfinite(center.y) || !isfinite(center.z)) return nullptr;
        Vec3f best_hint = vec3_norm(hint_up, {0.0f, 0.0f, 1.0f});
        if (bin > 0u) {
            if (auto* prev = seg_surf_lookup(seg, bin - 1u)) {
                if (prev->done && prev->valid) best_hint = prev->normal;
            }
        }
        Vec3f ut = vec3_norm(tangent, {1.0f, 0.0f, 0.0f});
        s = {seg, bin, center, ut, best_hint, center, best_hint, 0u, 0.0f, false, false, false, false};
        g_seg_surf_req[g_seg_surf_push++ & 255u] = &s;
        return &s;
    }
    return nullptr;
}

static void launch_seg_surf_fan(SegSurfProbe& p, void* world, uintptr_t fn_cast) {
    auto& s = *p.sample;
    Vec3f T = s.tangent;
    Vec3f seed = s.hint_up;
    float dt = vec3_dot(seed, T);
    if (fabsf(dt) > 0.92f) {
        seed = (fabsf(T.z) < 0.85f) ? Vec3f{0.0f, 0.0f, 1.0f} : Vec3f{1.0f, 0.0f, 0.0f};
        dt = vec3_dot(seed, T);
    }
    Vec3f U = vec3_norm({seed.x - T.x * dt, seed.y - T.y * dt, seed.z - T.z * dt}, {0.0f, 0.0f, 1.0f});
    Vec3f V = vec3_norm(vec3_cross(T, U), {1.0f, 0.0f, 0.0f});
    static constexpr float kCos8[8] = {1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f};
    static constexpr float kSin8[8] = {0.0f, 0.70710678f, 1.0f,  0.70710678f,  0.0f, -0.70710678f, -1.0f, -0.70710678f};
    for (int k = 0; k < 8; ++k) {
        Vec3f dir = vec3_norm({
            -kCos8[k] * U.x + kSin8[k] * V.x,
            -kCos8[k] * U.y + kSin8[k] * V.y,
            -kCos8[k] * U.z + kSin8[k] * V.z
        }, {0.0f, 0.0f, -1.0f});
        p.dirs_b[k] = dir;
        Vec3f from = vec3_sub(s.spline_pos, vec3_scale(dir, 0.5f));
        Vec3f to   = vec3_add(s.spline_pos, vec3_scale(dir, 16.0f));
        a8hud::SharedPtr empty{};
        a8eng_cast_width(fn_cast, &p.rays_b[k], world, &from, &to, &empty);
    }
    p.stage = 2;
    p.issued = g_sim_tick;
}

static void service_seg_surf_probes() {
    unsigned quota_a = 6;
    unsigned quota_b = 2;
    auto* mgr = *(char**)(g_base + 0x28e32b0);
    void* world = mgr ? *(void**)(mgr + 0x20) : nullptr;
    auto* vt = world ? *(uintptr_t**)world : nullptr;
    bool can_cast = (vt && vt[0xc0 / 8] == g_base + 0x190c5fc);

    for (auto& p : g_seg_surf_probes) {
        if (p.sample && p.stage == 1) {
            auto* r = (char*)p.ray_a.px;
            bool ready = true;
            if (r && __atomic_load_n((int*)(r + 0x28), __ATOMIC_ACQUIRE) < 1) ready = false;
            if (!ready && g_sim_tick - p.issued < 60u) continue;

            auto& s = *p.sample;
            bool seg_allow_rail = (*(const uint8_t*)((const char*)s.seg + 0x3d) != 0);
            bool resolved_fast = false;
            if (r && ready && *(void**)r) {
                float dist = *(float*)(r + 0x24);
                float nx = *(float*)(r + 0x14), ny = *(float*)(r + 0x18), nz = *(float*)(r + 0x1c);
                uint32_t mat = *(uint32_t*)(r + 0x20);
                Vec3f n = vec3_norm({nx, ny, nz}, s.hint_up);
                Vec3f ray_dir = vec3_scale(s.hint_up, -1.0f);
                if (dist >= 0.08f && dist <= 10.9f && vec3_dot(n, ray_dir) < -0.25f) {
                    Vec3f hp{*(float*)(r + 0x08), *(float*)(r + 0x0c), *(float*)(r + 0x10)};
                    if (!isfinite(hp.x) || !isfinite(hp.y) || !isfinite(hp.z)) {
                        hp = vec3_add(s.spline_pos, vec3_scale(s.hint_up, 2.0f - dist));
                    }
                    bool is_mag = mat_is_magnet(mat);
                    bool is_gnd = mat_is_ground_id(mat) && (mat & MAT_FLAG_NOWHEELS) == 0u;
                    if (is_mag || (is_gnd && n.z > 0.45f)) {
                        p.stage_a_hit  = hp;
                        p.stage_a_norm = n;
                        p.stage_a_mat  = mat;
                        p.stage_a_dist = dist;
                        p.stage_a_ok   = true;
                    }
                    // Fast-path: clearly flat, non-magnetic normal road on an AllowRail segment
                    float signed_h = vec3_dot(vec3_sub(hp, s.spline_pos), s.hint_up);
                    if (!is_mag && is_gnd && n.z > 0.80f && s.hint_up.z > 0.90f &&
                        seg_allow_rail && dist <= 5.5f && signed_h <= 1.85f) {
                        s.hit_pos     = hp;
                        s.normal      = n;
                        s.material    = mat;
                        s.hit_dist    = fabsf(signed_h);
                        s.valid       = true;
                        s.is_magnetic = false;
                        s.is_tube     = false;
                        s.done        = true;
                        resolved_fast = true;
                    }
                }
            }
            if (resolved_fast) {
                release_seg_surf_probe(p);
            } else if (can_cast && quota_b > 0) {
                // Upgrade to 8-direction 360-degree radial fan!
                if (p.ray_a.pn) { ((void(*)(void*))(g_base + 0x433f2c))(&p.ray_a); p.ray_a = {}; }
                --quota_b;
                launch_seg_surf_fan(p, world, vt[0xc0 / 8]);
                continue;
            } else if (!can_cast) {
                s.done = true;
                release_seg_surf_probe(p);
            } else {
                continue; // wait for next tick's Stage B quota
            }
        } else if (p.sample && p.stage == 2) {
            bool ready = true;
            for (int k = 0; k < 8; ++k) {
                auto* r = (char*)p.rays_b[k].px;
                if (r && __atomic_load_n((int*)(r + 0x28), __ATOMIC_ACQUIRE) < 1) {
                    ready = false;
                    break;
                }
            }
            if (!ready && g_sim_tick - p.issued < 60u) continue;

            auto& s = *p.sample;
            float best_score = -1e9f;
            bool  found = false;
            Vec3f best_hp = s.spline_pos;
            Vec3f best_n  = s.hint_up;
            uint32_t best_mat = 0u;
            float best_pdist = 0.0f;
            int   mag_hits = 0;
            Vec3f mag_norms[8];

            auto eval_cand = [&](const Vec3f& hp, const Vec3f& n, uint32_t mat,
                                 float raw_dist, const Vec3f& ray_dir, bool is_fan) {
                if (vec3_dot(n, ray_dir) >= -0.22f) return;
                bool is_mag = mat_is_magnet(mat);
                bool is_gnd = mat_is_ground_id(mat) && (mat & MAT_FLAG_NOWHEELS) == 0u;
                if (!is_mag && !(is_gnd && n.z > 0.40f)) return;
                if (is_fan && is_mag && mag_hits < 8) {
                    mag_norms[mag_hits++] = n;
                }
                float align = vec3_dot(n, s.hint_up);
                Vec3f diff = vec3_sub(hp, s.spline_pos);
                float pdist = fabsf(vec3_dot(diff, n));
                float rdist = sqrtf(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
                float score;
                if (is_mag) {
                    score = 4.0f + 1.8f * align - 0.14f * pdist - 0.04f * rdist;
                } else {
                    if (hp.z > s.spline_pos.z + 2.0f) return; // reject overhead bridge
                    score = 1.0f + 1.0f * align - 0.18f * rdist;
                }
                if (score > best_score) {
                    best_score = score;
                    best_hp    = hp;
                    best_n     = n;
                    best_mat   = mat;
                    best_pdist = pdist;
                    found      = true;
                }
            };

            if (p.stage_a_ok) {
                eval_cand(p.stage_a_hit, p.stage_a_norm, p.stage_a_mat,
                          p.stage_a_dist, vec3_scale(s.hint_up, -1.0f), false);
            }
            for (int k = 0; k < 8; ++k) {
                auto* r = (char*)p.rays_b[k].px;
                if (!r || !*(void**)r) continue;
                if (__atomic_load_n((int*)(r + 0x28), __ATOMIC_ACQUIRE) < 1) continue;
                float dist = *(float*)(r + 0x24);
                if (dist < 0.08f || dist > 16.4f) continue;
                float nx = *(float*)(r + 0x14), ny = *(float*)(r + 0x18), nz = *(float*)(r + 0x1c);
                uint32_t mat = *(uint32_t*)(r + 0x20);
                Vec3f n = vec3_norm({nx, ny, nz}, s.hint_up);
                Vec3f hp{*(float*)(r + 0x08), *(float*)(r + 0x0c), *(float*)(r + 0x10)};
                if (!isfinite(hp.x) || !isfinite(hp.y) || !isfinite(hp.z)) {
                    hp = vec3_add(s.spline_pos, vec3_scale(p.dirs_b[k], dist - 0.5f));
                }
                eval_cand(hp, n, mat, dist, p.dirs_b[k], true);
            }

            if (found) {
                bool is_mag = mat_is_magnet(best_mat) || (best_n.z < 0.72f);
                // Detect curved magnetic tubes/half-pipes: >= 3 fan rays hit MAGNET and normals
                // curve significantly away from best_n on both left & right sides (or wrap >= 4 rays)
                bool is_tube = false;
                if (is_mag && mag_hits >= 3) {
                    Vec3f rside = vec3_norm(vec3_cross(s.tangent, best_n), {1.0f, 0.0f, 0.0f});
                    bool has_l = false, has_r = false;
                    for (int m = 0; m < mag_hits; ++m) {
                        float sd = vec3_dot(mag_norms[m], rside);
                        if (sd >  0.30f) has_l = true;
                        if (sd < -0.30f) has_r = true;
                    }
                    is_tube = (mag_hits >= 4) || (has_l && has_r);
                }
                s.hit_pos     = best_hp;
                s.normal      = best_n;
                s.material    = best_mat;
                s.hit_dist    = best_pdist;
                s.valid       = true;
                s.is_magnetic = is_mag;
                s.is_tube     = is_tube;
                if (is_mag) {
                    ++g_mag_segs_found;
                    if (is_tube) ++g_mag_tubes_found;
                    if (fabsf(best_n.z) < 0.45f) ++g_mag_vert_found;
                    if (best_n.z < -0.20f) ++g_mag_inv_found;
                }
            }
            s.done = true;
            release_seg_surf_probe(p);
        }

        if (!can_cast || !quota_a || g_seg_surf_pop == g_seg_surf_push) continue;
        auto& s = *g_seg_surf_req[g_seg_surf_pop++ & 255u];
        --quota_a;
        p.sample = &s;
        p.stage  = 1;
        p.issued = g_sim_tick;
        Vec3f from = vec3_add(s.spline_pos, vec3_scale(s.hint_up,  2.0f));
        Vec3f to   = vec3_sub(s.spline_pos, vec3_scale(s.hint_up,  9.0f));
        a8hud::SharedPtr empty{};
        a8eng_cast_width(vt[0xc0 / 8], &p.ray_a, world, &from, &to, &empty);
    }
}

// ============================================================================
// Level 2: Per-Lane 3D Ground/Magnetic Surface Prober
//  - Casts along arbitrary 3D probe_dir (-probe_up on planar/twisted/inverted roads, or radial
//    outward inside circular magnetic tubes) and validates Bullet surface material (r+0x20).
//  - 8 longitudinal bins x 7 lane buckets separate narrow ramps, flat side lanes, and tube walls.
// ============================================================================
static constexpr uint32_t GROUND_CAP = 16384; // power of 2
struct GroundSample {
    const void* seg;
    uint32_t    key;   // (bin << 3) | lane_bucket
    Vec3f       probe_pos;
    Vec3f       probe_dir; // unit ray direction
    Vec3f       probe_up;  // unit expected surface normal
    float       dz;    // hit_z - probe_pos.z (legacy compat)
    Vec3f       hit_pos; // exact 3D hit point on road/ramp/magnetic wall/tube
    Vec3f       normal;
    uint32_t    material;
    bool        is_radial_tube;
    bool        done;
    bool        has_ground;
    bool        is_magnetic;
};
struct GroundProbe {
    GroundSample*    sample;
    a8hud::SharedPtr ray;
    uint32_t         issued;
    bool             is_cal;
};
static GroundSample  g_ground[GROUND_CAP];
static GroundSample* g_ground_req[256];
static uint32_t      g_ground_push = 0, g_ground_pop = 0;
static GroundProbe   g_ground_probes[12];
static float         g_car_z_bias = 0.28f; // player-calibrated car origin height above asphalt
static bool          g_z_bias_cal = false;
static bool          g_z_bias_pending = false;

static void release_ground_probe(GroundProbe& p) {
    if (p.ray.pn) ((void(*)(void*))(g_base + 0x433f2c))(&p.ray);
    p = {};
}

static void reset_ground_probes() {
    reset_seg_surf_probes();
    for (auto& p : g_ground_probes) release_ground_probe(p);
    memset(g_ground, 0, sizeof(g_ground));
    g_ground_push = g_ground_pop = 0;
    g_car_z_bias = 0.28f;
    g_z_bias_cal = false;
    g_z_bias_pending = false;
}

static GroundSample* ground_sample_for_3d(const void* seg, float t, float lane,
                                          const Vec3f& probe_pos, const Vec3f& probe_dir,
                                          const Vec3f& probe_up, bool is_radial_tube) {
    unsigned bin = t >= 1.f ? 7u : (t <= 0.f ? 0u : (unsigned)(t * 8.f));
    if (bin > 7u) bin = 7u;
    int lb = (int)floorf((lane + 9.0f) * (7.0f / 18.0f));
    if (lb < 0) lb = 0;
    if (lb > 6) lb = 6;
    uint32_t key = (bin << 3) | (uint32_t)lb;
    uint32_t h = (uint32_t)((uintptr_t)seg >> 3) * 2654435761u + key * 7919u;
    for (uint32_t i = 0; i < 32; ++i) {
        auto& s = g_ground[(h + i) & (GROUND_CAP - 1)];
        if (s.seg == seg && s.key == key) return &s;
        if (s.seg) continue;
        if (g_ground_push - g_ground_pop >= 256u) return nullptr;
        if (!isfinite(probe_pos.x) || !isfinite(probe_pos.y) || !isfinite(probe_pos.z)) return nullptr;
        Vec3f udir = vec3_norm(probe_dir, {0.0f, 0.0f, -1.0f});
        Vec3f uup  = vec3_norm(probe_up,  {0.0f, 0.0f,  1.0f});
        s = {seg, key, probe_pos, udir, uup, 0.0f, probe_pos, uup, 0u, is_radial_tube, false, false, false};
        g_ground_req[g_ground_push++ & 255u] = &s;
        return &s;
    }
    return nullptr;
}

static inline GroundSample* ground_sample_for(const void* seg, float t, float lane, const Vec3f& shifted) {
    return ground_sample_for_3d(seg, t, lane, shifted, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f}, false);
}

static inline float ground_plane_z(const GroundSample& gs, float x, float y) {
    float nz = gs.normal.z;
    if (!isfinite(nz) || nz < 0.45f) return gs.hit_pos.z;
    float dx = x - gs.hit_pos.x;
    float dy = y - gs.hit_pos.y;
    float dz = -(gs.normal.x * dx + gs.normal.y * dy) / nz;
    if (!isfinite(dz)) return gs.hit_pos.z;
    if (dz >  1.5f) dz =  1.5f;
    if (dz < -1.5f) dz = -1.5f;
    return gs.hit_pos.z + dz;
}

static void service_ground_probes() {
    service_seg_surf_probes();
    unsigned quota = 8;
    auto* mgr = *(char**)(g_base + 0x28e32b0);
    void* world = mgr ? *(void**)(mgr + 0x20) : nullptr;
    auto* vt = world ? *(uintptr_t**)world : nullptr;
    bool can_cast = (vt && vt[0xc0 / 8] == g_base + 0x190c5fc);

    for (auto& p : g_ground_probes) {
        if (p.sample || p.is_cal) {
            auto* r = (char*)p.ray.px;
            bool ready = true;
            if (r && __atomic_load_n((int*)(r + 0x28), __ATOMIC_ACQUIRE) < 1) ready = false;
            if (!ready && g_sim_tick - p.issued < 60u) continue;
            if (r && ready && *(void**)r) {
                float dist   = *(float*)(r + 0x24);
                float nx     = *(float*)(r + 0x14);
                float ny     = *(float*)(r + 0x18);
                float nz     = *(float*)(r + 0x1c);
                uint32_t mat = *(uint32_t*)(r + 0x20);
                if (p.is_cal) {
                    if (dist >= 0.3f && dist <= 3.5f && nz > 0.90f && mat_is_ground_id(mat)) {
                        float bias = dist - 1.8f;
                        if (bias < 0.0f) bias = 0.0f;
                        if (bias > 0.75f) bias = 0.75f;
                        g_car_z_bias = bias;
                        g_z_bias_cal = true;
                        ENG_DIAG("RailGroundCal bias=%.3fm (dist=%.3f nz=%.2f mat=0x%x)", bias, dist, nz, mat);
                    }
                    g_z_bias_pending = false;
                } else if (p.sample) {
                    auto& s = *p.sample;
                    float max_d = s.is_radial_tube ? 13.8f : 9.9f;
                    if (dist >= 0.08f && dist <= max_d &&
                        isfinite(nx) && isfinite(ny) && isfinite(nz)) {
                        Vec3f n = vec3_norm({nx, ny, nz}, s.probe_up);
                        bool is_mag = mat_is_magnet(mat);
                        bool is_gnd = mat_is_ground_id(mat) && (mat & MAT_FLAG_NOWHEELS) == 0u;
                        bool front_face = (vec3_dot(n, s.probe_dir) < -0.25f);
                        bool valid_surf = front_face && (is_mag || (is_gnd && n.z > 0.40f));
                        if (valid_surf) {
                            Vec3f hp{*(float*)(r + 0x08), *(float*)(r + 0x0c), *(float*)(r + 0x10)};
                            Vec3f ray_from = s.is_radial_tube
                                ? s.probe_pos
                                : vec3_sub(s.probe_pos, vec3_scale(s.probe_dir, 2.5f));
                            if (!isfinite(hp.x) || !isfinite(hp.y) || !isfinite(hp.z)) {
                                hp = vec3_add(ray_from, vec3_scale(s.probe_dir, dist));
                            }
                            bool ok_height = true;
                            if (!s.is_radial_tube) {
                                float signed_h = vec3_dot(vec3_sub(hp, s.probe_pos), s.probe_up);
                                if (signed_h > (is_mag ? 2.4f : 1.85f)) ok_height = false;
                            }
                            if (ok_height) {
                                s.hit_pos     = hp;
                                s.normal      = n;
                                s.material    = mat;
                                s.dz          = hp.z - s.probe_pos.z;
                                s.is_magnetic = is_mag || (n.z < 0.72f);
                                s.has_ground  = true;
                            }
                        }
                    }
                    s.done = true;
                }
            } else {
                if (p.is_cal) g_z_bias_pending = false;
                else if (p.sample) p.sample->done = true;
            }
            release_ground_probe(p);
        }
        if (!can_cast || !quota) continue;
        // One-time player ground height calibration
        if (!g_z_bias_cal && !g_z_bias_pending && g_player_racer && g_race_elapsed_ms >= 500u) {
            void** pvt = *(void***)g_player_racer;
            const Vec3f* pp = pvt ? ((const Vec3f*(*)(void*))pvt[VT_ENTITY_GET_POS / 8])(g_player_racer) : nullptr;
            if (pp && isfinite(pp->x) && isfinite(pp->y) && isfinite(pp->z)) {
                g_z_bias_pending = true;
                p.is_cal = true;
                p.issued = g_sim_tick;
                Vec3f from{pp->x, pp->y, pp->z + 1.8f};
                Vec3f to{pp->x, pp->y, pp->z - 2.6f};
                a8hud::SharedPtr empty{};
                a8eng_cast_width(vt[0xc0 / 8], &p.ray, world, &from, &to, &empty);
                --quota;
                continue;
            }
        }
        if (g_ground_pop == g_ground_push) continue;
        auto& s = *g_ground_req[g_ground_pop++ & 255u];
        --quota;
        p.sample = &s;
        p.issued = g_sim_tick;
        Vec3f from = s.is_radial_tube
            ? s.probe_pos
            : vec3_sub(s.probe_pos, vec3_scale(s.probe_dir, 2.5f));
        Vec3f to = s.is_radial_tube
            ? vec3_add(s.probe_pos, vec3_scale(s.probe_dir, 14.0f))
            : vec3_add(s.probe_pos, vec3_scale(s.probe_dir, 7.5f));
        a8hud::SharedPtr empty{};
        a8eng_cast_width(vt[0xc0 / 8], &p.ray, world, &from, &to, &empty);
    }
}

// ============================================================================
// AI Equal-Probability Fork Routing (1/K uniform split across all track forks)
//  - Works for BOTH Physics AI (UpdateRoute 0x46c5d4) and Rail AI (UpdateRailMode).
//  - Builds a static fork table once per track (< 0.5 ms) from TrackSplineMgr+0x10.
//  - Groups outgoing Ways by distinct immediate next Piece Q_0..Q_{K-1} and rolls
//    b = rand() % K so downstream sub-forks never bias upstream branch odds!
// ============================================================================
struct RouteCursor {
    uint16_t wayIdx;
    uint16_t pad;
    uint32_t piecePos;
    uint32_t segId;
    float    segT;
};
static_assert(sizeof(RouteCursor) == 16, "RouteCursor must be 16 bytes");

struct TrackWayEntry {
    const uint32_t* begin;
    const uint32_t* end;
    const uint32_t* cap;
    uint8_t         flag18;
    uint8_t         pad[7];
};
static_assert(sizeof(TrackWayEntry) == 32, "TrackWayEntry must be 32 bytes");

static constexpr uint32_t MAX_FORK_PIECES   = 2048;
static constexpr uint32_t MAX_FORKS         = 128;
static constexpr uint32_t MAX_FORK_BRANCHES = 8;

struct ForkEntry {
    uint32_t pieceId;
    uint8_t  branchCount;
    uint32_t nextPiece[MAX_FORK_BRANCHES];
    uint32_t hits[MAX_FORK_BRANCHES];
};

struct ForkCtrlState {
    void*    ctrl;
    uint32_t last_fork_piece;
};

static void*         g_fork_waymgr = nullptr;
static bool          g_fork_built = false;
static bool          g_fork_is_loop = true;
static uint32_t      g_fork_seg_cnt = 0;
static uint32_t      g_fork_piece_cnt = 0;
static uint32_t      g_fork_way_cnt = 0;
static uint32_t      g_fork_count = 0;
static int16_t       g_piece_to_fork[MAX_FORK_PIECES];
static float         g_piece_len[MAX_FORK_PIECES];
static ForkEntry     g_forks[MAX_FORKS];
static ForkCtrlState g_fork_ctrl[HASH_CAP];
static uint64_t      g_fork_rng_state = 0;
static uint32_t      g_fork_total_rolls = 0;
static uint32_t      g_fork_last_logged_rolls = 0;

static inline uint32_t fork_rand() {
    uint64_t x = g_fork_rng_state;
    if (!x) x = mono_us() ^ 0x9e3779b97f4a7c15ULL;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_fork_rng_state = x;
    return (uint32_t)((x * 0x2545F4914F6CDD1DULL) >> 32);
}

static void reset_fork_routing() {
    g_fork_waymgr = nullptr;
    g_fork_built = false;
    g_fork_is_loop = true;
    g_fork_seg_cnt = g_fork_piece_cnt = g_fork_way_cnt = g_fork_count = 0;
    memset(g_piece_to_fork, -1, sizeof(g_piece_to_fork));
    memset(g_piece_len, 0, sizeof(g_piece_len));
    memset(g_forks, 0, sizeof(g_forks));
    memset(g_fork_ctrl, 0, sizeof(g_fork_ctrl));
    g_fork_total_rolls = 0;
    g_fork_last_logged_rolls = 0;
}

static void fork_clear_ctrl_state(void* ctrl) {
    if (!ctrl) return;
    uint32_t h = ptr_hash(ctrl);
    for (uint32_t i = 0; i < 32; ++i) {
        auto& e = g_fork_ctrl[(h + i) & (HASH_CAP - 1)];
        if (e.ctrl == ctrl) {
            e.last_fork_piece = 0xFFFFFFFFu;
            return;
        }
        if (!e.ctrl) return;
    }
}

static ForkCtrlState* fork_get_ctrl_state(void* ctrl) {
    if (!ctrl) return nullptr;
    uint32_t h = ptr_hash(ctrl);
    for (uint32_t i = 0; i < 32; ++i) {
        auto& e = g_fork_ctrl[(h + i) & (HASH_CAP - 1)];
        if (e.ctrl == ctrl) return &e;
        if (!e.ctrl) {
            e.ctrl = ctrl;
            e.last_fork_piece = 0xFFFFFFFFu;
            return &e;
        }
    }
    return nullptr;
}

static inline void* get_way_manager() {
    void* mgr = *(void**)(g_base + OFF_TRACK_SPLINE_MGR);
    if (!mgr) return nullptr;
    return *(void**)((char*)mgr + 0x10);
}

static bool piece_edge_valid(const char* segBase, uint32_t segCnt,
                             const char* pieceBase, uint32_t pieceCnt,
                             uint32_t pA, uint32_t pB) {
    if (pA >= pieceCnt || pB >= pieceCnt || pA == pB) return false;
    const char* pa = pieceBase + (size_t)pA * 0x50u;
    const char* pb = pieceBase + (size_t)pB * 0x50u;
    const uint32_t* aBeg = *(const uint32_t* const*)(pa + 0x30);
    const uint32_t* aEnd = *(const uint32_t* const*)(pa + 0x38);
    const uint32_t* bBeg = *(const uint32_t* const*)(pb + 0x30);
    const uint32_t* bEnd = *(const uint32_t* const*)(pb + 0x38);
    if (!aBeg || aEnd <= aBeg || !bBeg || bEnd <= bBeg) return false;
    uint32_t lastSegA = *(aEnd - 1);
    uint32_t firstSegB = *bBeg;
    if (lastSegA >= segCnt || firstSegB >= segCnt) return false;
    const char* sA = segBase + (size_t)lastSegA * 0x88u;
    const uint32_t* nBeg = *(const uint32_t* const*)(sA + 0x50);
    const uint32_t* nEnd = *(const uint32_t* const*)(sA + 0x58);
    if (!nBeg || nEnd <= nBeg) return false;
    for (const uint32_t* it = nBeg; it < nEnd; ++it) {
        if (*it == firstSegB) return true;
    }
    return false;
}

static bool ensure_fork_table(void* wayMgr) {
    if (!wayMgr) return false;
    if (g_fork_built && g_fork_waymgr == wayMgr) return g_fork_count > 0;
    reset_fork_routing();
    g_fork_waymgr = wayMgr;
    g_fork_built = true;

    const char* graph = *(const char* const*)wayMgr;
    if (!graph) return false;
    const char* segBeg = *(const char* const*)(graph + 0x00);
    const char* segEnd = *(const char* const*)(graph + 0x08);
    const char* pieceBeg = *(const char* const*)(graph + 0x18);
    const char* pieceEnd = *(const char* const*)(graph + 0x20);
    const TrackWayEntry* wayBeg = *(const TrackWayEntry* const*)((const char*)wayMgr + 0x08);
    const TrackWayEntry* wayEnd = *(const TrackWayEntry* const*)((const char*)wayMgr + 0x10);
    if (!segBeg || segEnd <= segBeg || !pieceBeg || pieceEnd <= pieceBeg || !wayBeg || wayEnd <= wayBeg)
        return false;

    uint32_t segCnt   = (uint32_t)((size_t)(segEnd - segBeg) / 0x88u);
    uint32_t pieceCnt = (uint32_t)((size_t)(pieceEnd - pieceBeg) / 0x50u);
    uint32_t wayCnt   = (uint32_t)(wayEnd - wayBeg);
    if (segCnt == 0 || pieceCnt == 0 || wayCnt == 0 || segCnt > 32768u || pieceCnt > MAX_FORK_PIECES || wayCnt > 8192u)
        return false;

    g_fork_seg_cnt   = segCnt;
    g_fork_piece_cnt = pieceCnt;
    g_fork_way_cnt   = wayCnt;
    g_fork_is_loop   = (*(const uint8_t*)(graph + 0x70) != 0);

    // Precompute piece lengths
    for (uint32_t p = 0; p < pieceCnt; ++p) {
        const char* pe = pieceBeg + (size_t)p * 0x50u;
        const uint32_t* sb = *(const uint32_t* const*)(pe + 0x30);
        const uint32_t* se = *(const uint32_t* const*)(pe + 0x38);
        float total = 0.0f;
        if (sb && se > sb) {
            for (const uint32_t* it = sb; it < se; ++it) {
                if (*it < segCnt) {
                    float len = *(const float*)(segBeg + (size_t)(*it) * 0x88u + 0x30);
                    if (isfinite(len) && len > 0.0f) total += len;
                }
            }
        }
        g_piece_len[p] = total;
    }

    // Collect distinct valid outgoing next pieces for every piece across all Ways
    static uint32_t outs[MAX_FORK_PIECES][MAX_FORK_BRANCHES];
    static uint8_t  outCnt[MAX_FORK_PIECES];
    memset(outCnt, 0, pieceCnt);

    uint32_t flag18_ways = 0;
    for (uint32_t w = 0; w < wayCnt; ++w) {
        const auto& way = wayBeg[w];
        if (way.flag18) ++flag18_ways;
        if (!way.begin || way.end <= way.begin) continue;
        uint32_t len = (uint32_t)(way.end - way.begin);
        if (len < 2 || len > 4096u) continue;
        uint32_t limit = g_fork_is_loop ? len : (len - 1u);
        for (uint32_t i = 0; i < limit; ++i) {
            uint32_t pA = way.begin[i];
            uint32_t pB = way.begin[(i + 1u) % len];
            if (pA >= pieceCnt || pB >= pieceCnt || pA == pB) continue;
            bool dup = false;
            for (uint8_t k = 0; k < outCnt[pA]; ++k) {
                if (outs[pA][k] == pB) { dup = true; break; }
            }
            if (dup || outCnt[pA] >= MAX_FORK_BRANCHES) continue;
            if (!piece_edge_valid(segBeg, segCnt, pieceBeg, pieceCnt, pA, pB)) continue;
            outs[pA][outCnt[pA]++] = pB;
        }
    }

    for (uint32_t p = 0; p < pieceCnt && g_fork_count < MAX_FORKS; ++p) {
        if (outCnt[p] >= 2) {
            int16_t fi = (int16_t)g_fork_count++;
            g_piece_to_fork[p] = fi;
            auto& fe = g_forks[fi];
            fe.pieceId = p;
            fe.branchCount = outCnt[p];
            for (uint8_t k = 0; k < outCnt[p]; ++k) {
                fe.nextPiece[k] = outs[p][k];
                fe.hits[k] = 0;
            }
        }
    }

    ENG_DIAG("ForkTable: segs=%u pieces=%u ways=%u(flag18=%u) loop=%d forks=%u",
             segCnt, pieceCnt, wayCnt, flag18_ways, (int)g_fork_is_loop, g_fork_count);
    for (uint32_t f = 0; f < g_fork_count && f < 16u; ++f) {
        char buf[160];
        int off = snprintf(buf, sizeof(buf), "Fork[%u] P%u(%.0fm) ->", f, g_forks[f].pieceId, g_piece_len[g_forks[f].pieceId]);
        for (uint8_t k = 0; k < g_forks[f].branchCount && off < (int)sizeof(buf) - 16; ++k) {
            uint32_t q = g_forks[f].nextPiece[k];
            uint8_t f48 = *(const uint8_t*)(pieceBeg + (size_t)q * 0x50u + 0x48);
            off += snprintf(buf + off, sizeof(buf) - (size_t)off, " P%u(f48=%u)", q, (unsigned)f48);
        }
        ENG_DIAG("%s", buf);
    }
    return g_fork_count > 0;
}

static bool way_contains_transition(const TrackWayEntry& way, uint32_t curPiece,
                                    uint32_t forkPiece, uint32_t targetNext,
                                    uint32_t& outCurPos) {
    if (!way.begin || way.end <= way.begin) return false;
    uint32_t len = (uint32_t)(way.end - way.begin);
    if (len < 2 || len > 4096u) return false;
    uint32_t limit = g_fork_is_loop ? len : (len - 1u);
    for (uint32_t i = 0; i < len; ++i) {
        if (way.begin[i] != curPiece) continue;
        // Check within <= 4 pieces forward from curPiece for forkPiece -> targetNext
        for (uint32_t d = 0; d <= 4u; ++d) {
            uint32_t fp = i + d;
            if (g_fork_is_loop) fp %= len;
            else if (fp >= limit) break;
            if (way.begin[fp] == forkPiece) {
                uint32_t np = g_fork_is_loop ? ((fp + 1u) % len) : (fp + 1u);
                if (way.begin[np] == targetNext) {
                    outCurPos = i;
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

static void apply_equal_fork_routing(void* ctrl, float lookahead_m) {
    if (!ctrl) return;
    void* wayMgr = get_way_manager();
    if (!ensure_fork_table(wayMgr)) return;

    auto* cur = (RouteCursor*)((char*)ctrl + 0x68);
    if (cur->wayIdx >= g_fork_way_cnt || cur->segId >= g_fork_seg_cnt) return;

    const char* graph = *(const char* const*)wayMgr;
    const char* segBeg = *(const char* const*)(graph + 0x00);
    const TrackWayEntry* wayBeg = *(const TrackWayEntry* const*)((const char*)wayMgr + 0x08);
    const auto& curWay = wayBeg[cur->wayIdx];
    if (!curWay.begin || curWay.end <= curWay.begin) return;
    uint32_t wLen = (uint32_t)(curWay.end - curWay.begin);
    if (cur->piecePos >= wLen) return;

    uint32_t curPiece = curWay.begin[cur->piecePos];
    if (curPiece >= g_fork_piece_cnt) return;

    ForkCtrlState* st = fork_get_ctrl_state(ctrl);
    if (!st) return;

    // Estimate remaining distance in curPiece
    const char* segPtr = segBeg + (size_t)cur->segId * 0x88u;
    uint16_t segIdxInPiece = *(const uint16_t*)(segPtr + 0x84);
    float segLen = *(const float*)(segPtr + 0x30);
    float t = isfinite(cur->segT) ? fminf(1.0f, fmaxf(0.0f, cur->segT)) : 0.0f;
    float remDist = (isfinite(segLen) && segLen > 0.0f) ? segLen * (1.0f - t) : 0.0f;
    const char* pieceBeg = *(const char* const*)(graph + 0x18);
    const char* pPtr = pieceBeg + (size_t)curPiece * 0x50u;
    const uint32_t* psBeg = *(const uint32_t* const*)(pPtr + 0x30);
    const uint32_t* psEnd = *(const uint32_t* const*)(pPtr + 0x38);
    if (psBeg && psEnd > psBeg) {
        uint32_t nSegs = (uint32_t)(psEnd - psBeg);
        for (uint32_t si = (uint32_t)segIdxInPiece + 1u; si < nSegs; ++si) {
            uint32_t sid = psBeg[si];
            if (sid < g_fork_seg_cnt) {
                float sl = *(const float*)(segBeg + (size_t)sid * 0x88u + 0x30);
                if (isfinite(sl) && sl > 0.0f) remDist += sl;
            }
        }
    }

    // Walk forward up to 4 pieces within lookahead_m to find the next upcoming Fork Piece
    uint32_t foundForkPiece = 0xFFFFFFFFu;
    int16_t  foundForkIdx = -1;
    bool     sawLastFork = (curPiece == st->last_fork_piece);
    float    accumDist = remDist;
    for (uint32_t step = 0; step <= 4u; ++step) {
        uint32_t pos = cur->piecePos + step;
        if (g_fork_is_loop) pos %= wLen;
        else if (pos >= wLen) break;
        uint32_t pid = curWay.begin[pos];
        if (pid >= g_fork_piece_cnt) break;
        if (pid == st->last_fork_piece) sawLastFork = true;
        int16_t fi = g_piece_to_fork[pid];
        if (fi >= 0 && foundForkIdx < 0) {
            if (step == 0 || accumDist <= lookahead_m) {
                foundForkIdx = fi;
                foundForkPiece = pid;
            }
        }
        if (step > 0) accumDist += g_piece_len[pid];
        if (accumDist > lookahead_m && foundForkIdx >= 0) break;
    }

    if (!sawLastFork) {
        st->last_fork_piece = 0xFFFFFFFFu;
    }
    if (foundForkIdx < 0 || st->last_fork_piece == foundForkPiece) return;

    auto& fe = g_forks[foundForkIdx];
    uint8_t K = fe.branchCount;
    if (K < 2) return;

    // Verify all K branches have at least one Way passing through curPiece -> ... -> foundForkPiece -> nextPiece[b]
    // (Always true when curPiece == foundForkPiece; when looking ahead 1+ pieces before a merge, defer until closer!)
    uint16_t candWay[MAX_FORK_BRANCHES];
    uint32_t candPos[MAX_FORK_BRANCHES];
    for (uint8_t b = 0; b < K; ++b) {
        uint32_t targetQ = fe.nextPiece[b];
        uint32_t matchCount = 0;
        uint16_t chosenW = 0xFFFFu;
        uint32_t chosenP = 0;
        for (uint32_t w = 0; w < g_fork_way_cnt; ++w) {
            uint32_t posOut = 0;
            if (way_contains_transition(wayBeg[w], curPiece, foundForkPiece, targetQ, posOut)) {
                ++matchCount;
                // Reservoir sampling: uniform choice among all Ways serving branch b
                if (matchCount == 1 || (fork_rand() % matchCount) == 0) {
                    chosenW = (uint16_t)w;
                    chosenP = posOut;
                }
            }
        }
        if (matchCount == 0) {
            // Lookahead piece doesn't reach all branches (merge ahead); wait until car reaches foundForkPiece
            return;
        }
        candWay[b] = chosenW;
        candPos[b] = chosenP;
    }

    // Exact uniform 1 / K selection across all K outgoing branches!
    uint32_t chosenB = fork_rand() % (uint32_t)K;
    cur->wayIdx   = candWay[chosenB];
    cur->piecePos = candPos[chosenB];
    // cur->segId and cur->segT remain IDENTICAL -> zero teleport!
    st->last_fork_piece = foundForkPiece;
    ++fe.hits[chosenB];
    ++g_fork_total_rolls;
}

// ============================================================================
// Traffic Multi-Lane Spread: Wall-Aware Road-Width Prober & Per-Node Lane State
// ============================================================================
static constexpr uint32_t TRAF_WIDTH_CAP = 8192;
static constexpr uint32_t TRAF_NODE_CAP  = 16384;
static_assert(!(TRAF_WIDTH_CAP&(TRAF_WIDTH_CAP-1)) && !(TRAF_NODE_CAP&(TRAF_NODE_CAP-1)));

struct TrafWidthSample {
    const void* path;
    uint32_t    seg;
    Vec3f       center, right;
    float       left, right_d;
    bool        done;
};
struct TrafProbe {
    TrafWidthSample* sample;
    a8hud::SharedPtr ray[2];
    uint32_t         issued;
};
struct TrafNodeState {
    void*    node;
    float    lane_u;   // [0..1] deterministic lane across road width
    float    cur_lat;  // smoothed lateral offset in meters
    uint32_t stamp;
    uint8_t  inited;
};

static TrafWidthSample  g_traf_widths[TRAF_WIDTH_CAP];
static TrafWidthSample* g_traf_req[64];
static uint32_t         g_traf_push = 0, g_traf_pop = 0;
static TrafProbe        g_traf_probes[4];
static uint32_t         g_traf_tick = 0;
static TrafNodeState    g_traf_nodes[TRAF_NODE_CAP];
static uint32_t         g_traf_gen_stamp = 0;
static uint32_t         g_traf_node_seq  = 0;
static uint64_t         g_traf_tele_ms   = 0;
static uint32_t         g_traf_tele_frames = 0;

static void release_traf_probe(TrafProbe& p) {
    for (auto& r : p.ray)
        if (r.pn) ((void(*)(void*))(g_base + 0x433f2c))(&r);
    p = {};
}

static void reset_traffic_state() {
    for (auto& p : g_traf_probes) release_traf_probe(p);
    memset(g_traf_widths, 0, sizeof(g_traf_widths));
    g_traf_push = g_traf_pop = 0;
    g_traf_tick = 0;
    ++g_traf_gen_stamp;
    if (g_traf_gen_stamp == 0) {
        memset(g_traf_nodes, 0, sizeof(g_traf_nodes));
        g_traf_gen_stamp = 1;
    }
    g_traf_node_seq = 0;
    g_traffic_started=false;
    g_traffic_report_ms=g_traffic_update_us=g_traffic_updates=0;
    a8car::trafficTrace={};
    g_traf_tele_ms = 0;
    g_traf_tele_frames = 0;
}

static TrafWidthSample* traffic_sample_for(const void* path, uint32_t seg,
                                           const Vec3f& pos, const Vec3f& right) {
    uint32_t h = (uint32_t)((uintptr_t)path >> 4) * 2654435761u + seg * 3571u;
    for (uint32_t i = 0; i < 32; ++i) {
        auto& s = g_traf_widths[(h + i) & (TRAF_WIDTH_CAP - 1)];
        if (s.path == path && s.seg == seg) return &s;
        if (s.path) continue;
        if (g_traf_push - g_traf_pop >= 64u) return nullptr;
        Vec3f c{pos.x, pos.y, pos.z + 0.85f};
        if (!isfinite(c.x) || !isfinite(c.y) || !isfinite(c.z)) return nullptr;
        s = {path, seg, c, right, 0.0f, 0.0f, false};
        g_traf_req[g_traf_push++ & 63u] = &s;
        return &s;
    }
    return nullptr;
}

static void service_traffic_widths() {
    ++g_traf_tick;
    unsigned quota = 2;
    for (auto& p : g_traf_probes) {
        if (p.sample) {
            bool ready = true;
            float hit[2]{};
            for (unsigned k = 0; k < 2; ++k) {
                auto* r = (char*)p.ray[k].px;
                if (!r) continue;
                if (__atomic_load_n((int*)(r + 0x28), __ATOMIC_ACQUIRE) < 1) {
                    ready = false;
                    continue;
                }
                float dist = *(float*)(r + 0x24);
                float nz   = *(float*)(r + 0x1c);
                if (*(void**)r && dist >= 1.2f && dist <= 24.0f && fabsf(nz) < 0.75f)
                    hit[k] = dist;
            }
            if (!ready && g_traf_tick - p.issued < 60u) continue;
            p.sample->left    = hit[0];
            p.sample->right_d = hit[1];
            p.sample->done    = true;
            release_traf_probe(p);
        }
        if (!quota || g_traf_pop == g_traf_push) continue;
        auto* mgr = *(char**)(g_base + 0x28e32b0);
        void* world = mgr ? *(void**)(mgr + 0x20) : nullptr;
        auto* vt = world ? *(uintptr_t**)world : nullptr;
        if (!vt || vt[0xc0 / 8] != g_base + 0x190c5fc) continue;
        auto& s = *g_traf_req[g_traf_pop++ & 63u];
        --quota;
        p.sample = &s;
        p.issued = g_traf_tick;
        for (unsigned k = 0; k < 2; ++k) {
            float d = k ? 24.0f : -24.0f;
            Vec3f to{s.center.x + d * s.right.x, s.center.y + d * s.right.y, s.center.z};
            a8hud::SharedPtr empty{};
            a8eng_cast_width(vt[0xc0 / 8], &p.ray[k], world, &s.center, &to, &empty);
        }
    }
}

static TrafNodeState* traffic_node_state(void* node, bool create) {
    if (!node || !g_traf_gen_stamp) return nullptr;
    uint32_t h = (uint32_t)((((uintptr_t)node >> 4) ^ ((uintptr_t)node >> 15)) * 2654435761u);
    for (uint32_t i = 0; i < 64; ++i) {
        auto& st = g_traf_nodes[(h + i) & (TRAF_NODE_CAP - 1)];
        if (st.stamp == g_traf_gen_stamp && st.node == node) return &st;
        if (st.stamp != g_traf_gen_stamp) {
            if (!create) return nullptr;
            uint32_t seq = g_traf_node_seq++;
            // Permute 5 lanes by *3 mod 5 -> (0, 3, 1, 4, 2) so consecutive cars never share a lane.
            int lane = (int)((seq * 3u) % 5u);
            float jitter = ((float)((seq * 2654435761u) >> 24) / 255.0f - 0.5f) * 0.08f;
            float u = 0.06f + (float)lane * 0.22f + jitter;
            if (u < 0.02f) u = 0.02f;
            if (u > 0.98f) u = 0.98f;
            st = {node, u, 0.0f, g_traf_gen_stamp, 0};
            return &st;
        }
    }
    return nullptr;
}
static WidthSample* sample_for(const char* seg, float t) {
    unsigned bin = t >= 1.f ? 3u : unsigned(t*4.f);
    unsigned h = unsigned((uintptr_t)seg >> 3)*2654435761u + bin*3571u;
    for (unsigned i=0; i<32; ++i) {
        auto& s = widths[(h+i)&8191];
        if (s.segment == seg && s.bin == bin) return &s;
        if (s.segment) continue;
        if (push_width-pop_width == 64) return nullptr;
        Vec3f a, b, side;
        memcpy(&a, seg, 12);
        memcpy(&b, seg+12, 12);
        memcpy(&side, seg+0x24, 12);
        float len = sqrtf(side.x*side.x + side.y*side.y + side.z*side.z);
        if (!(len > .9f && len < 1.1f) || fabsf(side.z) > .6f) return nullptr;
        float u = (bin+.5f)*.25f;
        Vec3f center{a.x+u*(b.x-a.x), a.y+u*(b.y-a.y), a.z+u*(b.z-a.z)+.85f};
        if (!isfinite(center.x) || !isfinite(center.y) || !isfinite(center.z)) return nullptr;
        s = {seg, bin, center, {side.x/len,side.y/len,side.z/len}, 0, 0, false};
        requests[push_width++ & 63] = &s;
        return &s;
    }
    return nullptr;
}
static void service_widths() {
    unsigned quota = 2;
    for (auto& p : active_probes) {
        if (p.sample) {
            bool ready = true;
            float hit[2]{};
            for (unsigned k=0; k<2; ++k) {
                auto* r = (char*)p.ray[k].px;
                if (!r) continue;
                if (__atomic_load_n((int*)(r+0x28), __ATOMIC_ACQUIRE)<1) {
                    ready = false;
                    continue;
                }
                float distance = *(float*)(r+0x24);
                float nz = *(float*)(r+0x1c);
                if (*(void**)r && distance >= 1.5f && distance <= 32.f && fabsf(nz)<.75f)
                    hit[k] = distance;
            }
            if (!ready && g_sim_tick-p.issued < 90) continue;
            p.sample->left = hit[0];
            p.sample->right = hit[1];
            p.sample->done = true;
            release_probe(p);
        }
        if (!quota || pop_width == push_width) continue;
        auto* mgr = *(char**)(g_base+0x28e32b0);
        void* world = mgr ? *(void**)(mgr+0x20) : nullptr;
        auto* vt = world ? *(uintptr_t**)world : nullptr;
        if (!vt || vt[0xc0/8] != g_base+0x190c5fc) continue;
        auto& s = *requests[pop_width++ & 63];
        --quota;
        p.sample = &s;
        p.issued = g_sim_tick;
        for (unsigned k=0; k<2; ++k) {
            float d = k ? 32.f : -32.f;
            Vec3f to{s.center.x+d*s.side.x, s.center.y+d*s.side.y, s.center.z+d*s.side.z};
            a8hud::SharedPtr empty{};
            a8eng_cast_width(vt[0xc0/8], &p.ray[k], world, &s.center, &to, &empty);
        }
    }
}

// The texture is not safe to dereference on a null-method hit.
static void log_missing_size(void* texture, uintptr_t caller, uintptr_t site, uintptr_t index, void* entry) {
    static unsigned errors;
    if (__atomic_fetch_add(&errors, 1u, __ATOMIC_RELAXED) < 4u)
        ENG_LOGW("Texture size slot null caller=+%lx site=+%lx entry[%lu]=%p texture=%p",
                 (unsigned long)(caller-g_base-4), (unsigned long)(site-g_base-4),
                 (unsigned long)(index-1), entry, texture);
}

// 1c43384 singleton, 1c45b3c pending vector, 1c45c74 stride. Snapshot
// only the headers at load boundaries. Never retain an entry or wait for IO.
static int pending_textures() {
    auto read = [](uintptr_t addr) {
        return __atomic_load_n((uintptr_t*)addr, __ATOMIC_ACQUIRE);
    };
    uintptr_t loader = read(g_base+0x29135b8);
    if (!loader) return -1;
    uintptr_t b = read(loader+0xf8), e = read(loader+0x100);
    if (b != read(loader+0xf8) || e < b || (e-b)%24 || (e-b)/24 > 1000000) return -1;
    return (int)((e-b)/24);
}

struct LoadStats {
    uint64_t launch, setup, exit, first_update, first_render, go;
    uint64_t ai_total, ai_max, widgets_us;
    uint32_t ai, widgets;
    int vmas, exit_queue, update_queue, render_queue, go_queue;
    int setup_state;
};
static LoadStats g_load;
static uint64_t g_quickrace_select;
static thread_local bool g_in_setup_init = false;

// Per-state profiling of GS_Loading::Update (0x00D167C0, states 0..17)
struct LoadStateProf {
    uint32_t calls;
    uint64_t cpu_us;
    uint64_t first_us;
    uint64_t last_us;
    int      tex_end;
    int      prog_end;
};
static constexpr int NUM_LOAD_STATES = 18;
static LoadStateProf g_lstate[NUM_LOAD_STATES];
static int           g_cur_load_state = -1;
static bool          g_lstate_dumped  = false;

static void dump_load_states(const char* tag) {
    char buf[1024];
    int pos = snprintf(buf, sizeof(buf), "LoadStates(%s setupSt=%d):", tag, g_load.setup_state);
    for (int s = 0; s < NUM_LOAD_STATES; ++s) {
        if (!g_lstate[s].calls) continue;
        double cpu_ms  = g_lstate[s].cpu_us * 0.001;
        double wall_ms = (g_lstate[s].last_us >= g_lstate[s].first_us)
                       ? (g_lstate[s].last_us - g_lstate[s].first_us) * 0.001 : 0.0;
        if (pos < (int)sizeof(buf) - 80) {
            pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                            " s%d(n=%u cpu=%.1f wall=%.1f tex=%d)",
                            s, g_lstate[s].calls, cpu_ms, wall_ms, g_lstate[s].tex_end);
        }
    }
    ENG_DIAG("%s", buf);
}

using FnGSLoadingUpdate = void(*)(void* self);
static FnGSLoadingUpdate orig_GSLoadingUpdate = nullptr;

using FnDecalStep = void(*)(void* dm);
static FnDecalStep orig_DecalStep = nullptr;

struct DecalDrainStats {
    uint32_t initial_q;
    uint32_t frames;
    uint32_t calls;
    uint32_t baked;
    uint32_t deduped;
    uint32_t max_inflight;
    uint64_t work_us;
    uint64_t wait_us;
};
static DecalDrainStats g_decal_stats;

static inline int decal_queue_len(void* dm) {
    if (!dm) return 0;
    uintptr_t b = *(uintptr_t*)((char*)dm + 0x28);
    uintptr_t e = *(uintptr_t*)((char*)dm + 0x30);
    if (!b || e < b || ((e - b) & 15u) != 0) return 0;
    return (int)((e - b) >> 4);
}

static inline uint64_t decal_key_id(void* job) {
    if (!job) return 0;
    void* s = *(void**)((char*)job + 0x08);
    return s ? *(uint64_t*)((char*)s + 0x08) : 0;
}

static inline void* decal_filename_ptr(void* dm, void* job) {
    if (!dm || !job) return nullptr;
    auto fn_find = (void*(*)(void*, void*))(g_base + 0x5be0fc);
    void* node = fn_find((char*)dm + 0x98, (char*)job + 0x08);
    return node ? *(void**)((char*)node + 0x18) : nullptr;
}

static inline bool decal_worker_done(void* job) {
    if (!job) return false;
    void* task = *(void**)((char*)job + 0x38);
    if (!task) return true;
    return __atomic_load_n((int*)((char*)task + 0x08), __ATOMIC_ACQUIRE) != 0;
}

static inline void decal_swap_slots(a8hud::SharedPtr* q, int a, int b) {
    if (a == b) return;
    a8hud::SharedPtr tmp = q[a];
    q[a] = q[b];
    q[b] = tmp;
}

static inline void decal_erase_slot(void* dm, int idx) {
    uintptr_t b = *(uintptr_t*)((char*)dm + 0x28);
    uintptr_t e = *(uintptr_t*)((char*)dm + 0x30);
    int n = (b && e > b) ? (int)((e - b) >> 4) : 0;
    if (idx < 0 || idx >= n) return;
    auto* q = (a8hud::SharedPtr*)b;
    decal_swap_slots(q, idx, n - 1);
    *(uintptr_t*)((char*)dm + 0x30) = e - 16;
    ((void(*)(void*))(g_base + 0x45967c))(&q[n - 1].pn);
}

static void decal_dedup_finished(void* dm, uint64_t key, const void* tex_sp) {
    if (!dm || !key || !tex_sp || !*(void* const*)tex_sp) return;
    auto fn_assign_sp = (void(*)(void*, const void*))(g_base + 0x4482c8);
    int n = decal_queue_len(dm);
    auto* q = (a8hud::SharedPtr*)(*(uintptr_t*)((char*)dm + 0x28));
    for (int i = n - 1; i >= 0; --i) {
        void* job = q[i].px;
        if (!job) continue;
        if (*(int32_t*)((char*)job + 0x48) != 0) continue;
        if (decal_key_id(job) != key) continue;
        fn_assign_sp((char*)job + 0x28, tex_sp);
        *(int32_t*)((char*)job + 0x48) = 3;
        decal_erase_slot(dm, i);
        ++g_decal_stats.deduped;
        q = (a8hud::SharedPtr*)(*(uintptr_t*)((char*)dm + 0x28));
    }
}

// GS_Loading::Render (0xD18EC8) normally invokes DecalManager::RenderStep (0x5944D0)
// only once per 60fps frame, and DecalManager::RequestDecal (0x595744) fails to deduplicate
// pending jobs before they finish baking. In 1024-racer races that queues ~500 jobs and
// serializes ~31ms worker disk writes 1-at-a-time across 1,700+ frames (36s).
// Fix (100% lossless — every car keeps its exact decal):
//  1. Run up to 6 distinct-file decal worker jobs in parallel across CPU cores while GPU bakes.
//  2. Whenever a decal finishes baking, immediately share its Texture SharedPtr with all
//     remaining queued duplicates of the same key and pop them without re-baking.
static inline bool is_large_race();
static void hook_LoadingDecalStep(void* dm) {
    if (!dm || !orig_DecalStep) return;
    int q0 = decal_queue_len(dm);
    if (q0 <= 1 || !is_large_race()) {
        orig_DecalStep(dm);
        return;
    }
    if (!g_decal_stats.initial_q) g_decal_stats.initial_q = (uint32_t)q0;
    ++g_decal_stats.frames;

    static constexpr int MAX_INFLIGHT_CAP = 12;
    int max_inflight = ecfg_snapshot().decal_max_inflight;
    if (max_inflight < 1) max_inflight = 1;
    if (max_inflight > MAX_INFLIGHT_CAP) max_inflight = MAX_INFLIGHT_CAP;
    const uint64_t frame_start = mono_us();

    while (mono_us() - frame_start < 80000ULL) {
        int n = decal_queue_len(dm);
        if (n <= 0) break;
        auto* q = (a8hud::SharedPtr*)(*(uintptr_t*)((char*)dm + 0x28));

        // 1. Harvest any finished state==1 (or state==2) worker job first
        int ready_idx = -1;
        int inflight_cnt = 0;
        uint64_t inflight_keys[MAX_INFLIGHT_CAP];
        void*    inflight_files[MAX_INFLIGHT_CAP];

        for (int i = 0; i < n; ++i) {
            void* job = q[i].px;
            if (!job) continue;
            int32_t st = *(int32_t*)((char*)job + 0x48);
            if (st == 2 || (st == 1 && decal_worker_done(job))) {
                ready_idx = i;
                break;
            }
            if (st == 1 && inflight_cnt < max_inflight) {
                inflight_keys[inflight_cnt]  = decal_key_id(job);
                inflight_files[inflight_cnt] = decal_filename_ptr(dm, job);
                ++inflight_cnt;
            }
        }

        if (ready_idx >= 0) {
            decal_swap_slots(q, 0, ready_idx);
            void* fin_job = q[0].px;
            uint64_t fin_key = decal_key_id(fin_job);
            uint64_t s0 = mono_us();
            orig_DecalStep(dm);
            g_decal_stats.work_us += (mono_us() - s0);
            ++g_decal_stats.calls;
            if (fin_job && *(int32_t*)((char*)fin_job + 0x48) == 3) {
                ++g_decal_stats.baked;
                decal_dedup_finished(dm, fin_key, (char*)fin_job + 0x28);
            }
            continue;
        }

        // 2. Launch another GPU bake -> worker task in parallel if < MAX_INFLIGHT busy
        //    and key + cache filename do not collide with any currently in-flight job.
        int launch_idx = -1;
        if (inflight_cnt < max_inflight) {
            for (int i = 0; i < n; ++i) {
                void* job = q[i].px;
                if (!job || *(int32_t*)((char*)job + 0x48) != 0) continue;
                uint64_t k = decal_key_id(job);
                void*    f = decal_filename_ptr(dm, job);
                bool conflict = false;
                for (int c = 0; c < inflight_cnt; ++c) {
                    if ((k && k == inflight_keys[c]) || (f && f == inflight_files[c])) {
                        conflict = true;
                        break;
                    }
                }
                if (!conflict) {
                    launch_idx = i;
                    break;
                }
            }
        }

        if (launch_idx >= 0) {
            decal_swap_slots(q, 0, launch_idx);
            void* job = q[0].px;
            uint64_t s0 = mono_us();
            orig_DecalStep(dm);
            g_decal_stats.work_us += (mono_us() - s0);
            ++g_decal_stats.calls;
            int new_inflight = inflight_cnt + 1;
            if ((uint32_t)new_inflight > g_decal_stats.max_inflight) {
                g_decal_stats.max_inflight = (uint32_t)new_inflight;
            }
            if (job && *(int32_t*)((char*)job + 0x48) == 3) {
                ++g_decal_stats.baked;
                decal_dedup_finished(dm, decal_key_id(job), (char*)job + 0x28);
            }
            continue;
        }

        // 3. All active slots busy (or remaining jobs share a key with an in-flight job):
        //    short yield for background encoders to finish.
        if (inflight_cnt > 0) {
            uint64_t w0 = mono_us();
            usleep(150);
            g_decal_stats.wait_us += (mono_us() - w0);
        } else {
            break;
        }
    }
}

static int g_race_ai_decals = 0;
static int g_race_ai_decals_capped = 0;
static thread_local int g_creating_ai_idx = -1;

static void hook_GSLoadingUpdate(void* self) {
    if (!self || !orig_GSLoadingUpdate) return;
    int st_before = *(int32_t*)((char*)self + 0x280);
    g_cur_load_state = st_before;
    uint64_t t0 = mono_us();
    orig_GSLoadingUpdate(self);
    uint64_t t1 = mono_us();
    int st_after = *(int32_t*)((char*)self + 0x280);
    g_cur_load_state = st_after;

    // GS_Loading state 4 destroys the previous race's GameLevel/Track/CarData/DecalManager
    // AFTER state 3 already ran TextureLoader::Unload. Purge freed textures & Scudo heap pages
    // immediately after state 4 (and trim heap again after state 7 track unload) so memory
    // never accumulates across races!
    if (st_before == 4 && st_after != 4) {
        purge_cross_race_memory("s4");
    } else if (st_before == 7 && st_after != 7) {
        (void)mallopt(-101, 0);
    }

    if (st_before >= 0 && st_before < NUM_LOAD_STATES) {
        auto& p = g_lstate[st_before];
        if (!p.calls) p.first_us = t0;
        p.calls++;
        p.cpu_us += (t1 - t0);
        p.last_us = t1;
        p.tex_end = pending_textures();
        p.prog_end = *(int32_t*)((char*)self + 0x284);
    }
    if (!g_lstate_dumped && st_before >= 16 && (st_after < 0 || st_after >= NUM_LOAD_STATES)) {
        g_lstate_dumped = true;
        dump_load_states("done");
        if (g_decal_stats.calls || g_race_ai_decals || g_race_ai_decals_capped) {
            ENG_DIAG("DecalDrain initQ=%u baked=%u deduped=%u frames=%u maxInflight=%u calls=%u work=%.1fms wait=%.1fms aiDecals=%d capped=%d",
                     g_decal_stats.initial_q, g_decal_stats.baked, g_decal_stats.deduped,
                     g_decal_stats.frames, g_decal_stats.max_inflight, g_decal_stats.calls,
                     g_decal_stats.work_us * 0.001, g_decal_stats.wait_us * 0.001,
                     g_race_ai_decals, g_race_ai_decals_capped);
        }
    }
}

static inline int find_by_racer(const void* racer);
static void timed_widget(void* record, uint32_t mode, uint32_t special, void* info) {
    if (!g_load.launch || g_load.go) return a8hud::build_widget(record, mode, special, info);
    if (g_active_quickrace && g_race_cfg.racers > ecfg_snapshot().large_race_threshold && record && *(void**)record != g_player_racer &&
        find_by_racer(*(void**)record) >= 0 && a8hud::defer_widget((char*)record, mode, special, info)) return;
    uint64_t start = mono_us();
    a8hud::build_widget(record, mode, special, info);
    g_load.widgets_us += mono_us() - start;
    ++g_load.widgets;
}

static void report_load() {
    auto& t = g_load;
    if (!t.go || !t.first_render || !t.first_update || !t.exit) return;
    if (!g_lstate_dumped) {
        g_lstate_dumped = true;
        dump_load_states("go");
    }
    ENG_DIAG("Load1024 launchToSetup=%.1fms SetupRace=%.1fms CreateAIRacer(n=%u total=%.1fms max=%.2fms) "
             "exitToUpdate=%.1fms exitToRender=%.1fms exitToGO=%.1fms HUDwidgets(n=%u total=%.1fms) vmas=%d "
             "rss=%dMB tex=%d mdl=%d mhz=%d texPending(exit/update/render/go)=%d/%d/%d/%d texLod=0 deferred=%u built=%u",
             (t.setup-t.launch)*.001, (t.exit-t.setup)*.001, t.ai, t.ai_total*.001, t.ai_max*.001,
             (t.first_update-t.exit)*.001, (t.first_render-t.exit)*.001, (t.go-t.exit)*.001,
             t.widgets, t.widgets_us*.001, t.vmas,
             read_rss_mb(), count_loaded_textures(), count_loaded_models(), read_prime_mhz(),
             t.exit_queue, t.update_queue, t.render_queue, t.go_queue,
             a8hud::deferred, a8hud::materialized);
    t = {};
}

static void reset_race_state(bool restart = false) {
    ++g_roster_epoch;
    if (!restart) a8hud::reset_widgets();
    a8cheat::reset(restart);
    g_load = {};
    g_load.setup_state = -1;
    memset(g_lstate, 0, sizeof(g_lstate));
    g_decal_stats    = {};
    g_race_ai_decals = 0;
    g_race_ai_decals_capped = 0;
    g_cur_load_state = -1;
    g_lstate_dumped  = false;
    g_width = {};
    reset_probes();
    reset_ground_probes();
    reset_fork_routing();
    reset_traffic_state();
    a8audit::reset_gt();
    a8car::reset();
    a8range::clear();
    a8hud::reset_markers();
    g_focused_racer = nullptr;
    if (!restart) {
        g_active_quickrace = false;
        g_player_racer = nullptr;
        g_native_grid_spots = 8;
        g_cur_race_mode = -1;
        g_tkd_victim_limit = 6;
        g_tkd_zero_victims = false;
        g_tkd_victims_spawned = 0;
    }
    g_dir_norm_tick = g_dir_norm_dt = g_dir_elim_tick = g_dir_elim_dt = 0;
    g_dir_inf_tick = g_dir_inf_dt = g_dir_tkd_tick = g_dir_tkd_dt = 0;
    g_rail_owner = nullptr;
    g_in_queue = g_rendered = 0;
    g_queue_active = false;
    g_last_vis_cnt = g_last_far_cnt = g_last_lod1_cnt = g_last_lod2_cnt = g_last_lodlow_cnt = 0;
    g_last_fade_cnt = g_last_traf_fade_cnt = g_last_bike_culled = 0;
    g_fade_ref_racer = nullptr;
    g_fade_ref_valid = false;
    g_fade_ref_prev_valid = false;
    g_fade_ref_has_dir = false;
    g_fade_ref_spd_mps = 0.0f;
    g_fade_speed_scale = 1.0f;
    g_fade_lead_m      = 0.0f;
    g_fade_cam_back_m  = 0.0f;
    g_fade_last_ms = 0;
    memset(g_traf_fade_tab, 0, sizeof(g_traf_fade_tab));
    memset(g_small_fade_tab, 0, sizeof(g_small_fade_tab));
    memset(g_lods, 0, sizeof(g_lods));
    g_race_started     = false;
    g_player_finished  = false;
    g_race_elapsed_ms  = 0;
    g_sim_tick         = 0;
    g_last_overtake_tick = 0;
    g_last_gm310_tick    = 0;
    g_last_gm328_tick    = 0;
    g_tele_sim_ticks     = 0;
    g_player_prev_rank   = 0;
    g_hud_text_stamp   = 0;
    g_spawned_ai_total = 0;
    g_ai_count         = 0;
    g_rail_override    = 0;
    g_last_frame_ms    = 0;
    refresh_game_settings();
    g_ema_frame_ms     = 16.6f;
    g_adaptive_max_vis = (float)g_frame_ecfg.max_vis_cars;
    g_tele_last_ms     = 0;
    g_tele_frames      = 0;
    memset(g_last_sec_cand, 0, sizeof(g_last_sec_cand));
    memset(g_last_sec_sel, 0, sizeof(g_last_sec_sel));
    g_reparked = g_max_sim_dt = g_infections = g_rail_overloads = g_native_overloads = 0;
    g_elim_phys_blocked = g_elim_ghost_cleaned = 0;
    g_inf_swap_tick = g_inf_swaps_this_tick = g_inf_vis_swaps = g_inf_vis_defers = 0;
    g_prof_gm_us       = 0;
    g_prof_gmr_us      = 0;
    g_prof_sched_us    = 0;
    g_prof_ai_us       = 0;
    g_prof_tpos_us     = 0;
    g_prof_bullet_us   = 0;
    g_prof_frust_us    = 0;
    g_prof_qtot_us     = 0;
    g_prof_rend_us     = 0;
    g_prof_tween_us    = 0;
    g_prof_light_us    = 0;
    g_prof_rpass_us    = 0;
    g_prof_rflush_us   = 0;
    g_prof_rpcull_us   = 0;
    g_prof_sort_us     = 0;
    g_last_rp_objs     = 0;
    g_last_rp_kept     = 0;
    g_prof_glrend_us   = 0;
    g_minimap_last_gmr     = nullptr;
    g_gmr_cnt_tick         = 0;
    g_track_bounds         = {};
    if (!restart) g_minimap_vp = {};
    else          g_minimap_vp.last_pct = -1;
    g_minimap_zoom         = 1.0f;
    g_minimap_was_overview = false;
    g_prof_upd_us      = 0;
    g_prof_visupd_us   = 0;
    g_prof_u_vis_us    = 0;
    g_prof_u_f8_us     = 0;
    g_prof_u_e0_us     = 0;
    g_prof_u_fx_us     = 0;
    g_prof_u_post_us   = 0;
    g_submesh_audit_done = false;
    g_post_audit_done    = false;
    g_last_ent_count   = 0;
    g_last_traf_live   = 0;
    g_last_traf_phys   = 0;
    g_last_traf_cap    = 0;
    memset(g_last_gl_flags, 0, sizeof(g_last_gl_flags));
    a8hud::reset_rank_cache(nullptr);
    memset(g_ctrl_keys, 0, sizeof(g_ctrl_keys));
    memset(g_ctrl_vals, 0xff, sizeof(g_ctrl_vals));
    memset(g_racer_keys, 0, sizeof(g_racer_keys));
    memset(g_racer_vals, 0xff, sizeof(g_racer_vals));
    memset(g_veh_keys, 0, sizeof(g_veh_keys));
    memset(g_veh_vals, 0xff, sizeof(g_veh_vals));
    g_render_level = nullptr;
    g_frame_queued = g_reduce_road = g_reduce_para = g_reduce_shadow = false;
    g_was_paused = false;
    g_upd_since_render = g_upd_ticks = g_upd_skipped = 0;
    g_upd_frame_us = 0;
    g_last_native_overload_ms = 0;
    memset(g_live_ent_keys, 0, sizeof(g_live_ent_keys));
    memset(g_live_ent_stamps, 0, sizeof(g_live_ent_stamps));
    g_live_ent_stamp = 0;
    memset(g_blink_tab, 0, sizeof(g_blink_tab));
    g_hud_state3_ms  = 0;
    g_hud_last_state = -1;
    g_hud_auto_shown = false;
    g_ai_name_refill_wave = 0;
}

static void on_quickrace_launched(const RaceTweaksConfig& snap, int32_t mode = -1, int32_t tkd_victims = -1) {
    reset_race_state();
    a8diag::start();
    g_race_cfg = snap;
    g_cur_race_mode = mode;
    if (mode == 2 && tkd_victims >= 0) {
        g_tkd_zero_victims = (tkd_victims == 0);
        g_tkd_victim_limit = (tkd_victims <= 0) ? 0 : (tkd_victims > 64 ? 64 : tkd_victims);
    } else {
        g_tkd_zero_victims = false;
        g_tkd_victim_limit = 6;
    }
    g_active_quickrace = true;
    refresh_large_flag();
    if (snap.racers > g_frame_ecfg.large_race_threshold) {
        uint64_t now = mono_us();
        g_load.launch = g_quickrace_select && now - g_quickrace_select < 120000000ULL
                      ? g_quickrace_select : now;
    }
    g_quickrace_select = 0;
}

// JNI has already published g_ecfg. Consume it at the next GT boundary.
static void on_engine_config_updated() { /* refresh_game_settings reads the next snapshot */ }

static inline uint32_t effective_hidden_rail_div(const AiSlot& a, const EngineConfig& ec, bool allow_far_boost) {
    if (ec.hidden_rail_div <= 1) return 1u;
    uint32_t div = (uint32_t)ec.hidden_rail_div;
    if (allow_far_boost && a.dist2 > 300.0f * 300.0f && div < 32u) div *= 2u;
    if (g_ai_count > 2048) {
        uint32_t scale = (uint32_t)((g_ai_count + 2047) / 2048);
        if (scale > 4u) scale = 4u;
        uint32_t scaled = div * scale;
        if (scaled > 128u) scaled = 128u;
        div = scaled;
    }
    return div;
}

static inline uint32_t visible_rail_div(const AiSlot& a, const EngineConfig& ec) {
    if (ec.vis_rail_div <= 1 || !a.want_rail) return 1u;
    float far_d = (float)ec.vis_rail_far_m;
    if (g_last_vis_cnt > 2048) {
        float cap_d = a8fc::is_freecam_enabled() ? 40.0f : 65.0f;
        if (far_d > cap_d) far_d = fmaxf(cap_d, far_d * 0.45f);
    }
    if (far_d > 0.0f && a.dist2 < far_d * far_d) return 1u;
    uint32_t div = (uint32_t)ec.vis_rail_div;
    if (far_d > 0.0f) {
        const float ultra_d = far_d * 3.0f;
        if (a.dist2 >= ultra_d * ultra_d) {
            div *= 2u;
        }
    }
    if (g_last_vis_cnt > 1024) {
        uint32_t crowd = (uint32_t)((g_last_vis_cnt + 1023) / 1024);
        if (crowd > 6u) crowd = 6u;
        div *= crowd;
        if (div > 24u) div = 24u;
    } else if (div > 16u) {
        div = 16u;
    }
    return div;
}

static inline bool is_large_race() {
    return __atomic_load_n(&g_large_snapshot, __ATOMIC_RELAXED);
}

static inline int find_by_racer(const void* racer) {
    if (!racer) return -1;
    uint32_t h = ptr_hash(racer);
    for (uint32_t step = 0; step < HASH_CAP; ++step) {
        uint32_t slot = (h + step) & (HASH_CAP - 1);
        const void* k = g_racer_keys[slot];
        if (k == racer) {
            int idx = g_racer_vals[slot];
            return idx >= 0 && idx < g_ai_count && g_ai[idx].racer == racer ? idx : -1;
        }
        if (k == nullptr) return -1;
    }
    return -1;
}

static inline void index_racer(void* racer, int idx) {
    if (!racer || idx < 0) return;
    uint32_t h = ptr_hash(racer);
    for (uint32_t step = 0; step < HASH_CAP; ++step) {
        uint32_t slot = (h + step) & (HASH_CAP - 1);
        if (g_racer_keys[slot] == nullptr || g_racer_keys[slot] == racer) {
            g_racer_keys[slot] = racer;
            g_racer_vals[slot] = (int32_t)idx;
            return;
        }
    }
}

static inline void index_veh(void* veh, int idx) {
    if (!veh || idx < 0) return;
    uint32_t h = ptr_hash(veh);
    for (uint32_t step = 0; step < HASH_CAP; ++step) {
        uint32_t slot = (h + step) & (HASH_CAP - 1);
        if (g_veh_keys[slot] == nullptr || g_veh_keys[slot] == veh) {
            g_veh_keys[slot] = veh;
            g_veh_vals[slot] = (int32_t)idx;
            return;
        }
    }
}

static inline int find_by_veh(const void* veh) {
    if (!veh) return -1;
    uint32_t h = ptr_hash(veh);
    for (uint32_t step = 0; step < HASH_CAP; ++step) {
        uint32_t slot = (h + step) & (HASH_CAP - 1);
        const void* k = g_veh_keys[slot];
        if (k == veh) {
            int idx = g_veh_vals[slot];
            if (idx >= 0 && idx < g_ai_count && g_ai[idx].racer &&
                *(void**)((char*)g_ai[idx].racer + 0x1b0) == veh) return idx;
            return -1;
        }
        if (k == nullptr) return -1;
    }
    return -1;
}

static void clear_detached_rail_flags() {
    for (int i = 0; i < g_ai_count; ++i) {
        auto& a = g_ai[i];
        if (!a.rail_detached) continue;
        if (a.racer) {
            char* veh = *(char**)((char*)a.racer + 0x1b0);
            if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
        }
        a.rail_detached = false;
    }
}

static bool protected_racer(const void* racer);

using FnVehSetBool = void(*)(void* veh, bool enable);
static FnVehSetBool orig_VehSetPhys = nullptr;
static FnVehSetBool orig_VehSetRailPhys = nullptr;

static inline bool racer_is_visible_entity(const void* racer) {
    return racer && ((*(const uint8_t*)((const char*)racer + 0x24)) & 0x08u) != 0;
}

static inline bool racer_is_physical(const void* racer) {
    if (!racer) return false;
    // Verified Vehicle::SetPhysicsEnabled (0x14c7e30) & SetRailPhysics (0x14c7efc):
    //   veh+0x1F0 == 1 && veh+0x1F7 == 0 -> dynamic solid body in Bullet.
    //   veh+0x1F0 == 0 && veh+0x1F7 == 0 -> physics disabled (e.g. hidden eliminated racer).
    //   veh+0x1F0 == 0 && veh+0x1F7 == 1 -> Rail Mode.
    const void* vehicle = *(const void* const*)((const char*)racer + 0x1b0);
    if (!vehicle) return false;
    return (*(const uint8_t*)((const char*)vehicle + 0x1f0)) != 0 &&
           (*(const uint8_t*)((const char*)vehicle + 0x1f7)) == 0;
}

static inline bool racer_is_invulnerable(void* racer) {
    if (!racer) return false;
    void** vt = *(void***)racer;
    if (!vt || !vt[0x4e8 / 8]) return false;
    return ((bool(*)(void*))vt[0x4e8 / 8])(racer);
}

static void racer_force_disable_physics(void* racer) {
    if (!racer) return;
    if (*(uint8_t*)((char*)racer + 0x235) != 0) {
        void** vt = *(void***)racer;
        if (vt) ((void(*)(void*, uint8_t))vt[0x560 / 8])(racer, 0);
    }
    char* veh = *(char**)((char*)racer + 0x1b0);
    if (veh) {
        if (*(uint8_t*)(veh + 0x1f0) != 0 && orig_VehSetPhys) {
            orig_VehSetPhys(veh, false);
        }
        *(uint8_t*)(veh + 0x1f7) = 0;
    }
}

// Keep Parked & Rail-Mode AI cars COMPLETELY detached from Bullet's broadphase!
// Vanilla Vehicle::SetRailPhysics(true) (0x14c7f64..0x14c7fcc) re-adds every Rail car back
// into Bullet as a kinematic body with mask=8 (track triggers/water/ice/splash zones), which
// causes 2,031 stacked/rail cars on Venice & Iceland to burn 32ms/tick (64ms/frame) inside Bullet!
static void hook_VehSetPhys(void* veh, bool enable) {
    if (veh && g_restart_block_non_grid_phys && enable) {
        int idx = find_by_veh(veh);
        if (idx >= 0 && g_ai[idx].ordinal > g_native_grid_spots) {
            return; // Never re-add 2,031 parked/rail cars into Bullet on 8 grid spots during Restart!
        }
    }
    if (veh && !g_in_restart && is_large_race()) {
        int idx = find_by_veh(veh);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            invalidate_visual(a);
            if (enable && (a.eliminated || (g_cur_race_mode == 1 && !racer_is_visible_entity(a.racer)))) {
                ++g_elim_phys_blocked;
                return;
            }
            if (enable && a.rail_detached) {
                a.rail_detached = false;
                // Clear f7 so orig_VehSetPhys takes the 0x14c7ec4 path and cleanly calls world->AddBody!
                *(uint8_t*)((char*)veh + 0x1f7) = 0;
            }
        }
    }
    orig_VehSetPhys(veh, enable);
}

static void hook_VehSetRailPhys(void* veh, bool is_rail) {
    if (veh && is_large_race() && !g_in_restart) {
        int idx = find_by_veh(veh);
        if (idx >= 0 && (racer_is_physical(g_ai[idx].racer) || !is_rail)) invalidate_visual(g_ai[idx]);
        if (g_frame_ecfg.detach_rail_bullet && idx >= 0 && !g_ai[idx].non_rail && !protected_racer(g_ai[idx].racer)) {
            auto& a = g_ai[idx];
            if (a.eliminated || (g_cur_race_mode == 1 && !racer_is_visible_entity(a.racer))) {
                if (*(uint8_t*)((char*)veh + 0x1f0) != 0) {
                    orig_VehSetPhys(veh, false);
                }
                *(uint8_t*)((char*)veh + 0x1f7) = 0;
                a.rail_detached = false;
                return;
            }
            if (is_rail) {
                // Ensure body is NOT in Bullet (if f0==1, remove via orig_VehSetPhys(false) first)
                if (*(uint8_t*)((char*)veh + 0x1f0) != 0) {
                    orig_VehSetPhys(veh, false);
                }
                *(uint8_t*)((char*)veh + 0x1f7) = 1;
                a.rail_detached = true;
                return;
            } else if (a.rail_detached) {
                // Already detached from Bullet; just clear flag without double-removing!
                *(uint8_t*)((char*)veh + 0x1f7) = 0;
                a.rail_detached = false;
                return;
            }
        }
    }
    orig_VehSetRailPhys(veh, is_rail);
}

static int register_racer_only(void* racer, bool is_parked, int ai_idx) {
    if (!racer || racer == g_player_racer) return -1;
    int existing = find_by_racer(racer);
    if (existing >= 0) return existing;
    if (g_ai_count >= MAX_TRACKED_AI) return -1;
    int idx = g_ai_count++;
    ++g_roster_epoch;
    auto& a = g_ai[idx];
    memset(&a, 0, sizeof(a));
    a.racer               = racer;
    a.is_bike             = (*(uintptr_t*)racer == g_base + 0x27e05f8) ? 1 : 0;
    a.dist2               = 1e9f;
    a.ordinal             = (uint16_t)(ai_idx + 1);
    a.wave = (uint16_t)(ai_idx / g_native_grid_spots);
    a.tier                = is_parked ? SimTier::Parked : SimTier::Physical;
    a.want_rail           = is_parked ? 1 : 0;
    a.selected_for_render = is_parked ? 0 : 1;
    a.visible_this_pass = true;
    a.ever_visible        = is_parked ? 0 : 1;
    a.allow_shadow        = is_parked ? 0 : 1;
    a.allow_refl          = (ai_idx < 8) ? 1 : 0;
    a.target_lod          = is_parked ? 5 : 1;
    // Multiplication by five permutes each block of nine without clustering.
    int lane = (ai_idx * 5 + 4) % 9;
    float jitter = (float)((a.ordinal * 2654435761u) >> 16) / 65535.f - .5f;
    a.lane_pref = (lane - 4) * .25f + jitter * .10f;
    index_racer(racer, idx);
    void* veh = *(void**)((char*)racer + 0x1b0);
    if (veh) index_veh(veh, idx);
    return idx;
}

static inline void* get_focused_racer() {
    void* gl = *(void**)(g_base + OFF_GLOBAL_GAMELEVEL);
    if (!gl) return nullptr;
    return ((void*(*)(void*))(g_base + OFF_GAMELEVEL_GET_FOCUSED))(gl);
}

static inline void refresh_focused_racer() {
    void* next = get_focused_racer();
    if (next != g_focused_racer) {
        int old = find_by_racer(g_focused_racer), current = find_by_racer(next);
        if (old >= 0) invalidate_visual(g_ai[old]);
        if (current >= 0) invalidate_visual(g_ai[current]);
        g_focused_racer = next;
    }
}

static inline bool protected_racer(const void* racer) {
    return !racer || racer == g_player_racer || racer == g_focused_racer;
}

static int managed_idx(void* racer) {
    return g_in_restart || protected_racer(racer) ? -1 : find_by_racer(racer);
}

static inline const Vec3f* entity_get_pos(void* entity) {
    if (!entity) return nullptr;
    void** vt = *(void***)entity;
    if (!vt) return nullptr;
    return ((const Vec3f*(*)(void*))vt[VT_ENTITY_GET_POS / 8])(entity);
}

static inline void racer_set_rail_physics(void* racer, bool off_bullet) {
    if (!racer) return;
    ((void(*)(void*, bool))(g_base + OFF_CAR_SET_RAIL_PHYSICS))(racer, off_bullet);
}

static inline bool racer_is_wrecked(void* racer) {
    if (!racer) return false;
    void** vt = *(void***)racer;
    if (!vt) return false;
    return ((bool(*)(void*))vt[VT_RACER_IS_WRECKED / 8])(racer);
}

static bool no_rail_vtable_controller(void* ctrl) {
    if (!ctrl || !*(uintptr_t**)ctrl) return false;
    uintptr_t fn = (*(uintptr_t**)ctrl)[0xe0 / 8] - g_base;
    return fn == 0x4760f4 || fn == 0x46dbe4 || fn == 0x46df34 || fn == 0x46e240;
}

static int find_or_link_ctrl(void* ctrl, void* racer) {
    if (!ctrl || g_in_restart || protected_racer(racer)) return -1;
    uint32_t slot = ptr_hash(ctrl);
    for (int step = 0; step < HASH_CAP; ++step, slot = (slot + 1) & (HASH_CAP - 1)) {
        if (g_ctrl_keys[slot] && g_ctrl_keys[slot] != ctrl) continue;
        int idx = g_ctrl_keys[slot] ? g_ctrl_vals[slot] : -1;
        if (idx < 0 || idx >= g_ai_count || g_ai[idx].racer != racer || g_ai[idx].ctrl != ctrl) {
            idx = find_by_racer(racer);
            if (idx < 0 || g_ai[idx].racer != racer) return -1;
            g_ctrl_keys[slot] = ctrl;
            g_ctrl_vals[slot] = (int32_t)idx;
            g_ai[idx].ctrl = ctrl;
        }
        return idx;
    }
    return -1;
}

// The native visibility loop pairs items and records by index (a68c58).
// Resolve the paired racer directly, without rebuilding a second item hash.
static bool hud_car_visible(void* racer) {
    if (!racer || racer == g_player_racer || g_in_restart) return false;
    int idx = find_by_racer(racer);
    if (idx < 0) return false;
    const auto& a = g_ai[idx];
    return a.racer == racer && a.selected_for_render && a.rendered && a.in_frustum &&
           a.tier != SimTier::Parked && a.tier != SimTier::Finished;
}

static inline Quat4f hud_quat_nlerp(const Quat4f& q1, const Quat4f& q2_in, float alpha) {
    Quat4f q2 = q2_in;
    float dot = q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
    if (dot < 0.0f) { q2.x = -q2.x; q2.y = -q2.y; q2.z = -q2.z; q2.w = -q2.w; }
    float inv = 1.0f - alpha;
    Quat4f r{q1.x * inv + q2.x * alpha, q1.y * inv + q2.y * alpha,
             q1.z * inv + q2.z * alpha, q1.w * inv + q2.w * alpha};
    float len = sqrtf(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    if (len > 1e-5f && isfinite(len)) {
        float s = 1.0f / len;
        return {r.x * s, r.y * s, r.z * s, r.w * s};
    }
    return q2_in;
}

// Computes 60Hz interpolated world pose for throttled distant AI (matches 3D model tween
// pixel-for-pixel, with 3D step-tween fallback for bikes & step-tick pre-xform frames).
static bool valid_pos(const Vec3f* p);
static inline bool get_interpolated_ai_pose(const AiSlot& a, Vec3f& out_pos, Quat4f* out_rot, bool* has_rot) {
    if (has_rot) *has_rot = false;
    if (a.tween_valid == 2 && a.tween_dur_ms > 0u && !a.rail_stepped) {
        int32_t el = (int32_t)(g_race_elapsed_ms - a.tween_step_ms);
        float alpha = (el <= 0) ? 0.0f
                    : ((uint32_t)el >= a.tween_dur_ms ? 1.0f : (float)el / (float)a.tween_dur_ms);
        out_pos = {
            a.tween_prev_pos.x + (a.tween_curr_pos.x - a.tween_prev_pos.x) * alpha,
            a.tween_prev_pos.y + (a.tween_curr_pos.y - a.tween_prev_pos.y) * alpha,
            a.tween_prev_pos.z + (a.tween_curr_pos.z - a.tween_prev_pos.z) * alpha
        };
        if (valid_pos(&out_pos)) {
            if (out_rot) {
                *out_rot = hud_quat_nlerp(a.tween_prev_rot, a.tween_curr_rot, alpha);
                if (has_rot) *has_rot = true;
            }
            return true;
        }
    }
    if (a.map_tween_valid == 2 && a.map_dur_ms > 0u) {
        int32_t el = (int32_t)(g_race_elapsed_ms - a.map_step_ms);
        float alpha = (el <= 0) ? 0.0f
                    : ((uint32_t)el >= a.map_dur_ms ? 1.0f : (float)el / (float)a.map_dur_ms);
        out_pos = {
            a.map_prev_pos.x + (a.map_curr_pos.x - a.map_prev_pos.x) * alpha,
            a.map_prev_pos.y + (a.map_curr_pos.y - a.map_prev_pos.y) * alpha,
            a.map_prev_pos.z + (a.map_curr_pos.z - a.map_prev_pos.z) * alpha
        };
        if (valid_pos(&out_pos)) return true;
    }
    return false;
}

// Called from hook_DrawFlying right before rendering overhead markers so every drawn
// marker is locked to the exact 60Hz interpolated 3D position after GameLevel::Render.
static void hud_sync_marker_pose(void* racer, char* item) {
    if (!racer || !item || g_in_restart) return;
    int idx = find_by_racer(racer);
    if (idx < 0) return;
    Vec3f pos{};
    Quat4f rot{};
    bool has_rot = false;
    if (get_interpolated_ai_pose(g_ai[idx], pos, &rot, &has_rot)) {
        memcpy(item, &pos, 12);
        if (has_rot) memcpy(item + 0x0c, &rot, 16);
    }
}

// ============================================================================
// Hook 1: RaceSetupSP::CreateAIRacer (0x00B05350) — VERIFIED 7-REG-ARG ABI!
//  Dispatches BOTH Cars (0x00B04328) & Motorbikes (0x00B03DE4) for AI ONLY.
// Preserve all car models and texLod=0. Limit only expensive optional effects.
// ============================================================================
// ============================================================================
// Hook 0b: AiVehiclePool::Populate (0x00546BF4) — AI Vehicle Type Filter
//  mode 0 = All (vanilla), 1 = Cars Only (GetVehicleType != 1), 2 = Bikes Only (== 1).
//  When a bucket has 0 matching vehicles (e.g. Bikes Only in an S-class car race),
//  fills in-place from global VehicleManager (+0x08..+0x10) so all-bikes stress
//  tests work across EVERY class & race mode with zero heap allocator mismatch!
// ============================================================================
using FnAiPoolPopulate = void(*)(void* pool, void* filter, void* ranksVec, uint32_t flag, void* customList);
static FnAiPoolPopulate orig_AiPoolPopulate = nullptr;

static size_t collect_global_vehicles_by_type(uint32_t want_type, void** out, size_t max_out) {
    if (!out || max_out == 0u || !g_base) return 0u;
    void* vmgr = *(void**)(g_base + OFF_GLOBAL_VEH_MGR);
    if (!vmgr) return 0u;
    void** vbeg = *(void***)((char*)vmgr + 0x08);
    void** vend = *(void***)((char*)vmgr + 0x10);
    if (!vbeg || !vend || vend <= vbeg) return 0u;
    size_t total = (size_t)(vend - vbeg);
    if (total > 4096u) total = 4096u;
    auto fn_get_type = (uint32_t(*)(void*))(g_base + OFF_VEH_DEF_GET_TYPE);
    size_t cnt = 0u;
    for (size_t i = 0; i < total && cnt < max_out; ++i) {
        void* v = vbeg[i];
        if (!v || !*(void***)v) continue;
        auto fn_enabled = (bool(*)(void*))(*(void***)v)[0x200 / 8];
        if (fn_enabled && !fn_enabled(v)) continue;
        uint32_t vt = fn_get_type(v);
        bool match = (want_type == 1u) ? (vt == 1u) : (vt == 0u);
        if (match) out[cnt++] = v;
    }
    return cnt;
}

static void hook_AiPoolPopulate(void* pool, void* filter, void* ranksVec, uint32_t flag, void* customList) {
    orig_AiPoolPopulate(pool, filter, ranksVec, flag, customList);
    int32_t mode = ecfg_snapshot().ai_vehicle_type;
    if (!pool || (mode != 1 && mode != 2)) return;

    char* beg = *(char**)((char*)pool + 0x00);
    char* end = *(char**)((char*)pool + 0x08);
    if (!beg || !end || end <= beg) return;
    uintptr_t bytes = (uintptr_t)(end - beg);
    if ((bytes % 0x28u) != 0 || bytes > 4096u * 0x28u) return;

    auto fn_get_type = (uint32_t(*)(void*))(g_base + OFF_VEH_DEF_GET_TYPE);
    const uint32_t want_type = (mode == 2) ? 1u : 0u;
    void* fallback_list[256];
    size_t fallback_cnt = 0u;
    bool fallback_loaded = false;
    size_t removed_total = 0, kept_total = 0, fallback_buckets = 0;

    for (char* b = beg; b < end; b += 0x28) {
        void** cbeg = *(void***)(b + 0x10);
        void** cend = *(void***)(b + 0x18);
        void** ccap = *(void***)(b + 0x20);
        if (!cbeg || !cend || cend <= cbeg) continue;
        size_t n = (size_t)(cend - cbeg);
        size_t cap = (ccap && ccap >= cend) ? (size_t)(ccap - cbeg) : n;
        if (n > 4096u || cap == 0u) continue;

        size_t match_cnt = 0;
        for (size_t i = 0; i < n; ++i) {
            if (cbeg[i] && (fn_get_type(cbeg[i]) == want_type)) ++match_cnt;
        }
        if (match_cnt == 0u) {
            if (!fallback_loaded) {
                fallback_cnt = collect_global_vehicles_by_type(want_type, fallback_list, 256u);
                fallback_loaded = true;
            }
            if (fallback_cnt == 0u) continue;
            size_t fill = (fallback_cnt < cap) ? fallback_cnt : cap;
            for (size_t i = 0; i < fill; ++i) cbeg[i] = fallback_list[i];
            *(void***)(b + 0x18) = cbeg + fill;
            *(size_t*)(b + 0x08) = 0;
            ++fallback_buckets;
            kept_total += fill;
            continue;
        }
        if (match_cnt < n) {
            size_t w = 0;
            for (size_t i = 0; i < n; ++i) {
                if (cbeg[i] && (fn_get_type(cbeg[i]) == want_type)) {
                    cbeg[w++] = cbeg[i];
                }
            }
            *(void***)(b + 0x18) = cbeg + w;
            *(size_t*)(b + 0x08) = 0;
            removed_total += (n - w);
            kept_total    += w;
        } else {
            kept_total += n;
        }
    }
    ENG_LOGI("AiVehicleType filter mode=%d: kept=%zu removed=%zu fallbackBuckets=%zu(pool=%zu)",
             mode, kept_total, removed_total, fallback_buckets, fallback_cnt);
}

using FnCreateAIRacer = void*(*)(
    void* self, void* a1, void* a2, void* a3, void* a4, void* a5, void* a6);
static FnCreateAIRacer orig_CreateAIRacer = nullptr;

static void* hook_CreateAIRacer(
    void* self, void* a1, void* a2, void* a3, void* a4, void* a5, void* a6) {

    const bool is_tkd_victim = g_in_tkd_create_victims;
    const int ai_idx = is_tkd_victim ? g_tkd_victims_spawned : g_spawned_ai_total;
    const EngineConfig ec = ecfg_snapshot();
    const int target_racers = g_active_quickrace ? g_race_cfg.racers : 0;
    const bool large = is_tkd_victim ? (g_tkd_victim_limit > 8)
                                     : ((target_racers > ec.large_race_threshold) || (ai_idx >= ec.large_race_threshold));

    uint8_t* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    uint8_t* gl  = *(uint8_t**)(g_base + OFF_GLOBAL_GAMELEVEL);

    uint8_t sv_highPoly = 1, sv_trail = 1, sv_skid = 1, sv_part = 1, sv_lights = 1;
    uint8_t sv_roadRefl = 1;
    bool did_gfx = false, did_gl = false;

    if (large) {
        if (gfx) {
            sv_highPoly = gfx[0x2d3];
            sv_trail    = gfx[0x2dd];
            sv_skid     = gfx[0x2c0];
            sv_part     = gfx[0x2b2];
            sv_lights   = gfx[0x2bc];
            did_gfx = true;

            // Keep first 31 AI (or 24 victims) at native high-poly; ModelLow beyond (never touches track/player!)
            if (ai_idx >= (is_tkd_victim ? 24 : ec.high_poly_ai_limit)) {
                gfx[0x2d3] = 0;
            }
            if (ai_idx >= 12) {
                gfx[0x2dd] = 0; // BackTrails
                gfx[0x2c0] = 0; // SkidMarks
                gfx[0x2b2] = 0; // CarParticles
                gfx[0x2bc] = 0; // CarLights glow VBOs
            }
        }
        if (gl && ai_idx >= 8) {
            sv_roadRefl = gl[0x630];
            gl[0x630] = 0; // Skip excess AI ReflectedModel loading (restored immediately before return!)
            did_gl = true;
        }
    }

    uint64_t start = (!is_tkd_victim && g_in_setup_init) ? mono_us() : 0;
    int prev_creating = g_creating_ai_idx;
    g_creating_ai_idx = ai_idx;
    void* racer = orig_CreateAIRacer(self, a1, a2, a3, a4, a5, a6);
    g_creating_ai_idx = prev_creating;
    if (start) {
        uint64_t cost = mono_us() - start;
        ++g_load.ai;
        g_load.ai_total += cost;
        if (cost > g_load.ai_max) g_load.ai_max = cost;
    }

    if (did_gl)  gl[0x630] = sv_roadRefl;
    if (did_gfx) {
        gfx[0x2d3] = sv_highPoly;
        gfx[0x2dd] = sv_trail;
        gfx[0x2c0] = sv_skid;
        gfx[0x2b2] = sv_part;
        gfx[0x2bc] = sv_lights;
    }

    if (racer && is_tkd_victim) {
        // Victims are owned by GameModeTakedownSP (red-dot team=3, hidden pool, respawn ahead).
        // Never park or rail-hijack them via g_ai[].
        ++g_tkd_victims_spawned;
        return racer;
    }

    if (racer && !g_in_restart && racer != g_player_racer) {
        refresh_focused_racer();
        ++g_spawned_ai_total;
        if (g_spawned_ai_total == g_frame_ecfg.large_race_threshold+1) refresh_large_flag();
        bool park = large && ai_idx >= g_native_grid_spots && !protected_racer(racer);
        int idx = register_racer_only(racer, park, ai_idx);
        if (idx >= 0 && park) racer_set_rail_physics(racer, true);
    }
    return racer;
}

static void (*orig_VisSoundBank)(void*, bool);

static void hook_VisSoundBank(void* visual, bool player_bank) {
    auto* vis = (uint8_t*)visual;
    void* racer = *(void**)(vis + 0x1c8);
    if (vis[0xe8] && (is_large_race() || (g_active_quickrace && g_race_cfg.racers > 8) ||
                      (g_in_tkd_create_victims && g_tkd_victim_limit > 8)) &&
        racer != g_player_racer) {
        int snd_lim = ecfg_snapshot().sound_ai_limit;
        int idx = find_by_racer(racer);
        if (idx >= 0 ? g_ai[idx].ordinal > snd_lim : g_creating_ai_idx >= snd_lim) {
            void*& delegate = *(void**)(vis + 0xd0);
            if (delegate) {
                ((void(*)(void*))(*(void***)delegate)[0x28 / 8])(delegate);
                delegate = nullptr;
            }
            return;
        }
    }
    orig_VisSoundBank(visual, player_bank);
}

// ============================================================================
// Hook 1b: CarVisualImpl::SetDecal (0x0043FA64)
//  DecalManager only has 32 disk-cache filename slots (0x28E7260[0..31], maxCached=27).
//  In large races (>24 racers) or large Takedown victim pools, allow Player + up to 26 AI
//  decals (strictly <= 27) so every active decal gets its own non-colliding file slot.
// ============================================================================
using FnCarVisSetDecal = void(*)(void* self, uint64_t paint_info, const void* decal_name);
static FnCarVisSetDecal orig_CarVisSetDecal = nullptr;

static void hook_CarVisSetDecal(void* self, uint64_t paint_info, const void* decal_name) {
    if (self && g_race_started && is_large_race()) {
        int i = find_by_racer(a8audit::at<void*>(self,0x1c8));
        if (i >= 0) invalidate_visual(g_ai[i]);
    }
    if (g_creating_ai_idx >= 0 && (is_large_race() || (g_in_tkd_create_victims && g_tkd_victim_limit > 24)) &&
        decal_name && *(void* const*)decal_name != nullptr) {
        if (g_race_ai_decals >= ecfg_snapshot().decal_ai_limit) {
            ++g_race_ai_decals_capped;
            static void* const kEmptyJetStr = nullptr;
            orig_CarVisSetDecal(self, paint_info, &kEmptyJetStr);
            return;
        }
        ++g_race_ai_decals;
    }
    orig_CarVisSetDecal(self, paint_info, decal_name);
}

// ============================================================================
// Hook 2: RaceSetupSP::StopRace (0x00B02AA8, vt+0x98) & Release (0x00AFF544, vt+0x28)
//  IMPORTANT: 0x00B02AA8 (vt+0x98) is called BEFORE GameLevel::Restart on in-race Restart
//  (it only stops the ghost/recorder/timer — all 2,048 racers stay alive for Restart!).
//  NEVER reset 1024-engine or HUD widget state inside 0x00B02AA8! Only real teardown
//  (RaceSetupSP::Release vt+0x28 = 0x00AFF544 or return to GarageScene) clears state.
// ============================================================================
using FnShutdown = void(*)(void* self);
static FnShutdown orig_Shutdown = nullptr;
static FnShutdown orig_RaceSetupRelease = nullptr;

static void hook_Shutdown(void* self) {
    ENG_DIAG("RaceSetupSP::StopRace(0xb02aa8) called (preserving %d AI for potential Restart)", g_spawned_ai_total);
    orig_Shutdown(self);
}

static void hook_RaceSetupRelease(void* self) {
    ++g_roster_epoch;
    clear_detached_rail_flags();
    if (!g_in_restart && (g_spawned_ai_total > 0 || g_active_quickrace)) {
        ENG_DIAG("RaceSetupSP::Release -> clearing 1024-racer engine state (was %d AI)", g_spawned_ai_total);
        reset_race_state();
    }
    orig_RaceSetupRelease(self);
}

using FnEliminateRacer = void(*)(void* gm, void* info, uint8_t is_elim, uint8_t flag3);
static FnEliminateRacer orig_EliminateRacer = nullptr;

// GameModeEliminationSP::EliminateRacer (0x00A49C44):
//  In vanilla A8++, AiInputController::Update (0x46A858) invokes UpdateRailMode BEFORE
//  checking ctrl->m_enabled (ctrl+0x98). When a Rail-Mode car is eliminated and wrecked,
//  UpdateRailMode exits Rail Mode -> calls vt[+0x5E0] (which clears m_wrecked via Wreck(0))
//  and re-adds the car into Bullet, then puts it back on Rail Mode as a zombie; 5s later
//  GameModeEliminationSP hides it (racer+0x24 bit3=0), and when the player later approaches
//  the invisible zombie, UpdateRailMode exits Rail Mode AGAIN and drops an invisible,
//  handbraked Bullet rigid body permanently onto the road!
static void hook_EliminateRacer(void* gm, void* info, uint8_t is_elim, uint8_t flag3) {
    void* racer = info ? *(void**)info : nullptr;
    void* ctrl  = info ? *(void**)((char*)info + 0x08) : nullptr;
    bool is_ai_elim = !g_in_restart && (is_elim & 1u) != 0 && racer && !protected_racer(racer);
    bool was_phys   = is_ai_elim && racer_is_physical(racer);

    if (is_ai_elim) {
        if (ctrl) *(float*)((char*)ctrl + 0x218) = 0.0f;
        if (is_large_race()) {
            int idx = find_by_racer(racer);
            if (idx >= 0) {
                auto& a = g_ai[idx];
                invalidate_visual(a);
                a.eliminated = 1;
                a.want_rail  = 0;
                if (!was_phys) {
                    if (a.rail_detached) {
                        char* veh = *(char**)((char*)racer + 0x1b0);
                        if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
                        a.rail_detached = false;
                    }
                    a.tier                = SimTier::Finished;
                    a.selected_for_render = 0;
                    a.ever_visible        = 0;
                }
            }
        }
    }

    orig_EliminateRacer(gm, info, is_elim, flag3);

    if (is_ai_elim) {
        if (ctrl) *(float*)((char*)ctrl + 0x218) = 0.0f;
        if (!was_phys) {
            racer_force_disable_physics(racer);
        }
    }
}

using FnRemoveRacer = void(*)(void* self, void* racer);
static FnRemoveRacer orig_RemoveRacer = nullptr;

static void hook_RemoveRacer(void* self, void* racer) {
    ++g_roster_epoch;
    if (!g_in_restart && is_large_race() && racer) {
        int idx = find_by_racer(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (a.rail_detached) {
                char* veh = *(char**)((char*)racer + 0x1b0);
                if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
                a.rail_detached = false;
            }
            a.tier                = SimTier::Finished;
            a.want_rail = 0;
            a.selected_for_render = 0;
            a.ever_visible        = 0;
            invalidate_visual(a);
            a.instanced_last = false;
            a.racer               = nullptr;
            a.ctrl                = nullptr;
            a.vis_cached          = nullptr;
        }
    }
    orig_RemoveRacer(self, racer);
}

// ============================================================================
// Hook 3: AiDirectorBase::AddRacerForInteraction (0x00465C04) / Remove (0x00465C6C) / SetPlayerFinished (0x00465BD0)
//  - Capping interaction list at 24 racers kills the 60s O(N^2) loading freeze AND O(N^2) avoidance CPU!
// ============================================================================
using FnDirRacer = void(*)(void* self, const void* racer);
static FnDirRacer orig_AddInteract = nullptr;
static FnDirRacer orig_RemInteract = nullptr;

static void hook_AddRacerForInteraction(void* self, const void* racer) {
    if (is_large_race() && self && racer) {
        void* focused = get_focused_racer();
        if (racer != focused && racer != g_player_racer) {
            void** beg = *(void***)((char*)self + 0x20);
            void** end = *(void***)((char*)self + 0x28);
            if (beg && end > beg && (end - beg) >= g_frame_ecfg.ai_interact_cap) {
                return;
            }
        }
    }
    orig_AddInteract(self, racer);
}

static void hook_RemoveRacerForInteraction(void* self, const void* racer) {
    if (self && racer) {
        void** beg = *(void***)((char*)self + 0x20);
        void** end = *(void***)((char*)self + 0x28);
        bool found = false;
        if (beg && end > beg) {
            for (void** p = beg; p < end; ++p) {
                if (*p == racer) { found = true; break; }
            }
        }
        if (!found) return;
    }
    orig_RemInteract(self, racer);
}

static FnDirRacer orig_RemoveInteractionRacer;
static void hook_RemoveInteractionRacer(void* ctrl, const void* target) {
    if (!ctrl || !target) return;
    uintptr_t begin = *(uintptr_t*)((char*)ctrl + 0x158);
    uintptr_t end = *(uintptr_t*)((char*)ctrl + 0x160);
    if (!begin || end <= begin || (end - begin) % 0x18) return;
    for (uintptr_t p = begin; p < end; p += 0x18) {
        if (*(void**)p == target) return orig_RemoveInteractionRacer(ctrl, target);
    }
}

using FnSetPlayerFin = void(*)(void* self, uint8_t finished);
static FnSetPlayerFin orig_SetPlayerFin = nullptr;

static void hook_SetPlayerFinished(void* self, uint8_t finished) {
    g_player_finished = (finished != 0);
    if (is_large_race()) {
        ENG_LOGI("AiDirectorBase::SetPlayerFinished(%u)", (unsigned)finished);
    }
    orig_SetPlayerFin(self, finished);
}

// ============================================================================
// Hook 4: O(N) GameModeRendererBase::UpdateFlyingHUDText (0x00A6BE90)
//  Vanilla loops 1,024 HUD entries x 1,024 results rows = 2,097,152 virtual calls EVERY FRAME!
// ============================================================================
using FnUpdateHudText = void(*)(void* gmr);
static FnUpdateHudText orig_UpdateHudText = nullptr;

static void hook_UpdateFlyingHUDText(void* gmr) {
    if (a8hud::skip_flying(gmr)) return;
    if (g_in_restart || !is_large_race() || !gmr) {
        orig_UpdateHudText(gmr);
        return;
    }
    void* gameMode = *(void**)((char*)gmr + 0xdc58);
    if (!gameMode) {
        orig_UpdateHudText(gmr);
        return;
    }
    void** gmVt = *(void***)gameMode;
    void* results = ((void*(*)(void*))gmVt[0x180 / 8])(gameMode);
    if (!results) return;

    uintptr_t eBeg = *(uintptr_t*)((char*)gmr + 0xa4d8);
    uintptr_t eEnd = *(uintptr_t*)((char*)gmr + 0xa4e0);
    if (!eBeg || eEnd <= eBeg) return;

    void** resVt = *(void***)results;
    auto fnGetCount = (uint32_t(*)(void*))resVt[0x20 / 8];
    auto fnGetRow   = (void*(*)(void*, uint32_t))resVt[0x28 / 8];

    uint32_t rowCount = fnGetCount(results);
    if (rowCount >= HASH_CAP) return orig_UpdateHudText(gmr);
    struct HudRow { void* racer; uint32_t rank, state, stamp; };
    static HudRow rows[HASH_CAP];
    uint32_t stamp = ++g_hud_text_stamp;
    if (stamp <= 1) {
        memset(rows, 0, sizeof(rows));
        stamp = g_hud_text_stamp = 1;
    }
    // Use the same first matching row as vanilla, including player and guest rows.
    for (uint32_t i = 0; i < rowCount; ++i) {
        char* row = (char*)fnGetRow(results, i);
        if (!row || !*(void**)row) continue;
        void* r = *(void**)row;
        unsigned h = ptr_hash(r);
        while (rows[h].stamp == stamp && rows[h].racer != r) h = (h + 1) & (HASH_CAP - 1);
        if (rows[h].stamp != stamp)
            rows[h] = {r, *(uint32_t*)(row + 0x10), *(uint32_t*)(row + 0xc), stamp};
    }
    for (uintptr_t rec = eBeg; rec + 0x38 <= eEnd; rec += 0x38) {
        void* r = *(void**)rec;
        char* it = *(char**)(rec + 8);
        if (!r || !it) continue;
        unsigned h = ptr_hash(r);
        while (rows[h].stamp == stamp && rows[h].racer != r) h = (h + 1) & (HASH_CAP - 1);
        if (rows[h].stamp != stamp) continue;
        *(uint32_t*)(it + 0x24) = rows[h].rank;
        if (rows[h].state == 4) it[0x29] = 0;
    }
}

// ============================================================================
// Hook 5: GameModeBase::Update (0x00A42C64) — Synchronized Active-Bubble Scheduler!
//  - Detects exact race GO via `*(uint8_t*)(gameMode + 0xE0)`
//  - Release one native grid wave every 60 ms, with occupancy checks before wake.
// ============================================================================
using FnGameModeUpdate = void(*)(void* gameMode, uint32_t dt);
static FnGameModeUpdate orig_GameModeUpdate = nullptr;

static bool valid_pos(const Vec3f* p) {
    return p && isfinite(p->x) && isfinite(p->y) && isfinite(p->z);
}

static float distance2(const Vec3f& a, const Vec3f& b) {
    float x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
    return x*x + y*y + z*z;
}

static void schedule_active_bubble(void* gameMode, uint32_t dt) {
    if (!dt || !is_large_race() || g_in_restart || g_ai_count <= 0) return;
    ++g_sim_tick;
    ++g_tele_sim_ticks;

    g_max_sim_dt = dt > g_max_sim_dt ? dt : g_max_sim_dt;
    void* focused = get_focused_racer();
    bool mode_started = (*(uint8_t*)((char*)gameMode + 0xe0) != 0);
    if (!mode_started) {
        for (int i = 0; i < g_ai_count; ++i) {
            auto& a = g_ai[i];
            if (a.tier == SimTier::Parked && !a.non_rail && a.racer != focused && a.racer != g_player_racer
                && racer_is_physical(a.racer)) {
                racer_set_rail_physics(a.racer, true);
                ++g_reparked;
            }
        }
        return;
    }
    if (!g_race_started) {
        g_race_started    = true;
        if (g_load.exit) {
            g_load.go = mono_us();
            g_load.go_queue = pending_textures();
            report_load();
        }
        g_race_elapsed_ms = 0;
        ENG_LOGI("Race STARTED! (slots=%d, streaming parked waves onto Rail Mode)", g_ai_count);
    }

    uint32_t clamped_dt = dt < 250 ? dt : 16u;
    g_race_elapsed_ms += clamped_dt;

    const Vec3f* fpos = entity_get_pos(focused ? focused : g_player_racer);
    const Vec3f* player = entity_get_pos(g_player_racer);
    if (!valid_pos(fpos) || !valid_pos(player)) return;

    const EngineConfig& ec = g_frame_ecfg;
    // Adaptive Bullet solid-car bubble budget driven by EngineConfig
    int base_phys = ec.max_phys_cars;
    int max_phys = base_phys;
    if (g_player_finished) max_phys = base_phys < 48 ? base_phys : 48;
    else if (g_race_elapsed_ms < 1500u) max_phys = ec.launch_phys_cars < base_phys ? ec.launch_phys_cars : base_phys;
    else if (ec.adaptive_vis_enabled) {
        if (g_ema_frame_ms > 27.f) max_phys = (base_phys * 68) / 100;
        else if (g_ema_frame_ms > 22.f) max_phys = (base_phys * 85) / 100;
        else if (g_race_elapsed_ms >= 3000u && g_ema_frame_ms < 20.f) {
            int boost = (base_phys * 114) / 100;
            max_phys = boost > 256 ? 256 : boost;
        }
        if (max_phys < 8) max_phys = 8;
    }
    const int hard_max_phys = max_phys + 8;

    const float wake_m          = (float)ec.phys_wake_dist_m;
    const float demote_m        = (float)(ec.phys_demote_dist_m > ec.phys_wake_dist_m + 15
                                          ? ec.phys_demote_dist_m : ec.phys_wake_dist_m + 15);
    const float hard_demote_m   = demote_m + 45.0f;
    const float behind_m        = (float)ec.behind_demote_dist_m;
    const float WAKE_R2          = wake_m * wake_m;
    const float URGENT_WAKE_R2   = (wake_m * 0.88f) * (wake_m * 0.88f);
    const float DEMOTE_R2        = demote_m * demote_m;
    const float HARD_DEMOTE_R2   = hard_demote_m * hard_demote_m;
    const float SWAP_ELIGIBLE_R2 = (wake_m * 0.94f) * (wake_m * 0.94f);
    const float BEHIND_DEMOTE_R2 = behind_m * behind_m;
    const float rail_far_m       = (ec.rail_max_vis_m > 0 && ec.rail_max_vis_m < ec.far_horizon_m)
                                   ? (float)ec.rail_max_vis_m : (float)ec.far_horizon_m;
    const float FAR_R2           = rail_far_m * rail_far_m;

    constexpr int max_wakes = 14;
    static Vec3f occupied[MAX_TRACKED_AI + 2 + max_wakes];
    int occupied_count = 0;
    occupied[occupied_count++] = *player;
    if (focused && focused != g_player_racer) occupied[occupied_count++] = *fpos;
    int cur_phys = 0;
    bool complete = true;
    int   phys_idx[512];
    Vec3f phys_pos[512];
    int   phys_cnt = 0;
    Vec3f sref = *fpos;
    a8fc::Vec3 camera{};
    if (a8fc::get_freecam_pos(&camera)) sref = {camera.x,camera.y,camera.z};
    // 4d81fc returns racer+48 for both concrete vtables. Only immutable
    // snapshots on workers. Retirement, Bullet, separation and wake order
    // remain serialized. Re-read vehicles modified by the first pass.
    struct Sample { Vec3f pos; float d2; bool direct,visible,physical; };
    static Sample samples[MAX_TRACKED_AI];
    const bool parallel=ec.mt_worker_enabled && g_ai_count>=256 &&
        a8audit::at<uintptr_t>((void*)g_base,0x27e1390+0xa0)==g_base+0x4d81fc &&
        a8audit::at<uintptr_t>((void*)g_base,0x27e05f8+0xa0)==g_base+0x4d81fc &&
        a8audit::at<uint64_t>((void*)g_base,0x4d81fc)==0xd65f03c091012000ULL;
    if (parallel) a8mt::parallel_for(g_ai_count,128,[&](int,int lo,int hi) {
        for (int i=lo;i<hi;++i) {
            auto& d=samples[i];
            void* r=g_ai[i].racer;
            d.direct=false;
            if (!r || r==focused || r==g_player_racer) continue;
            auto vt=a8audit::at<uintptr_t>(r,0);
            if (vt!=g_base+0x27e1390 && vt!=g_base+0x27e05f8) continue;
            d.direct=true;
            d.visible=racer_is_visible_entity(r);
            if (!d.visible) continue;
            d.physical=racer_is_physical(r);
            d.pos=a8audit::at<Vec3f>(r,0x48);
            float x=d.pos.x-sref.x,y=d.pos.y-sref.y,z=d.pos.z-sref.z;
            d.d2=x*x+y*y+z*z;
        }
    });
    for (int i = 0; i < g_ai_count; ++i) {
        auto& a = g_ai[i];
        if (!a.racer || a.racer == focused || a.racer == g_player_racer) continue;
        // Retire any AI car hidden by GameModeEliminationSP (Entity::SetVisible(false))
        // and guarantee its Bullet rigid body is completely removed!
        auto& sample=samples[i];
        const bool direct=parallel && sample.direct;
        if (!(direct ? sample.visible : racer_is_visible_entity(a.racer))) {
            if (a.ctrl) *(float*)((char*)a.ctrl + 0x218) = 0.0f;
            if (racer_is_physical(a.racer) || *(uint8_t*)((char*)a.racer + 0x235) != 0) {
                racer_force_disable_physics(a.racer);
                ++g_elim_ghost_cleaned;
            } else if (a.rail_detached) {
                char* veh = *(char**)((char*)a.racer + 0x1b0);
                if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
                a.rail_detached = false;
            }
            a.tier                = SimTier::Finished;
            a.want_rail           = 0;
            a.selected_for_render = 0;
            a.ever_visible        = 0;
            invalidate_visual(a);
            a.eliminated          = 1;
            continue;
        }
        if (a.tier == SimTier::Finished || !(direct ? sample.physical : racer_is_physical(a.racer))) continue;
        sample.direct=false; // physical/parked may switch in this pass
        if (a.tier == SimTier::Parked && !a.non_rail) {
            racer_set_rail_physics(a.racer, true);
            ++g_reparked;
            continue;
        }
        ++cur_phys;
        const Vec3f* p = entity_get_pos(a.racer);
        if (valid_pos(p)) {
            occupied[occupied_count++] = *p;
            if (phys_cnt < 512) {
                phys_idx[phys_cnt] = i;
                phys_pos[phys_cnt] = *p;
                ++phys_cnt;
            }
        } else {
            complete = false;
        }
    }

    // Active lateral repulsion for overlapping physical AI cars (resolves prolonged invulnerability stacking)
    if (ec.phys_separation) {
        float dt_sec = clamped_dt * 0.001f;
        float decay = expf(-1.2f * dt_sec);
        float push_step = 5.0f * dt_sec;
        for (int k = 0; k < phys_cnt; ++k) {
            auto& a = g_ai[phys_idx[k]];
            a.sep_bias *= decay;
            if (fabsf(a.sep_bias) < 0.02f) a.sep_bias = 0.0f;
            float pdx = phys_pos[k].x - player->x;
            float pdy = phys_pos[k].y - player->y;
            float pdz = phys_pos[k].z - player->z;
            if (pdx * pdx + pdy * pdy < 22.0f && fabsf(pdz) < 2.5f) {
                float sgn = (fabsf(a.lane_cur) > 0.25f) ? (a.lane_cur > 0.0f ? 1.0f : -1.0f)
                                                        : ((a.ordinal & 1u) ? 1.0f : -1.0f);
                a.sep_bias = fmaxf(-4.5f, fminf(4.5f, a.sep_bias + sgn * push_step));
            }
        }
        for (int j = 0; j < phys_cnt; ++j) {
            auto& a1 = g_ai[phys_idx[j]];
            const Vec3f& p1 = phys_pos[j];
            for (int k = j + 1; k < phys_cnt; ++k) {
                const Vec3f& p2 = phys_pos[k];
                float dx = p2.x - p1.x;
                float dy = p2.y - p1.y;
                if (dx * dx + dy * dy >= 22.0f) continue;
                if (fabsf(p2.z - p1.z) >= 2.5f) continue;
                auto& a2 = g_ai[phys_idx[k]];
                float dl = a2.lane_cur - a1.lane_cur;
                float sgn = (fabsf(dl) > 0.35f) ? (dl > 0.0f ? 1.0f : -1.0f)
                                                : ((a1.ordinal < a2.ordinal) ? 1.0f : -1.0f);
                a1.sep_bias = fmaxf(-4.5f, fminf(4.5f, a1.sep_bias - sgn * push_step));
                a2.sep_bias = fmaxf(-4.5f, fminf(4.5f, a2.sep_bias + sgn * push_step));
            }
        }
    }
    int demotes_left = g_player_finished ? 24 : 20;
    int excess = cur_phys - hard_max_phys;
    struct Wake { int idx; float score; Vec3f pos; };
    static Wake wakes[MAX_TRACKED_AI];
    int wake_cnt = 0;

    int   far_phys_idx[512];
    float far_phys_d2[512];
    int   far_phys_cnt = 0;

    for (int i = 0; i < g_ai_count; ++i) {
        auto& a = g_ai[i];
        if (!a.racer || a.racer == focused || a.racer == g_player_racer || a.non_rail ||
            a.tier == SimTier::Finished || a.eliminated) continue;
        a.out_frustum_ms = a.in_frustum ? 0u : a.out_frustum_ms + clamped_dt;

        const auto& sample=samples[i];
        bool direct=parallel && sample.direct;
        const Vec3f* p = direct ? &sample.pos : entity_get_pos(a.racer);
        if (!valid_pos(p)) continue;
        float d2 = direct ? sample.d2 : distance2(*p,sref);
        a.dist2 = d2;
        bool phys = direct ? sample.physical : racer_is_physical(a.racer);
        if (phys && a.tier != SimTier::Parked) {
            if (a.tier != SimTier::Physical) {
                a.phys_enter_ms = g_race_elapsed_ms;
                a.tier = SimTier::Physical;
            }
            bool wrecked = racer_is_wrecked(a.racer);
            bool can_switch = g_race_elapsed_ms - a.phys_enter_ms >= 1500u;
            bool behind_out = !a.in_frustum && d2 > BEHIND_DEMOTE_R2 && a.out_frustum_ms >= 650u;
            if (!wrecked && demotes_left > 0 && (excess > 0 || d2 > HARD_DEMOTE_R2 ||
                (can_switch && (d2 > DEMOTE_R2 || behind_out)))) {
                a.want_rail = 1;
                --excess;
                --demotes_left;
            } else {
                a.want_rail = 0;
                if (!wrecked && can_switch && (d2 > SWAP_ELIGIBLE_R2 || behind_out) && far_phys_cnt < 512) {
                    far_phys_idx[far_phys_cnt] = i;
                    far_phys_d2[far_phys_cnt]  = behind_out ? d2 + DEMOTE_R2 : d2;
                    ++far_phys_cnt;
                }
            }
        } else {
            if (a.tier == SimTier::Parked) {
                uint32_t wave_scale = (g_ai_count > 2048) ? (uint32_t)((g_ai_count + 2047) / 2048) : 1u;
                uint32_t eff_wave   = (a.wave > 0u) ? (1u + ((uint32_t)(a.wave - 1u) / wave_scale)) : 0u;
                uint32_t release_ms = eff_wave * (uint32_t)ec.wave_release_ms;
                if (g_race_elapsed_ms >= release_ms) {
                    a.lane_ms = g_race_elapsed_ms - clamped_dt;
                    a.tier           = SimTier::VisibleRail;
                    a.want_rail      = 1;
                    a.last_switch_ms = g_race_elapsed_ms;
                }
            } else {
                if (a.tier == SimTier::Physical) a.last_switch_ms = g_race_elapsed_ms;
                a.tier = (a.selected_for_render && d2 <= FAR_R2) ? SimTier::VisibleRail : SimTier::HiddenRail;
                a.want_rail = 1;

                bool can_switch = g_race_elapsed_ms - a.last_switch_ms >= 600u;
                if (complete && can_switch && (a.in_frustum ? d2<WAKE_R2 : d2<BEHIND_DEMOTE_R2) &&
                    a.ctrl && (*(float*)((char*)a.ctrl + 0x218) > 0.0f)) {
                    bool in_ahead    = (a.in_frustum && d2 < WAKE_R2);
                    bool behind_near = (!a.in_frustum && d2 < BEHIND_DEMOTE_R2);
                    if (in_ahead || behind_near) {
                        float score = in_ahead ? d2 : d2 + WAKE_R2;
                        if (in_ahead && a.ever_visible && d2 < URGENT_WAKE_R2) score *= .85f;
                        Vec3f pos = a.rail_pos_valid ? a.last_rail_pos : *p;
                        wakes[wake_cnt++] = {i, score, pos};
                    }
                }
            }
        }
    }

    int free_slots  = max_phys - cur_phys;
    int swaps_used = 0, approved = 0;
    if (free_slots < 0 || wake_cnt == 0) return;
    qsort(wakes, wake_cnt, sizeof(Wake), [](const void* l, const void* r) {
        auto& x = *(const Wake*)l;
        auto& y = *(const Wake*)r;
        return x.score == y.score ? x.idx - y.idx : (x.score < y.score ? -1 : 1);
    });
    for (int w = 0; w < wake_cnt && approved < max_wakes; ++w) {
        int cand_idx = wakes[w].idx;
        float cand_d2 = g_ai[cand_idx].dist2;
        const auto& pos = wakes[w].pos;
        if (!valid_pos(&pos)) continue;
        bool clear = true;
        for (int k = 0; k < occupied_count; ++k) {
            if (distance2(pos, occupied[k]) < 25.f) { clear = false; break; }
        }
        if (!clear) continue;

        if (free_slots <= 0) {
            if (swaps_used >= 8 || far_phys_cnt <= 0) break;
            if (!g_ai[cand_idx].in_frustum || cand_d2 >= URGENT_WAKE_R2) continue;
            int worst_pos = -1;
            float worst_d2 = cand_d2 + 2500.0f;
            for (int f = 0; f < far_phys_cnt; ++f) {
                if (far_phys_idx[f] >= 0 && far_phys_d2[f] > worst_d2) {
                    worst_d2 = far_phys_d2[f];
                    worst_pos = f;
                }
            }
            if (worst_pos < 0) break;
            auto& victim = g_ai[far_phys_idx[worst_pos]];
            far_phys_idx[worst_pos] = -1;
            victim.want_rail      = 1;
            victim.last_switch_ms = g_race_elapsed_ms;
            ++swaps_used;
        } else {
            --free_slots;
        }

        auto& a = g_ai[cand_idx];
        occupied[occupied_count++] = pos;
        ++approved;
        a.want_rail = 0;
        a.last_switch_ms = g_race_elapsed_ms;
    }
}

// Timers wrap the original calls, never replace sorting, audio or physics.
// setupVis may be outside GameLevel::Update. Count it over the render
// window as well, with separate in-Update hit counts to avoid double counting.
struct UpdateBreak {
    uint64_t us[5], in_us[5];
    uint32_t calls[5], gmLookups, gmFast;
};
static UpdateBreak g_break{};
static uint32_t g_break_hooks;
static thread_local bool g_measuring_update;
static thread_local void* g_measuring_gm;
static thread_local void** g_current_row;
static void (*orig_setup_vis)(void*);
static void (*orig_normal_sort)(void*, void*, void*);
static void (*orig_sound_scan)();
static void (*orig_l110)(void*);
static void* (*orig_find_row)(void*, void*);

template<unsigned I, class F, class... Args>
static inline void timed_update_call(F fn, Args... args) {
    if (!is_large_race() || g_in_restart) return fn(args...);
    uint64_t t0 = mono_us();
    fn(args...);
    uint64_t dt = mono_us() - t0;
    g_break.us[I] += dt;
    if (g_measuring_update) g_break.in_us[I] += dt;
    ++g_break.calls[I];
}
#include "a8pp_update_fast.h"
static void timed_setup_vis(void* v) { timed_update_call<0>(FastUpdate::setup, v); }
static void timed_normal_sort(void* b, void* e, void* cmp) {
    timed_update_call<1>(orig_normal_sort, b, e, cmp);
}
static void timed_sound_scan() { timed_update_call<2>(FastUpdate::sound); }
static void timed_l110(void* level) { timed_update_call<3>(FastUpdate::l110, level); }

// BLR x8 -> BL near relay -> BR x16. Forward the actual virtual target
// in x1 before entering C++, so the clock cannot clobber x8.
extern "C" __attribute__((used,visibility("hidden")))
void a8_wait_timed(void* world, void (*wait)(void*)) {
    timed_update_call<4>(wait, world);
}
__attribute__((naked)) static void wait_relay() {
    asm volatile("mov x1, x8\n" "b a8_wait_timed\n");
}

// a42eb8..a43120 iterates the same vector as a44cc8. Use ONLY the
// currently verified AI row, never cache a rank across a sort. Native
// a44ccc has a special case for the ghost at +d0. Leave it untouched.
static void* hook_find_row(void* gm, void* racer) {
    if (gm && gm == g_measuring_gm) {
        ++g_break.gmLookups;
        if (g_current_row && racer && g_cur_race_mode == 0 && !g_in_restart &&
            racer != *(void**)((char*)gm+0xd0) && racer != *(void**)((char*)gm+0x118)) {
            uintptr_t b = *(uintptr_t*)((char*)gm+0xb8);
            uintptr_t e = *(uintptr_t*)((char*)gm+0xc0);
            uintptr_t p = (uintptr_t)g_current_row;
            if (p >= b && p < e && !((p-b)&7u)) {
                void* row = *g_current_row;
                if (row && *(void**)row == racer && managed_idx(racer) >= 0) {
                    ++g_break.gmFast;
                    return row;
                }
            }
        }
    }
    return orig_find_row(gm, racer);
}

static void install_update_probes(uintptr_t base) {
    struct Site { unsigned off, word; void* fn; void** out; };
    Site sites[] = {
        {0xafe260, 0x97e92e59, (void*)timed_setup_vis, (void**)&orig_setup_vis},
        {0xa5c464, 0x940073fa, (void*)timed_normal_sort, (void**)&orig_normal_sort},
        {0x9eb2cc, 0x9400039e, (void*)timed_sound_scan, (void**)&orig_sound_scan},
        {0x9eb0c8, 0x940001ac, (void*)timed_l110, (void**)&orig_l110},
        {0x9eb044, 0xd63f0100, (void*)wait_relay, nullptr}
    };
    for (unsigned i=0; i<5; ++i) {
        const auto& s = sites[i];
        auto* pc = (uint32_t*)(base+s.off);
        if (*pc == s.word && (i != 4 || (pc[-1]==0xf9402108 && pc[-2]==0xaa1503e0)) &&
            a8hook::install_short_call(pc, s.fn, s.out)) g_break_hooks |= 1u<<i;
    }
    // CBZ -> +16 and B.EQ -> +72 both land OUTSIDE the relocated 16 bytes.
    const uint32_t pro[] = {0xf9406808,0xb4000068,0xeb01011f,0x540001e0};
    void* lookup = (void*)(base+0xa44cc8);
    if (memcmp(lookup,pro,sizeof(pro))==0 &&
        *(uint32_t*)(base+0xa42eb8)==0xa94bea79 &&
        a8hook::install_hook(lookup,(void*)hook_find_row,(void**)&orig_find_row))
        g_break_hooks |= 32u;
    ENG_DIAG("UpdBreak: hooks=0x%x (want 0x3f)", g_break_hooks);
}

static void log_update_break(float perFrame) {
    const auto& u = g_break;
    ENG_DIAG("UpdBreak: setupVis=%.3f normalSort=%.3f soundScan=%.3f l110=%.3f btWait=%.3f "
             "updPerTick=%.3f ticksPerRender=%.3f calls=%u/%u/%u/%u/%u "
             "inUpdMs=%.3f/%.3f/%.3f/%.3f/%.3f gmFast=%u/%u hooks=0x%x fast(setup/sound/l110)=%u/%u/%u prefix/full=%u/%u",
             u.us[0]*perFrame,u.us[1]*perFrame,u.us[2]*perFrame,u.us[3]*perFrame,u.us[4]*perFrame,
             g_upd_ticks ? g_prof_upd_us*0.001/g_upd_ticks : 0.0,
             g_tele_frames ? (double)g_upd_ticks/g_tele_frames : 0.0,
             u.calls[0],u.calls[1],u.calls[2],u.calls[3],u.calls[4],
             u.in_us[0]*perFrame,u.in_us[1]*perFrame,u.in_us[2]*perFrame,
             u.in_us[3]*perFrame,u.in_us[4]*perFrame,u.gmFast,u.gmLookups,g_break_hooks,
             FastUpdate::setupCount,FastUpdate::soundCount,FastUpdate::inactiveCount,
             FastUpdate::prefixCount,FastUpdate::sortCount);
}

static void hook_GameModeUpdate(void* gameMode, uint32_t dt) {
    refresh_focused_racer();
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    if (gameMode && !g_in_restart) {
        void* player = *(void**)((char*)gameMode + 0x118);
        if (player) g_player_racer = player;
        a8cheat::on_tick(g_player_racer, dt);
    }
    if (is_large_race() && gameMode) {
        if (g_load.exit && !g_load.first_update) {
            g_load.first_update = t0;
            g_load.update_queue = pending_textures();
        }
        uint64_t ts = mono_us();
        schedule_active_bubble(gameMode, dt);
        if (g_race_started && !g_in_restart) {
            service_widths();
            if (g_frame_ecfg.rail_ground_snap) service_ground_probes();
        }
        g_prof_sched_us += (mono_us() - ts);
    }
    if (g_active_quickrace && g_race_cfg.traffic > 0 && !g_in_restart) {
        // schedule_active_bubble only runs with tracked AI. Observe the
        // same GO byte independently for solo and small Quick Races.
        if(gameMode && *((uint8_t*)gameMode+0xe0)) g_traffic_started=true;
        service_traffic_widths();
    }
    auto* saved_gm = g_measuring_gm;
    auto** saved_row = g_current_row;
    g_current_row = nullptr;
    g_measuring_gm = t0 && !g_in_restart && g_race_started ? gameMode : nullptr;
    orig_GameModeUpdate(gameMode, dt);
    g_measuring_gm = saved_gm;
    g_current_row = saved_row;
    if (t0) g_prof_gm_us += (mono_us() - t0);
}

// GameModeBase::+0x2F8 (0x00A44F7C): EVEN ONE CALL IS O(N^3) = 524,000,000 ops during pack launch!
// Because gameMode->vt[+0xc8](racer) linearly scans all 1,024 results inside a nested 1,024 x 1,024 loop!
// Replace with O(1) player-only close-overtake check (preserves player Near-Miss/Close-Overtake bonus at 0.001ms!).
using FnCheckCloseOvertake = void(*)(void* gameMode, void* info, uint32_t dt);
static FnCheckCloseOvertake orig_CheckCloseOvertake = nullptr;

static void hook_CheckCloseOvertake(void* gameMode, void* info, uint32_t dt) {
    if (!is_large_race()) {
        orig_CheckCloseOvertake(gameMode, info, dt);
        return;
    }
    if (!gameMode || g_last_overtake_tick == g_sim_tick) return;
    g_last_overtake_tick = g_sim_tick;
    if (!g_race_started) return;

    void* player = *(void**)((char*)gameMode + 0x118);
    if (!player) return;
    void** gmVt = *(void***)gameMode;
    auto fnGetRank = (uint32_t(*)(void*, void*))gmVt[0xc8 / 8];
    uint32_t curRank = fnGetRank(gameMode, player);
    if (g_player_prev_rank > 0 && curRank < g_player_prev_rank) {
        const Vec3f* ppos = entity_get_pos(player);
        if (ppos && isfinite(ppos->x)) {
            void** pvt = *(void***)player;
            auto fnOnOvertake = (void(*)(void*, void*))pvt[0x5d8 / 8];
            for (int i = 0; i < g_ai_count; ++i) {
                const auto& a = g_ai[i];
                if (!a.racer || a.dist2 >= 16.0f || a.tier == SimTier::Parked) continue;
                fnOnOvertake(player, a.racer);
            }
        }
    }
    g_player_prev_rank = curRank;
}

// GameModeBase::+0x300 (0x00A450DC): runs O(N) loop on lap change; only needed for player in 1024-racer mode
using FnGameModeInfo = void(*)(void* gameMode, void* info);
static FnGameModeInfo orig_LapCheck = nullptr;
static void hook_LapCheck(void* gameMode, void* info) {
    if (is_large_race() && gameMode && info) {
        void* player = *(void**)((char*)gameMode + 0x118);
        void* r      = *(void**)info;
        if (r && player && r != player) return;
    }
    orig_LapCheck(gameMode, info);
}

// GameModeBase::+0x2E8 (0x00A45DA4): calls gm->vt[+0x100](racer) which linearly scans all 2,048
// racers -> O(N^2)! Skip Parked/Finished and throttle distant non-physical AI.
static FnCheckCloseOvertake orig_GmSlot2e8 = nullptr;
static void hook_GmSlot2e8(void* gameMode, void* info, uint32_t dt) {
    if (is_large_race() && gameMode && info) {
        if (!*(void**)((char*)info + 0x18)) return;
        int idx = managed_idx(*(void**)info);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
            if (!racer_is_physical(a.racer) && ((g_sim_tick + a.ordinal) & 7u) != 0u) return;
        }
    }
    orig_GmSlot2e8(gameMode, info, dt);
}

// a67980 was BLR x8 with x0=gmr. Forward any other virtual
// implementation verbatim. Never cache the displayed rank itself.
extern "C" __attribute__((used,visibility("hidden")))
void a8_focus_rank(void* gmr,void (*native)(void*)) {
    using a8audit::at;
    if(!FastUpdate::on() || !gmr || uintptr_t(native)!=g_base+0xa67788) return native(gmr);
    auto gm=at<char*>(gmr,0xdc58);
    auto player=at<void*>(gmr,0xdc60);
    if(!gm || !player || !at<void*>(gm,0)) return native(gmr);
    auto results=gm+0x150;
    // Only inspect +150 after identifying the concrete getter.
    if(at<uintptr_t>(at<void*>(gm,0),0x180)!=g_base+0xa5d0ec) return native(gmr);
    uintptr_t b=at<uintptr_t>(results,8),e=at<uintptr_t>(results,16);
    if(e<b || e-b>24*(MAX_TRACKED_AI+16)) return native(gmr);
    unsigned n=(e-b)/24;
    auto* rows=FastUpdate::normal_rows(gm,results,n);
    if(!rows) return native(gmr);
    static unsigned hint;
    if(hint>=n || at<void*>(rows+24*hint,0)!=player) {
        hint=0;
        while(hint<n && at<void*>(rows+24*hint,0)!=player) ++hint;
    }
    *(unsigned*)((char*)gmr+0xf0)=hint<n?at<unsigned>(rows+24*hint,0x10):0;
}
__attribute__((naked)) static void focus_rank_relay() {
    asm volatile("mov x1, x8\n" "b a8_focus_rank\n");
}

// GameModeRendererBase::Update (0x00A678E4): profiler wrapper (inside GameModeBase::Update)
using FnGmrUpdate = void(*)(void* gmr, uint32_t dt);
static FnGmrUpdate orig_GmrUpdate = nullptr;
static void hook_GmrUpdate(void* gmr, uint32_t dt) {
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    orig_GmrUpdate(gmr, dt);
    if (t0) g_prof_gmr_us += mono_us() - t0;
}

// GameModeRendererBase::CountActiveRacers (0x00A6782C, vt+0x88): scans all 2,048 results every tick!
using FnGmrVoid = void(*)(void* gmr);
static FnGmrVoid orig_GmrCountActive = nullptr;
static void hook_GmrCountActive(void* gmr) {
    if (is_large_race() && gmr) {
        if (*(uint32_t*)((char*)gmr + 0xf4) != 0 && (g_sim_tick - g_gmr_cnt_tick) < 15u) return;
        g_gmr_cnt_tick = g_sim_tick;
    }
    orig_GmrCountActive(gmr);
}

// glShaderSource GOT hook (0x028C1438):
// Patches `hud_map.xml` & `hud_map_icon.xml` radial edge fade:
// Non-overview mode has |z_ndc| < 0.25 -> keeps exact vanilla radial edge fade.
// Overview mode places cam.z = midZ + 7000 (near=-10000, far=+10000) so |z_ndc| ~ 0.70
// -> disables edge alpha fade cleanly for both track and icons with zero shader reload!
using FnGlShaderSource = void(*)(uint32_t shader, int32_t count, const char* const* strings, const int32_t* lengths);
static FnGlShaderSource orig_glShaderSource = nullptr;

static const char* mem_find_str(const char* hay, size_t hay_len, const char* needle, size_t needle_len) {
    if (!hay || !needle || needle_len == 0u || hay_len < needle_len) return nullptr;
    const size_t lim = hay_len - needle_len;
    for (size_t i = 0; i <= lim; ++i) {
        if (hay[i] == needle[0] && memcmp(hay + i, needle, needle_len) == 0) return hay + i;
    }
    return nullptr;
}

static void hook_glShaderSource(uint32_t shader, int32_t count, const char* const* strings, const int32_t* lengths) {
    if (!orig_glShaderSource) return;
    if (count <= 0 || count > 256 || !strings) {
        orig_glShaderSource(shader, count, strings, lengths);
        return;
    }
    static constexpr const char kMarker[] = "length(fragmentScreenPos.xy)";
    static constexpr const char kTarget[] = "if (r > 0.75)";
    // Only bypass radial edge fade for the orthographic Overview minimap camera (clip.w == 1.0
    // and 0.45 < |clip.z| < 0.99). Never bypass for the main 3D perspective camera (clip.w != 1.0),
    // which otherwise would make stray 3D-scene hud_map* meshes (e.g. London hud_map027) opaque!
    static constexpr const char kRepl[]   = "if (r > 0.75 && !(abs(fragmentScreenPos.w - 1.0) < 0.01 && abs(fragmentScreenPos.z) > 0.45 && abs(fragmentScreenPos.z) < 0.99))";
    static constexpr size_t kMarkerLen = sizeof(kMarker) - 1u;
    static constexpr size_t kTargetLen = sizeof(kTarget) - 1u;
    static constexpr size_t kReplLen   = sizeof(kRepl) - 1u;

    bool has_marker = false, diffuse = false, output = false;
    int match_idx = -1;
    const char* match_pos = nullptr;
    size_t match_chunk_len = 0;

    for (int32_t i = 0; i < count; ++i) {
        const char* s = strings[i];
        if (!s) continue;
        size_t len = (lengths && lengths[i] >= 0) ? (size_t)lengths[i] : strlen(s);
        if (!has_marker && mem_find_str(s, len, kMarker, kMarkerLen)) has_marker = true;
        diffuse |= mem_find_str(s,len,"samplerDiffuseMap",sizeof("samplerDiffuseMap")-1)!=nullptr;
        output |= mem_find_str(s,len,"finalColor * r",sizeof("finalColor * r")-1)!=nullptr;
        if (match_idx < 0) {
            const char* p = mem_find_str(s, len, kTarget, kTargetLen);
            if (p) {
                match_idx = i;
                match_pos = p;
                match_chunk_len = len;
            }
        }
    }

    if (!has_marker || !diffuse || !output || match_idx < 0 || !match_pos) {
        orig_glShaderSource(shader, count, strings, lengths);
        return;
    }

    size_t prefix = (size_t)(match_pos - strings[match_idx]);
    size_t suffix = match_chunk_len - prefix - kTargetLen;
    size_t new_len = prefix + kReplLen + suffix;
    char* patched = (char*)malloc(new_len + 1u);
    if (!patched) {
        orig_glShaderSource(shader, count, strings, lengths);
        return;
    }
    memcpy(patched, strings[match_idx], prefix);
    memcpy(patched + prefix, kRepl, kReplLen);
    memcpy(patched + prefix + kReplLen, match_pos + kTargetLen, suffix);
    patched[new_len] = '\0';

    const char* ptr_arr[256];
    int32_t     len_arr[256];
    for (int32_t i = 0; i < count; ++i) {
        ptr_arr[i] = (i == match_idx) ? patched : strings[i];
        if (lengths) {
            len_arr[i] = (i == match_idx) ? (int32_t)new_len : lengths[i];
        }
    }
    ENG_DIAG("MinimapShader: patched edge-fade guard (shader=%u chunk=%d/%d)", shader, match_idx, count);
    orig_glShaderSource(shader, count, ptr_arr, lengths ? len_arr : nullptr);
    free(patched);
}

static bool compute_track_bounds(void* minimap) {
    // A placeholder AABB must not prevent late TrackPosMgr initialization.
    if (!g_track_bounds.has_route) {
        char* mgr = *(char**)(g_base + OFF_GLOBAL_TRACKPOS_MGR);
        char* track = mgr ? *(char**)(mgr + 0x08) : nullptr;
        char* beg = track ? *(char**)(track + 0x00) : nullptr;
        char* end = track ? *(char**)(track + 0x08) : nullptr;
        if (beg && end > beg) {
            size_t bytes = (size_t)(end - beg);
            if ((bytes % 0x88u) == 0u) {
                size_t n = bytes / 0x88u;
                if (n >= 2u && n <= 65536u) {
                    float minX = 1e30f, maxX = -1e30f, minY = 1e30f, maxY = -1e30f, minZ = 1e30f, maxZ = -1e30f;
                    bool any = false;
                    for (size_t i = 0; i < n; ++i) {
                        const auto* p0 = (const Vec3f*)(beg + i * 0x88u + 0x00);
                        const auto* p1 = (const Vec3f*)(beg + i * 0x88u + 0x0c);
                        const Vec3f* pts[2] = {p0, p1};
                        for (int k = 0; k < 2; ++k) {
                            const Vec3f* p = pts[k];
                            if (!isfinite(p->x) || !isfinite(p->y) || !isfinite(p->z)) continue;
                            if (fabsf(p->x) > 50000.f || fabsf(p->y) > 50000.f) continue;
                            if (p->x < minX) minX = p->x;
                            if (p->x > maxX) maxX = p->x;
                            if (p->y < minY) minY = p->y;
                            if (p->y > maxY) maxY = p->y;
                            if (p->z < minZ) minZ = p->z;
                            if (p->z > maxZ) maxZ = p->z;
                            any = true;
                        }
                    }
                    if (any && ((maxX - minX) >= 10.0f || (maxY - minY) >= 10.0f)) {
                        g_track_bounds.valid = g_track_bounds.has_route = true;
                        g_track_bounds.logged = false;
                        g_track_bounds.minX  = minX;
                        g_track_bounds.maxX  = maxX;
                        g_track_bounds.minY  = minY;
                        g_track_bounds.maxY  = maxY;
                        g_track_bounds.minZ  = minZ;
                        g_track_bounds.maxZ  = maxZ;
                    }
                }
            }
        }
    }

    // Other circuits at this location can share the same square texture.
    // Use world RacePoints only while the actual racing route is absent.
    if (!g_track_bounds.has_route && !g_track_bounds.has_all_rp && g_base) {
        void* world = *(void**)(g_base + OFF_GLOBAL_WORLD_MGR);
        if (world) {
            auto fn_cnt = (uint32_t(*)(void*))(g_base + OFF_WORLD_GET_ENT_COUNT);
            auto fn_get = (void*(*)(void*, uint32_t))(g_base + OFF_WORLD_GET_ENT);
            uint32_t cnt = fn_cnt(world);
            if (cnt > 200000u) cnt = 200000u;
            const uintptr_t rp_vt = (uintptr_t)(g_base + OFF_VT_RACEPOINT);
            uint32_t rp_found = 0;
            auto fallback = g_track_bounds;
            g_track_bounds.valid=false;
            for (uint32_t i = 0; i < cnt; ++i) {
                void* ent = fn_get(world, i);
                if (!ent || *(uintptr_t*)ent != rp_vt) continue;
                const auto* p = (const Vec3f*)((const char*)ent + 0x48);
                if (!isfinite(p->x) || !isfinite(p->y) || !isfinite(p->z)) continue;
                if (fabsf(p->x) > 50000.f || fabsf(p->y) > 50000.f) continue;
                if (!g_track_bounds.valid) {
                    g_track_bounds.minX = g_track_bounds.maxX = p->x;
                    g_track_bounds.minY = g_track_bounds.maxY = p->y;
                    g_track_bounds.minZ = g_track_bounds.maxZ = p->z;
                    g_track_bounds.valid = true;
                } else {
                    if (p->x < g_track_bounds.minX) g_track_bounds.minX = p->x;
                    if (p->x > g_track_bounds.maxX) g_track_bounds.maxX = p->x;
                    if (p->y < g_track_bounds.minY) g_track_bounds.minY = p->y;
                    if (p->y > g_track_bounds.maxY) g_track_bounds.maxY = p->y;
                    if (p->z < g_track_bounds.minZ) g_track_bounds.minZ = p->z;
                    if (p->z > g_track_bounds.maxZ) g_track_bounds.maxZ = p->z;
                }
                ++rp_found;
            }
            if (rp_found < 2u || (g_track_bounds.maxX-g_track_bounds.minX < 10.f &&
                                  g_track_bounds.maxY-g_track_bounds.minY < 10.f)) {
                g_track_bounds=fallback;
            } else {
                g_track_bounds.has_all_rp = true;
                g_track_bounds.logged = false;
            }
        }
    }

    // Read `hud_map` Deco's true world-space AABB directly from its jet::Model (+0x24..+0x38)
    // after running idempotent Model::Update (vt+0x30, 0x1bbd094 -> 0x1bbb750 -> 0x1bbcdc0).
    // IMPORTANT: `mdl + 0x24` starts as the untransformed local AABB before the first render,
    // and is updated IN PLACE to the world-space AABB once Minimap::Render calls `mdl->vt[0x30]()`.
    // Previously, re-transforming `mdl + 0x24` by (pos, rot, scl) double-scaled the world AABB
    // after an in-race Restart (or toggling Overview ON mid-race), shrinking the overview minimap!
    if (!g_track_bounds.has_hm_world && minimap) {
        void* hud_map = *(void**)((char*)minimap + 0x3c8);
        if (hud_map) {
            const Vec3f pos = *(const Vec3f*)((const char*)hud_map + 0x48);
            float wMinX = 0.0f, wMaxX = 0.0f, wMinY = 0.0f, wMaxY = 0.0f;
            bool got_world = false;

            void* mdl = *(void**)((char*)hud_map + 0xc0);
            if (mdl && *(void***)mdl && *(void**)((char*)mdl + 0x70)) {
                auto fn_mdl_upd = (void(*)(void*))(*(void***)mdl)[0x30 / 8];
                if (fn_mdl_upd) fn_mdl_upd(mdl);
                const float* ab = (const float*)((const char*)mdl + 0x24);
                if (isfinite(ab[0]) && isfinite(ab[1]) && isfinite(ab[3]) && isfinite(ab[4]) &&
                    fabsf(ab[0]) < 50000.f && fabsf(ab[3]) < 50000.f &&
                    fabsf(ab[1]) < 50000.f && fabsf(ab[4]) < 50000.f &&
                    (ab[3] - ab[0]) > 50.0f && (ab[3] - ab[0]) < 50000.0f &&
                    (ab[4] - ab[1]) > 50.0f && (ab[4] - ab[1]) < 50000.0f) {
                    wMinX = ab[0]; wMaxX = ab[3];
                    wMinY = ab[1]; wMaxY = ab[4];
                    got_world = true;
                }
            }

            if (!got_world) {
                // Fallback if Model/Node is unavailable: transform canonical local [-512..+512]^2
                const Quat4f rot = *(const Quat4f*)((const char*)hud_map + 0x54);
                const Vec3f  scl = *(const Vec3f*) ((const char*)hud_map + 0x64);
                float qlen = sqrtf(rot.x * rot.x + rot.y * rot.y + rot.z * rot.z + rot.w * rot.w);
                bool tf_ok = isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z) &&
                             fabsf(pos.x) < 50000.f && fabsf(pos.y) < 50000.f &&
                             isfinite(scl.x) && isfinite(scl.y) &&
                             fabsf(scl.x) > 0.05f && fabsf(scl.x) < 50.f &&
                             fabsf(scl.y) > 0.05f && fabsf(scl.y) < 50.f &&
                             isfinite(qlen) && qlen > 0.1f;
                if (tf_ok) {
                    float invq = 1.0f / qlen;
                    float qx = rot.x * invq, qy = rot.y * invq, qz = rot.z * invq, qw = rot.w * invq;
                    wMinX = 1e30f; wMaxX = -1e30f; wMinY = 1e30f; wMaxY = -1e30f;
                    const float lcs[2] = { -512.0f, 512.0f };
                    for (int ix = 0; ix < 2; ++ix) {
                        for (int iy = 0; iy < 2; ++iy) {
                            float sx = lcs[ix] * scl.x;
                            float sy = lcs[iy] * scl.y;
                            float tx = 2.0f * (-qz * sy);
                            float ty = 2.0f * ( qz * sx);
                            float tz = 2.0f * (qx * sy - qy * sx);
                            float wx = pos.x + sx + qw * tx + (qy * tz - qz * ty);
                            float wy = pos.y + sy + qw * ty + (qz * tx - qx * tz);
                            if (wx < wMinX) wMinX = wx;
                            if (wx > wMaxX) wMaxX = wx;
                            if (wy < wMinY) wMinY = wy;
                            if (wy > wMaxY) wMaxY = wy;
                        }
                    }
                    got_world = (wMaxX - wMinX) > 50.0f && (wMaxY - wMinY) > 50.0f;
                }
            }

            if (got_world) {
                g_track_bounds.hmMinX = wMinX; g_track_bounds.hmMaxX = wMaxX;
                g_track_bounds.hmMinY = wMinY; g_track_bounds.hmMaxY = wMaxY;
                if (!g_track_bounds.valid) {
                    g_track_bounds.minX = wMinX; g_track_bounds.maxX = wMaxX;
                    g_track_bounds.minY = wMinY; g_track_bounds.maxY = wMaxY;
                    g_track_bounds.minZ = isfinite(pos.z) ? pos.z : 0.0f;
                    g_track_bounds.maxZ = g_track_bounds.minZ;
                    g_track_bounds.valid = true;
                }
                // The mesh includes transparent texture gutters on either
                // axis. Never merge them into the route or its center.
                g_track_bounds.has_hm_world = true;
                g_track_bounds.logged = false;
            }
        }
    }
    return g_track_bounds.valid;
}

static inline bool is_hud_map_deco(void* ent) {
    if (!ent || !g_base || !*(void***)ent) return false;
    void* jname = *(void**)((char*)ent + 0x08);
    if (!jname) return false;
    uint32_t len = *(const uint32_t*)jname;
    if (len < 7u || len > 64u) return false;
    const char* s = *(const char**)((char*)jname + 0x10);
    if (!s) return false;
    static constexpr char kPfx[7] = {'h','u','d','_','m','a','p'};
    for (int k = 0; k < 7; ++k) {
        char c = s[k];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != kPfx[k]) return false;
    }
    if (*(uintptr_t*)ent == (uintptr_t)(g_base + OFF_VT_DECO)) return true;
    auto fn_cast = (void*(*)(void*, void*))(*(void***)ent)[0x08 / 8];
    return fn_cast && fn_cast(ent, (void*)(g_base + OFF_RTTI_DECO)) != nullptr;
}

// Hide ALL `hud_map*` Deco entities from the main 3D scene (e.g. London's stray duplicate
// `hud_map027` underground at z=-100 and Rio's `hud_map019..021`, which vanilla `GameLevel`
// 0x9ec28c and `Minimap::Init` 0xa3edc8 missed because they only matched exact 7-char "hud_map").
// Minimap::Render draws `minimap+0x3c8` directly via Model::vt[0x30/0x38/0x40], unaffected!
static void suppress_stray_hud_map_entities() {
    if (g_track_bounds.hud_map_cleaned || !g_base) return;
    void* world = *(void**)(g_base + OFF_GLOBAL_WORLD_MGR);
    if (!world) return;
    auto fn_cnt = (uint32_t(*)(void*))(g_base + OFF_WORLD_GET_ENT_COUNT);
    auto fn_get = (void*(*)(void*, uint32_t))(g_base + OFF_WORLD_GET_ENT);
    uint32_t cnt = fn_cnt(world);
    if (cnt > 200000u) cnt = 200000u;
    uint32_t hidden = 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        void* ent = fn_get(world, i);
        if (!is_hud_map_deco(ent)) continue;
        void** vt = *(void***)ent;
        auto fn_set58 = (void(*)(void*, uint8_t))vt[0x58 / 8];
        auto fn_set60 = (void(*)(void*, uint8_t))vt[0x60 / 8];
        if (fn_set58) fn_set58(ent, 0);
        if (fn_set60) fn_set60(ent, 0);
        void* vis_ctrl = *(void**)((char*)ent + 0x80);
        if (vis_ctrl) {
            // Mark scripted visibility override so neither VisibilityZone nor FreeCam re-enables it
            *((uint8_t*)vis_ctrl + 0x04) = 1;
        }
        ++hidden;
    }
    // Also lock out any `hud_map*` Deco in GameLevel's frustum visibility list (level+0x210)
    void* level = *(void**)(g_base + OFF_GLOBAL_GAMELEVEL);
    if (level) {
        char* beg = *(char**)((char*)level + 0x210);
        char* end = *(char**)((char*)level + 0x218);
        if (beg && end > beg) {
            uintptr_t bytes = (uintptr_t)(end - beg);
            if ((bytes % 0x18u) == 0u && bytes <= 200000u * 0x18u) {
                for (char* it = beg; it < end; it += 0x18) {
                    void* ent = *(void**)(it + 0x08);
                    if (is_hud_map_deco(ent)) {
                        *(uint32_t*)(it + 0x00) = 3u;
                        *(int32_t*)(it + 0x10)  = 0x3fffffff;
                    }
                }
            }
        }
    }
    g_track_bounds.hud_map_cleaned = true;
    if (hidden > 0u) {
        ENG_DIAG("MinimapScene: suppressed %u hud_map* Deco entities from main 3D scene", hidden);
    }
}

static inline float compute_minimap_icon_scale(bool is_player, const EngineConfig& ec, float z=g_minimap_zoom) {
    float dot_cfg = (float)ec.minimap_dot_scale * 0.01f;
    if (dot_cfg < 0.20f) dot_cfg = 0.20f;
    if (dot_cfg > 1.00f) dot_cfg = 1.00f;
    float player_base = fmaxf(0.75f, fminf(1.0f, dot_cfg * 1.45f));

    if (!ec.minimap_overview || z <= 1.05f) {
        return is_player ? player_base : dot_cfg;
    }
    // In Overview mode, Minimap::Render draws icons in world meters (45m base radius), so
    // zooming orthoHalfHeight by `zoom = halfH / 300.0` shrinks icons by 1/zoom on screen.
    // Apply a smooth proportional screen-space scale so icons shrink cleanly without becoming
    // 1-pixel specks on massive circuits or overlapping blobs on compact circuits.
    float ov_factor = 1.0f / powf(z, 0.60f);
    if (ov_factor < 0.30f) ov_factor = 0.30f;
    if (ov_factor > 0.80f) ov_factor = 0.80f;
    float screen_scale = is_player
        ? (player_base * fmaxf(ov_factor * 1.32f, 0.45f))
        : (dot_cfg * ov_factor);
    return screen_scale * z;
}

static void apply_minimap_viewport_size(void* minimap, int32_t size_pct) {
    if (!minimap) return;
    if (size_pct < 50) size_pct = 50;
    if (size_pct > 250) size_pct = 250;

    auto* vp = (const int32_t*)minimap;
    if (!g_minimap_vp.valid || g_minimap_vp.cam != minimap) {
        int32_t l = vp[0], t = vp[1], r = vp[2], b = vp[3];
        if (r > l + 16 && b > t + 16 && r < 16384 && b < 16384) {
            g_minimap_vp.cam      = minimap;
            g_minimap_vp.left     = l;
            g_minimap_vp.top      = t;
            g_minimap_vp.right    = r;
            g_minimap_vp.bottom   = b;
            // Vanilla viewport is [0..0.25*W, 0.15*H..0.50*H] (0xa5f2a0..0xa5f328)
            g_minimap_vp.screenW  = r * 4;
            g_minimap_vp.screenH  = b * 2;
            g_minimap_vp.last_pct = 100;
            g_minimap_vp.valid    = true;
        }
    }
    if (!g_minimap_vp.valid) return;

    float base_w = (float)(g_minimap_vp.right - g_minimap_vp.left);
    float base_h = (float)(g_minimap_vp.bottom - g_minimap_vp.top);
    float scale  = (float)size_pct * 0.01f;
    float max_sx = (float)(g_minimap_vp.screenW - 4 - g_minimap_vp.left) / fmaxf(base_w, 1.0f);
    float max_sy = (float)(g_minimap_vp.screenH - 4 - g_minimap_vp.top)  / fmaxf(base_h, 1.0f);
    float eff    = fminf(scale, fminf(max_sx, max_sy));
    if (eff < 0.25f) eff = 0.25f;

    int32_t rect[4] = {
        g_minimap_vp.left,
        g_minimap_vp.top,
        g_minimap_vp.left + (int32_t)lroundf(base_w * eff),
        g_minimap_vp.top  + (int32_t)lroundf(base_h * eff)
    };
    if (g_minimap_vp.last_pct == size_pct &&
        vp[0] == rect[0] && vp[1] == rect[1] && vp[2] == rect[2] && vp[3] == rect[3]) {
        return;
    }
    ((void(*)(void*, const int32_t*))(g_base + OFF_CAM_SET_VIEWPORT))(minimap, rect);
    g_minimap_vp.last_pct = size_pct;
    ENG_DIAG("MinimapSize: pct=%d%% (eff=%.2fx) rect=[%d,%d,%d,%d] (base=[%d,%d,%d,%d])",
             size_pct, eff, rect[0], rect[1], rect[2], rect[3],
             g_minimap_vp.left, g_minimap_vp.top, g_minimap_vp.right, g_minimap_vp.bottom);
}

// Minimap::UpdateCamera (0x00A3D5B4 called at 0x00A68028):
//  - Live-updates on-screen minimap viewport size (`minimap_size_pct`) in BOTH modes.
//  - When `minimap_overview == 1`, replaces the rotating follow-player camera with a fixed
//    North-Up orthographic camera framing the entire track.
using FnMinimapUpdateCam = void(*)(void* minimap);
static FnMinimapUpdateCam orig_MinimapUpdateCam = nullptr;

static void hook_MinimapUpdateCam(void* minimap) {
    if (!minimap || !orig_MinimapUpdateCam) return;
    suppress_stray_hud_map_entities();
    const EngineConfig ec = ecfg_snapshot();
    apply_minimap_viewport_size(minimap, ec.minimap_size_pct);

    char* m = (char*)minimap;
    if (!ec.minimap_overview) {
        if (g_minimap_was_overview) {
            g_minimap_was_overview = false;
            *(float*)(m + 0x18c)   = -5000.0f;
            *(float*)(m + 0x190)   =  5000.0f;
            *(float*)(m + 0x194)   =  300.0f;
            *(uint8_t*)(m + 0x17c) = 1;
        }
        g_minimap_zoom = 1.0f;
        orig_MinimapUpdateCam(minimap);
        return;
    }

    if (!compute_track_bounds(minimap)) {
        g_minimap_zoom = 1.0f;
        orig_MinimapUpdateCam(minimap);
        return;
    }

    // Camera::GetAspectRatio (1baf8f4..918) uses inclusive pixel bounds.
    const auto* rect=(const int32_t*)minimap;
    int width=rect[2]-rect[0]+1, height=rect[3]-rect[1]+1;
    float projection=((float(*)(void*))(g_base+OFF_CAM_GET_ASPECT))(minimap);
    float aspect=width>1 && height>1 ? float(width)/height : projection;
    if (!(aspect>0.f) || !isfinite(aspect)) aspect=1.f;
    // An explicit projection aspect at +64 can be narrower than the rect.
    if (projection>0.f && isfinite(projection)) aspect=fminf(aspect,projection);
    if (width!=g_track_bounds.width || height!=g_track_bounds.height) {
        g_track_bounds.width=width; g_track_bounds.height=height;
        g_track_bounds.logged=false;
    }

    const float spanX = fmaxf(g_track_bounds.maxX - g_track_bounds.minX, 50.0f);
    const float spanY = fmaxf(g_track_bounds.maxY - g_track_bounds.minY, 50.0f);
    const float cx    = 0.5f * (g_track_bounds.minX + g_track_bounds.maxX);
    const float cy    = 0.5f * (g_track_bounds.minY + g_track_bounds.maxY);
    const float midZ  = 0.5f * (g_track_bounds.minZ + g_track_bounds.maxZ);
    // near=-10000, far=+10000, cam.z = max(midZ, 0) + 7000 => z_ndc > +0.55 for both track & z=0 icons
    const float cz    = fmaxf(midZ, 0.0f) + 7000.0f;

    // Fixed north-up projection. Use the same inset in screen pixels on
    // both axes, including the player's actual icon radius at this zoom.
    const float halfX=spanX*.5f, halfY=spanY*.5f;
    const float fit=fmaxf(halfY,halfX/aspect);
    float needHalfH=fit;
    for (int i=0;i<5;i++) {
        float icon=45.f*compute_minimap_icon_scale(true,ec,needHalfH/300.f);
        float pad=fmaxf(0.10f*needHalfH*fminf(aspect,1.f),icon+0.02f*needHalfH);
        needHalfH=fmaxf(halfY+pad,(halfX+pad)/aspect);
    }

    Vec3f lookDown{ 0.0f, 0.0f, -1.0f };
    Vec3f northUp { 0.0f, 1.0f,  0.0f };
    Quat4f fixed_q{ 0.0f, 0.0f, 0.0f, 1.0f };
    a8pp_call_x8_2(g_base + OFF_LOOK_DIR_QUAT, &fixed_q, &lookDown, &northUp);

    *(float*)(m + 0x20)   = cx;
    *(float*)(m + 0x24)   = cy;
    *(float*)(m + 0x28)   = cz;
    *(Quat4f*)(m + 0x2c)  = fixed_q;
    *(uint8_t*)(m + 0x3c) = 1; // viewDirty

    if (fabsf(*(float*)(m + 0x194) - needHalfH) > 0.5f ||
        fabsf(*(float*)(m + 0x190) - 10000.0f) > 1.0f ||
        !g_minimap_was_overview) {
        *(float*)(m + 0x18c)   = -10000.0f;
        *(float*)(m + 0x190)   =  10000.0f;
        *(float*)(m + 0x194)   =  needHalfH;
        *(uint8_t*)(m + 0x17c) = 1; // projDirty
    }
    g_minimap_was_overview = true;
    g_minimap_zoom = needHalfH / 300.0f;

    if (!g_track_bounds.logged) {
        g_track_bounds.logged = true;
        ENG_DIAG("MinimapOverview bounds=[%.0f..%.0f, %.0f..%.0f, z=%.0f..%.0f] hm=[%.0f..%.0f, %.0f..%.0f] source=%s rect=%dx%d aspect=%.3f center=%.1f/%.1f halfW=%.1f halfH=%.1f zoom=%.2fx",
                 g_track_bounds.minX, g_track_bounds.maxX,
                 g_track_bounds.minY, g_track_bounds.maxY,
                 g_track_bounds.minZ, g_track_bounds.maxZ,
                 g_track_bounds.hmMinX, g_track_bounds.hmMaxX,
                 g_track_bounds.hmMinY, g_track_bounds.hmMaxY,
                 g_track_bounds.has_route?"track":g_track_bounds.has_all_rp?"points":"hud",
                 width,height,aspect,cx,cy,needHalfH*aspect,needHalfH,g_minimap_zoom);
    }
}

// Minimap::CollectRacerDots (0x00A6B490, vt+0xA8):
//  1. Runs at FULL 60Hz with permanent-ordinal uniform selection up to `minimap_max_dots`
//     (16..2048) -> zero 15Hz stutter, zero rank-swap flicker!
//  2. Uses 60Hz interpolated tween (x, y) for throttled visible rail cars so every dot glides.
//  3. Applies user-configured `minimap_dot_scale` and proportional Overview icon scaling.
//  4. Appends all dots in ONE batch via engine's vector<MinimapDot>::insert (0x00A6B8F0).
using FnMinimapCollectDots = void(*)(void* gmr, void* outVec);
static FnMinimapCollectDots orig_MinimapCollectDots = nullptr;

static void hook_MinimapCollectDots(void* gmr, void* outVec) {
    if (!gmr || !outVec || !orig_MinimapCollectDots) return;
    const EngineConfig& ec = g_frame_ecfg;
    if (ec.hide_game_hud && is_large_race() && g_race_started && !g_in_restart) return;

    // Scale any pre-existing non-racer icons (roadblock barriers / drift gates / checkpoints) in Overview mode
    auto* vbeg = *(MinimapDot**)((char*)outVec + 0x00);
    auto* vend = *(MinimapDot**)((char*)outVec + 0x08);
    size_t pre_cnt = (vbeg && vend >= vbeg) ? (size_t)(vend - vbeg) : 0u;
    if (ec.minimap_overview && g_minimap_zoom > 1.05f && pre_cnt > 0u && pre_cnt <= 512u) {
        float sc = compute_minimap_icon_scale(false, ec);
        for (size_t k = 0; k < pre_cnt; ++k) {
            vbeg[k].scaleX *= sc;
            vbeg[k].scaleY *= sc;
        }
    }

    if (!is_large_race() || g_in_restart) {
        orig_MinimapCollectDots(gmr, outVec);
        auto* nbeg = *(MinimapDot**)((char*)outVec + 0x00);
        auto* nend = *(MinimapDot**)((char*)outVec + 0x08);
        size_t ncnt = (nbeg && nend >= nbeg) ? (size_t)(nend - nbeg) : 0u;
        for (size_t k = pre_cnt; k < ncnt; ++k) {
            float sc = compute_minimap_icon_scale(nbeg[k].type == 0u, ec);
            nbeg[k].scaleX *= sc;
            nbeg[k].scaleY *= sc;
        }
        return;
    }

    void* gm = *(void**)((char*)gmr + 0xdc58);
    if (!gm || !*(void***)gm) {
        orig_MinimapCollectDots(gmr, outVec);
        return;
    }
    void* results = ((void*(*)(void*))(*(void***)gm)[0x180 / 8])(gm);
    if (!results || !*(void***)results) {
        orig_MinimapCollectDots(gmr, outVec);
        return;
    }
    void** rvt = *(void***)results;
    uint32_t total = ((uint32_t(*)(void*))rvt[0x20 / 8])(results);
    if (total == 0u || total > 32768u) {
        orig_MinimapCollectDots(gmr, outVec);
        return;
    }

    void* player = *(void**)((char*)gmr + 0xdc60);
    void** gvt = *(void***)gmr;
    uintptr_t fn_build_dot = gvt ? (uintptr_t)gvt[0xb8 / 8] : 0;
    if (!fn_build_dot) {
        orig_MinimapCollectDots(gmr, outVec);
        return;
    }

    static constexpr uint32_t MAX_AI_BUF   = (uint32_t)MAX_TRACKED_AI;
    static constexpr uint32_t MAX_SPEC_BUF = 256u;
    static MinimapDot s_ai_buf[MAX_AI_BUF];
    static MinimapDot s_spec_buf[MAX_SPEC_BUF];

    uint32_t max_dots = (uint32_t)ec.minimap_max_dots;
    if (max_dots < 16u) max_dots = 16u;
    if (max_dots > MAX_AI_BUF) max_dots = MAX_AI_BUF;

    const float ai_scale  = compute_minimap_icon_scale(false, ec);
    const float pl_scale  = compute_minimap_icon_scale(true,  ec);

    MinimapDot player_dot{};
    uint32_t ai_cnt = 0;
    uint32_t spec_cnt = 0;
    bool has_player_dot = false;

    // Re-select ordinary AI at 10 Hz. Walk only the compact live rows
    // between selections: the player and team 3 can change slot each tick.
    auto* rows=FastUpdate::on()?FastUpdate::normal_rows(gm,results,total):nullptr;
    auto& set=FastUpdate::dots;
    uint64_t now=rows?mono_us():0;
    bool reuse=rows && set.owner==results && set.player==player && set.focus==g_focused_racer &&
        set.count==total && set.limit==max_dots && set.overview==bool(ec.minimap_overview) &&
        set.epoch==g_roster_epoch && now-set.time<100000;
    if(!reuse) {
        set.owner=rows?results:nullptr;
        if(rows) {
            set.player=player; set.focus=g_focused_racer; set.time=now;
            set.count=total; set.limit=max_dots; set.epoch=g_roster_epoch;
            set.overview=ec.minimap_overview;
            memset(set.bits,0,sizeof(set.bits));
            memset(set.selected,0,sizeof(set.selected));
        }
    }
    for (uint32_t i = 0; i < total; ++i) {
        char* res = rows ? rows+24*i : ((char*(*)(void*, uint32_t))rvt[0x28 / 8])(results, i);
        if (!res || *(uint32_t*)(res + 0x0c) != 0u) continue;
        void* racer = *(void**)res;
        if (!racer) continue;

        bool is_player = (racer == player);
        uint32_t team  = *(uint32_t*)(res + 0x08);
        bool is_special = (!is_player && team == 3u);
        bool ordinary=!is_player && !is_special && racer!=g_focused_racer;
        if(reuse && ordinary && !set.may_contain(racer)) continue;
        int idx = is_player ? -1 : managed_idx(racer);
        if(reuse && ordinary && (idx<0 || !set.selected[idx])) continue;

        if (!is_player && !is_special) {
            if (ai_cnt >= max_dots) continue;
            if (idx >= 0 && g_ai[idx].tier == SimTier::Parked) continue;
            if ((!reuse || !ordinary) && max_dots < total) {
                uint32_t ord = (idx >= 0 && g_ai[idx].ordinal > 0u) ? (uint32_t)(g_ai[idx].ordinal - 1u) : i;
                bool keep_uniform = ((((uint64_t)(ord + 1u) * (uint64_t)max_dots) / (uint64_t)total) !=
                                     (((uint64_t)ord * (uint64_t)max_dots) / (uint64_t)total));
                bool keep_near = (!ec.minimap_overview && idx >= 0 && max_dots < 256u &&
                                  racer_is_physical(g_ai[idx].racer) && ((g_ai[idx].ordinal & 3u) == 0u));
                if (!keep_uniform && !keep_near) continue;
            }
        } else if (is_special && spec_cnt >= MAX_SPEC_BUF) {
            continue;
        }

        void** car_vt = *(void***)racer;
        if (!car_vt || ((bool(*)(void*))car_vt[0x330 / 8])(racer)) continue;

        MinimapDot dot{};
        a8pp_call_x8_2(fn_build_dot, &dot, gmr, res);

        // Use 60Hz interpolated position for ALL throttled rail cars (both VisibleRail & off-screen HiddenRail!)
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tween_valid == 2 && a.tween_dur_ms > 0u && !a.rail_stepped) {
                int32_t el = (int32_t)(g_race_elapsed_ms - a.tween_step_ms);
                float alpha = (el <= 0) ? 0.0f : ((uint32_t)el >= a.tween_dur_ms ? 1.0f : (float)el / (float)a.tween_dur_ms);
                dot.x = a.tween_prev_pos.x + (a.tween_curr_pos.x - a.tween_prev_pos.x) * alpha;
                dot.y = a.tween_prev_pos.y + (a.tween_curr_pos.y - a.tween_prev_pos.y) * alpha;
            } else if (a.map_tween_valid == 2 && a.map_dur_ms > 0u) {
                int32_t el = (int32_t)(g_race_elapsed_ms - a.map_step_ms);
                float alpha = (el <= 0) ? 0.0f : ((uint32_t)el >= a.map_dur_ms ? 1.0f : (float)el / (float)a.map_dur_ms);
                dot.x = a.map_prev_pos.x + (a.map_curr_pos.x - a.map_prev_pos.x) * alpha;
                dot.y = a.map_prev_pos.y + (a.map_curr_pos.y - a.map_prev_pos.y) * alpha;
            }
        }

        float sc = is_player ? pl_scale : ai_scale;
        dot.scaleX *= sc;
        dot.scaleY *= sc;

        if (is_player) {
            player_dot = dot;
            has_player_dot = true;
        } else if (is_special) {
            s_spec_buf[spec_cnt++] = dot;
        } else {
            if(rows && !reuse && ordinary) {
                if(idx>=0) set.add(racer,idx);
                else set.owner=nullptr;
            }
            s_ai_buf[ai_cnt++] = dot;
        }
    }

    auto fn_insert = (void(*)(void*, MinimapDot*, const MinimapDot*, const MinimapDot*))(g_base + OFF_MINIMAP_VEC_INSERT);
    if (ai_cnt > 0u) {
        fn_insert(outVec, *(MinimapDot**)((char*)outVec + 0x08), s_ai_buf, s_ai_buf + ai_cnt);
    }
    if (spec_cnt > 0u) {
        fn_insert(outVec, *(MinimapDot**)((char*)outVec + 0x08), s_spec_buf, s_spec_buf + spec_cnt);
    }
    // Always push Player dot LAST so the player arrow draws cleanly on top of all opponents
    if (has_player_dot) {
        fn_insert(outVec, *(MinimapDot**)((char*)outVec + 0x08), &player_dot, &player_dot + 1);
    }
}

// UpdateFlyingHUDItems (0x00A68A2C called at 0x00A67FC0):
// Vanilla loops 2,048 racers calling 6 virtual methods + full RTTI DynamicCast(0x28e6790)!
// In large races, only update Player/Focused + visible in-frustum AI within 300m (and drop
// the redundant DynamicCast since hook_DrawFlying sets item+0x2c for the active marker cohort).
static FnGmrVoid orig_UpdateFlyingHudItems = nullptr;
static void hook_UpdateFlyingHudItems(void* gmr) {
    if (a8hud::skip_flying(gmr)) return;
    if (!gmr || !is_large_race() || g_in_restart) {
        if (orig_UpdateFlyingHudItems) orig_UpdateFlyingHudItems(gmr);
        return;
    }
    char* beg = *(char**)((char*)gmr + 0xa4d8);
    char* end = *(char**)((char*)gmr + 0xa4e0);
    void* focused = get_focused_racer();
    if (beg && end > beg && ((uintptr_t)(end - beg) % 0x38u) == 0u) {
        size_t n = (size_t)(end - beg) / 0x38u;
        if (n <= (size_t)MAX_TRACKED_AI + 64u) {
            for (size_t i = 0; i < n; ++i) {
                char* rec = beg + i * 0x38u;
                void* racer = *(void**)rec;
                char* item  = *(char**)(rec + 0x08);
                if (!racer || !item) continue;
                item[0x29] = rec[0x10];
                int idx = managed_idx(racer);
                if (idx >= 0) {
                    const auto& a = g_ai[idx];
                    if (a.tier == SimTier::Parked || a.tier == SimTier::Finished ||
                        !a.selected_for_render || !a.in_frustum || a.dist2 > 1200.0f * 1200.0f) {
                        item[0x28] = 0;
                        item[0x2c] = 0;
                        continue;
                    }
                }
                item[0x28] = (racer == focused) ? 1 : 0;
                void** vt = *(void***)racer;
                if (!vt) continue;
                Vec3f interp_pos{};
                Quat4f interp_rot{};
                bool has_interp_rot = false;
                if (idx >= 0 && get_interpolated_ai_pose(g_ai[idx], interp_pos, &interp_rot, &has_interp_rot)) {
                    memcpy(item, &interp_pos, 12);
                    if (has_interp_rot) {
                        memcpy(item + 0x0c, &interp_rot, 16);
                    } else {
                        const Quat4f* rot = ((const Quat4f*(*)(void*))vt[0xb0 / 8])(racer);
                        if (rot) memcpy(item + 0x0c, rot, 16);
                    }
                } else {
                    const Vec3f* pos = ((const Vec3f*(*)(void*))vt[0xa0 / 8])(racer);
                    if (pos) memcpy(item, pos, 12);
                    const Quat4f* rot = ((const Quat4f*(*)(void*))vt[0xb0 / 8])(racer);
                    if (rot) memcpy(item + 0x0c, rot, 16);
                }
                item[0x2a] = ((bool(*)(void*))vt[0x4d8 / 8])(racer) ? 1 : 0;
                item[0x2b] = ((bool(*)(void*))vt[0x330 / 8])(racer) ? 1 : 0;
                item[0x2c] = 0;
            }
        }
    }
    void** gvt = *(void***)gmr;
    if (gvt && gvt[0x110 / 8]) {
        ((void(*)(void*))gvt[0x110 / 8])(gmr);
    }
}

// TrackPosMgr::Update (0x014A417C called at 0x009EAF90) & UpdateRacerSegment (0x014A43D0):
// Skip spline projection for Parked AI and throttled Rail AI on ticks where they didn't step.
static bool trackFast;
using FnTrackPosUpdate = void(*)(void* mgr, float dt_ms);
static FnTrackPosUpdate orig_TrackPosUpdate = nullptr;
static void hook_TrackPosUpdate(void* mgr, float dt_ms) {
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    bool prev=trackFast;
    trackFast=FastUpdate::on();
    orig_TrackPosUpdate(mgr, dt_ms);
    trackFast=prev;
    if (t0) g_prof_tpos_us += mono_us() - t0;
}

using FnTrackPosWrongWay = void(*)(void* mgr, void* entry, float dt_ms);
static FnTrackPosWrongWay orig_TrackPosWrongWay = nullptr;
static void hook_TrackPosWrongWay(void* mgr, void* entry, float dt_ms) {
    if (is_large_race() && entry) {
        int idx = managed_idx(*(void**)entry);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
            if (a.want_rail && !racer_is_physical(a.racer)) return;
        }
    }
    orig_TrackPosWrongWay(mgr, entry, dt_ms);
}

using FnTrackPosSort = void(*)(void* begin, void* end, void* cmp);
static FnTrackPosSort orig_TrackPosSort = nullptr;
static void hook_TrackPosSort(void* begin, void* end, void* cmp) {
    if (is_large_race() && !g_in_restart && g_race_started) {
        if (g_ai_count > 2048 && (g_sim_tick & 3u) != 0u) return;
        if (g_ai_count > 1024 && (g_sim_tick & 1u) != 0u) return;
    }
    orig_TrackPosSort(begin, end, cmp);
}

// 14a4234..40: leave the native racer/vtable loads in place. AAPCS64
// permits x1/x2 at this BLR; x20 is the current 0x38-byte entry.
// Native lap time has already advanced. Bit 0 branches to 14a4268,
// the same continuation as two no-op WW/segment hooks.
struct TrackOrder {
    struct Row { void *racer,*progress; int idx; };
    Row rows[MAX_TRACKED_AI+16];
    uintptr_t first,last;
    unsigned epoch;
    bool same(uintptr_t begin,uintptr_t end,unsigned n) const {
        if(epoch!=g_roster_epoch || first!=begin || last!=end) return false;
        for(unsigned i=0;i<n;i++) {
            auto* p=(void*)(begin+i*0x38);
            if(a8audit::at<void*>(p,0)!=rows[i].racer || a8audit::at<void*>(p,8)!=rows[i].progress)
                return false;
        }
        return true;
    }
    bool ranks_current(unsigned n,unsigned seed) const {
        for(unsigned i=0;i<n;i++) {
            auto* p=(char*)rows[i].progress;
            if(!p || a8audit::at<unsigned>(p,0x2c)!=(seed ^ i ^ unsigned(uintptr_t(p+0x2c))))
                return false;
        }
        return true;
    }
};
static TrackOrder trackOrder;
extern "C" __attribute__((used,visibility("hidden")))
unsigned a8_tp_check(void* r,uintptr_t entry,unsigned (*fn)(void*)) {
    if(!trackFast || uintptr_t(fn)!=g_base+0x14df3a4 || protected_racer(r) || g_in_restart)
        return fn(r);
    if(a8audit::at<uint8_t>(r,0x293)&1) return 1;
    auto& t=trackOrder;
    int idx=-1;
    if(t.epoch==g_roster_epoch && entry>=t.first && entry<t.last && (entry-t.first)%0x38==0) {
        auto& slot=t.rows[(entry-t.first)/0x38];
        if(slot.racer==r) {
            if(slot.idx<0) slot.idx=find_by_racer(r);
            idx=slot.idx;
        }
    } else idx=find_by_racer(r);
    if(idx<0 || idx>=g_ai_count || g_ai[idx].racer!=r) return 0;
    const auto& a=g_ai[idx];
    return a.tier==SimTier::Parked || a.tier==SimTier::Finished ||
           (a.want_rail && a.pending_ms && !racer_is_physical(r));
}
__attribute__((naked)) static void tp_check_relay() {
    asm volatile("mov x1, x20\n" "mov x2, x8\n" "b a8_tp_check\n");
}

static uintptr_t track_sort_resume(void* b,void* e,void* cmp,void* mgr) {
    constexpr unsigned writeback=0x14a428c,done=0x14a41ac;
    auto& t=trackOrder;
    uintptr_t begin=uintptr_t(b),end=uintptr_t(e);
    if(!trackFast || !mgr || !begin || (begin&7) || end<=begin ||
       (end-begin)%0x38 || (end-begin)/0x38>MAX_TRACKED_AI+16 ||
       a8audit::at<void*>(mgr,0x20)!=b || a8audit::at<void*>(mgr,0x28)!=e) {
        t.first=0;
        hook_TrackPosSort(b,e,cmp);
        return g_base+writeback;
    }
    unsigned n=(end-begin)/0x38;
    if(((g_ai_count>2048 && (g_sim_tick&3)) || (g_ai_count>1024 && (g_sim_tick&1))) &&
       t.same(begin,end,n)) {
        // A callback may have also written a rank. Only elide byte-for-byte
        // redundant stores, including the first row's zero-based rank.
        return g_base+(t.ranks_current(n,a8audit::at<unsigned>((void*)g_base,0x28e310c)) ? done : writeback);
    }
    // Changed membership/order requires a real sort even on a throttle tick.
    orig_TrackPosSort(b,e,cmp);
    t.first=begin; t.last=end; t.epoch=g_roster_epoch;
    for(unsigned i=0;i<n;i++) {
        auto* p=(char*)b+i*0x38;
        auto& row=t.rows[i];
        void* racer=a8audit::at<void*>(p,0);
        if(row.racer!=racer || row.idx<0 || row.idx>=g_ai_count ||
           g_ai[row.idx].racer!=racer) row.idx=-1;
        row.racer=racer;
        row.progress=a8audit::at<void*>(p,8);
    }
    return g_base+writeback;
}

using FnTrackPosUpdateSeg = void(*)(void* mgr, void* entry, uint32_t dt_ms);
static FnTrackPosUpdateSeg orig_TrackPosUpdateSeg = nullptr;
static void hook_TrackPosUpdateSeg(void* mgr, void* entry, uint32_t dt_ms) {
    if (is_large_race() && entry) {
        int idx = managed_idx(*(void**)entry);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
            if (a.want_rail && a.pending_ms > 0u && !racer_is_physical(a.racer)) return;
        }
    }
    orig_TrackPosUpdateSeg(mgr, entry, dt_ms);
}

static uintptr_t gm_loop_head_decide(void* gameMode, void* info, uint32_t dt, void** row) {
    g_current_row = row; // valid only during the measured GameMode update
    const uintptr_t run_pc  = g_base + OFF_GM_LOOP_AI_HEAD + 4u;
    const uintptr_t skip_pc = g_base + OFF_GM_LOOP_AI_NEXT;
    if (!is_large_race() || g_in_restart || !gameMode || !info) return run_pc;
    void* racer = *(void**)info;
    int idx = managed_idx(racer);
    if (idx < 0) return run_pc;
    auto& a = g_ai[idx];
    if (a.non_rail) return run_pc;
    if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return skip_pc;
    const bool phys = racer_is_physical(racer);
    if (a.eliminated) return phys ? run_pc : skip_pc;
    if (g_cur_race_mode == 1 && !racer_is_visible_entity(racer)) {
        return phys ? run_pc : skip_pc;
    }
    if (!phys && a.want_rail && *(void**)((char*)info + 0x20) == nullptr) {
        void* ctrl = *(void**)((char*)info + 0x08);
        if (ctrl && a.ctrl == ctrl && (*(float*)((char*)ctrl + 0x218) > 0.0f)) {
            const EngineConfig& ec = g_frame_ecfg;
            uint32_t div = 1u;
            if (ec.hidden_rail_div > 1 && a.tier == SimTier::HiddenRail && !a.selected_for_render) {
                float wake_d = (float)ec.phys_wake_dist_m;
                if (!(a.in_frustum && a.dist2 <= wake_d * wake_d)) {
                    div = effective_hidden_rail_div(a, ec, true);
                }
            } else if (a.selected_for_render) {
                div = visible_rail_div(a, ec);
            }
            if (div > 1u && ((g_sim_tick + a.ordinal) % div) != 0u) {
                bool need_2e8 = (*(void**)((char*)info + 0x18) != nullptr) && (((g_sim_tick + a.ordinal) & 7u) == 0u);
                bool need_308 = (a.selected_for_render != 0) && (((g_sim_tick + a.ordinal) & 15u) == 0u);
                if (!need_2e8 && !need_308) {
                    a.pending_ms       += dt;
                    a.stats_pending_ms += dt;
                    return skip_pc;
                }
            }
        }
    }
    return run_pc;
}

// GameModeBase::+0x2F0 (0x00A44ED8): dynamic_casts info->ctrl to PlayerInputController (only succeeds for player!)
static uintptr_t gm_ai_tail_decide(void* gameMode, void* info) {
    const uintptr_t run_pc  = g_base + OFF_GM_LOOP_AI_TAIL + 4u;
    const uintptr_t skip_pc = g_base + OFF_GM_LOOP_AI_NEXT;
    if (!is_large_race() || !gameMode || !info) return run_pc;
    void* player = *(void**)((char*)gameMode + 0x118);
    void* r      = *(void**)info;
    if (!r || r == player) return run_pc;
    int idx = managed_idx(r);
    if (idx < 0) return run_pc;
    const auto& a = g_ai[idx];
    if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return skip_pc;
    if (!racer_is_physical(r)) {
        bool need_2e8 = (*(void**)((char*)info + 0x18) != nullptr) && (((g_sim_tick + a.ordinal) & 7u) == 0u);
        bool need_308 = (a.selected_for_render != 0) && (((g_sim_tick + a.ordinal) & 15u) == 0u);
        if (!need_2e8 && !need_308) return skip_pc;
    }
    return run_pc;
}

static FnCheckCloseOvertake orig_GmPlayerCtrl = nullptr;
static void hook_GmPlayerCtrl(void* gameMode, void* info, uint32_t dt) {
    if (is_large_race() && gameMode && info) {
        void* player = *(void**)((char*)gameMode + 0x118);
        void* r      = *(void**)info;
        if (r && player && r != player) return;
    }
    orig_GmPlayerCtrl(gameMode, info, dt);
}

// GameModeBase::+0x308 (0x00A453EC): AI rival/nemesis indicator RTTI cast + stats check (2047x/frame!)
static FnCheckCloseOvertake orig_GmRivalFlag = nullptr;
static void hook_GmRivalFlag(void* gameMode, void* info, uint32_t dt) {
    if (is_large_race() && gameMode && info) {
        void* r = *(void**)info;
        int idx = managed_idx(r);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished || !a.selected_for_render) return;
            if (((g_sim_tick + a.ordinal) & 15u) != 0u) return;
        }
    }
    orig_GmRivalFlag(gameMode, info, dt);
}

// GameModeBase::+0x310 (0x00A4549C): Objectives/BonusGoal check — completely ignores info, ran 2048x/tick!
static FnGameModeInfo orig_GmObjectives = nullptr;
static void hook_GmObjectives(void* gameMode, void* info) {
    if (is_large_race()) {
        if (g_last_gm310_tick != 0 && (g_sim_tick - g_last_gm310_tick) < 4u) return;
        g_last_gm310_tick = g_sim_tick ? g_sim_tick : 1u;
    }
    orig_GmObjectives(gameMode, info);
}

// GameModeBase::+0x328 (0x00A459B8): Event/Mission tracker — completely ignores info, ran 2048x/tick!
static FnGameModeInfo orig_GmMissions = nullptr;
static void hook_GmMissions(void* gameMode, void* info) {
    if (is_large_race()) {
        if (g_last_gm328_tick != 0 && (g_sim_tick - g_last_gm328_tick) < 4u) return;
        g_last_gm328_tick = g_sim_tick ? g_sim_tick : 1u;
    }
    orig_GmMissions(gameMode, info);
}

// The native grader takes x1=record, x2=camera position, s0=projection scale.
// x0 is unused and can be stale at 0x9eb434.
using FnGrade = uint32_t(*)(void*, void*, const Vec3f*, float);
static FnGrade orig_Grade;
static uint32_t hook_Grade(void* arg, void* record, const Vec3f* camera, float scale) {
    uint32_t grade = orig_Grade(arg, record, camera, scale);
    if (!is_large_race() || grade < 2 || !record || !valid_pos(camera)) return grade;
    void* ent = *(void**)((char*)record + 8);
    int i = managed_idx(ent);
    if (i < 0 || g_ai[i].tier == SimTier::Parked || g_ai[i].tier == SimTier::Finished) return grade;
    auto* pos = entity_get_pos(ent);
    float far_m = (float)g_frame_ecfg.far_horizon_m;
    return valid_pos(pos) && distance2(*camera, *pos) <= far_m * far_m ? 0u : grade;
}

static void rebuild_live_entities(void* level) {
    uint32_t stamp = ++g_live_ent_stamp;
    if (stamp <= 1) {
        memset(g_live_ent_stamps, 0, sizeof(g_live_ent_stamps));
        stamp = g_live_ent_stamp = 1;
    }
    void** begin = *(void***)((char*)level + 0x140);
    void** end   = *(void***)((char*)level + 0x148);
    if (!begin || end <= begin || (uintptr_t)(end - begin) > (uintptr_t)LIVE_ENT_CAP) return;
    g_last_ent_count = (size_t)(end - begin);
    for (void** p = begin; p < end; ++p) {
        void* ent = *p;
        if (!ent) continue;
        uint32_t h = (uint32_t)((((uintptr_t)ent >> 4) ^ ((uintptr_t)ent >> 16)) * 2654435761u) & (LIVE_ENT_CAP - 1);
        for (uint32_t step = 0; step < 64; ++step) {
            uint32_t slot = (h + step) & (LIVE_ENT_CAP - 1);
            if (g_live_ent_stamps[slot] != stamp || g_live_ent_keys[slot] == ent) {
                g_live_ent_keys[slot] = ent;
                g_live_ent_stamps[slot] = stamp;
                break;
            }
        }
    }
}

static bool entity_is_live(const void* ent) {
    if (!ent || !g_live_ent_stamp) return false;
    uint32_t h = (uint32_t)((((uintptr_t)ent >> 4) ^ ((uintptr_t)ent >> 16)) * 2654435761u) & (LIVE_ENT_CAP - 1);
    for (uint32_t step = 0; step < 64; ++step) {
        uint32_t slot = (h + step) & (LIVE_ENT_CAP - 1);
        if (g_live_ent_stamps[slot] != g_live_ent_stamp) return false;
        if (g_live_ent_keys[slot] == ent) return true;
    }
    return false;
}

static Vec3f g_inst_eye;
static bool g_inst_eye_valid;
static void select_visible_cohort_for_frame(void* level) {
    g_inst_eye_valid=false;
    if (!is_large_race() || g_ai_count <= 0) return;
    rebuild_live_entities(level);

    void* focused = get_focused_racer();
    void* ref_racer = (focused && entity_is_live(focused)) ? focused
                    : ((g_player_racer && entity_is_live(g_player_racer)) ? g_player_racer : nullptr);
    const Vec3f* fpos = entity_get_pos(ref_racer);
    if (!valid_pos(fpos)) return;

    // Fetch live active Camera Frustum & verified world basis (0x1baf924..0x1bafbe4):
    //   cam+0x20 = pos, cam+0x40 = forward, cam+0x4c = up, cam+0x58 = horizontal side, cam+0x19c = Frustum
    const void* frustum = nullptr;
    Vec3f cam_pos = *fpos;
    Vec3f cam_fwd{0.f, 0.f, 0.f};
    Vec3f cam_side{0.f, 0.f, 0.f};
    bool has_cam_basis = false;
    a8fc::Vec3 fc_pos_v{};
    const bool fc_on = a8fc::get_freecam_pos(&fc_pos_v);
    void* cam = fc_on ? *(void**)((char*)level + 0xb0) : nullptr;
    if (!cam) {
        void** rend_pp = *(void***)(g_base + OFF_GLOBAL_RENDERER_PP);
        void* rend = rend_pp ? *rend_pp : nullptr;
        if (rend) {
            void** rvt = *(void***)rend;
            cam = rvt ? ((void*(*)(void*))rvt[0x88 / 8])(rend) : nullptr;
        }
    }
    if (cam) {
        frustum = (const char*)cam + 0x19c;
        const auto* cp = (const Vec3f*)((const char*)cam + 0x20);
        const auto* cf = (const Vec3f*)((const char*)cam + 0x40);
        const auto* cs = (const Vec3f*)((const char*)cam + 0x58);
        if (valid_pos(cp) && valid_pos(cf) && valid_pos(cs)) {
            float f2 = cf->x * cf->x + cf->y * cf->y + cf->z * cf->z;
            float s2 = cs->x * cs->x + cs->y * cs->y + cs->z * cs->z;
            if (f2 > 0.25f && s2 > 0.25f) {
                cam_pos = *cp;
                cam_fwd = *cf;
                cam_side = *cs;
                has_cam_basis = true;
            }
        }
    }
    if (fc_on) {
        cam_pos = { fc_pos_v.x, fc_pos_v.y, fc_pos_v.z };
    }
    auto fn_cull_sphere = (int(*)(const void*, const Vec3f*, float))(g_base + OFF_FRUSTUM_CULL_SPHERE);

    const EngineConfig& ec = g_frame_ecfg;
    int max_vis = ec.adaptive_vis_enabled ? (int)g_adaptive_max_vis : ec.max_vis_cars;
    if (max_vis < 16) max_vis = 16;
    if (max_vis > MAX_TRACKED_AI) max_vis = MAX_TRACKED_AI;
    const float far_m      = (float)ec.far_horizon_m;
    const float HORIZON_R2 = far_m * far_m;
    const float rail_max_m = (ec.rail_max_vis_m > 0) ? (float)ec.rail_max_vis_m : far_m;
    const float RAIL_MAX_R2 = rail_max_m * rail_max_m;
    static constexpr int   NUM_BANDS  = 5;
    static constexpr int   NUM_SECS   = 4;
    struct Candidate { uint32_t priority; int idx; };
    static Candidate close_cands[MAX_TRACKED_AI];
    static Candidate bucket_pool[MAX_TRACKED_AI];
    struct SelResult {
        uint32_t priority;
        uint8_t  kind; // 0=skip, 1=close, 2=bucket
        uint8_t  band;
        uint8_t  sec;
        uint8_t  pad;
    };
    static SelResult g_sel_res[MAX_TRACKED_AI];

    int close_cnt = 0;
    int counts[NUM_BANDS][NUM_SECS]{}, used[NUM_BANDS][NUM_SECS]{};
    int sec_cand[NUM_SECS]{}, sec_sel[NUM_SECS]{};
    int selected = 0, far_sel = 0;

    // GameLevel::Render 9ed3f8/9ed430 binds level+b0 before the entity
    // queue. EndRace fixed shots can be far from the focused racer.
    // Keep the simulation, fade and LOD reference independent of the slider.
    {
        const char* mainCam=*(const char**)((char*)level+0xb0);
        const Vec3f* eye=mainCam?(const Vec3f*)(mainCam+0x20):nullptr;
        if(!eye && has_cam_basis) eye=&cam_pos;
        if(valid_pos(eye)) { g_inst_eye=*eye; g_inst_eye_valid=true; }
    }
    const float bike_cull_m      = (float)ec.bike_cull_dist_m;
    const float bike_cull_r2     = bike_cull_m * bike_cull_m;
    const float bike_cull_hyst_r2 = (bike_cull_m + 5.0f) * (bike_cull_m + 5.0f);
    const Vec3f dref = fc_on ? cam_pos : *fpos;
    const float max_fade_m = g_fade_lead_m + g_fade_cam_back_m + (float)ec.rail_fade_dist_m * g_fade_speed_scale;
    const float fade_r2 = max_fade_m * max_fade_m;
    // A guaranteed fit avoids even the sector projection. If some slots
    // are parked, also check the actual live set before filling any bucket.
    const bool fits_all = fc_on && max_vis >= g_ai_count;
    const bool cull_far = fc_on && has_cam_basis && cam == a8fc::g_fc_main_cam &&
        a8fc::g_fc_in_render && !*((uint8_t*)cam+0x3c) && !*((uint8_t*)cam+0x17c) &&
        !(((uint32_t(*)(void*))(g_base+OFF_CAM_IS_DIRTY))(cam)&1u);
    // CullSphere lazily builds its planes at +4c. Do this on GT, never
    // in two workers concurrently.
    if (frustum && *((const uint8_t*)frustum+0x4c)) fn_cull_sphere(frustum, &cam_pos, 1.f);
    g_last_fc_out = 0;
    g_last_fc_direct = false;
    auto eval_range = [&](int, int beg, int end) {
        for (int i = beg; i < end; ++i) {
            g_sel_res[i].kind = 0;
            g_sel_res[i].pad  = 0;
            auto& a = g_ai[i];
            a.rendered = false;
            const bool reenter = !a.visible_this_pass;
            a.visible_this_pass = true;
            if (!a.racer || a.racer == focused || a.racer == g_player_racer) continue;
            a.ever_visible = a.selected_for_render;
            if (!a.ever_visible) a.tween_valid = 0;
            a.selected_for_render = 0;
            a.in_frustum          = 0;
            a.allow_shadow        = 0;
            a.allow_refl          = 0;
            a.allow_fx            = 0;
            a.allow_lights        = 0;
            a.target_lod          = 5;
            float prev_alpha      = (a.fade_alpha >= 0.0f && a.fade_alpha <= 1.0f) ? a.fade_alpha : 1.0f;
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished || !entity_is_live(a.racer)) {
                a.ever_visible = 0;
                a.fade_alpha   = 1.0f;
                a.fade_nocoll  = 0;
                continue;
            }

            const Vec3f* p = entity_get_pos(a.racer);
            if (!valid_pos(p)) continue;
            float dx = p->x - dref.x;
            float dy = p->y - dref.y;
            float dz = p->z - dref.z;
            float d2 = dx * dx + dy * dy + dz * dz;
            a.dist2 = d2;
            if(g_inst_eye_valid) a.inst_dist2=distance2(*p,g_inst_eye);

            bool in_f = (!frustum || fn_cull_sphere(frustum, p, 4.5f) != 1);
            a.in_frustum = in_f ? 1 : 0;
            bool phys = racer_is_physical(a.racer);
            if (ec.bike_cull_dist_m > 0 && a.is_bike && !phys) {
                const float bd2 = g_inst_eye_valid ? a.inst_dist2 : d2;
                const float lim_r2 = a.ever_visible ? bike_cull_hyst_r2 : bike_cull_r2;
                if (bd2 > lim_r2) {
                    a.ever_visible = 0;
                    a.fade_alpha   = 1.0f;
                    a.fade_nocoll  = 0;
                    g_sel_res[i].pad = 1;
                    continue;
                }
            }
            if (reenter && (!fc_on || d2 < 120.f*120.f)) a.refresh_transform = true;
            if (fc_on) {
                a.fade_alpha  = 1.0f;
                a.fade_nocoll = 0;
                if (d2 < 120.f * 120.f) {
                    g_sel_res[i] = {(uint32_t)(d2 * 64.f), 1, 0, 0, 0};
                    continue;
                }
            } else {
                if (d2 > HORIZON_R2) {
                    a.ever_visible = 0;
                    a.fade_alpha   = 1.0f;
                    a.fade_nocoll  = 0;
                    continue;
                }
                if (!phys) {
                    if (d2 > RAIL_MAX_R2) {
                        a.ever_visible = 0;
                        a.fade_alpha   = 1.0f;
                        a.fade_nocoll  = 0;
                        continue;
                    }
                    if (ec.rail_fade_enabled) {
                        float target = compute_nocoll_fade_target(dx, dy, dz, d2, ec);
                        a.fade_alpha = step_nocoll_fade(prev_alpha, a.fade_nocoll, true, target,
                                                        g_fade_dt_sec, a.ever_visible != 0);
                        if (a.fade_alpha < 0.015f) {
                            a.fade_alpha   = 0.0f;
                            a.ever_visible = 0;
                            continue;
                        }
                    } else {
                        a.fade_alpha  = 1.0f;
                        a.fade_nocoll = 0;
                        if (ec.rail_min_vis_m > 0) {
                            float eff_d2  = compute_nocoll_eff_d2(dx, dy, dz, d2);
                            float base_m  = (float)ec.rail_min_vis_m;
                            float hyst_m  = (base_m > 10.0f) ? (base_m - 10.0f) : 0.0f;
                            float floor_m = (a.ever_visible && g_fade_speed_scale <= 1.25f) ? hyst_m : base_m;
                            if (eff_d2 < floor_m * floor_m) continue;
                        }
                    }
                } else if (ec.rail_fade_enabled) {
                    bool invuln = (d2 <= fade_r2) && racer_is_invulnerable(a.racer);
                    float target = invuln ? compute_nocoll_fade_target(dx, dy, dz, d2, ec) : 1.0f;
                    a.fade_alpha = step_nocoll_fade(prev_alpha, a.fade_nocoll, invuln, target,
                                                    g_fade_dt_sec, a.ever_visible != 0);
                    if (a.fade_alpha < 0.015f) {
                        a.fade_alpha   = 0.0f;
                        a.ever_visible = 0;
                        continue;
                    }
                } else {
                    a.fade_alpha  = 1.0f;
                    a.fade_nocoll = 0;
                }

                bool close = phys && d2 < 45.f * 45.f;
                if (!in_f && !close) continue;
                if (close) {
                    g_sel_res[i] = {(uint32_t)(d2 * 64.f), 1, 0, 0, 0};
                    continue;
                }
            }
            // Use a generous sphere covering both interpolated endpoints.
            // A missing/currently changing camera must always fail open.
            if (fc_on && cull_far && !in_f && d2 > 240.f*240.f && !phys && !a.non_rail &&
                d2 > (float)ec.lod2_dist_m * (float)ec.lod2_dist_m) {
                float radius = 24.f;
                if (a.tween_valid >= 1) {
                    float r2 = distance2(*p, a.tween_curr_pos);
                    if (a.tween_valid >= 2) r2 = fmaxf(r2, distance2(*p, a.tween_prev_pos));
                    radius += sqrtf(r2);
                }
                if (isfinite(radius) && fn_cull_sphere(frustum, p, radius) == 1)
                    a.visible_this_pass = false;
            }
            if (reenter && a.visible_this_pass) a.refresh_transform = true;
            if (fits_all) {
                g_sel_res[i] = {0, 2, (uint8_t)(d2 >= 240.f*240.f ? 2 : 1), 0, 0};
                continue;
            }
            int b = d2 < 80.f * 80.f ? 0 : d2 < 240.f * 240.f ? 1 :
                    d2 < 600.f * 600.f ? 2 : d2 < 1500.f * 1500.f ? 3 : 4;
            int sec = 1;
            if (has_cam_basis) {
                float rx = p->x - cam_pos.x;
                float ry = p->y - cam_pos.y;
                float rz = p->z - cam_pos.z;
                float zc = fabsf(rx * cam_fwd.x + ry * cam_fwd.y + rz * cam_fwd.z);
                float xc = rx * cam_side.x + ry * cam_side.y + rz * cam_side.z;
                float sx = xc / fmaxf(zc, 1.0f);
                sec = (sx < -0.35f) ? 0 : (sx < 0.0f) ? 1 : (sx < 0.35f) ? 2 : 3;
            }
            uint32_t priority;
            if (b == 0) {
                float eff_d2 = a.ever_visible ? (d2 * 0.85f) : d2;
                priority = (uint32_t)(eff_d2 * 64.f);
            } else {
                uint32_t h = (a.ordinal * 2654435761u) >> 2;
                constexpr uint32_t kHyst = 0x04000000u;
                priority = a.ever_visible ? (h > kHyst ? h - kHyst : 0u) : h;
            }
            g_sel_res[i] = {priority, 2, (uint8_t)b, (uint8_t)sec, 0};
        }
    };
    if (ec.mt_worker_enabled && g_ai_count >= 128) {
        a8mt::parallel_for(g_ai_count, 64, eval_range);
    } else {
        eval_range(0, 0, g_ai_count);
    }
    int live_candidates = 0;
    if (fc_on) {
        for (int i=0; i<g_ai_count; ++i) live_candidates += !!g_sel_res[i].kind;
    }
    if (fc_on && max_vis >= live_candidates) {
        g_last_fc_direct = true;
        for (int i=0; i<g_ai_count; ++i) {
            const auto& r = g_sel_res[i];
            if (!r.kind) continue;
            auto& a = g_ai[i];
            a.refresh_transform |= !a.ever_visible;
            a.selected_for_render = 1;
            ++selected;
            if (r.band >= 2) ++far_sel;
        }
    } else {
        for (int i = 0; i < g_ai_count; ++i) {
            const auto& r = g_sel_res[i];
            if (r.kind == 1) {
                close_cands[close_cnt++] = {r.priority, i};
            } else if (r.kind == 2) {
                ++sec_cand[r.sec];
                ++counts[r.band][r.sec];
            }
        }
        int bucket_off[NUM_BANDS][NUM_SECS]{}, write_pos[NUM_BANDS][NUM_SECS]{};
        {
            int off = 0;
            for (int b = 0; b < NUM_BANDS; ++b) {
                for (int s = 0; s < NUM_SECS; ++s) {
                    bucket_off[b][s] = off;
                    write_pos[b][s]  = off;
                    off += counts[b][s];
                }
            }
        }
        for (int i = 0; i < g_ai_count; ++i) {
            const auto& r = g_sel_res[i];
            if (r.kind == 2) {
                bucket_pool[write_pos[r.band][r.sec]++] = {r.priority, i};
            }
        }

        auto cmp_cand = [](const void* l, const void* r) {
            auto& x = *(const Candidate*)l;
            auto& y = *(const Candidate*)r;
            return x.priority == y.priority ? x.idx - y.idx : (x.priority < y.priority ? -1 : 1);
        };

        // 1) Always guarantee solid Bullet cars right around the player (<45m, capped at 112)
        if (close_cnt > 1) qsort(close_cands, close_cnt, sizeof(Candidate), cmp_cand);
        int close_cap = fc_on ? max_vis : (max_vis < ec.max_phys_cars ? max_vis : ec.max_phys_cars);
        for (int k = 0; k < close_cnt && selected < close_cap; ++k) {
            auto& a = g_ai[close_cands[k].idx];
            a.refresh_transform |= !a.ever_visible;
            a.selected_for_render = 1;
            ++selected;
        }

        // 2) Sort each (distance band, horizontal screen sector) bucket
        for (int b = 0; b < NUM_BANDS; ++b) {
            for (int s = 0; s < NUM_SECS; ++s) {
                if (counts[b][s] > 1) qsort(&bucket_pool[bucket_off[b][s]], counts[b][s], sizeof(Candidate), cmp_cand);
            }
        }

        // Fair horizontal water-filling within a band: every populated screen strip (left road,
        // broken bridge, center, right highway) gets equal share; unused strips spill immediately.
        auto take_band = [&](int b, int quota) {
            while (quota > 0 && selected < max_vis) {
                int active = 0;
                for (int s = 0; s < NUM_SECS; ++s) {
                    if (used[b][s] < counts[b][s]) ++active;
                }
                if (active == 0) break;
                int per = quota / active;
                if (per < 1) per = 1;
                for (int s = 0; s < NUM_SECS && quota > 0 && selected < max_vis; ++s) {
                    int avail = counts[b][s] - used[b][s];
                    if (avail <= 0) continue;
                    int n = avail < per ? avail : per;
                    if (n > quota) n = quota;
                    if (n > max_vis - selected) n = max_vis - selected;
                    for (int k = 0; k < n; ++k) {
                        auto& a = g_ai[bucket_pool[bucket_off[b][s] + used[b][s]++].idx];
                        a.refresh_transform |= !a.ever_visible;
                        a.selected_for_render = 1;
                        ++sec_sel[s];
                        if (b >= 2) ++far_sel;
                        ++selected;
                    }
                    quota -= n;
                }
            }
        };

        // 720-car dense highway distribution across 0..3500m with fair horizontal & depth water-filling
        int rem_budget = max_vis - selected;
        constexpr int shares[NUM_BANDS] = {22, 24, 22, 18, 14};
        for (int b = 0; b < NUM_BANDS && selected < max_vis; ++b) {
            take_band(b, rem_budget * shares[b] / 100);
        }
        while (selected < max_vis) {
            int active = 0;
            for (int b = 0; b < NUM_BANDS; ++b) {
                for (int s = 0; s < NUM_SECS; ++s) {
                    if (used[b][s] < counts[b][s]) { ++active; break; }
                }
            }
            if (active == 0) break;
            int rem = max_vis - selected;
            int per = rem / active;
            if (per < 1) per = 1;
            for (int b = 0; b < NUM_BANDS && selected < max_vis; ++b) {
                take_band(b, per);
            }
        }
    }
    for (int s = 0; s < NUM_SECS; ++s) {
        g_last_sec_cand[s] = sec_cand[s];
        g_last_sec_sel[s]  = sec_sel[s];
    }

    // 3) Progressive Mesh LOD & Shadow/Reflection/FX/Lights budget driven by EngineConfig
    static constexpr int TOP_NEAR_CAP = 256;
    int top_limit = ec.lod2_max_cars;
    if (ec.lod1_max_cars > top_limit) top_limit = ec.lod1_max_cars;
    if (ec.shadow_max_cars > top_limit) top_limit = ec.shadow_max_cars;
    if (ec.refl_max_cars > top_limit) top_limit = ec.refl_max_cars;
    if (ec.fx_max_cars > top_limit) top_limit = ec.fx_max_cars;
    if (ec.lights_max_cars > top_limit) top_limit = ec.lights_max_cars;
    if (top_limit > TOP_NEAR_CAP) top_limit = TOP_NEAR_CAP;

    float max_near_m = (float)ec.lod2_dist_m + 10.0f;
    if (max_near_m < 85.0f) max_near_m = 85.0f;
    float max_near_r2 = max_near_m * max_near_m;

    int   top_idx[TOP_NEAR_CAP];
    float top_d2[TOP_NEAR_CAP];
    int   top_cnt = 0;

    if (top_limit > 0) {
        for (int i = 0; i < g_ai_count; ++i) {
            const auto& a = g_ai[i];
            if (a.racer == focused || a.racer == g_player_racer || !a.selected_for_render || a.dist2 > max_near_r2) continue;
            float d = a.dist2;
            if (top_cnt < top_limit) {
                int p = top_cnt++;
                while (p > 0 && top_d2[p - 1] > d) {
                    top_d2[p]  = top_d2[p - 1];
                    top_idx[p] = top_idx[p - 1];
                    --p;
                }
                top_d2[p]  = d;
                top_idx[p] = i;
            } else if (d < top_d2[top_limit - 1]) {
                int p = top_limit - 1;
                while (p > 0 && top_d2[p - 1] > d) {
                    top_d2[p]  = top_d2[p - 1];
                    top_idx[p] = top_idx[p - 1];
                    --p;
                }
                top_d2[p]  = d;
                top_idx[p] = i;
            }
        }
    }

    const float lod1_r2   = (float)ec.lod1_dist_m * (float)ec.lod1_dist_m;
    const float lod2_r2   = (float)ec.lod2_dist_m * (float)ec.lod2_dist_m;
    const float shadow_r2 = fmaxf(55.0f * 55.0f, lod2_r2);
    const float refl_r2   = fmaxf(22.0f * 22.0f, lod1_r2 * 0.6f);
    const float fx_r2     = fmaxf(35.0f * 35.0f, lod1_r2);
    const float lights_r2 = fmaxf(30.0f * 30.0f, lod1_r2);

    int lod1 = 0, lod2 = 0;
    for (int rank = 0; rank < top_cnt; ++rank) {
        auto& a = g_ai[top_idx[rank]];
        float d2 = top_d2[rank];
        if (rank < ec.lod1_max_cars && d2 < lod1_r2) {
            a.target_lod = 1;
            ++lod1;
        } else if (rank < ec.lod2_max_cars && d2 < lod2_r2) {
            a.target_lod = 2;
            ++lod2;
        }
        if (a.fade_alpha < 0.995f) {
            a.allow_shadow = 0;
            a.allow_refl   = 0;
            a.allow_fx     = 0;
            a.allow_lights = 0;
        } else {
            a.allow_shadow = (rank < ec.shadow_max_cars && d2 < shadow_r2) ? 1 : 0;
            a.allow_refl   = (rank < ec.refl_max_cars   && d2 < refl_r2)   ? 1 : 0;
            a.allow_fx     = (rank < ec.fx_max_cars     && d2 < fx_r2)     ? 1 : 0;
            a.allow_lights = (rank < ec.lights_max_cars && d2 < lights_r2) ? 1 : 0;
        }
    }

    int fade_cnt = 0, bike_culled = 0;
    for (int i = 0; i < g_ai_count; ++i) {
        if (g_ai[i].selected_for_render && !g_ai[i].visible_this_pass) ++g_last_fc_out;
        if (g_ai[i].selected_for_render && g_ai[i].fade_alpha < 0.995f) ++fade_cnt;
        if (g_sel_res[i].pad) ++bike_culled;
    }
    g_last_fade_cnt    = fade_cnt;
    g_last_bike_culled = bike_culled;
    g_last_vis_cnt     = selected;
    g_last_far_cnt    = far_sel;
    g_last_lod1_cnt   = lod1;
    g_last_lod2_cnt   = lod2;
    g_last_lodlow_cnt = (selected > lod1 + lod2) ? (selected - lod1 - lod2) : 0;

}
static void reset_frame_window(uint64_t now) {
    g_tele_last_ms = now;
    g_break = {};
    FastUpdate::setupCount=FastUpdate::soundCount=FastUpdate::inactiveCount=0;
    FastUpdate::e0Stats=FastUpdate::postStats={};
    g_traffic_update_us=g_traffic_updates=0;
    g_tele_frames = g_tele_sim_ticks = g_upd_ticks = g_upd_skipped = 0;
    g_prof_gm_us = g_prof_gmr_us = g_prof_sched_us = g_prof_ai_us = g_prof_tpos_us = g_prof_bullet_us = 0;
    g_prof_frust_us = g_prof_qtot_us = g_prof_rend_us = g_prof_tween_us = g_prof_light_us = 0;
    g_prof_rpass_us = g_prof_rflush_us = g_prof_glrend_us = g_prof_rpcull_us = g_prof_sort_us = 0;
    g_prof_upd_us = g_prof_visupd_us = 0;
    g_prof_u_vis_us = g_prof_u_f8_us = g_prof_u_e0_us = g_prof_u_fx_us = g_prof_u_post_us = 0;
}

static void log_render_frame(uint64_t now) {
    const EngineConfig& ec = g_frame_ecfg;
    int max_vis = ec.adaptive_vis_enabled ? (int)g_adaptive_max_vis : ec.max_vis_cars;
    if (!g_last_frame_ms || now - g_last_frame_ms >= 500) {
        reset_frame_window(now);
        g_last_frame_ms = now;
        g_reduce_road   = !ec.pass_road_refl;
        g_reduce_para   = !ec.pass_para_refract;
        g_reduce_shadow = !ec.pass_shadow_map;
        return;
    }
    float frame_ms = fminf(120.f, (float)(now - g_last_frame_ms));
    g_last_frame_ms = now;
    g_ema_frame_ms = g_ema_frame_ms * .90f + frame_ms * .10f;
    if (ec.adaptive_vis_enabled) {
        float lo = (float)ec.min_vis_cars;
        float hi = (float)ec.max_vis_cars;
        if (lo > hi) lo = hi;
        float step = fmaxf(4.f, hi * 0.006f);
        if (g_ema_frame_ms > 30.f) g_adaptive_max_vis = fmaxf(lo, g_adaptive_max_vis - step);
        else if (g_ema_frame_ms < 25.f) g_adaptive_max_vis = fminf(hi, g_adaptive_max_vis + step);
        if (g_adaptive_max_vis > hi) g_adaptive_max_vis = hi;
        if (g_adaptive_max_vis < lo) g_adaptive_max_vis = lo;
    } else {
        g_adaptive_max_vis = (float)ec.max_vis_cars;
    }
    g_reduce_road   = !ec.pass_road_refl;
    g_reduce_para   = !ec.pass_para_refract;
    g_reduce_shadow = !ec.pass_shadow_map;
    ++g_tele_frames;
    if (now - g_tele_last_ms >= 3000ULL) {
        float fps = (float)g_tele_frames * 1000.0f / (float)(now - g_tele_last_ms);
        int phys_cnt = 0, rail_cnt = 0, park_cnt = 0, hidden_phys = 0;
        for (int i = 0; i < g_ai_count; ++i) {
            if (!g_ai[i].racer) continue;
            if (!racer_is_visible_entity(g_ai[i].racer)) {
                if (racer_is_physical(g_ai[i].racer)) ++hidden_phys;
                continue;
            }
            if (g_ai[i].tier == SimTier::Finished || !entity_is_live(g_ai[i].racer)) continue;
            if (g_ai[i].tier == SimTier::Parked) ++park_cnt;
            else if (racer_is_physical(g_ai[i].racer)) ++phys_cnt;
            else ++rail_cnt;
        }
        float inv_f = g_tele_frames ? (0.001f / (float)g_tele_frames) : 0.0f;
        float sim_hz = (float)g_tele_sim_ticks * 1000.0f / (float)(now - g_tele_last_ms);
        float upd_ms = g_prof_upd_us * inv_f;
        float gl_ms  = g_prof_glrend_us * inv_f;
        float wall_ms = fps > 0.1f ? (1000.0f / fps) : 0.0f;
        float swap_ms = wall_ms - upd_ms - gl_ms;
        if (swap_ms < 0.0f) swap_ms = 0.0f;
        float u_vis  = g_prof_u_vis_us  * inv_f;
        float u_f8   = g_prof_u_f8_us   * inv_f;
        float u_e0   = g_prof_u_e0_us   * inv_f;
        float u_fx   = g_prof_u_fx_us   * inv_f;
        float u_post = g_prof_u_post_us * inv_f;
        float u_phys = upd_ms - (u_vis + u_f8 + u_e0 + u_fx + u_post);
        if (u_phys < 0.0f) u_phys = 0.0f;
        float gl_q   = g_prof_qtot_us   * inv_f;
        float gl_sel = g_prof_frust_us  * inv_f;
        float gl_cr  = g_prof_rend_us   * inv_f;
        float gl_tw  = g_prof_tween_us  * inv_f;
        float gl_lm  = g_prof_light_us  * inv_f;
        float gl_rp  = g_prof_rpass_us  * inv_f;
        float gl_fq  = g_prof_rflush_us * inv_f;
        float mt_rc  = g_prof_rpcull_us * inv_f;
        float mt_so  = g_prof_sort_us   * inv_f;
        float gl_fl  = gl_ms - gl_q;
        if (gl_fl < 0.0f) gl_fl = 0.0f;
        uint32_t fade_subs  = __atomic_exchange_n(&g_fade_sub_cnt,  0u, __ATOMIC_RELAXED);
        uint32_t fade_draws = __atomic_exchange_n(&g_fade_draw_cnt, 0u, __ATOMIC_RELAXED);
        log_update_break(inv_f);
        if(g_active_quickrace && g_race_cfg.traffic>0) {
            auto& a=FastUpdate::e0Stats;
            auto& b=FastUpdate::postStats;
            ENG_DIAG("TrafficCPU updateMs=%.3f ticks=%u f8TrafficNow=%u e0/post sorted=%u/%u sortMs=%.3f/%.3f slow=%u/%u hits=%u/%u lookup=%u/%u calls=%u/%u sampleUsPerCar=%.2f/%.2f samples=%u/%u",
                g_traffic_update_us*inv_f,g_traffic_updates,
                FastUpdate::traffic_f8_count(*(void**)(g_base+OFF_GLOBAL_GAMELEVEL)),a.sorted,b.sorted,a.sortUs*inv_f,b.sortUs*inv_f,
                a.slow,b.slow,a.hits,b.hits,a.lookups,b.lookups,a.traffic,b.traffic,
                a.sampled?double(a.trafficUs)/a.sampled:0.,b.sampled?double(b.trafficUs)/b.sampled:0.,
                a.sampled,b.sampled);
        }
        ENG_DIAG("FreeCamP0: direct=%d culledFar=%d flyingPaused=%d hideHud=%d",
                 (int)g_last_fc_direct,g_last_fc_out,(int)a8hud::suspended,ec.hide_game_hud);
        ENG_DIAG("Perf1024: realFps=%.1f simHz=%.1f inQueue=%d rendered=%d emaMs=%.1f vis=%d/%d far=%d bikeCull=%d fade(%d+%d/%u/%u) sec(%d/%d/%d/%d->%d/%d/%d/%d) lod(1=%d,2=%d,low=%d) phys=%d(%dHz) rail=%d parked=%d hidP=%d | frameMs(upd=%.1f[vis=%.1f f8=%.1f e0=%.1f fx=%.1f post=%.1f phys=%.1f bt=%.1f tp=%.1f] visU=%.1f gm=%.1f(gmr=%.1f sc=%.1f ai=%.1f) gl=%.1f[q=%.1f sel=%.1f cr=%.1f tw=%.1f lm=%.1f fl=%.1f(rp=%.1f[rc=%.1f n=%d->%d] fq=%.1f[so=%.1f])] swap=%.1f mt=%d) updT=%u skip=%u ent=%zu traf=%d(p=%d)/%d glF=%u/%u/%u/%u elapsed=%ums maxDt=%u repark=%u spread=%u overload(rail=%u native=%u) infVis(sw=%u df=%u) elimFix(blk=%u cln=%u) sys(rss=%dMB tex=%d mdl=%d mhz=%d)",
                 fps, sim_hz, g_in_queue, g_rendered, g_ema_frame_ms, g_last_vis_cnt, max_vis, g_last_far_cnt, g_last_bike_culled,
                 g_last_fade_cnt, g_last_traf_fade_cnt, fade_subs, fade_draws,
                 g_last_sec_cand[0], g_last_sec_cand[1], g_last_sec_cand[2], g_last_sec_cand[3],
                 g_last_sec_sel[0], g_last_sec_sel[1], g_last_sec_sel[2], g_last_sec_sel[3],
                 g_last_lod1_cnt, g_last_lod2_cnt, g_last_lodlow_cnt,
                 phys_cnt, ec.exp_phys_hz, rail_cnt, park_cnt, hidden_phys,
                 upd_ms, u_vis, u_f8, u_e0, u_fx, u_post, u_phys, g_prof_bullet_us * inv_f, g_prof_tpos_us * inv_f,
                 g_prof_visupd_us * inv_f, g_prof_gm_us * inv_f, g_prof_gmr_us * inv_f, g_prof_sched_us * inv_f, g_prof_ai_us * inv_f,
                 gl_ms, gl_q, gl_sel, gl_cr, gl_tw, gl_lm, gl_fl, gl_rp, mt_rc, g_last_rp_objs, g_last_rp_kept, gl_fq, mt_so, swap_ms, ec.mt_worker_enabled,
                 g_upd_ticks, g_upd_skipped, g_last_ent_count, g_last_traf_live, g_last_traf_phys, g_last_traf_cap,
                 (unsigned)g_last_gl_flags[0], (unsigned)g_last_gl_flags[1],
                 (unsigned)g_last_gl_flags[2], (unsigned)g_last_gl_flags[3],
                 g_race_elapsed_ms, g_max_sim_dt, g_reparked, g_infections, g_rail_overloads, g_native_overloads,
                 g_inf_vis_swaps, g_inf_vis_defers,
                 g_elim_phys_blocked, g_elim_ghost_cleaned,
                 read_rss_mb(), count_loaded_textures(), count_loaded_models(), read_prime_mhz());
        if (g_fork_total_rolls != g_fork_last_logged_rolls && g_fork_count > 0) {
            g_fork_last_logged_rolls = g_fork_total_rolls;
            char fbuf[320];
            int foff = snprintf(fbuf, sizeof(fbuf), "ForkStats(total=%u):", g_fork_total_rolls);
            for (uint32_t fi = 0; fi < g_fork_count && foff < (int)sizeof(fbuf) - 32; ++fi) {
                uint32_t sum = 0;
                for (uint8_t b = 0; b < g_forks[fi].branchCount; ++b) sum += g_forks[fi].hits[b];
                if (!sum) continue;
                foff += snprintf(fbuf + foff, sizeof(fbuf) - (size_t)foff, " F%u[", fi);
                for (uint8_t b = 0; b < g_forks[fi].branchCount && foff < (int)sizeof(fbuf) - 12; ++b) {
                    foff += snprintf(fbuf + foff, sizeof(fbuf) - (size_t)foff, "%s%u", b ? "/" : "", g_forks[fi].hits[b]);
                }
                foff += snprintf(fbuf + foff, sizeof(fbuf) - (size_t)foff, "]");
            }
            ENG_DIAG("%s", fbuf);
        }
        if (g_mag_segs_found > 0u) {
            static uint32_t s_last_mag_logged = 0u;
            if (g_mag_segs_found != s_last_mag_logged) {
                s_last_mag_logged = g_mag_segs_found;
                ENG_DIAG("RailMagStats: magSegs=%u tubes=%u vertical=%u inverted=%u",
                         g_mag_segs_found, g_mag_tubes_found, g_mag_vert_found, g_mag_inv_found);
            }
        }
        g_reparked = g_max_sim_dt = g_infections = g_rail_overloads = g_native_overloads = 0;
        g_inf_vis_swaps = g_inf_vis_defers = 0;
        g_elim_phys_blocked = g_elim_ghost_cleaned = 0;
        g_width = {};
        reset_frame_window(now);
    }
}

using FnGameLevelUpdate = void(*)(void* level, uint32_t dt_us);
static FnGameLevelUpdate orig_GameLevelUpdate = nullptr;

using FnBulletStep = void(*)(void* world, float dt);
static FnBulletStep orig_BulletStepSync     = nullptr;
static FnBulletStep orig_BulletStepAsync    = nullptr;
static FnBulletStep orig_BulletSubStepSync  = nullptr;
static FnBulletStep orig_BulletSubStepAsync = nullptr;

// EXPERIMENTAL: Adjust BulletPhysicsWorld::fixedStep (+0x90) on the game thread
// strictly after WaitForAsyncStep() and before StepSync/StartAsyncStep.
// Engine's own BulletPhysicsWorld::InterpolateBodies (0x190C09C) interpolates
// rigid-body transforms between fixed steps at 60Hz.
static void apply_exp_phys_rate(void* world, float dt) {
    if (!world) return;
    const bool in_garage = (*(void**)(g_base + OFF_GLOBAL_GARAGE_SCENE) != nullptr);
    const int hz = in_garage ? 60 : g_frame_ecfg.exp_phys_hz;
    float target = (hz >= 15 && hz < 60) ? (1.0f / (float)hz) : (1.0f / 60.0f);
    // Avoid floating-point phase jitter on exact integer dividers (30Hz = 2x, 20Hz = 3x, 15Hz = 4x)
    // where dt = 16667e-6f could leave acc = +6e-7 > 0 and trigger back-to-back steps.
    if (hz < 60 && dt > 0.005f && dt < 0.025f) {
        for (int div = 2; div <= 4; ++div) {
            float mult = dt * (float)div;
            if (fabsf(target - mult) < 0.0005f) {
                target = mult + 1e-6f;
                break;
            }
        }
    }
    float* p_fixed = (float*)((char*)world + 0x90);
    float* p_acc   = (float*)((char*)world + 0x94);
    float* p_last  = (float*)((char*)world + 0x98);
    if (fabsf(*p_fixed - target) > 1e-5f) {
        *p_fixed = target;
        *p_last  = target;
        if (*p_acc > target)  *p_acc = target;
        if (*p_acc < -target) *p_acc = -target;
        ENG_DIAG("ExpPhysHz: BulletPhysicsWorld fixedStep=%.5fs (%dHz, dt=%.5f)", target, hz, dt);
    }
}

static void hook_BulletStepSync(void* world, float dt) {
    apply_exp_phys_rate(world, dt);
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    if (orig_BulletStepSync) orig_BulletStepSync(world, dt);
    if (t0) g_prof_bullet_us += mono_us() - t0;
}

static void hook_BulletStepAsync(void* world, float dt) {
    apply_exp_phys_rate(world, dt);
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    if (orig_BulletStepAsync) orig_BulletStepAsync(world, dt);
    if (t0) g_prof_bullet_us += mono_us() - t0;
}

static void hook_BulletSubStepSync(void* world, float dt) {
    apply_exp_phys_rate(world, dt);
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    if (orig_BulletSubStepSync) orig_BulletSubStepSync(world, dt);
    if (t0) g_prof_bullet_us += mono_us() - t0;
}

static void hook_BulletSubStepAsync(void* world, float dt) {
    apply_exp_phys_rate(world, dt);
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    if (orig_BulletSubStepAsync) orig_BulletSubStepAsync(world, dt);
    if (t0) g_prof_bullet_us += mono_us() - t0;
}

using FnSceneRenderPass = void(*)(void* scene, uint32_t passId);
using FnRendererFlush   = void(*)(void* rend);
static FnSceneRenderPass orig_SceneRenderPass = nullptr;
static FnRendererFlush   orig_RendererFlush   = nullptr;

static constexpr int MAX_RP_CULL = 65536;
static void*   g_rp_cull_objs[MAX_RP_CULL];
static uint8_t g_rp_cull_res[MAX_RP_CULL];
static uint8_t g_rp_cull_phase[MAX_RP_CULL];
static void*   g_rp_active_scene = nullptr;
static uint32_t g_rp_active_pass = 0;
static int     g_rp_depth        = 0;
static int     g_rp_cull_cnt     = 0;
static int     g_rp_cull_cursor  = 0;
static bool    g_rp_cull_ready   = false;

using FnScenePassBegin = void(*)(void* rend, uint32_t passMask);
using FnScenePassCull  = uint32_t(*)(void* scene, void* obj);
static FnScenePassBegin orig_ScenePassBegin = nullptr;
static FnScenePassCull  orig_ScenePassCull  = nullptr;

static void hook_ScenePassBegin(void* rend, uint32_t passMask) {
    if (orig_ScenePassBegin) orig_ScenePassBegin(rend, passMask);
    g_rp_cull_ready = false;
    if (g_rp_depth != 1 || !g_rp_active_scene) return;
    const bool recovering = !g_rp_active_pass && a8fc::g_fc_recover_main;
    if (!recovering && (!g_render_level || !is_large_race() || !g_frame_ecfg.mt_worker_enabled)) return;
    void* scene = g_rp_active_scene;
    void** list_hdr = (void**)((char*)scene + (size_t)g_rp_active_pass * 0x18u + 0x10u);
    void** begin = (void**)list_hdr[0];
    void** end   = (void**)list_hdr[1];
    if (!begin || end <= begin) return;
    ptrdiff_t cnt = end - begin;
    if (recovering) {
        // Only touch the live, current list. 1bc63d8/6440/64b4 overwrite
        // +20 during the native cull. Avoid an old high-altitude rejection
        // in the visibility predicate that runs before it.
        if (cnt <= MAX_RP_CULL) for (ptrdiff_t i=0;i<cnt;i++) {
            auto* obj=(char*)begin[i];
            if (obj && *(uint32_t*)(obj+0x20)==1) *(uint32_t*)(obj+0x20)=0;
        }
        g_rp_cull_cnt=g_rp_cull_cursor=0;
        a8fc::g_fc_recover_main=false;
        return; // first ground pass uses the native per-object cull
    }
    if (cnt < 128 || cnt > MAX_RP_CULL) return;
    // Pre-clean active camera matrices on main thread once so Scene::IsCulled workers are 100% read-only on cam
    void** svt = *(void***)scene;
    void* cam = svt ? ((void*(*)(void*))svt[0x88 / 8])(scene) : nullptr;
    if (cam) {
        auto fn_dirty = (uint32_t(*)(void*))(g_base + OFF_CAM_IS_DIRTY);
        uint32_t dirty = *((uint8_t*)cam + 0x3c) | *((uint8_t*)cam + 0x17c) | (fn_dirty(cam) & 1u);
        if (dirty) ((void(*)(void*))(g_base + OFF_CAM_UPDATE_MATS))(cam);
    }
    auto fn_cull = a8fc::orig_SceneCullModel ? a8fc::orig_SceneCullModel : orig_ScenePassCull;
    if (!fn_cull) return;
    const bool fc_mode = a8fc::g_fc_in_render;
    uint32_t kept_per_t[a8mt::MAX_THREADS]{};
    uint64_t t0 = mono_us();
    if (fc_mode && g_rp_active_pass == 0u) {
        // Race-free 2-phase mask matching a8fc::hook_SceneCullModel bit-for-bit:
        //   Phase 1: scene+0x340 = sv & 0x01 for large chunks (>=8m) & vehicles
        //   Phase 2: scene+0x340 = sv & 0x05 for tiny props (<8m)
        uint8_t sv_flags = *((uint8_t*)scene + 0x340);
        uint32_t has_tiny[a8mt::MAX_THREADS]{};
        *((uint8_t*)scene + 0x340) = (uint8_t)(sv_flags & 0x01u);
        a8mt::parallel_for((int)cnt, 64, [&](int tid, int b, int e) {
            uint32_t loc_kept = 0, loc_tiny = 0;
            for (int k = b; k < e; ++k) {
                void* obj = begin[k];
                g_rp_cull_objs[k] = obj;
                if (!obj) { g_rp_cull_res[k] = 1; g_rp_cull_phase[k] = 0; continue; }
                void** ovt = *(void***)obj;
                uint32_t vis = ovt ? ((uint32_t(*)(void*))ovt[0x30 / 8])(obj) : 0u;
                if (!(vis & 1u)) {
                    g_rp_cull_res[k] = 1; g_rp_cull_phase[k] = 0;
                } else {
                    float rad = *(float*)((char*)obj + 0x14);
                    bool large_or_veh = a8fc::is_vehicle_model(obj) || !(rad < 8.0f);
                    if (large_or_veh) {
                        g_rp_cull_phase[k] = 0;
                        uint8_t culled = (fn_cull(scene, obj) & 1u) ? 1u : 0u;
                        g_rp_cull_res[k] = culled;
                        if (!culled) ++loc_kept;
                    } else {
                        g_rp_cull_phase[k] = 1;
                        ++loc_tiny;
                    }
                }
            }
            kept_per_t[tid] += loc_kept;
            has_tiny[tid] = loc_tiny;
        });
        uint32_t total_tiny = 0;
        for (int t = 0; t < a8mt::MAX_THREADS; ++t) total_tiny += has_tiny[t];
        if (total_tiny > 0u) {
            *((uint8_t*)scene + 0x340) = (uint8_t)(sv_flags & 0x05u);
            a8mt::parallel_for((int)cnt, 64, [&](int tid, int b, int e) {
                uint32_t loc_kept = 0;
                for (int k = b; k < e; ++k) {
                    if (g_rp_cull_phase[k] != 1u) continue;
                    uint8_t culled = (fn_cull(scene, g_rp_cull_objs[k]) & 1u) ? 1u : 0u;
                    g_rp_cull_res[k] = culled;
                    if (!culled) ++loc_kept;
                }
                kept_per_t[tid] += loc_kept;
            });
        }
        *((uint8_t*)scene + 0x340) = sv_flags;
    } else if (fc_mode) {
        // Auxiliary pass in FreeCam: preserve each model's FreeCam distance (+0x18)
        a8mt::parallel_for((int)cnt, 64, [&](int tid, int b, int e) {
            uint32_t loc_kept = 0;
            for (int k = b; k < e; ++k) {
                void* obj = begin[k];
                g_rp_cull_objs[k] = obj;
                if (!obj) { g_rp_cull_res[k] = 1; continue; }
                void** ovt = *(void***)obj;
                uint32_t vis = ovt ? ((uint32_t(*)(void*))ovt[0x30 / 8])(obj) : 0u;
                if (!(vis & 1u)) {
                    g_rp_cull_res[k] = 1;
                } else {
                    float sv_dist = *(float*)((char*)obj + 0x18);
                    uint8_t culled = (fn_cull(scene, obj) & 1u) ? 1u : 0u;
                    *(float*)((char*)obj + 0x18) = sv_dist;
                    g_rp_cull_res[k] = culled;
                    if (!culled) ++loc_kept;
                }
            }
            kept_per_t[tid] += loc_kept;
        });
    } else {
        a8mt::parallel_for((int)cnt, 64, [&](int tid, int b, int e) {
            uint32_t loc_kept = 0;
            for (int k = b; k < e; ++k) {
                void* obj = begin[k];
                g_rp_cull_objs[k] = obj;
                if (!obj) { g_rp_cull_res[k] = 1; continue; }
                void** ovt = *(void***)obj;
                uint32_t vis = ovt ? ((uint32_t(*)(void*))ovt[0x30 / 8])(obj) : 0u;
                if (!(vis & 1u)) {
                    g_rp_cull_res[k] = 1;
                } else {
                    uint8_t culled = (fn_cull(scene, obj) & 1u) ? 1u : 0u;
                    g_rp_cull_res[k] = culled;
                    if (!culled) ++loc_kept;
                }
            }
            kept_per_t[tid] += loc_kept;
        });
    }
    g_prof_rpcull_us += mono_us() - t0;
    if (g_rp_active_pass == 0u) {
        uint32_t kept = 0;
        for (int t = 0; t < a8mt::MAX_THREADS; ++t) kept += kept_per_t[t];
        g_last_rp_objs = (int)cnt;
        g_last_rp_kept = (int)kept;
    }
    g_rp_cull_cnt    = (int)cnt;
    g_rp_cull_cursor = 0;
    g_rp_cull_ready  = true;
}

static uint32_t hook_ScenePassCull(void* scene, void* obj) {
    if (g_rp_cull_ready && scene == g_rp_active_scene) {
        int c = g_rp_cull_cursor;
        while (c < g_rp_cull_cnt && g_rp_cull_objs[c] != obj) ++c;
        if (c < g_rp_cull_cnt) {
            g_rp_cull_cursor = c + 1;
            return g_rp_cull_res[c];
        }
    }
    return orig_ScenePassCull ? orig_ScenePassCull(scene, obj) : 0u;
}

static void* g_range_render_level = nullptr;
static void* g_range_main_cam     = nullptr;
static bool  g_range_pass_armed   = false;
struct ScopedRangeRenderLevel {
    void* prev;
    explicit ScopedRangeRenderLevel(void* lvl) : prev(g_range_render_level) {
        g_range_render_level = lvl;
        g_range_pass_armed   = false;
        g_range_main_cam     = nullptr;
    }
    ~ScopedRangeRenderLevel() {
        g_range_pass_armed   = false;
        g_range_main_cam     = nullptr;
        g_range_render_level = prev;
    }
};

static void hook_SceneRenderPass(void* scene, uint32_t passId) {
    int32_t prev_pass  = g_cur_render_pass;
    void*   prev_scene = g_rp_active_scene;
    uint32_t prev_pid  = g_rp_active_pass;
    bool    prev_ready = g_rp_cull_ready;
    int     prev_cnt   = g_rp_cull_cnt;
    int     prev_cur   = g_rp_cull_cursor;
    ++g_rp_depth;
    g_cur_render_pass = (int32_t)passId;
    g_rp_active_scene = scene;
    g_rp_active_pass  = passId;
    g_rp_cull_ready   = false;
    a8fc::set_render_pass((int32_t)passId);
    uint64_t t0 = g_render_level ? mono_us() : 0;
    if (orig_SceneRenderPass) orig_SceneRenderPass(scene, passId);
    if (!passId) {
        a8car::main_scene();
        if (g_range_render_level && scene == *(void**)((char*)g_range_render_level + 0xa8)) {
            void* cam = *(void**)((char*)scene + 0x328);
            if (!cam) cam = *(void**)((char*)g_range_render_level + 0xb0);
            g_range_main_cam   = cam;
            g_range_pass_armed = (cam != nullptr);
        }
    }
    if (t0) g_prof_rpass_us += mono_us() - t0;
    --g_rp_depth;
    g_rp_cull_ready   = prev_ready;
    g_rp_cull_cnt     = prev_cnt;
    g_rp_cull_cursor  = prev_cur;
    g_rp_active_scene = prev_scene;
    g_rp_active_pass  = prev_pid;
    g_cur_render_pass = prev_pass;
    a8fc::set_render_pass(prev_pass);
}

// MT-4: Parallel RenderItem* queue sort inside Renderer::FlushQueueInternal (0x1c003b8)
static constexpr int MAX_SORT_SCRATCH = 65536;
static void* g_sort_scratch[MAX_SORT_SCRATCH];
using FnFlushSort = void(*)(void** begin, void** end, void** cmp_pp);
static FnFlushSort orig_FlushSort = nullptr;

static void hook_FlushQueueSort(void** begin, void** end, void** cmp_pp) {
    ptrdiff_t n = (begin && end > begin) ? (end - begin) : 0;
    uint64_t t0 = g_render_level ? mono_us() : 0;
    if (n > 1 && n <= MAX_SORT_SCRATCH && cmp_pp && g_render_level && is_large_race() && g_frame_ecfg.mt_worker_enabled) {
        uintptr_t fn = (uintptr_t)(*cmp_pp);
        if (fn == g_base + OFF_FLUSH_CMP_0) {
            a8mt::parallel_sort_ptrs(begin, (int)n, g_sort_scratch, true, [](void* a, void* b) {
                int32_t la = *(const int32_t*)((const char*)a + 0x250);
                int32_t lb = *(const int32_t*)((const char*)b + 0x250);
                if (la != lb) return la < lb;
                return *(const uint32_t*)((const char*)a + 0x218) < *(const uint32_t*)((const char*)b + 0x218);
            });
            if (t0) g_prof_sort_us += mono_us() - t0;
            return;
        } else if (fn == g_base + OFF_FLUSH_CMP_1) {
            a8mt::parallel_sort_ptrs(begin, (int)n, g_sort_scratch, true, [](void* a, void* b) {
                int32_t la = *(const int32_t*)((const char*)a + 0x250);
                int32_t lb = *(const int32_t*)((const char*)b + 0x250);
                if (la != lb) return la < lb;
                float da = *(const float*)((const char*)a + 0x230);
                float db = *(const float*)((const char*)b + 0x230);
                if (da < db) return true;
                if (db < da) return false;
                return *(const uint32_t*)((const char*)a + 0x218) < *(const uint32_t*)((const char*)b + 0x218);
            });
            if (t0) g_prof_sort_us += mono_us() - t0;
            return;
        } else if (fn == g_base + OFF_FLUSH_CMP_2) {
            a8mt::parallel_sort_ptrs(begin, (int)n, g_sort_scratch, true, [](void* a, void* b) {
                int32_t la = *(const int32_t*)((const char*)a + 0x250);
                int32_t lb = *(const int32_t*)((const char*)b + 0x250);
                if (la != lb) return la < lb;
                float da = *(const float*)((const char*)a + 0x230);
                float db = *(const float*)((const char*)b + 0x230);
                if (da > db) return true;
                if (db > da) return false;
                return *(const uint32_t*)((const char*)a + 0x218) < *(const uint32_t*)((const char*)b + 0x218);
            });
            if (t0) g_prof_sort_us += mono_us() - t0;
            return;
        }
    }
    if (orig_FlushSort) orig_FlushSort(begin, end, cmp_pp);
    if (t0) g_prof_sort_us += mono_us() - t0;
}

using FnModelRender = void(*)(void* model);
static FnModelRender orig_ModelRender = nullptr;

static void hook_ModelRender(void* model) {
    if (!model) {
        orig_ModelRender(model);
        return;
    }
    a8audit::ModelScope sample(model, a8audit::tracing ? g_cur_render_pass : -1);
    if (g_fade_model_active > 0) {
        float alpha = model_fade_get(model);
        if (alpha < 0.995f) {
            if (g_cur_render_pass == 0) {
                float prev = g_submit_fade_alpha;
                g_submit_fade_alpha = alpha;
                orig_ModelRender(model);
                g_submit_fade_alpha = prev;
                return;
            }
            if (g_cur_render_pass > 0 && alpha < 0.50f) {
                return;
            }
        }
    }
    if(g_cur_render_pass==0 && a8car::traffic_model(model, orig_ModelRender)) return;
    orig_ModelRender(model);
}

using FnRendererSubmitMesh = uint32_t(*)(void* rend, void* geomInfo, void* renderCmd, uint32_t flag);
static FnRendererSubmitMesh orig_RendererSubmitMesh = nullptr;

static uint32_t hook_RendererSubmitMesh(void* rend, void* geomInfo, void* renderCmd, uint32_t flag) {
    float alpha = g_submit_fade_alpha;
    if (!rend) return orig_RendererSubmitMesh(rend, geomInfo, renderCmd, flag);
    if (alpha >= 0.995f && !a8audit::sampling_model())
        return orig_RendererSubmitMesh(rend, geomInfo, renderCmd, flag);
    uintptr_t opq_beg0 = *(uintptr_t*)((char*)rend + 0x33d0);
    uintptr_t opq_end0 = *(uintptr_t*)((char*)rend + 0x33d8);
    size_t opq_cnt0 = (opq_end0 >= opq_beg0) ? ((opq_end0 - opq_beg0) >> 3) : 0u;

    uintptr_t trn_beg0 = *(uintptr_t*)((char*)rend + 0x3400);
    uintptr_t trn_end0 = *(uintptr_t*)((char*)rend + 0x3408);
    size_t trn_cnt0 = (trn_end0 >= trn_beg0) ? ((trn_end0 - trn_beg0) >> 3) : 0u;

    uint32_t ok = orig_RendererSubmitMesh(rend, geomInfo, renderCmd, flag);
    if (a8audit::sampling_model())
        a8car::submitted(rend, geomInfo, opq_cnt0, trn_cnt0, ok, alpha);
    if (!ok || alpha >= 0.995f) return ok;

    // 1) Tag any RenderItems pushed directly into the Transparent Queue (+0x3400)
    uintptr_t trn_beg1 = *(uintptr_t*)((char*)rend + 0x3400);
    uintptr_t trn_end1 = *(uintptr_t*)((char*)rend + 0x3408);
    size_t trn_cnt1 = (trn_end1 >= trn_beg1) ? ((trn_end1 - trn_beg1) >> 3) : 0u;
    if (trn_beg1 && trn_cnt1 > trn_cnt0) {
        void** trn_arr = (void**)trn_beg1;
        for (size_t k = trn_cnt0; k < trn_cnt1; ++k) {
            void* item = trn_arr[k];
            if (item) {
                *(uint16_t*)((char*)item + 0xc4) = 1u;
                fade_item_put(item, alpha);
                __atomic_fetch_add(&g_fade_sub_cnt, 1u, __ATOMIC_RELAXED);
            }
        }
    }

    // 2) Move any RenderItems pushed into the Opaque Queue (+0x33D0) -> Transparent Queue (+0x3400)
    uintptr_t opq_beg1 = *(uintptr_t*)((char*)rend + 0x33d0);
    uintptr_t opq_end1 = *(uintptr_t*)((char*)rend + 0x33d8);
    size_t opq_cnt1 = (opq_end1 >= opq_beg1) ? ((opq_end1 - opq_beg1) >> 3) : 0u;
    if (opq_beg1 && opq_cnt1 > opq_cnt0) {
        void** opq_arr = (void**)opq_beg1;
        auto fn_push = (void(*)(void*, void**))(g_base + OFF_VEC_PTR_PUSH_BACK);
        for (size_t k = opq_cnt0; k < opq_cnt1; ++k) {
            void* item = opq_arr[k];
            if (!item) continue;
            *(uint16_t*)((char*)item + 0xc4) = 1u;
            fade_item_put(item, alpha);
            __atomic_fetch_add(&g_fade_sub_cnt, 1u, __ATOMIC_RELAXED);
            uintptr_t te = *(uintptr_t*)((char*)rend + 0x3408);
            uintptr_t tc = *(uintptr_t*)((char*)rend + 0x3410);
            if (te < tc) {
                *(void**)te = item;
                *(uintptr_t*)((char*)rend + 0x3408) = te + 8u;
            } else {
                fn_push((char*)rend + 0x3400, &item);
            }
        }
        *(uintptr_t*)((char*)rend + 0x33d8) = opq_beg1 + (opq_cnt0 << 3);
    }
    return ok;
}

using FnDrawRenderItem = void(*)(void* rend, void* item);
static FnDrawRenderItem orig_DrawRenderItem = nullptr;

static void hook_DrawRenderItem(void* rend, void* item) {

    if (!item) {
        orig_DrawRenderItem(rend, item);
        return;
    }
    if (__atomic_load_n(&g_fade_item_live, __ATOMIC_ACQUIRE) > 0) {
        float alpha = fade_item_take(item);
        if (alpha < 0.995f) {
            float prev = g_draw_fade_alpha;
            g_draw_fade_alpha = alpha;
            orig_DrawRenderItem(rend, item);
            g_draw_fade_alpha = prev;
            return;
        }
    }
    orig_DrawRenderItem(rend, item);
}

using FnDrawMesh = void(*)(void* geom, void* a1, void* a2, uint32_t passIdx, void* prog, void* stats);
static FnDrawMesh orig_DrawMesh = nullptr;

static void hook_DrawRenderItem_DrawMesh(void* geom, void* a1, void* a2, uint32_t passIdx, void* prog, void* stats) {
    float alpha = g_draw_fade_alpha;
    if (alpha >= 0.995f) {
        orig_DrawMesh(geom, a1, a2, passIdx, prog, stats);
        if (a8car::insideTask) a8car::captured(geom,a1,a2,passIdx,prog);
        return;
    }
    char* glCtx = nullptr;
    ((void(*)(void*))(g_base + OFF_GET_GL_CONTEXT))(&glCtx);
    if (!glCtx) {
        orig_DrawMesh(geom, a1, a2, passIdx, prog, stats);
        return;
    }
    __atomic_fetch_add(&g_fade_draw_cnt, 1u, __ATOMIC_RELAXED);

    const uint8_t  sv_blend  = (uint8_t)glCtx[0xad];
    const uint8_t  sv_dtest  = (uint8_t)glCtx[0xaf];
    const uint8_t  sv_cm0    = (uint8_t)glCtx[0x94];
    const uint8_t  sv_cm1    = (uint8_t)glCtx[0x95];
    const uint8_t  sv_cm2    = (uint8_t)glCtx[0x96];
    const uint8_t  sv_cm3    = (uint8_t)glCtx[0x97];
    const uint8_t  sv_dmask  = (uint8_t)glCtx[0xa0];
    const uint32_t sv_dfunc  = *(uint32_t*)(glCtx + 0x9c);
    const float    sv_bc0    = *(float*)(glCtx + 0x4c);
    const float    sv_bc1    = *(float*)(glCtx + 0x50);
    const float    sv_bc2    = *(float*)(glCtx + 0x54);
    const float    sv_bc3    = *(float*)(glCtx + 0x58);
    const uint32_t sv_eq_rgb = *(uint32_t*)(glCtx + 0x5c);
    const uint32_t sv_eq_a   = *(uint32_t*)(glCtx + 0x60);
    const uint8_t  sv_eq_sep = (uint8_t)glCtx[0x64];
    const uint32_t sv_srgb   = *(uint32_t*)(glCtx + 0x68);
    const uint32_t sv_drgb   = *(uint32_t*)(glCtx + 0x6c);
    const uint32_t sv_sa     = *(uint32_t*)(glCtx + 0x70);
    const uint32_t sv_da     = *(uint32_t*)(glCtx + 0x74);
    const uint8_t  sv_bsep   = (uint8_t)glCtx[0x78];

    constexpr uint32_t kGlZero                  = 0x0000u;
    constexpr uint32_t kGlOne                   = 0x0001u;
    constexpr uint32_t kGlLess                  = 0x0201u;
    constexpr uint32_t kGlLequal                = 0x0203u;
    constexpr uint32_t kGlConstantColor         = 0x8001u;
    constexpr uint32_t kGlConstantAlpha         = 0x8003u;
    constexpr uint32_t kGlOneMinusConstantAlpha = 0x8004u;
    constexpr uint32_t kGlFuncAdd               = 0x8006u;

    if (!sv_blend) {
        if (sv_dtest) {
            // Pass 1: Depth-only pre-pass to eliminate self-overlap / interior X-ray artifacts
            glCtx[0x94] = 0; glCtx[0x95] = 0; glCtx[0x96] = 0; glCtx[0x97] = 0;
            glCtx[0xa0] = 1;
            *(uint32_t*)(glCtx + 0x9c) = kGlLess;
            glCtx[0x0b] = 1;
            glCtx[0xad] = 0;
            glCtx[0xac] = 1;
            orig_DrawMesh(geom, a1, a2, passIdx, prog, stats);
        }
        // Pass 2: Smooth constant-alpha blend over background (preserve dst alpha for post-FX / SurfaceFlinger)
        glCtx[0x94] = sv_cm0; glCtx[0x95] = sv_cm1; glCtx[0x96] = sv_cm2; glCtx[0x97] = sv_cm3;
        glCtx[0xa0] = 0;
        *(uint32_t*)(glCtx + 0x9c) = sv_dtest ? kGlLequal : sv_dfunc;
        glCtx[0x0b] = 1;
        glCtx[0xad] = 1;
        glCtx[0xac] = 1;
        *(float*)(glCtx + 0x4c) = 0.0f;
        *(float*)(glCtx + 0x50) = 0.0f;
        *(float*)(glCtx + 0x54) = 0.0f;
        *(float*)(glCtx + 0x58) = alpha;
        *(uint32_t*)(glCtx + 0x5c) = kGlFuncAdd;
        *(uint32_t*)(glCtx + 0x60) = kGlFuncAdd;
        glCtx[0x64] = 0;
        *(uint32_t*)(glCtx + 0x68) = kGlConstantAlpha;
        *(uint32_t*)(glCtx + 0x6c) = kGlOneMinusConstantAlpha;
        *(uint32_t*)(glCtx + 0x70) = kGlZero;
        *(uint32_t*)(glCtx + 0x74) = kGlOne;
        glCtx[0x78] = 1;
        glCtx[0x09] = 1;
        orig_DrawMesh(geom, a1, a2, passIdx, prog, stats);
    } else {
        glCtx[0xa0] = 0;
        glCtx[0x0b] = 1;
        glCtx[0xad] = 1;
        glCtx[0xac] = 1;
        *(uint32_t*)(glCtx + 0x5c) = kGlFuncAdd;
        *(uint32_t*)(glCtx + 0x60) = kGlFuncAdd;
        glCtx[0x64] = 0;
        if (sv_drgb == kGlOne) {
            *(float*)(glCtx + 0x4c) = alpha;
            *(float*)(glCtx + 0x50) = alpha;
            *(float*)(glCtx + 0x54) = alpha;
            *(float*)(glCtx + 0x58) = alpha;
            *(uint32_t*)(glCtx + 0x68) = kGlConstantColor;
            *(uint32_t*)(glCtx + 0x6c) = kGlOne;
            *(uint32_t*)(glCtx + 0x70) = kGlZero;
            *(uint32_t*)(glCtx + 0x74) = kGlOne;
        } else {
            float g_alpha = alpha * 0.45f;
            *(float*)(glCtx + 0x4c) = 0.0f;
            *(float*)(glCtx + 0x50) = 0.0f;
            *(float*)(glCtx + 0x54) = 0.0f;
            *(float*)(glCtx + 0x58) = g_alpha;
            *(uint32_t*)(glCtx + 0x68) = kGlConstantAlpha;
            *(uint32_t*)(glCtx + 0x6c) = kGlOneMinusConstantAlpha;
            *(uint32_t*)(glCtx + 0x70) = kGlZero;
            *(uint32_t*)(glCtx + 0x74) = kGlOne;
        }
        glCtx[0x78] = 1;
        glCtx[0x09] = 1;
        orig_DrawMesh(geom, a1, a2, passIdx, prog, stats);
    }

    // Restore GLContext desired state & mark dirty flags so subsequent draws stay 100% vanilla
    glCtx[0xad] = sv_blend;
    glCtx[0xac] = 1;
    glCtx[0x94] = sv_cm0; glCtx[0x95] = sv_cm1; glCtx[0x96] = sv_cm2; glCtx[0x97] = sv_cm3;
    glCtx[0xa0] = sv_dmask;
    *(uint32_t*)(glCtx + 0x9c) = sv_dfunc;
    glCtx[0x0b] = 1;
    *(float*)(glCtx + 0x4c) = sv_bc0;
    *(float*)(glCtx + 0x50) = sv_bc1;
    *(float*)(glCtx + 0x54) = sv_bc2;
    *(float*)(glCtx + 0x58) = sv_bc3;
    *(uint32_t*)(glCtx + 0x5c) = sv_eq_rgb;
    *(uint32_t*)(glCtx + 0x60) = sv_eq_a;
    glCtx[0x64] = sv_eq_sep;
    *(uint32_t*)(glCtx + 0x68) = sv_srgb;
    *(uint32_t*)(glCtx + 0x6c) = sv_drgb;
    *(uint32_t*)(glCtx + 0x70) = sv_sa;
    *(uint32_t*)(glCtx + 0x74) = sv_da;
    glCtx[0x78] = sv_bsep;
    glCtx[0x09] = 1;
}

static void hook_RendererFlush(void* rend) {
    uint64_t t0 = g_render_level ? mono_us() : 0;
    a8car::FlushScope sample(rend);
    if (orig_RendererFlush) orig_RendererFlush(rend);
    if (g_range_pass_armed) {
        g_range_pass_armed = false;
        if (a8range::is_active() && g_range_main_cam && g_range_render_level) {
            const char* cam = (const char*)g_range_main_cam;
            a8range::FrameContext rfc{};
            memcpy(rfc.vp, cam + 0x13c, sizeof(rfc.vp));
            const Vec3f* cp = (const Vec3f*)(cam + 0x20);
            const Vec3f* cf = (const Vec3f*)(cam + 0x40);
            if (valid_pos(cp)) {
                rfc.cam_pos = { cp->x, cp->y, cp->z };
                if (valid_pos(cf)) {
                    rfc.cam_fwd = { cf->x, cf->y, cf->z };
                    rfc.has_cam_fwd = true;
                }
                void* foc = get_focused_racer();
                const Vec3f* pp = entity_get_pos(foc ? foc : g_player_racer);
                if (valid_pos(pp)) {
                    rfc.player_pos = { pp->x, pp->y, pp->z };
                    rfc.has_player_pos = true;
                } else if (g_fade_ref_valid) {
                    rfc.player_pos = { g_fade_ref_pos.x, g_fade_ref_pos.y, g_fade_ref_pos.z };
                    rfc.has_player_pos = true;
                }
                a8fc::Vec3 fcp{};
                if (a8fc::get_freecam_pos(&fcp)) {
                    rfc.freecam_on  = true;
                    rfc.freecam_pos = { fcp.x, fcp.y, fcp.z };
                }
                rfc.fade_has_dir     = g_fade_ref_has_dir;
                rfc.fade_dir         = { g_fade_ref_dir.x, g_fade_ref_dir.y, g_fade_ref_dir.z };
                rfc.fade_lead_m      = g_fade_lead_m;
                rfc.fade_cam_back_m  = g_fade_cam_back_m;
                rfc.fade_speed_scale = g_fade_speed_scale;
                rfc.ec               = g_frame_ecfg;
                a8range::render(rfc);
            }
        }
    }
    if (t0) g_prof_rflush_us += mono_us() - t0;
}
static void (*orig_UpdVis)(void*) = nullptr;
static void (*orig_UpdF8)(void*) = nullptr;
static void (*orig_UpdE0)(void*) = nullptr;
static void (*orig_UpdFx)(void*, uint32_t, uint32_t) = nullptr;
static void (*orig_UpdPost)(void*) = nullptr;

static void prof_UpdVis(void* lvl)  { uint64_t t = mono_us(); orig_UpdVis(lvl);  g_prof_u_vis_us  += mono_us() - t; }
static void prof_UpdF8(void* lvl)   { uint64_t t = mono_us(); orig_UpdF8(lvl);   g_prof_u_f8_us   += mono_us() - t; }
static void prof_UpdE0(void* lvl) {
    uint64_t t = mono_us();
    if (is_large_race() && g_ai_count >= 24 && lvl &&
        *((uint8_t*)lvl + 0x94a) == 0 && FastUpdate::update_order<true>(lvl)) {
        auto* gfx = *(char**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
        void* eafe8 = *(void**)(g_base + 0x028eafe8);
        if (gfx && eafe8) {
            uint32_t dt_ms = *(uint32_t*)(gfx + 0x64) / 1000u;
            ((void(*)(void*, uint32_t))(g_base + 0x01152cc4))(eafe8, dt_ms);
            *((uint8_t*)lvl + 0x948) = 1;
            const EngineConfig& ec = g_frame_ecfg;
            auto& list=FastUpdate::e0List;
            auto** initial=a8audit::at<void**>(lvl,0xe0);
            auto** limit=a8audit::at<void**>(lvl,0xe8);
            const bool reuse=list.start(initial,limit) &&
                a8audit::at<uintptr_t>((void*)g_base,0x27e1e18)==g_base+OFF_CAR_E0_THUNK &&
                a8audit::at<uintptr_t>((void*)g_base,0x27e10a0)==g_base+OFF_BIKE_E0_THUNK;
            // 9eb6b4 snapshots count; reload begin after callbacks.
            const size_t n=initial && limit>initial ? size_t(limit-initial) : 0;
            for (size_t i=0;i<n;++i) {
                void** begin = a8audit::at<void**>(lvl,0xe0);
                void** end = a8audit::at<void**>(lvl,0xe8);
                if (!begin || end<=begin || i>=size_t(end-begin)) break;
                void* obj=begin[i];
                if (!obj) continue;
                uintptr_t fn30;
                int ai_i=list.resolve<true>(obj,i,reuse,fn30);
                if (!fn30) continue;
                if (ai_i >= 0) {
                    void* racer = (char*)obj - 0x188;
                    const auto& a = g_ai[ai_i];
                    bool skip = (a.tier == SimTier::Parked || a.tier == SimTier::Finished);
                    if (!skip && !a.non_rail && a.want_rail && !racer_is_physical(a.racer)) {
                        if (!a.selected_for_render) {
                            uint32_t hdiv = effective_hidden_rail_div(a, ec, false);
                            if (hdiv > 1u && ((g_sim_tick + a.ordinal) % hdiv) != 0u) skip = true;
                        } else if (!a.allow_fx && !a.allow_lights) {
                            uint32_t vdiv = visible_rail_div(a, ec);
                            if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0u) skip = true;
                        }
                    }
                    if (skip) {
                        void* v=a8audit::at<void*>(racer,fn30==g_base+OFF_CAR_E0_THUNK?0x490:0x4e8);
                        if (v && v==a.vis_cached && a8audit::at<void*>(v,0x1c8)==racer)
                            *((uint8_t*)v + 0x232)=1; // 55f278 MarkRead
                        continue;
                    }
                }
                FastUpdate::dispatch<true>(obj,fn30);
            }
            *((uint8_t*)lvl + 0x948) = 0;
            ((void(*)(void*))(g_base + 0x01152d2c))(a8audit::at<void*>((void*)g_base,0x28eafe8));
            // A callback can request deferred deletion during this pass.
            // 9eb6f4..760 removes null slots, retaining survivor order.
            if (*((uint8_t*)lvl+0x94a)) {
                void** first=a8audit::at<void**>(lvl,0xe0);
                void** end=a8audit::at<void**>(lvl,0xe8);
                void** dst=first;
                for (void** src=first;src && src<end;++src) if (*src) *dst++=*src;
                *(void***)((char*)lvl+0xe8)=dst;
                *((uint8_t*)lvl+0x94a)=0;
                // resolve() rechecks every survivor after compaction.
            }
            g_prof_u_e0_us += mono_us() - t;
            return;
        }
    }
    ++FastUpdate::e0Stats.slow;
    orig_UpdE0(lvl);
    g_prof_u_e0_us += mono_us() - t;
}
static void prof_UpdFx(void* lvl, uint32_t dt, uint32_t f) { uint64_t t = mono_us(); orig_UpdFx(lvl, dt, f); g_prof_u_fx_us += mono_us() - t; }
static void prof_UpdPost(void* lvl) {
    if (!g_post_audit_done && is_large_race() && g_ai_count >= 100 && lvl &&
        *((uint8_t*)lvl + 0x170) == 0) {
        g_post_audit_done = true;
        void** begin = *(void***)((char*)lvl + 0x128);
        void** end   = *(void***)((char*)lvl + 0x130);
        if (begin && end > begin && (uintptr_t)(end - begin) < 65536u) {
            struct VtStat { uintptr_t vt; uintptr_t fn98; uint32_t cnt; uint64_t us; };
            VtStat stats[8] = {};
            int nstats = 0;
            uint32_t ai_cnt = 0;
            uint64_t ai_us = 0, other_us = 0;
            for (void** p = begin; p < end; ++p) {
                void* ent = *p;
                if (!ent) continue;
                uintptr_t vt = *(uintptr_t*)ent;
                uintptr_t fn98 = vt ? *(uintptr_t*)(vt + 0x98) : 0;
                uint64_t t0 = mono_us();
                if (fn98) ((void(*)(void*))fn98)(ent);
                uint64_t dt = mono_us() - t0;
                bool is_ai = (managed_idx(ent) >= 0);
                if (is_ai) { ++ai_cnt; ai_us += dt; }
                else other_us += dt;
                int slot = -1;
                for (int s = 0; s < nstats; ++s) {
                    if (stats[s].vt == vt) { slot = s; break; }
                }
                if (slot < 0 && nstats < 8) {
                    slot = nstats++;
                    stats[slot] = {vt, fn98, 0, 0};
                }
                if (slot >= 0) { ++stats[slot].cnt; stats[slot].us += dt; }
            }
            ENG_DIAG("PostAudit total=%zu ai=%u(%.2fms) other=%.2fms | vt0=%#lx(fn=%#lx n=%u %.2fms) vt1=%#lx(fn=%#lx n=%u %.2fms) vt2=%#lx(fn=%#lx n=%u %.2fms)",
                     (size_t)(end - begin), ai_cnt, ai_us * 0.001, other_us * 0.001,
                     nstats > 0 ? (unsigned long)(stats[0].vt - g_base) : 0UL,
                     nstats > 0 ? (unsigned long)(stats[0].fn98 - g_base) : 0UL,
                     nstats > 0 ? stats[0].cnt : 0u, nstats > 0 ? stats[0].us * 0.001 : 0.0,
                     nstats > 1 ? (unsigned long)(stats[1].vt - g_base) : 0UL,
                     nstats > 1 ? (unsigned long)(stats[1].fn98 - g_base) : 0UL,
                     nstats > 1 ? stats[1].cnt : 0u, nstats > 1 ? stats[1].us * 0.001 : 0.0,
                     nstats > 2 ? (unsigned long)(stats[2].vt - g_base) : 0UL,
                     nstats > 2 ? (unsigned long)(stats[2].fn98 - g_base) : 0UL,
                     nstats > 2 ? stats[2].cnt : 0u, nstats > 2 ? stats[2].us * 0.001 : 0.0);
            g_prof_u_post_us += ai_us + other_us;
            return;
        }
    }
    uint64_t t = mono_us();
    if (is_large_race() && g_ai_count >= 24 && lvl && FastUpdate::update_order<false>(lvl)) {
        const EngineConfig& ec = g_frame_ecfg;
        auto& list=FastUpdate::postList;
        void** initial=a8audit::at<void**>(lvl,0x128);
        void** limit=a8audit::at<void**>(lvl,0x130);
        const bool reuse=list.start(initial,limit) &&
            a8audit::at<uintptr_t>((void*)g_base,0x27e1390+0x98)==g_base+OFF_CAR_ENTITY_POST_UPDATE &&
            a8audit::at<uintptr_t>((void*)g_base,0x27e05f8+0x98)==g_base+OFF_BIKE_ENTITY_POST_UPDATE;
        for (size_t i=0;;++i) {
            void** begin=a8audit::at<void**>(lvl,0x128);
            void** end=a8audit::at<void**>(lvl,0x130);
            if (!begin || end<=begin || i>=size_t(end-begin)) break;
            void* ent=begin[i];
            if (!ent) continue;
            uintptr_t fn98;
            int ai_i=list.resolve<false>(ent,i,reuse,fn98);
            if (!fn98) continue;
            if (ai_i >= 0) {
                const auto& a = g_ai[ai_i];
                if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) continue;
                if (!racer_is_physical(a.racer) && !a.allow_fx && !a.allow_lights) {
                    uint32_t vdiv = a.selected_for_render ? visible_rail_div(a, ec)
                                                          : effective_hidden_rail_div(a, ec, false);
                    if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0u) continue;
                }
            }
            FastUpdate::dispatch<false>(ent,fn98);
        }
    } else {
        ++FastUpdate::postStats.slow;
        orig_UpdPost(lvl);
    }
    g_prof_u_post_us += mono_us() - t;
}

static void hook_GameLevelUpdate(void* level, uint32_t dt_us) {
    refresh_game_settings();
    if (*(void**)(g_base + OFF_GLOBAL_GARAGE_SCENE) != nullptr) {
        // GarageScene::Update calls GameLevel::Update (to tick screen fade-in 0x1D0)
        // without calling GameLevel::Render — NEVER throttle it! Also clean up any
        // leftover post-race state if we returned to the menu without Shutdown firing.
        a8fc::set_in_race_scene(false);
        a8range::clear();
        if (a8cheat::is_singleplayer_allowed()) {
            a8cheat::reset(false);
        }
        if (a8fc::is_freecam_enabled() || a8fc::is_time_frozen()) {
            a8fc::on_race_exit_or_restart(true);
        }
        if (!g_in_restart && (g_spawned_ai_total > 0 || g_ai_count > 0)) {
            clear_detached_rail_flags();
            reset_race_state();
        }
        orig_GameLevelUpdate(level, dt_us);
        return;
    }
    if (level && level == *(void**)(g_base + OFF_GLOBAL_GAMELEVEL) && !g_in_restart) {
        a8fc::set_in_race_scene(true);
        a8fc::restore_if_requested(level);
        void* focus_r = get_focused_racer();
        a8fc::apply_live_race_modes(level, focus_r ? focus_r : g_player_racer);
        if (a8fc::is_time_frozen()) {
            a8fc::drain_bullet_async_if_needed();
            g_was_paused = true;
            g_upd_since_render = 0;
            return;
        }
    }
    if (!level || !is_large_race() || g_in_restart || level != *(void**)(g_base + OFF_GLOBAL_GAMELEVEL)) {
        orig_GameLevelUpdate(level, dt_us);
        if (level && !g_in_restart && level == *(void**)(g_base + OFF_GLOBAL_GAMELEVEL)) {
            void* focus_r = get_focused_racer();
            a8fc::apply_cinema_camera_post_update(level, focus_r ? focus_r : g_player_racer);
        }
        return;
    }
    auto* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    bool paused = (gfx && gfx[0x251] != 0);
    if (paused) {
        g_was_paused = true;
        g_upd_since_render = 0;
        orig_GameLevelUpdate(level, dt_us);
        return;
    }
    if (g_was_paused) {
        g_was_paused = false;
        g_upd_since_render = 0;
        g_last_frame_ms = 0;
        if (g_ema_frame_ms > 20.0f) g_ema_frame_ms = 16.6f;
    }
    // Clamp giant post-pause/hitch dt_us and adaptively gate multi-tick catch-up by CPU budget:
    //  - Always run tick 0 for every render frame.
    //  - Only allow a 2nd catch-up tick if tick 0 finished in <10.5ms & ema < 22ms (prevents
    //    thermal/frequency step-down from spiralling into 2-3 ticks/frame = 17-24 FPS!).
    //  - Only allow a 3rd catch-up tick if total upd < 12ms & ema < 19ms.
    if (g_frame_ecfg.sim_catchup_guard) {
        if (dt_us > 25000u) dt_us = 16667u;
        // The EMA starts at 16.6 after a pause. Don't admit an extra
        // 9-10 ms tick before it converges on a massive starting grid.
        if ((g_ai_count>=4096 && g_race_started && g_upd_since_render>=1u) ||
            g_upd_since_render >= 3u ||
            (g_upd_since_render == 1u && (g_upd_frame_us >= 10500ULL || g_ema_frame_ms >= 22.0f)) ||
            (g_upd_since_render == 2u && (g_upd_frame_us >= 12000ULL || g_ema_frame_ms >= 19.0f))) {
            ++g_upd_skipped;
            return;
        }
    }
    refresh_focused_racer();
    ++g_upd_since_render;
    ++g_upd_ticks;
    uint64_t t0 = mono_us();
    bool prev_measuring = g_measuring_update;
    g_measuring_update = true;
    orig_GameLevelUpdate(level, dt_us);
    g_measuring_update = prev_measuring;
    {
        void* focus_r = get_focused_racer();
        a8fc::apply_cinema_camera_post_update(level, focus_r ? focus_r : g_player_racer);
    }
    uint64_t dt_wall = mono_us() - t0;
    g_upd_frame_us += dt_wall;
    g_prof_upd_us  += dt_wall;
}

using FnGameLevelRestart = void(*)(void* level, void* arg);
static FnGameLevelRestart orig_GameLevelRestart = nullptr;

static void hook_GameLevelRestart(void* level, void* arg) {
    ++g_roster_epoch;
    bool nested = g_in_restart;
    uint64_t t0 = mono_us();
    g_in_restart = true;
    if (!nested) {
        a8fc::restore_map(level);
        a8fc::on_race_exit_or_restart(true);
        a8cheat::reset(true);
        reset_traffic_state();
    }
    orig_GameLevelRestart(level, arg);
    g_in_restart = nested;
    if (!nested) {
        g_last_frame_ms = 0;
        g_upd_since_render = 0;
        g_upd_frame_us = 0;
        ENG_DIAG("GameLevel::Restart done in %.1fms (ai=%d grid=%d)",
                 (mono_us() - t0) * 0.001, g_ai_count, g_native_grid_spots);
    }
}

using FnGameLevelRender = void(*)(void* level);
static FnGameLevelRender orig_GameLevelRender = nullptr;

static uintptr_t road_path(void* level) {
    auto* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    bool enabled = gfx[0x386] && !(level == g_render_level && g_reduce_road);
    if (level == g_render_level && !enabled) g_last_gl_flags[0] = 0;
    return g_base + (enabled ? 0x9ed4ac : 0x9ed5d8);
}

static uintptr_t paraboloid_path(uint8_t* level) {
    bool enabled = level[0x631] && !(level == g_render_level && g_reduce_para);
    if (level == g_render_level && !enabled) g_last_gl_flags[1] = 0;
    return g_base + (enabled ? 0x9ef33c : 0x9ef620);
}

static void prepare_frame_fade_state() {
    g_fade_model_active = 0;
    g_last_traf_fade_cnt = 0;
    if (++g_fade_model_stamp == 0u) {
        memset(g_fade_model_tab, 0, sizeof(g_fade_model_tab));
        memset(g_traf_fade_tab, 0, sizeof(g_traf_fade_tab));
        memset(g_small_fade_tab, 0, sizeof(g_small_fade_tab));
        g_fade_model_stamp = 1u;
    }
    uint64_t now_ms = mono_ms();
    if (g_fade_last_ms > 0 && now_ms > g_fade_last_ms) {
        float dt = (float)(now_ms - g_fade_last_ms) * 0.001f;
        g_fade_dt_sec = (dt < 0.004f) ? 0.004f : ((dt > 0.10f) ? 0.10f : dt);
    } else {
        g_fade_dt_sec = 0.0167f;
    }
    g_fade_last_ms = now_ms;
    void* focused = get_focused_racer();
    void* ref = focused ? focused : g_player_racer;
    bool ref_changed = (ref != g_fade_ref_racer);
    g_fade_ref_racer = ref;
    a8fc::Vec3 fc_pos{};
    if (a8fc::get_freecam_pos(&fc_pos)) {
        g_fade_ref_pos        = { fc_pos.x, fc_pos.y, fc_pos.z };
        g_fade_ref_valid      = true;
        g_fade_ref_prev_valid = false;
        g_fade_ref_has_dir    = false;
        g_fade_ref_spd_mps    = 0.0f;
        g_fade_speed_scale    = 1.0f;
        g_fade_lead_m         = 0.0f;
        g_fade_cam_back_m     = 0.0f;
    } else {
        const Vec3f* rpos = entity_get_pos(ref);
        if (valid_pos(rpos)) {
            Vec3f vel{0.f, 0.f, 0.f};
            bool has_vel = false;
            if (ref) {
                void* veh  = *(void**)((char*)ref + 0x1b0);
                void* body = veh ? *(void**)((char*)veh + 0x08) : nullptr;
                a8cheat::Vec3f rv{0.f, 0.f, 0.f};
                if (a8cheat::rb_get_vel(body, rv)) {
                    vel = { rv.x, rv.y, rv.z };
                    has_vel = true;
                }
            }
            if (!has_vel && g_fade_ref_prev_valid && !ref_changed && g_fade_dt_sec > 0.002f) {
                float ddx = rpos->x - g_fade_ref_prev_pos.x;
                float ddy = rpos->y - g_fade_ref_prev_pos.y;
                float ddz = rpos->z - g_fade_ref_prev_pos.z;
                float dd2 = ddx * ddx + ddy * ddy + ddz * ddz;
                if (dd2 < 250.0f * 250.0f) {
                    float inv_dt = 1.0f / g_fade_dt_sec;
                    vel = { ddx * inv_dt, ddy * inv_dt, ddz * inv_dt };
                    has_vel = true;
                }
            }
            g_fade_ref_pos        = *rpos;
            g_fade_ref_prev_pos   = *rpos;
            g_fade_ref_prev_valid = true;
            g_fade_ref_valid      = true;

            float raw_spd = has_vel ? sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) : 0.0f;
            if (!isfinite(raw_spd) || raw_spd > 5000.0f) raw_spd = 0.0f;
            if (ref_changed) {
                g_fade_ref_spd_mps = raw_spd;
            } else {
                // Fast attack when accelerating, smooth release when braking so cars never pop in
                float k = (raw_spd > g_fade_ref_spd_mps) ? 14.0f : 4.5f;
                float blend = fminf(1.0f, g_fade_dt_sec * k);
                g_fade_ref_spd_mps += (raw_spd - g_fade_ref_spd_mps) * blend;
            }
            if (has_vel && raw_spd > 8.0f) {
                float inv = 1.0f / raw_spd;
                g_fade_ref_dir     = { vel.x * inv, vel.y * inv, vel.z * inv };
                g_fade_ref_has_dir = true;
            } else if (raw_spd <= 3.0f) {
                g_fade_ref_has_dir = false;
            }
            // Longitudinal fade stretch above ~288 km/h (80 m/s) + additive forward lane lead
            // above ~144 km/h (40 m/s) so even 0m/10m settings clear your driving lane smoothly
            // at 500..2500+ km/h while keeping adjacent lanes at exact slider density!
            static constexpr float V_SCALE_BASE = 80.0f;
            float sc = (g_fade_ref_spd_mps > V_SCALE_BASE) ? (g_fade_ref_spd_mps / V_SCALE_BASE) : 1.0f;
            if (sc > 12.0f) sc = 12.0f;
            g_fade_speed_scale = sc;

            static constexpr float V_LEAD_START = 40.0f;
            float lead = (g_fade_ref_spd_mps > V_LEAD_START) ? ((g_fade_ref_spd_mps - V_LEAD_START) * 0.25f) : 0.0f;
            if (lead > 320.0f) lead = 320.0f;
            g_fade_lead_m = lead;

            // Cover chase-camera blind spot behind player car so passing cars never flash on the lens
            float cam_back = 0.0f;
            if (g_fade_ref_has_dir) {
                void** rend_pp = *(void***)(g_base + OFF_GLOBAL_RENDERER_PP);
                void* rend = rend_pp ? *rend_pp : nullptr;
                void* cam = (rend && *(void***)rend) ? ((void*(*)(void*))(*(void***)rend)[0x88 / 8])(rend) : nullptr;
                if (cam) {
                    const auto* cp = (const Vec3f*)((const char*)cam + 0x20);
                    if (valid_pos(cp)) {
                        float cdx = cp->x - g_fade_ref_pos.x;
                        float cdy = cp->y - g_fade_ref_pos.y;
                        float cdz = cp->z - g_fade_ref_pos.z;
                        float cd2 = cdx * cdx + cdy * cdy + cdz * cdz;
                        if (cd2 > 1.0f && cd2 < 16.0f * 16.0f) {
                            float back = -(cdx * g_fade_ref_dir.x + cdy * g_fade_ref_dir.y + cdz * g_fade_ref_dir.z);
                            if (back > 0.5f) cam_back = fminf(back, 7.5f);
                        }
                    }
                }
            }
            g_fade_cam_back_m = cam_back;
        } else {
            g_fade_ref_valid      = false;
            g_fade_ref_prev_valid = false;
            g_fade_ref_has_dir    = false;
            g_fade_ref_spd_mps    = 0.0f;
            g_fade_speed_scale    = 1.0f;
            g_fade_lead_m         = 0.0f;
            g_fade_cam_back_m     = 0.0f;
        }
    }
}

namespace InstancedCarRenderer { static void release_previous(void* level); }
static a8car::CameraMode inst_camera(void* level) {
    if(a8fc::g_fc_in_render) return a8car::CameraMode::Free;
    if(a8fc::g_cinema_owns_cam || *(void**)((char*)level+0x950)) return a8car::CameraMode::Cinema;
    return a8car::CameraMode::Game;
}

static void hook_GameLevelRender(void* level) {
    refresh_game_settings();
    if (!level || g_in_restart || level != *(void**)(g_base + OFF_GLOBAL_GAMELEVEL))
        return orig_GameLevelRender(level);
    ScopedRangeRenderLevel range_lvl_guard(level);
    a8fc::restore_if_requested(level);
    auto* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    auto* scene = (uint8_t*)level;
    const bool trafficInst=g_frame_ecfg.gpu_instancing && g_traffic_started && g_traffic_hooked &&
        g_active_quickrace && g_race_cfg.traffic>0 && a8cheat::is_singleplayer_allowed();
    if (gfx && gfx[0x251] && a8fc::is_freecam_enabled()) {
        // Defense-in-depth: if an unanticipated modal pause sets gfx[0x251],
        // exit FreeCam cleanly and notify Java so FreeCam HUD never blocks GS_Pause.
        a8fc::restore_map(level);
        a8fc::on_race_exit_or_restart(true);
    }
    if (!is_large_race()) {
        InstancedCarRenderer::release_previous(level);
        if (!gfx[0x251] && !scene[0xd8]) {
            void* focus_r = get_focused_racer();
            const Vec3f* rpos = entity_get_pos(focus_r ? focus_r : g_player_racer);
            a8fc::Vec3 fc_fb = valid_pos(rpos) ? a8fc::Vec3{rpos->x, rpos->y, rpos->z} : a8fc::Vec3{0.f, 0.f, 5.f};
            a8fc::ScopedFreeCam fc_guard(level, &fc_fb, valid_pos(rpos));
            prepare_frame_fade_state();
            const auto ms=mono_ms();
            bool trafficCapture=a8car::start(false,ms,trafficInst,inst_camera(level),
                                             g_frame_ecfg.gpu_inst_min_dist_m);
            if(trafficCapture) a8audit::begin_gt(ms,false,true);
            g_in_gamelevel_render = true;
            orig_GameLevelRender(level);
            if(trafficCapture) {
                a8car::finish(0);
                a8audit::end_gt();
            }
            g_in_gamelevel_render = false;
            return;
        }
        return orig_GameLevelRender(level);
    }
    g_upd_since_render = 0;
    g_upd_frame_us = 0;
    if (gfx[0x251] || scene[0xd8]) {
        InstancedCarRenderer::release_previous(level);
        g_last_frame_ms = 0;
        return orig_GameLevelRender(level);
    }
    auto* track = *(uint8_t**)(g_base + 0x028e32b8);
    // On heavy water/ice tracks (Iceland, Venice), also skip Refraction (gfx+0x327) and
    // Shadow Map (gfx+0x285) passes under sustained GPU/frame pressure, recovering automatically.
    const EngineConfig& ec_pass = g_frame_ecfg;
    g_reduce_road   = !ec_pass.pass_road_refl;
    g_reduce_para   = !ec_pass.pass_para_refract;
    g_reduce_shadow = !ec_pass.pass_shadow_map;
    uint8_t sv_refract = gfx[0x327];
    uint8_t sv_shadow  = gfx[0x285];
    if (g_reduce_para)   gfx[0x327] = 0;
    if (g_reduce_shadow) gfx[0x285] = 0;

    g_last_gl_flags[0] = gfx[0x386] && track && track[0xd2] && gfx[0x2bc];
    g_last_gl_flags[1] = scene[0x631] && gfx[0x2b5] && *(void**)(scene + 0x5c0) && *(void**)(gfx + 0x1c8);
    g_last_gl_flags[2] = scene[0x632] && gfx[0x285];
    g_last_gl_flags[3] = !!gfx[0x327];
    refresh_focused_racer();
    g_render_level = level;
    g_frame_queued = false;
    const uint64_t frame_time = mono_ms();
    // Decide after ScopedFreeCam has installed (or restored) the camera.
    uint64_t start = mono_us();
    {
        void* focus_r = get_focused_racer();
        const Vec3f* rpos = entity_get_pos(focus_r ? focus_r : g_player_racer);
        a8fc::Vec3 fc_fb = valid_pos(rpos) ? a8fc::Vec3{rpos->x, rpos->y, rpos->z} : a8fc::Vec3{0.f, 0.f, 5.f};
        a8fc::ScopedFreeCam fc_guard(level, &fc_fb, valid_pos(rpos));
        const auto mode=inst_camera(level);
        const bool want=a8car::racer_request(g_frame_ecfg,mode,g_race_started,
            a8cheat::is_singleplayer_allowed(),g_ai_count);
        bool capture_cars=a8car::start(want,frame_time,trafficInst,mode,
                                       g_frame_ecfg.gpu_inst_min_dist_m,
                                       g_frame_ecfg.gpu_proxy_dist_m);
        a8audit::begin_gt(frame_time,g_frame_ecfg.diag_log_enabled && g_race_started && g_ai_count>0,capture_cars);
        prepare_frame_fade_state();
        g_in_gamelevel_render = true;
        orig_GameLevelRender(level);
        a8car::finish(g_in_queue);
        if(!g_frame_queued) InstancedCarRenderer::release_previous(level);
        g_in_gamelevel_render = false;
    }
    g_render_level = nullptr;
    gfx[0x327] = sv_refract;
    gfx[0x285] = sv_shadow;
    uint64_t finish = mono_us();
    a8audit::end_gt();
    if (!g_frame_queued) return;
    g_prof_glrend_us += finish - start;
    log_render_frame(finish / 1000);
}

static void apply_rail_tween(void* vis, AiSlot& a);
namespace InstancedCarRenderer {
static void prepare(void*);
static bool skip_tween(int);
static bool route(int);
static void upload();
}
using FnQueue = void(*)(void*);
static FnQueue orig_RenderEntityQueue;
static void hook_RenderEntityQueue(void* level) {
    if (!level || level != g_render_level || g_queue_active) return orig_RenderEntityQueue(level);
    g_frame_queued = true;
    g_queue_active = true;
    uint64_t start = mono_us();
    if (g_load.exit && !g_load.first_render) {
        g_load.first_render = start;
        g_load.render_queue = pending_textures();
        report_load();
    }
    refresh_focused_racer();
    select_visible_cohort_for_frame(level);
    g_in_queue = g_rendered = 0;
    g_prof_frust_us += mono_us() - start;
    // The render vector dirties on entity registration too. Preserve
    // native order, then use the same route as a clean frame.
    FastUpdate::sort_if_dirty(level,0x173,0x140,0x9ee670,0x9400ac8c,0xa198a0,0x9f5790);
    InstancedCarRenderer::prepare(level);
    // MT-2: Parallel batch 60Hz rail tween + Node::SetTRS + Model::UpdateNodeHierarchy
    if (g_frame_ecfg.mt_worker_enabled && g_frame_ecfg.vis_rail_tween && g_ai_count > 0) {
        static int g_mt_tw_idx[MAX_TRACKED_AI];
        int tw_cnt = 0;
        for (int i = 0; i < g_ai_count; ++i) {
            const auto& a = g_ai[i];
            if (InstancedCarRenderer::skip_tween(i)) continue;
            if (!a.selected_for_render || !a.visible_this_pass || a.refresh_transform || a.tween_valid < 2 || a.tween_applied_tick == g_sim_tick) continue;
            if (!a.vis_cached || !a.racer || *(void**)((char*)a.vis_cached + 0x1c8) != a.racer) continue;
            if (racer_is_physical(a.racer) || visible_rail_div(a, g_frame_ecfg) <= 1u) continue;
            g_mt_tw_idx[tw_cnt++] = i;
        }
        if (tw_cnt >= 64) {
            uint64_t tw0 = mono_us();
            a8mt::parallel_for(tw_cnt, 32, [&](int, int b, int e) {
                for (int k = b; k < e; ++k) {
                    auto& a = g_ai[g_mt_tw_idx[k]];
                    apply_rail_tween(a.vis_cached, a);
                }
            });
            g_prof_tween_us += mono_us() - tw0;
        }
    }
    if (*((uint8_t*)level + 0x173) == 0) {
        const uintptr_t car_rend_fn  = g_base + OFF_CAR_ENTITY_RENDER;
        const uintptr_t bike_rend_fn = g_base + OFF_BIKE_ENTITY_RENDER;
        size_t idx_ent = 0;
        while (true) {
            void** begin = *(void***)((char*)level + 0x140);
            void** end   = *(void***)((char*)level + 0x148);
            if (!begin || end <= begin || idx_ent >= (size_t)(end - begin)) break;
            void* ent = begin[idx_ent++];
            if (!ent) continue;
            uintptr_t vt = *(uintptr_t*)ent;
            uintptr_t fn100 = vt ? *(uintptr_t*)(vt + 0x100) : 0;
            if (!fn100) continue;
            if (fn100 == car_rend_fn || fn100 == bike_rend_fn) {
                int ai_i = managed_idx(ent);
                if (ai_i >= 0) {
                    if (!g_ai[ai_i].selected_for_render || !g_ai[ai_i].visible_this_pass) continue;
                    ++g_in_queue;
                    if ((fn100 == car_rend_fn || fn100 == bike_rend_fn) && InstancedCarRenderer::route(ai_i)) continue;
                }
            }
            ((void(*)(void*))fn100)(ent);
        }
        InstancedCarRenderer::upload();
    } else {
        void** begin = *(void***)((char*)level + 0x140);
        void** end   = *(void***)((char*)level + 0x148);
        for (void** p = begin; p && p < end; ++p) {
            int i = managed_idx(*p);
            if (i >= 0 && g_ai[i].selected_for_render && g_ai[i].visible_this_pass) ++g_in_queue;
        }
        orig_RenderEntityQueue(level);
    }
    g_prof_qtot_us += mono_us() - start;
    g_queue_active = false;
}

// ============================================================================
// Hook 7: AiInputController::Update (0x0046A840), UpdateRailMode (0x004692EC),
//         and rail decision relay (0x00469850)
// ============================================================================
using FnAiCtrlUpdate = void(*)(void* ctrl, uint32_t dt);
static FnAiCtrlUpdate orig_AiCtrlUpdate = nullptr;

static bool hook_UpdateRailMode(void* ctrl, uint32_t dt);

static void hook_AiCtrlUpdate(void* ctrl, uint32_t dt) {
    if (!ctrl) return;
    void* racer = *(void**)((char*)ctrl + 0x38);
    if (!g_in_restart && g_cur_race_mode == 1 && racer && !protected_racer(racer) && !racer_is_visible_entity(racer)) {
        *(float*)((char*)ctrl + 0x218) = 0.0f;
        if (racer_is_physical(racer) || *(uint8_t*)((char*)racer + 0x235) != 0) {
            racer_force_disable_physics(racer);
            ++g_elim_ghost_cleaned;
        }
        return;
    }
    if (!is_large_race()) {
        orig_AiCtrlUpdate(ctrl, dt);
        return;
    }
    int idx = find_or_link_ctrl(ctrl, racer);
    if (idx < 0 || g_ai[idx].non_rail) return orig_AiCtrlUpdate(ctrl, dt);
    uint32_t step_div = 1u;
    bool     has_pre_map = false;
    Vec3f    pre_map_pos{0.f, 0.f, 0.f};
    {
        auto& a = g_ai[idx];
        if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
        if (a.eliminated) {
            *(float*)((char*)ctrl + 0x218) = 0.0f;
            if (racer && racer_is_physical(racer) && *(void***)racer) {
                // Match disabled-AI path at 0x46a940 (apply brake without entering/exiting Rail Mode)
                ((void(*)(void*, uint32_t))(*(void***)racer)[0x2b0 / 8])(racer, 1u);
            }
            return;
        }
        bool rail_ready = (*(float*)((char*)ctrl + 0x218) > 0.0f);
        if (a.want_rail && rail_ready) {
            const EngineConfig& ec = g_frame_ecfg;
            float wake_d = (float)ec.phys_wake_dist_m;
            uint32_t div = 1u;
            bool is_vis_throttled = false;
            if (ec.hidden_rail_div > 1 && a.tier == SimTier::HiddenRail && !a.selected_for_render &&
                !(a.in_frustum && a.dist2 <= wake_d * wake_d)) {
                div = effective_hidden_rail_div(a, ec, true);
            } else if (a.selected_for_render && !racer_is_physical(a.racer)) {
                div = visible_rail_div(a, ec);
                is_vis_throttled = (div > 1u);
            }
            step_div = div;
            if (div > 1u) {
                a.pending_ms += dt;
                if (((g_sim_tick + a.ordinal) % div) != 0) return;
                dt = a.pending_ms;
                a.pending_ms = 0;
                if (is_vis_throttled) {
                    a.rail_stepped = 1;
                    a.refresh_transform = true;
                    a.tween_step_ms = g_race_elapsed_ms;
                    a.tween_dur_ms  = (dt >= 16u && dt <= 1000u) ? dt : 50u;
                } else {
                    a.tween_valid = 0;
                }
                if (a.map_tween_valid == 0 && racer) {
                    const Vec3f* pp = entity_get_pos(racer);
                    if (valid_pos(pp)) {
                        pre_map_pos = *pp;
                        has_pre_map = true;
                    }
                }
            } else {
                a.tween_valid = 0;
                a.map_tween_valid = 0;
                if (a.pending_ms > 0) {
                    dt += a.pending_ms;
                    a.pending_ms = 0;
                }
            }
        } else {
            a.tween_valid = 0;
            a.map_tween_valid = 0;
            if (a.pending_ms > 0) {
                dt += a.pending_ms;
                a.pending_ms = 0;
            }
        }
    }
    uint64_t t0 = mono_us();
    // Knockdown/Infected/StuntShow subclasses override vt[+0xE0] to `return 0` (no rail).
    // Drive UpdateRailMode directly so out-of-bubble cars glide on Rail instead of dumping
    // all 2,047 cars into Bullet physics; in-bubble cars fall through to full subclass AI!
    bool ran_rail_direct = false;
    if (no_rail_vtable_controller(ctrl)) {
        ran_rail_direct = hook_UpdateRailMode(ctrl, dt);
    }
    if (!ran_rail_direct) {
        orig_AiCtrlUpdate(ctrl, dt);
    }
    if (step_div > 1u && racer) {
        auto& a = g_ai[idx];
        const Vec3f* p = entity_get_pos(racer);
        if (valid_pos(p)) {
            Vec3f prev_p = a.map_tween_valid >= 1 ? a.map_curr_pos : pre_map_pos;
            bool have_prev = (a.map_tween_valid >= 1) || has_pre_map;
            float dx = p->x - prev_p.x;
            float dy = p->y - prev_p.y;
            float dz = p->z - prev_p.z;
            if (have_prev && (dx * dx + dy * dy + dz * dz) < 300.0f * 300.0f) {
                a.map_prev_pos    = prev_p;
                a.map_curr_pos    = *p;
                a.map_step_ms     = g_race_elapsed_ms;
                a.map_dur_ms      = (dt >= 16u && dt <= 4000u) ? dt : 50u;
                a.map_tween_valid = 2;
            } else {
                a.map_prev_pos    = a.map_curr_pos = *p;
                a.map_step_ms     = g_race_elapsed_ms;
                a.map_dur_ms      = 0;
                a.map_tween_valid = 1;
            }
        }
    }
    g_prof_ai_us += (mono_us() - t0);
}

using FnUpdateRailMode = bool(*)(void* ctrl, uint32_t dt);
static FnUpdateRailMode orig_UpdateRailMode = nullptr;

static bool hook_UpdateRailMode(void* ctrl, uint32_t dt) {
    if (!ctrl) return false;
    void* racer = *(void**)((char*)ctrl + 0x38);
    if (!g_in_restart && g_cur_race_mode == 1 && racer && !protected_racer(racer)) {
        if (!racer_is_visible_entity(racer)) {
            *(float*)((char*)ctrl + 0x218) = 0.0f;
            if (racer_is_physical(racer) || *(uint8_t*)((char*)racer + 0x235) != 0) {
                racer_force_disable_physics(racer);
                ++g_elim_ghost_cleaned;
            }
            return false;
        }
        // Vanilla A8++ (0x46A858) calls UpdateRailMode BEFORE checking ctrl+0x98 (m_enabled).
        // If AI is disabled & wrecked (eliminated), never exit Rail Mode and un-wreck/re-add to Bullet!
        if (*(uint8_t*)((char*)ctrl + 0x98) == 0 && racer_is_wrecked(racer)) {
            *(float*)((char*)ctrl + 0x218) = 0.0f;
            return false;
        }
    }
    uint32_t rail_dt = (racer && racer != g_player_racer)
        ? a8cheat::scale_rail_ai_dt(dt, g_sim_tick + (uint32_t)(uintptr_t)ctrl)
        : dt;
    if (!is_large_race()) {
        if (g_frame_ecfg.ai_equal_forks) {
            apply_equal_fork_routing(ctrl, 120.0f);
        }
        return orig_UpdateRailMode(ctrl, rail_dt);
    }
    int idx = find_or_link_ctrl(ctrl, racer);
    if (idx < 0 || g_ai[idx].non_rail) return orig_UpdateRailMode(ctrl, dt);

    auto& a = g_ai[idx];
    if (a.eliminated) {
        *(float*)((char*)ctrl + 0x218) = 0.0f;
        return false;
    }
    if (!g_race_started || a.tier == SimTier::Parked) {
        return (racer && !racer_is_physical(racer));
    }
    if (a.tier == SimTier::Finished) {
        if (racer && !racer_is_physical(racer)) return true;
    }

    if (g_frame_ecfg.ai_equal_forks && a.want_rail) {
        float lookahead = fmaxf(120.0f, (float)dt * 0.14f + 50.0f);
        apply_equal_fork_routing(ctrl, lookahead);
    }

    // Save/restore native flags so finished/post-finish cars keep cruising on Rail smoothly
    uint8_t& ai_fin    = *(uint8_t*)((char*)ctrl + 0x7a);
    uint8_t& p_fin     = *(uint8_t*)((char*)ctrl + 0x7b);
    uint8_t& allowed   = *(uint8_t*)((char*)ctrl + 0x7c);
    uint8_t& remove_rb = *(uint8_t*)((char*)ctrl + 0xce); // 0x4694d0: MUST be 1 to call SetRailPhysics(0x14dee50)!
    uint8_t sv_aifin   = ai_fin;
    uint8_t sv_pfin    = p_fin;
    uint8_t sv_allow   = allowed;
    uint8_t sv_remove  = remove_rb;

    allowed   = 1;
    remove_rb = 1;
    if (a.want_rail) {
        ai_fin = 0;
        p_fin  = 0;
    }

    uint32_t previous = g_rail_override;
    void* owner = g_rail_owner;
    g_rail_owner = ctrl;
    g_rail_override = a.want_rail ? 1u : 2u;
    bool res = orig_UpdateRailMode(ctrl, rail_dt);
    g_rail_owner = owner;
    g_rail_override = previous;

    ai_fin  = sv_aifin;
    p_fin   = sv_pfin;
    allowed = sv_allow;
    remove_rb = sv_remove;

    if (racer) {
        // Hard guarantee: if car is running in Rail Mode (res==true) and still in Bullet, remove it now!
        if (a.want_rail && res && racer_is_physical(racer)) {
            racer_set_rail_physics(racer, true);
        }
        bool now_phys = racer_is_physical(racer);
        if (now_phys) {
            if (a.tier != SimTier::Physical) {
                a.phys_enter_ms = a.last_switch_ms = g_race_elapsed_ms;
                a.rail_pos_valid = false;
                a.smooth_valid = 0;
                a.rail_airborne = 0;
                a.on_magnetic = 0;
            }
            a.tier = SimTier::Physical;
        } else if (a.tier == SimTier::Physical) {
            a.last_switch_ms = g_race_elapsed_ms;
            a.tier = a.selected_for_render ? SimTier::VisibleRail : SimTier::HiddenRail;
        }
    }
    return res;
}

// Resolve TLS on the simulation thread. A captured installer-thread address
// would point to the wrong override when Android uses emulated TLS.
static uintptr_t decide_rail(void* ctrl, const uint8_t* seg) {
    if (ctrl == g_rail_owner && g_rail_override)
        return g_base + (g_rail_override == 1 ? OFF_AICTRL_RAIL_ENTER_DST : OFF_AICTRL_RAIL_EXIT_DST);
    return g_base + (seg[0x3d] ? OFF_AICTRL_RAIL_CONT_DST : OFF_AICTRL_RAIL_DISALLOW_DST);
}

struct LaneBounds { float left, right; };
static LaneBounds lane_bounds(const void* seg, float t, bool rail) {
    const char* s = (const char*)seg;
    float w0 = *(const float*)(s+0x44), w1 = *(const float*)(s+0x48);
    if (!width_logged[rail]) {
        width_logged[rail] = true;
        float raw[5];
        memcpy(raw, s+0x3c, sizeof(raw));
        ENG_DIAG("RoadWidth %s t=%.4f seg[3c/40/44/48/4c]=%.5g/%.5g/%.5g/%.5g/%.5g",
                 rail ? "rail" : "phys", t, raw[0], raw[1], raw[2], raw[3], raw[4]);
    }
    t = isfinite(t) ? fminf(1.f, fmaxf(t, 0.f)) : 0.f;
    bool valid0 = w0 >= 3 && w0 <= 120, valid1 = w1 >= 3 && w1 <= 120;
    if (w0 == 200.f || w1 == 200.f) ++g_width.defaults;
    if ((!valid0 && w0 != 200.f) || (!valid1 && w1 != 200.f)) ++g_width.invalid;
    float left, right;
    if (valid0 || valid1) {
        float w = valid0 && valid1 ? w0 + t*(w1-w0) : valid0 ? w0 : w1;
        left = right = w*.5f;
    } else {
        auto* probe = sample_for(s, t);
        if (!probe || !probe->done) {
            ++g_width.pending;
            return {7.45f, 7.45f};
        }
        left = probe->left;
        right = probe->right;
        // A missing wall on an open road gives no reliable width. Keep
        // the old fallback on that side and respect a nearer wall on the other.
        if (!left || !right) {
            ++g_width.misses;
            return {left ? fminf(left,8.f)-.55f : 7.45f, right ? fminf(right,8.f)-.55f : 7.45f};
        }
        ++g_width.measured;
    }
    float width = left+right;
    if (!g_width.samples || width < g_width.min_w) g_width.min_w = width;
    g_width.max_w = fmaxf(g_width.max_w, width);
    g_width.sum += width;
    ++g_width.samples;
    return {left-.55f, right-.55f};
}
static float bound_lane(float v, LaneBounds limits) {
    return fmaxf(-limits.left, fminf(v, limits.right));
}

static float clamp_offset(float x, float limit) {
    return fmaxf(-limit, fminf(limit, x));
}

static float compute_wide_lane_meters(AiSlot& a, LaneBounds limit, float dt_sec, bool apply_sep) {
    float weave = 0.08f * sinf(g_race_elapsed_ms * 0.00032f + a.ordinal * 1.37f);
    float fraction = .5f + .5f*clamp_offset(a.lane_pref + weave, 1.f);
    float target = fraction*(limit.left + limit.right) - limit.left;
    if (apply_sep && a.sep_bias != 0.0f) {
        target = bound_lane(target + a.sep_bias, limit);
    }
    bool separating = apply_sep && fabsf(a.sep_bias) > 0.25f;
    float rate = separating ? 5.5f : 3.f;
    float max_speed = separating ? 11.f : 6.f;
    float step = (target - a.lane_cur) * (1.f - expf(-rate * dt_sec));
    a.lane_cur = bound_lane(a.lane_cur + clamp_offset(step, max_speed * dt_sec), limit);
    a.lane_ms = g_race_elapsed_ms;
    g_width.max_lane = fmaxf(g_width.max_lane, fabsf(a.lane_cur));
    return a.lane_cur;
}

static AiSlot* lane_slot(void* ctrl) {
    if (!ctrl || !is_large_race() || !g_race_started || g_in_restart) return nullptr;
    int idx = managed_idx(*(void**)((char*)ctrl + 0x38));
    if (idx < 0) return nullptr;
    auto& a = g_ai[idx];
    if (a.ctrl != ctrl || a.non_rail || a.tier == SimTier::Parked || a.tier == SimTier::Finished)
        return nullptr;
    return &a;
}

using FnUpdateRoute = void(*)(void* ctrl, uint32_t dt);
static FnUpdateRoute orig_UpdateRoute = nullptr;

static void hook_UpdateRoute(void* ctrl, uint32_t dt) {
    if (!ctrl) return;
    bool eq = g_frame_ecfg.ai_equal_forks != 0;
    if (!eq) {
        orig_UpdateRoute(ctrl, dt);
        return;
    }
    uint16_t prev_way = *(uint16_t*)((char*)ctrl + 0x68);
    // Suppress vanilla 500ms deterministic rubberbanding branch override (0x46c668..0x46cab4)
    *(uint32_t*)((char*)ctrl + 0x190) = 0;
    orig_UpdateRoute(ctrl, dt);
    uint16_t after_way = *(uint16_t*)((char*)ctrl + 0x68);
    if (after_way != prev_way) {
        fork_clear_ctrl_state(ctrl);
    }
    apply_equal_fork_routing(ctrl, 130.0f);
}

extern "C" __attribute__((naked,used)) void a8eng_make_rot_from_dir_up(
        uintptr_t, Quat4f*, const Vec3f*, const Vec3f*) {
    asm volatile(
        "mov x16, x0\n"
        "mov x8, x1\n"
        "mov x0, x2\n"
        "mov x1, x3\n"
        "br x16\n"
    );
}

static inline Quat4f quat_nlerp(const Quat4f& q1, const Quat4f& q2_in, float alpha) {
    Quat4f q2 = q2_in;
    float dot = q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
    if (dot < 0.0f) { q2.x = -q2.x; q2.y = -q2.y; q2.z = -q2.z; q2.w = -q2.w; }
    float inv = 1.0f - alpha;
    Quat4f r{q1.x * inv + q2.x * alpha, q1.y * inv + q2.y * alpha,
             q1.z * inv + q2.z * alpha, q1.w * inv + q2.w * alpha};
    float len2 = r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w;
    if (len2 > 1e-10f && isfinite(len2)) {
        float s = 1.0f / sqrtf(len2);
        r.x *= s; r.y *= s; r.z *= s; r.w *= s;
        return r;
    }
    return q2_in;
}

static bool eval_hermite_rail(void* ctrl, const char* curSeg, float t,
                              Vec3f& outCenter, Vec3f& outTangent, Vec3f& outSide) {
    Vec3f p0, p1, curDir, curSide;
    memcpy(&p0, curSeg + 0x00, sizeof(p0));
    memcpy(&p1, curSeg + 0x0c, sizeof(p1));
    memcpy(&curDir, curSeg + 0x18, sizeof(curDir));
    memcpy(&curSide, curSeg + 0x24, sizeof(curSide));
    if (!valid_pos(&p0) || !valid_pos(&p1)) return false;

    Vec3f chord{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    float segLen = sqrtf(chord.x * chord.x + chord.y * chord.y + chord.z * chord.z);
    if (!isfinite(segLen) || segLen < 0.05f) return false;
    Vec3f uCur{chord.x / segLen, chord.y / segLen, chord.z / segLen};
    Vec3f uPrev = uCur;
    Vec3f uNext = uCur;

    void* wayMgr = get_way_manager();
    if (wayMgr) {
        const char* graph = *(const char* const*)wayMgr;
        const char* segBeg = graph ? *(const char* const*)(graph + 0x00) : nullptr;
        const char* segEnd = graph ? *(const char* const*)(graph + 0x08) : nullptr;
        const TrackWayEntry* wayBeg = *(const TrackWayEntry* const*)((const char*)wayMgr + 0x08);
        const TrackWayEntry* wayEnd = *(const TrackWayEntry* const*)((const char*)wayMgr + 0x10);
        uint32_t segCnt = (segBeg && segEnd > segBeg) ? (uint32_t)((size_t)(segEnd - segBeg) / 0x88u) : 0;
        uint32_t wayCnt = (wayBeg && wayEnd > wayBeg) ? (uint32_t)(wayEnd - wayBeg) : 0;
        RouteCursor cur;
        memcpy(&cur, (const char*)ctrl + 0x68, sizeof(cur));
        if (cur.wayIdx < wayCnt && cur.segId < segCnt) {
            using FnStepSeg = RouteCursor(*)(void*, const RouteCursor*);
            RouteCursor prevC = ((FnStepSeg)(g_base + OFF_WAYMGR_PREV_SEG))(wayMgr, &cur);
            RouteCursor nextC = ((FnStepSeg)(g_base + OFF_WAYMGR_NEXT_SEG))(wayMgr, &cur);
            if (prevC.segId < segCnt && prevC.segId != cur.segId) {
                const char* ps = segBeg + (size_t)prevC.segId * 0x88u;
                Vec3f pp0, pp1;
                memcpy(&pp0, ps + 0x00, sizeof(pp0));
                memcpy(&pp1, ps + 0x0c, sizeof(pp1));
                float d2 = (pp1.x - p0.x)*(pp1.x - p0.x) + (pp1.y - p0.y)*(pp1.y - p0.y) + (pp1.z - p0.z)*(pp1.z - p0.z);
                if (d2 < 4.0f) {
                    uPrev = vec3_norm({pp1.x - pp0.x, pp1.y - pp0.y, pp1.z - pp0.z}, uCur);
                }
            }
            if (nextC.segId < segCnt && nextC.segId != cur.segId) {
                const char* ns = segBeg + (size_t)nextC.segId * 0x88u;
                Vec3f np0, np1;
                memcpy(&np0, ns + 0x00, sizeof(np0));
                memcpy(&np1, ns + 0x0c, sizeof(np1));
                float d2 = (np0.x - p1.x)*(np0.x - p1.x) + (np0.y - p1.y)*(np0.y - p1.y) + (np0.z - p1.z)*(np0.z - p1.z);
                if (d2 < 4.0f) {
                    uNext = vec3_norm({np1.x - np0.x, np1.y - np0.y, np1.z - np0.z}, uCur);
                }
            }
        }
    }

    // C1-continuous direction-averaged vertex tangents scaled by segLen (overshoot-free for uneven chords)
    Vec3f t0Dir = vec3_norm({uPrev.x + uCur.x, uPrev.y + uCur.y, uPrev.z + uCur.z}, uCur);
    Vec3f t1Dir = vec3_norm({uCur.x + uNext.x, uCur.y + uNext.y, uCur.z + uNext.z}, uCur);
    Vec3f m0{t0Dir.x * segLen, t0Dir.y * segLen, t0Dir.z * segLen};
    Vec3f m1{t1Dir.x * segLen, t1Dir.y * segLen, t1Dir.z * segLen};

    t = isfinite(t) ? fminf(1.0f, fmaxf(0.0f, t)) : 0.0f;
    float t2 = t * t, t3 = t2 * t;
    float h00 =  2.0f * t3 - 3.0f * t2 + 1.0f;
    float h10 =         t3 - 2.0f * t2 + t;
    float h01 = -2.0f * t3 + 3.0f * t2;
    float h11 =         t3 -        t2;

    outCenter = {
        h00 * p0.x + h10 * m0.x + h01 * p1.x + h11 * m1.x,
        h00 * p0.y + h10 * m0.y + h01 * p1.y + h11 * m1.y,
        h00 * p0.z + h10 * m0.z + h01 * p1.z + h11 * m1.z
    };

    float dh00 =  6.0f * t2 - 6.0f * t;
    float dh10 =  3.0f * t2 - 4.0f * t + 1.0f;
    float dh01 = -6.0f * t2 + 6.0f * t;
    float dh11 =  3.0f * t2 - 2.0f * t;

    Vec3f dPos{
        dh00 * p0.x + dh10 * m0.x + dh01 * p1.x + dh11 * m1.x,
        dh00 * p0.y + dh10 * m0.y + dh01 * p1.y + dh11 * m1.y,
        dh00 * p0.z + dh10 * m0.z + dh01 * p1.z + dh11 * m1.z
    };
    outTangent = vec3_norm(dPos, uCur);

    // Smooth horizontal lateral basis orthogonal to tangent, handedness-matched to curSeg->side
    Vec3f s{outTangent.y, -outTangent.x, 0.0f};
    s = vec3_norm(s, curSide);
    if (vec3_dot(s, curSide) < 0.0f) { s.x = -s.x; s.y = -s.y; s.z = -s.z; }
    outSide = s;
    return valid_pos(&outCenter);
}

extern "C" void a8eng_apply_rail_pose(void* ctrl, const void* seg, Vec3f* pos, Quat4f* rot) {
    auto* a = lane_slot(ctrl);
    if (!a || !seg || !valid_pos(pos)) return;
    Vec3f basis, seg_dir;
    memcpy(&seg_dir, (const char*)seg + 0x18, sizeof(seg_dir));
    memcpy(&basis,   (const char*)seg + 0x24, sizeof(basis));
    if (!valid_pos(&basis) || !valid_pos(&seg_dir)) return;
    seg_dir = vec3_norm(seg_dir, {1.0f, 0.0f, 0.0f});
    float t = *(float*)((char*)ctrl + 0x74);
    float dt_sec = (g_race_elapsed_ms - a->lane_ms) * 0.001f;
    float prev_lane = a->lane_cur;
    float lane = compute_wide_lane_meters(*a, lane_bounds(seg, t, true), dt_sec, false);

    // Query static 3D surface frame for this (seg, bin) — O(1) once cached!
    // Allows even distant visible cars (up to 600m) to align cleanly on Sector 8 / Terra 9 magnetic loops!
    Vec3f hint_up = a->smooth_valid ? a->smooth_up : Vec3f{0.0f, 0.0f, 1.0f};
    bool allow_sf_req = g_frame_ecfg.rail_ground_snap && (a->selected_for_render || a->dist2 < 600.f * 600.f);
    SegSurfSample* sf = g_frame_ecfg.rail_ground_snap
        ? seg_surf_for(seg, t, *pos, seg_dir, hint_up, allow_sf_req)
        : nullptr;
    bool is_mag_seg = (sf && sf->done && sf->valid && sf->is_magnetic);

    // Limit full Hermite + per-lane smooth solver to near/mid-range (< 360m);
    // far cars (> 360m) use the ultra-cheap path, STILL applying cached magnetic 3D alignment!
    bool do_smooth = g_frame_ecfg.rail_smooth_motion && rot && (a->dist2 < 360.f * 360.f);

    if (!do_smooth) {
        a->smooth_valid = 0;
        a->rail_airborne = 0;
        a->on_magnetic = 0;
        if (is_mag_seg) {
            Vec3f surf_up = sf->normal;
            Vec3f rside = vec3_norm(vec3_cross(seg_dir, surf_up), basis);
            float coff = vec3_dot(vec3_sub(sf->hit_pos, sf->spline_pos), surf_up);
            if (!isfinite(coff)) coff = 0.0f;
            if (coff >  6.0f) coff =  6.0f;
            if (coff < -14.0f) coff = -14.0f;
            float eff_lane = lane;
            if (sf->is_tube) {
                eff_lane = clamp_offset(eff_lane * 0.55f, 3.2f);
            } else if (*(const float*)((const char*)seg + 0x44) == 200.f) {
                eff_lane = clamp_offset(eff_lane, 5.0f);
            }
            Vec3f shifted = vec3_add(*pos, vec3_scale(surf_up, coff + g_car_z_bias));
            shifted = vec3_add(shifted, vec3_scale(rside, eff_lane));
            if (!valid_pos(&shifted)) return;
            if (!a->want_rail) {
                shifted.z -= 1.0f;
                shifted = vec3_add(shifted, vec3_scale(surf_up, 0.15f));
            }
            if (rot) {
                Vec3f fwd = vec3_norm(vec3_sub(seg_dir, vec3_scale(surf_up, vec3_dot(seg_dir, surf_up))), seg_dir);
                Quat4f mq = *rot;
                a8eng_make_rot_from_dir_up(g_base + OFF_MAKE_ROT_DIR_UP, &mq, &fwd, &surf_up);
                if (isfinite(mq.x) && isfinite(mq.y) && isfinite(mq.z) && isfinite(mq.w)) *rot = mq;
            }
            a->last_rail_pos = *pos = shifted;
            a->rail_pos_valid = true;
            return;
        }
        Vec3f shifted{pos->x + basis.x * lane, pos->y + basis.y * lane, pos->z + basis.z * lane};
        if (!valid_pos(&shifted)) return;
        if (g_frame_ecfg.rail_ground_snap && (a->selected_for_render || a->dist2 < 220.f * 220.f)) {
            GroundSample* gs = ground_sample_for(seg, t, lane, shifted);
            if (gs && gs->done) {
                float target_dz = gs->has_ground
                    ? (ground_plane_z(*gs, shifted.x, shifted.y) + g_car_z_bias - shifted.z)
                    : 0.0f;
                if (!a->ground_inited) {
                    a->ground_dz = target_dz;
                    a->ground_inited = true;
                } else {
                    float alpha = 1.0f - expf(-12.0f * fminf(fmaxf(dt_sec, 0.004f), 0.1f));
                    a->ground_dz += (target_dz - a->ground_dz) * alpha;
                }
                shifted.z += a->ground_dz;
                if (!a->want_rail && gs->has_ground) shifted.z -= 0.85f;
            }
        }
        a->last_rail_pos = *pos = shifted;
        a->rail_pos_valid = true;
        return;
    }

    // ---- Stage 1: C1 Cubic Hermite Spline Position & Tangent ----
    Vec3f center = *pos, tangent = seg_dir, side = basis;
    eval_hermite_rail(ctrl, (const char*)seg, t, center, tangent, side);

    float s_dt = a->smooth_valid ? (g_race_elapsed_ms - a->smooth_ms) * 0.001f : 0.0167f;
    if (s_dt < 0.004f) s_dt = 0.004f;
    if (s_dt > 0.35f)  s_dt = 0.35f; // handles 8x-throttled distant rail steps cleanly
    a->smooth_ms = g_race_elapsed_ms;

    float speed = *(float*)((char*)ctrl + 0x230);
    if (!isfinite(speed) || speed < 8.0f) speed = 30.0f;
    float lane_vel = (dt_sec > 0.004f && dt_sec < 0.25f) ? ((lane - prev_lane) / dt_sec) : 0.0f;
    if (lane_vel > 10.0f) lane_vel = 10.0f;
    if (lane_vel < -10.0f) lane_vel = -10.0f;
    float steer_ratio = clamp_offset(lane_vel / speed, 0.22f);

    // ========================================================================
    // Mode 1: Full 3D Non-Horizontal / Magnetic Road Alignment
    //  Handles banked walls, 90-deg vertical wall-rides, 180-deg inverted Mobius ceilings,
    //  and 360-deg circular magnetic tubes (Sector 8 & Terra 9) with zero horizontal-Z assumptions!
    // ========================================================================
    if (g_frame_ecfg.rail_ground_snap && is_mag_seg) {
        a->on_magnetic = 1;
        a->rail_airborne = 0;

        Vec3f surf_up = sf->normal;
        Vec3f road_side = vec3_norm(vec3_cross(tangent, surf_up), side);
        float coff = vec3_dot(vec3_sub(sf->hit_pos, sf->spline_pos), surf_up);
        if (!isfinite(coff)) coff = 0.0f;
        if (coff >  6.0f) coff =  6.0f;
        if (coff < -14.0f) coff = -14.0f;
        Vec3f base_pt = vec3_add(center, vec3_scale(surf_up, coff));

        Vec3f road_pos = vec3_add(base_pt, vec3_scale(surf_up, g_car_z_bias));
        Vec3f target_up = surf_up;

        if (sf->is_tube) {
            // Circular / U-shaped magnetic tube: cast radially from inside the tube along
            // theta = lane_frac * +-62 deg so every lane banks cleanly onto the curved inner wall!
            float lane_frac = clamp_offset(a->lane_pref, 1.0f);
            float theta = lane_frac * 1.08f; // +-61.9 deg
            float ct = cosf(theta), st = sinf(theta);
            Vec3f ray_dir = vec3_norm({
                -ct * surf_up.x + st * road_side.x,
                -ct * surf_up.y + st * road_side.y,
                -ct * surf_up.z + st * road_side.z
            }, vec3_scale(surf_up, -1.0f));
            float lift = (sf->hit_dist < 3.5f) ? (3.5f - sf->hit_dist) : 0.0f;
            Vec3f tube_org = vec3_add(center, vec3_scale(surf_up, lift));
            GroundSample* gs = ground_sample_for_3d(seg, t, lane_frac * 7.5f, tube_org, ray_dir, surf_up, true);
            if (gs && gs->done && gs->has_ground) {
                float dt_along = vec3_dot(vec3_sub(tube_org, gs->probe_pos), tangent);
                if (!isfinite(dt_along)) dt_along = 0.0f;
                Vec3f q_curr = vec3_add(gs->hit_pos, vec3_scale(tangent, dt_along));
                road_pos  = project_onto_plane_3d(q_curr, gs->hit_pos, gs->normal, g_car_z_bias);
                target_up = gs->normal;
            } else {
                float safe_l = clamp_offset(lane * 0.50f, 3.0f);
                road_pos  = vec3_add(vec3_add(base_pt, vec3_scale(road_side, safe_l)), vec3_scale(surf_up, g_car_z_bias));
                target_up = surf_up;
            }
        } else {
            // Banked / vertical / inverted magnetic ribbon: offset strictly along road_side (T x N),
            // probe along -surf_up, and pull cars inward if their lane goes past the ribbon edge!
            float eff_lane = lane;
            if (*(const float*)((const char*)seg + 0x44) == 200.f) {
                eff_lane = clamp_offset(eff_lane, 5.5f);
            }
            Vec3f q_cand = vec3_add(base_pt, vec3_scale(road_side, eff_lane));
            Vec3f ray_dir = vec3_scale(surf_up, -1.0f);
            GroundSample* gs = ground_sample_for_3d(seg, t, eff_lane, q_cand, ray_dir, surf_up, false);
            if (gs && gs->done && gs->has_ground) {
                road_pos  = project_onto_plane_3d(q_cand, gs->hit_pos, gs->normal, g_car_z_bias);
                target_up = gs->normal;
            } else if (gs && gs->done && !gs->has_ground) {
                // Outside ribbon edge: pull inward onto guaranteed magnetic surface around centerline
                Vec3f q_in = vec3_add(base_pt, vec3_scale(road_side, eff_lane * 0.30f));
                road_pos  = vec3_add(q_in, vec3_scale(surf_up, g_car_z_bias));
                target_up = surf_up;
            } else {
                road_pos  = vec3_add(q_cand, vec3_scale(surf_up, g_car_z_bias));
                target_up = surf_up;
            }
        }

        // Smooth 3D offset relative to Hermite center (zero forward lag, smooth across twists/bins!)
        Vec3f target_off = vec3_sub(road_pos, center);
        if (!a->smooth_valid) {
            a->smooth_off = target_off;
            a->smooth_up  = target_up;
        } else {
            float off_a = 1.0f - expf(-20.0f * s_dt);
            a->smooth_off = {
                a->smooth_off.x + (target_off.x - a->smooth_off.x) * off_a,
                a->smooth_off.y + (target_off.y - a->smooth_off.y) * off_a,
                a->smooth_off.z + (target_off.z - a->smooth_off.z) * off_a
            };
            float up_a = 1.0f - expf(-20.0f * s_dt);
            a->smooth_up = blend_unit_vec3(a->smooth_up, target_up, up_a, tangent);
        }

        Vec3f shifted = vec3_add(center, a->smooth_off);
        if (!valid_pos(&shifted)) return;
        a->smooth_z  = shifted.z;
        a->smooth_vz = 0.0f;
        a->ground_dz = shifted.z - center.z;
        a->ground_inited = true;

        Vec3f eff_side = vec3_norm(vec3_cross(tangent, a->smooth_up), road_side);
        Vec3f fwd = vec3_add(tangent, vec3_scale(eff_side, steer_ratio));
        float fd = vec3_dot(fwd, a->smooth_up);
        fwd = vec3_norm(vec3_sub(fwd, vec3_scale(a->smooth_up, fd)), tangent);

        Quat4f target_q = *rot;
        a8eng_make_rot_from_dir_up(g_base + OFF_MAKE_ROT_DIR_UP, &target_q, &fwd, &a->smooth_up);
        if (isfinite(target_q.x) && isfinite(target_q.y) && isfinite(target_q.z) && isfinite(target_q.w)) {
            if (!a->smooth_valid) {
                a->smooth_rot = target_q;
            } else {
                float rot_a = 1.0f - expf(-22.0f * s_dt);
                a->smooth_rot = quat_nlerp(a->smooth_rot, target_q, rot_a);
            }
            *rot = a->smooth_rot;
        }
        if (!a->want_rail) {
            // Cancel vanilla's +1.0m world-Z lift on Rail->Phys exit & place 0.15m off the magnetic surface!
            shifted.z -= 1.0f;
            shifted = vec3_add(shifted, vec3_scale(a->smooth_up, 0.15f));
        }
        a->smooth_valid = 1;
        a->last_rail_pos = *pos = shifted;
        a->rail_pos_valid = true;
        return;
    }

    // ========================================================================
    // Mode 2: Normal Non-Magnetic Road (Continuous Tangent-Plane Ground-Hug + Ballistic Ramp Arc)
    // ========================================================================
    bool exiting_mag = (a->on_magnetic != 0);
    a->on_magnetic = 0;

    Vec3f shifted{center.x + side.x * lane, center.y + side.y * lane, center.z + side.z * lane};
    if (!valid_pos(&shifted)) return;

    Vec3f target_up{0.0f, 0.0f, 1.0f};
    bool grounded_now = false;
    float spline_z = shifted.z;

    float h_len = sqrtf(tangent.x * tangent.x + tangent.y * tangent.y);
    float tx = (h_len > 1e-4f) ? (tangent.x / h_len) : 1.0f;
    float ty = (h_len > 1e-4f) ? (tangent.y / h_len) : 0.0f;
    float surf_slope = (a->smooth_valid && a->smooth_up.z > 0.45f)
        ? (-(a->smooth_up.x * tx + a->smooth_up.y * ty) / a->smooth_up.z)
        : 0.0f;
    if (!isfinite(surf_slope)) surf_slope = 0.0f;
    if (surf_slope >  0.55f) surf_slope =  0.55f;
    if (surf_slope < -0.55f) surf_slope = -0.55f;

    if (g_frame_ecfg.rail_ground_snap) {
        Vec3f query_pos = shifted;
        if (a->smooth_valid && !a->rail_airborne && fabsf(a->smooth_z - spline_z) < 7.0f) {
            if (fabsf(surf_slope) < 0.08f && spline_z > a->smooth_z + 1.0f) {
                query_pos.z = a->smooth_z;
            } else {
                query_pos.z = fmaxf(spline_z, a->smooth_z);
            }
        }
        GroundSample* gs = ground_sample_for(seg, t, lane, query_pos);

        if (!a->smooth_valid) {
            if (gs && gs->done && gs->has_ground) {
                float rz = ground_plane_z(*gs, shifted.x, shifted.y) + g_car_z_bias;
                if (rz > spline_z + 2.0f) rz = spline_z;
                a->smooth_z = rz;
                a->smooth_up = gs->normal;
                grounded_now = true;
            } else if (a->rail_pos_valid && fabsf(a->last_rail_pos.z - spline_z) < 5.0f) {
                a->smooth_z = a->last_rail_pos.z;
                a->smooth_up = {0.0f, 0.0f, 1.0f};
            } else {
                a->smooth_z = spline_z;
                a->smooth_up = {0.0f, 0.0f, 1.0f};
            }
            a->smooth_vz = 0.0f;
            a->rail_airborne = 0;
        } else if (gs && gs->done && gs->has_ground) {
            float road_z = ground_plane_z(*gs, shifted.x, shifted.y) + g_car_z_bias;
            if (road_z > spline_z + 2.2f) road_z = spline_z;

            float expected_drop = fmaxf(0.0f, -tangent.z * speed * s_dt) + fmaxf(0.0f, -surf_slope * speed * s_dt);
            float drop_thresh = 2.2f + expected_drop;

            if (!a->rail_airborne) {
                float gap = a->smooth_z - road_z;
                if (!exiting_mag && gap > drop_thresh && (surf_slope > 0.16f || gap > 3.5f)) {
                    a->rail_airborne = 1;
                    a->smooth_vz = (surf_slope > 0.16f) ? fminf(speed * surf_slope * 0.65f, 10.0f) : 0.0f;
                    a->smooth_vz -= 22.0f * s_dt;
                    a->smooth_z  += a->smooth_vz * s_dt;
                    if (a->smooth_z <= road_z) {
                        a->smooth_z = road_z;
                        a->smooth_vz = 0.0f;
                        a->rail_airborne = 0;
                        grounded_now = true;
                        target_up = gs->normal;
                    }
                } else {
                    float geom_vz = speed * surf_slope;
                    a->smooth_z += geom_vz * s_dt;
                    float z_a = 1.0f - expf(-24.0f * s_dt);
                    a->smooth_z += (road_z - a->smooth_z) * z_a;
                    float vz_a = 1.0f - expf(-10.0f * s_dt);
                    a->smooth_vz += (geom_vz - a->smooth_vz) * vz_a;
                    grounded_now = true;
                    target_up = gs->normal;
                }
            } else {
                a->smooth_vz -= 22.0f * s_dt;
                a->smooth_z  += a->smooth_vz * s_dt;
                if (a->smooth_z > spline_z + 1.5f) {
                    a->smooth_z = spline_z + 1.5f;
                    if (a->smooth_vz > 0.0f) a->smooth_vz = 0.0f;
                }
                if (a->smooth_z <= road_z) {
                    a->smooth_z = road_z;
                    a->smooth_vz = 0.0f;
                    a->rail_airborne = 0;
                    grounded_now = true;
                    target_up = gs->normal;
                }
            }
            a->ground_dz = a->smooth_z - spline_z;
            a->ground_inited = true;
        } else if (gs && gs->done && !gs->has_ground) {
            float est_z = spline_z + (a->ground_inited ? clamp_offset(a->ground_dz, 1.0f) : 0.0f);
            if (!a->rail_airborne) {
                if (!exiting_mag && a->smooth_z > spline_z + 0.3f && surf_slope > 0.16f) {
                    a->rail_airborne = 1;
                    a->smooth_vz = fminf(speed * surf_slope * 0.65f, 10.0f);
                } else {
                    a->smooth_z += (est_z - a->smooth_z) * (1.0f - expf(-16.0f * s_dt));
                    a->smooth_vz = 0.0f;
                }
            }
            if (a->rail_airborne) {
                a->smooth_vz -= 22.0f * s_dt;
                a->smooth_z  += a->smooth_vz * s_dt;
                if (a->smooth_z > spline_z + 1.5f) {
                    a->smooth_z = spline_z + 1.5f;
                    if (a->smooth_vz > 0.0f) a->smooth_vz = 0.0f;
                }
                float safety_floor = spline_z - 1.2f;
                if (a->smooth_z < safety_floor) {
                    a->smooth_z = safety_floor;
                    if (a->smooth_vz < 0.0f) a->smooth_vz = 0.0f;
                }
            }
        } else {
            if (a->rail_airborne) {
                a->smooth_vz -= 22.0f * s_dt;
                a->smooth_z  += a->smooth_vz * s_dt;
                if (a->smooth_z > spline_z + 1.5f) {
                    a->smooth_z = spline_z + 1.5f;
                    if (a->smooth_vz > 0.0f) a->smooth_vz = 0.0f;
                }
            } else {
                float est_z = spline_z + (a->ground_inited ? clamp_offset(a->ground_dz, 1.5f) : 0.0f);
                a->smooth_z += (est_z - a->smooth_z) * (1.0f - expf(-16.0f * s_dt));
            }
        }
        shifted.z = a->smooth_z;
        if (!a->want_rail && grounded_now) {
            shifted.z -= 0.85f;
        }
    } else {
        a->smooth_z = spline_z;
        a->smooth_vz = 0.0f;
        a->rail_airborne = 0;
    }

    // Keep 3D offset synced so entering a magnetic surface next frame has zero discontinuity
    a->smooth_off = vec3_sub(shifted, center);

    // ---- Stage 3: Smooth Tangent + Road-Normal Orientation + Quaternion Nlerp ----
    float up_rate = grounded_now ? 14.0f : (exiting_mag ? 5.0f : 6.0f);
    float up_a = 1.0f - expf(-up_rate * s_dt);
    if (!a->smooth_valid) {
        a->smooth_up = target_up;
    } else {
        a->smooth_up = blend_unit_vec3(a->smooth_up, target_up, up_a, tangent);
    }

    Vec3f fwd{
        tangent.x + side.x * steer_ratio,
        tangent.y + side.y * steer_ratio,
        (grounded_now && a->smooth_up.z > 0.96f) ? 0.0f : tangent.z
    };
    if (grounded_now) {
        float d = vec3_dot(fwd, a->smooth_up);
        fwd = {fwd.x - a->smooth_up.x * d, fwd.y - a->smooth_up.y * d, fwd.z - a->smooth_up.z * d};
    } else if (a->rail_airborne) {
        float hz = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y);
        fwd.z = hz * clamp_offset(a->smooth_vz / speed, 0.55f);
    }
    fwd = vec3_norm(fwd, tangent);

    Quat4f target_q = *rot;
    a8eng_make_rot_from_dir_up(g_base + OFF_MAKE_ROT_DIR_UP, &target_q, &fwd, &a->smooth_up);
    if (isfinite(target_q.x) && isfinite(target_q.y) && isfinite(target_q.z) && isfinite(target_q.w)) {
        if (!a->smooth_valid) {
            a->smooth_rot = target_q;
        } else {
            float rot_a = 1.0f - expf(-16.0f * s_dt);
            a->smooth_rot = quat_nlerp(a->smooth_rot, target_q, rot_a);
        }
        *rot = a->smooth_rot;
    }
    a->smooth_valid = 1;
    a->last_rail_pos = *pos = shifted;
    a->rail_pos_valid = true;
}

extern "C" float a8eng_compute_phys_lateral(void* ctrl, const void* seg, float native_off) {
    auto* a = lane_slot(ctrl);
    if (!a || !seg) return native_off;
    float t = *(float*)((char*)ctrl + 0x178);
    auto limit = lane_bounds(seg, t, false);
    float wide = compute_wide_lane_meters(*a, limit, (g_race_elapsed_ms - a->lane_ms) * 0.001f, true);
    if (fabsf(a->sep_bias) > 0.25f) return wide;
    if (isfinite(native_off) && fabsf(native_off) > 0.25f && fabsf(native_off - wide) >= 2.5f)
        return bound_lane(wide + clamp_offset(.22f * (native_off - wide), 1.5f), limit);
    return wide;
}

static bool install_rail_decision_stub(uintptr_t base) {
    if (*(uint32_t*)(base + 0x469850) != 0x3940f728u ||
        *(uint32_t*)(base + 0x4696f0) != 0x1e202148u ||
        *(uint32_t*)(base + 0x46afe0) != 0xbd417e80u) return false;
    return a8hook::install_mid(base + OFF_AICTRL_RAIL_DECISION, a8_decide, a8_decide_end,
                               (uintptr_t)decide_rail, 0) &&
           a8hook::install_mid(base + 0x4696f0, a8_rail, a8_rail_end,
                               (uintptr_t)a8eng_apply_rail_pose, base + 0x4696f4) &&
           a8hook::install_mid(base + 0x46afe0, a8_phys, a8_phys_end,
                               (uintptr_t)a8eng_compute_phys_lateral, base + 0x46afe4);
}

// ============================================================================
// Hook 8: CarVisualImpl::Render (0x00441E8C), UpdateModelLod (0x00442C24)
// ============================================================================
using FnCarVisRender = void(*)(void* vis, void* plane);
static FnCarVisRender orig_CarVisRender = nullptr;
static FnCarVisRender orig_BikeVisRender;
using FnCarVisXform = void(*)(void*, bool);
static FnCarVisXform orig_CarVisXform;

static inline bool valid_quat(const Quat4f& q) {
    return isfinite(q.x) && isfinite(q.y) && isfinite(q.z) && isfinite(q.w);
}

static inline float bike_rider_hide_dist_m(const EngineConfig& ec) {
    float d = (float)ec.lod2_dist_m;
    return (d > 80.0f) ? d : 80.0f;
}

static inline void sync_bike_rider_hierarchy(void* vis) {
    if (!vis || *(uintptr_t*)vis != g_base + OFF_BIKE_VT) return;
    void* rider_mdl = *(void**)((char*)vis + 0x380);
    if (!rider_mdl) return;
    // Always update the bike's full node hierarchy first so non-mesh attachment bones
    // (bone_rider_attachment) are never left frozen by LOD-5 RigidWalk!
    void* bike_mdl = *(void**)((char*)vis + 0x40);
    if (bike_mdl) {
        void* bike_root = *(void**)((char*)bike_mdl + 0x70);
        if (bike_root && *(void**)((char*)bike_root + 0xd0)) {
            ((void(*)(void*, void*))(g_base + OFF_MODEL_UPDATE_NODE_HIER))(bike_mdl, bike_root);
            *(uint32_t*)((char*)bike_mdl + 0xa4) = *(uint32_t*)((char*)bike_mdl + 0xa0);
        }
    }
    void* rider_root = *(void**)((char*)rider_mdl + 0x70);
    if (!rider_root || !*(void**)((char*)rider_root + 0xd0)) return;
    ((void(*)(void*, void*))(g_base + OFF_MODEL_UPDATE_NODE_HIER))(rider_mdl, rider_root);
}

// Fast path only for verified rigid slots. All other layouts use the full
// native hierarchy. A rigid MeshInstance is exactly 0x60 bytes. Never
// interpret its one-past-end address as a bone palette.
struct RigidWalk {
    void* nodes[12];
    unsigned count;
    bool collect(void* model, void* root) {
        a8audit::Slots slots{};
        if (!a8audit::slots_for(model, slots) || slots.count > 64) return false;
        count = 0;
        bool any = false;
        for (unsigned s=0; s<slots.count; ++s) {
            auto* slot = slots.begin + s*0x78;
            auto* mi = slots.active(slot);
            if (!mi) continue;
            auto* md = *(char**)(mi+0x10);
            if (!md || md[8]) return false;
            any = true;
            void* cur = *(void**)(slot+0x68);
            void* chain[8];
            unsigned n = 0;
            while (cur && cur != root && n < 8) {
                chain[n++] = cur;
                cur = *(void**)((char*)cur+0xd8);
            }
            if (cur != root) return false;
            while (n) {
                void* child = chain[--n];
                unsigned i = 0;
                while (i < count && nodes[i] != child) ++i;
                if (i != count) continue;
                if (count == 12) return false;
                nodes[count++] = child;
            }
        }
        return any;
    }
    void update(void* root) const {
        auto fn = (void(*)(void*))(g_base+OFF_NODE_UPDATE_WORLD_MAT);
        fn(root);
        for (unsigned i=0; i<count; ++i) fn(nodes[i]);
    }
};

static void rail_pose(const AiSlot& a,Vec3f& pos,Quat4f& rot) {
    float alpha = 1.0f;
    if (a.tween_dur_ms > 0u) {
        int32_t elapsed = (int32_t)(g_race_elapsed_ms - a.tween_step_ms);
        if (elapsed <= 0) alpha = 0.0f;
        else if ((uint32_t)elapsed >= a.tween_dur_ms) alpha = 1.0f;
        else alpha = (float)elapsed / (float)a.tween_dur_ms;
    }

    pos = Vec3f{
        a.tween_prev_pos.x + (a.tween_curr_pos.x - a.tween_prev_pos.x) * alpha,
        a.tween_prev_pos.y + (a.tween_curr_pos.y - a.tween_prev_pos.y) * alpha,
        a.tween_prev_pos.z + (a.tween_curr_pos.z - a.tween_prev_pos.z) * alpha
    };
    Quat4f q1 = a.tween_prev_rot;
    Quat4f q2 = a.tween_curr_rot;
    float dot = q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
    if (dot < 0.0f) { q2.x = -q2.x; q2.y = -q2.y; q2.z = -q2.z; q2.w = -q2.w; }
    rot = Quat4f{
        q1.x + (q2.x - q1.x) * alpha,
        q1.y + (q2.y - q1.y) * alpha,
        q1.z + (q2.z - q1.z) * alpha,
        q1.w + (q2.w - q1.w) * alpha
    };
    float len = sqrtf(rot.x * rot.x + rot.y * rot.y + rot.z * rot.z + rot.w * rot.w);
    if (len > 1e-5f && isfinite(len)) {
        float inv = 1.0f / len;
        rot.x *= inv; rot.y *= inv; rot.z *= inv; rot.w *= inv;
    } else {
        rot = a.tween_curr_rot;
    }
}
static void apply_rail_tween(void* vis, AiSlot& a) {
    if (!vis || !g_frame_ecfg.vis_rail_tween || a.tween_valid < 2) return;
    void* model = *(void**)((char*)vis + 0x40);
    if (!model) return;
    void* root = *(void**)((char*)model + 0x70);
    if (!root) return;

    Vec3f pos; Quat4f rot;
    rail_pose(a,pos,rot);
    const float bike_rider_m = bike_rider_hide_dist_m(g_frame_ecfg) + 5.0f;
    const bool keep_bike_bones = (*(uintptr_t*)vis == g_base + OFF_BIKE_VT) &&
                                 (a.dist2 < bike_rider_m * bike_rider_m) &&
                                 (*(void**)((char*)vis + 0x380) != nullptr);
    RigidWalk walk;
    if (keep_bike_bones || a.target_lod != 5 || !*((uint8_t*)model+0xc4) || !walk.collect(model, root)) {
        ((void(*)(void*, const Vec3f*, const Quat4f*, const Vec3f*))(g_base + OFF_NODE_SET_TRS))(
            root, &pos, &rot, &a.tween_scale);
        a.tween_applied_tick = g_sim_tick;
        return; // let native bounds/version tracking handle the fallback
    }
    ((void(*)(void*, const Vec3f*, const Quat4f*, const Vec3f*))(g_base + OFF_NODE_SET_TRS_LOCAL))(
        root, &pos, &rot, &a.tween_scale);
    walk.update(root);
    uint32_t dirty_ver = *(uint32_t*)((char*)model + 0xa0);
    *(uint32_t*)((char*)model + 0xa4) = dirty_ver;
    {
        float r = *(float*)((char*)model + 0x14);
        if (!(r >= 2.8f && r <= 6.5f)) r = 3.5f;
        float* mf = (float*)model;
        mf[0x08 / 4] = pos.x;
        mf[0x0c / 4] = pos.y;
        mf[0x10 / 4] = pos.z;
        mf[0x14 / 4] = r;
        mf[0x24 / 4] = pos.x - r;
        mf[0x28 / 4] = pos.y - r;
        mf[0x2c / 4] = pos.z - r;
        mf[0x30 / 4] = pos.x + r;
        mf[0x34 / 4] = pos.y + r;
        mf[0x38 / 4] = pos.z + r;
        *(uint32_t*)((char*)model + 0xa8) = dirty_ver;
    }
    a.tween_applied_tick = g_sim_tick;
}

static void sync_lod5_after_xform(void* vis, const AiSlot& a) {
    if (!vis || a.target_lod < 5) return;
    const float bike_rider_m = bike_rider_hide_dist_m(g_frame_ecfg) + 5.0f;
    if (*(uintptr_t*)vis == g_base + OFF_BIKE_VT && a.dist2 < bike_rider_m * bike_rider_m &&
        *(void**)((char*)vis + 0x380) != nullptr) return;
    void* model = *(void**)((char*)vis + 0x40);
    if (!model || *((uint8_t*)model + 0xc4) == 0) return;
    uint32_t dirty_ver = *(uint32_t*)((char*)model + 0xa0);
    if (*(uint32_t*)((char*)model + 0xa4) == dirty_ver && *(uint32_t*)((char*)model + 0xa8) == dirty_ver) return;
    void* root = *(void**)((char*)model + 0x70);
    if (!root) return;
    Vec3f pos;
    memcpy(&pos, (const char*)root + 0x68, sizeof(pos));
    if (!valid_pos(&pos)) return;
    RigidWalk walk;
    if (!walk.collect(model,root)) return;
    walk.update(root);
    float r = *(float*)((char*)model + 0x14);
    if (!(r >= 2.8f && r <= 6.5f)) r = 3.5f;
    float* mf = (float*)model;
    mf[0x08 / 4] = pos.x;
    mf[0x0c / 4] = pos.y;
    mf[0x10 / 4] = pos.z;
    mf[0x14 / 4] = r;
    mf[0x24 / 4] = pos.x - r;
    mf[0x28 / 4] = pos.y - r;
    mf[0x2c / 4] = pos.z - r;
    mf[0x30 / 4] = pos.x + r;
    mf[0x34 / 4] = pos.y + r;
    mf[0x38 / 4] = pos.z + r;
    *(uint32_t*)((char*)model + 0xa4) = dirty_ver;
    *(uint32_t*)((char*)model + 0xa8) = dirty_ver;
}

// Full-rate rail cars do not have a tween pair. Publish only a completed
// native transform for this exact tick and model. Do not advance the sim.
static void record_native_pose(void* vis,AiSlot& a,bool throttled) {
    a.native_pose_model=nullptr;
    if(throttled || !a.want_rail || a.non_rail || !a.racer || racer_is_physical(a.racer)) return;
    a.tween_valid=0;
    a.native_pose_tick=g_sim_tick;
    a.native_pose_model=*(void**)((char*)vis+0x40);
}

static void capture_rail_tween_keyframe(void* vis, AiSlot& a) {
    if (!vis || !g_frame_ecfg.vis_rail_tween) {
        a.tween_valid = 0;
        return;
    }
    void* model = *(void**)((char*)vis + 0x40);
    if (!model) return;
    void* root = *(void**)((char*)model + 0x70);
    if (!root) return;

    Vec3f  new_pos;
    Quat4f new_rot;
    Vec3f  new_scale;
    memcpy(&new_pos,   (const char*)root + 0x68, sizeof(new_pos));
    memcpy(&new_rot,   (const char*)root + 0x0c, sizeof(new_rot));
    memcpy(&new_scale, (const char*)root + 0x1c, sizeof(new_scale));
    if (!valid_pos(&new_pos) || !valid_quat(new_rot) || !valid_pos(&new_scale)) {
        a.tween_valid = 0;
        return;
    }

    if (a.tween_valid >= 1 && distance2(a.tween_curr_pos, new_pos) < 80.0f * 80.0f) {
        a.tween_prev_pos = a.tween_curr_pos;
        a.tween_prev_rot = a.tween_curr_rot;
        a.tween_curr_pos = new_pos;
        a.tween_curr_rot = new_rot;
        a.tween_scale    = new_scale;
        a.tween_valid    = 2;
        apply_rail_tween(vis, a);
    } else {
        a.tween_prev_pos = a.tween_curr_pos = new_pos;
        a.tween_prev_rot = a.tween_curr_rot = new_rot;
        a.tween_scale    = new_scale;
        a.tween_valid    = 1;
        a.tween_applied_tick = g_sim_tick;
    }
}

static bool allow_render(void* vis, AiSlot& a) {
    if (!a.selected_for_render || (g_queue_active && !a.visible_this_pass)) return false;
    const uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
    const bool is_throttled_rail = (vdiv > 1u && !racer_is_physical(a.racer));
    if (a.refresh_transform && orig_CarVisXform) {
        uint64_t t0 = mono_us();
        bool capture = is_throttled_rail && g_frame_ecfg.vis_rail_tween && (a.rail_stepped || a.tween_valid == 0);
        a.refresh_transform = false;
        a.rail_stepped = 0;
        orig_CarVisXform(vis, false);
        if (capture) capture_rail_tween_keyframe(vis, a);
        sync_lod5_after_xform(vis, a);
        record_native_pose(vis,a,is_throttled_rail);
        g_prof_tween_us += mono_us() - t0;
    } else if (is_throttled_rail && g_frame_ecfg.vis_rail_tween &&
               a.tween_valid == 2 && a.tween_applied_tick != g_sim_tick) {
        uint64_t t0 = mono_us();
        apply_rail_tween(vis, a);
        g_prof_tween_us += mono_us() - t0;
    }
    if (g_queue_active && !a.rendered) {
        ++g_rendered;
        a.rendered = true;
    }
    return true;
}

static float eval_entity_fade(EntityFadeState* tab, uint32_t cap, void* ent,
                              bool cur_nocoll, float dx, float dy, float dz, float d2,
                              const EngineConfig& ec) {
    uint32_t h = fade_ptr_hash(ent) & (cap - 1u);
    EntityFadeState* slot = nullptr;
    for (uint32_t i = 0; i < 16u; ++i) {
        auto& e = tab[(h + i) & (cap - 1u)];
        if (e.entity == ent) { slot = &e; break; }
        if (!e.entity) { if(!slot) slot=&e; break; }
        // Recycle expired slots as TrafficManager releases and respawns
        // cars. Continue probing for a more recent match before reuse.
        if(!slot && uint32_t(g_fade_model_stamp-e.stamp)>4u) slot=&e;
    }
    if (!slot) {
        return cur_nocoll ? compute_nocoll_fade_target(dx, dy, dz, d2, ec) : 1.0f;
    }
    if (slot->entity == ent && slot->stamp == g_fade_model_stamp) {
        return slot->alpha;
    }
    bool is_new = (slot->entity != ent) || (uint32_t(g_fade_model_stamp-slot->stamp)>4u);
    float prev_alpha = is_new ? 1.0f : slot->alpha;
    uint8_t locked   = is_new ? 0u   : slot->nocoll_locked;
    if (!cur_nocoll && prev_alpha >= 0.995f) {
        if (slot->entity == ent) {
            slot->alpha = 1.0f;
            slot->nocoll_locked = 0;
            slot->stamp = g_fade_model_stamp;
        }
        return 1.0f;
    }
    float target = cur_nocoll ? compute_nocoll_fade_target(dx, dy, dz, d2, ec) : 1.0f;
    float alpha = step_nocoll_fade(prev_alpha, locked, cur_nocoll, target, g_fade_dt_sec, !is_new);
    if (alpha < 0.015f) alpha = 0.0f;
    slot->entity        = ent;
    slot->alpha         = alpha;
    slot->nocoll_locked = locked;
    slot->stamp         = g_fade_model_stamp;
    return alpha;
}

static float eval_small_racer_fade(void* racer) {
    if (a8fc::is_freecam_enabled()) return 1.0f;
    if (!racer || !g_in_gamelevel_render || !g_fade_ref_valid || !g_frame_ecfg.rail_fade_enabled) return 1.0f;
    if (racer == g_player_racer || racer == g_fade_ref_racer) return 1.0f;
    const Vec3f* pos = entity_get_pos(racer);
    if (!valid_pos(pos)) return 1.0f;
    float dx = pos->x - g_fade_ref_pos.x;
    float dy = pos->y - g_fade_ref_pos.y;
    float dz = pos->z - g_fade_ref_pos.z;
    float d2 = dx * dx + dy * dy + dz * dz;
    float fade_m = g_fade_lead_m + g_fade_cam_back_m + (float)g_frame_ecfg.rail_fade_dist_m * g_fade_speed_scale;
    bool nocoll = !racer_is_physical(racer) || ((d2 <= fade_m * fade_m) && racer_is_invulnerable(racer));
    return eval_entity_fade(g_small_fade_tab, SMALL_FADE_CAP, racer, nocoll, dx, dy, dz, d2, g_frame_ecfg);
}

static void hook_BikeVisRender(void* vis, void* plane) {
    if (a8audit::tracing && vis && (a8audit::active || a8car::racerEnabled)) a8audit::mark_vehicle(vis, true);
    if (vis && a8fc::g_fc_in_render) {
        a8fc::mark_vehicle_model(*(void**)((char*)vis + 0x40));
        a8fc::mark_vehicle_model(*(void**)((char*)vis + 0x380));
    }
    if (is_large_race() && vis) {
        int i = managed_idx(*(void**)((char*)vis + 0x1c8));
        if (i >= 0) {
            auto& a = g_ai[i];
            if (a.vis_cached != vis) invalidate_visual(a);
            a.vis_cached = vis;
            if (!allow_render(vis, a)) return;
            // Temporarily null rider reflection model (+0x388, avoids per-frame heap alloc + full bone copy!)
            // and distant skinned rider model (+0x380: >=80m for rail bikes, >=105m for physical bikes).
            void* sv_rider_refl = nullptr;
            void* sv_rider_mdl  = nullptr;
            bool hide_refl  = !a.allow_refl;
            const float rider_m = bike_rider_hide_dist_m(g_frame_ecfg);
            const bool is_phys = racer_is_physical(a.racer);
            const float phys_rider_m = fmaxf(105.0f, rider_m + 20.0f);
            bool hide_rider = is_phys ? (a.dist2 >= phys_rider_m * phys_rider_m)
                                      : (a.dist2 >= rider_m * rider_m);
            if (hide_refl) {
                sv_rider_refl = *(void**)((char*)vis + 0x388);
                *(void**)((char*)vis + 0x388) = nullptr;
            }
            if (hide_rider) {
                sv_rider_mdl = *(void**)((char*)vis + 0x380);
                *(void**)((char*)vis + 0x380) = nullptr;
            }
            if (!hide_rider) {
                sync_bike_rider_hierarchy(vis);
            }
            if (a.fade_alpha < 0.995f) {
                model_fade_set(*(void**)((char*)vis + 0x40), a.fade_alpha);
                if (!hide_rider) model_fade_set(*(void**)((char*)vis + 0x380), a.fade_alpha);
            }
            orig_BikeVisRender(vis, plane);
            if (hide_rider) *(void**)((char*)vis + 0x380) = sv_rider_mdl;
            if (hide_refl)  *(void**)((char*)vis + 0x388) = sv_rider_refl;
            return;
        }
    } else if (vis && !g_in_restart && g_frame_ecfg.rail_fade_enabled) {
        float alpha = eval_small_racer_fade(*(void**)((char*)vis + 0x1c8));
        if (alpha < 0.015f) return;
        if (alpha < 0.995f) {
            void* sv_rider_refl = *(void**)((char*)vis + 0x388);
            *(void**)((char*)vis + 0x388) = nullptr;
            model_fade_set(*(void**)((char*)vis + 0x40), alpha);
            model_fade_set(*(void**)((char*)vis + 0x380), alpha);
            orig_BikeVisRender(vis, plane);
            *(void**)((char*)vis + 0x388) = sv_rider_refl;
            return;
        }
    }
    orig_BikeVisRender(vis, plane);
}

static void hook_CarVisRender(void* vis, void* plane) {
    if (a8audit::tracing && vis && (a8audit::active || a8car::racerEnabled)) a8audit::mark_vehicle(vis, false);
    if (vis && a8fc::g_fc_in_render) {
        a8fc::mark_vehicle_model(*(void**)((char*)vis + 0x40));
    }
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (a.vis_cached != vis) invalidate_visual(a);
            a.vis_cached = vis;
            if (!allow_render(vis, a)) return;

            // Temporarily cull shadow (+0x60), reflection (+0x48), & secondary glass/overlay (+0x50) on mid/far cars
            // and gate NitroEffects / ExhaustFire / CarLightsDelegate additive billboard overdraw!
            void* sv_shadow  = nullptr;
            void* sv_refl    = nullptr;
            void* sv_overlay = nullptr;
            if (!a.allow_shadow) {
                sv_shadow  = *(void**)((char*)vis + 0x60);
                sv_overlay = *(void**)((char*)vis + 0x50);
                *(void**)((char*)vis + 0x60) = nullptr;
                *(void**)((char*)vis + 0x50) = nullptr;
            }
            if (!a.allow_refl) {
                sv_refl = *(void**)((char*)vis + 0x48);
                *(void**)((char*)vis + 0x48) = nullptr;
            }
            bool prev_fx     = g_cur_allow_fx;
            bool prev_lights = g_cur_allow_lights;
            g_cur_allow_fx     = (a.allow_fx != 0);
            g_cur_allow_lights = (a.allow_lights != 0);
            if (a.fade_alpha < 0.995f) {
                model_fade_set(*(void**)((char*)vis + 0x40), a.fade_alpha);
            }

            uint64_t t0 = mono_us();
            orig_CarVisRender(vis, plane);
            g_prof_rend_us += (mono_us() - t0);

            g_cur_allow_fx     = prev_fx;
            g_cur_allow_lights = prev_lights;
            if (!a.allow_shadow) {
                *(void**)((char*)vis + 0x60) = sv_shadow;
                *(void**)((char*)vis + 0x50) = sv_overlay;
            }
            if (!a.allow_refl) *(void**)((char*)vis + 0x48) = sv_refl;
            return;
        }
    } else if (vis && !g_in_restart && g_frame_ecfg.rail_fade_enabled) {
        float alpha = eval_small_racer_fade(*(void**)((char*)vis + 0x1c8));
        if (alpha < 0.015f) return;
        if (alpha < 0.995f) {
            void* sv_shadow  = *(void**)((char*)vis + 0x60);
            void* sv_overlay = *(void**)((char*)vis + 0x50);
            void* sv_refl    = *(void**)((char*)vis + 0x48);
            *(void**)((char*)vis + 0x60) = nullptr;
            *(void**)((char*)vis + 0x50) = nullptr;
            *(void**)((char*)vis + 0x48) = nullptr;
            bool prev_fx     = g_cur_allow_fx;
            bool prev_lights = g_cur_allow_lights;
            g_cur_allow_fx     = false;
            g_cur_allow_lights = false;
            model_fade_set(*(void**)((char*)vis + 0x40), alpha);
            orig_CarVisRender(vis, plane);
            g_cur_allow_fx     = prev_fx;
            g_cur_allow_lights = prev_lights;
            *(void**)((char*)vis + 0x60) = sv_shadow;
            *(void**)((char*)vis + 0x50) = sv_overlay;
            *(void**)((char*)vis + 0x48) = sv_refl;
            return;
        }
    }
    orig_CarVisRender(vis, plane);
}

using FnCarVisUpdateLight = void(*)(void* vis, uint32_t tick);
static FnCarVisUpdateLight orig_CarVisUpdateLight = nullptr;

static void hook_CarVisUpdateLight(void* vis, uint32_t tick) {
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (!a.allow_shadow && a.light_inited && ((g_sim_tick + a.ordinal) & 7u) != 0u) {
                return;
            }
            a.light_inited = 1;
            ++a.paint_epoch;
        }
    }
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    orig_CarVisUpdateLight(vis, tick);
    if (t0) g_prof_light_us += mono_us() - t0;
}

#include "a8pp_car_renderer.h"

using FnCarVisUpdateLod = void(*)(void* vis, void* model);
static FnCarVisUpdateLod orig_CarVisUpdateLod = nullptr;

// 1bbd3ac..1bbd43c: base vector stride 0x20, instance stride 0x78.
// Retry empty arrays while an asynchronous model is still being populated.
static uint32_t lowest_mesh(char* model, char* base, uint32_t max_lod) {
    unsigned slot = ptr_hash(base);
    for (int n = 0; n < HASH_CAP; ++n, slot = (slot+1) & (HASH_CAP-1)) {
        auto& e = g_lods[slot];
        if (e.base && e.base != base) continue;
        if (e.base == base && e.max == max_lod) return e.lowest;
        char* mesh = *(char**)(model + 0x90);
        uintptr_t begin = *(uintptr_t*)(base + 0x128), end = *(uintptr_t*)(base + 0x130);
        if (!mesh || !begin || end <= begin || (end-begin)%32 || (end-begin)/32 > 4096) return 0;
        for (uint32_t lod = max_lod; lod; --lod) {
            for (size_t j = 0; j < (end-begin)/32; ++j) {
                if (*(void**)(mesh + j*0x78 + 0x38 + lod*8)) {
                    e = {base, max_lod, lod};
                    return lod;
                }
            }
        }
        return 0;
    }
    return 0;
}

static void hook_CarVisUpdateLod(void* vis, void* model) {
    const uint64_t oldLod = model ? a8audit::at<uint64_t>(model,0x88) : 0;
    orig_CarVisUpdateLod(vis, model);
    if (is_large_race() && vis && model) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            void* model_base = *(void**)((char*)model + 0x40);
            if (!model_base) return;
            uint32_t max_lod = *(uint32_t*)((char*)model_base + 0x140);
            if (max_lod < 1 || max_lod > 5) return;
            float lod2_d = (float)g_frame_ecfg.lod2_dist_m;
            bool far = a.dist2 >= lod2_d * lod2_d || a.target_lod >= 5;
            uint32_t lod = far ? lowest_mesh((char*)model, (char*)model_base, max_lod) : a.target_lod;
            if (!lod) return;
            if (lod > max_lod) lod = max_lod;
            if (far) *(uint32_t*)((char*)model + 0x8c) = 0;
            *(uint8_t*)((char*)model + 0xc5)  = 0;
            *(uint32_t*)((char*)model + 0x88) = lod;
            if (oldLod != a8audit::at<uint64_t>(model,0x88)) invalidate_visual(g_ai[idx]);
            if (!g_submesh_audit_done && far && g_rendered >= 300) {
                g_submesh_audit_done = true;
                char* sub = *(char**)((char*)model + 0x90);
                uintptr_t sb = *(uintptr_t*)((char*)model_base + 0x128);
                uintptr_t se = *(uintptr_t*)((char*)model_base + 0x130);
                if (sub && sb && se > sb && (se - sb) % 32 == 0) {
                    size_t n = (se - sb) / 32;
                    size_t vis74 = 0, active_lod = 0, opaque = 0, alpha = 0;
                    for (size_t j = 0; j < n && j < 256; ++j) {
                        char* e = sub + j * 0x78;
                        if (e[0x74] && e[0x75]) {
                            ++vis74;
                            char* mesh = *(char**)(e + 0x38 + lod * 8);
                            if (mesh && mesh[0x58]) {
                                ++active_lod;
                                char* mi = *(char**)(mesh + 0x10);
                                if (mi && mi[0x8]) ++alpha;
                                else ++opaque;
                            }
                        }
                    }
                    ENG_DIAG("SubmeshAudit farCar lod=%u/%u totalSub=%zu vis=%zu activeMesh=%zu(opaque=%zu alpha=%zu) rendered=%d",
                             lod, max_lod, n, vis74, active_lod, opaque, alpha, g_rendered);
                }
            }
        }
    }
}

static void hook_CarVisXform(void* vis, bool flag) {
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (!a.selected_for_render && *(uintptr_t*)vis != g_base + OFF_BIKE_VT) return;
            if (a.selected_for_render) {
                const uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
                const bool is_throttled_rail = (vdiv > 1u && !racer_is_physical(a.racer));
                if (a.refresh_transform) {
                    bool capture = is_throttled_rail && g_frame_ecfg.vis_rail_tween &&
                                   (a.rail_stepped || a.tween_valid == 0);
                    flag = false;
                    a.refresh_transform = false;
                    a.rail_stepped = 0;
                    orig_CarVisXform(vis, flag);
                    if (capture) capture_rail_tween_keyframe(vis, a);
                    sync_lod5_after_xform(vis, a);
                    record_native_pose(vis,a,is_throttled_rail);
                    return;
                } else if (is_throttled_rail && !a.rail_stepped) {
                    return;
                } else if (!is_throttled_rail) {
                    a.tween_valid = 0;
                    orig_CarVisXform(vis, flag);
                    sync_lod5_after_xform(vis, a);
                    record_native_pose(vis,a,false);
                    return;
                }
            }
        }
    }
    orig_CarVisXform(vis, flag);
}

struct WheelUpdateCtx { void* ctrl; bool freeze, updated; };
static thread_local WheelUpdateCtx g_wheel_ctx;
static void (*orig_VisualUpdate)(void*);
static void hook_VisualUpdate(void* vis);
static void (*orig_BikeVisUpdate)(void*);
static void (*orig_BikeVisUpdatePost)(void*);
static void (*orig_WheelUpdate)(void*, void*);

// BikeVisualImpl::Update (0x0051C3AC, vt +0x50): calls CarVisualImpl::Update (0x4401E8)
// then unconditionally runs rider skeletal animation (0x1BBE744), state machine (0x518618),
// and pose/lean solver (0x516E70). When the rider is hidden (distant/instanced/proxied bikes),
// run CarVisualImpl::Update directly and skip all 3 rider animation/IK calls!
static void hook_BikeVisUpdate(void* vis) {
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
            if (!a.selected_for_render && a.wheels_inited) return;
            const bool is_phys = racer_is_physical(a.racer);
            const float rider_m = bike_rider_hide_dist_m(g_frame_ecfg);
            if (a.selected_for_render && a.wheels_inited && !is_phys) {
                uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
                if (a.dist2 >= 60.0f * 60.0f && vdiv < 4u) vdiv = 4u;
                if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0) return;
            }
            const float phys_rider_m = fmaxf(105.0f, rider_m + 20.0f);
            const bool rider_hidden = a.wheels_inited && (
                a.instanced_last || a.proxy_last ||
                (is_phys ? (a.dist2 >= phys_rider_m * phys_rider_m)
                         : (a.dist2 >= rider_m * rider_m)));
            if (rider_hidden && orig_VisualUpdate) {
                hook_VisualUpdate(vis);
                return;
            }
            orig_BikeVisUpdate(vis);
            a.wheels_inited = true; // Ensure rider & bike initialize seated pose once, then can sleep when hidden
            return;
        }
    }
    orig_BikeVisUpdate(vis);
}

// BikeVisualImpl::UpdatePost (0x0051C484, vt +0x58): runs bike-specific post-update on all 116 bikes
static void hook_BikeVisUpdatePost(void* vis) {
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) {
                *(uint8_t*)((char*)vis + 0x232) = 1;
                return;
            }
            const bool phys = racer_is_physical(a.racer);
            if (!a.selected_for_render && !phys) {
                *(uint8_t*)((char*)vis + 0x232) = 1;
                return;
            }
            if (a.selected_for_render && !a.allow_fx && !a.allow_lights && !phys) {
                uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
                if (a.dist2 >= 60.0f * 60.0f && vdiv < 4u) vdiv = 4u;
                if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0) {
                    *(uint8_t*)((char*)vis + 0x232) = 1;
                    return;
                }
            }
        }
    }
    orig_BikeVisUpdatePost(vis);
}
static void (*orig_CarVisBoostFx)(void*, uint32_t, void*);

static void hook_CarVisBoostFx(void* self, uint32_t dt, void* racer) {
    if (is_large_race() && racer) {
        int idx = managed_idx(racer);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished || !a.selected_for_render ||
                (!a.allow_fx && !racer_is_physical(a.racer))) {
                return;
            }
        }
    }
    orig_CarVisBoostFx(self, dt, racer);
}

static void hook_VisualUpdate(void* vis) {
    int idx = is_large_race() && vis ? managed_idx(*(void**)((char*)vis + 0x1c8)) : -1;
    if (idx >= 0) {
        const auto& a = g_ai[idx];
        // Skip visual/particle/light updates on Parked, Finished, and Hidden (~1,950) AI cars!
        // Prevents 1,950+ infected hidden cars from flooding ParticleManager every sim tick.
        if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
        if (!a.selected_for_render && a.wheels_inited) return;
        if (a.selected_for_render && a.wheels_inited && !a.allow_fx && !a.allow_lights &&
            !racer_is_physical(a.racer)) {
            uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
            if (a.dist2 >= 45.0f * 45.0f && vdiv < 4u) vdiv = 4u;
            if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0) return;
        }
    }
    uint64_t t0 = is_large_race() ? mono_us() : 0;
    WheelUpdateCtx saved = g_wheel_ctx;
    g_wheel_ctx = {};
    char* model = nullptr;
    void* sv_anim110 = nullptr;
    void* sv_anim170 = nullptr;
    bool skip_anim = false;
    if (idx >= 0) {
        auto& a = g_ai[idx];
        g_wheel_ctx.ctrl = *(void**)((char*)vis + 0x98);
        float wd = (float)g_frame_ecfg.wheel_anim_dist_m;
        g_wheel_ctx.freeze = a.wheels_inited && (!a.selected_for_render || a.dist2 >= wd * wd);
        // Crash #1 guard (0x01bbc928 null bone->nodeData): skip Model::UpdateAnimation on
        // managed AI cars in large races (wheels rotate independently via WheelUpdate).
        model = *(char**)((char*)vis + 0x40);
        if (model) {
            void* a110 = *(void**)(model + 0x110);
            void* a170 = *(void**)(model + 0x170);
            if (a110 || a170) {
                sv_anim110 = a110;
                sv_anim170 = a170;
                *(void**)(model + 0x110) = nullptr;
                *(void**)(model + 0x170) = nullptr;
                skip_anim = true;
            }
        }
    }
    orig_VisualUpdate(vis);
    if (skip_anim && model) {
        *(void**)(model + 0x110) = sv_anim110;
        *(void**)(model + 0x170) = sv_anim170;
    }
    if (idx >= 0 && g_wheel_ctx.updated) g_ai[idx].wheels_inited = true;
    g_wheel_ctx = saved;
    if (t0) g_prof_visupd_us += (mono_us() - t0);
}

// ============================================================================
// Bug #3: CarVisualImpl::ShouldBlinkHide (0x00442860, Direct Short Replace)
// Caps AI visual invulnerability blinking at <= 1.5s per continuous invulnerable
// stretch (without modifying IsInvulnerable() physics); Player blinks for the
// full duration of invulnerability.
// ============================================================================
static uint32_t repl_ShouldBlinkHide(void* vis) {
    if (!vis || !*(uint8_t*)((char*)vis + 0xf0)) return 0;
    void* racer = *(void**)((char*)vis + 0x1c8);
    if (!racer) return 0;
    void** rvt = *(void***)racer;
    if (!rvt) return 0;
    bool invuln = ((bool(*)(void*))rvt[0x4e8 / 8])(racer);

    const EngineConfig& ec = g_frame_ecfg;
    bool is_player = (g_player_racer ? (racer == g_player_racer) : (racer == get_focused_racer()));
    if (!is_player) {
        if (ec.ai_blink_max_ms <= 0) return 0;
        uint32_t slot = ptr_hash(racer);
        BlinkEntry* entry = nullptr;
        for (int step = 0; step < 32; ++step) {
            auto& e = g_blink_tab[(slot + step) & (HASH_CAP - 1)];
            if (e.racer == racer || e.racer == nullptr) {
                entry = &e;
                break;
            }
        }
        if (!invuln) {
            if (entry && entry->racer == racer) entry->start_ms = 0;
            return 0;
        }
        uint64_t now = mono_ms();
        if (entry) {
            if (entry->racer != racer || entry->start_ms == 0 ||
                (now > entry->last_ms && now - entry->last_ms > 500ULL)) {
                entry->racer    = racer;
                entry->start_ms = now;
            }
            entry->last_ms = now;
            if (now - entry->start_ms >= (uint64_t)ec.ai_blink_max_ms) {
                return 0;
            }
        }
    } else if (!invuln) {
        return 0;
    }
    uint8_t* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    if (!gfx || gfx[0x251] != 0) return 0;
    uint32_t frame_cnt = *(uint32_t*)(gfx + 0x264);
    return ec.blink_fast_shimmer ? (frame_cnt & 1u) : (((frame_cnt & 7u) >= 2u) ? 1u : 0u);
}

// ============================================================================
// Bug #2: InGameHUD::Update (0x00A2E8A0)
// Guarantees the post-finish Next ("下一步", template_skip_end_race) button always
// appears ~3.1s after crossing the finish line instead of stalling in A8++'s
// tap-to-skip state machine (0x031140a8).
// ============================================================================
using FnInGameHUDUpdate = void(*)(void* hud, uint32_t dt);
static FnInGameHUDUpdate orig_InGameHUDUpdate = nullptr;

static void hook_InGameHUDUpdate(void* hud, uint32_t dt) {
    if (g_active_quickrace && hud) {
        int32_t& st = *(int32_t*)((char*)hud + 0x24);
        if ((g_player_finished || st >= 3) && st != g_hud_last_state) {
            ENG_DIAG("InGameHUD state %d->%d playerFin=%d focused=%p holder=%p skipBtn=%p",
                     g_hud_last_state, st, (int)g_player_finished, get_focused_racer(),
                     *(void**)((char*)hud + 0x90), *(void**)((char*)hud + 0xa0));
            g_hud_last_state = st;
        }
        int32_t delay_ms = ecfg_snapshot().hud_next_delay_ms;
        if (st == 3 && delay_ms > 0) {
            uint64_t now = mono_ms();
            if (!g_hud_state3_ms) g_hud_state3_ms = now;
            if (now >= g_hud_state3_ms + (uint64_t)delay_ms) {
                st = 4;
                *(uint32_t*)(g_base + OFF_A8PP_TAP_STATE) = 0;
                if (!g_hud_auto_shown) {
                    g_hud_auto_shown = true;
                    ENG_DIAG("InGameHUD auto-show Next button (3->4 after %llums)",
                             (unsigned long long)(now - g_hud_state3_ms));
                }
            }
        } else if (st < 3) {
            g_hud_state3_ms  = 0;
            g_hud_auto_shown = false;
        }
    }
    orig_InGameHUDUpdate(hud, dt);
    if (g_active_quickrace && hud && *(int32_t*)((char*)hud + 0x24) == 4) {
        void* holder = *(void**)((char*)hud + 0x90);
        if (holder && *(void***)holder) {
            ((void(*)(void*, uint8_t))(*(void***)holder)[0x30 / 8])(holder, 1);
        }
        void* skipBtn = *(void**)((char*)hud + 0xa0);
        if (skipBtn && *(void***)skipBtn) {
            ((void(*)(void*, uint8_t))(*(void***)skipBtn)[0x30 / 8])(skipBtn, 1);
        }
    }
}

static void hook_WheelUpdate(void* controller, void* wheel) {
    if (controller && controller == g_wheel_ctx.ctrl) {
        if (g_wheel_ctx.freeze) return;
        g_wheel_ctx.updated = true;
    }
    orig_WheelUpdate(controller, wheel);
}

using FnNitroFxRender = void(*)(void* self, uint32_t level, bool isPlayer);
static FnNitroFxRender orig_NitroFxRender = nullptr;
static void hook_NitroFxRender(void* self, uint32_t level, bool isPlayer) {
    if (is_large_race() && !isPlayer && !g_cur_allow_fx) return;
    orig_NitroFxRender(self, level, isPlayer);
}

using FnExhaustFxRender = void(*)(void* self);
static FnExhaustFxRender orig_ExhaustFxRender = nullptr;
static void hook_ExhaustFxRender(void* self) {
    if (is_large_race() && !g_cur_allow_fx) return;
    orig_ExhaustFxRender(self);
}

using FnCarLightsRender = void(*)(void* self);
static FnCarLightsRender orig_CarLightsRender = nullptr;
static void hook_CarLightsRender(void* self) {
    if (is_large_race() && !g_cur_allow_lights) return;
    orig_CarLightsRender(self);
}

using FnRacerStatsUpdate = void(*)(void* stats, uint32_t dt);
static FnRacerStatsUpdate orig_RacerStatsUpdate = nullptr;
static void hook_RacerStatsUpdate(void* stats, uint32_t dt) {
    if (is_large_race() && stats) {
        void* racer = *(void**)((char*)stats + 0x58);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) return;
            const EngineConfig& ec = g_frame_ecfg;
            uint32_t div = 1u;
            if (ec.hidden_rail_div > 1 && a.tier == SimTier::HiddenRail && !a.selected_for_render) {
                div = effective_hidden_rail_div(a, ec, false);
            } else if (a.selected_for_render && !racer_is_physical(a.racer)) {
                div = visible_rail_div(a, ec);
            }
            if (div > 1u) {
                a.stats_pending_ms += dt;
                if (((g_sim_tick + a.ordinal) % div) != 0) return;
                dt = a.stats_pending_ms;
                a.stats_pending_ms = 0;
            } else if (a.stats_pending_ms > 0) {
                dt += a.stats_pending_ms;
                a.stats_pending_ms = 0;
            }
        }
    }
    orig_RacerStatsUpdate(stats, dt);
}

static void (*orig_SetupRaceInit)(void*, void*);
static void (*orig_RaceSetupSP_Restart)(void*);

static void link_roster(void* self, bool restart) {
    auto* s = (char*)self;
    void* player = *(void**)(s + 0x48);
    if (player) g_player_racer = player;
    refresh_focused_racer();
    uintptr_t begin = *(uintptr_t*)(s + 0x10), end = *(uintptr_t*)(s + 0x18);
    size_t roster_n = (begin && end > begin && (end - begin) % 0x18 == 0) ? ((end - begin) / 0x18) : 0;
    if (!is_large_race() && !(restart && roster_n > 24)) return;
    if (!player || !begin || end <= begin || (end - begin) % 0x18) {
        ENG_LOGW("Skipping invalid roster restart=%d", restart);
        return;
    }
    if (restart) reset_race_state(true);
    int ai_idx = 0;
    int rail_synced = 0;
    int restored_vis = 0;
    uint32_t sample_old_seg = 0, sample_new_seg = 0;
    bool sample_set = false;
    for (uintptr_t p = begin; p < end; p += 0x18) {
        void* racer = *(void**)p;
        void* ctrl = *(void**)(p + 8);
        if (!racer || racer == player) continue;
        if (ctrl && *(void**)((char*)ctrl + 0x38) != racer) ctrl = nullptr;
        if (restart && !racer_is_visible_entity(racer) && *(void***)racer) {
            ((void(*)(void*, uint8_t))(*(void***)racer)[0x60 / 8])(racer, 1);
            ++restored_vis;
        }
        if (restart && find_by_racer(racer) < 0) {
            bool park = ai_idx >= g_native_grid_spots && !protected_racer(racer);
            int idx = register_racer_only(racer, park, ai_idx++);
            if (idx >= 0) {
                if (park) {
                    racer_set_rail_physics(racer, true);
                } else {
                    g_ai[idx].refresh_transform = true;
                    if (!racer_is_physical(racer)) {
                        // Front-row grid car may have been on Rail or eliminated before Restart;
                        // cleanly restore its Bullet physics so it launches normally!
                        char* veh = *(char**)((char*)racer + 0x1b0);
                        if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
                        void** rvt = *(void***)racer;
                        if (rvt) ((void(*)(void*, uint8_t))rvt[0x560 / 8])(racer, 1);
                    }
                }
            }
        }
        if (restart && ctrl && *(void***)ctrl && *(void**)((char*)ctrl + 0x40)) {
            // AiInputController::Restart (0x46aaf4) clears rail timer/flags but never resets
            // ctrl+0x68 (RailPos) or ctrl+0x170/0x174/0x178. Parked AI cars skip physical AI
            // (0x46c5d4) and enter UpdateRailMode directly on wave release, so a stale RailPos
            // teleports all non-grid cars back to their pre-Restart track positions!
            // Calling ctrl->vt[+0x68]() (0x46abec) re-syncs RailPos from the freshly reset
            // starting-grid TrackPosition (ctrl+0x40), matching AiInputController's constructor.
            uint32_t old_seg = *(uint32_t*)((char*)ctrl + 0x70);
            ((void(*)(void*))(*(void***)ctrl)[0x68 / 8])(ctrl);
            uint32_t new_seg = *(uint32_t*)((char*)ctrl + 0x70);
            *(int32_t*)((char*)ctrl + 0x170) = -1;
            *(int32_t*)((char*)ctrl + 0x174) = -1;
            *(float*)((char*)ctrl + 0x178)   = 0.0f;
            *(uint32_t*)((char*)ctrl + 0x9c) = 0u;
            ++rail_synced;
            if (!sample_set && ai_idx > g_native_grid_spots) {
                sample_old_seg = old_seg;
                sample_new_seg = new_seg;
                sample_set = true;
            }
        }
        if (ctrl) find_or_link_ctrl(ctrl, racer);
    }
    if (restart) {
        g_spawned_ai_total = ai_idx;
        refresh_large_flag();
        ENG_DIAG("Restart link_roster done: AI=%d grid=%d railSynced=%d visRestored=%d sampleSeg=%u->%u",
                 ai_idx, g_native_grid_spots, rail_synced, restored_vis, sample_old_seg, sample_new_seg);
    }
}

static void hook_SetupRaceInit(void* self, void* race) {
    if (!self || g_in_restart || g_in_setup_init) return orig_SetupRaceInit(self, race);
    g_load.setup = mono_us();
    g_load.setup_state = g_cur_load_state;
    if (!g_load.launch) g_load.launch = g_load.setup;
    g_in_setup_init = is_large_race();
    orig_SetupRaceInit(self, race);
    g_in_setup_init = false;
    link_roster(self, false);
    if (is_large_race()) {
        g_load.exit = mono_us();
        g_load.exit_queue = pending_textures();
        g_load.vmas = count_proc_vmas();
    } else g_load = {};
}

static void hook_RaceSetupSP_Restart(void* self) {
    bool nested = g_in_restart;
    size_t roster_n = 0;
    if (self) {
        uintptr_t b = *(uintptr_t*)((char*)self + 0x10), e = *(uintptr_t*)((char*)self + 0x18);
        if (b && e > b && (e - b) % 0x18 == 0) roster_n = (e - b) / 0x18;
    }
    bool large = is_large_race() || g_ai_count > 24 || roster_n > 24;
    if (large) {
        // Keep all 2,031 non-grid AI cars OUT of Bullet throughout orig_RaceSetupSP_Restart!
        // Otherwise AiInputController::Restart (0x46ab18) & GameModeEliminationSP::Restart
        // (0xa4a15c) re-add all 2,048 bodies onto 8 grid spots (261,120 overlapping pairs ->
        // overflows Bullet's 16,384 manifold pool and freezes/crashes on the black screen!).
        for (int i = 0; i < g_ai_count; ++i) {
            auto& a = g_ai[i];
            if (!a.racer) continue;
            if (a.ordinal > g_native_grid_spots) {
                if (a.ctrl) *(float*)((char*)a.ctrl + 0x218) = 0.0f;
                racer_force_disable_physics(a.racer);
                a.rail_detached = false;
            } else if (a.rail_detached) {
                char* veh = *(char**)((char*)a.racer + 0x1b0);
                if (veh) *(uint8_t*)(veh + 0x1f7) = 0;
                a.rail_detached = false;
            }
        }
        g_restart_block_non_grid_phys = true;
    } else if (!nested) {
        clear_detached_rail_flags();
    }
    g_in_restart = true;
    orig_RaceSetupSP_Restart(self);
    g_restart_block_non_grid_phys = false;
    if (self && large) {
        // Re-link & park while g_in_restart is cleared only for link_roster's own calls
        g_in_restart = false;
        link_roster(self, true);
        g_in_restart = nested;
    } else {
        g_in_restart = nested;
        if (self && !nested) link_roster(self, true);
    }
}

// ============================================================================
// Hook 8b: Knockdown / Takedown Mode (mode == 2):
//  - Strictly 1 Rival Opponent + configurable red-dot respawning Target/Victim pool!
//  - Patches GameModeTakedownSP::CreateVictims loop bound (0x00A933C0) via near relay.
//  - Scales SpawnVictims cooldown proportionally when victim pool > 6 so red-dot targets
//    continuously stream in 100-200m ahead and respawn ahead after being wrecked.
// ============================================================================
using FnTakedownCreateVictims = void(*)(void* gm, void* factory);
static FnTakedownCreateVictims orig_TakedownCreateVictims = nullptr;

static void hook_TakedownCreateVictims(void* gm, void* factory) {
    if (g_active_quickrace && g_cur_race_mode == 2 && g_tkd_zero_victims) {
        ENG_DIAG("Takedown CreateVictims skipped (racers <= 2 -> 0 victims)");
        return;
    }
    bool prev = g_in_tkd_create_victims;
    g_in_tkd_create_victims = true;
    g_tkd_victims_spawned = 0;
    orig_TakedownCreateVictims(gm, factory);
    g_in_tkd_create_victims = prev;
    ENG_DIAG("Takedown CreateVictims done: limit=%d spawned=%d", g_tkd_victim_limit, g_tkd_victims_spawned);
}

using FnTakedownSpawnVictims = void(*)(void* gm);
static FnTakedownSpawnVictims orig_TakedownSpawnVictims = nullptr;

static void hook_TakedownSpawnVictims(void* gm) {
    orig_TakedownSpawnVictims(gm);
    if (!gm || !g_active_quickrace || g_cur_race_mode != 2 || g_tkd_victim_limit <= 6) return;
    // Scale per-competitor respawn cooldown (info+0x68, vanilla 2000..3500ms) inversely with pool size
    // so dense red-dot target cars stream in smoothly ahead of Player & Rival.
    uint32_t max_cd = (uint32_t)(2400u * 6u / (uint32_t)g_tkd_victim_limit);
    if (max_cd < 200u) max_cd = 200u;
    void** beg = *(void***)((char*)gm + 0xb8);
    void** end = *(void***)((char*)gm + 0xc0);
    if (!beg || end <= beg || (uintptr_t)(end - beg) > 32u) return;
    for (void** p = beg; p < end; ++p) {
        char* info = (char*)*p;
        if (!info) continue;
        uint32_t& cd = *(uint32_t*)(info + 0x68);
        if (cd > max_cd) cd = max_cd;
    }
}

static bool patch_takedown_victim_loop(uintptr_t base) {
    void* site = (void*)(base + OFF_TKD_VICTIM_LOOP_CMP);
    if (*(uint32_t*)site != 0x7100169fu) { // cmp w20, #5
        ENG_LOGW("Unexpected Takedown loop opcode: 0x%08x", *(uint32_t*)site);
        return false;
    }
    uint8_t* relay = a8hook::alloc_near_relay((uintptr_t)site, 64);
    if (!relay) return false;

    uint8_t* p = relay;
    // +0x00: ldr x8, #0x30 (loads &g_tkd_victim_limit from relay+0x30)
    a8hook::emit32(p, 0x58000188u);
    // +0x04: ldr w8, [x8]
    a8hook::emit32(p, 0xb9400108u);
    // +0x08: cmp w20, w8
    a8hook::emit32(p, 0x6b08029fu);
    // +0x0c: b.lo +20 (-> +0x20 continue loop)
    a8hook::emit32(p, 0x540000a3u);
    // +0x10..+0x1f: exit loop (-> 0xa933c8)
    a8hook::emit_abs_jump(p, base + OFF_TKD_VICTIM_LOOP_DONE);
    // +0x20..+0x2f: continue loop (-> 0xa92fd4)
    a8hook::emit_abs_jump(p, base + OFF_TKD_VICTIM_LOOP_CONT);
    // +0x30..+0x37: literal pointer to g_tkd_victim_limit
    a8hook::emit64(p, (uint64_t)&g_tkd_victim_limit);
    __builtin___clear_cache((char*)relay, (char*)p);

    int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)site;
    uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
    return a8hook::patch_insn32(site, 0x14000000u | imm26);
}

// ============================================================================
// Hook 9: AiDirector (Normal / Elimination / Infected / Takedown) 15Hz Throttle
//         + O(N) 20m Spatial Hash Grid for GameModeInfectedSP spread (0x00A52428)
// ============================================================================
using FnAiDirUpdate = void(*)(void* self, uint32_t dt);
static FnAiDirUpdate orig_AiDirNormUpdate = nullptr;
static FnAiDirUpdate orig_AiDirElimUpdate = nullptr;
static FnAiDirUpdate orig_AiDirInfUpdate  = nullptr;
static FnAiDirUpdate orig_AiDirTkdUpdate  = nullptr;

static void hook_AiDirNormUpdate(void* self, uint32_t dt) {
    if (is_large_race()) {
        g_dir_norm_dt += dt;
        if ((g_dir_norm_tick++ & 3u) != 0) return;
        dt = g_dir_norm_dt;
        g_dir_norm_dt = 0;
    }
    orig_AiDirNormUpdate(self, dt);
}

static void hook_AiDirElimUpdate(void* self, uint32_t dt) {
    if (is_large_race()) {
        g_dir_elim_dt += dt;
        if ((g_dir_elim_tick++ & 3u) != 0) return;
        dt = g_dir_elim_dt;
        g_dir_elim_dt = 0;
    }
    orig_AiDirElimUpdate(self, dt);
}

static void hook_AiDirInfUpdate(void* self, uint32_t dt) {
    if (is_large_race()) {
        g_dir_inf_dt += dt;
        if ((g_dir_inf_tick++ & 3u) != 0) return;
        dt = g_dir_inf_dt;
        g_dir_inf_dt = 0;
    }
    orig_AiDirInfUpdate(self, dt);
}

static void hook_AiDirTkdUpdate(void* self, uint32_t dt) {
    if (is_large_race()) {
        g_dir_tkd_dt += dt;
        if ((g_dir_tkd_tick++ & 3u) != 0) return;
        dt = g_dir_tkd_dt;
        g_dir_tkd_dt = 0;
    }
    orig_AiDirTkdUpdate(self, dt);
}

static uintptr_t infection_seed_path(uint8_t* mode) {
    auto** end = *(uint8_t***)(mode + 0xc0);
    return g_base + (mode[0x178] || end[-1][0x5c] ? 0xa51fc0 : 0xa51f40);
}

using FnCarVisPost = void(*)(void* vis);
static FnCarVisPost orig_CarVisUpdatePost = nullptr;
static thread_local void* g_cur_post_vis = nullptr;

using FnSetVisualDef = void(*)(void* vis, void* def);
static FnSetVisualDef orig_CarVisSetDef  = nullptr;
static FnSetVisualDef orig_BikeVisSetDef = nullptr;
static thread_local bool g_in_set_vis_def = false;

// Preserve hook_CreateAIRacer's ModelLow / no-ReflectedModel / no-SkidMarks / no-FX caps
// whenever SetVisualDef runs mid-race (e.g. Infected green <-> normal swaps).
// Without this, global gfx/gl flags are all 1 mid-race, causing every infected/overloaded
// AI car to upgrade to High-Poly + allocate a new ReflectedModel (+2,030 leaked models!)
// + rebuild SkidMarks/Lights/Particles on the main thread!
static void run_set_visual_def_guarded(FnSetVisualDef orig_fn, void* vis, void* def) {
    if (!orig_fn) return;
    if (vis && is_large_race()) {
        int i = find_by_racer(a8audit::at<void*>(vis,0x1c8));
        if (i >= 0) {
            invalidate_visual(g_ai[i]);
            g_ai[i].light_inited = 0;
        }
    }
    if (!is_large_race() || g_in_restart || !vis || g_in_set_vis_def) {
        orig_fn(vis, def);
        return;
    }
    void* racer = *(void**)((char*)vis + 0x1c8);
    int idx = managed_idx(racer);
    if (idx < 0) {
        orig_fn(vis, def);
        return;
    }
    const int ai_idx = (int)g_ai[idx].ordinal - 1;
    const EngineConfig& ec = g_frame_ecfg;
    uint8_t* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
    uint8_t* gl  = *(uint8_t**)(g_base + OFF_GLOBAL_GAMELEVEL);

    uint8_t sv_highPoly = 1, sv_trail = 1, sv_skid = 1, sv_part = 1, sv_lights = 1;
    uint8_t sv_roadRefl = 1;
    bool did_gfx = false, did_gl = false;
    if (gfx) {
        sv_highPoly = gfx[0x2d3];
        sv_trail    = gfx[0x2dd];
        sv_skid     = gfx[0x2c0];
        sv_part     = gfx[0x2b2];
        sv_lights   = gfx[0x2bc];
        did_gfx = true;
        if (ai_idx >= ec.high_poly_ai_limit) gfx[0x2d3] = 0;
        if (ai_idx >= 12) {
            gfx[0x2dd] = 0;
            gfx[0x2c0] = 0;
            gfx[0x2b2] = 0;
            gfx[0x2bc] = 0;
        }
    }
    if (gl && ai_idx >= 8) {
        sv_roadRefl = gl[0x630];
        gl[0x630] = 0;
        did_gl = true;
    }

    g_in_set_vis_def = true;
    orig_fn(vis, def);
    g_in_set_vis_def = false;

    if (did_gl)  gl[0x630] = sv_roadRefl;
    if (did_gfx) {
        gfx[0x2d3] = sv_highPoly;
        gfx[0x2dd] = sv_trail;
        gfx[0x2c0] = sv_skid;
        gfx[0x2b2] = sv_part;
        gfx[0x2bc] = sv_lights;
    }
    // SetVisualDef may recreate WheelController/Model; re-init wheels & transform once.
    g_ai[idx].wheels_inited     = false;
    g_ai[idx].refresh_transform = true;
}

static void hook_CarVisSetDef(void* vis, void* def) {
    run_set_visual_def_guarded(orig_CarVisSetDef, vis, def);
}

static void hook_BikeVisSetDef(void* vis, void* def) {
    run_set_visual_def_guarded(orig_BikeVisSetDef, vis, def);
}

// VehicleVisualImpl::UpdatePost (0x00440518, called every tick inside GameLevel::UpdateE0):
// Skip Parked, Finished, and Hidden non-physical Rail AI cars, and stagger distant visible
// Rail cars alongside hook_VisualUpdate so 2,000 offscreen/far cars never churn particles,
// skidmarks, lights, or SetVisualDef swaps inside e0.
static void hook_CarVisUpdatePost(void* vis) {
    if (is_large_race() && vis) {
        void* racer = *(void**)((char*)vis + 0x1c8);
        int idx = managed_idx(racer);
        if (idx >= 0) {
            const auto& a = g_ai[idx];
            if (a.tier == SimTier::Parked || a.tier == SimTier::Finished) {
                *(uint8_t*)((char*)vis + 0x232) = 1; // CollAccum::MarkRead (0x55f278)
                return;
            }
            const bool phys = racer_is_physical(a.racer);
            if (!a.selected_for_render && !phys) {
                *(uint8_t*)((char*)vis + 0x232) = 1;
                return;
            }
            if (a.selected_for_render && !a.allow_fx && !a.allow_lights && !phys) {
                uint32_t vdiv = visible_rail_div(a, g_frame_ecfg);
                if (vdiv > 1u && !a.rail_stepped && ((g_sim_tick + a.ordinal) % vdiv) != 0) {
                    *(uint8_t*)((char*)vis + 0x232) = 1;
                    return;
                }
            }
        }
    }
    void* prev_vis = g_cur_post_vis;
    g_cur_post_vis = vis;
    orig_CarVisUpdatePost(vis);
    g_cur_post_vis = prev_vis;
}

static bool try_consume_inf_swap_budget(const AiSlot& a) {
    if (g_inf_swap_tick != g_sim_tick) {
        g_inf_swap_tick = g_sim_tick;
        g_inf_swaps_this_tick = 0;
    }
    const bool near = (a.dist2 < 90.0f * 90.0f) || racer_is_physical(a.racer);
    const uint32_t cap = near ? 6u : ((g_ema_frame_ms > 20.0f) ? 2u : 3u);
    if (g_inf_swaps_this_tick >= cap) {
        ++g_inf_vis_defers;
        return false;
    }
    ++g_inf_swaps_this_tick;
    ++g_inf_vis_swaps;
    return true;
}

// 0x004409c0: enter Infected visual (normal -> infectedDef)
static bool show_infection(void* racer) {
    bool is_inf = ((bool(*)(void*))(*(void***)racer)[0x3c0 / 8])(racer);
    if (!is_inf || !is_large_race()) return is_inf;
    int idx = managed_idx(racer);
    if (idx < 0) return true;
    auto& a = g_ai[idx];
    a.inf_cure_ms = 0;
    void* vis = g_cur_post_vis;
    if (vis && *(void**)((char*)vis + 0x1c8) == racer) {
        void* inf_def = *(void**)((char*)vis + 0x10);
        void* cur_def = *(void**)((char*)vis + 0x08);
        if (!inf_def || cur_def == inf_def) return true; // already infected visual (0 cost)
    }
    if (!a.selected_for_render) return false;
    return try_consume_inf_swap_budget(a);
}

// 0x00440a08: keep Infected visual vs revert to normalDef after overload/cure.
// Returning true keeps the current visual (no SetVisualDef); returning false allows revert.
static bool keep_infection_visual(void* racer) {
    bool is_inf = ((bool(*)(void*))(*(void***)racer)[0x3c0 / 8])(racer);
    if (is_inf || !is_large_race()) return is_inf;
    int idx = managed_idx(racer);
    if (idx < 0) return false;
    auto& a = g_ai[idx];
    void* vis = g_cur_post_vis;
    if (vis && *(void**)((char*)vis + 0x1c8) == racer) {
        void* cur_def  = *(void**)((char*)vis + 0x08);
        void* norm_def = *(void**)((char*)vis + 0x18);
        if (cur_def == norm_def) {
            a.inf_cure_ms = 0;
            return false; // already normal visual (0 cost)
        }
    }
    if (!a.selected_for_render) return true; // never rebuild hidden cars on mass overload
    // Distant Rail cars that overload in a dense pack are almost always re-infected within
    // ~0.2..1.0s by neighbors; defer reverting for 1.2s to eliminate redundant double swaps.
    if (a.dist2 >= 95.0f * 95.0f && !racer_is_physical(racer)) {
        uint32_t now_ms = g_race_elapsed_ms ? g_race_elapsed_ms : 1u;
        if (!a.inf_cure_ms) a.inf_cure_ms = now_ms;
        if (now_ms < a.inf_cure_ms + 1200u) {
            ++g_inf_vis_defers;
            return true;
        }
    }
    if (!try_consume_inf_swap_budget(a)) return true;
    a.inf_cure_ms = 0;
    return false;
}

static bool virtual_wreck(const AiSlot& slot) {
    return !slot.non_rail && (!slot.selected_for_render || slot.dist2 > 165.f * 165.f) &&
           !racer_is_physical(slot.racer);
}

static void infection_wreck(void* racer, uint32_t reason) {
    int idx = is_large_race() ? managed_idx(racer) : -1;
    if (idx >= 0) {
        const auto& slot = g_ai[idx];
        uint64_t now = mono_ms();
        // Keep distant/hidden Rail overloads virtual AND rate-limit simultaneous nearby AI
        // native explosions to <= 1 per 300ms (within 95m) so mass waves never spawn 30+
        // simultaneous explosion fireballs/debris bodies in one frame. Player/Focused always native.
        bool rate_limited = (reason == 5) &&
            (slot.dist2 > 95.f * 95.f || (now < g_last_native_overload_ms + 300ULL));
        if (virtual_wreck(slot) || rate_limited) {
            if (reason == 5) ++g_rail_overloads;
            return;
        }
        if (reason == 5) g_last_native_overload_ms = now;
    }
    if (reason == 5) ++g_native_overloads;
    ((void(*)(void*, uint32_t))(*(void***)racer)[0x2b8 / 8])(racer, reason);
}

// Replaces GameModeInfectedSP::Update's O(N^2) proximity spread (0x00A52428..0x00A52578)
// with an exact 20.0m (dist2 < 400.0f) 2D spatial hash grid: 8M calls -> ~4K checks!
extern "C" void a8eng_infect_spread(void* gm) {
    if (!gm) return;
    void** beg = *(void***)((char*)gm + 0xb8);
    void** end = *(void***)((char*)gm + 0xc0);
    if (!beg || end <= beg) return;
    static constexpr size_t INF_MAX_RACERS = (size_t)MAX_TRACKED_AI + 64u;
    size_t count = (size_t)(end - beg);
    if (count > INF_MAX_RACERS) count = INF_MAX_RACERS;

    static constexpr int INF_GRID_BUCKETS = 16384;
    static constexpr float INF_CELL = 20.0f;
    static constexpr float INF_INV_CELL = 1.0f / INF_CELL;
    static int32_t head[INF_GRID_BUCKETS];
    static int32_t next_idx[INF_MAX_RACERS];
    static Vec3f   pos_cache[INF_MAX_RACERS];
    static uint8_t inf_source[INF_MAX_RACERS];

    memset(head, 0xff, sizeof(head));

    auto cell_hash = [](int cx, int cy) -> uint32_t {
        uint32_t h = (uint32_t)cx * 73856093u ^ (uint32_t)cy * 19349663u;
        return h & (INF_GRID_BUCKETS - 1);
    };

    int n_inf = 0, n_healthy = 0;
    for (size_t i = 0; i < count; ++i) {
        inf_source[i] = 0;
        char* row = (char*)beg[i];
        if (!row || row[0x5c]) continue;
        void* racer = *(void**)row;
        if (!racer) continue;
        int idx = is_large_race() ? managed_idx(racer) : -1;
        if (idx >= 0 && g_ai[idx].tier == SimTier::Parked) continue;
        void** vt = *(void***)racer;
        if (!vt) continue;
        bool is_inf = ((bool(*)(void*))vt[0x3c0 / 8])(racer);
        const Vec3f* p = ((const Vec3f*(*)(void*))vt[0xa0 / 8])(racer);
        if (!valid_pos(p)) continue;
        pos_cache[i] = *p;
        if (is_inf) {
            bool blocked = ((bool(*)(void*))vt[0x568 / 8])(racer);
            if (!blocked) {
                inf_source[i] = 1;
                ++n_inf;
            }
        } else {
            if (idx >= 0 && *(uint32_t*)(row + 0x70) <= 1000u && virtual_wreck(g_ai[idx])) continue;
            int cx = (int)floorf(p->x * INF_INV_CELL);
            int cy = (int)floorf(p->y * INF_INV_CELL);
            uint32_t b = cell_hash(cx, cy);
            next_idx[i] = head[b];
            head[b] = (int32_t)i;
            ++n_healthy;
        }
    }
    if (n_inf == 0 || n_healthy == 0) return;

    auto fn_flush_listeners = (void(*)(void*))(g_base + 0xa78b30);
    for (size_t i = 0; i < count; ++i) {
        if (!inf_source[i]) continue;
        const Vec3f& p1 = pos_cache[i];
        int cx = (int)floorf(p1.x * INF_INV_CELL);
        int cy = (int)floorf(p1.y * INF_INV_CELL);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int32_t* link = &head[cell_hash(cx + dx, cy + dy)];
                while (*link >= 0) {
                    int32_t j = *link;
                    const Vec3f& p2 = pos_cache[j];
                    float ddx = p1.x - p2.x, ddy = p1.y - p2.y, ddz = p1.z - p2.z;
                    if (ddx * ddx + ddy * ddy + ddz * ddz >= 400.0f) {
                        link = &next_idx[j];
                        continue;
                    }
                    *link = next_idx[j];
                    char* row2 = (char*)beg[j];
                    void* r2 = *(void**)row2;
                    void** vt2 = *(void***)r2;
                    ((void(*)(void*, uint8_t))vt2[0x3b8 / 8])(r2, 1);
                    ++g_infections;
                    void** lbeg = *(void***)((char*)gm + 0x158);
                    void** lend = *(void***)((char*)gm + 0x160);
                    *(uint8_t*)((char*)gm + 0x171) = 1;
                    if (lbeg && lend > lbeg) {
                        for (void** lp = lbeg; lp < lend; ++lp) {
                            void* listener = *lp;
                            if (!listener) continue;
                            void** lvt = *(void***)listener;
                            ((void(*)(void*, void*))lvt[0x10 / 8])(listener, r2);
                        }
                    }
                    *(uint8_t*)((char*)gm + 0x171) = 0;
                    fn_flush_listeners((char*)gm + 0x150);
                    *(uint32_t*)(row2 + 0x6c) = 0;
                    if (--n_healthy == 0) return;
                }
            }
        }
    }
}

// ============================================================================
// Hook 11: Decimal Elimination Time (0x00625294, Direct Replace — Zero PC-Rel Trampoline!)
// ============================================================================
static uint32_t repl_GetElimIntervalMs(void* race) {
    if (!race) return 0;
    uint32_t mode = *(uint32_t*)((char*)race + 0x20);
    if (g_active_quickrace && g_race_cfg.elim_ms > 0 && mode == 1u) {
        return (uint32_t)g_race_cfg.elim_ms;
    }
    if (mode == 1u) return *(uint32_t*)((char*)race + 0x2c) * 1000u;
    if (mode == 5u) return *(uint32_t*)((char*)race + 0x30) * 1000u;
    return 0;
}

// ============================================================================
// Hook 12: Traffic Flow Override + Ghost-Rail Active-Bubble + Multi-Lane Spread
//  - Expands TrafficManager live car pool (0x014A4D7C: 16 -> 2048).
//  - Ghost-Rail Active-Bubble in TrafficManager::Update (0x014A5798):
//      * A budgeted nearest set uses Bullet. Other cars follow their path.
//      * Wrecked cars keep their native physics until released.
//  - Wall-Aware Multi-Lane Spread in TrafficPath::UpdateNode (0x0061FBE8):
//      * Probes actual left/right road wall clearances via Bullet raycasts and fans
//        traffic smoothly across up to 5 parallel lanes so cars spread across the
//        entire roadway instead of forming a single-lane "snake".
// ============================================================================
using FnTrafficGenAll = void(*)(void* tm);
static FnTrafficGenAll orig_TrafficGenAll = nullptr;
using FnTrafficUpdate = void(*)(void* tm);
static FnTrafficUpdate orig_TrafficUpdate = nullptr;
using FnTrafficUpdateNode = void(*)(void* path, void* node);
static FnTrafficUpdateNode orig_TrafficUpdateNode = nullptr;
using FnTrafficCarRender = void(*)(void* car);
static FnTrafficCarRender orig_TrafficCarRender = nullptr;
using FnTrafficTooClose = uint32_t(*)(void* path, void* list_node, float min_dist);
static FnTrafficTooClose orig_TrafficTooClose = nullptr;
using FnTrafficNodeVis = uint32_t(*)(void* payload);
static FnTrafficNodeVis orig_TrafficNodeVis = nullptr;
using FnObstacleRender = void(*)(void* obs);
static FnObstacleRender orig_ObstacleRender = nullptr;

static inline int64_t get_engine_clock_us(bool use_real_clock) {
    if (use_real_clock) {
        return ((int64_t(*)())(g_base + OFF_TIME_NOW_US_FN))();
    }
    void** pp = *(void***)(g_base + OFF_GLOBAL_GAME_CLOCK_GOT);
    void* obj = pp ? *pp : nullptr;
    return obj ? *(int64_t*)((char*)obj + 0x88) : 0;
}

// TrafficCar::Render (0x0061b478, primary address point 0x02794048+0x100):
// - Tags vehicle model for FreeCam map LOD isolation.
// - Applies 30Hz smooth shimmer (blink_fast_shimmer) to wrecked/disappearing traffic cars.
// - Fades no-collision (Ghost-Rail) traffic cars smoothly when FreeCam is OFF.
static void hook_TrafficCarRender(void* car) {
    if (!car) return;
    a8car::tag_traffic(car);
    if (a8fc::g_fc_in_render) {
        a8fc::mark_vehicle_model(*(void**)((char*)car + 0x2d0));
    }
    // 30Hz smooth shimmer for disappearing wrecked traffic cars (replaces vanilla 7.5Hz at 0x61b4f0)
    if (g_frame_ecfg.blink_fast_shimmer != 0 && *((uint8_t*)car + 0xf2) != 0) {
        int64_t elapsed = *((uint8_t*)car + 0x148)
            ? *(int64_t*)((char*)car + 0x150)
            : (get_engine_clock_us(*((uint8_t*)car + 0x138) != 0) - *(int64_t*)((char*)car + 0x140));
        if (elapsed < 0) elapsed = 0;
        char* def = *(char**)((char*)car + 0xf8);
        if (def) {
            uint32_t start_us = *(uint32_t*)(def + 0x110);
            uint32_t dur_us   = *(uint32_t*)(def + 0x114);
            if ((uint32_t)elapsed > start_us) {
                *((uint8_t*)car + 0xf3) = 1;
                if ((uint32_t)elapsed - start_us > dur_us) return;
                uint8_t* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
                uint32_t fcnt = gfx ? *(uint32_t*)(gfx + 0x264) : 0u;
                if ((fcnt & 1u) != 0u) return;
                // Even frame: temporarily clear wrecked byte so vanilla 7.5Hz check does not hide it
                *((uint8_t*)car + 0xf2) = 0;
                orig_TrafficCarRender(car);
                *((uint8_t*)car + 0xf2) = 1;
                return;
            }
        }
    }
    if (!a8fc::is_freecam_enabled() && !g_in_restart && g_in_gamelevel_render && g_fade_ref_valid && g_frame_ecfg.rail_fade_enabled) {
        bool nocoll = (*(uint8_t*)((char*)car + 0xf4) == 0);
        const Vec3f* pos = entity_get_pos(car);
        if (valid_pos(pos)) {
            float dx = pos->x - g_fade_ref_pos.x;
            float dy = pos->y - g_fade_ref_pos.y;
            float dz = pos->z - g_fade_ref_pos.z;
            float d2 = dx * dx + dy * dy + dz * dz;
            float alpha = eval_entity_fade(g_traf_fade_tab, TRAF_FADE_CAP, car, nocoll, dx, dy, dz, d2, g_frame_ecfg);
            if (alpha < 0.015f) {
                *(uint8_t*)((char*)car + 0xf3) = 1; // keep traffic car alive while faded out
                return;
            }
            if (alpha < 0.995f) {
                ++g_last_traf_fade_cnt;
                void* mdl = *(void**)((char*)car + 0x2d0);
                if (mdl) {
                    model_fade_set(mdl, alpha);
                    // Keep even a fade-table collision on the native path.
                    if(a8car::collecting && a8car::trafficEnabled) a8audit::mark_traffic(nullptr,mdl);
                }
                uint8_t sv_extra_pass = *(uint8_t*)((char*)car + 0x2d8);
                *(uint8_t*)((char*)car + 0x2d8) = 0; // suppress solid shadow/refl pass while fading
                orig_TrafficCarRender(car);
                *(uint8_t*)((char*)car + 0x2d8) = sv_extra_pass;
                return;
            }
        }
    }
    orig_TrafficCarRender(car);
}

// Obstacle::Render (0x005d4504, vtable slot 0x0278c4d8):
// Applies the same 30Hz smooth shimmer switch (blink_fast_shimmer) to disappearing broken props/obstacles!
static void hook_ObstacleRender(void* obs) {
    if (obs && g_frame_ecfg.blink_fast_shimmer != 0 && *((uint8_t*)obs + 0x128) != 0) {
        uint8_t* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS);
        if (!gfx || !gfx[0x2b2]) return;
        int64_t elapsed = *((uint8_t*)obs + 0x2b8)
            ? *(int64_t*)((char*)obs + 0x2c0)
            : (get_engine_clock_us(*((uint8_t*)obs + 0x2a8) != 0) - *(int64_t*)((char*)obs + 0x2b0));
        if (elapsed < 0) elapsed = 0;
        char* def = *(char**)((char*)obs + 0x160);
        if (def && elapsed > (int64_t)(*(uint32_t*)(def + 0xd4))) {
            uint32_t fcnt = *(uint32_t*)(gfx + 0x264);
            if ((fcnt & 1u) != 0u) return;
            ((void(*)(void*))(g_base + OFF_OBSTACLE_DRAW_BASE))(obs);
            return;
        }
    }
    orig_ObstacleRender(obs);
}

// TrafficPath::IsTooCloseToNextNode (bl 0x61fa24 at 0x61f8b4):
// Fixes massive coordinate pile-up at dist=0 when traffic=2048:
//  1) Cars on different parallel lanes never block each other.
//  2) Cars stacked at the same spline coordinate (|next.dist - cur.dist| < 1.5m) never deadlock.
//  3) Dense highway traffic uses a tighter headway (2.5m) instead of vanilla 7.5m freeze!
static uint32_t hook_TrafficTooClose(void* path, void* list_node, float min_dist) {
    if (g_active_quickrace && g_race_cfg.traffic > 0 && path && list_node) {
        char* head = (char*)path + 0x198;
        char* next = *(char**)((char*)list_node + 0x08);
        if (next == head) next = *(char**)((char*)path + 0x1a0);
        if (next && next != (char*)list_node && next != head) {
            float cur_d = *(float*)((char*)list_node + 0x78);
            float nxt_d = *(float*)(next + 0x78);
            if (fabsf(nxt_d - cur_d) < 1.5f) {
                return 0u; // break origin pile-up deadlock immediately!
            }
            if (g_frame_ecfg.traffic_multilane) {
                TrafNodeState* s1 = traffic_node_state((char*)list_node + 0x10, false);
                TrafNodeState* s2 = traffic_node_state(next + 0x10, false);
                if (s1 && s2 && fabsf(s1->lane_u - s2->lane_u) > 0.14f) {
                    return 0u; // different parallel lanes pass freely!
                }
            }
        }
        if (g_race_cfg.traffic >= 128) {
            return 0u; // allow full dense traffic flow without headway freeze
        }
    }
    return orig_TrafficTooClose(path, list_node, min_dist);
}

// One camera sample per native TrafficManager::Update. The visibility
// callback at 14a583c runs once per active path node.
struct TrafficView {
    Vec3f pos,forward;
    float max2;
    bool valid,directional,free;
};
static TrafficView traffic_view() {
    TrafficView v{};
    a8fc::Vec3 fc{};
    if(a8fc::get_freecam_pos(&fc)) {
        v.pos={fc.x,fc.y,fc.z};
        v.valid=v.free=true;
    } else {
        void* gl=*(void**)(g_base+OFF_GLOBAL_GAMELEVEL);
        auto* cam=gl?a8audit::at<char*>(gl,0xb0):nullptr;
        if(cam) {
            v.pos=a8audit::at<Vec3f>(cam,0x20);
            v.forward=a8audit::at<Vec3f>(cam,0x40);
            v.valid=valid_pos(&v.pos);
            v.directional=valid_pos(&v.forward) && !a8fc::is_freecam_enabled();
        }
    }
    // At altitude the old 850m sphere could reject the whole road.
    // Use a horizontal admission radius in FreeCam. Scene still culls
    // individual models and the live budget still bounds acquisitions.
    float r=fminf(fmaxf(float(g_frame_ecfg.far_horizon_m),350.f),4000.f);
    v.max2=r*r;
    return v;
}
struct TrafficTick {
    void* manager;
    TrafficView view;
    unsigned remaining;
    bool deferPhysics;
};
static thread_local TrafficTick* trafficTick;
static uint32_t hook_TrafficNodeVis(void* payload) {
    if(g_active_quickrace && g_race_cfg.traffic>=32 && payload && !g_in_restart) {
        auto* p=(const Vec3f*)((char*)payload+0x10);
        const TrafficView& v=trafficTick?trafficTick->view:traffic_view();
        if(v.valid && valid_pos(p)) {
            float dx=p->x-v.pos.x,dy=p->y-v.pos.y,dz=v.free?0.f:p->z-v.pos.z;
            float d2=dx*dx+dy*dy+dz*dz;
            if(d2>=v.max2) return 0;
            if(v.directional && d2>150.f*150.f) {
                float dot=dx*v.forward.x+dy*v.forward.y+dz*v.forward.z;
                if(dot<-.25f*sqrtf(d2)) return 0;
            }
            return 1;
        }
    }
    return orig_TrafficNodeVis(payload);
}

// 14a4dac allocates 8+capacity*16 bytes of slots and reserves capacity
// pointers in the free vector. 14a5338 constructs each 0x338-byte car
// lazily. Check the allocator and the slot/free-vector layout as a unit.
static bool patch_traffic_pool_size(uintptr_t base) {
    auto word=[base](unsigned off){ return a8audit::at<uint32_t>((void*)base,off); };
    if(word(OFF_TRAFFIC_POOL_INIT_IMM)!=0x321c03e1u || word(0x14a4d84)!=0x9400000au ||
       word(0x14a4dcc)!=0xb37c7ea0u || word(0x14a4dd0)!=0xb9000276u ||
       word(0x14a4de8)!=0x8b151008u || word(0x14a4e18)!=0x94005ebfu ||
       word(0x14a537c)!=0xf85f8d13u || word(0x14a53d4)!=0x52806700u) {
        ENG_LOGW("TrafficManager layout mismatch, keeping original pool");
        return false;
    }
    constexpr uint32_t mov=0x52800001u|(a8car::MaxTraffic<<5);
    static_assert(mov==0x52820001u);
    return a8hook::patch_insn32((void*)(base+OFF_TRAFFIC_POOL_INIT_IMM),mov);
}

// TrafficPath::GenerateNodes (0x620784): `fadd s0, s10, s0` (0x1e202940).
// When g_traf_gen_step_bits != 0 (only during hook_TrafficGenAll with multi-lane density override),
// overrides the per-node spline step with the exact positive float bit-pattern so 5 parallel lanes
// can pack densely without being bottlenecked by single-vehicle bus lengths (~10m).
static uint32_t g_traf_gen_step_bits = 0u;
static bool g_traf_gen_step_patched = false;
static bool patch_traffic_gen_step(uintptr_t base) {
    void* site = (void*)(base + 0x620784u);
    if (*(uint32_t*)site != 0x1e202940u) {
        ENG_LOGW("Unexpected TrafficGen step opcode at 0x620784: 0x%08x", *(uint32_t*)site);
        return false;
    }
    uint8_t* relay = a8hook::alloc_near_relay((uintptr_t)site, 64);
    if (!relay) return false;
    uint8_t* p = relay;
    a8hook::emit32(p, 0x58000150u); // +0x00: ldr  x16, #40 (+0x28)
    a8hook::emit32(p, 0xb9400211u); // +0x04: ldr  w17, [x16]
    a8hook::emit32(p, 0x34000071u); // +0x08: cbz  w17, +12 (+0x14)
    a8hook::emit32(p, 0x1e270220u); // +0x0c: fmov s0, w17
    a8hook::emit32(p, 0x14000002u); // +0x10: b    +8 (+0x18)
    a8hook::emit32(p, 0x1e202940u); // +0x14: fadd s0, s10, s0
    a8hook::emit_abs_jump(p, base + 0x620788u); // +0x18..+0x27
    a8hook::emit64(p, (uint64_t)(uintptr_t)&g_traf_gen_step_bits); // +0x28..+0x2f
    __builtin___clear_cache((char*)relay, (char*)p);
    int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)site;
    if (diff < -(1LL << 27) || diff >= (1LL << 27)) return false;
    uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
    g_traf_gen_step_patched = a8hook::patch_insn32(site, 0x14000000u | imm26);
    return g_traf_gen_step_patched;
}

// Only the two verified BL sites in the native acquire path. Once the
// remaining admission budget is spent, close +47 before the next node.
// Returning a synthetic null would instead latch +6c until out of view.
using FnTrafficAcquire=void*(*)(void*,void*,void*,unsigned);
using FnTrafficSpawnPhys=void(*)(void*,bool);
static FnTrafficAcquire orig_TrafficAcquire;
static FnTrafficSpawnPhys orig_TrafficSpawnPhys;
static void* hook_TrafficAcquire(void* tm,void* path,void* node,unsigned flags) {
    void* slot=orig_TrafficAcquire(tm,path,node,flags);
    auto* t=trafficTick;
    if(slot && t && t->manager==tm && t->remaining && !--t->remaining)
        *((uint8_t*)tm+0x47)=1;
    return slot;
}
static void hook_TrafficSpawnPhys(void* car,bool enable) {
    // 14a5518 normally activates EVERY newly allocated car, even when
    // far away. Finish native setup and placement (62086c) first, then
    // attach only the closest cars in this same update, before stepping.
    if(enable && trafficTick && trafficTick->deferPhysics && a8car::traffic_vptr(car) &&
       !a8audit::at<uint8_t>(car,0xf2)) return;
    orig_TrafficSpawnPhys(car,enable);
}

static void hook_TrafficUpdateNode(void* path, void* node) {
    orig_TrafficUpdateNode(path, node);
    if (!g_active_quickrace || g_race_cfg.traffic <= 0 || g_in_restart || !path || !node || !g_frame_ecfg.traffic_multilane) return;

    auto* pos  = (Vec3f*)((char*)node + 0x10);
    auto* rear = (const Vec3f*)((char*)node + 0x34);
    if (!valid_pos(pos) || !valid_pos(rear)) return;

    float fx = pos->x - rear->x;
    float fy = pos->y - rear->y;
    float flen = sqrtf(fx * fx + fy * fy);
    if (flen < 1e-4f || !isfinite(flen)) return;

    // Z-up horizontal right unit vector perpendicular to spline heading
    Vec3f right{ fy / flen, -fx / flen, 0.0f };
    uint32_t seg = *(uint32_t*)((char*)node + 0x44);

    TrafNodeState* st = traffic_node_state(node, true);
    if (!st) return;

    TrafWidthSample* ws = traffic_sample_for(path, seg, *pos, right);
    float left_avail  = 2.6f;
    float right_avail = 2.6f;
    if (ws && ws->done) {
        // Leave >=1.65m wall clearance; cap open edges (no wall hit) at 2.8m so cars stay on asphalt
        left_avail  = (ws->left > 0.0f)    ? fmaxf(0.0f, fminf(ws->left - 1.65f, 7.0f))    : 2.8f;
        right_avail = (ws->right_d > 0.0f) ? fmaxf(0.0f, fminf(ws->right_d - 1.65f, 7.0f)) : 2.8f;
    }

    float min_lat = -left_avail;
    float max_lat =  right_avail;
    float target_lat = min_lat + st->lane_u * (max_lat - min_lat);

    if (!st->inited) {
        st->cur_lat = target_lat;
        st->inited  = 1;
    } else {
        float diff = target_lat - st->cur_lat;
        float max_step = 0.16f; // smooth ~9.5 m/s lateral merge at 60fps
        if (diff > max_step) diff = max_step;
        else if (diff < -max_step) diff = -max_step;
        st->cur_lat += diff;
    }
    if (st->cur_lat < min_lat) st->cur_lat = min_lat;
    if (st->cur_lat > max_lat) st->cur_lat = max_lat;

    pos->x += right.x * st->cur_lat;
    pos->y += right.y * st->cur_lat;
}

// Game-thread scratch, never put a 2048-car array on the game stack.
// Max-heap of indices: O(n log k) for k <= 256, stable on equal distance.
static constexpr unsigned TRAF_PHYS_CAP=256;
struct TrafCand {
    void* car;
    char* node;
    float d2;
    bool physical,selected;
};
static TrafCand trafCandidates[a8car::MaxTraffic];
static void choose_traffic(TrafCand* cars,unsigned n,unsigned budget,float wake,float sleep) {
    unsigned heap[TRAF_PHYS_CAP],size=0;
    if(!budget || budget>TRAF_PHYS_CAP || n>a8car::MaxTraffic) return;
    auto worse=[cars](unsigned a,unsigned b) {
        return cars[a].d2>cars[b].d2 || (cars[a].d2==cars[b].d2 && a>b);
    };
    for(unsigned i=0;i<n;i++) {
        auto& c=cars[i];
        if(!(c.d2<(c.physical?sleep:wake))) continue;
        if(size<budget) {
            unsigned j=size++;
            while(j && worse(i,heap[(j-1)/2])) {
                heap[j]=heap[(j-1)/2];
                j=(j-1)/2;
            }
            heap[j]=i;
        } else if(worse(heap[0],i)) {
            unsigned j=0;
            while(2*j+1<size) {
                unsigned child=2*j+1;
                if(child+1<size && worse(heap[child+1],heap[child])) ++child;
                if(!worse(heap[child],i)) break;
                heap[j]=heap[child];
                j=child;
            }
            heap[j]=i;
        }
    }
    for(unsigned j=0;j<size;j++) cars[heap[j]].selected=true;
}

static void hook_TrafficUpdate(void* tm) {
    if(!tm || !orig_TrafficUpdate) return;
    if(!g_active_quickrace || g_race_cfg.traffic<=0 || g_in_restart || trafficTick)
        return orig_TrafficUpdate(tm);
    const uint64_t ts=mono_us();
    using a8audit::at;
    const unsigned cap=at<unsigned>(tm,0);
    auto** fbeg=at<void**>(tm,8);
    auto** fend=at<void**>(tm,0x10);
    auto** pbeg=at<void**>(tm,0x28);
    auto** pend=at<void**>(tm,0x30);
    if(!cap || cap>a8car::MaxTraffic || !fbeg || fend<fbeg || size_t(fend-fbeg)>cap ||
       !pbeg || pend<=pbeg || pend-pbeg>256) return orig_TrafficUpdate(tm);
    const unsigned live=cap-unsigned(fend-fbeg);
    const size_t npaths=pend-pbeg;
    if(npaths>1) {
        void* first=pbeg[0];
        memmove(pbeg,pbeg+1,(npaths-1)*sizeof(void*));
        pbeg[npaths-1]=first;
    }
    const auto& ec=g_frame_ecfg;
    const bool large=is_large_race();
    const bool adaptive=large && ec.adaptive_vis_enabled && g_ema_frame_ms>23.f;
    unsigned maxLive=unsigned(ec.traffic_max_vis);
    unsigned maxPhys=unsigned(ec.traffic_max_phys);
    if(adaptive) { maxLive=maxLive*60/100; maxPhys=maxPhys*62/100; }
    if(maxLive>cap) maxLive=cap;
    if(maxPhys>TRAF_PHYS_CAP) maxPhys=TRAF_PHYS_CAP;
    void* focused=get_focused_racer();
    const Vec3f* p=entity_get_pos(focused?focused:g_player_racer);
    TrafficTick tick{tm,traffic_view(),0,false};
    // Collision distance follows the player/focused racer even when a
    // camera is observing from far away. Never retain an entity pointer
    // into a callback that can reallocate scene objects.
    Vec3f focus{};
    if(valid_pos(p)) { focus=*p; tick.deferPhysics=true; }
    else if(tick.view.valid) { focus=tick.view.pos; tick.deferPhysics=true; }
    // Never mass-admit physical cars before the first valid reference.
    if(!tick.deferPhysics) maxLive=0;
    tick.remaining=maxLive>live?maxLive-live:0;
    auto& block=*((uint8_t*)tm+0x47);
    const uint8_t savedBlock=block;
    if(!tick.remaining) block=1;
    trafficTick=&tick;
    orig_TrafficUpdate(tm);
    trafficTick=nullptr;
    block=savedBlock;

    unsigned ncand=0,phys=0;
    // Merge the origin-unblock sweep with the post-acquisition walk.
    // UpdateNode reads +57 on the next path step (list node +67).
    pbeg=at<void**>(tm,0x28);
    pend=at<void**>(tm,0x30);
    if(pbeg && pend>pbeg && pend-pbeg<=256) for(auto** it=pbeg;it<pend;it++) {
        char* path=(char*)*it;
        if(!path) continue;
        char* head=path+0x198;
        unsigned guard=0;
        for(char* cur=at<char*>(path,0x1a0);cur && cur!=head && guard++<TRAF_NODE_CAP;
            cur=at<char*>(cur,8)) {
            if(at<float>(cur,0x78)<1.f) cur[0x67]=0;
            void* slot=at<void*>(cur,0x10);
            void* car=slot?at<void*>(slot,0):nullptr;
            if(!a8car::traffic_vptr(car)) continue;
            bool active=at<uint8_t>(car,0xf4)!=0;
            if(!tick.deferPhysics || at<uint8_t>(car,0xf2)) { phys+=active; continue; }
            if(ncand>=cap) continue;
            auto pos=at<Vec3f>(cur,0x20);
            trafCandidates[ncand++]={car,cur,valid_pos(&pos)?distance2(pos,focus):1e30f,active,false};
        }
    }
    const float wake=float(ec.traffic_wake_dist_m),sleep=wake+17.f;
    choose_traffic(trafCandidates,ncand,maxPhys>phys?maxPhys-phys:0,wake*wake,sleep*sleep);
    auto setPhys=(FnTrafficSpawnPhys)(g_base+OFF_TRAFFIC_CAR_SET_PHYS);
    // Release before waking replacements. Wrecks retain native ownership.
    for(unsigned i=0;i<ncand;i++) {
        auto& c=trafCandidates[i];
        if(c.physical && !c.selected) setPhys(c.car,false);
    }
    for(unsigned i=0;i<ncand;i++) {
        auto& c=trafCandidates[i];
        if(!c.selected) continue;
        if(!c.physical) { setPhys(c.car,true); c.node[0x40]=1; }
        phys+=at<uint8_t>(c.car,0xf4)!=0;
    }
    fbeg=at<void**>(tm,8);
    fend=at<void**>(tm,0x10);
    g_last_traf_live=fbeg && fend>=fbeg && size_t(fend-fbeg)<=cap ? cap-unsigned(fend-fbeg) : live;
    g_last_traf_phys=int(phys);
    g_last_traf_cap=int(cap);
    g_traffic_update_us+=mono_us()-ts;
    ++g_traffic_updates;
    const uint64_t now=ts/1000;
    if(!g_traffic_report_ms || now-g_traffic_report_ms>=3000) {
        auto& tr=a8car::trafficTrace;
        ENG_DIAG("TrafficGate hook=%d quick=%d target=%d go=%d sp=%d gpu=%d pipeline=%d nodeOp=%d render(calls/idle/off/finished/vptr/noModel)=%u/%u/%u/%u/%u/%u budget=%u/%u",
            g_traffic_hooked,g_active_quickrace,g_race_cfg.traffic,g_traffic_started,
            a8cheat::is_singleplayer_allowed(),ec.gpu_instancing,a8car::enabled,
            at<unsigned>((void*)g_base,0x1bbc5fc)==0xd10183ffu,
            tr.calls,tr.idle,tr.disabled,tr.finished,tr.wrongVT,tr.noModel,maxLive,maxPhys);
        tr={};
        g_traffic_report_ms=now;
    }
    if(!large) {
        ++g_traf_tele_frames;
        if(!g_traf_tele_ms) g_traf_tele_ms=now;
        else if(now-g_traf_tele_ms>=3000) {
            ENG_DIAG("TrafficPerf: simHz=%.1f traf=%d(phys=%d)/%d probes(push=%u pop=%u) updateMs=%.3f rss=%dMB",
                g_traf_tele_frames*1000./(now-g_traf_tele_ms),g_last_traf_live,g_last_traf_phys,g_last_traf_cap,
                g_traf_push,g_traf_pop,g_traffic_update_us*.001/g_traffic_updates,read_rss_mb());
            g_traf_tele_ms=now;
            g_traf_tele_frames=g_traffic_updates=0;
            g_traffic_update_us=0;
        }
    }
}

static void hook_TrafficGenAll(void* tm) {
    if (!tm || !orig_TrafficGenAll) return;
    if (!g_active_quickrace || g_race_cfg.traffic <= 0 || *(uint8_t*)((char*)tm + 0x45) != 0) {
        orig_TrafficGenAll(tm);
        return;
    }

    void** beg = *(void***)((char*)tm + 0x28);
    void** end = *(void***)((char*)tm + 0x30);
    if (!beg || end <= beg) {
        orig_TrafficGenAll(tm);
        return;
    }

    size_t npaths = (size_t)(end - beg);
    if (npaths > 256) npaths = 256;

    double total_len = 0.0;
    float saved_spacing[256];
    for (size_t i = 0; i < npaths; ++i) {
        char* path = (char*)beg[i];
        saved_spacing[i] = 0.0f;
        if (!path) continue;
        float len = *(float*)(path + 0xcc);
        saved_spacing[i] = *(float*)(path + 0xbc);
        if (isfinite(len) && len > 1.0f) total_len += (double)len;
    }

    if (total_len <= 1.0) {
        orig_TrafficGenAll(tm);
        return;
    }

    const EngineConfig ec_gen = ecfg_snapshot();
    const int density_pct = ec_gen.traffic_density_pct;
    const bool multilane  = (ec_gen.traffic_multilane != 0);
    const double eff_target = fmax((double)g_race_cfg.traffic * (double)density_pct / 100.0, 1.0);
    float desired_step = (float)(total_len / eff_target);

    // Default (100% density and traffic <= 2048) preserves the current organic spacing feel.
    // Higher/lower density or >2048 traffic with 5-lane spread uses exact spline step override
    // (guarded >= 1.8m and <= 12000 total nodes within TRAF_NODE_CAP=16384) so 5 lanes pack tightly
    // while keeping >= 9m per-lane spacing. Single-lane keeps vanilla (car_length + gap >= 0).
    float min_gap = 0.0f;
    float cap_gap = (float)(total_len / 12000.0) - 4.8f;
    if (cap_gap > min_gap) min_gap = cap_gap;
    float target_gap = desired_step - 4.8f;
    if (target_gap < min_gap) target_gap = min_gap;

    float fixed_step = 0.0f;
    if (g_traf_gen_step_patched && multilane && (density_pct != 100 || g_race_cfg.traffic > 2048)) {
        float min_step = fmaxf(1.8f, (float)(total_len / 12000.0));
        fixed_step = fmaxf(desired_step, min_step);
        uint32_t bits = 0u;
        memcpy(&bits, &fixed_step, sizeof(bits));
        g_traf_gen_step_bits = bits;
    } else {
        g_traf_gen_step_bits = 0u;
    }

    float saved_scale = *(float*)((char*)tm + 0x40);
    *(float*)((char*)tm + 0x40) = 1.0f;
    for (size_t i = 0; i < npaths; ++i) {
        char* path = (char*)beg[i];
        if (path) *(float*)(path + 0xbc) = target_gap;
    }

    orig_TrafficGenAll(tm);
    g_traf_gen_step_bits = 0u;

    *(float*)((char*)tm + 0x40) = saved_scale;
    reset_traffic_state();
    size_t total_nodes = 0;
    for (size_t i = 0; i < npaths; ++i) {
        char* path = (char*)beg[i];
        if (!path) continue;
        *(float*)(path + 0xbc) = saved_spacing[i];
        total_nodes += *(size_t*)(path + 0x1a8);
        // Pre-register every generated heap TrafficNode payload sequentially so adjacent
        // cars along each spline receive maximally separated alternating lanes (0,3,1,4,2).
        char* head = path + 0x198;
        char* cur  = *(char**)(path + 0x1a0);
        int guard = 0;
        while (cur && cur != head && guard < (int)TRAF_NODE_CAP) {
            ++guard;
            traffic_node_state(cur + 0x10, true);
            cur = *(char**)(cur + 0x08);
        }
    }
    ENG_DIAG("TrafficGen target=%d dens=%d%% paths=%zu totalLen=%.0fm step=%.2fm fixed=%.2fm gap=%.2fm nodes=%zu pool=%u lanes=%u",
             g_race_cfg.traffic, density_pct, npaths, total_len, desired_step, fixed_step, target_gap, total_nodes,
             *(uint32_t*)tm, g_traf_node_seq);
}

// ============================================================================
// Binary Patches: Bullet Pool (16384) & AI Names Pool OOB Fix
// ============================================================================
static bool patch_bullet_pool_size(uintptr_t base) {
    auto* info = (uint32_t*)(base + OFF_BULLET_CTOR_INFO);
    if (info[0] != 512u || info[1] != 512u) {
        ENG_LOGW("Unexpected Bullet pool values: %u, %u", info[0], info[1]);
        return false;
    }
    if (!a8hook::set_rwx(info, 16)) return false;
    info[0] = 16384u;
    info[1] = 16384u;
    ENG_LOGI("Expanded BulletPhysicsWorld manifold/algo pool: 512 -> 16384");
    return true;
}

static bool patch_decal_slot_pool_oob(uintptr_t base) {
    void* site = (void*)(base + OFF_DECAL_POOL_LOOP_BRANCH);
    uint8_t* relay = a8hook::alloc_near_relay((uintptr_t)site, 64);
    if (!relay) return false;

    // At 0x595dcc: w23 is the 0..32 loop counter over kDecalCacheFiles[32] (0x28E7260).
    // (Previously this emitted `cmp w20, #32`, comparing a heap pointer >= 32 and breaking
    // out on iteration 0 so EVERY decal in garage & races collided on slot #0!)
    uint8_t* p = relay;
    a8hook::emit32(p, 0xb40000e0u); // cbz x0, +28 (done)
    a8hook::emit32(p, 0x710082ffu); // cmp w23, #32
    a8hook::emit32(p, 0x540000a2u); // b.hs +20 (done)
    a8hook::emit_abs_jump(p, base + OFF_DECAL_POOL_LOOP_START);
    a8hook::emit_abs_jump(p, base + OFF_DECAL_POOL_LOOP_DONE);
    __builtin___clear_cache((char*)relay, (char*)p);

    int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)site;
    uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
    return a8hook::patch_insn32(site, 0x14000000u | imm26);
}

extern "C" __attribute__((visibility("hidden"), used)) void* a8eng_orig_ai_name_pop = nullptr;

extern "C" __attribute__((visibility("hidden"), used)) void a8eng_refill_ai_names(void* pool) {
    if (!pool || !g_base) return;
    auto* vec = (uintptr_t*)pool;
    if (vec[0] != vec[1]) return;
    // Vanilla AiNamePool (0x28c5078) only holds 53 entries and erases each on pop; once
    // exhausted, 0x468f60 returns an empty name without writing emblemId, leaving every
    // remaining AI with a blank nickname and the last popped AI's stale stack emblemId.
    ((void(*)(void*))(g_base + OFF_AI_NAME_POPULATE))(pool);
    uint32_t wave = ++g_ai_name_refill_wave;
    struct AiProfileEntry { void* name_str; int32_t emblem; int32_t pad; };
    auto* beg = (AiProfileEntry*)vec[0];
    auto* end = (AiProfileEntry*)vec[1];
    if (beg && end > beg && (uintptr_t)(end - beg) <= 256u) {
        // Rotate the 2-bit palette bits across waves so all 96 native emblems (0..95)
        // are distributed instead of repeating only the 24 default emblems.
        for (AiProfileEntry* it = beg; it < end; ++it) {
            int32_t e = it->emblem;
            if (e >= 0 && e < 96) {
                it->emblem = (e & ~3) | ((e + (int32_t)wave) & 3);
            }
        }
    }
    if (wave == 1u) {
        ENG_DIAG("AiNamePool refilled (wave=1 entries=%zu)",
                 (beg && end > beg) ? (size_t)(end - beg) : 0u);
    }
}

extern "C" __attribute__((visibility("hidden"), naked, used)) void a8eng_hook_ai_name_pop() {
    asm volatile(
        "cbz x0, 1f\n"
        "ldp x9, x10, [x0]\n"
        "cmp x9, x10\n"
        "b.ne 1f\n"
        "stp x0, x1, [sp, #-32]!\n"
        "stp x8, x30, [sp, #16]\n"
        "bl a8eng_refill_ai_names\n"
        "ldp x8, x30, [sp, #16]\n"
        "ldp x0, x1, [sp], #32\n"
        "1:\n"
        "adrp x16, a8eng_orig_ai_name_pop\n"
        "ldr x16, [x16, :lo12:a8eng_orig_ai_name_pop]\n"
        "br x16\n"
    );
}

// ============================================================================
// Master Installer
// ============================================================================
struct EngineHookStatus {
    bool pool       = false;
    bool aiNames    = false;
    bool createAI   = false;
    bool shutdown   = false;
    bool remRacer   = false;
    bool addInt     = false;
    bool remInt     = false;
    bool pFin       = false;
    bool hudText    = false;
    bool aiUpdate   = false;
    bool railHook   = false;
    bool railStub   = false;
    bool scheduler  = false;
    bool frustum    = false;
    bool carRender  = false;
    bool carLod     = false;
    bool carXform   = false;
    bool wheels = false, setup = false, guard = false, bike = false;
    bool dirThrot   = false;
    bool elimMs     = false;
    bool traffic    = false;
    bool hudFix     = false;
    bool blinkCap   = false;
};

static EngineHookStatus install_all(uintptr_t base) {
    g_base = base;
    reset_race_state();

    EngineHookStatus st{};
    st.pool      = patch_bullet_pool_size(base);
    st.aiNames   = patch_decal_slot_pool_oob(base);
    bool aiProfile = (*(uint32_t*)(base + OFF_AI_NAME_POP) == 0xf81d0ff6u) &&
        a8hook::install_hook((void*)(base + OFF_AI_NAME_POP),
                             (void*)a8eng_hook_ai_name_pop, &a8eng_orig_ai_name_pop);
    st.createAI  = a8hook::install_hook((void*)(base + OFF_RACESETUP_CREATE_AI),
                                        (void*)hook_CreateAIRacer, (void**)&orig_CreateAIRacer);
    bool aiPoolPop = a8hook::install_hook((void*)(base + OFF_AI_POOL_POPULATE),
                                          (void*)hook_AiPoolPopulate, (void**)&orig_AiPoolPopulate);
    ENG_LOGI("AiVehiclePool::Populate hook=%d", (int)aiPoolPop);
    bool soundBank = a8hook::install_hook((void*)(base + OFF_VIS_SOUND_BANK),
                                          (void*)hook_VisSoundBank, (void**)&orig_VisSoundBank);
    bool setDecal = a8hook::install_hook((void*)(base + OFF_CAR_VIS_SET_DECAL),
                                         (void*)hook_CarVisSetDecal, (void**)&orig_CarVisSetDecal);
    st.shutdown  = a8hook::install_hook((void*)(base + OFF_RACESETUP_SHUTDOWN),
                                        (void*)hook_Shutdown, (void**)&orig_Shutdown);
    if (*(uintptr_t*)(base + OFF_RACESETUP_SP_VT + 0x50) == base + 0x00aff544) {
        a8hook::patch_vtable_slot(base + OFF_RACESETUP_SP_VT, 0x50,
                                  (void*)hook_RaceSetupRelease, (void**)&orig_RaceSetupRelease);
    }
    st.remRacer  = a8hook::install_hook((void*)(base + OFF_GAMEMODE_REMOVE_RACER),
                                        (void*)hook_RemoveRacer, (void**)&orig_RemoveRacer);
    st.addInt    = a8hook::install_hook((void*)(base + OFF_AIDIR_ADD_INTERACT),
                                        (void*)hook_AddRacerForInteraction, (void**)&orig_AddInteract);
    st.remInt    = a8hook::install_hook((void*)(base + OFF_AIDIR_REM_INTERACT),
                                        (void*)hook_RemoveRacerForInteraction, (void**)&orig_RemInteract);
    st.pFin      = a8hook::install_hook((void*)(base + OFF_AIDIR_SET_PLAYER_FIN),
                                        (void*)hook_SetPlayerFinished, (void**)&orig_SetPlayerFin);
    bool ready = *(uint32_t*)(base + 0xa63a8c) == 0x3940872au &&
        a8hook::install_mid(base + 0xa63a8c, a8_hud_ready, a8_hud_ready_end,
                            (uintptr_t)a8hud::draw_ready, base + 0xa63a90);
    bool widget_ok = *(uint32_t*)(base + 0xa6c228) == 0x9400001cu &&
        a8hook::install_short_call((void*)(base + 0xa6c228), (void*)timed_widget, (void**)&a8hud::build_widget);
    a8hud::can_defer = ready && widget_ok && a8hud::orig_UpdateHudVis && a8hud::orig_DrawFlying;
    bool tex_primary = a8hook::guard_texture_size(base, 0x1c45360, (uintptr_t)log_missing_size);
    bool tex_secondary = a8hook::guard_texture_size(base, 0x1c453f4, (uintptr_t)log_missing_size);
    bool loadProf = a8hook::install_hook((void*)(base + OFF_GSLOADING_UPDATE),
                                         (void*)hook_GSLoadingUpdate, (void**)&orig_GSLoadingUpdate);
    bool decalPump = *(uint32_t*)(base + OFF_GSLOADING_DECAL_CALL) == 0x97e1ed82u &&
        a8hook::install_short_call((void*)(base + OFF_GSLOADING_DECAL_CALL),
                                   (void*)hook_LoadingDecalStep, (void**)&orig_DecalStep);
    ENG_LOGI("HUD lazy=%d widgetTimer=%d texGuards=%d/%d loadProf=%d decalPump=%d setDecal=%d",
             a8hud::can_defer, widget_ok, tex_primary, tex_secondary, loadProf, decalPump, setDecal);
    st.hudText   = a8hook::install_hook((void*)(base + OFF_GMR_UPDATE_HUD_TEXT),
                                        (void*)hook_UpdateFlyingHUDText, (void**)&orig_UpdateHudText);
    bool vehPhys = a8hook::install_hook((void*)(base + OFF_VEH_SET_PHYSICS),
                                        (void*)hook_VehSetPhys, (void**)&orig_VehSetPhys);
    bool vehRail = a8hook::install_hook((void*)(base + OFF_VEH_SET_RAIL_PHYSICS),
                                        (void*)hook_VehSetRailPhys, (void**)&orig_VehSetRailPhys);
    ENG_LOGI("Bullet rail-detach hooks vehPhys=%d vehRail=%d", vehPhys, vehRail);
    st.aiUpdate  = a8hook::install_hook((void*)(base + OFF_AICTRL_UPDATE),
                                        (void*)hook_AiCtrlUpdate, (void**)&orig_AiCtrlUpdate);
    st.railHook  = a8hook::install_hook((void*)(base + OFF_AICTRL_UPDATE_RAIL),
                                        (void*)hook_UpdateRailMode, (void**)&orig_UpdateRailMode);
    bool routeOk = a8hook::install_hook((void*)(base + OFF_AICTRL_UPDATE_ROUTE),
                                        (void*)hook_UpdateRoute, (void**)&orig_UpdateRoute);
    st.railStub  = install_rail_decision_stub(base);
    ENG_LOGI("AI fork/smooth hooks route=%d railStub=%d", (int)routeOk, (int)st.railStub);
    st.scheduler = a8hook::install_hook((void*)(base + OFF_GAMEMODE_UPDATE),
                                        (void*)hook_GameModeUpdate, (void**)&orig_GameModeUpdate);
    bool ovtkOk  = a8hook::install_hook((void*)(base + OFF_GAMEMODE_CHECK_OVERTAKE),
                                        (void*)hook_CheckCloseOvertake, (void**)&orig_CheckCloseOvertake);
    bool lapOk   = a8hook::install_hook((void*)(base + OFF_GAMEMODE_LAP_CHECK),
                                        (void*)hook_LapCheck, (void**)&orig_LapCheck);
    bool gm2e8Ok = a8hook::install_hook((void*)(base + OFF_GAMEMODE_SLOT_2E8),
                                        (void*)hook_GmSlot2e8, (void**)&orig_GmSlot2e8);
    bool gmHead  = (*(uint32_t*)(base + OFF_GM_LOOP_AI_HEAD) == 0xf9400337u) &&
        a8hook::install_mid(base + OFF_GM_LOOP_AI_HEAD, a8_gm_head, a8_gm_head_end,
                            (uintptr_t)gm_loop_head_decide, 0);
    bool gmTail  = (*(uint32_t*)(base + OFF_GM_LOOP_AI_TAIL) == 0xf9400268u) &&
        a8hook::install_mid(base + OFF_GM_LOOP_AI_TAIL, a8_gm_tail, a8_gm_tail_end,
                            (uintptr_t)gm_ai_tail_decide, 0);
    ENG_LOGI("Route1 gmHead=%d gmTail=%d", (int)gmHead, (int)gmTail);
    const uint32_t rankSite[]={0xf9400268,0xaa1303e0,0xf9404108,0xd63f0100};
    bool rankFast=memcmp((void*)(base+0xa67974),rankSite,sizeof(rankSite))==0 &&
        *(uint32_t*)(base+0xa67814)==0xb9401008u &&
        *(uint32_t*)(base+0xa5d0ec)==0x91054000u &&
        a8hook::install_short_call((void*)(base+0xa67980),(void*)focus_rank_relay);
    ENG_LOGI("GMR focus rank fast=%d",(int)rankFast);
    bool gmrUpd  = a8hook::install_hook((void*)(base + OFF_GMR_UPDATE),
                                        (void*)hook_GmrUpdate, (void**)&orig_GmrUpdate);
    bool gmrCnt  = a8hook::install_hook((void*)(base + OFF_GMR_COUNT_ACTIVE),
                                        (void*)hook_GmrCountActive, (void**)&orig_GmrCountActive);

    // Only the game's import. a8car resolves the GLES entry directly.
    auto imported=*(FnGlShaderSource*)(base+OFF_GOT_GL_SHADER_SOURCE);
    if(imported!=hook_glShaderSource) orig_glShaderSource=imported;
    void* prevSource=nullptr;
    bool mapHook=orig_glShaderSource && (imported==hook_glShaderSource ||
        a8hook::patch_vtable_slot(base+OFF_GOT_GL_SHADER_SOURCE,0,(void*)hook_glShaderSource,&prevSource));
    ENG_DIAG("MinimapShader: map-only import=%d",mapHook);
    bool miniCam = *(uint32_t*)(base + OFF_MINIMAP_UPDATE_CAM_CALL) == 0x97ff5563u &&
        a8hook::install_short_call((void*)(base + OFF_MINIMAP_UPDATE_CAM_CALL),
                                   (void*)hook_MinimapUpdateCam, (void**)&orig_MinimapUpdateCam);
    bool miniDot = a8hook::install_hook((void*)(base + OFF_MINIMAP_COLLECT_DOTS),
                                        (void*)hook_MinimapCollectDots, (void**)&orig_MinimapCollectDots);
    bool hudItOk = *(uint32_t*)(base + OFF_GMR_HUDITEMS_CALL) == 0x9400029bu &&
        a8hook::install_short_call((void*)(base + OFF_GMR_HUDITEMS_CALL),
                                   (void*)hook_UpdateFlyingHudItems, (void**)&orig_UpdateFlyingHudItems);
    if (hudItOk && st.hudText && a8hud::orig_UpdateHudVis &&
        *(uint32_t*)(base+0xa68d34)==0x97e72c7eu &&
        *(uint32_t*)(base+0x433f38)==0xa9007c1fu) {
        a8hud::pause_flying = []() -> bool {
            return !g_in_restart && g_race_started && is_large_race() &&
                   (a8fc::is_freecam_enabled() || g_frame_ecfg.hide_game_hud);
        };
    }
    bool tpUpdOk = *(uint32_t*)(base + OFF_TRACKPOS_UPDATE_CALL) == 0x942ae47bu &&
        a8hook::install_short_call((void*)(base + OFF_TRACKPOS_UPDATE_CALL),
                                   (void*)hook_TrackPosUpdate, (void**)&orig_TrackPosUpdate);
    bool tpWwOk  = (*(uint32_t*)(base + OFF_TRACKPOS_WW_CALL) == 0x9400002du) &&
        a8hook::install_short_call((void*)(base + OFF_TRACKPOS_WW_CALL),
                                   (void*)hook_TrackPosWrongWay, (void**)&orig_TrackPosWrongWay);
    bool tpSrtOk=false, tpRank=false;
    if (*(uint32_t*)(base+OFF_TRACKPOS_SORT_CALL)==0x94005655u) {
        orig_TrackPosSort=(FnTrackPosSort)(base+0x14b9bdc);
        tpRank=tpUpdOk && *(uint32_t*)(base+0x14a428c)==0xa9422668u &&
            *(uint32_t*)(base+0x14a42b4)==0xf940050bu &&
            *(uint32_t*)(base+0x14a42fc)==0xb9002d8du &&
            *(uint32_t*)(base+0x14a41ac)==0xa9447bf3u &&
            a8hook::install_mid(base+OFF_TRACKPOS_SORT_CALL,a8_tp_sort,a8_tp_sort_end,
                                (uintptr_t)track_sort_resume,0);
        tpSrtOk=tpRank || a8hook::install_short_call((void*)(base+OFF_TRACKPOS_SORT_CALL),
                                    (void*)hook_TrackPosSort,(void**)&orig_TrackPosSort);
    }
    bool tpSegOk = a8hook::install_hook((void*)(base + OFF_TRACKPOS_UPDATE_SEG),
                                        (void*)hook_TrackPosUpdateSeg, (void**)&orig_TrackPosUpdateSeg);
    const uint32_t tpHead[]={0xf9400280,0xf9400008,0xf9426d08,0xd63f0100,0x37000120};
    bool tpCheck=tpRank && tpWwOk && tpSegOk &&
        memcmp((void*)(base+0x14a4234),tpHead,sizeof(tpHead))==0 &&
        *(uint32_t*)(base+0x14a4264)==0x9400005bu &&
        a8audit::at<uint64_t>((void*)base,0x14df3a4)==0xd65f03c0394a4c00ULL &&
        a8hook::install_short_call((void*)(base+0x14a4240),(void*)tp_check_relay);
    ENG_LOGI("TrackPos fast hooks ww=%d sort=%d seg=%d check=%d rank=%d",
             (int)tpWwOk,(int)tpSrtOk,(int)tpSegOk,(int)tpCheck,(int)tpRank);
    bool pCtrlOk = a8hook::install_hook((void*)(base + OFF_GAMEMODE_PLAYER_CTRL),
                                        (void*)hook_GmPlayerCtrl, (void**)&orig_GmPlayerCtrl);
    bool rivalOk = a8hook::install_hook((void*)(base + OFF_GAMEMODE_RIVAL_FLAG),
                                        (void*)hook_GmRivalFlag, (void**)&orig_GmRivalFlag);
    bool objOk   = a8hook::install_hook((void*)(base + OFF_GAMEMODE_OBJECTIVES),
                                        (void*)hook_GmObjectives, (void**)&orig_GmObjectives);
    bool missOk  = a8hook::install_hook((void*)(base + OFF_GAMEMODE_MISSIONS),
                                        (void*)hook_GmMissions, (void**)&orig_GmMissions);
    ENG_LOGI("GameMode/GMR/TrackPos hooks 2e8=%d gmr=%d cnt=%d mini=%d/%d hudIt=%d tp=%d/%d pCtrl=%d rival=%d obj=%d miss=%d",
             (int)gm2e8Ok, (int)gmrUpd, (int)gmrCnt, (int)miniCam, (int)miniDot, (int)hudItOk, (int)tpUpdOk, (int)tpSegOk,
             (int)pCtrlOk, (int)rivalOk, (int)objOk, (int)missOk);
    st.guard = a8hook::install_hook((void*)(base + OFF_REMOVE_CTRL),
                                    (void*)hook_RemoveInteractionRacer, (void**)&orig_RemoveInteractionRacer);
    st.frustum = a8hook::install_hook((void*)(base + OFF_QUEUE),
                                      (void*)hook_RenderEntityQueue, (void**)&orig_RenderEntityQueue) &&
                 a8hook::install_hook((void*)(base + OFF_GRADE), (void*)hook_Grade, (void**)&orig_Grade);
    bool glUpd  = a8hook::install_hook((void*)(base + OFF_GAMELEVEL_UPDATE),
                                       (void*)hook_GameLevelUpdate, (void**)&orig_GameLevelUpdate);
    bool physSync     = a8hook::patch_vtable_slot(base + OFF_BULLET_WORLD_VT, 0x30,
                                                  (void*)hook_BulletStepSync, (void**)&orig_BulletStepSync);
    bool physAsync    = a8hook::patch_vtable_slot(base + OFF_BULLET_WORLD_VT, 0x38,
                                                  (void*)hook_BulletStepAsync, (void**)&orig_BulletStepAsync);
    bool physSubSync  = a8hook::patch_vtable_slot(base + OFF_BULLET_WORLD_SUB_VT, 0x30,
                                                  (void*)hook_BulletSubStepSync, (void**)&orig_BulletSubStepSync);
    bool physSubAsync = a8hook::patch_vtable_slot(base + OFF_BULLET_WORLD_SUB_VT, 0x38,
                                                  (void*)hook_BulletSubStepAsync, (void**)&orig_BulletSubStepAsync);
    bool glRst  = a8hook::install_hook((void*)(base + OFF_GAMELEVEL_RESTART),
                                       (void*)hook_GameLevelRestart, (void**)&orig_GameLevelRestart);
    bool tkdCrt = a8hook::install_hook((void*)(base + OFF_TKD_CREATE_VICTIMS),
                                       (void*)hook_TakedownCreateVictims, (void**)&orig_TakedownCreateVictims);
    bool tkdLp  = patch_takedown_victim_loop(base);
    bool tkdSpw = a8hook::install_hook((void*)(base + OFF_TKD_SPAWN_VICTIMS),
                                       (void*)hook_TakedownSpawnVictims, (void**)&orig_TakedownSpawnVictims);
    ENG_LOGI("Restart/Takedown/PhysRate hooks glRst=%d physRate=%d/%d/%d/%d tkd(crt=%d loop=%d spawn=%d)",
             (int)glRst, (int)physSync, (int)physAsync, (int)physSubSync, (int)physSubAsync,
             (int)tkdCrt, (int)tkdLp, (int)tkdSpw);
    bool uVis   = *(uint32_t*)(base + 0x9eb0a8) == 0x940000adu &&
        a8hook::install_short_call((void*)(base + 0x9eb0a8), (void*)prof_UpdVis, (void**)&orig_UpdVis);
    bool uF8    = *(uint32_t*)(base + 0x9eb0b8) == 0x94000116u &&
        a8hook::install_short_call((void*)(base + 0x9eb0b8), (void*)prof_UpdF8, (void**)&orig_UpdF8);
    bool uE0    = *(uint32_t*)(base + 0x9eb0c0) == 0x9400015au &&
        a8hook::install_short_call((void*)(base + 0x9eb0c0), (void*)prof_UpdE0, (void**)&orig_UpdE0);
    bool uFx    = *(uint32_t*)(base + 0x9eb158) == 0x9400019eu &&
        a8hook::install_short_call((void*)(base + 0x9eb158), (void*)prof_UpdFx, (void**)&orig_UpdFx);
    bool uPost  = *(uint32_t*)(base + 0x9eb1dc) == 0x940003b3u &&
        a8hook::install_short_call((void*)(base + 0x9eb1dc), (void*)prof_UpdPost, (void**)&orig_UpdPost);
    bool glRend = a8hook::install_hook((void*)(base + OFF_GAMELEVEL_RENDER),
                                       (void*)hook_GameLevelRender, (void**)&orig_GameLevelRender);
    bool road = *(uint32_t*)(base + 0x9ed4a4) == 0x394e1908u &&
        a8hook::install_mid(base + 0x9ed4a4, a8_decide, a8_decide_end, (uintptr_t)road_path, 0);
    bool para = *(uint32_t*)(base + 0x9ef334) == 0x3958c668u &&
        a8hook::install_mid(base + 0x9ef334, a8_decide, a8_decide_end, (uintptr_t)paraboloid_path, 0);
    bool rPass = a8hook::install_hook((void*)(base + OFF_SCENE_RENDER_PASS),
                                      (void*)hook_SceneRenderPass, (void**)&orig_SceneRenderPass);
    bool rpBeg = *(uint32_t*)(base + OFF_SCENE_PASS_BEGIN_CALL) == 0x9400d39bu &&
        a8hook::install_short_call((void*)(base + OFF_SCENE_PASS_BEGIN_CALL),
                                   (void*)hook_ScenePassBegin, (void**)&orig_ScenePassBegin);
    bool rpCul = *(uint32_t*)(base + OFF_SCENE_PASS_CULL_CALL) == 0x94000066u &&
        a8hook::install_short_call((void*)(base + OFF_SCENE_PASS_CULL_CALL),
                                   (void*)hook_ScenePassCull, (void**)&orig_ScenePassCull);
    bool fqSrt = *(uint32_t*)(base + OFF_FLUSH_SORT_CALL) == 0x9400795du &&
        a8hook::install_short_call((void*)(base + OFF_FLUSH_SORT_CALL),
                                   (void*)hook_FlushQueueSort, (void**)&orig_FlushSort);
    // Eliminate cross-core L3 cache-line bouncing (false sharing) on unused debug stats at [0x28c2b98]
    struct NopSite { uint64_t off; uint32_t expected; };
    static constexpr NopSite kPerfCounterNops[] = {
        { 0x01bbc904, 0xb9000d09u }, // Model::UpdateNodeHierarchy
        { 0x01bbc658, 0xb9000909u }, // Node::UpdateWorldMatrix
        { 0x01bbce04, 0xb8286949u }, // Model::RecomputeWorldAABB
        { 0x01bc6318, 0xb900292au }, // Scene::IsCulled
        { 0x01bc64ac, 0xb9001909u }, // Scene::IsCulled (culled cnt)
        { 0x01bb68e4, 0xb900294bu }, // Scene::ScreenSizeCull
        { 0x01bb6924, 0xb9001d09u }, // Scene::ScreenSizeCull (culled cnt)
        { 0x01bb6814, 0xb9002909u }, // Scene::OccluderCull
        { 0x01bc4ae0, 0xb9000509u }, // same 0x28c2b98 stats block +4
    };
    int nops_ok = 0;
    for (const auto& ns : kPerfCounterNops) {
        if (*(uint32_t*)(base + ns.off) == ns.expected &&
            a8hook::patch_insn32((void*)(base + ns.off), 0xD503201Fu)) {
            ++nops_ok;
        }
    }
    ENG_LOGI("MT hooks rpBeg=%d rpCul=%d fqSrt=%d perfNops=%d/9", (int)rpBeg, (int)rpCul, (int)fqSrt, nops_ok);
    bool rFlsh = *(uintptr_t*)(base+OFF_RENDERER_VT+0x158)==base+0x1c007ac &&
        a8hook::patch_vtable_slot(base + OFF_RENDERER_VT, 0x158,
                                           (void*)hook_RendererFlush, (void**)&orig_RendererFlush);
    bool rSubm = (*(uintptr_t*)(base + OFF_RENDERER_VT + 0x150) == base + 0x1c00f9c) &&
        a8hook::patch_vtable_slot(base + OFF_RENDERER_VT, 0x150,
                                  (void*)hook_RendererSubmitMesh, (void**)&orig_RendererSubmitMesh);
    bool mRend = a8hook::install_hook((void*)(base + OFF_MODEL_RENDER),
                                      (void*)hook_ModelRender, (void**)&orig_ModelRender);
    bool dItem = a8hook::install_hook((void*)(base + OFF_RENDERER_DRAW_ITEM),
                                      (void*)hook_DrawRenderItem, (void**)&orig_DrawRenderItem);
    bool dMesh = *(uint32_t*)(base + OFF_DRAW_ITEM_DRAW_CALL) == 0x9400088au &&
        a8hook::install_short_call((void*)(base + OFF_DRAW_ITEM_DRAW_CALL),
                                   (void*)hook_DrawRenderItem_DrawMesh, (void**)&orig_DrawMesh);
    install_update_probes(base);

    ENG_LOGI("GameLevel hooks glUpd=%d(%d/%d/%d/%d/%d) glRend=%d(rp=%d fq=%d) fade(sm=%d mr=%d di=%d dm=%d) road=%d para=%d",
             glUpd, uVis, uF8, uE0, uFx, uPost, glRend, (int)rPass, (int)rFlsh,
             (int)rSubm, (int)mRend, (int)dItem, (int)dMesh, road, para);
    st.carRender = a8hook::install_hook((void*)(base + OFF_CAR_VIS_RENDER),
                                        (void*)hook_CarVisRender, (void**)&orig_CarVisRender);
    bool carLight = a8hook::install_hook((void*)(base + OFF_CAR_VIS_UPDATE_LIGHT),
                                         (void*)hook_CarVisUpdateLight, (void**)&orig_CarVisUpdateLight);
    ENG_LOGI("CarVisual light/material throttle hook=%d", (int)carLight);
    st.carLod    = a8hook::install_hook((void*)(base + OFF_CAR_VIS_UPDATE_LOD),
                                        (void*)hook_CarVisUpdateLod, (void**)&orig_CarVisUpdateLod);
    st.carXform  = a8hook::install_hook((void*)(base + OFF_CAR_VIS_UPDATE_XFORM),
                                        (void*)hook_CarVisXform, (void**)&orig_CarVisXform);
    a8car::install(base,rPass && rFlsh && rSubm && mRend && dItem && dMesh &&
        st.carRender && carLight && st.carLod && st.carXform, rFlsh,
        InstancedCarRenderer::replay_native);
    bool bikeUpd  = a8hook::patch_vtable_slot(base + OFF_BIKE_VT, 0x50,
                                              (void*)hook_BikeVisUpdate, (void**)&orig_BikeVisUpdate);
    bool bikePost = a8hook::patch_vtable_slot(base + OFF_BIKE_VT, 0x58,
                                              (void*)hook_BikeVisUpdatePost, (void**)&orig_BikeVisUpdatePost);
    st.bike = a8hook::patch_vtable_slot(base + OFF_BIKE_VT, 0x70,
                                        (void*)hook_BikeVisRender, (void**)&orig_BikeVisRender);
    ENG_LOGI("BikeVisual hooks upd=%d post=%d rend=%d", (int)bikeUpd, (int)bikePost, (int)st.bike);
    bool boostFx = a8hook::install_hook((void*)(base + OFF_CAR_VIS_BOOST_FX),
                                        (void*)hook_CarVisBoostFx, (void**)&orig_CarVisBoostFx);
    st.wheels = a8hook::install_hook((void*)(base + OFF_VISUAL),
                                     (void*)hook_VisualUpdate, (void**)&orig_VisualUpdate) &&
                a8hook::patch_vtable_slot(base + OFF_WHEEL_VT, 0x18,
                                          (void*)hook_WheelUpdate, (void**)&orig_WheelUpdate) &&
                boostFx;
    a8hook::install_hook((void*)(base + OFF_NITRO_FX_RENDER),
                         (void*)hook_NitroFxRender, (void**)&orig_NitroFxRender);
    a8hook::install_hook((void*)(base + OFF_EXHAUST_FX_RENDER),
                         (void*)hook_ExhaustFxRender, (void**)&orig_ExhaustFxRender);
    a8hook::install_hook((void*)(base + OFF_CAR_LIGHTS_RENDER),
                         (void*)hook_CarLightsRender, (void**)&orig_CarLightsRender);
    a8hook::install_hook((void*)(base + OFF_RACER_STATS_UPDATE),
                         (void*)hook_RacerStatsUpdate, (void**)&orig_RacerStatsUpdate);
    st.setup = a8hook::install_hook((void*)(base + OFF_SETUP_INIT),
                                    (void*)hook_SetupRaceInit, (void**)&orig_SetupRaceInit) &&
               a8hook::install_hook((void*)(base + OFF_RESTART),
                                    (void*)hook_RaceSetupSP_Restart, (void**)&orig_RaceSetupSP_Restart);

    bool dNorm = a8hook::patch_vtable_slot(base + OFF_AIDIR_NORM_VT, 0x30,
                                           (void*)hook_AiDirNormUpdate, (void**)&orig_AiDirNormUpdate);
    bool dElim = a8hook::patch_vtable_slot(base + OFF_AIDIR_ELIM_VT, 0x30,
                                           (void*)hook_AiDirElimUpdate, (void**)&orig_AiDirElimUpdate);
    bool dInf  = a8hook::patch_vtable_slot(base + OFF_AIDIR_INF_VT, 0x30,
                                           (void*)hook_AiDirInfUpdate, (void**)&orig_AiDirInfUpdate);
    bool dTkd  = a8hook::patch_vtable_slot(base + OFF_AIDIR_TKD_VT, 0x30,
                                           (void*)hook_AiDirTkdUpdate, (void**)&orig_AiDirTkdUpdate);
    st.dirThrot  = dNorm && dElim && dInf && dTkd;

    bool infGrid = *(uint32_t*)(base + OFF_INFECT_SPREAD_SITE) == 0xa94bde76u &&
        a8hook::install_mid(base + OFF_INFECT_SPREAD_SITE, a8_infect_spread, a8_infect_spread_end,
                            (uintptr_t)a8eng_infect_spread, base + OFF_INFECT_SPREAD_RESUME);
    bool seed = *(uint32_t*)(base + 0xa51f38) == 0x3945e269u &&
        a8hook::install_mid(base + 0xa51f38, a8_decide, a8_decide_end, (uintptr_t)infection_seed_path, 0);
    bool paint = *(uint32_t*)(base + 0x4409c0) == 0xd63f0100u &&
        a8hook::install_short_call((void*)(base + 0x4409c0), (void*)show_infection);
    bool paintCure = *(uint32_t*)(base + 0x440a08) == 0xd63f0100u &&
        a8hook::install_short_call((void*)(base + 0x440a08), (void*)keep_infection_visual);
    bool visPost = a8hook::install_hook((void*)(base + OFF_CAR_VIS_UPDATE_POST),
                                        (void*)hook_CarVisUpdatePost, (void**)&orig_CarVisUpdatePost);
    bool carSetDef = a8hook::install_hook((void*)(base + OFF_CAR_VIS_SET_DEF),
                                          (void*)hook_CarVisSetDef, (void**)&orig_CarVisSetDef);
    bool bikeSetDef = a8hook::install_hook((void*)(base + OFF_BIKE_VIS_SET_DEF),
                                           (void*)hook_BikeVisSetDef, (void**)&orig_BikeVisSetDef);
    bool overload = a8hook::install_short_call((void*)(base + 0xa521e8), (void*)infection_wreck);
    bool eliminate = a8hook::install_short_call((void*)(base + 0xa523a4), (void*)infection_wreck);
    ENG_LOGI("soundBank=%d infection seed=%d paint=%d/%d visPost=%d setDef=%d/%d overload=%d eliminate=%d",
             soundBank, seed, paint, paintCure, visPost, carSetDef, bikeSetDef, overload, eliminate);

    st.elimMs    = a8hook::install_short_replace((void*)(base + OFF_RACE_GET_ELIM_INT_MS),
                                                 (void*)repl_GetElimIntervalMs);
    bool elimRacer = a8hook::install_hook((void*)(base + OFF_ELIM_ELIMINATE_RACER),
                                          (void*)hook_EliminateRacer, (void**)&orig_EliminateRacer);
    ENG_LOGI("Elimination ghost-wreck fix elimRacer=%d", (int)elimRacer);
    ENG_LOGI("AiNamePool auto-refill hook aiProfile=%d", (int)aiProfile);
    // Expand only after checking both native call sites, the Bullet pool
    // and the manager update hook. A mismatch keeps the original capacity.
    bool tGen    = *(uint32_t*)(base + OFF_TRAFFIC_GEN_CALL) == 0x9426a009u &&
        a8hook::install_short_call((void*)(base + OFF_TRAFFIC_GEN_CALL),
                                   (void*)hook_TrafficGenAll, (void**)&orig_TrafficGenAll);
    bool tUpd    = a8hook::install_hook((void*)(base + OFF_TRAFFIC_UPDATE),
                                        (void*)hook_TrafficUpdate, (void**)&orig_TrafficUpdate);
    bool tNode   = a8hook::install_hook((void*)(base + OFF_TRAFFIC_UPDATE_NODE),
                                        (void*)hook_TrafficUpdateNode, (void**)&orig_TrafficUpdateNode);
    constexpr auto tSlot=a8car::TrafficRenderSlot;
    auto tWord=[base](unsigned off){ return a8audit::at<unsigned>((void*)base,off); };
    bool tRend   = tWord(0x6188bc)==0x91004109u && tWord(0x6188c0)==0xf9000269u &&
        tWord(0x620054)==0xf9408108u && tWord(0x61b524)==0xf9416a61u &&
        *(uintptr_t*)(base+OFF_TRAFFIC_CAR_VT+tSlot)==base+OFF_TRAFFIC_CAR_RENDER &&
        a8hook::patch_vtable_slot(base+OFF_TRAFFIC_CAR_VT,tSlot,
                                  (void*)hook_TrafficCarRender,(void**)&orig_TrafficCarRender) &&
        *(uintptr_t*)(base+OFF_TRAFFIC_CAR_VT+tSlot)==uintptr_t(hook_TrafficCarRender);
    g_traffic_hooked=tRend;
    bool tAcquire=tUpd && tWord(0x14a5964)==0x39411e69u && tWord(0x14a58f8)==0x97fffe90u &&
        a8hook::install_short_call((void*)(base+0x14a58f8),(void*)hook_TrafficAcquire,
                                   (void**)&orig_TrafficAcquire);
    bool tPhys=tAcquire && tWord(0x14a550c)==0x320003e1u && tWord(0x14a5518)==0x97c5dc15u &&
        tWord(0x61c56c)==0x36000041u && tWord(0x61c570)==0x17fffcc3u &&
        tWord(0x61c574)==0x17fffc2eu &&
        a8hook::install_short_call((void*)(base+0x14a5518),(void*)hook_TrafficSpawnPhys,
                                   (void**)&orig_TrafficSpawnPhys);
    bool tClose  = (*(uint32_t*)(base + OFF_TRAFFIC_TOO_CLOSE_CALL) == 0x9400005cu) &&
        a8hook::install_short_call((void*)(base + OFF_TRAFFIC_TOO_CLOSE_CALL),
                                   (void*)hook_TrafficTooClose, (void**)&orig_TrafficTooClose);
    bool tVis    = a8hook::install_hook((void*)(base + OFF_TRAFFIC_NODE_VIS),
                                        (void*)hook_TrafficNodeVis, (void**)&orig_TrafficNodeVis);
    bool obsRend = (*(uintptr_t*)(base + OFF_OBSTACLE_RENDER_VSLOT) == base + OFF_OBSTACLE_RENDER_FN) &&
        a8hook::patch_vtable_slot(base + OFF_OBSTACLE_RENDER_VSLOT, 0,
                                  (void*)hook_ObstacleRender, (void**)&orig_ObstacleRender);
    bool tStep = patch_traffic_gen_step(base);
    bool tPool=st.pool && tPhys && tGen && tNode && tVis && tClose && tRend && patch_traffic_pool_size(base);
    ENG_LOGI("TrafficGen fixed-step relay tStep=%d", (int)tStep);
    ENG_LOGI("Traffic hooks pool2048=%d acquire=%d spawnPhys=%d render=%d tooClose=%d nodeVis=%d obsRend=%d",
             tPool,tAcquire,tPhys,tRend,tClose,tVis,obsRend);
    st.traffic=tPool;
    st.hudFix    = a8hook::install_hook((void*)(base + OFF_INGAME_HUD_UPDATE),
                                        (void*)hook_InGameHUDUpdate, (void**)&orig_InGameHUDUpdate);
    st.blinkCap  = a8hook::install_short_replace((void*)(base + OFF_CAR_VIS_SHOULD_BLINK),
                                                 (void*)repl_ShouldBlinkHide);

    ENG_LOGI("Engine ovtk=%d lap=%d setup=%d guard=%d bike=%d wheels=%d dir=%d infGrid=%d glRend=%d elim=%d traffic=%d(%d/%d/%d/%d/%d) "
             "hud=%d queue=%d render=%d xform=%d lod=%d rail=%d/%d playerFin=%d hudFix=%d blinkCap=%d",
             ovtkOk, lapOk, st.setup, st.guard, st.bike, st.wheels, st.dirThrot, infGrid, glRend, st.elimMs,
             st.traffic, tPool, tGen, tUpd, tNode, (int)tRend, st.hudText, st.frustum, st.carRender, st.carXform, st.carLod,
             st.railHook, st.railStub, st.pFin, st.hudFix, st.blinkCap);
    return st;
}

} // namespace a8eng
