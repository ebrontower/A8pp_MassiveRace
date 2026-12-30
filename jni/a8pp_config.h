#pragma once
// Persistent race tweak settings + full engine/render/rail/physics/HUD tuning config
// + thread-safe mutex mailbox for Java -> game-thread updates.
// Supports unrestricted Racers/Laps, decimal millisecond Elimination Time (elim_ms),
// Knockdown target limit, Traffic flow count, and 46 runtime engine tuning parameters.

#include <android/log.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define CFG_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_CFG", __VA_ARGS__)
#define CFG_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_CFG", __VA_ARGS__)

struct RaceTweaksConfig {
    int32_t racers    = 0; // 0 = default (8); any positive int allowed (e.g. 1024, 2048)
    int32_t laps      = 0; // 0 = default; any positive int allowed
    int32_t elim_ms   = 0; // 0 = default (30000ms); elimination interval in milliseconds (e.g. 333 = 0.333s)
    int32_t knockdown = 0; // 0 = default (15); knockdown target limit
    int32_t traffic   = 0; // 0 = default; target traffic cars distributed along track traffic paths
    int64_t gui_ts    = 0; // last applied GUI timestamp to avoid clobbering newer in-game edits
};

static constexpr int ENGINE_CFG_COUNT = 58;

struct EngineConfig {
    // Group 1: Rendering & Visibility
    int32_t max_vis_cars         = 720;   // [0]  16..2048
    int32_t adaptive_vis_enabled = 1;     // [1]  0..1
    int32_t min_vis_cars         = 360;   // [2]  16..2048
    int32_t far_horizon_m        = 3500;  // [3]  100..10000

    // Group 2: Rail Mode Cars
    int32_t rail_min_vis_m       = 60;    // [4]  0..500
    int32_t rail_max_vis_m       = 3500;  // [5]  0..10000 (0 = follow far_horizon_m)
    int32_t rail_ground_snap     = 1;     // [6]  0..1
    int32_t detach_rail_bullet   = 1;     // [7]  0..1
    int32_t wave_release_ms      = 60;    // [8]  10..500
    int32_t hidden_rail_div      = 16;    // [9]  1..64

    // Group 3: Active Physics Bubble
    int32_t max_phys_cars        = 112;   // [10] 8..256
    int32_t launch_phys_cars     = 64;    // [11] 8..256
    int32_t phys_wake_dist_m     = 165;   // [12] 30..500
    int32_t phys_demote_dist_m   = 215;   // [13] 50..800
    int32_t behind_demote_dist_m = 38;    // [14] 10..200
    int32_t phys_separation      = 1;     // [15] 0..1

    // Group 4: Quality, Model LOD & Visual FX
    int32_t high_poly_ai_limit   = 31;    // [16] 0..512
    int32_t lod1_max_cars        = 12;    // [17] 0..128
    int32_t lod1_dist_m          = 35;    // [18] 5..300
    int32_t lod2_max_cars        = 32;    // [19] 0..256
    int32_t lod2_dist_m          = 75;    // [20] 10..500
    int32_t wheel_anim_dist_m    = 75;    // [21] 0..500
    int32_t shadow_max_cars      = 20;    // [22] 0..128
    int32_t refl_max_cars        = 6;     // [23] 0..64
    int32_t fx_max_cars          = 10;    // [24] 0..128
    int32_t lights_max_cars      = 8;     // [25] 0..128
    int32_t decal_ai_limit       = 26;    // [26] 0..26
    int32_t sound_ai_limit       = 4;     // [27] 0..32
    int32_t pass_road_refl       = 1;     // [28] 0..1
    int32_t pass_para_refract    = 1;     // [29] 0..1
    int32_t pass_shadow_map      = 1;     // [30] 0..1
    int32_t ai_blink_max_ms      = 1500;  // [31] 0..10000
    int32_t blink_fast_shimmer   = 1;     // [32] 0..1

    // Group 5: HUD & Leaderboard
    int32_t max_hud_markers      = 24;    // [33] 0..64
    int32_t hud_marker_scale_pct = 58;    // [34] 20..120
    int32_t leaderboard_limit    = 32;    // [35] 8..128
    int32_t hud_next_delay_ms    = 3100;  // [36] 0..15000

