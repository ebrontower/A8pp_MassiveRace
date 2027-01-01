#pragma once
// A8++ v4.0.0 ARM64 Live Cheat & Physics Fun Engine + Pre-Race Cutscene/Countdown Skip
// All offsets verified directly on libmyAndroid.so (A8++ v4.0.0 arm64-v8a).
// Strictly gated to Offline Single-Player modes (Quick Race, Career, Mastery, Moto Blitz, etc.).
// Automatically bypassed & restored in Multiplayer (MP/WiFi/Ranked) and Online TLE/Tournament events.
// Live-tunable from the companion GUI without restarting the game.

#include <android/log.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "arm64_hook.h"
#include "a8pp_config.h"

#define CHT_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_CHEAT", __VA_ARGS__)
#define CHT_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_CHEAT", __VA_ARGS__)

namespace a8cheat {

// Verified libmyAndroid.so offsets
static constexpr uint64_t OFF_VEH_SET_WRECKED        = 0x014deac0; // VehicleEntity::SetWrecked(racer, reason)
static constexpr uint64_t OFF_VEH_ON_COLLISION       = 0x014dfc3c; // VehicleEntity::OnCollision(racer, colInfo)
static constexpr uint64_t OFF_VEH_APPLY_TAKEDOWN     = 0x014e081c; // VehicleEntity::ApplyTakedown(victim, takedownInfo)
static constexpr uint64_t OFF_NITRO_UPDATE           = 0x0054ef68; // NitroController::Update(nitro, dt_ms)
static constexpr uint64_t OFF_NITRO_ADD              = 0x0054eb2c; // NitroController::AddNitro(nitro, delta, source, unused)
static constexpr uint64_t OFF_NITRO_ADD_SUPERCHARGE  = 0x0054ec80; // NitroController::AddBikeSupercharge(nitro, delta, source, unused)
static constexpr uint64_t OFF_NITRO_TORQUE_CALLSITE  = 0x014ddc28; // bl 0x54e640 inside VehicleEntity::Update (nitro thrust)

// Pre-race Cutscene & 3-2-1 Countdown Skip (verified prologues: 0 PC-rel insns in first 4 insns)
static constexpr uint64_t OFF_RACE_START_CINEMATIC_SP = 0x006249fc; // Race::StartCinematicSP(race)
static constexpr uint64_t OFF_RACE_STOP_CD3           = 0x00624d20; // Race::StopCountdown3(race)
static constexpr uint64_t OFF_RACE_STOP_CD2           = 0x00624e7c; // Race::StopCountdown2(race)
static constexpr uint64_t OFF_RACE_STOP_CD1           = 0x00624fd8; // Race::StopCountdown1(race)
static constexpr uint64_t OFF_TRACK_GET_CD1           = 0x005ef74c; // RaceTrack::GetCountdown1(track, numRacers)
static constexpr uint64_t OFF_SEQ_SET_PLAYING         = 0x01b8c408; // Sequence::SetPlaying(seq, bool)
static constexpr uint64_t OFF_START_SEQ_SP_UPDATE     = 0x00afd554; // RaceStartSequenceSP::Update(startSeq)
static constexpr uint64_t OFF_GLOBAL_PROFILE_MGR      = 0x028e3348; // ProfileManager*
static constexpr uint64_t OFF_PROFILE_MGR_GET         = 0x0136f2bc; // ProfileManager::GetProfile()
static constexpr uint64_t OFF_GLOBAL_RADIO_MGR        = 0x028e32d8; // RadioManager*
static constexpr uint64_t OFF_RADIO_MGR_START         = 0x011216f0; // RadioManager::StartRadio(station)

static constexpr uintptr_t OFF_ASPHALT_CAR_VT        = 0x02784368; // AsphaltCar primary vtable (+0x188 ClampMaxSpeed, +0x1d0 SetWheelForces)
static constexpr uintptr_t OFF_ASPHALT_BIKE_VT       = 0x027802e8; // AsphaltBike primary vtable (+0x188 ClampMaxSpeed, +0x1d0 SetWheelForces)
static constexpr uintptr_t OFF_BULLET_RB_VT          = 0x028779c0; // BulletRigidBody primary vtable (+0x20 GetOrientation, +0xd8 ApplyCentralForce, +0x158 SetGravity)
static constexpr uintptr_t OFF_CAR_AI_VT             = 0x0277bd60; // CarAI primary vtable (autopilot cruise target @ +0x24c/+0x250)
static constexpr uintptr_t OFF_BIKE_AI_VT            = 0x0277bf30; // BikeAI primary vtable (+0xb8 ComputeThrottle 0x46cba0)
static constexpr uint64_t  OFF_GLOBAL_PLAYER_CTRL    = 0x028e36d0; // PlayerController* (+0x20 autoPilotMode, +0x40 m_aiController)
static constexpr uint64_t  OFF_QUAT_ROTATE_VEC       = 0x0042f3c4; // quat_rotate_vec(q, localVec, outWorldVec)
static constexpr uint64_t  OFF_GLOBAL_FWD_AXIS_PTR   = 0x028c19f8; // Vec3f** unit forward axis (used by VehicleEntity nitro thrust @ 0x14ddbe4)
static constexpr int32_t   TOP_SPEED_UNLIMITED       = 505;        // Rightmost slider sentinel for unlimited top speed
static constexpr uint64_t  OFF_RTTI_VEHICLE_ENTITY   = 0x028e36d8; // RTTI type_info for VehicleEntity
static constexpr uint64_t  OFF_GLOBAL_GAMELEVEL      = 0x028e32a8; // GameLevel*
static constexpr uint64_t  OFF_GLOBAL_GARAGE_SCENE   = 0x028e7140; // GarageScene* (non-null in menu/garage)
// Verified from RaceSetupSP ctor (0x00aff410 -> 0x027de568+0x10) and RaceSetupMP ctors (0x01167e98, 0x01167ee8):
// RaceSetupBase vtable layout: +0x00 dtor, +0x08 deleting dtor (NEVER call as Cast!),
// +0x28 IsA(rtti), +0x30 Cast(rtti), +0x38 GetClassName(), +0x40 GetTypeId(), +0xa0 GetGameMode (0x00afdf54).
static constexpr uintptr_t OFF_RACESETUP_SP_VT       = 0x027de578; // RaceSetupSP primary vtable
static constexpr uintptr_t OFF_RACESETUP_MP_VT1      = 0x028467b8; // RaceSetupMP primary vtable #1
static constexpr uintptr_t OFF_RACESETUP_MP_VT2      = 0x028468f8; // RaceSetupMP primary vtable #2
static constexpr uintptr_t OFF_RACESETUP_GET_GM_FN   = 0x00afdf54; // RaceSetupBase::GetGameMode (vtable +0xa0)
static constexpr uint64_t  OFF_RTTI_RACESETUP_SP     = 0x028e76d8; // RTTI type_info for RaceSetupSP
static constexpr uint64_t  OFF_RTTI_RACESETUP_MP     = 0x028f2c38; // RTTI type_info for RaceSetupMPBase

struct Vec3f  { float x, y, z; };
struct Quat4f { float x, y, z, w; };

struct TakedownInfo {
    uint32_t type;       // +0x00 (9 = ram takedown, 8 = slam)
    float    rel_pos[3]; // +0x04
    float    impulse[3]; // +0x10
    uint32_t pad;        // +0x1c
    void*    attacker;   // +0x20 (VehicleEntity*)
};
static_assert(sizeof(TakedownInfo) == 0x28, "TakedownInfo size mismatch");

struct WheelSuspBase {
    float stiffness;
    float damp_comp;
    float damp_relax;
    float max_force;
};

struct HitCooldown {
    void*    body;
    uint64_t ms;
};

static uintptr_t        g_base              = 0;
static volatile int32_t g_sp_allowed        = 0; // Fail-closed: only 1 in verified offline SP races
static void*            g_last_blocked_race = nullptr;
static void*            g_player_racer      = nullptr;
static void*            g_player_veh        = nullptr;
static void*            g_player_body       = nullptr;
static void*            g_player_nitro      = nullptr;

// Recorded vanilla baseline for the current player vehicle instance so mass scaling
// is 100% reversible & live-tunable without ever drifting or bottoming out suspension.
static void*         g_mass_tracked_veh  = nullptr;
static void*         g_mass_tracked_body = nullptr;
static float         g_base_mass         = 0.0f;
static int           g_base_wheel_count  = 0;
static WheelSuspBase g_base_wheels[8]    = {};
static float         g_applied_mass_scale = 1.0f;

// Recorded vanilla CarAI autopilot cruise speed targets (+0x24c, +0x250) so scaling is 100% reversible
static void*         g_ap_tracked_ai  = nullptr;
static float         g_ap_base_spd0   = 0.0f;
static float         g_ap_base_spd1   = 0.0f;
static int32_t       g_ap_applied_pct = 100;

static constexpr int HIT_CD_CAP = 32;
static HitCooldown g_hit_cd[HIT_CD_CAP] = {};
static uint32_t    g_hit_cd_cursor      = 0;

static uint64_t mono_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
}

