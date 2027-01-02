#pragma once
// Persistent race tweak settings + full engine/render/rail/physics/HUD/cheat tuning config
// + thread-safe mutex mailbox for Java -> game-thread updates.
// Supports unrestricted Racers/Laps, decimal millisecond Elimination Time (elim_ms),
// Knockdown target limit, Traffic flow count, and runtime engine & cheat parameters.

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

static constexpr int ENGINE_CFG_COUNT = 82;

struct EngineConfig {
    // Group 1: Rendering & Visibility
    int32_t max_vis_cars         = 720;   // [0]  16..16384
    int32_t adaptive_vis_enabled = 1;     // [1]  0..1
    int32_t min_vis_cars         = 360;   // [2]  16..16384
    int32_t far_horizon_m        = 1200;  // [3]  0..4000

    // Group 2: Rail Mode Cars
    int32_t rail_min_vis_m       = 60;    // [4]  0..300
    int32_t rail_max_vis_m       = 1200;  // [5]  0..4000 (0 = follow far_horizon_m)
    int32_t rail_ground_snap     = 1;     // [6]  0..1
    int32_t detach_rail_bullet   = 1;     // [7]  0..1
    int32_t wave_release_ms      = 60;    // [8]  5..500
    int32_t hidden_rail_div      = 16;    // [9]  1..128

    // Group 3: Active Physics Bubble
    int32_t max_phys_cars        = 112;   // [10] 8..256
    int32_t launch_phys_cars     = 64;    // [11] 8..256
    int32_t phys_wake_dist_m     = 165;   // [12] 30..300
    int32_t phys_demote_dist_m   = 215;   // [13] 50..500
    int32_t behind_demote_dist_m = 38;    // [14] 10..150
    int32_t phys_separation      = 1;     // [15] 0..1

    // Group 4: Quality, Model LOD & Visual FX
    int32_t high_poly_ai_limit   = 31;    // [16] 0..512
    int32_t lod1_max_cars        = 12;    // [17] 0..128
    int32_t lod1_dist_m          = 35;    // [18] 5..200
    int32_t lod2_max_cars        = 32;    // [19] 0..256
    int32_t lod2_dist_m          = 75;    // [20] 10..350
    int32_t wheel_anim_dist_m    = 75;    // [21] 0..300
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
    int32_t traffic_max_vis      = 80;    // [37] 0..4096
    int32_t traffic_max_phys     = 16;    // [38] 0..256
    int32_t traffic_wake_dist_m  = 95;    // [39] 20..250
    int32_t traffic_multilane    = 1;     // [40] 0..1

    // Group 7: Advanced Engine & Diagnostics
    int32_t large_race_threshold = 24;    // [41] 4..64
    int32_t ai_interact_cap      = 24;    // [42] 4..64
    int32_t sim_catchup_guard    = 1;     // [43] 0..1
    int32_t decal_max_inflight   = 6;     // [44] 1..12
    int32_t diag_log_enabled     = 1;     // [45] 0..1

    // Group 8: Distant Visible-Rail Staggered Update & Interpolation
    int32_t vis_rail_far_m       = 200;   // [46] 0..1000
    int32_t vis_rail_div         = 3;     // [47] 1..16 (1 = off / full 60Hz)
    int32_t vis_rail_tween       = 1;     // [48] 0..1 (60Hz two-point lerp/nlerp)

    // Group 9: Physics Rate
    int32_t exp_phys_hz          = 60;    // [49] 15..60 (60 = vanilla default; <60 = lower Bullet step rate)

    // Group 10: AI Fork Routing & Smooth Rail Physics
    int32_t ai_equal_forks       = 1;     // [50] 0..1 (uniform 1/K fork routing for both Physics & Rail AI)
    int32_t rail_smooth_motion   = 1;     // [51] 0..1 (Hermite spline + surface normal slerp + anti-levitation ballistic ramps)

    // Group 11: Minimap Overview, Size, Dot Scale & Dot Cap
    int32_t minimap_overview     = 0;     // [52] 0..1 (fixed non-rotating full-track overview minimap, no edge fade)
    int32_t minimap_dot_scale    = 50;    // [53] 20..100 (% scale for AI opponent dots on minimap)
    int32_t minimap_size_pct     = 100;   // [54] 50..250 (% on-screen minimap display size, both modes)
    int32_t minimap_max_dots     = 128;   // [55] 16..16384 (max AI opponent dots rendered on minimap)