    // Group 6: Traffic System
    int32_t traffic_max_vis      = 80;    // [37] 0..128
    int32_t traffic_max_phys     = 16;    // [38] 0..64
    int32_t traffic_wake_dist_m  = 95;    // [39] 20..300
    int32_t traffic_multilane    = 1;     // [40] 0..1

    // Group 7: Advanced Engine & Diagnostics
    int32_t large_race_threshold = 24;    // [41] 4..64
    int32_t ai_interact_cap      = 24;    // [42] 4..64
    int32_t sim_catchup_guard    = 1;     // [43] 0..1
    int32_t decal_max_inflight   = 6;     // [44] 1..12
    int32_t diag_log_enabled     = 1;     // [45] 0..1

    // Group 8: Distant Visible-Rail Staggered Update & Interpolation
    int32_t vis_rail_far_m       = 200;   // [46] 50..2000
    int32_t vis_rail_div         = 3;     // [47] 1..16 (1 = off / full 60Hz)
    int32_t vis_rail_tween       = 1;     // [48] 0..1 (60Hz two-point lerp/nlerp)

    // Group 9: Experimental Physics Rate
    int32_t exp_phys_hz          = 60;    // [49] 15..60 (60 = vanilla default; <60 = experimental lower Bullet step rate)

    // Group 10: AI Fork Routing & Smooth Rail Physics
    int32_t ai_equal_forks       = 1;     // [50] 0..1 (uniform 1/K fork routing for both Physics & Rail AI)
    int32_t rail_smooth_motion   = 1;     // [51] 0..1 (Hermite spline + surface normal slerp + anti-levitation ballistic ramps)

    // Group 11: Minimap Overview, Size, Dot Scale & Dot Cap
    int32_t minimap_overview     = 0;     // [52] 0..1 (fixed non-rotating full-track overview minimap, no edge fade)
    int32_t minimap_dot_scale    = 50;    // [53] 20..100 (% scale for AI opponent dots on minimap)
    int32_t minimap_size_pct     = 100;   // [54] 50..250 (% on-screen minimap display size, both modes)
    int32_t minimap_max_dots     = 128;   // [55] 16..2048 (max AI opponent dots rendered on minimap)

    // Group 12: No-Collision Vehicle Smooth Proximity Fade (Rail AI, Invincible Physical AI, Ghost Traffic)
    int32_t rail_fade_enabled    = 1;     // [56] 0..1 (fade no-collision vehicles smoothly between rail_fade_dist_m and rail_min_vis_m)
    int32_t rail_fade_dist_m     = 100;   // [57] 0..800 (always >= rail_min_vis_m; distance where fade begins)
};

static pthread_mutex_t g_cfg_mu = PTHREAD_MUTEX_INITIALIZER;
static RaceTweaksConfig g_cfg;
static EngineConfig g_ecfg;
static char g_cfg_path[512]  = "/sdcard/Android/data/com.gameloft.asphalt8plusplus/files/a8pp_racetweaks.cfg";
static char g_ecfg_path[512] = "/sdcard/Android/data/com.gameloft.asphalt8plusplus/files/a8pp_engine.cfg";

static inline int32_t clamp_nonneg_i32(int64_t v) {
    if (v <= 0) return 0;
    if (v > (int64_t)INT32_MAX) return INT32_MAX;
    return (int32_t)v;
}