// Helper for ARM64 sret (x8) 1-argument virtual methods (GetWorldPos, GetLinearVelocity)
static inline void call_x8_1(uintptr_t fn_addr, void* out_buf, void* arg0) {
    register void* x0 asm("x0") = arg0;
    register void* x8 asm("x8") = out_buf;
    register uintptr_t x16 asm("x16") = fn_addr;
    asm volatile("blr x16"
                 : "+r"(x0), "+r"(x8)
                 : "r"(x16)
                 : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11",
                   "x12", "x13", "x14", "x15", "x17", "x30",
                   "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
                   "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
                   "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
                   "cc", "memory");
}

static inline bool is_bullet_rigid_body(const void* body) {
    return body && g_base && (*(const uintptr_t*)body == (g_base + OFF_BULLET_RB_VT));
}

static inline float rb_get_mass(void* body) {
    if (!is_bullet_rigid_body(body)) return 0.0f;
    void** vt = *(void***)body;
    return ((float(*)(void*))vt[0x140 / 8])(body);
}

static inline void rb_set_mass(void* body, float mass) {
    if (!is_bullet_rigid_body(body) || !isfinite(mass) || mass <= 1.0f) return;
    void** vt = *(void***)body;
    ((void(*)(void*, float))vt[0x148 / 8])(body, mass);
}

static inline bool rb_get_pos(void* body, Vec3f& out) {
    if (!is_bullet_rigid_body(body)) return false;
    void** vt = *(void***)body;
    call_x8_1((uintptr_t)vt[0x70 / 8], &out, body);
    return isfinite(out.x) && isfinite(out.y) && isfinite(out.z);
}

static inline bool rb_get_vel(void* body, Vec3f& out) {
    if (!is_bullet_rigid_body(body)) return false;
    void** vt = *(void***)body;
    call_x8_1((uintptr_t)vt[0xa0 / 8], &out, body);
    return isfinite(out.x) && isfinite(out.y) && isfinite(out.z);
}

static inline void rb_set_vel(void* body, const Vec3f& vel) {
    if (!is_bullet_rigid_body(body) || !isfinite(vel.x) || !isfinite(vel.y) || !isfinite(vel.z)) return;
    void** vt = *(void***)body;
    ((void(*)(void*, const Vec3f*))vt[0x90 / 8])(body, &vel);
}

static inline void call_x8_2(uintptr_t fn_addr, void* out_buf, const void* arg0, const void* arg1) {
    register const void* x0 asm("x0") = arg0;
    register const void* x1 asm("x1") = arg1;
    register void*       x8 asm("x8") = out_buf;
    register uintptr_t  x16 asm("x16") = fn_addr;
    asm volatile("blr x16"
                 : "+r"(x0), "+r"(x1), "+r"(x8)
                 : "r"(x16)
                 : "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11",
                   "x12", "x13", "x14", "x15", "x17", "x30",
                   "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
                   "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
                   "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
                   "cc", "memory");
}

static inline void rb_apply_impulse(void* body, const Vec3f& imp, const Vec3f& rel) {
    if (!is_bullet_rigid_body(body) || !isfinite(imp.x) || !isfinite(imp.y) || !isfinite(imp.z)) return;
    void** vt = *(void***)body;
    ((void(*)(void*, const Vec3f*, const Vec3f*))vt[0xc8 / 8])(body, &imp, &rel);
}

static inline void rb_apply_central_force(void* body, const Vec3f& force) {
    if (!is_bullet_rigid_body(body) || !isfinite(force.x) || !isfinite(force.y) || !isfinite(force.z)) return;
    void** vt = *(void***)body;
    ((void(*)(void*, const Vec3f*))vt[0xd8 / 8])(body, &force);
}

static inline bool rb_get_forward(void* body, Vec3f& out) {
    if (!is_bullet_rigid_body(body) || !g_base) return false;
    Quat4f q{0.f, 0.f, 0.f, 1.f};
    void** vt = *(void***)body;
    call_x8_1((uintptr_t)vt[0x20 / 8], &q, body);
    if (!isfinite(q.x) || !isfinite(q.y) || !isfinite(q.z) || !isfinite(q.w)) return false;
    const Vec3f* fwd_local = *(const Vec3f**)(g_base + OFF_GLOBAL_FWD_AXIS_PTR);
    if (!fwd_local) return false;
    call_x8_2(g_base + OFF_QUAT_ROTATE_VEC, &out, &q, fwd_local);
    if (!isfinite(out.x) || !isfinite(out.y) || !isfinite(out.z)) return false;
    float len = sqrtf(out.x * out.x + out.y * out.y + out.z * out.z);
    if (len < 1e-4f) return false;
    out.x /= len; out.y /= len; out.z /= len;
    return true;
}

static inline bool veh_any_wheel_grounded(void* veh) {
    if (!veh) return false;
    uintptr_t wbeg = *(uintptr_t*)((char*)veh + 0xa0);
    uintptr_t wend = *(uintptr_t*)((char*)veh + 0xa8);
    if (!wbeg || wend <= wbeg) return false;
    size_t n = (wend - wbeg) >> 3;
    if (n > 8) n = 8;
    void** warr = (void**)wbeg;
    for (size_t i = 0; i < n; ++i) {
        char* w = (char*)warr[i];
        if (w && *(void**)(w + 0x50) != nullptr) return true;
    }
    return false;
}

static inline float veh_get_wheel_radius(void* veh) {
    if (!veh) return 0.34f;
    uintptr_t wbeg = *(uintptr_t*)((char*)veh + 0xa0);
    uintptr_t wend = *(uintptr_t*)((char*)veh + 0xa8);
    if (!wbeg || wend <= wbeg) return 0.34f;
    char* w0 = *(char**)wbeg;
    if (!w0) return 0.34f;
    float r = *(float*)(w0 + 0xd8);
    if (!isfinite(r) || r < 0.20f) return 0.20f;
    if (r > 0.70f) return 0.70f;
    return r;
}

static inline bool veh_is_drifting(void* veh) {
    if (!veh) return false;
    void* drift = *(void**)((char*)veh + 0x958);
    if (!drift) return false;
    return (*((uint8_t*)drift + 0x50) != 0) || (*((uint8_t*)drift + 0x28) != 0);
}

static inline void* cast_to_vehicle_entity(void* obj) {
    if (!obj || !g_base) return nullptr;
    void** vt = *(void***)obj;
    if (!vt || !vt[0x08 / 8]) return nullptr;
    auto fnCast = (void*(*)(void*, void*))vt[0x08 / 8];
    return fnCast(obj, (void*)(g_base + OFF_RTTI_VEHICLE_ENTITY));
}

// Verified from Race::IsMultiplayer (0x6250d0) & CreateRewardProcessor (0xa4a700):
//   Offline SP whitelist: 0..10 (Career, Mastery, TagRaceSP, QuickRace, CarSeries,
//   R&D, Championship, ChampionshipCareer, SpecialEvent, MotoBlitz), 20 (MSSEvent), 21 (Minigame).
//   Blocked: 11,12,13,15 = Multiplayer (MP/WiFi/Ranked/TournamentMP),
//            14,16       = TournamentSP / TLE online leaderboard cups,
//            17..19      = reserved/online event types.
static inline bool is_launch_type_offline_sp(uint32_t lt) {
    return (lt <= 10u) || (lt == 20u) || (lt == 21u);
}

static inline bool is_race_singleplayer_allowed(void* race) {
    if (!race) return false;
    uint32_t lt = *(uint32_t*)((char*)race + 0xdc);
    return is_launch_type_offline_sp(lt);
}