    // Group 12: No-Collision Vehicle Smooth Proximity Fade (Rail AI, Invincible Physical AI, Ghost Traffic)
    int32_t rail_fade_enabled    = 1;     // [56] 0..1 (fade no-collision vehicles smoothly between rail_fade_dist_m and rail_min_vis_m)
    int32_t rail_fade_dist_m     = 100;   // [57] 0..400 (always >= rail_min_vis_m; distance where fade begins)

    // Group 13: Cheats & Physics Fun (Player-scoped, live-tunable)
    int32_t cheat_god_mode          = 0;   // [58] 0..1 (player immune to crash/flip/takedown/infection wrecks)
    int32_t cheat_inf_nitro         = 0;   // [59] 0..1 (player infinite nitro + bike supercharge)
    int32_t cheat_mass_pct          = 100; // [60] 10..5000 (% vehicle weight; >100% rams opponents/traffic flying!)
    int32_t cheat_instant_kd        = 0;   // [61] 0..1 (touching any AI opponent triggers instant Takedown)
    int32_t cheat_top_speed_pct     = 100; // [62] 50..500 (% player top speed cap + autopilot; 505 = unlimited)
    int32_t cheat_accel_pct         = 100; // [63] 50..500 (% player handling-safe accel & nitro thrust)
    int32_t cheat_gravity_pct       = 100; // [64] 20..300 (% player gravity scale)
    int32_t cheat_ai_speed_pct      = 100; // [65] 0..500 (% AI opponent speed scale, both Physics & Rail)

    // Group 14: Pre-Race Cutscene & Countdown Skip (All SP modes, live-tunable)
    int32_t skip_prerace_cinematic  = 0;   // [66] 0..1 (skip pre-race track flyby CinematicSP on start & restart)
    int32_t skip_countdown          = 0;   // [67] 0..1 (skip 3-2-1 countdown camera cuts -> instant GO!)

    // Group 15: In-Game Floating Overlay, Autopilot, Hide Game HUD & Cinema Mode
    int32_t floating_overlay_enabled = 0;  // [68] 0..1 (show draggable floating ball inside game)
    int32_t autopilot_enabled        = 0;  // [69] 0..1 (vanilla post-finish autopilot)
    int32_t hide_game_hud            = 0;  // [70] 0..1 (hide all in-game HUD)
    int32_t cinema_mode              = 0;  // [71] 0..1 (vanilla post-finish EndRace camera + auto hide HUD + autopilot)
    int32_t freecam_clean_filters    = 1;  // [72] 0..1 (Free Cam blocks transient lens filters while keeping track zone LUTs)
    int32_t mt_worker_enabled        = 1;  // [73] 0..1 (4-thread worker pool for parallel cull/tween/renderpass/sort)
    int32_t gpu_instancing           = 1;  // [74] master, including traffic
    int32_t gpu_inst_game_cam        = 1;  // [75] 0..1 (race and cinematic cameras)
    int32_t gpu_inst_min_dist_m      = 60; // [76] 0..500 (racers, all cameras)
    int32_t traffic_density_pct      = 100; // [77] 25..500 (% traffic spawn packing density; 100=default)
    int32_t ai_vehicle_type          = 0;   // [78] 0=All, 1=Cars Only, 2=Bikes Only
    int32_t range_ring_player_center = 1;   // [79] 0=live active ref, 1=always center 3D range sphere on player
    int32_t gpu_proxy_dist_m         = 250; // [80] 0..2000 (0=off; far cars merged into 1-draw-call proxy super-batch)
    int32_t bike_cull_dist_m         = 220; // [81] 0..2000 (0=off; hide distant non-physical motorbikes completely)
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
    e.max_vis_cars         = clamp_range_i32(e.max_vis_cars, 16, 16384);
    e.adaptive_vis_enabled = clamp_range_i32(e.adaptive_vis_enabled, 0, 1);
    e.min_vis_cars         = clamp_range_i32(e.min_vis_cars, 16, e.max_vis_cars);
    e.far_horizon_m        = clamp_range_i32(e.far_horizon_m, 0, 4000);