static inline int32_t clamp_range_i32(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void ecfg_sanitize(EngineConfig& e) {
    e.max_vis_cars         = clamp_range_i32(e.max_vis_cars, 16, 2048);
    e.adaptive_vis_enabled = clamp_range_i32(e.adaptive_vis_enabled, 0, 1);
    e.min_vis_cars         = clamp_range_i32(e.min_vis_cars, 16, e.max_vis_cars);
    e.far_horizon_m        = clamp_range_i32(e.far_horizon_m, 100, 10000);

    e.rail_min_vis_m       = clamp_range_i32(e.rail_min_vis_m, 0, 500);
    e.rail_max_vis_m       = clamp_range_i32(e.rail_max_vis_m, 0, 10000);
    e.rail_ground_snap     = clamp_range_i32(e.rail_ground_snap, 0, 1);
    e.detach_rail_bullet   = clamp_range_i32(e.detach_rail_bullet, 0, 1);
    e.wave_release_ms      = clamp_range_i32(e.wave_release_ms, 10, 500);
    e.hidden_rail_div      = clamp_range_i32(e.hidden_rail_div, 1, 64);

    e.max_phys_cars        = clamp_range_i32(e.max_phys_cars, 8, 256);
    e.launch_phys_cars     = clamp_range_i32(e.launch_phys_cars, 8, 256);
    e.phys_wake_dist_m     = clamp_range_i32(e.phys_wake_dist_m, 30, 500);
    e.phys_demote_dist_m   = clamp_range_i32(e.phys_demote_dist_m, e.phys_wake_dist_m + 15, 800);
    e.behind_demote_dist_m = clamp_range_i32(e.behind_demote_dist_m, 10, 200);
    e.phys_separation      = clamp_range_i32(e.phys_separation, 0, 1);

    e.high_poly_ai_limit   = clamp_range_i32(e.high_poly_ai_limit, 0, 512);
    e.lod1_max_cars        = clamp_range_i32(e.lod1_max_cars, 0, 128);
    e.lod1_dist_m          = clamp_range_i32(e.lod1_dist_m, 5, 300);
    e.lod2_max_cars        = clamp_range_i32(e.lod2_max_cars, 0, 256);
    e.lod2_dist_m          = clamp_range_i32(e.lod2_dist_m, e.lod1_dist_m, 500);
    e.wheel_anim_dist_m    = clamp_range_i32(e.wheel_anim_dist_m, 0, 500);
    e.shadow_max_cars      = clamp_range_i32(e.shadow_max_cars, 0, 128);
    e.refl_max_cars        = clamp_range_i32(e.refl_max_cars, 0, 64);
    e.fx_max_cars          = clamp_range_i32(e.fx_max_cars, 0, 128);
    e.lights_max_cars      = clamp_range_i32(e.lights_max_cars, 0, 128);
    e.decal_ai_limit       = clamp_range_i32(e.decal_ai_limit, 0, 26);
    e.sound_ai_limit       = clamp_range_i32(e.sound_ai_limit, 0, 32);
    e.pass_road_refl       = clamp_range_i32(e.pass_road_refl, 0, 1);
    e.pass_para_refract    = clamp_range_i32(e.pass_para_refract, 0, 1);
    e.pass_shadow_map      = clamp_range_i32(e.pass_shadow_map, 0, 1);
    e.ai_blink_max_ms      = clamp_range_i32(e.ai_blink_max_ms, 0, 10000);
    e.blink_fast_shimmer   = clamp_range_i32(e.blink_fast_shimmer, 0, 1);

    e.max_hud_markers      = clamp_range_i32(e.max_hud_markers, 0, 64);
    e.hud_marker_scale_pct = clamp_range_i32(e.hud_marker_scale_pct, 20, 120);
    e.leaderboard_limit    = clamp_range_i32(e.leaderboard_limit, 8, 128);
    e.hud_next_delay_ms    = clamp_range_i32(e.hud_next_delay_ms, 0, 15000);

    e.traffic_max_vis      = clamp_range_i32(e.traffic_max_vis, 0, 128);
    e.traffic_max_phys     = clamp_range_i32(e.traffic_max_phys, 0, 64);
    e.traffic_wake_dist_m  = clamp_range_i32(e.traffic_wake_dist_m, 20, 300);
    e.traffic_multilane    = clamp_range_i32(e.traffic_multilane, 0, 1);

    e.large_race_threshold = clamp_range_i32(e.large_race_threshold, 4, 64);
    e.ai_interact_cap      = clamp_range_i32(e.ai_interact_cap, 4, 64);
    e.sim_catchup_guard    = clamp_range_i32(e.sim_catchup_guard, 0, 1);
    e.decal_max_inflight   = clamp_range_i32(e.decal_max_inflight, 1, 12);
    e.diag_log_enabled     = clamp_range_i32(e.diag_log_enabled, 0, 1);

    e.vis_rail_far_m       = clamp_range_i32(e.vis_rail_far_m, 50, 2000);
    e.vis_rail_div         = clamp_range_i32(e.vis_rail_div, 1, 16);
    e.vis_rail_tween       = clamp_range_i32(e.vis_rail_tween, 0, 1);
    e.exp_phys_hz          = clamp_range_i32(e.exp_phys_hz, 15, 60);
    e.ai_equal_forks       = clamp_range_i32(e.ai_equal_forks, 0, 1);
    e.rail_smooth_motion   = clamp_range_i32(e.rail_smooth_motion, 0, 1);
    e.minimap_overview     = clamp_range_i32(e.minimap_overview, 0, 1);
    e.minimap_dot_scale    = clamp_range_i32(e.minimap_dot_scale, 20, 100);
    e.minimap_size_pct     = clamp_range_i32(e.minimap_size_pct, 50, 250);
    e.minimap_max_dots     = clamp_range_i32(e.minimap_max_dots, 16, 2048);
    e.rail_fade_enabled    = clamp_range_i32(e.rail_fade_enabled, 0, 1);
    e.rail_fade_dist_m     = clamp_range_i32(e.rail_fade_dist_m, e.rail_min_vis_m, 800);
}

static void cfg_set_dir(const char* dir) {
    if (!dir || !dir[0]) return;
    pthread_mutex_lock(&g_cfg_mu);
    snprintf(g_cfg_path, sizeof(g_cfg_path), "%s/a8pp_racetweaks.cfg", dir);
    snprintf(g_ecfg_path, sizeof(g_ecfg_path), "%s/a8pp_engine.cfg", dir);
    pthread_mutex_unlock(&g_cfg_mu);
}

static RaceTweaksConfig cfg_snapshot() {
    pthread_mutex_lock(&g_cfg_mu);
    RaceTweaksConfig snap = g_cfg;
    pthread_mutex_unlock(&g_cfg_mu);
    return snap;
}

static EngineConfig ecfg_snapshot() {
    pthread_mutex_lock(&g_cfg_mu);
    EngineConfig snap = g_ecfg;
    pthread_mutex_unlock(&g_cfg_mu);
    return snap;
}

static void ecfg_apply_array(const int32_t* v, int count) {
    if (!v || count <= 0) return;
    pthread_mutex_lock(&g_cfg_mu);
    if (count > 0)  g_ecfg.max_vis_cars         = v[0];
    if (count > 1)  g_ecfg.adaptive_vis_enabled = v[1];
    if (count > 2)  g_ecfg.min_vis_cars         = v[2];
    if (count > 3)  g_ecfg.far_horizon_m        = v[3];
    if (count > 4)  g_ecfg.rail_min_vis_m       = v[4];
    if (count > 5)  g_ecfg.rail_max_vis_m       = v[5];
    if (count > 6)  g_ecfg.rail_ground_snap     = v[6];
    if (count > 7)  g_ecfg.detach_rail_bullet   = v[7];
    if (count > 8)  g_ecfg.wave_release_ms      = v[8];
    if (count > 9)  g_ecfg.hidden_rail_div      = v[9];
    if (count > 10) g_ecfg.max_phys_cars        = v[10];
    if (count > 11) g_ecfg.launch_phys_cars     = v[11];
    if (count > 12) g_ecfg.phys_wake_dist_m     = v[12];
    if (count > 13) g_ecfg.phys_demote_dist_m   = v[13];
    if (count > 14) g_ecfg.behind_demote_dist_m = v[14];
    if (count > 15) g_ecfg.phys_separation      = v[15];
    if (count > 16) g_ecfg.high_poly_ai_limit   = v[16];
    if (count > 17) g_ecfg.lod1_max_cars        = v[17];
    if (count > 18) g_ecfg.lod1_dist_m          = v[18];
    if (count > 19) g_ecfg.lod2_max_cars        = v[19];
    if (count > 20) g_ecfg.lod2_dist_m          = v[20];
    if (count > 21) g_ecfg.wheel_anim_dist_m    = v[21];
    if (count > 22) g_ecfg.shadow_max_cars      = v[22];
    if (count > 23) g_ecfg.refl_max_cars        = v[23];
    if (count > 24) g_ecfg.fx_max_cars          = v[24];
    if (count > 25) g_ecfg.lights_max_cars      = v[25];
    if (count > 26) g_ecfg.decal_ai_limit       = v[26];
    if (count > 27) g_ecfg.sound_ai_limit       = v[27];
    if (count > 28) g_ecfg.pass_road_refl       = v[28];
    if (count > 29) g_ecfg.pass_para_refract    = v[29];
    if (count > 30) g_ecfg.pass_shadow_map      = v[30];
    if (count > 31) g_ecfg.ai_blink_max_ms      = v[31];
    if (count > 32) g_ecfg.blink_fast_shimmer   = v[32];
    if (count > 33) g_ecfg.max_hud_markers      = v[33];
    if (count > 34) g_ecfg.hud_marker_scale_pct = v[34];
    if (count > 35) g_ecfg.leaderboard_limit    = v[35];
    if (count > 36) g_ecfg.hud_next_delay_ms    = v[36];
    if (count > 37) g_ecfg.traffic_max_vis      = v[37];
    if (count > 38) g_ecfg.traffic_max_phys     = v[38];
    if (count > 39) g_ecfg.traffic_wake_dist_m  = v[39];
    if (count > 40) g_ecfg.traffic_multilane    = v[40];
    if (count > 41) g_ecfg.large_race_threshold = v[41];
    if (count > 42) g_ecfg.ai_interact_cap      = v[42];
    if (count > 43) g_ecfg.sim_catchup_guard    = v[43];
    if (count > 44) g_ecfg.decal_max_inflight   = v[44];
    if (count > 45) g_ecfg.diag_log_enabled     = v[45];
    if (count > 46) g_ecfg.vis_rail_far_m       = v[46];
    if (count > 47) g_ecfg.vis_rail_div         = v[47];
    if (count > 48) g_ecfg.vis_rail_tween       = v[48];
    if (count > 49) g_ecfg.exp_phys_hz          = v[49];
    if (count > 50) g_ecfg.ai_equal_forks       = v[50];
    if (count > 51) g_ecfg.rail_smooth_motion   = v[51];
    if (count > 52) g_ecfg.minimap_overview     = v[52];
    if (count > 53) g_ecfg.minimap_dot_scale    = v[53];
    if (count > 54) g_ecfg.minimap_size_pct     = v[54];
    if (count > 55) g_ecfg.minimap_max_dots     = v[55];
    if (count > 56) g_ecfg.rail_fade_enabled    = v[56];
    if (count > 57) g_ecfg.rail_fade_dist_m     = v[57];
    ecfg_sanitize(g_ecfg);
    EngineConfig s = g_ecfg;
    pthread_mutex_unlock(&g_cfg_mu);
    CFG_LOGI("EngineConfig applied: maxVis=%d(adapt=%d,min=%d) far=%dm rail=[%d..%dm,fade=%d@%dm] phys=%d(wake=%d/dem=%d,hz=%d) hud=%d(%d%%) lb=%d",
             s.max_vis_cars, s.adaptive_vis_enabled, s.min_vis_cars, s.far_horizon_m,
             s.rail_min_vis_m, s.rail_max_vis_m, s.rail_fade_enabled, s.rail_fade_dist_m,
             s.max_phys_cars, s.phys_wake_dist_m,
             s.phys_demote_dist_m, s.exp_phys_hz, s.max_hud_markers, s.hud_marker_scale_pct, s.leaderboard_limit);
}

static void ecfg_load() {
    pthread_mutex_lock(&g_cfg_mu);
    FILE* f = fopen(g_ecfg_path, "r");
    if (!f) {
        pthread_mutex_unlock(&g_cfg_mu);
        return;
    }
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        int32_t val = 0;
        char key[64];
        if (sscanf(line, "%63[^=]=%d", key, &val) != 2) continue;
        if      (!strcmp(key, "max_vis_cars"))         g_ecfg.max_vis_cars = val;
        else if (!strcmp(key, "adaptive_vis_enabled")) g_ecfg.adaptive_vis_enabled = val;
        else if (!strcmp(key, "min_vis_cars"))         g_ecfg.min_vis_cars = val;
        else if (!strcmp(key, "far_horizon_m"))        g_ecfg.far_horizon_m = val;
        else if (!strcmp(key, "rail_min_vis_m"))       g_ecfg.rail_min_vis_m = val;
        else if (!strcmp(key, "rail_max_vis_m"))       g_ecfg.rail_max_vis_m = val;
        else if (!strcmp(key, "rail_ground_snap"))     g_ecfg.rail_ground_snap = val;
        else if (!strcmp(key, "detach_rail_bullet"))   g_ecfg.detach_rail_bullet = val;
        else if (!strcmp(key, "wave_release_ms"))      g_ecfg.wave_release_ms = val;
        else if (!strcmp(key, "hidden_rail_div"))      g_ecfg.hidden_rail_div = val;
        else if (!strcmp(key, "max_phys_cars"))        g_ecfg.max_phys_cars = val;
        else if (!strcmp(key, "launch_phys_cars"))     g_ecfg.launch_phys_cars = val;
        else if (!strcmp(key, "phys_wake_dist_m"))     g_ecfg.phys_wake_dist_m = val;
        else if (!strcmp(key, "phys_demote_dist_m"))   g_ecfg.phys_demote_dist_m = val;
        else if (!strcmp(key, "behind_demote_dist_m")) g_ecfg.behind_demote_dist_m = val;
        else if (!strcmp(key, "phys_separation"))      g_ecfg.phys_separation = val;
        else if (!strcmp(key, "high_poly_ai_limit"))   g_ecfg.high_poly_ai_limit = val;
        else if (!strcmp(key, "lod1_max_cars"))        g_ecfg.lod1_max_cars = val;
        else if (!strcmp(key, "lod1_dist_m"))          g_ecfg.lod1_dist_m = val;
        else if (!strcmp(key, "lod2_max_cars"))        g_ecfg.lod2_max_cars = val;
        else if (!strcmp(key, "lod2_dist_m"))          g_ecfg.lod2_dist_m = val;
        else if (!strcmp(key, "wheel_anim_dist_m"))    g_ecfg.wheel_anim_dist_m = val;
        else if (!strcmp(key, "shadow_max_cars"))      g_ecfg.shadow_max_cars = val;
        else if (!strcmp(key, "refl_max_cars"))        g_ecfg.refl_max_cars = val;
        else if (!strcmp(key, "fx_max_cars"))          g_ecfg.fx_max_cars = val;
        else if (!strcmp(key, "lights_max_cars"))      g_ecfg.lights_max_cars = val;
        else if (!strcmp(key, "decal_ai_limit"))       g_ecfg.decal_ai_limit = val;
        else if (!strcmp(key, "sound_ai_limit"))       g_ecfg.sound_ai_limit = val;
        else if (!strcmp(key, "pass_road_refl"))       g_ecfg.pass_road_refl = val;
        else if (!strcmp(key, "pass_para_refract"))    g_ecfg.pass_para_refract = val;
        else if (!strcmp(key, "pass_shadow_map"))      g_ecfg.pass_shadow_map = val;
        else if (!strcmp(key, "ai_blink_max_ms"))      g_ecfg.ai_blink_max_ms = val;
        else if (!strcmp(key, "blink_fast_shimmer"))   g_ecfg.blink_fast_shimmer = val;
        else if (!strcmp(key, "max_hud_markers"))      g_ecfg.max_hud_markers = val;
        else if (!strcmp(key, "hud_marker_scale_pct")) g_ecfg.hud_marker_scale_pct = val;
        else if (!strcmp(key, "leaderboard_limit"))    g_ecfg.leaderboard_limit = val;
        else if (!strcmp(key, "hud_next_delay_ms"))    g_ecfg.hud_next_delay_ms = val;
        else if (!strcmp(key, "traffic_max_vis"))      g_ecfg.traffic_max_vis = val;
        else if (!strcmp(key, "traffic_max_phys"))     g_ecfg.traffic_max_phys = val;
        else if (!strcmp(key, "traffic_wake_dist_m"))  g_ecfg.traffic_wake_dist_m = val;
        else if (!strcmp(key, "traffic_multilane"))    g_ecfg.traffic_multilane = val;
        else if (!strcmp(key, "large_race_threshold")) g_ecfg.large_race_threshold = val;
        else if (!strcmp(key, "ai_interact_cap"))      g_ecfg.ai_interact_cap = val;
        else if (!strcmp(key, "sim_catchup_guard"))    g_ecfg.sim_catchup_guard = val;
        else if (!strcmp(key, "decal_max_inflight"))   g_ecfg.decal_max_inflight = val;
        else if (!strcmp(key, "diag_log_enabled"))     g_ecfg.diag_log_enabled = val;
        else if (!strcmp(key, "vis_rail_far_m"))       g_ecfg.vis_rail_far_m = val;
        else if (!strcmp(key, "vis_rail_div"))         g_ecfg.vis_rail_div = val;
        else if (!strcmp(key, "vis_rail_tween"))       g_ecfg.vis_rail_tween = val;
        else if (!strcmp(key, "exp_phys_hz"))          g_ecfg.exp_phys_hz = val;
        else if (!strcmp(key, "ai_equal_forks"))       g_ecfg.ai_equal_forks = val;
        else if (!strcmp(key, "rail_smooth_motion"))   g_ecfg.rail_smooth_motion = val;
        else if (!strcmp(key, "minimap_overview"))     g_ecfg.minimap_overview = val;
        else if (!strcmp(key, "minimap_dot_scale"))    g_ecfg.minimap_dot_scale = val;
        else if (!strcmp(key, "minimap_size_pct"))     g_ecfg.minimap_size_pct = val;
        else if (!strcmp(key, "minimap_max_dots"))     g_ecfg.minimap_max_dots = val;
        else if (!strcmp(key, "rail_fade_enabled"))    g_ecfg.rail_fade_enabled = val;
        else if (!strcmp(key, "rail_fade_dist_m"))     g_ecfg.rail_fade_dist_m = val;
    }
    fclose(f);
    ecfg_sanitize(g_ecfg);
    pthread_mutex_unlock(&g_cfg_mu);
}