static inline bool is_race_setup_sp(void* race_setup) {
    if (!race_setup || !g_base) return false;
    uintptr_t vt = *(uintptr_t*)race_setup;
    if (vt == (g_base + OFF_RACESETUP_SP_VT)) return true;
    if (vt == (g_base + OFF_RACESETUP_MP_VT1) || vt == (g_base + OFF_RACESETUP_MP_VT2)) return false;
    void** vtbl = (void**)vt;
    if (!vtbl) return false;
    // Guard against non-RaceSetup objects: verify shared RaceSetupBase::GetGameMode at +0xa0
    // before calling RTTI Cast at +0x30 (note: +0x08 is the deleting destructor!).
    if (vtbl[0xa0 / 8] != (void*)(g_base + OFF_RACESETUP_GET_GM_FN)) return false;
    auto fnCast = (void*(*)(void*, void*))vtbl[0x30 / 8];
    if (!fnCast) return false;
    if (fnCast(race_setup, (void*)(g_base + OFF_RTTI_RACESETUP_MP)) != nullptr) return false;
    return fnCast(race_setup, (void*)(g_base + OFF_RTTI_RACESETUP_SP)) != nullptr;
}

static inline bool is_singleplayer_allowed() {
    return __atomic_load_n(&g_sp_allowed, __ATOMIC_ACQUIRE) != 0;
}

static void restore_player_mass_and_suspension() {
    if (!g_mass_tracked_veh || !g_mass_tracked_body || g_base_mass <= 50.0f) return;
    if (fabsf(g_applied_mass_scale - 1.0f) <= 0.001f) return;
    if (!is_bullet_rigid_body(g_mass_tracked_body)) {
        g_applied_mass_scale = 1.0f;
        return;
    }
    rb_set_mass(g_mass_tracked_body, g_base_mass);
    uintptr_t wbeg = *(uintptr_t*)((char*)g_mass_tracked_veh + 0xa0);
    uintptr_t wend = *(uintptr_t*)((char*)g_mass_tracked_veh + 0xa8);
    if (wbeg && wend > wbeg && g_base_wheel_count > 0) {
        size_t n = (wend - wbeg) >> 3;
        if ((int)n > g_base_wheel_count) n = (size_t)g_base_wheel_count;
        void** warr = (void**)wbeg;
        for (size_t i = 0; i < n; ++i) {
            char* w = (char*)warr[i];
            if (!w) break;
            char* susp = w + 0x78;
            *(float*)(susp + 0x10) = g_base_wheels[i].stiffness;
            *(float*)(susp + 0x14) = g_base_wheels[i].damp_comp;
            *(float*)(susp + 0x18) = g_base_wheels[i].damp_relax;
            *(float*)(susp + 0x34) = g_base_wheels[i].max_force;
        }
    }
    g_applied_mass_scale = 1.0f;
    CHT_LOGI("Restored vanilla player mass & suspension (non-SP gate)");
}

static void restore_autopilot_speed_target() {
    if (!g_base || !g_ap_tracked_ai || g_ap_applied_pct == 100 || g_ap_base_spd0 <= 1.0f) return;
    void* pctrl = *(void**)(g_base + OFF_GLOBAL_PLAYER_CTRL);
    void* ai = pctrl ? *(void**)((char*)pctrl + 0x40) : nullptr;
    if (ai && ai == g_ap_tracked_ai && *(uintptr_t*)ai == (g_base + OFF_CAR_AI_VT)) {
        *(float*)((char*)ai + 0x24c) = g_ap_base_spd0;
        *(float*)((char*)ai + 0x250) = g_ap_base_spd1;
    }
    g_ap_applied_pct = 100;
}

static void sync_autopilot_speed_target(const EngineConfig& ec) {
    if (!g_base) return;
    void* pctrl = *(void**)(g_base + OFF_GLOBAL_PLAYER_CTRL);
    if (!pctrl) return;
    void* ai = *(void**)((char*)pctrl + 0x40);
    if (!ai || *(uintptr_t*)ai != (g_base + OFF_CAR_AI_VT)) return;

    if (g_ap_tracked_ai != ai) {
        float s0 = *(float*)((char*)ai + 0x24c);
        float s1 = *(float*)((char*)ai + 0x250);
        if (!isfinite(s0) || s0 < 10.0f || s0 > 5000.0f) return;
        if (!isfinite(s1) || s1 < 10.0f || s1 > 5000.0f) s1 = s0;
        g_ap_tracked_ai  = ai;
        g_ap_base_spd0   = s0;
        g_ap_base_spd1   = s1;
        g_ap_applied_pct = 100;
    }

    uint32_t ap_mode = *(uint32_t*)((char*)pctrl + 0x20);
    if (ap_mode == 1u && ec.cheat_top_speed_pct != 100) {
        if (ec.cheat_top_speed_pct >= TOP_SPEED_UNLIMITED) {
            *(float*)((char*)ai + 0x24c) = 999999.0f;
            *(float*)((char*)ai + 0x250) = 999999.0f;
        } else {
            float scale = (float)ec.cheat_top_speed_pct * 0.01f;
            float veh_cap = g_player_veh ? *(float*)((char*)g_player_veh + 0x310) : 0.0f;
            if (scale > 1.0f && isfinite(veh_cap) && veh_cap > 20.0f) {
                float target = fmaxf(g_ap_base_spd0, veh_cap) * scale;
                *(float*)((char*)ai + 0x24c) = target;
                *(float*)((char*)ai + 0x250) = target;
            } else {
                *(float*)((char*)ai + 0x24c) = fmaxf(15.0f, g_ap_base_spd0 * scale);
                *(float*)((char*)ai + 0x250) = fmaxf(15.0f, g_ap_base_spd1 * scale);
            }
        }
        g_ap_applied_pct = ec.cheat_top_speed_pct;
    } else if (g_ap_applied_pct != 100) {
        *(float*)((char*)ai + 0x24c) = g_ap_base_spd0;
        *(float*)((char*)ai + 0x250) = g_ap_base_spd1;
        g_ap_applied_pct = 100;
    }
}

static bool refresh_singleplayer_gate(void* level = nullptr) {
    if (!g_base) {
        __atomic_store_n(&g_sp_allowed, 0, __ATOMIC_RELEASE);
        return false;
    }
    if (*(void**)(g_base + OFF_GLOBAL_GARAGE_SCENE) != nullptr) {
        __atomic_store_n(&g_sp_allowed, 0, __ATOMIC_RELEASE);
        return false;
    }
    if (!level) level = *(void**)(g_base + OFF_GLOBAL_GAMELEVEL);
    if (!level) {
        __atomic_store_n(&g_sp_allowed, 0, __ATOMIC_RELEASE);
        return false;
    }
    void* race_setup = *(void**)((char*)level + 0x570);
    void* race       = *(void**)((char*)level + 0x5a8);
    bool ok = is_race_setup_sp(race_setup) && is_race_singleplayer_allowed(race);
    __atomic_store_n(&g_sp_allowed, ok ? 1 : 0, __ATOMIC_RELEASE);
    if (!ok) {
        restore_player_mass_and_suspension();
        restore_autopilot_speed_target();
        g_player_racer = nullptr;
        g_player_veh   = nullptr;
        g_player_body  = nullptr;
        g_player_nitro = nullptr;
        if (race_setup && race && g_last_blocked_race != race) {
            g_last_blocked_race = race;
            uint32_t lt = *(uint32_t*)((char*)race + 0xdc);
            CHT_LOGW("Multiplayer/Online event detected (setup=%p sp=%d launch=%u) -> cheats auto-disabled",
                     race_setup, (int)is_race_setup_sp(race_setup), lt);
        }
    }
    return ok;
}

static void reset(bool restart = false) {
    memset(g_hit_cd, 0, sizeof(g_hit_cd));
    g_hit_cd_cursor = 0;
    if (restart) {
        // In-race Restart reuses the same player Vehicle & BulletRigidBody!
        // Keep the true vanilla baseline (g_base_mass & g_base_wheels) so we NEVER
        // re-capture already-scaled mass/suspension and double-multiply on restart!
        // Setting g_applied_mass_scale = -1 forces a clean re-sync from true baseline.
        g_applied_mass_scale = -1.0f;
        g_ap_applied_pct     = -1;
        return;
    }
    __atomic_store_n(&g_sp_allowed, 0, __ATOMIC_RELEASE);
    g_last_blocked_race  = nullptr;
    g_player_racer       = nullptr;
    g_player_veh         = nullptr;
    g_player_body        = nullptr;
    g_player_nitro       = nullptr;
    g_mass_tracked_veh   = nullptr;
    g_mass_tracked_body  = nullptr;
    g_base_mass          = 0.0f;
    g_base_wheel_count   = 0;
    g_applied_mass_scale = 1.0f;
    g_ap_tracked_ai      = nullptr;
    g_ap_base_spd0       = 0.0f;
    g_ap_base_spd1       = 0.0f;
    g_ap_applied_pct     = 100;
    memset(g_base_wheels, 0, sizeof(g_base_wheels));
}

