#pragma once
// A8++ v4.0.0 ARM64 Time Freeze, Free Camera, Autopilot, Cinema Mode, Clean Filters & Hide HUD Engine
// - Time Freeze pauses GameLevel::Update while keeping GameLevel::Render at full 60 FPS.
// - Free Camera overrides ALL active jet::Camera instances (level+0xB0, Renderer::GetCamera(),
//   Scene+0x328, GlobalScene+0x328), locks clean FOV & generous far plane (8000m), unlocks ALL
//   high-detail VisibilityZone track chunks while hiding duplicate distant low-poly proxy shells
//   (_LOW / _LOD / _FAR / _fake) to prevent double-LOD Z-fighting, disables PVS cell holes, and
//   uses smart camera-driven rendering (FreeCam frustum culling ON, street occluders OFF,
//   large track/building geometry & vehicles never distance/screen-culled, tiny distant props
//   screen-size culled, and native camera-driven LOD protected from ShadowMap/Reflection passes)
//   so high-altitude full-track panoramas stay complete, clean AND smooth!
// - Clean Free Cam Filters ([72] freecam_clean_filters, default ON): suppresses ALL transient
//   gameplay lens filters (LUT layers 1=NITRO, 2=TAKEDOWN, 3=WRECK, 6=INFECTED; WreckFX
//   Mat_postfx_wreck; PostFX DoF, isoBlur, radialBlur/nitro blur, droplets distortion, screenOil)
//   while preserving Layer 0 (AMBIENT: track base & zone/tunnel environmental LUTs), tone mapping,
//   lightshafts, SSAO, fog & GI area color.
// - Autopilot reuses vanilla GameModeBase::SetAutoPilotModeEnabled (vt+0x198 -> gm+0x148 -> 0x5508f4).
// - Cinema Mode activates track's pre-loaded dynamic EndRaceCameras (FollowCamera & FixedCamera)
//   on CameraSystem layer 2 and cycles shots smoothly even before crossing the finish line.
// - Hide Game HUD hooks InGameHUD::Render (0x00a2dfe0) for [70] hide_game_hud, preserving GS_Pause.

#include <android/log.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "arm64_hook.h"
#include "a8pp_config.h"

#define FC_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_FC", __VA_ARGS__)
#define FC_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_FC", __VA_ARGS__)

namespace a8fc {

// Verified libmyAndroid.so (A8++ v4.0.0 arm64-v8a) offsets
static constexpr uint64_t OFF_CAMERA_UPDATE_MATS       = 0x01baf924; // jet::Camera::UpdateMatricesAndFrustum(cam)
static constexpr uint64_t OFF_GAMELEVEL_FRUSTUM        = 0x009eb35c; // GameLevel::UpdateFrustumVisibility(level)
static constexpr uint64_t OFF_GAMELEVEL_SET_ENDRACE    = 0x009f54ec; // GameLevel::SetEndRaceCameraTarget(level, racer)
static constexpr uint64_t OFF_ENDRACE_SET_TARGET       = 0x005bb4e4; // EndRaceCameraManager::SetTarget(mgr, racer)
static constexpr uint64_t OFF_CAMSYS_SET_LAYER_TARGET  = 0x0048d9a4; // CameraSystem::SetLayerTarget(camSys, layer, camCtrl, blend)
static constexpr uint64_t OFF_CAMSYS_SET_LAYER_ENABLED = 0x0048d89c; // CameraSystem::SetLayerEnabled(camSys, layer, en, blend)
static constexpr uint64_t OFF_GLOBAL_RENDERER_PP       = 0x028c1cd0; // Renderer**
static constexpr uint64_t OFF_GLOBAL_SCENE_PTR         = 0x029107a8; // Active jet::Scene* (used by Model::UpdateLOD)
static constexpr uint64_t OFF_GLOBAL_WORLD             = 0x028e3250; // World* (holds EntityGroups for VisibilityZones)
static constexpr uint64_t OFF_GLOBAL_PHYS_MGR          = 0x028e32b0; // PhysicsManager*
static constexpr uint64_t OFF_PHYS_GET_WORLD           = 0x0053fc84; // PhysicsManager::GetWorld()
static constexpr uint64_t OFF_BULLET_ASYNC_FLAG        = 0x028eaa20; // uint8_t async Bullet step in flight
static constexpr uint64_t OFF_GLOBAL_GFX_SETTINGS_FC   = 0x028e32c0; // GameSettings* (+0x251 paused)
static constexpr uint64_t OFF_INGAME_HUD_RENDER        = 0x00a2dfe0; // InGameHUD::Render(self)
static constexpr uint64_t OFF_INGAME_HUD_PAUSE         = 0x00a347e4; // InGameHUD::Pause(self) -> pushes GS_Pause
static constexpr uint64_t OFF_GAMEAPP_ON_SUSPEND       = 0x009d258c; // GameApp::OnSuspend(app) -> OS pause/focus loss
static constexpr uint64_t OFF_INGAME_SUSPEND_VT0       = 0x02800b40; // GS_InGame suspend vtable slot (-> 0x00cc7c3c)
static constexpr uint64_t OFF_INGAME_SUSPEND_VT1       = 0x0280b170; // GS_InGame alt suspend vtable slot (-> 0x00cc7c3c)
static constexpr uint64_t OFF_GMR_DRAW_TOP_HUD         = 0x00a63478; // GameModeRendererBase::DrawTopHUD
static constexpr uint64_t OFF_HUD_GUI_REND_CALL        = 0x00a2e058; // bl 0x4bd0ac inside InGameHUD::Render
static constexpr uint64_t OFF_MINIMAP_RENDER           = 0x00a3d778; // Minimap::Render(gmr + 0xaba8)
static constexpr uint64_t OFF_STUNT_HUD_RENDER         = 0x009f9788; // Right-side stunt/achievement counter HUD Render(gmr+0x78)
static constexpr uint64_t OFF_MODEL_UPDATE_LOD         = 0x01bbd0d4; // jet::Model::UpdateLOD(model)
static constexpr uint64_t OFF_BUILD_POSTFX_CHAIN       = 0x009f1e50; // GameLevel::BuildPostFXChain(level, outVec, flags)
static constexpr uint64_t OFF_RENDER_SCREEN_OIL        = 0x009f2dc0; // GameLevel::RenderScreenOil(level)
static constexpr uint64_t OFF_LUT_SET_LAYER_ENABLED    = 0x01114d70; // LUTStack::SetLayerEnabled(stack, layer, en, fadeMs)
static constexpr uint64_t OFF_PVS_UPDATE               = 0x0131b200; // PVS::Update(pvs_obj)
static constexpr uint64_t OFF_PVS_SET_ENABLED          = 0x0131a23c; // PVS::SetEnabled(pvs_scene, bool)
static constexpr uint64_t OFF_SCENE_CULL_MODEL         = 0x01bc62a4; // jet::Scene::CullAndMeasureModel(scene, model)
static constexpr uint64_t OFF_MODEL_APPLY_LOD          = 0x01bbd298; // jet::Model::ApplyLOD(model)
static constexpr uint64_t OFF_GAMELEVEL_SET_ENTITY_VIS = 0x009ecb44; // GameLevel::SetEntityVis(level, entity, bool)
static constexpr uint64_t OFF_WORLD_GET_GROUP_COUNT    = 0x01b96dbc; // World::GetEntityGroupCount(world)
static constexpr uint64_t OFF_WORLD_GET_GROUP          = 0x01b96de0; // World::GetEntityGroup(world, idx)
static constexpr uint64_t OFF_GROUP_GET_ENT_COUNT      = 0x01b8f1c4; // EntityGroup::GetEntityCount(grp)
static constexpr uint64_t OFF_GROUP_GET_ENT            = 0x01b8f1dc; // EntityGroup::GetEntity(grp, idx)
static constexpr uint64_t OFF_VISCTRL_UPDATE_ZONE      = 0x00622a00; // VisCtrl::UpdateZoneRef(visCtrl, ent, bool enter)
static constexpr uint64_t OFF_WRECK_FX_UPDATE          = 0x0044c4e8; // WreckFX::Update(self)
static constexpr uint64_t OFF_WRECK_FX_START           = 0x0044c6a0; // WreckFX::Start(self, racer)
static constexpr uint64_t OFF_GAMELEVEL_SET_LUT_MAT    = 0x009f3ec4; // GameLevel::SetLUTPostFXMaterial(level, mat)

// Verified EndRaceCamera RTTI type_info globals (from EndRaceCameraManager::Init 0x5bb788..0x5bb7ac)
static constexpr uint64_t OFF_RTTI_FIXED_CAMERA        = 0x028e7708; // "FixedCamera"
static constexpr uint64_t OFF_RTTI_FOLLOW_CAMERA       = 0x028e6788; // "FollowCamera"
static constexpr uint64_t OFF_RTTI_STATIC_CAMERA       = 0x028e7710; // "StaticCamera" (skip fixed finish tripod)

struct Vec3 { float x, y, z; };
struct Quat { float x, y, z, w; };

static uintptr_t g_base = 0;
static void (*g_on_state_changed)(bool freecam, bool frozen) = nullptr;

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int32_t g_time_frozen      = 0;
static volatile int32_t g_freecam_active   = 0;
static volatile int32_t g_in_race_scene    = 0;
static volatile int32_t g_stealth_hide_hud = 0;

// Shared inputs written by Android UI thread, consumed by Game Render thread
static float g_in_move_fwd    = 0.0f;
static float g_in_move_right  = 0.0f;
static float g_in_move_up     = 0.0f;
static float g_in_speed_mps   = 35.0f;
static float g_in_look_dyaw   = 0.0f;
static float g_in_look_dpitch = 0.0f;

// Game-thread Free Cam pose & render scope state
static bool     g_fc_inited              = false;
static bool     g_fc_in_render           = false;
static bool     g_fc_map_override_active = false;
static void*    g_fc_override_level = nullptr;
static void*    g_fc_override_pvs = nullptr;
static bool     g_fc_recover_main = false;
static inline void restore_map(void* level);
static int32_t  g_fc_render_pass         = 0;
static uint32_t g_fc_frame_seq           = 1;
static void*    g_fc_main_cam            = nullptr;

// Per-frame O(1) vehicle model tag set so Free Cam never screen-size-culls vehicles from high altitude!
static constexpr uint32_t VEH_MDL_CAP = 32768u;
struct VehMdlSlot { void* ptr; uint32_t seq; };
static VehMdlSlot g_veh_mdl_tab[VEH_MDL_CAP];

static inline void set_render_pass(int32_t pass) { g_fc_render_pass = pass; }

static inline void mark_vehicle_model(void* mdl) {
    if (!mdl) return;
    uint32_t h = (uint32_t)(((uintptr_t)mdl >> 4) * 2654435761u) & (VEH_MDL_CAP - 1u);
    uint32_t seq = g_fc_frame_seq;
    uint32_t prev_seq = (seq <= 1u) ? 0xffffffffu : (seq - 1u);
    int free_idx = -1;
    for (uint32_t s = 0; s < 16u; ++s) {
        uint32_t idx = (h + s) & (VEH_MDL_CAP - 1u);
        auto& e = g_veh_mdl_tab[idx];
        if (e.ptr == mdl) {
            e.seq = seq;
            return;
        }
        if (free_idx < 0 && e.seq != seq && e.seq != prev_seq) {
            free_idx = (int)idx;
        }
    }
    if (free_idx >= 0) {
        g_veh_mdl_tab[free_idx].ptr = mdl;
        g_veh_mdl_tab[free_idx].seq = seq;
    }
}

static inline bool is_vehicle_model(void* mdl) {
    if (!mdl) return false;
    uint32_t h = (uint32_t)(((uintptr_t)mdl >> 4) * 2654435761u) & (VEH_MDL_CAP - 1u);
    uint32_t seq = g_fc_frame_seq;
    uint32_t prev_seq = (seq <= 1u) ? 0xffffffffu : (seq - 1u);
    for (uint32_t s = 0; s < 16u; ++s) {
        const auto& e = g_veh_mdl_tab[(h + s) & (VEH_MDL_CAP - 1u)];
        if (e.seq != seq && e.seq != prev_seq) continue;
        if (e.ptr == mdl) return true;
    }
    return false;
}

static inline uint32_t model_highest_lod(void* model) {
    if (!model) return 1u;
    void* res = *(void**)((char*)model + 0x40);
    if (!res) return 1u;
    uint32_t max_lod = *(uint32_t*)((char*)res + 0x140);
    return (max_lod < 1u) ? max_lod : 1u;
}
static Vec3     g_fc_pos       = {0.f, 0.f, 0.f};
static float    g_fc_yaw       = 0.0f;
static float    g_fc_pitch     = 0.0f;
static float    g_fc_fov       = 1.0472f; // locked clean FOV (~60 deg)
static uint64_t g_fc_last_ns   = 0;

// Game-thread Autopilot & Cinema Mode runtime state
static int32_t  g_ap_last_applied    = -1;
static bool     g_cinema_owns_cam    = false;
static uint32_t g_cinema_cam_idx     = 0;
static uint64_t g_cinema_last_cut_ns = 0;
static void*    g_cinema_active_ctrl = nullptr;

// Game-thread Clean Filters LUT layer & WreckFX material-swap suppression state
static bool     g_lut_suppressed     = false;
static bool     g_lut_real_en[7]     = {false, false, false, false, false, false, false};
static void*    g_wreck_fx           = nullptr;

static inline uint64_t mono_ns() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline bool valid_vec3(const Vec3& v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z) &&
           fabsf(v.x) < 1e6f && fabsf(v.y) < 1e6f && fabsf(v.z) < 1e6f;
}