static void cfg_load() {
    pthread_mutex_lock(&g_cfg_mu);
    FILE* f = fopen(g_cfg_path, "r");
    if (f) {
        bool saw_elim_ms = false;
        char line[128];
        while (fgets(line, sizeof(line), f)) {
            long long v = 0;
            if (sscanf(line, "racers=%lld", &v) == 1)          g_cfg.racers     = clamp_nonneg_i32(v);
            else if (sscanf(line, "laps=%lld", &v) == 1)       g_cfg.laps       = clamp_nonneg_i32(v);
            else if (sscanf(line, "elim_ms=%lld", &v) == 1)    { g_cfg.elim_ms  = clamp_nonneg_i32(v); saw_elim_ms = true; }
            else if (sscanf(line, "elim_sec=%lld", &v) == 1 && !saw_elim_ms) {
                int32_t sec = clamp_nonneg_i32(v);
                g_cfg.elim_ms = (sec > 0 && sec < 2000000) ? (sec * 1000) : 0;
            }
            else if (sscanf(line, "knockdown=%lld", &v) == 1)  g_cfg.knockdown  = clamp_nonneg_i32(v);
            else if (sscanf(line, "traffic=%lld", &v) == 1)    g_cfg.traffic    = clamp_nonneg_i32(v);
            else if (sscanf(line, "gui_ts=%lld", &v) == 1)     g_cfg.gui_ts     = (int64_t)v;
        }
        fclose(f);
    }
    pthread_mutex_unlock(&g_cfg_mu);
    ecfg_load();
}