static bool hit_cooldown_ready(void* other_body, uint64_t now_ms, uint64_t cd_ms) {
    for (int i = 0; i < HIT_CD_CAP; ++i) {
        if (g_hit_cd[i].body == other_body) {
            if (now_ms >= g_hit_cd[i].ms && (now_ms - g_hit_cd[i].ms) < cd_ms) {
                return false;
            }
            g_hit_cd[i].ms = now_ms;
            return true;
        }
    }
    uint32_t idx = (g_hit_cd_cursor++) & (HIT_CD_CAP - 1);
    g_hit_cd[idx].body = other_body;
    g_hit_cd[idx].ms   = now_ms;
    return true;
}

static void sync_player_mass_and_suspension(const EngineConfig& ec) {
    if (!g_player_veh || !g_player_body) return;

    const float target_scale = (float)ec.cheat_mass_pct * 0.01f;

    // Detect brand-new player vehicle / rigid body instance (new race or respawn rebuild)
    if (g_mass_tracked_veh != g_player_veh || g_mass_tracked_body != g_player_body) {
        float cur_mass = rb_get_mass(g_player_body);
        if (!isfinite(cur_mass) || cur_mass < 50.0f || cur_mass > 1000000.0f) return;

        g_mass_tracked_veh   = g_player_veh;
        g_mass_tracked_body  = g_player_body;
        g_base_mass          = cur_mass;
        g_applied_mass_scale = 1.0f;
        g_base_wheel_count   = 0;

        uintptr_t wbeg = *(uintptr_t*)((char*)g_player_veh + 0xa0);
        uintptr_t wend = *(uintptr_t*)((char*)g_player_veh + 0xa8);
        if (wbeg && wend > wbeg) {
            size_t n = (wend - wbeg) >> 3;
            if (n > 8) n = 8;
            void** warr = (void**)wbeg;
            for (size_t i = 0; i < n; ++i) {
                char* w = (char*)warr[i];
                if (!w) break;
                char* susp = w + 0x78;
                g_base_wheels[i].stiffness  = *(float*)(susp + 0x10);
                g_base_wheels[i].damp_comp  = *(float*)(susp + 0x14);
                g_base_wheels[i].damp_relax = *(float*)(susp + 0x18);
                g_base_wheels[i].max_force  = *(float*)(susp + 0x34);
                ++g_base_wheel_count;
            }
        }
        CHT_LOGI("Captured player baseline: veh=%p body=%p baseMass=%.1f kg wheels=%d",
                 g_player_veh, g_player_body, g_base_mass, g_base_wheel_count);
    }

    bool need_sync = (fabsf(target_scale - g_applied_mass_scale) > 0.001f);
    if (!need_sync && g_base_mass > 50.0f) {
        float expected_mass = g_base_mass * target_scale;
        float actual_mass   = rb_get_mass(g_player_body);
        if (isfinite(actual_mass) && fabsf(actual_mass - expected_mass) > expected_mass * 0.02f) {
            need_sync = true;
        } else if (g_base_wheel_count > 0 && g_base_wheels[0].stiffness > 1.0f) {
            uintptr_t wbeg0 = *(uintptr_t*)((char*)g_player_veh + 0xa0);
            uintptr_t wend0 = *(uintptr_t*)((char*)g_player_veh + 0xa8);
            if (wbeg0 && wend0 > wbeg0) {
                char* w0 = *(char**)wbeg0;
                if (w0) {
                    float cur_k = *(float*)(w0 + 0x78 + 0x10);
                    float exp_k = g_base_wheels[0].stiffness * target_scale;
                    if (isfinite(cur_k) && fabsf(cur_k - exp_k) > exp_k * 0.02f) {
                        need_sync = true;
                    }
                }
            }
        }
    }

    if (need_sync && g_base_mass > 50.0f) {
        float new_mass = g_base_mass * target_scale;
        rb_set_mass(g_player_body, new_mass);

        uintptr_t wbeg = *(uintptr_t*)((char*)g_player_veh + 0xa0);
        uintptr_t wend = *(uintptr_t*)((char*)g_player_veh + 0xa8);
        if (wbeg && wend > wbeg && g_base_wheel_count > 0) {
            size_t n = (wend - wbeg) >> 3;
            if ((int)n > g_base_wheel_count) n = (size_t)g_base_wheel_count;
            void** warr = (void**)wbeg;
            for (size_t i = 0; i < n; ++i) {
                char* w = (char*)warr[i];
                if (!w) break;
                char* susp = w + 0x78;
                *(float*)(susp + 0x10) = g_base_wheels[i].stiffness  * target_scale;
                *(float*)(susp + 0x14) = g_base_wheels[i].damp_comp  * target_scale;
                *(float*)(susp + 0x18) = g_base_wheels[i].damp_relax * target_scale;
                *(float*)(susp + 0x34) = g_base_wheels[i].max_force  * target_scale;
            }
        }
        g_applied_mass_scale = target_scale;
        CHT_LOGI("Applied player mass scale: %.2fx (%.1f -> %.1f kg, %d wheels compensated)",
                 target_scale, g_base_mass, new_mass, g_base_wheel_count);
    }
}

// Called every simulation tick from GameModeBase::Update; strictly gated to offline SP races!
static void on_tick(void* player_racer, uint32_t /*dt_ms*/) {
    if (!refresh_singleplayer_gate(nullptr) || !player_racer) {
        g_player_racer = nullptr;
        g_player_veh   = nullptr;
        g_player_body  = nullptr;
        g_player_nitro = nullptr;
        return;
    }
    g_player_racer = player_racer;
    void* veh = *(void**)((char*)player_racer + 0x1b0);
    g_player_veh  = veh;
    g_player_body = veh ? *(void**)((char*)veh + 0x08) : nullptr;
    void* stats = *(void**)((char*)player_racer + 0x1d8);
    g_player_nitro = stats ? *(void**)((char*)stats + 0x20) : nullptr;

    EngineConfig ec = ecfg_snapshot();
    sync_player_mass_and_suspension(ec);
    sync_autopilot_speed_target(ec);

    // Extra safety: if God Mode is enabled, keep pending crash flags clear on player
    if (ec.cheat_god_mode) {
        *((uint8_t*)player_racer + 0x348) = 0;
        *((uint8_t*)player_racer + 0x349) = 0;
        *(uint32_t*)((char*)player_racer + 0x34c) = 0;
    }
}

// ============================================================================
// Hook 1: VehicleEntity::SetWrecked (0x014DEAC0) — God Mode (No Wreck)
//  reason 0 = un-wreck/respawn, 1 = crash, 2 = flip/roof/bike crash,
//  3 = takedown, 4 = infection explosion, 5 = Elimination official retire
// ============================================================================
using FnSetWrecked = void(*)(void* racer, uint32_t reason);
static FnSetWrecked orig_SetWrecked = nullptr;

static void hook_SetWrecked(void* racer, uint32_t reason) {
    if (is_singleplayer_allowed() && racer && racer == g_player_racer && reason != 0u && reason != 5u) {
        if (ecfg_snapshot().cheat_god_mode) {
            *((uint8_t*)racer + 0x348) = 0;
            *((uint8_t*)racer + 0x349) = 0;
            *(uint32_t*)((char*)racer + 0x34c) = 0;
            return;
        }
    }
    orig_SetWrecked(racer, reason);
}

// ============================================================================
// Hook 2: VehicleEntity::ApplyTakedown (0x014E081C) — God Mode Takedown Immunity
// ============================================================================
using FnApplyTakedown = void(*)(void* victim, void* info);
static FnApplyTakedown orig_ApplyTakedown = nullptr;

static void hook_ApplyTakedown(void* victim, void* info) {
    if (is_singleplayer_allowed() && victim && victim == g_player_racer && ecfg_snapshot().cheat_god_mode) {
        return;
    }
    orig_ApplyTakedown(victim, info);
}

// ============================================================================
// Hook 3: NitroController::Update (0x0054EF68) — Infinite Nitro + Bike Supercharge
// ============================================================================
using FnNitroUpdate = void(*)(void* nitro, uint32_t dt_ms);
static FnNitroUpdate orig_NitroUpdate = nullptr;