// Public control API (safe to call from any thread)
static inline bool is_time_frozen() {
    return __atomic_load_n(&g_time_frozen, __ATOMIC_ACQUIRE) != 0;
}

static inline void set_time_frozen(bool frozen) {
    if (frozen && __atomic_load_n(&g_in_race_scene, __ATOMIC_ACQUIRE) != 0 && !a8cheat::is_singleplayer_allowed()) {
        FC_LOGW("Blocked Time freeze in Multiplayer/Online race");
        __atomic_store_n(&g_time_frozen, 0, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&g_time_frozen, frozen ? 1 : 0, __ATOMIC_RELEASE);
    FC_LOGI("Time freeze -> %d", frozen ? 1 : 0);
}

static inline bool is_stealth_hide_hud() {
    return __atomic_load_n(&g_stealth_hide_hud, __ATOMIC_ACQUIRE) != 0;
}

static inline void set_stealth_hide_hud(bool hidden) {
    __atomic_store_n(&g_stealth_hide_hud, hidden ? 1 : 0, __ATOMIC_RELEASE);
    FC_LOGI("Stealth hide HUD -> %d", hidden ? 1 : 0);
}

static inline bool is_freecam_enabled() {
    return __atomic_load_n(&g_freecam_active, __ATOMIC_ACQUIRE) != 0;
}

static inline bool should_clean_filters() {
    return is_freecam_enabled() && (ecfg_snapshot().freecam_clean_filters != 0);
}

static inline bool get_freecam_pos(Vec3* out) {
    if (!out || (!g_fc_in_render && !is_freecam_enabled()) || !g_fc_inited || !valid_vec3(g_fc_pos)) return false;
    *out = g_fc_pos;
    return true;
}

static inline void set_freecam_enabled(bool enabled) {
    if (enabled && __atomic_load_n(&g_in_race_scene, __ATOMIC_ACQUIRE) != 0 && !a8cheat::is_singleplayer_allowed()) {
        FC_LOGW("Blocked FreeCam in Multiplayer/Online race");
        enabled = false;
    }
    pthread_mutex_lock(&g_mu);
    __atomic_store_n(&g_freecam_active, enabled ? 1 : 0, __ATOMIC_RELEASE);
    if (!enabled) {
        g_in_move_fwd = g_in_move_right = g_in_move_up = 0.0f;
        g_in_look_dyaw = g_in_look_dpitch = 0.0f;
    } else {
        g_in_look_dyaw = g_in_look_dpitch = 0.0f;
    }
    pthread_mutex_unlock(&g_mu);
    FC_LOGI("FreeCam -> %d", enabled ? 1 : 0);
}

static inline bool is_game_paused() {
    if (!g_base) return false;
    auto* gfx = *(uint8_t**)(g_base + OFF_GLOBAL_GFX_SETTINGS_FC);
    return gfx && gfx[0x251] != 0;
}

static inline bool is_in_race_scene() {
    return __atomic_load_n(&g_in_race_scene, __ATOMIC_ACQUIRE) != 0;
}

static inline void set_in_race_scene(bool in_race) {
    __atomic_store_n(&g_in_race_scene, in_race ? 1 : 0, __ATOMIC_RELEASE);
}

static inline void set_freecam_move(float fwd, float right, float up) {
    pthread_mutex_lock(&g_mu);
    g_in_move_fwd   = clampf(fwd,   -1.0f, 1.0f);
    g_in_move_right = clampf(right, -1.0f, 1.0f);
    g_in_move_up    = clampf(up,    -1.0f, 1.0f);
    pthread_mutex_unlock(&g_mu);
}

static inline void add_freecam_look(float dyaw_rad, float dpitch_rad) {
    if (!isfinite(dyaw_rad) || !isfinite(dpitch_rad)) return;
    pthread_mutex_lock(&g_mu);
    g_in_look_dyaw   = clampf(g_in_look_dyaw   + dyaw_rad,   -3.14159f, 3.14159f);
    g_in_look_dpitch = clampf(g_in_look_dpitch + dpitch_rad, -1.57079f, 1.57079f);
    pthread_mutex_unlock(&g_mu);
}

static inline void set_freecam_speed(float speed_mps) {
    if (!isfinite(speed_mps)) return;
    pthread_mutex_lock(&g_mu);
    g_in_speed_mps = clampf(speed_mps, 1.0f, 500.0f);
    pthread_mutex_unlock(&g_mu);
}

static inline void on_race_exit_or_restart(bool clear_time_freeze = true) {
    pthread_mutex_lock(&g_mu);
    bool was_fc  = (__atomic_load_n(&g_freecam_active, __ATOMIC_ACQUIRE) != 0);
    bool was_frz = (__atomic_load_n(&g_time_frozen, __ATOMIC_ACQUIRE) != 0);
    __atomic_store_n(&g_freecam_active, 0, __ATOMIC_RELEASE);
    if (clear_time_freeze) {
        __atomic_store_n(&g_time_frozen, 0, __ATOMIC_RELEASE);
    }
    bool now_frz = (__atomic_load_n(&g_time_frozen, __ATOMIC_ACQUIRE) != 0);
    g_in_move_fwd = g_in_move_right = g_in_move_up = 0.0f;
    g_in_look_dyaw = g_in_look_dpitch = 0.0f;
    pthread_mutex_unlock(&g_mu);
    if ((was_fc || (was_frz != now_frz)) && g_on_state_changed) {
        g_on_state_changed(false, now_frz);
    }
    g_fc_inited              = false;
    g_fc_in_render           = false;
    g_fc_map_override_active = false;
    g_fc_override_level       = nullptr;
    g_fc_override_pvs         = nullptr;
    g_fc_recover_main         = false;
    g_fc_render_pass         = 0;
    g_fc_main_cam            = nullptr;
    g_fc_last_ns             = 0;
    g_ap_last_applied        = -1;
    g_cinema_owns_cam        = false;
    g_cinema_cam_idx         = 0;
    g_cinema_last_cut_ns     = 0;
    g_cinema_active_ctrl     = nullptr;
    g_lut_suppressed         = false;
    g_wreck_fx               = nullptr;
    memset(g_lut_real_en, 0, sizeof(g_lut_real_en));
}

static inline void* get_gamemode_from_level(void* level) {
    if (!level) return nullptr;
    void* race_setup = *(void**)((char*)level + 0x570);
    if (!race_setup || !*(void***)race_setup) return nullptr;
    auto fn_get_gm = (void*(*)(void*))(*(void***)race_setup)[0xa0 / 8];
    return fn_get_gm ? fn_get_gm(race_setup) : nullptr;
}

static inline bool cam_matches_rtti(void* cam_ctrl, uint64_t rtti_off) {
    if (!cam_ctrl || !*(void***)cam_ctrl || !g_base) return false;
    auto fn_cast = (void*(*)(void*, void*))(*(void***)cam_ctrl)[0x08 / 8];
    if (!fn_cast) return false;
    return fn_cast(cam_ctrl, (void*)(g_base + rtti_off)) != nullptr;
}

// Forward declarations for hooks used by ScopedFreeCam / sync_clean_lut_layers
using FnUpdateFrustumVis = void(*)(void* level);
static FnUpdateFrustumVis orig_UpdateFrustumVis = nullptr;

using FnLutSetLayerEnabled = void(*)(void* stack, uint32_t layer, uint8_t enabled, uint32_t fade_ms);
static FnLutSetLayerEnabled orig_LutSetLayerEnabled = nullptr;

static inline bool is_transient_lut_layer(uint32_t layer) {
    // Verified from LUT layer name table @ 0x2860870:
    // Layer 0 = AMBIENT    (Track base & zone/tunnel environmental LUTs -> KEEP)
    // Layer 1 = NITRO      (Perfect nitro LUT -> BLOCK)
    // Layer 2 = TAKEDOWN   (Player takedown screen flash/color LUT -> BLOCK)
    // Layer 3 = WRECK      (Player wrecked flash-black LUT -> BLOCK)
    // Layer 4 = TUTORIAL   (Tutorial / menu LUT -> KEEP)
    // Layer 5 = LOCKED_CAR (-> KEEP)
    // Layer 6 = INFECTED   (Infected mode LUT -> BLOCK)
    return layer == 1u || layer == 2u || layer == 3u || layer == 6u;
}

static void hook_LutSetLayerEnabled(void* stack, uint32_t layer, uint8_t enabled, uint32_t fade_ms) {
    if (layer < 7u) {
        g_lut_real_en[layer] = (enabled != 0);
    }
    if (should_clean_filters() && is_transient_lut_layer(layer)) {
        orig_LutSetLayerEnabled(stack, layer, 0, 0);
        return;
    }
    orig_LutSetLayerEnabled(stack, layer, enabled, fade_ms);
}

static inline void clear_active_wreck_flash(void* level) {
    if (!level || !g_base || !g_wreck_fx) return;
    if (*((uint8_t*)g_wreck_fx + 0x0b) != 0) {
        // WreckFX was mid-effect when Free Cam activated -> restore track environmental
        // postfx_LUT material from WreckFX+0x178 and clear screenOil/droplets flags cleanly!
        *((uint8_t*)g_wreck_fx + 0x0b) = 0;
        ((void(*)(void*, void*))(g_base + OFF_GAMELEVEL_SET_LUT_MAT))(level, (char*)g_wreck_fx + 0x178);
        *((uint8_t*)level + 0x468) = 0; // droplets
        *((uint8_t*)level + 0x448) = 0; // screenOil flash active
    }
}

using FnWreckFxStart = void(*)(void* self, void* racer);
static FnWreckFxStart orig_WreckFxStart = nullptr;

static void hook_WreckFxStart(void* self, void* racer) {
    if (self) g_wreck_fx = self;
    if (should_clean_filters()) {
        // Block WreckFX Mat_postfx_wreck swap (level+0x408), Layer 3 LUT, screenOil & droplets!
        return;
    }
    orig_WreckFxStart(self, racer);
}

using FnWreckFxUpdate = void(*)(void* self);
static FnWreckFxUpdate orig_WreckFxUpdate = nullptr;

static void hook_WreckFxUpdate(void* self) {
    if (self) g_wreck_fx = self;
    if (should_clean_filters() && self && *((uint8_t*)self + 0x0b) != 0 && g_base) {
        void* lvl = *(void**)(g_base + 0x028e32a8);
        if (lvl) clear_active_wreck_flash(lvl);
    }
    orig_WreckFxUpdate(self);
}

static inline void sync_clean_lut_layers(void* level) {
    if (!level || !orig_LutSetLayerEnabled) return;
    const bool want_clean = should_clean_filters();
    if (want_clean) {
        clear_active_wreck_flash(level);
        if (*((uint8_t*)level + 0x448) != 0) *((uint8_t*)level + 0x448) = 0; // screenOil (WreckFX & TakedownFX)
        if (*((uint8_t*)level + 0x468) != 0) *((uint8_t*)level + 0x468) = 0; // droplets
    }
    void* lut_stack = *(void**)((char*)level + 0x580);
    if (!lut_stack) return;
    uint8_t* entries = *(uint8_t**)((char*)lut_stack + 0x08);
    if (!entries) return;

    static constexpr uint32_t kTransientLayers[4] = { 1u, 2u, 3u, 6u };

    if (want_clean) {
        if (!g_lut_suppressed) {
            g_lut_suppressed = true;
            for (uint32_t l : kTransientLayers) {
                bool cur = (entries[l * 0x18u] != 0);
                g_lut_real_en[l] = cur;
                if (cur) {
                    orig_LutSetLayerEnabled(lut_stack, l, 0, 0);
                }
            }
        } else {
            for (uint32_t l : kTransientLayers) {
                if (entries[l * 0x18u] != 0) {
                    g_lut_real_en[l] = true;
                    orig_LutSetLayerEnabled(lut_stack, l, 0, 0);
                }
            }
        }
    } else if (g_lut_suppressed) {
        g_lut_suppressed = false;
        for (uint32_t l : kTransientLayers) {
            if (g_lut_real_en[l]) {
                orig_LutSetLayerEnabled(lut_stack, l, 1, 150);
            }
        }
    }
}

// Pre-update tick: applies Autopilot (100% independent of Cinema Mode!) and sets level+0x950
static inline void apply_live_race_modes(void* level, void* target_racer) {
    if (!level || !g_base) return;
    const bool sp_ok = a8cheat::refresh_singleplayer_gate(level);
    if (!sp_ok && (is_freecam_enabled() || is_time_frozen())) {
        FC_LOGW("Force-clearing TimeFreeze/FreeCam in Multiplayer/Online race");
        restore_map(level);
        on_race_exit_or_restart(true);
    }
    const EngineConfig ec = ecfg_snapshot();
    void* gm = get_gamemode_from_level(level);

    int32_t want_ap = (sp_ok && ec.autopilot_enabled != 0) ? 1 : 0;
    if (gm && *(void***)gm) {
        if (want_ap != g_ap_last_applied || want_ap == 1) {
            auto fn_set_ap = (void(*)(void*, uint8_t))(*(void***)gm)[0x198 / 8];
            if (fn_set_ap) {
                fn_set_ap(gm, (uint8_t)want_ap);
                if (want_ap != g_ap_last_applied) {
                    FC_LOGI("Autopilot -> %d", want_ap);
                    g_ap_last_applied = want_ap;
                }
            }
        }
    }

    bool want_cinema = sp_ok && (ec.cinema_mode != 0) && !is_freecam_enabled();
    auto fn_set_endcam = (void(*)(void*, void*))(g_base + OFF_GAMELEVEL_SET_ENDRACE);
    if (want_cinema) {
        if (target_racer) {
            if (*(void**)((char*)level + 0x950) != target_racer) {
                fn_set_endcam(level, target_racer);
            }
            g_cinema_owns_cam = true;
        }
    } else if (g_cinema_owns_cam) {
        bool genuinely_finished = false;
        if (gm && target_racer && *(void***)gm) {
            auto fn_has_fin = (bool(*)(void*, void*))(*(void***)gm)[0x100 / 8];
            if (fn_has_fin) genuinely_finished = fn_has_fin(gm, target_racer);
        }
        if (!genuinely_finished) {
            fn_set_endcam(level, nullptr);
            void* mgr = *(void**)((char*)level + 0xd0);
            if (mgr) {
                ((void(*)(void*, void*))(g_base + OFF_ENDRACE_SET_TARGET))(mgr, nullptr);
            }
            FC_LOGI("Cinema Mode camera OFF -> restored chase camera");
        }
        g_cinema_owns_cam    = false;
        g_cinema_active_ctrl = nullptr;
        g_cinema_last_cut_ns = 0;
    }
}

// Post-update tick: activates pre-loaded dynamic EndRaceCameras (FollowCamera & FixedCamera)
// on CameraSystem layer 2 and cycles angles every ~4.5s even BEFORE the finish line!
static inline void apply_cinema_camera_post_update(void* level, void* target_racer) {
    if (!level || !g_base || !g_cinema_owns_cam) return;
    const EngineConfig ec = ecfg_snapshot();
    if (ec.cinema_mode == 0 || is_freecam_enabled()) return;

    void* gm = get_gamemode_from_level(level);
    if (gm && target_racer && *(void***)gm) {
        auto fn_has_fin = (bool(*)(void*, void*))(*(void***)gm)[0x100 / 8];
        if (fn_has_fin && fn_has_fin(gm, target_racer)) return;
    }

    void* mgr    = *(void**)((char*)level + 0xd0);
    void* camSys = *(void**)((char*)level + 0x590);
    if (!mgr || !camSys) return;

    void** beg = *(void***)((char*)mgr + 0x00);
    void** end = *(void***)((char*)mgr + 0x08);
    if (!beg || !end || end <= beg) return;
    size_t total = (size_t)(end - beg);
    if (total > 64) total = 64;

    void* dynamic_cams[64];
    size_t dyn_cnt = 0;
    void* fallback_cams[64];
    size_t fb_cnt = 0;

    for (size_t i = 0; i < total; ++i) {
        void* c = beg[i];
        if (!c) continue;
        if (cam_matches_rtti(c, OFF_RTTI_FOLLOW_CAMERA) || cam_matches_rtti(c, OFF_RTTI_FIXED_CAMERA)) {
            dynamic_cams[dyn_cnt++] = c;
        } else if (!cam_matches_rtti(c, OFF_RTTI_STATIC_CAMERA)) {
            fallback_cams[fb_cnt++] = c;
        }
    }

    void** pool = (dyn_cnt > 0) ? dynamic_cams : fallback_cams;
    size_t cnt  = (dyn_cnt > 0) ? dyn_cnt : fb_cnt;
    if (cnt == 0) return;

    uint64_t now = mono_ns();
    constexpr uint64_t CUT_INTERVAL_NS = 4500000000ULL;

    bool need_switch = (g_cinema_active_ctrl == nullptr);
    if (!need_switch) {
        void* cur_l2  = *(void**)((char*)camSys + 0x68 + 2 * 0x10 + 0x08);
        uint8_t l2_en = *(uint8_t*)((char*)camSys + 0x68 + 2 * 0x10);
        if (cur_l2 != g_cinema_active_ctrl || l2_en == 0) {
            need_switch = true;
        } else if (cnt > 1 && g_cinema_last_cut_ns > 0 && (now - g_cinema_last_cut_ns) >= CUT_INTERVAL_NS) {
            g_cinema_cam_idx = (uint32_t)((g_cinema_cam_idx + 1u) % cnt);
            need_switch = true;
        }
    }

    if (need_switch) {
        void* chosen = pool[g_cinema_cam_idx % cnt];
        auto fn_set_t = (void(*)(void*, int, void*, int))(g_base + OFF_CAMSYS_SET_LAYER_TARGET);
        auto fn_set_e = (void(*)(void*, int, uint8_t, int))(g_base + OFF_CAMSYS_SET_LAYER_ENABLED);
        fn_set_t(camSys, 2, chosen, 0);
        fn_set_e(camSys, 2, 1, 0);
        g_cinema_active_ctrl = chosen;
        g_cinema_last_cut_ns = now;
        FC_LOGI("Cinema Mode shot %u/%zu (dyn=%zu total=%zu) -> camCtrl=%p",
                (unsigned)(g_cinema_cam_idx % cnt), cnt, dyn_cnt, total, chosen);
    }
}

static inline void drain_bullet_async_if_needed() {
    if (!g_base) return;
    auto* async_flag = (uint8_t*)(g_base + OFF_BULLET_ASYNC_FLAG);
    if (*async_flag) {
        void* pmgr = *(void**)(g_base + OFF_GLOBAL_PHYS_MGR);
        if (pmgr) {
            void* pworld = ((void*(*)(void*))(g_base + OFF_PHYS_GET_WORLD))(pmgr);
            if (pworld && *(void***)pworld) {
                auto fnWait = (void(*)(void*))(*(void***)pworld)[0x40 / 8];
                if (fnWait) fnWait(pworld);
            }
        }
        *async_flag = 0;
    }
}

static inline Quat basis_to_jet_quat(const Vec3& fwd, const Vec3& right, const Vec3& up) {
    float m00 = -right.x, m01 = -right.y, m02 = -right.z;
    float m10 = -fwd.x,   m11 = -fwd.y,   m12 = -fwd.z;
    float m20 =  up.x,    m21 =  up.y,    m22 =  up.z;

    Quat q{};
    float tr = m00 + m11 + m22;
    if (tr > 0.0f) {
        float s = sqrtf(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        float s = sqrtf(fmaxf(1.0f + m00 - m11 - m22, 1e-8f)) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        float s = sqrtf(fmaxf(1.0f + m11 - m00 - m22, 1e-8f)) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
    } else {
        float s = sqrtf(fmaxf(1.0f + m22 - m00 - m11, 1e-8f)) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
    }
    float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len > 1e-6f) {
        float inv = 1.0f / len;
        q.x *= inv; q.y *= inv; q.z *= inv; q.w *= inv;
    } else {
        q = {0.f, 0.f, 0.f, 1.f};
    }
    return q;
}

static inline void* get_renderer_camera() {
    if (!g_base) return nullptr;
    void** rend_pp = *(void***)(g_base + OFF_GLOBAL_RENDERER_PP);
    void* rend = rend_pp ? *rend_pp : nullptr;
    if (!rend || !*(void***)rend) return nullptr;
    auto fn_get_cam = (void*(*)(void*))(*(void***)rend)[0x88 / 8];
    return fn_get_cam ? fn_get_cam(rend) : nullptr;
}

static inline void clear_frustum_vis_cooldowns(void* level, bool reset_buckets = false) {
    if (!level) return;
    char* beg = *(char**)((char*)level + 0x210);
    char* end = *(char**)((char*)level + 0x218);
    if (!beg || !end || end <= beg) return;
    uintptr_t bytes = (uintptr_t)(end - beg);
    if ((bytes % 0x18u) != 0 || bytes > 200000u * 0x18u) return;
    for (char* it = beg; it < end; it += 0x18) {
        *(int32_t*)(it + 0x10) = 0;
        // 9ecc84 returns 3 for distant objects. 9eb448 won't apply
        // the visibility transition when the old bucket is also 3.
        if (reset_buckets) *(uint32_t*)(it + 0x00) = UINT32_MAX;
    }
}

// Identify distant low-poly VisibilityZone proxy/replacement entities (e.g. BAR_Area_01_LOD,
// LDN_Area_01_LOW, Deco_Asphalt_zone_SanMarco_low, DEC_chn_Area_001_LOW/far, BAR_Tunnel_01_fake,
// and entities inside LOW/LODs/BAR_LOD/LDN_Lows/DECOS_LOW/DUB_LOW_MESHES/LVL_LOW_LOD folders).
// Hiding these proxies while showing all high-detail track chunks eliminates double-LOD Z-fighting
// and overlapping geometry (like balconies poking out of low-poly proxy shells) across all 29 tracks!
static inline bool is_low_lod_proxy_str(const char* raw, uint32_t len) {
    if (!raw || len == 0u || len > 256u) return false;
    char low[260];
    for (uint32_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)raw[i];
        if (c == 0) { len = i; break; }
        low[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
    }
    low[len] = '\0';
    if (len == 0u) return false;

    // Never hide skyboxes, clouds, distant panoramas, weather, blockers, flowers, glows, etc.
    if (strstr(low, "panorama") || strstr(low, "cloud") || strstr(low, "skybox") ||
        strstr(low, "rain") || strstr(low, "snow") || strstr(low, "mist") ||
        strstr(low, "rocket") || strstr(low, "blocker") || strstr(low, "glow") ||
        strstr(low, "flower") || strstr(low, "yellow") || strstr(low, "carfilter") ||
        strstr(low, "camera")) {
        return false;
    }

    // Tokenize on non-alphanumeric delimiters ('_', '/', '-', '.', ' ')
    uint32_t i = 0;
    while (i < len) {
        while (i < len && !((low[i] >= 'a' && low[i] <= 'z') || (low[i] >= '0' && low[i] <= '9'))) ++i;
        uint32_t start = i;
        while (i < len && ((low[i] >= 'a' && low[i] <= 'z') || (low[i] >= '0' && low[i] <= '9'))) ++i;
        uint32_t tlen = i - start;
        if (tlen < 3u) continue;
        const char* tok = low + start;

        // Exact: "low", "lows", "lod", "lods" or "low<digits>" / "lod<digits>"
        if ((tlen == 3u && (memcmp(tok, "low", 3) == 0 || memcmp(tok, "lod", 3) == 0)) ||
            (tlen == 4u && (memcmp(tok, "lows", 4) == 0 || memcmp(tok, "lods", 4) == 0))) {
            return true;
        }
        if (tlen > 3u && (memcmp(tok, "low", 3) == 0 || memcmp(tok, "lod", 3) == 0)) {
            bool all_digits = true;
            for (uint32_t k = 3u; k < tlen; ++k) {
                if (tok[k] < '0' || tok[k] > '9') { all_digits = false; break; }
            }
            if (all_digits) return true;
        }

        // "far" on track area/chunk replacements (e.g. DEC_chn_Area_001_far, DEC_Ten_FAR_Area_A)
        if (tlen == 3u && memcmp(tok, "far", 3) == 0) {
            if (strstr(low, "area") || strstr(low, "zone") || strstr(low, "deco") ||
                strstr(low, "build") || strstr(low, "town") || strstr(low, "city") ||
                strstr(low, "temple") || strstr(low, "village") || strstr(low, "bridge") ||
                strstr(low, "tunnel") || strstr(low, "harbour") || strstr(low, "landmark")) {
                return true;
            }
        }

        // "fake" on fake tunnel/area proxy shells (e.g. BAR_Tunnel_01_fake)
        if (tlen == 4u && memcmp(tok, "fake", 4) == 0) {
            if (strstr(low, "tunnel") || strstr(low, "area") || strstr(low, "zone") ||
                strstr(low, "build") || strstr(low, "bridge") || strstr(low, "deco") ||
                strstr(low, "mesh")) {
                return true;
            }
        }
    }
    return false;
}

static inline bool is_low_lod_proxy_obj_name(void* obj) {
    if (!obj) return false;
    void* snode = *(void**)((char*)obj + 0x08); // jet::String -> StringNode*
    if (!snode) return false;
    uint32_t slen = *(uint32_t*)((char*)snode + 0x00);
    const char* sptr = *(const char**)((char*)snode + 0x10);
    return is_low_lod_proxy_str(sptr, slen);
}

static inline bool is_low_lod_proxy_entity(void* ent) {
    if (!ent) return false;
    if (is_low_lod_proxy_obj_name(ent)) return true;
    void* parent_folder = *(void**)((char*)ent + 0x18); // BaseEntity::m_parent (Folder*)
    if (parent_folder && is_low_lod_proxy_obj_name(parent_folder)) return true;
    return false;
}

static inline bool is_hud_map_deco_ent(void* ent) {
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
    if (*(uintptr_t*)ent == (uintptr_t)(g_base + 0x0278f470)) return true;
    auto fn_cast = (void*(*)(void*, void*))(*(void***)ent)[0x08 / 8];
    return fn_cast && fn_cast(ent, (void*)(g_base + 0x028e3298)) != nullptr;
}

static inline void force_all_level_entities_visible(void* level) {
    if (!level || !g_base) return;
    char* beg = *(char**)((char*)level + 0x210);
    char* end = *(char**)((char*)level + 0x218);
    if (!beg || !end || end <= beg) return;
    uintptr_t bytes = (uintptr_t)(end - beg);
    if ((bytes % 0x18u) != 0 || bytes > 200000u * 0x18u) return;
    auto fn_set_vis = (void(*)(void*, void*, uint8_t))(g_base + OFF_GAMELEVEL_SET_ENTITY_VIS);
    for (char* it = beg; it < end; it += 0x18) {
        void* ent = *(void**)(it + 0x08);
        if (!ent || !*(void***)ent) continue;
        if (is_hud_map_deco_ent(ent)) continue;
        void* vis_ctrl = *(void**)((char*)ent + 0x80);
        if (vis_ctrl && *((uint8_t*)vis_ctrl + 4)) continue;
        bool hide_proxy = vis_ctrl && (*((uint8_t*)vis_ctrl + 0x05) != 0) &&
                          (*((uint8_t*)vis_ctrl + 0x04) == 0) && is_low_lod_proxy_entity(ent);
        uint8_t want = hide_proxy ? 0u : 1u;
        *(uint32_t*)(it + 0x00) = hide_proxy ? 3u : 0u;
        *(int32_t*)(it + 0x10)  = 0;
        auto fn_set_act = (void(*)(void*, uint8_t))(*(void***)ent)[0x60 / 8];
        if (fn_set_act) fn_set_act(ent, want);
        fn_set_vis(level, ent, want);
    }
}

// Unlock ALL high-detail VisibilityZone big-chunk track EntityGroups during Free Cam while
// hiding duplicate distant low-poly proxy meshes (_LOW / _LOD / _FAR / _fake) to prevent
// double-LOD Z-fighting, and cleanly restore every entity to its exact live ref_count on exit!
static inline void set_all_visibility_zones_override(bool force_all_visible) {
    if (!g_base) return;
    void* world = *(void**)(g_base + OFF_GLOBAL_WORLD);
    if (!world) return;
    auto fn_grp_cnt = (uint32_t(*)(void*))(g_base + OFF_WORLD_GET_GROUP_COUNT);
    auto fn_get_grp = (void*(*)(void*, uint32_t))(g_base + OFF_WORLD_GET_GROUP);
    auto fn_ent_cnt = (uint32_t(*)(void*))(g_base + OFF_GROUP_GET_ENT_COUNT);
    auto fn_get_ent = (void*(*)(void*, uint32_t))(g_base + OFF_GROUP_GET_ENT);

    uint32_t gcnt = fn_grp_cnt(world);
    if (gcnt > 16384u) gcnt = 16384u;
    uint32_t shown = 0;
    uint32_t proxies_hidden = 0;
    for (uint32_t g = 0; g < gcnt; ++g) {
        void* grp = fn_get_grp(world, g);
        if (!grp) continue;
        uint32_t ecnt = fn_ent_cnt(grp);
        if (ecnt > 50000u) ecnt = 50000u;
        for (uint32_t e = 0; e < ecnt; ++e) {
            void* ent = fn_get_ent(grp, e);
            if (!ent || !*(void***)ent) continue;
            void* vis_ctrl = *(void**)((char*)ent + 0x80);
            if (!vis_ctrl) continue;
            if (*((uint8_t*)vis_ctrl + 0x05) == 0) continue; // not managed by VisibilityZone
            if (*((uint8_t*)vis_ctrl + 0x04) != 0) continue; // scripted SetVisibilityPolicy override
            uint8_t want;
            if (force_all_visible) {
                bool is_proxy = is_low_lod_proxy_entity(ent);
                want = is_proxy ? 0u : 1u;
                if (is_proxy) ++proxies_hidden; else ++shown;
            } else {
                want = (*(int32_t*)vis_ctrl != 0) ? 1u : 0u;
                ++shown;
            }
            void** vt = *(void***)ent;
            auto fn_set60 = (void(*)(void*, uint8_t))vt[0x60 / 8];
            auto fn_set58 = (void(*)(void*, uint8_t))vt[0x58 / 8];
            if (fn_set60) fn_set60(ent, want);
            if (fn_set58) fn_set58(ent, want);
        }
    }
    FC_LOGI("VisibilityZones override=%d (groups=%u shown=%u proxiesHidden=%u)",
            force_all_visible ? 1 : 0, gcnt, shown, proxies_hidden);
}

using FnVisCtrlUpdateZone = void(*)(void* vis_ctrl, void* ent, uint8_t enter);
static FnVisCtrlUpdateZone orig_VisCtrlUpdateZone = nullptr;

// Keep VisibilityZone ref_count 100% accurate while player car drives during Free Cam,
// keeping high-detail track chunks visible and low-poly proxies hidden! On Free Cam exit,
// set_all_visibility_zones_override(false) restores every chunk to its true ref_count state.
static void hook_VisCtrlUpdateZone(void* vis_ctrl, void* ent, uint8_t enter) {
    if (g_fc_map_override_active && vis_ctrl && *((uint8_t*)vis_ctrl+5)) {
        int32_t ref = *(int32_t*)vis_ctrl;
        if (enter & 1u) {
            *(int32_t*)vis_ctrl = ref + 1;
        } else if (ref > 0) {
            *(int32_t*)vis_ctrl = ref - 1;
        }
        if (ent && *(void***)ent && *((uint8_t*)vis_ctrl + 0x04) == 0) {
            uint8_t want = is_low_lod_proxy_entity(ent) ? 0u : 1u;
            void** vt = *(void***)ent;
            auto fn_set60 = (void(*)(void*, uint8_t))vt[0x60 / 8];
            auto fn_set58 = (void(*)(void*, uint8_t))vt[0x58 / 8];
            if (fn_set60) fn_set60(ent, want);
            if (fn_set58) fn_set58(ent, want);
        }
        return;
    }
    orig_VisCtrlUpdateZone(vis_ctrl, ent, enter);
}

using FnPvsUpdate = void(*)(void*);
static FnPvsUpdate orig_PvsUpdate = nullptr;
static inline void suspend_pvs(void* pvs) {
    void* scene = pvs ? *(void**)((char*)pvs + 0x10) : nullptr;
    if (scene && *((uint8_t*)scene + 0x410))
        ((void(*)(void*, uint8_t))(g_base + OFF_PVS_SET_ENABLED))(scene, 0);
}

// Game thread only. UI requests never change the active pass underneath
// a cull worker. Run before the first normal Update OR Render (freeze).
static inline void restore_map(void* level) {
    if (!g_fc_map_override_active || g_fc_in_render || !level || !g_base) return;
    g_fc_map_override_active = false;
    void* owner = g_fc_override_level;
    g_fc_override_level = nullptr;
    g_fc_override_pvs = nullptr;
    g_fc_inited = false;
    g_fc_last_ns = 0;
    g_fc_main_cam = nullptr;
    g_fc_render_pass = 0;
    memset(g_veh_mdl_tab,0,sizeof(g_veh_mdl_tab));
    if (level != owner) return;
    set_all_visibility_zones_override(false);
    // 131b238..36c needs the OLD cell to release its hidden groups.
    // 131b474 chooses enabled/disabled from the native camera policy.
    void* pvs = *(void**)((char*)level + 0x960);
    if (pvs && orig_PvsUpdate && *(void**)pvs && *(void**)((char*)pvs+8) &&
        *(void**)((char*)pvs+0x10)) orig_PvsUpdate(pvs);
    clear_frustum_vis_cooldowns(level,true);
    if (get_renderer_camera()) {
        if (orig_UpdateFrustumVis) orig_UpdateFrustumVis(level);
        else ((void(*)(void*))(g_base + OFF_GAMELEVEL_FRUSTUM))(level);
    }
    g_fc_recover_main = true;
    FC_LOGI("FreeCam exited -> restored zones, native PVS and frustum buckets");
}
static inline void restore_if_requested(void* level) {
    if (g_fc_map_override_active && !is_freecam_enabled()) restore_map(level);
}

// RAII guard around GameLevel::Render(level):
// - Synchronizes clean Free Cam LUT layer suppression (even when Time Freeze is ON).
// - Overrides ALL active jet::Camera instances, locks constant FOV & 8000m far plane, unlocks
//   ALL high-detail VisibilityZone track chunks (hiding duplicate low-poly proxies) & PVS cells,
//   and restores them cleanly on Free Cam exit.
struct ScopedFreeCam {
    static constexpr size_t CAM_SAVE_OFF  = 0x20;
    // 1bafe58 passes cam+19c to 1bb6ea4. The sphere test reads
    // planes through +ac and 1bb73a4 stores the final corner at +110.
    static constexpr size_t CAM_SAVE_SIZE = 0x19c + 0x114 - CAM_SAVE_OFF;

    void*   level       = nullptr;
    void*   cams[4]     = {nullptr, nullptr, nullptr, nullptr};
    int     cam_cnt     = 0;
    bool    active      = false;
    uint8_t saved_cams[4][CAM_SAVE_SIZE];
    uint8_t saved_lvp[0x40];
    float   saved_far   = 0.0f;

    void add_unique_cam(void* c) {
        if (!c || cam_cnt >= 4) return;
        for (int i = 0; i < cam_cnt; ++i) {
            if (cams[i] == c) return;
        }
        memcpy(saved_cams[cam_cnt], (char*)c + CAM_SAVE_OFF, CAM_SAVE_SIZE);
        cams[cam_cnt++] = c;
    }

    ScopedFreeCam(void* lvl, const Vec3* fallback_pos, bool has_fallback_pos) {
        if (lvl) sync_clean_lut_layers(lvl);
        if (!is_freecam_enabled()) {
            restore_map(lvl);
            g_fc_inited    = false;
            g_fc_in_render = false;
            g_fc_main_cam  = nullptr;
            g_fc_last_ns   = 0;
            return;
        }
        if (!lvl || !g_base) return;
        void* lvl_cam = *(void**)((char*)lvl + 0xb0);
        if (!lvl_cam) return;

        ++g_fc_frame_seq;
        if (g_fc_frame_seq == 0u) g_fc_frame_seq = 1u;

        level = lvl;
        add_unique_cam(lvl_cam);
        add_unique_cam(get_renderer_camera());
        void* scene = *(void**)((char*)lvl + 0xa8);
        if (scene) add_unique_cam(*(void**)((char*)scene + 0x328));
        void* gscene = *(void**)(g_base + OFF_GLOBAL_SCENE_PTR);
        if (gscene) add_unique_cam(*(void**)((char*)gscene + 0x328));

        memcpy(saved_lvp, (char*)level + 0x37c, sizeof(saved_lvp));
        saved_far = *(float*)((char*)level + 0xb8);

        // Unlock ALL high-detail VisibilityZone big-chunk EntityGroups (hiding duplicate
        // low-poly proxies) + disable PVS + activate all non-proxy frustum-table entities!
        if (g_fc_override_level != level) g_fc_map_override_active = false;
        g_fc_override_level = level;
        g_fc_recover_main = false;
        g_fc_override_pvs = *(void**)((char*)level+0x960);
        if (orig_PvsUpdate) suspend_pvs(g_fc_override_pvs);
        if (!g_fc_map_override_active) {
            set_all_visibility_zones_override(true);
            force_all_level_entities_visible(level);
            g_fc_map_override_active = true;
            FC_LOGI("FreeCam active -> unlocked high-detail VisibilityZones (proxies hidden) & PVS");
        }

        uint64_t now_ns = mono_ns();
        if (!g_fc_inited) {
            Vec3 cpos = *(const Vec3*)((const char*)lvl_cam + 0x20);
            Vec3 cfwd = *(const Vec3*)((const char*)lvl_cam + 0x40);
            if (!valid_vec3(cpos)) {
                cpos = (has_fallback_pos && fallback_pos) ? *fallback_pos : Vec3{0.f, 0.f, 5.f};
            }
            float flen = sqrtf(cfwd.x * cfwd.x + cfwd.y * cfwd.y + cfwd.z * cfwd.z);
            if (!valid_vec3(cfwd) || flen < 0.1f) {
                cfwd = {0.f, -1.f, 0.f};
            } else {
                cfwd.x /= flen; cfwd.y /= flen; cfwd.z /= flen;
            }
            float init_fov = *(const float*)((const char*)lvl_cam + 0x188);
            g_fc_fov     = (isfinite(init_fov) && init_fov >= 0.6f && init_fov <= 1.5f)
                         ? clampf(init_fov, 0.85f, 1.25f) : 1.0472f;
            g_fc_pos     = cpos;
            g_fc_yaw     = atan2f(cfwd.y, cfwd.x);
            g_fc_pitch   = asinf(clampf(cfwd.z, -0.995f, 0.995f));
            g_fc_last_ns = now_ns;
            g_fc_inited  = true;
            pthread_mutex_lock(&g_mu);
            g_in_look_dyaw   = 0.0f;
            g_in_look_dpitch = 0.0f;
            pthread_mutex_unlock(&g_mu);
        }

        float dt_sec = 0.0167f;
        if (g_fc_last_ns > 0 && now_ns > g_fc_last_ns) {
            dt_sec = clampf((float)(now_ns - g_fc_last_ns) * 1e-9f, 0.001f, 0.05f);
        }
        g_fc_last_ns = now_ns;

        float mf, mr, mu, spd, dyaw, dpitch;
        pthread_mutex_lock(&g_mu);
        mf     = g_in_move_fwd;
        mr     = g_in_move_right;
        mu     = g_in_move_up;
        spd    = g_in_speed_mps;
        dyaw   = g_in_look_dyaw;
        dpitch = g_in_look_dpitch;
        g_in_look_dyaw   = 0.0f;
        g_in_look_dpitch = 0.0f;
        pthread_mutex_unlock(&g_mu);

        g_fc_yaw   += dyaw;
        if (g_fc_yaw >  3.14159265f) g_fc_yaw -= 6.2831853f;
        if (g_fc_yaw < -3.14159265f) g_fc_yaw += 6.2831853f;
        g_fc_pitch = clampf(g_fc_pitch + dpitch, -1.52f, 1.52f);

        float cp = cosf(g_fc_pitch), sp = sinf(g_fc_pitch);
        float cy = cosf(g_fc_yaw),   sy = sinf(g_fc_yaw);
        Vec3 fwd   = { cp * cy, cp * sy, sp };
        Vec3 right = { sy, -cy, 0.0f };
        Vec3 up    = { -sp * cy, -sp * sy, cp };

        float step = spd * dt_sec;
        g_fc_pos.x += (fwd.x * mf + right.x * mr) * step;
        g_fc_pos.y += (fwd.y * mf + right.y * mr) * step;
        g_fc_pos.z += (fwd.z * mf + mu) * step;

        // Generous far clip plane (8000m) for full-track high-altitude panorama with zero slicing
        float desired_far = fmaxf(saved_far, 8000.0f);
        *(float*)((char*)level + 0xb8) = desired_far;

        Quat q = basis_to_jet_quat(fwd, right, up);
        auto fn_upd_mats = (void(*)(void*))(g_base + OFF_CAMERA_UPDATE_MATS);
        for (int i = 0; i < cam_cnt; ++i) {
            *(Vec3*)((char*)cams[i] + 0x20)  = g_fc_pos;
            *(Quat*)((char*)cams[i] + 0x2c)  = q;
            *(float*)((char*)cams[i] + 0x188) = g_fc_fov;
            *(float*)((char*)cams[i] + 0x190) = desired_far;
            *((uint8_t*)cams[i] + 0x3c)      = 1;
            *((uint8_t*)cams[i] + 0x17c)     = 1;
            fn_upd_mats(cams[i]);
        }
        memcpy((char*)level + 0x37c, (char*)lvl_cam + 0x13c, sizeof(saved_lvp));

        g_fc_main_cam  = lvl_cam;
        g_fc_in_render = true;
        active = true;
    }

    ~ScopedFreeCam() {
        if (active && level) {
            g_fc_in_render = false;
            g_fc_main_cam  = nullptr;
            *(float*)((char*)level + 0xb8) = saved_far;
            for (int i = 0; i < cam_cnt; ++i) {
                if (cams[i]) memcpy((char*)cams[i] + CAM_SAVE_OFF, saved_cams[i], CAM_SAVE_SIZE);
            }
            memcpy((char*)level + 0x37c, saved_lvp, sizeof(saved_lvp));
        }
    }
};

// Completely disable GameLevel::UpdateFrustumVisibility culling during Free Cam;
// restored cleanly on Free Cam exit by ScopedFreeCam.
static void hook_UpdateFrustumVis(void* level) {
    if (g_fc_map_override_active && level==g_fc_override_level) return;
    orig_UpdateFrustumVis(level);
}

// Block PVS::Update (0x0131b200) during Free Cam so GameLevel::Update never re-enables PVS
// or hides map submeshes based on the player car's cell!
static void hook_PvsUpdate(void* pvs_obj) {
    if (g_fc_map_override_active && pvs_obj && pvs_obj==g_fc_override_pvs) {
        suspend_pvs(pvs_obj);
        return;
    }
    orig_PvsUpdate(pvs_obj);
}

// Smart Free Cam scene culling (high-altitude full-track panorama with low GPU/CPU load!):
// scene+0x340 bitmask:
//   bit 0 (0x01) = Frustum culling (KEEP ON in FreeCam -> culls everything behind/off-screen!)
//   bit 1 (0x02) = Small-object hard distance culling
//   bit 2 (0x04) = Screen-size pixel culling (KEEP ON only for tiny <8m clutter props!)
//   bit 3 (0x08) = Street-level OccluderEntity culling (CLEAR -> prevents holes from above!)
//   bit 4 (0x10) = Linear radius-vs-distance culling
using FnSceneCullModel = uint32_t(*)(void* scene, void* model);
static FnSceneCullModel orig_SceneCullModel = nullptr;

static uint32_t hook_SceneCullModel(void* scene, void* model) {
    if (g_fc_in_render && scene && model) {
        if (g_fc_render_pass == 0) {
            uint8_t sv_flags = *((uint8_t*)scene + 0x340);
            float rad = *(float*)((char*)model + 0x14);
            bool keep_large_or_veh = is_vehicle_model(model) || !(rad < 8.0f);
            // Large track/terrain/building chunks & vehicles: frustum cull ONLY (zero pop-out!).
            // Tiny roadside clutter (<8m radius): frustum + screen-size cull (saves huge drawcalls
            // from high-altitude panorama, smoothly pops in when FreeCam flies down close!).
            uint8_t masked = keep_large_or_veh ? (uint8_t)(sv_flags & 0x01u)
                                               : (uint8_t)(sv_flags & 0x05u);
            *((uint8_t*)scene + 0x340) = masked;
            uint32_t res = orig_SceneCullModel(scene, model);
            *((uint8_t*)scene + 0x340) = sv_flags;
            return res;
        } else {
            // ShadowMap / Paraboloid / RoadReflection: preserve model+0x18 (FreeCam distance)!
            float sv_dist = *(float*)((char*)model + 0x18);
            uint32_t res = orig_SceneCullModel(scene, model);
            *(float*)((char*)model + 0x18) = sv_dist;
            return res;
        }
    }
    return orig_SceneCullModel(scene, model);
}

// Smart camera-driven LOD during Free Cam:
// - Main pass (g_fc_render_pass == 0): runs native Model::UpdateLOD strictly against Free Cam
//   distance (model+0x18 written by hook_SceneCullModel) -> distant track chunks naturally drop
//   to clean low-poly LODs from high altitude (massive GPU savings!), while anything near the
//   Free Cam anywhere on the track immediately switches to full LOD 1!
// - Auxiliary passes (ShadowMap/Paraboloid/RoadReflection, g_fc_render_pass != 0): save & restore
//   model+0x88/0x8c so player-centered passes NEVER downgrade map/vehicle LODs!
using FnModelUpdateLod = void(*)(void* model);
static FnModelUpdateLod orig_ModelUpdateLod = nullptr;

static void hook_ModelUpdateLod(void* model) {
    if (g_fc_in_render && model && g_fc_render_pass != 0) {
        uint32_t sv_lod  = *(uint32_t*)((char*)model + 0x88);
        int32_t  sv_bias = *(int32_t*)((char*)model + 0x8c);
        orig_ModelUpdateLod(model);
        *(uint32_t*)((char*)model + 0x88) = sv_lod;
        *(int32_t*)((char*)model + 0x8c)  = sv_bias;
        return;
    }
    orig_ModelUpdateLod(model);
}

// Strip transient gameplay lens filters (DoF, isoBlur, radial/nitro/portal blur, droplets)
// during Free Cam while keeping track environmental PostFX (LUT Layer 0, tone mapping, lightshafts, SSAO)!
using FnBuildPostFXChain = void(*)(void* level, void* out_vec, uint8_t* flags);
static FnBuildPostFXChain orig_BuildPostFXChain = nullptr;

static void hook_BuildPostFXChain(void* level, void* out_vec, uint8_t* flags) {
    if (flags && should_clean_filters()) {
        uint8_t local_flags[16];
        memcpy(local_flags, flags, sizeof(local_flags));
        local_flags[2] = 0; // _depthoffield.xml
        local_flags[3] = 0; // _isoblur*.xml (wreck/portal blur)
        local_flags[4] = 0; // postfx_radialblur*.xml (speed/nitro/portal blur & stretch)
        local_flags[7] = 0; // postfx_droplets_distorsion.xml (water/portal lens distortion)
        // Preserved: [5] lightshaft, [6] ssao, [8] tone_mapping, [9] postfx_LUT (Layer 0 AMBIENT)!
        orig_BuildPostFXChain(level, out_vec, local_flags);
        return;
    }
    orig_BuildPostFXChain(level, out_vec, flags);
}

// Suppress screenOil / takedown & portal lens distortion pass during Free Cam when clean filters is enabled
using FnRenderScreenOil = void(*)(void* level);
static FnRenderScreenOil orig_RenderScreenOil = nullptr;

static void hook_RenderScreenOil(void* level) {
    if (should_clean_filters()) return;
    orig_RenderScreenOil(level);
}

// Hide ALL in-game HUD when [70] hide_game_hud is active (preserves GS_Pause).
// Long-press stealth hides mod HUD only and no longer touches Game HUD.
using FnInGameHudRender = void(*)(void* hud);
static FnInGameHudRender orig_InGameHudRender = nullptr;

static void hook_InGameHudRender(void* hud) {
    const EngineConfig ec = ecfg_snapshot();
    if (ec.hide_game_hud != 0) {
        return;
    }
    orig_InGameHudRender(hud);
}

// Suppress system-triggered auto-pause (e.g. starting screen recording, pulling down
// Quick Settings or Game Assistant sidebar, transient focus loss / Activity onPause)
// in ALL modes (normal race, Cinema Mode, Time Freeze, Free Cam) while keeping manual
// Pause button / Back key / controller Pause 100% functional.
static thread_local int g_in_app_suspend = 0;

using FnGameAppOnSuspend = void(*)(void* app);
static FnGameAppOnSuspend orig_GameAppOnSuspend = nullptr;

static void hook_GameAppOnSuspend(void* app) {
    ++g_in_app_suspend;
    orig_GameAppOnSuspend(app);
    --g_in_app_suspend;
}

using FnInGameSuspend = void(*)(void* self);
static FnInGameSuspend orig_InGameSuspend0 = nullptr;
static FnInGameSuspend orig_InGameSuspend1 = nullptr;

static void hook_InGameSuspend0(void* self) {
    ++g_in_app_suspend;
    if (orig_InGameSuspend0) orig_InGameSuspend0(self);
    --g_in_app_suspend;
}

static void hook_InGameSuspend1(void* self) {
    ++g_in_app_suspend;
    if (orig_InGameSuspend1) orig_InGameSuspend1(self);
    --g_in_app_suspend;
}

using FnInGameHudPause = void(*)(void* hud);
static FnInGameHudPause orig_InGameHudPause = nullptr;

static void hook_InGameHudPause(void* hud) {
    uintptr_t lr = (uintptr_t)__builtin_return_address(0);
    uintptr_t lr_off = (g_base && lr >= g_base) ? (lr - g_base) : 0;
    const bool is_auto_pause = (g_in_app_suspend > 0) ||
                               (lr_off == 0x009d2850u) ||
                               (lr_off == 0x0112113cu) ||
                               (lr_off == 0x009ce468u);
    if (is_auto_pause) {
        FC_LOGI("Suppressed system auto-pause (InGameHUD::Pause lr=+0x%lx susp=%d)",
                (unsigned long)lr_off, g_in_app_suspend);
        return;
    }
    if (is_freecam_enabled()) {
        FC_LOGI("Suppressed pause (InGameHUD::Pause lr=+0x%lx) while FreeCam is active",
                (unsigned long)lr_off);
        return;
    }
    orig_InGameHudPause(hud);
}

// In Free Cam (when HUD is not globally hidden), keep Minimap visible while hiding swaying 3D Top HUD.
using FnDrawTopHud = void(*)(void* gmr);
static FnDrawTopHud orig_DrawTopHud = nullptr;

static void hook_DrawTopHud(void* gmr) {
    if (is_freecam_enabled()) {
        if (gmr && g_base && *((uint8_t*)gmr + 0xa5a1) && *((uint8_t*)gmr + 0xa5a2)) {
            ((void(*)(void*))(g_base + OFF_MINIMAP_RENDER))((char*)gmr + 0xaba8);
        }
        return;
    }
    orig_DrawTopHud(gmr);
}

using FnHudGuiRender = void(*)(void* layer, uint32_t dt);
static FnHudGuiRender orig_HudGuiRender = nullptr;

static void hook_HudGuiRender(void* layer, uint32_t dt) {
    if (is_freecam_enabled()) return;
    orig_HudGuiRender(layer, dt);
}

// Hide right-side stunt/achievement counter HUD during Free Cam.
using FnStuntHudRender = void(*)(void* stunt_hud);
static FnStuntHudRender orig_StuntHudRender = nullptr;

static void hook_StuntHudRender(void* stunt_hud) {
    if (is_freecam_enabled()) return;
    orig_StuntHudRender(stunt_hud);
}

struct FreeCamHookStatus {
    bool allHud;
    bool hudPause;
    bool appSusp;
    bool topHud;
    bool guiHud;
    bool stuntHud;
    bool frustum;
    bool pvsUpd;
    bool visZone;
    bool sceneCull;
    bool modelLod;
    bool postFx;
    bool screenOil;
    bool lutLayer;
    bool wreckFx;
};

static FreeCamHookStatus install_hooks(uintptr_t base) {
    g_base = base;
    FreeCamHookStatus st{};
    st.allHud    = a8hook::install_hook((void*)(base + OFF_INGAME_HUD_RENDER),
                                        (void*)hook_InGameHudRender, (void**)&orig_InGameHudRender);
    st.hudPause  = a8hook::install_hook((void*)(base + OFF_INGAME_HUD_PAUSE),
                                        (void*)hook_InGameHudPause, (void**)&orig_InGameHudPause);
    bool okAppS  = a8hook::install_hook((void*)(base + OFF_GAMEAPP_ON_SUSPEND),
                                        (void*)hook_GameAppOnSuspend, (void**)&orig_GameAppOnSuspend);
    bool okIgS0  = a8hook::patch_vtable_slot(base + OFF_INGAME_SUSPEND_VT0, 0,
                                             (void*)hook_InGameSuspend0, (void**)&orig_InGameSuspend0);
    bool okIgS1  = a8hook::patch_vtable_slot(base + OFF_INGAME_SUSPEND_VT1, 0,
                                             (void*)hook_InGameSuspend1, (void**)&orig_InGameSuspend1);
    st.appSusp   = okAppS && okIgS0 && okIgS1;
    st.topHud    = a8hook::install_hook((void*)(base + OFF_GMR_DRAW_TOP_HUD),
                                        (void*)hook_DrawTopHud, (void**)&orig_DrawTopHud);
    st.guiHud    = a8hook::install_short_call((void*)(base + OFF_HUD_GUI_REND_CALL),
                                              (void*)hook_HudGuiRender, (void**)&orig_HudGuiRender);
    st.stuntHud  = a8hook::install_hook((void*)(base + OFF_STUNT_HUD_RENDER),
                                        (void*)hook_StuntHudRender, (void**)&orig_StuntHudRender);
    st.frustum   = a8hook::install_hook((void*)(base + OFF_GAMELEVEL_FRUSTUM),
                                        (void*)hook_UpdateFrustumVis, (void**)&orig_UpdateFrustumVis);
    st.pvsUpd    = a8hook::install_hook((void*)(base + OFF_PVS_UPDATE),
                                        (void*)hook_PvsUpdate, (void**)&orig_PvsUpdate);
    st.visZone   = a8hook::install_hook((void*)(base + OFF_VISCTRL_UPDATE_ZONE),
                                        (void*)hook_VisCtrlUpdateZone, (void**)&orig_VisCtrlUpdateZone);
    st.sceneCull = a8hook::install_hook((void*)(base + OFF_SCENE_CULL_MODEL),
                                        (void*)hook_SceneCullModel, (void**)&orig_SceneCullModel);
    st.modelLod  = a8hook::install_hook((void*)(base + OFF_MODEL_UPDATE_LOD),
                                        (void*)hook_ModelUpdateLod, (void**)&orig_ModelUpdateLod);
    st.postFx    = a8hook::install_hook((void*)(base + OFF_BUILD_POSTFX_CHAIN),
                                        (void*)hook_BuildPostFXChain, (void**)&orig_BuildPostFXChain);
    st.screenOil = a8hook::install_hook((void*)(base + OFF_RENDER_SCREEN_OIL),
                                        (void*)hook_RenderScreenOil, (void**)&orig_RenderScreenOil);
    st.lutLayer  = a8hook::install_hook((void*)(base + OFF_LUT_SET_LAYER_ENABLED),
                                        (void*)hook_LutSetLayerEnabled, (void**)&orig_LutSetLayerEnabled);
    bool wrkStart = a8hook::install_hook((void*)(base + OFF_WRECK_FX_START),
                                         (void*)hook_WreckFxStart, (void**)&orig_WreckFxStart);
    bool wrkUpd   = a8hook::install_hook((void*)(base + OFF_WRECK_FX_UPDATE),
                                         (void*)hook_WreckFxUpdate, (void**)&orig_WreckFxUpdate);
    st.wreckFx = wrkStart && wrkUpd;
    FC_LOGI("FreeCam/HUD/LOD/Filter hooks: allHud=%d pause=%d appSusp=%d top=%d gui=%d stunt=%d frust=%d pvs=%d visZ=%d cull=%d lod=%d pfx=%d oil=%d lut=%d wrkFx=%d",
            (int)st.allHud, (int)st.hudPause, (int)st.appSusp, (int)st.topHud, (int)st.guiHud, (int)st.stuntHud, (int)st.frustum, (int)st.pvsUpd,
            (int)st.visZone, (int)st.sceneCull, (int)st.modelLod, (int)st.postFx, (int)st.screenOil,
            (int)st.lutLayer, (int)st.wreckFx);
    return st;
}

} // namespace a8fc