static void cfg_save() {
    pthread_mutex_lock(&g_cfg_mu);
    FILE* f = fopen(g_cfg_path, "w");
    if (!f) {
        CFG_LOGW("Failed to save config to %s", g_cfg_path);
        pthread_mutex_unlock(&g_cfg_mu);
        return;
    }
    fprintf(f, "racers=%d\n", g_cfg.racers);
    fprintf(f, "laps=%d\n", g_cfg.laps);
    fprintf(f, "elim_ms=%d\n", g_cfg.elim_ms);
    fprintf(f, "knockdown=%d\n", g_cfg.knockdown);
    fprintf(f, "traffic=%d\n", g_cfg.traffic);
    fprintf(f, "gui_ts=%lld\n", (long long)g_cfg.gui_ts);
    fclose(f);
    pthread_mutex_unlock(&g_cfg_mu);
}

static bool cfg_apply_from_gui(int64_t gui_ts, int32_t racers, int32_t laps,
                               int32_t elim_ms, int32_t knockdown, int32_t traffic) {
    if (gui_ts <= 0) return false;
    bool updated = false;
    pthread_mutex_lock(&g_cfg_mu);
    if (gui_ts > g_cfg.gui_ts) {
        g_cfg.racers    = clamp_nonneg_i32(racers);
        g_cfg.laps      = clamp_nonneg_i32(laps);
        g_cfg.elim_ms   = clamp_nonneg_i32(elim_ms);
        g_cfg.knockdown = clamp_nonneg_i32(knockdown);
        g_cfg.traffic   = clamp_nonneg_i32(traffic);
        g_cfg.gui_ts    = gui_ts;
        updated = true;
    }
    pthread_mutex_unlock(&g_cfg_mu);
    if (updated) {
        cfg_save();
        CFG_LOGI("Applied RaceTweaksConfig from GUI (ts=%lld): R=%d L=%d E=%dms KD=%d T=%d",
                 (long long)gui_ts, racers, laps, elim_ms, knockdown, traffic);
    }
    return updated;
}