static void hook_NitroUpdate(void* nitro, uint32_t dt_ms) {
    orig_NitroUpdate(nitro, dt_ms);
    if (!is_singleplayer_allowed() || !nitro || nitro != g_player_nitro) return;
    if (!ecfg_snapshot().cheat_inf_nitro) return;

    // Source = 25 (0x19) skips anti-cheat telemetry counters & writes XOR+shadow cleanly.
    auto fnAddNitro = (void(*)(void*, float, int, float))(g_base + OFF_NITRO_ADD);
    fnAddNitro(nitro, 99999.0f, 25, 0.0f);

    void* ndef = *(void**)((char*)nitro + 0x40);
    if (ndef && *(float*)((char*)ndef + 0x0c) > 0.0f) {
        auto fnAddSuper = (void(*)(void*, float, int, float))(g_base + OFF_NITRO_ADD_SUPERCHARGE);
        fnAddSuper(nitro, 99999.0f, 25, 0.0f);
    }
}

// ============================================================================
// Hook 4: VehicleEntity::OnCollision (0x014DFC3C)
//  - God Mode: clears pending crash flags on player
//  - High Vehicle Weight (>100%): launches collided dynamic vehicles (AI cars, bikes,
//    traffic, physics props) flying through the air & preserves player momentum!
//  - Instant Takedown: touching any AI opponent triggers legit A8++ Takedown!
// ============================================================================
using FnOnCollision = void(*)(void* racer, void* colInfo);
static FnOnCollision orig_OnCollision = nullptr;

static void hook_OnCollision(void* racer, void* colInfo) {
    const bool is_player = (is_singleplayer_allowed() && racer && racer == g_player_racer && colInfo != nullptr);
    EngineConfig ec{};
    Vec3f pre_vel{0.f, 0.f, 0.f};
    bool  has_pre_vel = false;
    void* this_body   = nullptr;
    void* other_body  = nullptr;

    if (is_player) {
        ec = ecfg_snapshot();
        this_body  = *(void**)((char*)colInfo + 0x00);
        other_body = *(void**)((char*)colInfo + 0x08);
        if (this_body && ec.cheat_mass_pct >= 150) {
            has_pre_vel = rb_get_vel(this_body, pre_vel);
        }
    }

    orig_OnCollision(racer, colInfo);

    if (!is_player) return;

    if (ec.cheat_god_mode) {
        *((uint8_t*)racer + 0x348) = 0;
        *((uint8_t*)racer + 0x349) = 0;
        *(uint32_t*)((char*)racer + 0x34c) = 0;
    }

    if (!is_bullet_rigid_body(this_body) || !is_bullet_rigid_body(other_body) || other_body == this_body) return;
    const bool want_ram = (ec.cheat_mass_pct > 100);
    const bool want_kd  = (ec.cheat_instant_kd != 0);
    if (!want_ram && !want_kd) return;

    // Exclude static track geometry (walls/roads/ramps have mass == 0)
    float other_mass = rb_get_mass(other_body);
    if (!isfinite(other_mass) || other_mass <= 1.0f || other_mass > 1000000.0f) return;

    uint64_t now = mono_ms();
    if (!hit_cooldown_ready(other_body, now, 110ULL)) return;

    Vec3f p_pos{0.f, 0.f, 0.f}, o_pos{0.f, 0.f, 0.f};
    if (!rb_get_pos(this_body, p_pos) || !rb_get_pos(other_body, o_pos)) return;

    // Impact direction: player -> target + player's travel direction + upward loft (Z is up in A8++)
    float dx = o_pos.x - p_pos.x;
    float dy = o_pos.y - p_pos.y;
    float dz = o_pos.z - p_pos.z;
    float dlen = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dlen > 0.05f) {
        dx /= dlen; dy /= dlen; dz /= dlen;
    } else {
        dx = 1.0f; dy = 0.0f; dz = 0.0f;
    }

    if (has_pre_vel) {
        float vlen = sqrtf(pre_vel.x * pre_vel.x + pre_vel.y * pre_vel.y + pre_vel.z * pre_vel.z);
        if (vlen > 2.0f) {
            dx = dx * 0.65f + (pre_vel.x / vlen) * 0.35f;
            dy = dy * 0.65f + (pre_vel.y / vlen) * 0.35f;
        }
    }
    dz = fmaxf(dz, 0.0f) + 0.42f;
    float nlen = sqrtf(dx * dx + dy * dy + dz * dz);
    if (nlen > 1e-4f) { dx /= nlen; dy /= nlen; dz /= nlen; }

    float mass_scale = (float)ec.cheat_mass_pct * 0.01f;
    float launch_dv  = 0.0f;
    if (want_ram) {
        float excess = mass_scale - 1.0f;
        launch_dv = 12.0f + 20.0f * log2f(1.0f + excess * 1.25f);
        if (launch_dv > 95.0f) launch_dv = 95.0f;
    }

    // Resolve opponent VehicleEntity* if this dynamic body belongs to an AI racer
    void* other_owner = *(void**)((char*)other_body + 0x08);
    void* other_racer = other_owner ? cast_to_vehicle_entity(other_owner) : nullptr;
    if (other_racer == racer) other_racer = nullptr;

    bool triggered_kd = false;
    if (want_kd && other_racer) {
        uint8_t already_wrecked  = *((uint8_t*)other_racer + 0x293);
        uint8_t finished_or_imm  = *((uint8_t*)other_racer + 0x2a6);
        if (!already_wrecked && !finished_or_imm && orig_ApplyTakedown) {
            float imp_dv = fmaxf(launch_dv, 22.0f);
            float imp_mag = imp_dv * other_mass;
            TakedownInfo td{};
            td.type       = 9u; // Ram Takedown
            td.rel_pos[0] = 0.0f;
            td.rel_pos[1] = 0.30f;
            td.rel_pos[2] = -0.25f;
            td.impulse[0] = dx * imp_mag;
            td.impulse[1] = dy * imp_mag;
            td.impulse[2] = dz * imp_mag;
            td.pad        = 0u;
            td.attacker   = racer;
            orig_ApplyTakedown(other_racer, &td);
            triggered_kd  = true;
        }
    }

    if (want_ram && !triggered_kd && launch_dv > 0.5f) {
        float imp_mag = launch_dv * other_mass;
        Vec3f imp{ dx * imp_mag, dy * imp_mag, dz * imp_mag };
        Vec3f rel{ 0.0f, 0.35f, -0.25f };
        rb_apply_impulse(other_body, imp, rel);
    }

    // Preserve player momentum when plowing through rivals/traffic at high vehicle weight
    if (has_pre_vel && mass_scale >= 1.5f) {
        Vec3f post_vel{0.f, 0.f, 0.f};
        if (rb_get_vel(this_body, post_vel)) {
            float keep = 1.0f - (1.0f / mass_scale);
            if (keep < 0.35f) keep = 0.35f;
            if (keep > 0.96f) keep = 0.96f;
            Vec3f blended{
                post_vel.x * (1.0f - keep) + pre_vel.x * keep,
                post_vel.y * (1.0f - keep) + pre_vel.y * keep,
                post_vel.z * (1.0f - keep) + pre_vel.z * keep
            };
            rb_set_vel(this_body, blended);
        }
    }
}

// ============================================================================
// Hook 5: AsphaltCar & AsphaltBike SetWheelForces (vt +0x1D0)
//  - Compensates engine/brake torque by mass_scale so F = m*a stays identical at ANY
//    weight (10%..5000%).
//  - Handling-safe cheat_accel_pct (>100%): keeps tire engineTorque & brakes at vanilla
//    (mass-compensated only) so tire friction circle, steering grip & drift stability are
//    NEVER corrupted, and applies the extra (a_scale - 1.0) forward thrust cleanly via
//    BulletRigidBody::ApplyCentralForce (zero yaw torque, zero spin-out on drift)!
// ============================================================================
using FnSetWheelForces = void(*)(void* veh, float spinVel, float engineTorque, float frontBrake, float rearBrake);
static FnSetWheelForces orig_CarSetWheelForces  = nullptr;
static FnSetWheelForces orig_BikeSetWheelForces = nullptr;