    e.rail_min_vis_m       = clamp_range_i32(e.rail_min_vis_m, 0, 300);
    e.rail_max_vis_m       = clamp_range_i32(e.rail_max_vis_m, 0, 4000);
    e.rail_ground_snap     = 1;
    e.detach_rail_bullet   = 1;
    e.wave_release_ms      = clamp_range_i32(e.wave_release_ms, 5, 500);
    e.hidden_rail_div      = clamp_range_i32(e.hidden_rail_div, 1, 128);

    e.max_phys_cars        = clamp_range_i32(e.max_phys_cars, 8, 256);
    e.launch_phys_cars     = clamp_range_i32(e.launch_phys_cars, 8, 256);
    e.phys_wake_dist_m     = clamp_range_i32(e.phys_wake_dist_m, 30, 300);
    e.phys_demote_dist_m   = clamp_range_i32(e.phys_demote_dist_m, e.phys_wake_dist_m + 15, 500);
    e.behind_demote_dist_m = clamp_range_i32(e.behind_demote_dist_m, 10, 150);
    e.phys_separation      = clamp_range_i32(e.phys_separation, 0, 1);

    e.high_poly_ai_limit   = clamp_range_i32(e.high_poly_ai_limit, 0, 512);
    e.lod1_max_cars        = clamp_range_i32(e.lod1_max_cars, 0, 128);
    e.lod1_dist_m          = clamp_range_i32(e.lod1_dist_m, 5, 200);
    e.lod2_max_cars        = clamp_range_i32(e.lod2_max_cars, 0, 256);
    e.lod2_dist_m          = clamp_range_i32(e.lod2_dist_m, e.lod1_dist_m, 350);
    e.wheel_anim_dist_m    = clamp_range_i32(e.wheel_anim_dist_m, 0, 300);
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

    e.traffic_max_vis      = clamp_range_i32(e.traffic_max_vis, 0, 4096);
    e.traffic_max_phys     = clamp_range_i32(e.traffic_max_phys, 0, 256);
    e.traffic_wake_dist_m  = clamp_range_i32(e.traffic_wake_dist_m, 20, 250);
    e.traffic_multilane    = clamp_range_i32(e.traffic_multilane, 0, 1);

    e.large_race_threshold = clamp_range_i32(e.large_race_threshold, 4, 64);
    e.ai_interact_cap      = clamp_range_i32(e.ai_interact_cap, 4, 64);
    e.sim_catchup_guard    = clamp_range_i32(e.sim_catchup_guard, 0, 1);
    e.decal_max_inflight   = clamp_range_i32(e.decal_max_inflight, 1, 12);
    e.diag_log_enabled     = clamp_range_i32(e.diag_log_enabled, 0, 1);

    e.vis_rail_far_m       = clamp_range_i32(e.vis_rail_far_m, 0, 1000);
    e.vis_rail_div         = clamp_range_i32(e.vis_rail_div, 1, 16);
    e.vis_rail_tween       = clamp_range_i32(e.vis_rail_tween, 0, 1);
    e.exp_phys_hz          = clamp_range_i32(e.exp_phys_hz, 15, 60);
    e.ai_equal_forks       = clamp_range_i32(e.ai_equal_forks, 0, 1);
    e.rail_smooth_motion   = 1;
    e.minimap_overview     = clamp_range_i32(e.minimap_overview, 0, 1);
    e.minimap_dot_scale    = clamp_range_i32(e.minimap_dot_scale, 20, 100);
    e.minimap_size_pct     = clamp_range_i32(e.minimap_size_pct, 50, 250);
    e.minimap_max_dots     = clamp_range_i32(e.minimap_max_dots, 16, 16384);
    e.rail_fade_enabled    = clamp_range_i32(e.rail_fade_enabled, 0, 1);
    e.rail_fade_dist_m     = clamp_range_i32(e.rail_fade_dist_m, e.rail_min_vis_m, 400);