static void cfg_reset() {
    pthread_mutex_lock(&g_cfg_mu);
    g_cfg.racers = 0;
    g_cfg.laps = 0;
    g_cfg.elim_ms = 0;
    g_cfg.knockdown = 0;
    g_cfg.traffic = 0;
    pthread_mutex_unlock(&g_cfg_mu);
    cfg_save();
}

static inline int32_t step_preset(int32_t cur, const int32_t* table, int count, int dir) {
    if (dir > 0) {
        for (int i = 0; i < count; ++i) {
            if (table[i] > cur) return table[i];
        }
        return table[0];
    } else {
        for (int i = count - 1; i >= 0; --i) {
            if (table[i] < cur) return table[i];
        }
        return table[count - 1];
    }
}

static const int32_t PRESET_RACERS[]    = { 0, 1, 2, 4, 8, 12, 16, 24, 32, 64, 128, 256, 512, 1024, 2048 };
static const int32_t PRESET_LAPS[]      = { 0, 1, 2, 3, 5, 10, 20, 50, 99 };
// Elimination interval presets in milliseconds (0=Default, 0.1s, 0.333s, 0.5s, 1s, 5s, 10s, 15s, 20s, 30s, 45s, 60s, 120s)
static const int32_t PRESET_ELIM_MS[]   = { 0, 100, 333, 500, 1000, 5000, 10000, 15000, 20000, 30000, 45000, 60000, 120000 };
static const int32_t PRESET_KNOCKDOWN[] = { 0, 5, 10, 15, 30, 50, 100, 500, 1000 };
static const int32_t PRESET_TRAFFIC[]   = { 0, 2, 4, 8, 12, 16, 24, 32, 64, 128, 256, 512, 1024, 2048 };