static inline void scale_wheel_forces(void* veh, float& engineTorque, float& frontBrake, float& rearBrake) {
    if (!veh || !is_singleplayer_allowed()) return;
    EngineConfig ec = ecfg_snapshot();
    if (veh == g_player_veh) {
        float orig_torque = engineTorque;
        float cur_m = 0.0f;
        float m_scale = (g_applied_mass_scale > 0.0f) ? g_applied_mass_scale : 1.0f;
        if (is_bullet_rigid_body(g_player_body)) {
            cur_m = rb_get_mass(g_player_body);
            if (g_base_mass > 50.0f && isfinite(cur_m) && cur_m > 10.0f) {
                m_scale = cur_m / g_base_mass;
            }
        }
        float a_scale = (float)ec.cheat_accel_pct * 0.01f;

        // Brakes ONLY get mass compensation - never multiply brake force by accel_pct!
        if (fabsf(m_scale - 1.0f) > 0.001f) {
            frontBrake *= m_scale;
            rearBrake  *= m_scale;
        }

        if (a_scale < 0.999f) {
            // Reduced acceleration (<100%): cleanly scale wheel torque down
            engineTorque *= (m_scale * a_scale);
        } else {
            // Vanilla or boosted acceleration (>=100%): keep wheel torque at vanilla * m_scale
            // so steering grip & drift balance remain 100% intact!
            if (fabsf(m_scale - 1.0f) > 0.001f) {
                engineTorque *= m_scale;
            }
            // Apply extra (a_scale - 1.0) thrust through center of mass (zero yaw torque)
            if (a_scale > 1.001f && orig_torque > 1.0f && cur_m > 10.0f && veh_any_wheel_grounded(veh)) {
                float throttle = *(float*)((char*)veh + 0x14c);
                float brake    = *(float*)((char*)veh + 0x77c);
                if (throttle > 0.05f && brake <= 0.05f) {
                    float wheel_r = veh_get_wheel_radius(veh);
                    float f_extra = (orig_torque / wheel_r) * m_scale * (a_scale - 1.0f);
                    float f_cap   = cur_m * 85.0f;
                    if (f_extra > f_cap) f_extra = f_cap;

                    Vec3f fwd{0.f, 0.f, 0.f};
                    if (f_extra > 1.0f && rb_get_forward(g_player_body, fwd)) {
                        Vec3f dir = fwd;
                        if (veh_is_drifting(veh)) {
                            // During drift, push mainly along travel velocity to preserve slip angle
                            // and smoothly damp extra thrust so the car never spins or hooks inward.
                            f_extra *= 0.65f;
                            Vec3f vel{0.f, 0.f, 0.f};
                            if (rb_get_vel(g_player_body, vel)) {
                                float spd = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
                                if (spd > 4.0f) {
                                    float bx = (vel.x / spd) * 0.75f + fwd.x * 0.25f;
                                    float by = (vel.y / spd) * 0.75f + fwd.y * 0.25f;
                                    float bz = (vel.z / spd) * 0.75f + fwd.z * 0.25f;
                                    float bl = sqrtf(bx * bx + by * by + bz * bz);
                                    if (bl > 1e-4f) {
                                        dir.x = bx / bl; dir.y = by / bl; dir.z = bz / bl;
                                    }
                                }
                            }
                        }
                        Vec3f force{ dir.x * f_extra, dir.y * f_extra, dir.z * f_extra };
                        rb_apply_central_force(g_player_body, force);
                    }
                }
            }
        }
    } else if (ec.cheat_ai_speed_pct > 100) {
        float ai_mul = fminf((float)ec.cheat_ai_speed_pct * 0.01f, 5.0f);
        engineTorque *= ai_mul;
    }
}

static void hook_CarSetWheelForces(void* veh, float spinVel, float engineTorque, float frontBrake, float rearBrake) {
    scale_wheel_forces(veh, engineTorque, frontBrake, rearBrake);
    orig_CarSetWheelForces(veh, spinVel, engineTorque, frontBrake, rearBrake);
}

static void hook_BikeSetWheelForces(void* veh, float spinVel, float engineTorque, float frontBrake, float rearBrake) {
    scale_wheel_forces(veh, engineTorque, frontBrake, rearBrake);
    orig_BikeSetWheelForces(veh, spinVel, engineTorque, frontBrake, rearBrake);
}

// ============================================================================
// Hook 6: Nitro Thrust Callsite (0x014DDC28 bl 0x54E640)
//  Compensates Nitro central thrust force for player mass_scale & accel_pct!
// ============================================================================
using FnGetNitroTorqueDelta = float(*)(void* nitro);
static FnGetNitroTorqueDelta orig_GetNitroTorqueDelta = nullptr;

static float hook_GetNitroTorqueDelta(void* nitro) {
    float val = orig_GetNitroTorqueDelta(nitro);
    if (is_singleplayer_allowed() && nitro && nitro == g_player_nitro) {
        EngineConfig ec = ecfg_snapshot();
        float m_scale = (g_applied_mass_scale > 0.0f) ? g_applied_mass_scale : 1.0f;
        if (g_base_mass > 50.0f && is_bullet_rigid_body(g_player_body)) {
            float cur_m = rb_get_mass(g_player_body);
            if (isfinite(cur_m) && cur_m > 10.0f) {
                m_scale = cur_m / g_base_mass;
            }
        }
        float a_scale = (float)ec.cheat_accel_pct * 0.01f;
        if (a_scale > 1.0f && veh_is_drifting(g_player_veh)) {
            a_scale = 1.0f + (a_scale - 1.0f) * 0.65f;
        }
        float total = m_scale * a_scale;
        if (fabsf(total - 1.0f) > 0.001f) {
            val *= total;
        }
    }
    return val;
}

// ============================================================================
// Hook 7: AsphaltVehicle::ClampMaxSpeed (vt +0x188 on AsphaltCar & AsphaltBike)
//  - Scales player top speed cap (50%..300%) + smooth overdrive assist past redline
//  - Scales physical AI opponent top speed (0%..200%)
// ============================================================================
using FnClampMaxSpeed = void(*)(void* veh);
static FnClampMaxSpeed orig_CarClampMaxSpeed  = nullptr;
static FnClampMaxSpeed orig_BikeClampMaxSpeed = nullptr;

static void handle_clamp_max_speed(void* veh, FnClampMaxSpeed orig_fn) {
    if (!veh || !orig_fn) return;
    if (!is_singleplayer_allowed()) {
        orig_fn(veh);
        return;
    }
    EngineConfig ec = ecfg_snapshot();

    if (veh == g_player_veh) {
        if (ec.cheat_top_speed_pct == 100) {
            orig_fn(veh);
            return;
        }
        const bool unlimited = (ec.cheat_top_speed_pct >= TOP_SPEED_UNLIMITED);
        float orig_cap = *(float*)((char*)veh + 0x310);
        float scale    = unlimited ? 5.5f : ((float)ec.cheat_top_speed_pct * 0.01f);
        float new_cap  = unlimited ? 999999.0f : fmaxf(15.0f, orig_cap * scale);

        // Smooth overdrive assist when pushing past vanilla redline (>100% or Unlimited)
        // Grounded check prevents boosting upward velocity into orbit off ramps!
        if ((unlimited || scale > 1.0f) && g_player_body && veh_any_wheel_grounded(veh)) {
            float throttle = *(float*)((char*)veh + 0x14c);
            float brake    = *(float*)((char*)veh + 0x77c);
            if (throttle > 0.1f && brake <= 0.05f) {
                Vec3f vel{0.f, 0.f, 0.f};
                if (rb_get_vel(g_player_body, vel)) {
                    float spd = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
                    float cap_mps  = unlimited ? 20000.0f : (new_cap * (1.0f / 3.6f));
                    float base_mps = orig_cap * (1.0f / 3.6f);
                    if (spd > 6.0f && spd < cap_mps && spd > base_mps * 0.55f) {
                        float acc_mul = (float)ec.cheat_accel_pct * 0.01f;
                        // Smooth per-tick delta-v (60Hz fixed step) scaled by excess speed target
                        float dv = (0.30f + 0.55f * (scale - 1.0f)) * fminf(acc_mul, 5.0f);
                        if (veh_is_drifting(veh)) dv *= 0.60f;
                        float target_spd = fminf(spd + dv, cap_mps);
                        float ratio = target_spd / spd;
                        vel.x *= ratio;
                        vel.y *= ratio;
                        vel.z *= ratio;
                        rb_set_vel(g_player_body, vel);
                    }
                }
            }
        }

        *(float*)((char*)veh + 0x310) = new_cap;
        orig_fn(veh);
        *(float*)((char*)veh + 0x310) = orig_cap;
        return;
    }

    // Physical AI speed scaling (0%..1000%, with overdrive assist past vanilla redline)
    if (ec.cheat_ai_speed_pct != 100) {
        float orig_cap = *(float*)((char*)veh + 0x310);
        float ai_scale = (float)ec.cheat_ai_speed_pct * 0.01f;
        float ai_cap = (ec.cheat_ai_speed_pct <= 0)
            ? 1.0f
            : fmaxf(5.0f, orig_cap * ai_scale);
        if (ai_scale > 1.0f) {
            void* ai_body = *(void**)((char*)veh + 0x08);
            if (is_bullet_rigid_body(ai_body)) {
                float throttle = *(float*)((char*)veh + 0x14c);
                float brake    = *(float*)((char*)veh + 0x77c);
                if (throttle > 0.1f && brake <= 0.05f) {
                    Vec3f vel{0.f, 0.f, 0.f};
                    if (rb_get_vel(ai_body, vel)) {
                        float spd = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
                        float cap_mps  = ai_cap * (1.0f / 3.6f);
                        float base_mps = orig_cap * (1.0f / 3.6f);
                        if (spd > 6.0f && spd < cap_mps && spd > base_mps * 0.45f) {
                            float dv = fminf(0.35f + 0.65f * (ai_scale - 1.0f), 6.0f);
                            float target_spd = fminf(spd + dv, cap_mps);
                            float ratio = target_spd / spd;
                            vel.x *= ratio;
                            vel.y *= ratio;
                            vel.z *= ratio;
                            rb_set_vel(ai_body, vel);
                        }
                    }
                }
            }
        }
        *(float*)((char*)veh + 0x310) = ai_cap;
        orig_fn(veh);
        *(float*)((char*)veh + 0x310) = orig_cap;
        return;
    }

    orig_fn(veh);
}