    e.cheat_god_mode          = clamp_range_i32(e.cheat_god_mode, 0, 1);
    e.cheat_inf_nitro         = clamp_range_i32(e.cheat_inf_nitro, 0, 1);
    e.cheat_mass_pct          = clamp_range_i32(e.cheat_mass_pct, 10, 5000);
    e.cheat_instant_kd        = clamp_range_i32(e.cheat_instant_kd, 0, 1);
    e.cheat_top_speed_pct     = clamp_range_i32(e.cheat_top_speed_pct, 50, 505);
    e.cheat_accel_pct         = clamp_range_i32(e.cheat_accel_pct, 50, 500);
    e.cheat_gravity_pct       = clamp_range_i32(e.cheat_gravity_pct, 20, 300);
    e.cheat_ai_speed_pct      = clamp_range_i32(e.cheat_ai_speed_pct, 0, 500);
    e.skip_prerace_cinematic  = clamp_range_i32(e.skip_prerace_cinematic, 0, 1);
    e.skip_countdown          = clamp_range_i32(e.skip_countdown, 0, 1);
    e.floating_overlay_enabled = clamp_range_i32(e.floating_overlay_enabled, 0, 1);
    e.autopilot_enabled        = clamp_range_i32(e.autopilot_enabled, 0, 1);
    e.hide_game_hud            = clamp_range_i32(e.hide_game_hud, 0, 1);
    e.cinema_mode              = clamp_range_i32(e.cinema_mode, 0, 1);
    e.freecam_clean_filters    = clamp_range_i32(e.freecam_clean_filters, 0, 1);
    e.mt_worker_enabled        = clamp_range_i32(e.mt_worker_enabled, 0, 1);
    e.gpu_instancing           = clamp_range_i32(e.gpu_instancing, 0, 1);
    e.gpu_inst_game_cam        = clamp_range_i32(e.gpu_inst_game_cam, 0, 1);
    e.gpu_inst_min_dist_m      = clamp_range_i32(e.gpu_inst_min_dist_m, 0, 500);
    e.traffic_density_pct      = clamp_range_i32(e.traffic_density_pct, 25, 500);
    e.ai_vehicle_type          = clamp_range_i32(e.ai_vehicle_type, 0, 2);
    e.range_ring_player_center = clamp_range_i32(e.range_ring_player_center, 0, 1);
    e.gpu_proxy_dist_m         = clamp_range_i32(e.gpu_proxy_dist_m, 0, 2000);
    e.bike_cull_dist_m         = clamp_range_i32(e.bike_cull_dist_m, 0, 2000);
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
    if (count > 58) g_ecfg.cheat_god_mode          = v[58];
    if (count > 59) g_ecfg.cheat_inf_nitro         = v[59];
    if (count > 60) g_ecfg.cheat_mass_pct          = v[60];
    if (count > 61) g_ecfg.cheat_instant_kd        = v[61];
    if (count > 62) g_ecfg.cheat_top_speed_pct     = v[62];
    if (count > 63) g_ecfg.cheat_accel_pct         = v[63];
    if (count > 64) g_ecfg.cheat_gravity_pct       = v[64];
    if (count > 65) g_ecfg.cheat_ai_speed_pct      = v[65];
    if (count > 66) g_ecfg.skip_prerace_cinematic  = v[66];
    if (count > 67) g_ecfg.skip_countdown          = v[67];
    if (count > 68) g_ecfg.floating_overlay_enabled = v[68];
    if (count > 69) g_ecfg.autopilot_enabled        = v[69];
    if (count > 70) g_ecfg.hide_game_hud            = v[70];
    if (count > 71) g_ecfg.cinema_mode              = v[71];
    if (count > 72) g_ecfg.freecam_clean_filters    = v[72];
    if (count > 73) g_ecfg.mt_worker_enabled        = v[73];
    if (count > 74) g_ecfg.gpu_instancing           = v[74];
    if (count > 75) g_ecfg.gpu_inst_game_cam        = v[75];
    if (count > 76) g_ecfg.gpu_inst_min_dist_m      = v[76];
    if (count > 77) g_ecfg.traffic_density_pct      = v[77];
    if (count > 78) g_ecfg.ai_vehicle_type          = v[78];
    if (count > 79) g_ecfg.range_ring_player_center = v[79];
    if (count > 80) g_ecfg.gpu_proxy_dist_m         = v[80];
    if (count > 81) g_ecfg.bike_cull_dist_m         = v[81];
    ecfg_sanitize(g_ecfg);
    EngineConfig s = g_ecfg;
    pthread_mutex_unlock(&g_cfg_mu);
    CFG_LOGI("EngineConfig applied: maxVis=%d(adapt=%d,min=%d) far=%dm rail=[%d..%dm,fade=%d@%dm] phys=%d(wake=%d/dem=%d,hz=%d) "
             "cheats=[god=%d nitro=%d mass=%d%% kd=%d spd=%d%% acc=%d%% grav=%d%% aiSpd=%d%% skipCin=%d skipCd=%d]",
             s.max_vis_cars, s.adaptive_vis_enabled, s.min_vis_cars, s.far_horizon_m,
             s.rail_min_vis_m, s.rail_max_vis_m, s.rail_fade_enabled, s.rail_fade_dist_m,
             s.max_phys_cars, s.phys_wake_dist_m, s.phys_demote_dist_m, s.exp_phys_hz,
             s.cheat_god_mode, s.cheat_inf_nitro, s.cheat_mass_pct, s.cheat_instant_kd,
             s.cheat_top_speed_pct, s.cheat_accel_pct, s.cheat_gravity_pct, s.cheat_ai_speed_pct,
             s.skip_prerace_cinematic, s.skip_countdown);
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
        else if (!strcmp(key, "cheat_god_mode"))          g_ecfg.cheat_god_mode = val;
        else if (!strcmp(key, "cheat_inf_nitro"))         g_ecfg.cheat_inf_nitro = val;
        else if (!strcmp(key, "cheat_mass_pct"))          g_ecfg.cheat_mass_pct = val;
        else if (!strcmp(key, "cheat_instant_kd"))        g_ecfg.cheat_instant_kd = val;
        else if (!strcmp(key, "cheat_top_speed_pct"))     g_ecfg.cheat_top_speed_pct = val;
        else if (!strcmp(key, "cheat_accel_pct"))         g_ecfg.cheat_accel_pct = val;
        else if (!strcmp(key, "cheat_gravity_pct"))       g_ecfg.cheat_gravity_pct = val;
        else if (!strcmp(key, "cheat_ai_speed_pct"))      g_ecfg.cheat_ai_speed_pct = val;
        else if (!strcmp(key, "skip_prerace_cinematic"))  g_ecfg.skip_prerace_cinematic = val;
        else if (!strcmp(key, "skip_countdown"))          g_ecfg.skip_countdown = val;
        else if (!strcmp(key, "floating_overlay_enabled")) g_ecfg.floating_overlay_enabled = val;
        else if (!strcmp(key, "autopilot_enabled"))        g_ecfg.autopilot_enabled = val;
        else if (!strcmp(key, "hide_game_hud"))            g_ecfg.hide_game_hud = val;
        else if (!strcmp(key, "cinema_mode"))              g_ecfg.cinema_mode = val;
        else if (!strcmp(key, "freecam_clean_filters"))    g_ecfg.freecam_clean_filters = val;
        else if (!strcmp(key, "mt_worker_enabled"))        g_ecfg.mt_worker_enabled = val;
        else if (!strcmp(key, "gpu_instancing"))           g_ecfg.gpu_instancing = val;
        else if (!strcmp(key, "gpu_inst_game_cam"))        g_ecfg.gpu_inst_game_cam = val;
        else if (!strcmp(key, "gpu_inst_min_dist_m"))      g_ecfg.gpu_inst_min_dist_m = val;
        else if (!strcmp(key, "traffic_density_pct"))      g_ecfg.traffic_density_pct = val;
        else if (!strcmp(key, "ai_vehicle_type"))          g_ecfg.ai_vehicle_type = val;
        else if (!strcmp(key, "range_ring_player_center")) g_ecfg.range_ring_player_center = val;
        else if (!strcmp(key, "gpu_proxy_dist_m"))         g_ecfg.gpu_proxy_dist_m = val;
        else if (!strcmp(key, "bike_cull_dist_m"))         g_ecfg.bike_cull_dist_m = val;
        else if (!strcmp(key, "no_ai_bikes"))              g_ecfg.ai_vehicle_type = (val != 0) ? 1 : 0;
    }
    fclose(f);
    ecfg_sanitize(g_ecfg);
    pthread_mutex_unlock(&g_cfg_mu);
}