// Low-frequency game diagnostics. Close each batch so a process kill cannot
// strand the last load report in a libc buffer. No open handles across races.
namespace a8diag {
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static char path[sizeof(g_cfg_path)];
static void start() {
    if (!ecfg_snapshot().diag_log_enabled) return;
    char buf[sizeof(path)];
    pthread_mutex_lock(&g_cfg_mu);
    snprintf(buf, sizeof(buf), "%s", g_cfg_path);
    pthread_mutex_unlock(&g_cfg_mu);
    char* leaf = strrchr(buf, '/');
    if (!leaf || size_t(buf + sizeof(buf) - leaf) < sizeof("/a8pp_diag.log")) return;
    strcpy(leaf, "/a8pp_diag.log");
    pthread_mutex_lock(&mu);
    snprintf(path, sizeof(path), "%s", buf);
    // Keep a rolling multi-race log (truncate only above 256 KB) so back-to-back map tests stay intact.
    long cur_sz = 0;
    if (FILE* rf = fopen(path, "r")) {
        if (fseek(rf, 0, SEEK_END) == 0) cur_sz = ftell(rf);
        fclose(rf);
    }
    FILE* f = fopen(path, (cur_sz > 262144L) ? "w" : "a");
    if (f) {
        fprintf(f, "\n=== A8PP RACE START ===\n");
        fclose(f);
    } else CFG_LOGW("Cannot open %s", path);
    pthread_mutex_unlock(&mu);
}
__attribute__((format(printf, 2, 3)))
static void log(const char* tag, const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, tag, "%s", line);
    if (!ecfg_snapshot().diag_log_enabled) return;
    pthread_mutex_lock(&mu);
    FILE* f = path[0] ? fopen(path, "a") : nullptr;
    if (f) {
        fprintf(f, "%s %s\n", tag, line);
        fclose(f);
    }
    pthread_mutex_unlock(&mu);
}
}