static void hook_CarClampMaxSpeed(void* veh) {
    handle_clamp_max_speed(veh, orig_CarClampMaxSpeed);
}

static void hook_BikeClampMaxSpeed(void* veh) {
    handle_clamp_max_speed(veh, orig_BikeClampMaxSpeed);
}

// ============================================================================
// Hook 7b: BikeAI::ComputeThrottle (vt 0x0277BF30 + 0xB8 -> 0x46CBA0)
//  Allows Bike Autopilot to hold full throttle past vanilla top speed when
//  cheat_top_speed_pct > 100% (or Unlimited), strictly for player bike only.
// ============================================================================
using FnBikeAIComputeThrottle = float(*)(void* ai);
static FnBikeAIComputeThrottle orig_BikeAIComputeThrottle = nullptr;

static float hook_BikeAIComputeThrottle(void* ai) {
    float t = orig_BikeAIComputeThrottle ? orig_BikeAIComputeThrottle(ai) : 0.0f;
    if (!is_singleplayer_allowed() || !ai || !g_player_racer || !g_player_veh) return t;
    void* racer = *(void**)((char*)ai + 0x38);
    if (racer != g_player_racer) return t;

    EngineConfig ec = ecfg_snapshot();
    if (ec.cheat_top_speed_pct <= 100) return t;

    if (*((uint8_t*)ai + 0x7a) != 0 && *(void***)racer) {
        auto fn_set_cap = (void(*)(void*, float))(*(void***)racer)[0x1d8 / 8];
        if (fn_set_cap) fn_set_cap(racer, 1.0f);
    }

    if (t >= 0.0f && g_player_body) {
        bool unlimited = (ec.cheat_top_speed_pct >= TOP_SPEED_UNLIMITED);
        float orig_cap = *(float*)((char*)g_player_veh + 0x310);
        float target_cap = unlimited ? 999999.0f : (orig_cap * ((float)ec.cheat_top_speed_pct * 0.01f));
        Vec3f vel{0.f, 0.f, 0.f};
        if (rb_get_vel(g_player_body, vel)) {
            float spd_kmh = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) * 3.6f;
            if (spd_kmh < target_cap) {
                return 1.0f;
            }
        }
    }
    return t;
}

// ============================================================================
// Hook 8: BulletRigidBody::SetGravity (vt 0x028779C0 + 0x158) — Player Gravity Scale
// ============================================================================
using FnSetGravity = void(*)(void* body, const Vec3f* g);
static FnSetGravity orig_SetGravity = nullptr;

static void hook_SetGravity(void* body, const Vec3f* g) {
    if (is_singleplayer_allowed() && body && body == g_player_body && g) {
        int32_t pct = ecfg_snapshot().cheat_gravity_pct;
        if (pct != 100) {
            float s = (float)pct * 0.01f;
            Vec3f scaled{ g->x * s, g->y * s, g->z * s };
            orig_SetGravity(body, &scaled);
            return;
        }
    }
    orig_SetGravity(body, g);
}

// ============================================================================
// Hook 9 & 10: Pre-Race Cutscene Skip (0x006249FC) & 3-2-1 Countdown Skip (0x00AFD554)
//  - Works in ALL Single-Player race modes (Quick Race, Career, Mastery, Events, Bike/Moto)
//    on both initial race start AND in-race Restart.
//  - Zero-flash same-tick transition & Moto Heat-Up safe (respects startSeq->paused +0x34).
// ============================================================================
static void finish_sequence_immediately(void* seq) {
    if (!seq) return;
    // Sequence::GetAnimPlayer() == seq + 0x10 (verified @ 0x1b8c5bc)
    char* anim = (char*)seq + 0x10;
    int32_t end_frame = *(int32_t*)(anim + 0x24);
    *(int32_t*)(anim + 0x0c) = end_frame; // m_curFrame
    *(int32_t*)(anim + 0x10) = end_frame; // m_prevFrame
    *(uint8_t*)(anim + 0x2c) = 0;         // m_loop = 0
    *(uint8_t*)(anim + 0x2d) = 1;         // m_finished = 1
    if (*(uint8_t*)(anim + 0x2e) != 0) {
        *(uint8_t*)(anim + 0x2e) = 0;     // m_playing = 0
        void* owner_seq = *(void**)anim;
        if (owner_seq && g_base) {
            ((void(*)(void*, uint32_t))(g_base + OFF_SEQ_SET_PLAYING))(owner_seq, 0);
        }
    }
}

static void* get_race_cinematic_sp_seq(void* race) {
    if (!race) return nullptr;
    void* track = *(void**)((char*)race + 0x540);
    if (!track) return nullptr;
    bool use_ads = (*(uint8_t*)((char*)race + 0x57d) != 0);
    return use_ads ? *(void**)((char*)track + 0xd0)
                   : *(void**)((char*)track + 0xc0);
}

using FnStartCinematicSP = void(*)(void* race);
static FnStartCinematicSP orig_StartCinematicSP = nullptr;

static void start_race_bgm_if_needed() {
    if (!g_base) return;
    void* radioMgr = *(void**)(g_base + OFF_GLOBAL_RADIO_MGR);
    if (!radioMgr) return;
    int32_t cur_station = *(int32_t*)((char*)radioMgr + 0x38);
    int32_t cur_track   = *(int32_t*)((char*)radioMgr + 0x10);
    if (cur_station != 8 && cur_track >= 0) return;

    int32_t station = 2; // vanilla default fallback (matches Lua StartRadio @ 0x1402714)
    void* profMgr = *(void**)(g_base + OFF_GLOBAL_PROFILE_MGR);
    if (profMgr) {
        void* profile = ((void*(*)(void*))(g_base + OFF_PROFILE_MGR_GET))(profMgr);
        if (profile) {
            int32_t saved = *(int32_t*)((char*)profile + 0x2e4);
            if (saved >= 0 && saved < 8) {
                station = saved;
            }
        }
    }
    ((void(*)(void*, int32_t))(g_base + OFF_RADIO_MGR_START))(radioMgr, station);
    CHT_LOGI("Started race BGM radio station=%d (skipped CinematicSP)", station);
}

static void hook_StartCinematicSP(void* race) {
    if (race && is_race_singleplayer_allowed(race) && ecfg_snapshot().skip_prerace_cinematic) {
        finish_sequence_immediately(get_race_cinematic_sp_seq(race));
        start_race_bgm_if_needed();
        CHT_LOGI("Skipped pre-race CinematicSP (race=%p)", race);
        return;
    }
    orig_StartCinematicSP(race);
}

using FnStartSeqUpdate = void(*)(void* startSeq);
static FnStartSeqUpdate orig_StartSeqUpdate = nullptr;