static void ecfg_save() {
    pthread_mutex_lock(&g_cfg_mu);
    FILE* f = fopen(g_ecfg_path, "w");
    if (!f) {
        CFG_LOGW("Failed to save engine config to %s", g_ecfg_path);
        pthread_mutex_unlock(&g_cfg_mu);
        return;
    }
    const EngineConfig& e = g_ecfg;
    fprintf(f, "max_vis_cars=%d\n", e.max_vis_cars);
    fprintf(f, "adaptive_vis_enabled=%d\n", e.adaptive_vis_enabled);
    fprintf(f, "min_vis_cars=%d\n", e.min_vis_cars);
    fprintf(f, "far_horizon_m=%d\n", e.far_horizon_m);
    fprintf(f, "rail_min_vis_m=%d\n", e.rail_min_vis_m);
    fprintf(f, "rail_max_vis_m=%d\n", e.rail_max_vis_m);
    fprintf(f, "rail_ground_snap=%d\n", e.rail_ground_snap);
    fprintf(f, "detach_rail_bullet=%d\n", e.detach_rail_bullet);
    fprintf(f, "wave_release_ms=%d\n", e.wave_release_ms);
    fprintf(f, "hidden_rail_div=%d\n", e.hidden_rail_div);
    fprintf(f, "max_phys_cars=%d\n", e.max_phys_cars);
    fprintf(f, "launch_phys_cars=%d\n", e.launch_phys_cars);
    fprintf(f, "phys_wake_dist_m=%d\n", e.phys_wake_dist_m);
    fprintf(f, "phys_demote_dist_m=%d\n", e.phys_demote_dist_m);
    fprintf(f, "behind_demote_dist_m=%d\n", e.behind_demote_dist_m);
    fprintf(f, "phys_separation=%d\n", e.phys_separation);
    fprintf(f, "high_poly_ai_limit=%d\n", e.high_poly_ai_limit);
    fprintf(f, "lod1_max_cars=%d\n", e.lod1_max_cars);
    fprintf(f, "lod1_dist_m=%d\n", e.lod1_dist_m);
    fprintf(f, "lod2_max_cars=%d\n", e.lod2_max_cars);
    fprintf(f, "lod2_dist_m=%d\n", e.lod2_dist_m);
    fprintf(f, "wheel_anim_dist_m=%d\n", e.wheel_anim_dist_m);
    fprintf(f, "shadow_max_cars=%d\n", e.shadow_max_cars);
    fprintf(f, "refl_max_cars=%d\n", e.refl_max_cars);
    fprintf(f, "fx_max_cars=%d\n", e.fx_max_cars);
    fprintf(f, "lights_max_cars=%d\n", e.lights_max_cars);
    fprintf(f, "decal_ai_limit=%d\n", e.decal_ai_limit);
    fprintf(f, "sound_ai_limit=%d\n", e.sound_ai_limit);
    fprintf(f, "pass_road_refl=%d\n", e.pass_road_refl);
    fprintf(f, "pass_para_refract=%d\n", e.pass_para_refract);
    fprintf(f, "pass_shadow_map=%d\n", e.pass_shadow_map);
    fprintf(f, "ai_blink_max_ms=%d\n", e.ai_blink_max_ms);
    fprintf(f, "blink_fast_shimmer=%d\n", e.blink_fast_shimmer);
    fprintf(f, "max_hud_markers=%d\n", e.max_hud_markers);
    fprintf(f, "hud_marker_scale_pct=%d\n", e.hud_marker_scale_pct);
    fprintf(f, "leaderboard_limit=%d\n", e.leaderboard_limit);
    fprintf(f, "hud_next_delay_ms=%d\n", e.hud_next_delay_ms);
    fprintf(f, "traffic_max_vis=%d\n", e.traffic_max_vis);
    fprintf(f, "traffic_max_phys=%d\n", e.traffic_max_phys);
    fprintf(f, "traffic_wake_dist_m=%d\n", e.traffic_wake_dist_m);
    fprintf(f, "traffic_multilane=%d\n", e.traffic_multilane);
    fprintf(f, "large_race_threshold=%d\n", e.large_race_threshold);
    fprintf(f, "ai_interact_cap=%d\n", e.ai_interact_cap);
    fprintf(f, "sim_catchup_guard=%d\n", e.sim_catchup_guard);
    fprintf(f, "decal_max_inflight=%d\n", e.decal_max_inflight);
    fprintf(f, "diag_log_enabled=%d\n", e.diag_log_enabled);
    fprintf(f, "vis_rail_far_m=%d\n", e.vis_rail_far_m);
    fprintf(f, "vis_rail_div=%d\n", e.vis_rail_div);
    fprintf(f, "vis_rail_tween=%d\n", e.vis_rail_tween);
    fprintf(f, "exp_phys_hz=%d\n", e.exp_phys_hz);
    fprintf(f, "ai_equal_forks=%d\n", e.ai_equal_forks);
    fprintf(f, "rail_smooth_motion=%d\n", e.rail_smooth_motion);
    fprintf(f, "minimap_overview=%d\n", e.minimap_overview);
    fprintf(f, "minimap_dot_scale=%d\n", e.minimap_dot_scale);
    fprintf(f, "minimap_size_pct=%d\n", e.minimap_size_pct);
    fprintf(f, "minimap_max_dots=%d\n", e.minimap_max_dots);
    fprintf(f, "rail_fade_enabled=%d\n", e.rail_fade_enabled);
    fprintf(f, "rail_fade_dist_m=%d\n", e.rail_fade_dist_m);
    fprintf(f, "cheat_god_mode=%d\n", e.cheat_god_mode);
    fprintf(f, "cheat_inf_nitro=%d\n", e.cheat_inf_nitro);
    fprintf(f, "cheat_mass_pct=%d\n", e.cheat_mass_pct);
    fprintf(f, "cheat_instant_kd=%d\n", e.cheat_instant_kd);
    fprintf(f, "cheat_top_speed_pct=%d\n", e.cheat_top_speed_pct);
    fprintf(f, "cheat_accel_pct=%d\n", e.cheat_accel_pct);
    fprintf(f, "cheat_gravity_pct=%d\n", e.cheat_gravity_pct);
    fprintf(f, "cheat_ai_speed_pct=%d\n", e.cheat_ai_speed_pct);
    fprintf(f, "skip_prerace_cinematic=%d\n", e.skip_prerace_cinematic);
    fprintf(f, "skip_countdown=%d\n", e.skip_countdown);
    fprintf(f, "floating_overlay_enabled=%d\n", e.floating_overlay_enabled);
    fprintf(f, "autopilot_enabled=%d\n", e.autopilot_enabled);
    fprintf(f, "hide_game_hud=%d\n", e.hide_game_hud);
    fprintf(f, "cinema_mode=%d\n", e.cinema_mode);
    fprintf(f, "freecam_clean_filters=%d\n", e.freecam_clean_filters);
    fprintf(f, "mt_worker_enabled=%d\n", e.mt_worker_enabled);
    fprintf(f, "gpu_instancing=%d\n", e.gpu_instancing);
    fprintf(f, "gpu_inst_game_cam=%d\n", e.gpu_inst_game_cam);
    fprintf(f, "gpu_inst_min_dist_m=%d\n", e.gpu_inst_min_dist_m);
    fprintf(f, "traffic_density_pct=%d\n", e.traffic_density_pct);
    fprintf(f, "ai_vehicle_type=%d\n", e.ai_vehicle_type);
    fprintf(f, "range_ring_player_center=%d\n", e.range_ring_player_center);
    fprintf(f, "gpu_proxy_dist_m=%d\n", e.gpu_proxy_dist_m);
    fprintf(f, "bike_cull_dist_m=%d\n", e.bike_cull_dist_m);
    fclose(f);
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

static const int32_t PRESET_RACERS[]    = { 0, 1, 2, 4, 8, 12, 16, 24, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 10000, 16384 };
static const int32_t PRESET_LAPS[]      = { 0, 1, 2, 3, 5, 10, 20, 50, 99 };
// Elimination interval presets in milliseconds (0=Default, 0.1s, 0.333s, 0.5s, 1s, 5s, 10s, 15s, 20s, 30s, 45s, 60s, 120s)
static const int32_t PRESET_ELIM_MS[]   = { 0, 100, 333, 500, 1000, 5000, 10000, 15000, 20000, 30000, 45000, 60000, 120000 };
static const int32_t PRESET_KNOCKDOWN[] = { 0, 5, 10, 15, 30, 50, 100, 500, 1000 };
static const int32_t PRESET_TRAFFIC[]   = { 0, 2, 4, 8, 12, 16, 24, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192 };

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