static void hook_StartSeqUpdate(void* startSeq) {
    if (!startSeq) {
        orig_StartSeqUpdate(startSeq);
        return;
    }
    EngineConfig ec = ecfg_snapshot();
    if (!ec.skip_prerace_cinematic && !ec.skip_countdown) {
        orig_StartSeqUpdate(startSeq);
        return;
    }

    void* race      = *(void**)((char*)startSeq + 0x08);
    void* raceSetup = *(void**)((char*)startSeq + 0x28);
    if (!is_race_singleplayer_allowed(race) || !is_race_setup_sp(raceSetup)) {
        orig_StartSeqUpdate(startSeq);
        return;
    }
    int32_t& state  = *(int32_t*)((char*)startSeq + 0x30);
    int32_t& paused = *(int32_t*)((char*)startSeq + 0x34);

    // If skip_prerace_cinematic was toggled ON while CinematicSP is already mid-playback
    if (state == 1 && ec.skip_prerace_cinematic && race) {
        finish_sequence_immediately(get_race_cinematic_sp_seq(race));
        start_race_bgm_if_needed();
    }

    // If skip_countdown is ON while already in Countdown 3 / 2 / 1 (or HotStart jumped straight to state 4)
    if (ec.skip_countdown && state >= 2 && state <= 4 && race) {
        if (state == 2) ((void(*)(void*))(g_base + OFF_RACE_STOP_CD3))(race);
        if (state == 3) ((void(*)(void*))(g_base + OFF_RACE_STOP_CD2))(race);
        if (state == 4) ((void(*)(void*))(g_base + OFF_RACE_STOP_CD1))(race);
        void* track = *(void**)((char*)race + 0x540);
        if (track) {
            uint32_t num_racers = *(uint32_t*)((char*)race + 0x3c);
            void* cd1 = ((void*(*)(void*, uint32_t))(g_base + OFF_TRACK_GET_CD1))(track, num_racers);
            finish_sequence_immediately(cd1);
        }
        state = 4; // Case 4 sees IsCountdown1Finished()==true -> Race::OnStart + StartRace -> GO!
        orig_StartSeqUpdate(startSeq);
        CHT_LOGI("Skipped active countdown -> GO! (state=%d)", state);
        return;
    }

    int32_t prev_state = state;

    // Mask raceSetup->m_hasCountdown (+0x13c) to 0 during Case 1 so finished CinematicSP jumps directly to GO!
    uint8_t saved_has_cd = 1;
    bool masked_cd = false;
    if (ec.skip_countdown && state == 1 && raceSetup) {
        saved_has_cd = *((uint8_t*)raceSetup + 0x13c);
        *((uint8_t*)raceSetup + 0x13c) = 0;
        masked_cd = true;
    }

    orig_StartSeqUpdate(startSeq);

    if (masked_cd && raceSetup) {
        *((uint8_t*)raceSetup + 0x13c) = saved_has_cd;
    }

    // Same-tick zero-flash continuation:
    // If Case 0 transitioned 0 -> 1 with skip_prerace_cinematic ON (and not paused by Moto Heat-Up),
    // immediately run Case 1 in the same tick -> straight to Countdown 3 or GO with zero flyby frame!
    if (prev_state == 0 && state == 1 && paused == 0 && ec.skip_prerace_cinematic) {
        uint8_t saved_cd2 = 1;
        bool masked_cd2 = false;
        if (ec.skip_countdown && raceSetup) {
            saved_cd2 = *((uint8_t*)raceSetup + 0x13c);
            *((uint8_t*)raceSetup + 0x13c) = 0;
            masked_cd2 = true;
        }
        orig_StartSeqUpdate(startSeq);
        if (masked_cd2 && raceSetup) {
            *((uint8_t*)raceSetup + 0x13c) = saved_cd2;
        }
        CHT_LOGI("Same-tick pre-race advance: 0 -> %d (skipCin=%d skipCd=%d)",
                 state, ec.skip_prerace_cinematic, ec.skip_countdown);
    } else if (prev_state == 0 && state == 4 && paused == 0 && ec.skip_countdown && race) {
        // HotStart race jumped 0 -> 4 (Countdown1): skip Countdown1 immediately too
        ((void(*)(void*))(g_base + OFF_RACE_STOP_CD1))(race);
        void* track = *(void**)((char*)race + 0x540);
        if (track) {
            uint32_t num_racers = *(uint32_t*)((char*)race + 0x3c);
            void* cd1 = ((void*(*)(void*, uint32_t))(g_base + OFF_TRACK_GET_CD1))(track, num_racers);
            finish_sequence_immediately(cd1);
        }
        orig_StartSeqUpdate(startSeq);
        CHT_LOGI("Same-tick HotStart countdown skip: 0 -> %d", state);
    }
}

// Helper for Rail AI dt scaling in a8pp_1024_engine.h
static inline uint32_t scale_rail_ai_dt(uint32_t dt, uint32_t salt) {
    if (!is_singleplayer_allowed()) return dt;
    int32_t pct = ecfg_snapshot().cheat_ai_speed_pct;
    if (pct == 100) return dt;
    if (pct <= 0)   return 0u;
    return (uint32_t)(((uint64_t)dt * (uint64_t)pct + (uint64_t)(salt % 100u)) / 100ULL);
}

// ============================================================================
// Master Installer
// ============================================================================
struct CheatHookStatus {
    bool setWrecked;
    bool applyTakedown;
    bool onCollision;
    bool nitroUpdate;
    bool nitroTorque;
    bool wheelForces;
    bool clampSpeed;
    bool bikeAp;
    bool gravity;
    bool skipCin;
    bool skipCd;
};

static CheatHookStatus install_all(uintptr_t base) {
    g_base = base;
    CheatHookStatus st{};

    st.setWrecked    = a8hook::install_hook((void*)(base + OFF_VEH_SET_WRECKED),
                                            (void*)hook_SetWrecked, (void**)&orig_SetWrecked);
    st.applyTakedown = a8hook::install_hook((void*)(base + OFF_VEH_APPLY_TAKEDOWN),
                                            (void*)hook_ApplyTakedown, (void**)&orig_ApplyTakedown);
    st.onCollision   = a8hook::install_hook((void*)(base + OFF_VEH_ON_COLLISION),
                                            (void*)hook_OnCollision, (void**)&orig_OnCollision);
    st.nitroUpdate   = a8hook::install_hook((void*)(base + OFF_NITRO_UPDATE),
                                            (void*)hook_NitroUpdate, (void**)&orig_NitroUpdate);
    st.nitroTorque   = a8hook::install_short_call((void*)(base + OFF_NITRO_TORQUE_CALLSITE),
                                                  (void*)hook_GetNitroTorqueDelta,
                                                  (void**)&orig_GetNitroTorqueDelta);

    bool wfCar  = a8hook::patch_vtable_slot(base + OFF_ASPHALT_CAR_VT,  0x1d0,
                                            (void*)hook_CarSetWheelForces,  (void**)&orig_CarSetWheelForces);
    bool wfBike = a8hook::patch_vtable_slot(base + OFF_ASPHALT_BIKE_VT, 0x1d0,
                                            (void*)hook_BikeSetWheelForces, (void**)&orig_BikeSetWheelForces);
    st.wheelForces = wfCar && wfBike;

    bool spCar  = a8hook::patch_vtable_slot(base + OFF_ASPHALT_CAR_VT,  0x188,
                                            (void*)hook_CarClampMaxSpeed,   (void**)&orig_CarClampMaxSpeed);
    bool spBike = a8hook::patch_vtable_slot(base + OFF_ASPHALT_BIKE_VT, 0x188,
                                            (void*)hook_BikeClampMaxSpeed,  (void**)&orig_BikeClampMaxSpeed);
    st.clampSpeed = spCar && spBike;

    st.bikeAp = a8hook::patch_vtable_slot(base + OFF_BIKE_AI_VT, 0xb8,
                                          (void*)hook_BikeAIComputeThrottle, (void**)&orig_BikeAIComputeThrottle);

    st.gravity = a8hook::patch_vtable_slot(base + OFF_BULLET_RB_VT, 0x158,
                                           (void*)hook_SetGravity, (void**)&orig_SetGravity);

    st.skipCin = a8hook::install_hook((void*)(base + OFF_RACE_START_CINEMATIC_SP),
                                      (void*)hook_StartCinematicSP, (void**)&orig_StartCinematicSP);
    st.skipCd  = a8hook::install_hook((void*)(base + OFF_START_SEQ_SP_UPDATE),
                                      (void*)hook_StartSeqUpdate, (void**)&orig_StartSeqUpdate);

    CHT_LOGI("Cheat hooks ready: wreck=%d td=%d col=%d nitro=%d nTrq=%d wheel=%d(%d/%d) spd=%d(%d/%d) bikeAp=%d grav=%d skipCin=%d skipCd=%d",
             (int)st.setWrecked, (int)st.applyTakedown, (int)st.onCollision,
             (int)st.nitroUpdate, (int)st.nitroTorque,
             (int)st.wheelForces, (int)wfCar, (int)wfBike,
             (int)st.clampSpeed, (int)spCar, (int)spBike, (int)st.bikeAp, (int)st.gravity,
             (int)st.skipCin, (int)st.skipCd);
    return st;
}

} // namespace a8cheat
