#pragma once
// A8++ (arm64-v8a) Flying HUD Extension for Unlimited Racers (Ranks 1..999999+):
//  1. Removes the rank > 32 skip at 0x00A63A88 (only skips invalid rank <= 0)
//  2. Clamps Movie_Arrow index to [1..32] at 0x00A63F68 (so ranks > 32 show crisp arrows)
//  3. Clamps Movie_Helmet index to [0..31] at 0x00A643C4
//  4. Dynamically constructs multi-digit golden rank movies inside SpriteBase for ranks > 32
//     in BOTH GameModeRendererBase::GetHudPositionSprite (0x00A69CAC) AND
//     GameModeRendererInfected::GetHudPositionSprite (0x00A818B8)
//  5. Closest-24 Flying HUD visibility & raycast throttle at 0x00A68BDC (eliminates 1024-raycast stall!)

#include <android/log.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "arm64_hook.h"
#include "a8pp_config.h"
#define HUD_DIAG(...) a8diag::log("A8PP_HUD", __VA_ARGS__)

#define HUD_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_HUD", __VA_ARGS__)
#define HUD_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_HUD", __VA_ARGS__)
#define HUD_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "A8PP_HUD", __VA_ARGS__)

namespace a8hud {

// Verified libmyAndroid.so (A8++ arm64-v8a) offsets
static constexpr uint64_t OFF_OP_NEW                  = 0x0036a850;
static constexpr uint64_t OFF_JET_STRING_CTOR         = 0x01ba97c4;
static constexpr uint64_t OFF_JET_STRING_ASSIGN       = 0x004596f0;

static constexpr uint64_t OFF_HUD_RANK_CHECK          = 0x00a63a88; // tbnz w10, #31, 0xA64454
static constexpr uint64_t OFF_HUD_RANK_RESUME         = 0x00a63a8c;
static constexpr uint64_t OFF_HUD_RANK_SKIP           = 0x00a64454;
static constexpr uint64_t OFF_HUD_ARROW_LOAD          = 0x00a63f68; // ldrsw x8, [x25, #0x24]
static constexpr uint64_t OFF_HUD_ARROW_RESUME        = 0x00a63f6c;
static constexpr uint64_t OFF_HUD_HELMET_CLAMP        = 0x00a643c4; // [x19 + 0x6ea0] (32 entries, stride 0x198)
static constexpr uint64_t OFF_HUD_UPDATE_VIS          = 0x00a68bdc; // GameModeRendererBase::UpdateFlyingHUDVisibility
static constexpr uint64_t OFF_GMR_GET_POS_SPRITE      = 0x00a69cac; // GameModeRendererBase::GetHudPositionSprite (X8 ret!)
static constexpr uint64_t OFF_GMR_INF_GET_POS_SPRITE  = 0x00a818b8; // GameModeRendererInfected::GetHudPositionSprite (X8 ret!)

static constexpr uint64_t OFF_SPRITEBASE_ADD_MOVIE    = 0x01a2e3e8;
static constexpr uint64_t OFF_SPRITEBASE_GET_MOVIE    = 0x01a2e830;
static constexpr uint64_t OFF_SPRITEBASE_GET_TRK_CNT  = 0x01a2e8b0;
static constexpr uint64_t OFF_SPRITEBASE_ADD_TRACK    = 0x01a2e8d8;
static constexpr uint64_t OFF_SPRITEBASE_SET_TRK_MOD  = 0x01a2ebc4;
static constexpr uint64_t OFF_SPRITEBASE_GET_TRK_MOD  = 0x01a2ebe4;
static constexpr uint64_t OFF_SPRITEBASE_SET_TRK_PIV  = 0x01a2ec04;
static constexpr uint64_t OFF_SPRITEBASE_GET_TRK_PIV  = 0x01a2ec3c;
static constexpr uint64_t OFF_SPRITEBASE_SET_AABB     = 0x01a2ec70;
static constexpr uint64_t OFF_SPRITEBASE_ENABLE_AABB  = 0x01a2ecb4;
static constexpr uint64_t OFF_SPRITEBASE_SET_POS_KF   = 0x01a2eccc;
static constexpr uint64_t OFF_SPRITEBASE_SET_SCL_KF   = 0x01a2ee6c;
static constexpr uint64_t OFF_SPRITEBASE_COMP_TRK_AABB= 0x01a2fb84; // X8 returns AABB4
static constexpr uint64_t OFF_SPRITEBASE_COMP_AABB    = 0x01a2fccc; // X8 returns AABB4
static constexpr uint64_t OFF_SPRITE_CTOR_BASE_MOVIE  = 0x01a30014; // Sprite(SpriteBase&, uint32_t movieIdx)

static constexpr uint64_t OFF_GAMELEVEL_PTR           = 0x028e32a8;
static constexpr uint64_t OFF_GAMELEVEL_GET_FOCUSED   = 0x009eae8c;
static constexpr uint64_t OFF_CAMERA_MGR_PTR          = 0x028e5170;

static constexpr uint64_t OFF_GMR_ELIM_VTABLE         = 0x027d3ed0; // GameModeRendererElimination primary vtable (+0x20 = Update 0x00A7E6FC)
static constexpr uint64_t OFF_ELIM_BANNER_WIN_CALL    = 0x00a7eb0c; // bl 0x00a69008 (STR_INGAME_YOU_WIN)
static constexpr uint64_t OFF_ELIM_BANNER_SELF_CALL   = 0x00a7eb84; // bl 0x00a69008 (STR_DISQUALIFIED / STR_INGAME_ELIMINATED)
static constexpr uint64_t OFF_ELIM_BANNER_OTHER_CALL  = 0x00a7edcc; // bl 0x00a69008 (STR_INGAME_ELIMINATED_OTHER_PLAYER)
static constexpr uint64_t OFF_HUD_STUNT_BANNER_SKIP   = 0x00a62bdc; // cbnz w8, 0xa62b28 (hides right-side stunt bar while any banner is active)

struct SharedPtr { void* px; void* pn; };
struct JetString { void* data; };
struct PivotData { uint32_t w0, w1, w2; };
struct AABB4     { float minX, minY, maxX, maxY; };

struct PositionKeyFrame {
    uint16_t time;
    uint8_t  interp;
    uint8_t  pad;
    float    x;
    float    y;
};
static_assert(sizeof(PositionKeyFrame) == 12, "PositionKeyFrame must be 12 bytes");

struct PosKFVector {
    PositionKeyFrame* begin;
    PositionKeyFrame* end;
    PositionKeyFrame* cap;
};

static uintptr_t g_base = 0;

static inline void jstr_init(JetString& s, const char* txt) {
    s.data = nullptr;
    ((void(*)(JetString*, const char*))(g_base + OFF_JET_STRING_CTOR))(&s, txt ? txt : "");
}

static inline void jstr_free(JetString& s) {
    if (s.data) {
        JetString empty{nullptr};
        ((void(*)(JetString*, const JetString*))(g_base + OFF_JET_STRING_ASSIGN))(&s, &empty);
    }
}

static inline void* game_op_new(size_t sz) {
    return ((void*(*)(size_t))(g_base + OFF_OP_NEW))(sz);
}

// ============================================================================
// Dynamic Multi-Digit Golden Rank Sprite Cache (per active SpriteBase*)
// ============================================================================
static constexpr int MAX_HUD_RACERS = 16384 + 64;
static constexpr int RANK_CACHE_CAP = 32768; // power of 2
struct RankCacheEntry {
    int32_t  rank;
    uint32_t movieIdx;
};

static void*          g_cached_sb = nullptr;
static bool           g_digits_ready = false;
static uint32_t       g_digit_mod[10] = {};
static float          g_digit_w[10] = {};
static float          g_digit_h = 44.0f;
static PivotData      g_digit_pivot = {};
static RankCacheEntry g_rank_cache[RANK_CACHE_CAP];

static void reset_rank_cache(void* new_sb) {
    g_cached_sb = new_sb;
    g_digits_ready = false;
    memset(g_rank_cache, 0, sizeof(g_rank_cache));
}

static unsigned movie_logs;
static bool atlas_error;
static bool missing_digit(int d) {
    if (!atlas_error) HUD_DIAG("init_digit_atlas missing digit=%d", d);
    atlas_error = true;
    return false;
}
static bool init_digit_atlas(void* gmr) {
    // m_posSprites[0..9] live at gmr + 0x8A0, stride 0x198.
    // Sprite+0x150 = SharedPtr<SpriteBase>, Sprite+0x160 = uint32_t movieIdx.
    char* spr0 = (char*)gmr + 0x8a0;
    auto* sb_sp = (SharedPtr*)(spr0 + 0x150);
    if (!sb_sp->px) return missing_digit(-1);

    void* sb = sb_sp->px;
    if (sb == g_cached_sb && g_digits_ready) return true;
    reset_rank_cache(sb);

    auto fn_trk_cnt = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_CNT);
    auto fn_get_mod = (uint32_t(*)(void*, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_MOD);
    auto fn_get_piv = (const PivotData*(*)(void*, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_PIV);

    // Extract digits '1'..'9' from m_posSprites[0..8] (ranks 1..9)
    for (int d = 1; d <= 9; ++d) {
        char* sp = (char*)gmr + 0x8a0 + (size_t)(d - 1) * 0x198;
        void* sp_sb = *(void**)(sp + 0x150);
        uint32_t m_idx = *(uint32_t*)(sp + 0x160);
        if (sp_sb != sb || fn_trk_cnt(sb, m_idx) < 1) {
            return missing_digit(d);
        }
        g_digit_mod[d] = fn_get_mod(sb, m_idx, 0);

        AABB4 box{};
        // ComputeMovieAABB(sb, movieIdx, frameIdx=0, mat=nullptr) -> X8 returns AABB4
        static const float kIdMat3[9] = {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f};
        a8pp_call_x8_4(g_base + OFF_SPRITEBASE_COMP_AABB, &box, sb, (void*)(uintptr_t)m_idx, nullptr, (void*)kIdMat3);
        float w = box.maxX - box.minX;
        float h = box.maxY - box.minY;
        g_digit_w[d] = (isfinite(w) && w >= 6.0f && w <= 200.0f) ? w : 36.0f;
        if (d == 1) {
            const PivotData* p = fn_get_piv(sb, m_idx, 0);
            if (p) g_digit_pivot = *p;
            if (isfinite(h) && h >= 10.0f && h <= 200.0f) g_digit_h = h;
        }
    }

    // Extract digit '0' from m_posSprites[9] (rank 10 -> track 1 is '0', or track 0 if reversed!)
    char* sp10 = (char*)gmr + 0x8a0 + 9u * 0x198;
    void* sp10_sb = *(void**)(sp10 + 0x150);
    uint32_t m10 = *(uint32_t*)(sp10 + 0x160);
    uint32_t tcnt10 = (sp10_sb == sb) ? fn_trk_cnt(sb, m10) : 0;
    if (tcnt10 >= 2) {
        uint32_t modA = fn_get_mod(sb, m10, 0);
        uint32_t modB = fn_get_mod(sb, m10, 1);
        g_digit_mod[0] = (modA == g_digit_mod[1]) ? modB : modA;
    } else if (tcnt10 == 1) {
        g_digit_mod[0] = fn_get_mod(sb, m10, 0);
    } else {
        return missing_digit(0);
    }
    g_digit_w[0] = g_digit_w[8]; // '0' width matches '8' closely

    g_digits_ready = true;
    HUD_DIAG("init_digit_atlas ready sb=%p h=%.1f mods=[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u] w0=%.1f w1=%.1f w8=%.1f",
             sb, g_digit_h,
             g_digit_mod[0], g_digit_mod[1], g_digit_mod[2], g_digit_mod[3], g_digit_mod[4],
             g_digit_mod[5], g_digit_mod[6], g_digit_mod[7], g_digit_mod[8], g_digit_mod[9],
             g_digit_w[0], g_digit_w[1], g_digit_w[8]);
    return true;
}

static uint32_t get_or_build_rank_movie(void* sb, int32_t rank) {
    uint32_t h = ((uint32_t)rank * 2654435761u) & (RANK_CACHE_CAP - 1);
    for (uint32_t step = 0; step < 32; ++step) {
        uint32_t slot = (h + step) & (RANK_CACHE_CAP - 1);
        if (g_rank_cache[slot].rank == rank) {
            return g_rank_cache[slot].movieIdx;
        }
        if (g_rank_cache[slot].rank == 0) break;
    }

    char name[40];
    snprintf(name, sizeof(name), "a8pp_dyn_pos_%d", rank);
    JetString jname;
    jstr_init(jname, name);

    auto fn_get_movie = (int32_t(*)(void*, const JetString*))(g_base + OFF_SPRITEBASE_GET_MOVIE);
    int32_t existing = fn_get_movie(sb, &jname);
    if (existing >= 0) {
        auto count = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_CNT);
        auto enabled = (bool(*)(void*, uint32_t))(g_base + 0x1a2eca0);
        if (!count(sb, existing) || !enabled(sb, existing)) {
            jstr_free(jname);
            return UINT32_MAX;
        }
        jstr_free(jname);
        uint32_t m = (uint32_t)existing;
        for (uint32_t step = 0; step < 32; ++step) {
            uint32_t slot = (h + step) & (RANK_CACHE_CAP - 1);
            if (g_rank_cache[slot].rank == 0 || g_rank_cache[slot].rank == rank) {
                g_rank_cache[slot].rank = rank;
                g_rank_cache[slot].movieIdx = m;
                break;
            }
        }
        return m;
    }

    auto fn_add_movie = (uint32_t(*)(void*, const JetString*))(g_base + OFF_SPRITEBASE_ADD_MOVIE);
    auto fn_add_track = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_ADD_TRACK);
    auto fn_set_mod   = (void(*)(void*, uint32_t, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_SET_TRK_MOD);
    auto fn_set_piv   = (void(*)(void*, uint32_t, uint32_t, const PivotData*))(g_base + OFF_SPRITEBASE_SET_TRK_PIV);
    auto fn_set_poskf = (void(*)(void*, uint32_t, uint32_t, PosKFVector*))(g_base + OFF_SPRITEBASE_SET_POS_KF);
    auto fn_set_aabb  = (void(*)(void*, uint32_t, const AABB4*))(g_base + OFF_SPRITEBASE_SET_AABB);
    auto fn_en_aabb   = (void(*)(void*, uint32_t, bool))(g_base + OFF_SPRITEBASE_ENABLE_AABB);

    uint32_t movieIdx = fn_add_movie(sb, &jname);
    jstr_free(jname);
    if (movieIdx == UINT32_MAX) return UINT32_MAX;
    char digits[16];
    int n = snprintf(digits, sizeof(digits), "%d", rank);
    if (n < 1) n = 1;
    if (n > 10) n = 10;

    // Compact proportional advance (tighter for 3-4 digit ranks so wide numbers don't block view)
    const float kerning = (n >= 4) ? 0.72f : (n == 3 ? 0.77f : 0.84f);
    float totalW = 0.0f;
    float adv[16];
    for (int i = 0; i < n; ++i) {
        int d = digits[i] - '0';
        if (d < 0 || d > 9) d = 0;
        adv[i] = g_digit_w[d] * kerning;
        totalW += adv[i];
    }

    float curX = -totalW * 0.5f;
    for (int i = 0; i < n; ++i) {
        int d = digits[i] - '0';
        if (d < 0 || d > 9) d = 0;
        uint32_t trk = fn_add_track(sb, movieIdx);
        if (trk == UINT32_MAX) return UINT32_MAX;
        fn_set_mod(sb, movieIdx, trk, g_digit_mod[d]);
        fn_set_piv(sb, movieIdx, trk, &g_digit_pivot);

        float cx = curX + adv[i] * 0.5f;
        curX += adv[i];

        // Allocate 1 PositionKeyFrame using the game's operator new so ~SpriteBase frees it cleanly!
        auto* kf = (PositionKeyFrame*)game_op_new(sizeof(PositionKeyFrame));
        if (!kf) return UINT32_MAX;
        {
            kf->time   = 0;
            kf->interp = 1;
            kf->pad    = 0;
            kf->x      = cx;
            kf->y      = 0.0f;
            PosKFVector vec{ kf, kf + 1, kf + 1 };
            fn_set_poskf(sb, movieIdx, trk, &vec);
        }
    }

    static const float identity[9] = {1,0,0, 0,1,0, 0,0,1};
    AABB4 aabb{};
    a8pp_call_x8_4(g_base + OFF_SPRITEBASE_COMP_AABB, &aabb, sb,
                   (void*)(uintptr_t)movieIdx, nullptr, (void*)identity);
    if (!isfinite(aabb.maxX - aabb.minX) || !isfinite(aabb.maxY - aabb.minY) ||
        aabb.maxX <= aabb.minX || aabb.maxY <= aabb.minY) return UINT32_MAX;
    fn_set_aabb(sb, movieIdx, &aabb);
    fn_en_aabb(sb, movieIdx, true);

    for (uint32_t step = 0; step < 32; ++step) {
        uint32_t slot = (h + step) & (RANK_CACHE_CAP - 1);
        if (g_rank_cache[slot].rank == 0 || g_rank_cache[slot].rank == rank) {
            g_rank_cache[slot].rank = rank;
            g_rank_cache[slot].movieIdx = movieIdx;
            break;
        }
    }
    return movieIdx;
}

static void* orig_GetPosSprite    = nullptr;
static void* orig_InfGetPosSprite = nullptr;

static unsigned g_dynamic, g_failed;
static bool try_build_dynamic_pos_sprite(void* gmr, void* item, void* out_sprite) {
    if (!gmr || !item || !out_sprite) return false;
    int32_t rank = *(int32_t*)((char*)item + 0x24);
    if (rank <= 32) return false;

    ++g_failed;
    if (!init_digit_atlas(gmr)) return false;

    char* spr0 = (char*)gmr + 0x8a0;
    auto* sb_sp = (SharedPtr*)(spr0 + 0x150);
    if (!sb_sp->px) return false;

    uint32_t movieIdx = get_or_build_rank_movie(sb_sp->px, rank);
    if (movieIdx == UINT32_MAX) return false;
    auto fn_ctor = (void(*)(void*, const SharedPtr*, uint32_t))(g_base + OFF_SPRITE_CTOR_BASE_MOVIE);
    fn_ctor(out_sprite, sb_sp, movieIdx);
    // 1a30014 initializes an empty material. Match a69d38 and the UI loader
    // at 1a06594. Native assignment owns the texture handles and slot array.
    ((void(*)(void*, const void*))(g_base + 0x1a2b27c))(out_sprite, spr0);
    if (movie_logs < 3) {
        ++movie_logs;
        char* movies = *(char**)((char*)sb_sp->px + 0x50);
        char* movie = movies + size_t(movieIdx)*0x38;
        AABB4 box;
        memcpy(&box, movie+0x28, sizeof(box));
        unsigned tracks = ((unsigned(*)(void*, unsigned))(g_base + OFF_SPRITEBASE_GET_TRK_CNT))(sb_sp->px, movieIdx);
        HUD_DIAG("get_or_build_rank_movie rank=%d movieIdx=%u aabb=[%.2f %.2f %.2f %.2f] trkCnt=%u "
                 "movieFlags=%u frameCnt=%u pivot=%u/%u/%u material(template/copy)=%d/%d",
                 rank, movieIdx, box.minX, box.minY, box.maxX, box.maxY, tracks,
                 (unsigned)(uint8_t)movie[0x24], *(unsigned*)(movie+0x20),
                 g_digit_pivot.w0, g_digit_pivot.w1, g_digit_pivot.w2, *(int*)spr0, *(int*)out_sprite);
    }
    --g_failed;
    ++g_dynamic;
    return true;
}

static void safe_pos_sprite(void* original, void* gmr, void* item, void* out) {
    if (!item) {
        ((void(*)(void*))(g_base + 0x1a2ffd8))(out);
        return;
    }
    int32_t& rank = *(int32_t*)((char*)item + 0x24);
    int32_t saved = rank;
    if (rank > 32) {
        // Missing atlas entries are possible on small-roster screens.
        rank = gmr && *(void**)((char*)gmr + 0x8a0 + 31*0x198 + 0x150) ? 32 : 1;
    } else if (rank < 1) rank = 1;
    a8pp_call_x8_2((uintptr_t)original, out, gmr, item);
    if (saved > 32 || saved < 1) rank = saved;
}

extern "C" __attribute__((visibility("hidden"), used)) void a8hud_get_pos_sprite_base(void* gmr, void* item, void* out_sprite) {
    // Check wrecked flag (+0x2a) or rank <= 32 -> vanilla path
    if (item && (*(uint8_t*)((char*)item + 0x2a) == 0)) {
        int32_t rank = *(int32_t*)((char*)item + 0x24);
        if (rank > 32 && try_build_dynamic_pos_sprite(gmr, item, out_sprite)) {
            return;
        }
    }
    safe_pos_sprite(orig_GetPosSprite, gmr, item, out_sprite);
}

extern "C" __attribute__((visibility("hidden"), used)) void a8hud_get_pos_sprite_inf(void* gmr, void* item, void* out_sprite) {
    if (gmr && item) {
        int32_t rank = *(int32_t*)((char*)item + 0x24);
        if (rank > 32) {
            bool is_inf = false;
            uintptr_t beg = *(uintptr_t*)((char*)gmr + 0xa4d8);
            uintptr_t end = *(uintptr_t*)((char*)gmr + 0xa4e0);
            if (beg && end > beg) {
                size_t cnt = (end - beg) / 0x38;
                for (size_t i = 0; i < cnt; ++i) {
                    char* rec = (char*)(beg + i * 0x38);
                    if (*(void**)(rec + 0x08) == item) {
                        void* racer = *(void**)(rec + 0x00);
                        if (racer) {
                            void** vt = *(void***)racer;
                            if (vt) is_inf = ((bool(*)(void*))vt[0x3c0 / 8])(racer);
                        }
                        break;
                    }
                }
            }
            if (try_build_dynamic_pos_sprite(gmr, item, out_sprite)) {
                if (is_inf) ((void(*)(void*, uint32_t))(g_base + 0x1a28ba8))(out_sprite, 0xff44ff44u);
                return;
            }
        }
    }
    safe_pos_sprite(orig_InfGetPosSprite, gmr, item, out_sprite);
}

// Naked ARM64 shims capturing X8 (indirect return buffer pointer) -> X2!
extern "C" __attribute__((naked)) void a8hud_shim_get_pos_base() {
    asm volatile(
        "mov x2, x8\n"
        "b   a8hud_get_pos_sprite_base\n"
    );
}

extern "C" __attribute__((naked)) void a8hud_shim_get_pos_inf() {
    asm volatile(
        "mov x2, x8\n"
        "b   a8hud_get_pos_sprite_inf\n"
    );
}

// ============================================================================
// Closest-24 Flying HUD Visibility & Raycast Throttle (0x00A68BDC)
// Prevents 1,024 per-frame physics raycasts & overlapping marker soup!
// ============================================================================
using FnUpdateHudVis = void(*)(void* gmr, uint32_t dt);
static FnUpdateHudVis orig_UpdateHudVis = nullptr;

static constexpr int MAX_HUD_VISIBLE_CAP = 64;
static bool (*g_hud_car_visible)(void*);
static void (*g_hud_sync_pose)(void*, char*);
static bool (*g_large_race)();
static void (*orig_DrawFlying)(void*);
static void (*orig_DrawTransform)(void*, const void*);
struct Marker {
    unsigned index;
    char* item;
    void* racer;
    float score;
};
struct MarkerFrame {
    void* gmr;
    Marker best[MAX_HUD_VISIBLE_CAP];
    int n;
    unsigned elapsed, draws, passes, bypass;
};
static MarkerFrame markers;
// Only the GT touches the HUD list. Never retain a borrowed item or ray
// pointer across ticks. The native shared_ptr reset at 433f2c clears BOTH
// words and releases ownership, exactly as a68d10..a68d34 does.
static bool (*pause_flying)();
static bool suspended;
static unsigned pending_rays;
// Only opaque identities. We always re-resolve the slot on the current
// list and compare the handle before accessing a completed result.
struct PendingHudRay { unsigned index; uintptr_t identity; };
static PendingHudRay old_rays[MAX_HUD_RACERS];
static void reset_markers() {
    markers = {};
    suspended = false;
    pending_rays = 0;
    g_dynamic = g_failed = 0;
}

static void hook_DrawTransform(void* context, const void* matrix) {
    // a641bc sets the final 4x4 billboard transform immediately before widget->Draw.
    // Vanilla ComputeFlyingHUDMatrix (0xA69AE4) clamps projected marker height to [50, 180] px,
    // which makes nearby rank numbers huge and obstructive in dense packs.
    // Shrink markers (~0.58x) and enforce a tight maximum screen-height cap (~6.8% of screen_h).
    ++markers.draws;
    if (!matrix || !g_base) {
        orig_DrawTransform(context, matrix);
        return;
    }
    float m[16];
    memcpy(m, matrix, sizeof(m));
    float cfg_scale = (float)ecfg_snapshot().hud_marker_scale_pct * 0.01f;
    if (!isfinite(cfg_scale) || cfg_scale < 0.20f) cfg_scale = 0.20f;
    if (cfg_scale > 1.20f) cfg_scale = 1.20f;
    float rel = cfg_scale / 0.58f;
    float ratio = cfg_scale;
    char** rend_pp = *(char***)(g_base + 0x028c1cd0);
    char*  rend    = rend_pp ? *rend_pp : nullptr;
    char*  cam     = rend ? *(char**)(rend + 0x328) : nullptr;
    char*  gfx     = *(char**)(g_base + 0x028e32c0);
    if (cam && gfx) {
        float cx = *(const float*)(cam + 0x20);
        float cy = *(const float*)(cam + 0x24);
        float cz = *(const float*)(cam + 0x28);
        float fov = *(const float*)(cam + 0x188);
        float screen_h = *(const float*)(gfx + 0x3bc);
        float dx = m[12] - cx, dy = m[13] - cy, dz = m[14] - cz;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        float denom = dist * tanf(fov * 0.5f);
        if (isfinite(denom) && denom > 1e-4f && isfinite(screen_h) && screen_h > 100.0f) {
            float proj_px    = screen_h * (2.5f / denom);
            float vanilla_px = fmaxf(50.0f, fminf(180.0f, proj_px));
            float max_px     = fmaxf(52.0f, fminf(80.0f, screen_h * 0.068f)) * rel;
            float min_px     = fmaxf(24.0f, fminf(36.0f, screen_h * 0.030f)) * rel;
            float target_px  = fmaxf(min_px, fminf(max_px, proj_px * cfg_scale));
            float r = target_px / vanilla_px;
            if (isfinite(r) && r > 0.10f && r < 1.50f) ratio = r;
        }
    }
    for (int row = 0; row < 3; ++row) {
        m[row * 4 + 0] *= ratio;
        m[row * 4 + 1] *= ratio;
        m[row * 4 + 2] *= ratio;
    }
    orig_DrawTransform(context, m);
}

struct HudList {
    char** items;
    uintptr_t records;
    unsigned size;
    char* record(unsigned i) const { return (char*)(records + i * 0x38u); }
};
static HudList hud_list(void* gmr) {
    auto* p = (char*)gmr;
    auto b = *(uintptr_t*)(p + 0x6e8), e = *(uintptr_t*)(p + 0x6f0);
    auto r = *(uintptr_t*)(p + 0xa4d8), end = *(uintptr_t*)(p + 0xa4e0);
    if (!b || !r || e <= b || (e-b)%8 || (e-b)/8 > MAX_HUD_RACERS || end < r ||
        end-r != (e-b)/8 * 0x38) return {};
    return {(char**)b, r, (unsigned)((e-b)/8)};
}

// Walk once on entry. Retry only while an old query is still in flight.
// On resume, expire the timers once and invalidate pre-FreeCam visibility.
static void drain_flying(void* gmr, bool refresh, bool retry = false) {
    auto list = hud_list(gmr);
    if (!list.size) return;
    const unsigned limit = retry ? pending_rays : list.size;
    pending_rays = 0;
    const uint32_t interval = *(uint32_t*)((char*)gmr + 0x6d8);
    for (unsigned k = 0; k < limit; ++k) {
        unsigned i = retry ? old_rays[k].index : k;
        if (i >= list.size) continue;
        char* it = list.items[i];
        if (!it || *(char**)(list.record(i)+8) != it) continue;
        if (refresh) {
            it[0x20] = it[0x2c] = 0;
            *(uint32_t*)(it+0x1c) = interval;
        }
        auto* ray = *(char**)(it+0x38);
        if (!ray || (retry && (uintptr_t)ray != old_rays[k].identity)) continue;
        if (__atomic_load_n((int32_t*)(ray+0x28), __ATOMIC_ACQUIRE) >= 1) {
            ((void(*)(void*))(g_base+0x433f2c))(it+0x38);
            it[0x20] = 0;
        } else old_rays[pending_rays++] = {i, (uintptr_t)ray};
    }
}

static bool skip_flying(void* gmr) {
    if (!gmr || !pause_flying) return false;
    if (markers.gmr != gmr) {
        reset_markers();
        markers.gmr = gmr;
    }
    if (!pause_flying()) {
        if (suspended) {
            suspended = false;
            drain_flying(gmr, true);
        }
        return false;
    }
    markers.n = 0;
    if (!suspended) drain_flying(gmr, false);
    suspended = true;
    return true;
}

// Records move when the vector grows. Keep only stable identities and the
// value copied from the caller's stack at a6c224, never a borrowed record.
using BuildWidget = void(*)(void*, uint32_t, uint32_t, void*);
static BuildWidget build_widget;
struct PendingWidget {
    void* item;
    void* racer;
    uint32_t mode, special, info;
};
static PendingWidget pending[32768];
static unsigned deferred, materialized;
static bool can_defer;
static PendingWidget* widget_entry(void* item, bool insert) {
    unsigned h = unsigned((uintptr_t)item >> 4) * 2654435761u;
    for (unsigned i = 0; i < 32; ++i) {
        auto& p = pending[(h+i)&32767];
        if (p.item == item) return &p;
        if (!p.item) return insert ? &p : nullptr;
    }
    return nullptr;
}
static void reset_widgets() {
    memset(pending, 0, sizeof(pending));
    deferred = materialized = movie_logs = 0;
    atlas_error = false;
}
static bool defer_widget(char* rec, unsigned mode, unsigned special, const void* info) {
    if (!can_defer || !build_widget || !info || !rec || !*(void**)rec || !*(void**)(rec+8) ||
        *(void**)(rec+0x18) || *(void**)(rec+0x28)) return false;
    auto* p = widget_entry(*(void**)(rec+8), true);
    if (!p) return false;
    *p = {*(void**)(rec+8), *(void**)rec, mode, special, *(const unsigned*)info};
    ++deferred;
    return true;
}
static PendingWidget* widget_for(char* rec, void* it) {
    auto* p = widget_entry(it, false);
    return p && p->racer == *(void**)rec ? p : nullptr;
}
static bool ensure_widget(char* rec, void* it) {
    if (*(void**)(rec+0x18)) return true;
    auto* p = widget_for(rec, it);
    if (!p || !build_widget || !rec[0x10]) return false;
    unsigned info = p->info;
    build_widget(rec, p->mode, p->special, &info);
    if (!*(void**)(rec+0x18)) return false;
    ++materialized;
    return true;
}
// Last check before a63aa8 fetches the tree, including draw without a
// prior visibility update. The native cbz at a63a90 still owns the skip.
static unsigned draw_ready(void* gmr, size_t index, char* it) {
    unsigned flag = (uint8_t)it[0x21];
    if (!flag || !can_defer || !deferred) return flag;
    auto* p = (char*)gmr;
    uintptr_t b = *(uintptr_t*)(p+0xa4d8), e = *(uintptr_t*)(p+0xa4e0);
    if (!b || e < b || index >= (e-b)/0x38) return 0;
    auto* rec = (char*)(b + index*0x38);
    if (*(void**)(rec+8) != it || !ensure_widget(rec, it)) return 0;
    return flag;
}

// a68b88 copies the native four-car visual budget into +2c. Substitute
// only during DrawFlyingHUD. Keep the native async ray and timer intact.
static void hook_DrawFlying(void* gmr) {
    if (a8fc::is_freecam_enabled() || (gmr == markers.gmr && suspended)) return;
    if (!gmr || gmr != markers.gmr || !markers.n) return orig_DrawFlying(gmr);
    ++markers.passes;
    auto list = hud_list(gmr);
    struct Saved { char* it; char f20, f2c; } saved[MAX_HUD_VISIBLE_CAP];
    int n = 0;
    for (int k = 0; k < markers.n; ++k) {
        const auto& m = markers.best[k];
        if (m.index >= list.size || list.items[m.index] != m.item) continue;
        char* rec = list.record(m.index);
        char* it = m.item;
        if (*(void**)rec != m.racer || *(void**)(rec+8) != it || !*(void**)(rec+0x18) ||
            !it[0x29] || !it[0x21] || it[0x28] || it[0x2b] || !g_hud_car_visible(m.racer)) continue;
        if (g_hud_sync_pose) g_hud_sync_pose(m.racer, it);
        saved[n++] = {it, it[0x20], it[0x2c]};
        it[0x2c] = 1;
        // a68c6c never issues a ray for these entities. Only the near,
        // actually rendered cohort may use this draw-local fallback.
        if (!(((uint8_t*)m.racer)[0x24] & 8) && !*(void**)(it+0x38) && m.score < 75.f*75.f*.75f) {
            it[0x20] = 1;
            ++markers.bypass;
        }
    }
    orig_DrawFlying(gmr);
    while (n) {
        auto& s = saved[--n];
        s.it[0x20] = s.f20;
        s.it[0x2c] = s.f2c;
    }
}

static void hook_UpdateHudVis(void* gmr, uint32_t dt) {
    if (markers.gmr != gmr) {
        reset_markers();
        markers.gmr = gmr;
    }
    markers.n = 0;
    bool skip = skip_flying(gmr);
    if (pending_rays) drain_flying(gmr, false, true);
    if (skip) return;
    int max_hud = ecfg_snapshot().max_hud_markers;
    if (max_hud < 0) max_hud = 0;
    if (max_hud > MAX_HUD_VISIBLE_CAP) max_hud = MAX_HUD_VISIBLE_CAP;
    if (!gmr || !g_large_race || !g_large_race() || !g_hud_car_visible)
        return orig_UpdateHudVis(gmr, dt);
    auto list = hud_list(gmr);
    static char flags[MAX_HUD_RACERS];
    static bool chosen[MAX_HUD_RACERS];
    if (max_hud == 0) {
        for (unsigned i = 0; i < list.size; ++i) {
            flags[i] = list.items[i] ? list.items[i][0x29] : 0;
            if (list.items[i]) list.items[i][0x29] = 0;
        }
        orig_UpdateHudVis(gmr, dt);
        for (unsigned i = 0; i < list.size; ++i) {
            if (list.items[i]) list.items[i][0x29] = flags[i];
        }
        return;
    }
    if ((int)list.size <= max_hud) return orig_UpdateHudVis(gmr, dt);
    void* gl = *(void**)(g_base + OFF_GAMELEVEL_PTR);
    void* focused = gl ? ((void*(*)(void*))(g_base + OFF_GAMELEVEL_GET_FOCUSED))(gl) : nullptr;
    if (!focused) return orig_UpdateHudVis(gmr, dt);
    auto vt = *(void***)focused;
    const float* ref = ((const float*(*)(void*))vt[0xa0/8])(focused);
    a8fc::Vec3 fc_ref_v{};
    if (a8fc::get_freecam_pos(&fc_ref_v)) ref = &fc_ref_v.x;
    if (!ref) return orig_UpdateHudVis(gmr, dt);

    unsigned f29=0, f2c=0, f21=0, f20=0, visible=0, widgets=0, bit3=0, rays=0;
    memset(chosen, 0, list.size * sizeof(bool));
    auto* best = markers.best;
    int& n = markers.n;
    for (unsigned i = 0; i < list.size; ++i) {
        char* it = list.items[i];
        char* rec = list.record(i);
        void* racer = *(void**)rec;
        if (!it || *(char**)(rec+8) != it) {
            n = 0;
            return orig_UpdateHudVis(gmr, dt);
        }
        flags[i] = it[0x29];
        f29 += !!flags[i];
        f2c += !!it[0x2c];
        f21 += !!it[0x21];
        widgets += !!*(void**)(rec+0x18);
        if (!racer || racer == focused || !g_hud_car_visible(racer)) continue;
        ++visible;
        bit3 += !!(((uint8_t*)racer)[0x24] & 8);
        if (!flags[i] || !it[0x21] || it[0x2b] || it[0x28] ||
            (!*(void**)(rec+0x18) && !widget_for(rec, it)) ||
            *(int32_t*)(it+0x24) <= 0 || it == *(char**)((char*)gmr+0x700)) continue;
        auto* p = (float*)it;
        float dx = p[0]-ref[0], dy = p[1]-ref[1], dz = p[2]-ref[2];
        float score = dx*dx + dy*dy + dz*dz;
        if (!isfinite(score)) continue;
        if (it[0x20] || *(void**)(it+0x38)) score *= .75f;
        if (n == max_hud && score >= best[n-1].score) continue;
        int k = n < max_hud ? n++ : n-1;
        while (k && best[k-1].score > score) {
            best[k] = best[k-1];
            --k;
        }
        best[k] = {i, it, racer, score};
    }
    int ready = 0;
    for (int k = 0; k < n; ++k) {
        auto& m = best[k];
        if (!ensure_widget(list.record(m.index), m.item)) continue;
        chosen[m.index] = true;
        best[ready++] = m;
    }
    n = ready;
    for (unsigned i = 0; i < list.size; ++i)
        if (!chosen[i]) list.items[i][0x29] = 0;
    orig_UpdateHudVis(gmr, dt);
    for (unsigned i = 0; i < list.size; ++i) {
        char* it = list.items[i];
        if (!chosen[i]) it[0x29] = flags[i];
        f20 += !!it[0x20];
        rays += !!*(void**)(it+0x38);
    }
    markers.elapsed += dt;
    if (markers.elapsed >= 3000) {
        auto* f = (uint8_t*)gmr + 0xa5a0;
        HUD_DIAG("Flying total=%u f29=%u f2c=%u f21=%u f20=%u visCbOk=%u bestN=%d drawCalls=%u "
                 "gmrFlags=%u%u%u%u%u widgets=%u bit3=%u rays=%u passes=%u fallback=%u dyn=%u failed=%u deferred=%u built=%u",
                 list.size, f29, f2c, f21, f20, visible, n, markers.draws,
                 f[0], f[1], f[2], f[3], f[4], widgets, bit3, rays, markers.passes,
                 markers.bypass, g_dynamic, g_failed, deferred, materialized);
        markers.elapsed = markers.draws = markers.passes = markers.bypass = g_dynamic = g_failed = 0;
    }
}

static void* orig_Position;
static void* orig_BannerSprite;
static bool banner_enabled;

static const char* jet_text(const JetString* s) {
    return s && s->data ? *(const char**)((char*)s->data + 0x10) : nullptr;
}

static void native_position(uint32_t index, JetString* out) {
    a8pp_call_x8_2((uintptr_t)orig_Position, out, (void*)(uintptr_t)index, nullptr);
}

// JetString -> shared string block -> UTF-8 pointer at +0x10 (a6aea4..ac).
// Simplified Chinese uses spelled-out numerals for all 32 stock positions.
static void format_rank_text(char (&buf)[128], unsigned rank) {
    static bool logged;
    int len = -1;
    constexpr unsigned samples[] = {24u, 3u};
    for (unsigned index : samples) {
        JetString sample{};
        native_position(index, &sample);
        const char* text = jet_text(&sample);
        if (!logged) HUD_DIAG("position[%u] = %s", index, text ? text : "(null)");
        if (text && *text && !strstr(text, "STR_INGAME_POSITION_") && !strstr(text, "???")) {
            const char* needle = index == 24 ? "25" : "4";
            const char* digit = strstr(text, needle);
            if (digit) {
                const char* suffix = digit + strlen(needle);
                if (!strcmp(suffix, "th") && (rank%100 < 11 || rank%100 > 13)) {
                    switch (rank%10) {
                        case 1: suffix = "st"; break;
                        case 2: suffix = "nd"; break;
                        case 3: suffix = "rd"; break;
                    }
                }
                len = snprintf(buf, sizeof(buf), "%.*s%u%s", (int)(digit-text), text, rank, suffix);
            } else if (strstr(text, u8"\u7b2c") && strstr(text, u8"\u540d")) {
                len = snprintf(buf, sizeof(buf), u8"\u7b2c%u\u540d", rank);
            }
        }
        jstr_free(sample);
        if (len >= 0 && (size_t)len < sizeof(buf)) break;
    }
    logged = true;
    if (len < 0 || (size_t)len >= sizeof(buf)) snprintf(buf, sizeof(buf), "%u", rank);
}

extern "C" __attribute__((visibility("hidden"), used)) void a8hud_format_position_str(uint32_t index, JetString* out) {
    if (index < 31 || (int32_t)index < 0) return native_position(index, out);
    if (index == 31) {
        native_position(index, out);
        const char* s = jet_text(out);
        if (s && *s && !strstr(s, "???") && !strstr(s, "STR_INGAME_POSITION_")) return;
        jstr_free(*out);
    }
    char buf[128];
    format_rank_text(buf, index + 1);
    jstr_init(*out, buf);
}

extern "C" __attribute__((naked)) void a8hud_position_shim() {
    asm volatile("mov x1, x8\n" "b a8hud_format_position_str\n");
}

// a9c3d4 creates a JetString at sp+0x60, not an integer. Only the movie
// suffix in the position_finalrace resource path is the one-based rank.
static uint32_t banner_rank(void* data) {
    if (!banner_enabled || !data) return 0;
    JetString name{data};
    const char* s = jet_text(&name);
    constexpr char prefix[] = "Sprites/position_finalrace/Movie_end_race_";
    if (!s || strncmp(s, prefix, sizeof(prefix)-1)) return 0;
    uint32_t rank = 0;
    for (s += sizeof(prefix)-1; *s; ++s) {
        if (*s < '0' || *s > '9') return 0;
        unsigned digit = *s - '0';
        if (rank > (UINT32_MAX - digit) / 10) return 0;
        rank = rank * 10 + digit;
    }
    return rank;
}

// ============================================================================
// Dynamic Multi-Digit End-Race Rank Badge (Sprites/position_finalrace/Movie_end_race_N)
// Vanilla position_finalrace only defines Movie_end_race_4..Movie_end_race_32
// using digit modules number_0..number_9. For ranks > 32 (or any missing movie),
// dynamically construct Movie_end_race_N inside position_finalrace using its
// native digit modules, centered and auto-scaled to fit inside the silver ring.
// ============================================================================
struct EndRaceDigitInfo {
    uint32_t  mod;
    PivotData pivot;
    float     w;
    float     h;
    float     offX; // visual center X minus keyframe posX (at native scale)
    float     offY; // visual center Y minus keyframe posY (at native scale)
    float     sclX; // native frame-0 scale X
    float     sclY; // native frame-0 scale Y
};

static void*            g_endrace_sb = nullptr;
static bool             g_endrace_digits_ready = false;
static EndRaceDigitInfo g_endrace_digits[10] = {};
static float            g_endrace_ref_cx = 0.0f;
static float            g_endrace_ref_cy = 0.0f;
static float            g_endrace_ref_2w = 100.0f;
static float            g_endrace_ref_minY = -50.0f;
static float            g_endrace_ref_maxY = 50.0f;
static float            g_endrace_native_gap = 0.0f;

static int32_t find_sb_movie(void* sb, const char* name) {
    JetString jname{};
    jstr_init(jname, name);
    int32_t idx = ((int32_t(*)(void*, const JetString*))(g_base + OFF_SPRITEBASE_GET_MOVIE))(sb, &jname);
    jstr_free(jname);
    return idx;
}

static bool read_endrace_digit_track(void* sb, uint32_t movieIdx, uint32_t trkIdx, EndRaceDigitInfo& out) {
    auto fn_get_mod = (uint32_t(*)(void*, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_MOD);
    auto fn_get_piv = (const PivotData*(*)(void*, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_PIV);
    char* movies = *(char**)((char*)sb + 0x50);
    if (!movies) return false;
    char* tracks = *(char**)(movies + (size_t)movieIdx * 0x38 + 0x08);
    if (!tracks) return false;
    char* trk = tracks + (size_t)trkIdx * 0xb0;

    out.mod = fn_get_mod(sb, movieIdx, trkIdx);
    const PivotData* piv = fn_get_piv(sb, movieIdx, trkIdx);
    out.pivot = piv ? *piv : PivotData{};

    float posX = 0.0f, posY = 0.0f;
    auto* posBeg = *(PositionKeyFrame**)(trk + 0x10);
    auto* posEnd = *(PositionKeyFrame**)(trk + 0x18);
    if (posBeg && posEnd > posBeg) {
        if (isfinite(posBeg->x)) posX = posBeg->x;
        if (isfinite(posBeg->y)) posY = posBeg->y;
    }

    float sclX = 1.0f, sclY = 1.0f;
    auto* sclBeg = *(PositionKeyFrame**)(trk + 0x50);
    auto* sclEnd = *(PositionKeyFrame**)(trk + 0x58);
    if (sclBeg && sclEnd > sclBeg) {
        if (isfinite(sclBeg->x) && sclBeg->x > 0.05f && sclBeg->x < 20.0f) sclX = sclBeg->x;
        if (isfinite(sclBeg->y) && sclBeg->y > 0.05f && sclBeg->y < 20.0f) sclY = sclBeg->y;
    }
    out.sclX = sclX;
    out.sclY = sclY;

    static const float kIdMat3[9] = {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f};
    AABB4 box{};
    a8pp_call_x8_5(g_base + OFF_SPRITEBASE_COMP_TRK_AABB, &box, sb,
                   (void*)(uintptr_t)movieIdx, (void*)(uintptr_t)trkIdx, nullptr, (void*)kIdMat3);
    float w = box.maxX - box.minX;
    float h = box.maxY - box.minY;
    if (!isfinite(w) || !isfinite(h) || w < 2.0f || w > 1000.0f || h < 2.0f || h > 1000.0f) {
        return false;
    }
    out.w = w;
    out.h = h;
    out.offX = 0.5f * (box.minX + box.maxX) - posX;
    out.offY = 0.5f * (box.minY + box.maxY) - posY;
    return true;
}

static bool init_endrace_digit_atlas(void* sb) {
    if (!sb) return false;
    if (sb == g_endrace_sb && g_endrace_digits_ready) return true;
    g_endrace_sb = sb;
    g_endrace_digits_ready = false;

    auto fn_trk_cnt = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_CNT);
    auto fn_get_mod = (uint32_t(*)(void*, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_MOD);

    // Digits '4'..'9' come from single-track Movie_end_race_4..Movie_end_race_9.
    for (int d = 4; d <= 9; ++d) {
        char mname[32];
        snprintf(mname, sizeof(mname), "Movie_end_race_%d", d);
        int32_t m = find_sb_movie(sb, mname);
        if (m < 0 || fn_trk_cnt(sb, (uint32_t)m) < 1) {
            HUD_DIAG("EndRaceRank atlas missing %s", mname);
            return false;
        }
        if (!read_endrace_digit_track(sb, (uint32_t)m, 0, g_endrace_digits[d])) {
            HUD_DIAG("EndRaceRank atlas bad track %s", mname);
            return false;
        }
    }

    // Digits '0','1','2','3' come from Movie_end_race_10, 20, 30 (order-independent via shared '0').
    int32_t m10 = find_sb_movie(sb, "Movie_end_race_10");
    int32_t m20 = find_sb_movie(sb, "Movie_end_race_20");
    int32_t m30 = find_sb_movie(sb, "Movie_end_race_30");
    if (m10 < 0 || m20 < 0 || m30 < 0 ||
        fn_trk_cnt(sb, (uint32_t)m10) < 2 ||
        fn_trk_cnt(sb, (uint32_t)m20) < 2 ||
        fn_trk_cnt(sb, (uint32_t)m30) < 2) {
        HUD_DIAG("EndRaceRank atlas missing 10/20/30 (%d/%d/%d)", m10, m20, m30);
        return false;
    }

    uint32_t m10_0 = fn_get_mod(sb, (uint32_t)m10, 0);
    uint32_t m10_1 = fn_get_mod(sb, (uint32_t)m10, 1);
    uint32_t m20_0 = fn_get_mod(sb, (uint32_t)m20, 0);
    uint32_t m20_1 = fn_get_mod(sb, (uint32_t)m20, 1);
    uint32_t m30_0 = fn_get_mod(sb, (uint32_t)m30, 0);
    uint32_t m30_1 = fn_get_mod(sb, (uint32_t)m30, 1);

    uint32_t t0_10 = 1, t1_10 = 0;
    if (m10_1 == m20_0 || m10_1 == m20_1) {
        t0_10 = 1; t1_10 = 0;
    } else if (m10_0 == m20_0 || m10_0 == m20_1) {
        t0_10 = 0; t1_10 = 1;
    } else {
        HUD_DIAG("EndRaceRank atlas cannot identify '0' (%u,%u vs %u,%u)", m10_0, m10_1, m20_0, m20_1);
        return false;
    }
    uint32_t mod0  = (t0_10 == 0) ? m10_0 : m10_1;
    uint32_t t2_20 = (m20_0 == mod0) ? 1u : 0u;
    uint32_t t3_30 = (m30_0 == mod0) ? 1u : 0u;
    (void)m30_1;

    if (!read_endrace_digit_track(sb, (uint32_t)m10, t0_10, g_endrace_digits[0]) ||
        !read_endrace_digit_track(sb, (uint32_t)m10, t1_10, g_endrace_digits[1]) ||
        !read_endrace_digit_track(sb, (uint32_t)m20, t2_20, g_endrace_digits[2]) ||
        !read_endrace_digit_track(sb, (uint32_t)m30, t3_30, g_endrace_digits[3])) {
        HUD_DIAG("EndRaceRank atlas failed reading 0..3");
        return false;
    }

    // Measure reference 2-digit layout & kerning from Movie_end_race_32 (fallback Movie_end_race_10).
    int32_t refM = find_sb_movie(sb, "Movie_end_race_32");
    if (refM < 0 || fn_trk_cnt(sb, (uint32_t)refM) < 2) refM = m10;

    static const float kIdMat3[9] = {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f};
    AABB4 refBox{};
    a8pp_call_x8_4(g_base + OFF_SPRITEBASE_COMP_AABB, &refBox, sb,
                   (void*)(uintptr_t)(uint32_t)refM, nullptr, (void*)kIdMat3);
    g_endrace_ref_cx   = 0.5f * (refBox.minX + refBox.maxX);
    g_endrace_ref_cy   = 0.5f * (refBox.minY + refBox.maxY);
    g_endrace_ref_2w   = refBox.maxX - refBox.minX;
    g_endrace_ref_minY = refBox.minY;
    g_endrace_ref_maxY = refBox.maxY;
    if (!isfinite(g_endrace_ref_2w) || g_endrace_ref_2w < 10.0f) {
        g_endrace_ref_2w = g_endrace_digits[3].w + g_endrace_digits[2].w;
    }

    AABB4 b0{}, b1{};
    a8pp_call_x8_5(g_base + OFF_SPRITEBASE_COMP_TRK_AABB, &b0, sb,
                   (void*)(uintptr_t)(uint32_t)refM, (void*)(uintptr_t)0, nullptr, (void*)kIdMat3);
    a8pp_call_x8_5(g_base + OFF_SPRITEBASE_COMP_TRK_AABB, &b1, sb,
                   (void*)(uintptr_t)(uint32_t)refM, (void*)(uintptr_t)1, nullptr, (void*)kIdMat3);
    float gap = (b0.minX <= b1.minX) ? (b1.minX - b0.maxX) : (b0.minX - b1.maxX);
    float lim = g_endrace_digits[8].w * 0.25f;
    if (!isfinite(gap)) gap = 0.0f;
    if (gap < -lim) gap = -lim;
    if (gap >  lim) gap =  lim;
    g_endrace_native_gap = gap;

    g_endrace_digits_ready = true;
    HUD_DIAG("EndRaceRank atlas ready sb=%p refBox=[%.1f..%.1f, %.1f..%.1f] gap=%.1f "
             "w0=%.1f w1=%.1f w8=%.1f h8=%.1f off8=(%.1f,%.1f) scl8=(%.2f,%.2f)",
             sb, refBox.minX, refBox.maxX, refBox.minY, refBox.maxY, gap,
             g_endrace_digits[0].w, g_endrace_digits[1].w, g_endrace_digits[8].w, g_endrace_digits[8].h,
             g_endrace_digits[8].offX, g_endrace_digits[8].offY,
             g_endrace_digits[8].sclX, g_endrace_digits[8].sclY);
    return true;
}

static uint32_t get_or_build_endrace_rank_movie(void* sb, uint32_t rank) {
    char mname[40];
    snprintf(mname, sizeof(mname), "Movie_end_race_%u", rank);
    JetString jname{};
    jstr_init(jname, mname);

    auto fn_get_movie = (int32_t(*)(void*, const JetString*))(g_base + OFF_SPRITEBASE_GET_MOVIE);
    auto fn_trk_cnt   = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_GET_TRK_CNT);
    auto fn_aabb_en   = (bool(*)(void*, uint32_t))(g_base + 0x1a2eca0);

    int32_t existing = fn_get_movie(sb, &jname);
    if (existing >= 0) {
        jstr_free(jname);
        if (fn_trk_cnt(sb, (uint32_t)existing) > 0 && fn_aabb_en(sb, (uint32_t)existing)) {
            return (uint32_t)existing;
        }
        return UINT32_MAX;
    }

    if (!init_endrace_digit_atlas(sb)) {
        jstr_free(jname);
        return UINT32_MAX;
    }

    auto fn_add_movie = (uint32_t(*)(void*, const JetString*))(g_base + OFF_SPRITEBASE_ADD_MOVIE);
    auto fn_add_track = (uint32_t(*)(void*, uint32_t))(g_base + OFF_SPRITEBASE_ADD_TRACK);
    auto fn_set_mod   = (void(*)(void*, uint32_t, uint32_t, uint32_t))(g_base + OFF_SPRITEBASE_SET_TRK_MOD);
    auto fn_set_piv   = (void(*)(void*, uint32_t, uint32_t, const PivotData*))(g_base + OFF_SPRITEBASE_SET_TRK_PIV);
    auto fn_set_poskf = (void(*)(void*, uint32_t, uint32_t, PosKFVector*))(g_base + OFF_SPRITEBASE_SET_POS_KF);
    auto fn_set_sclkf = (void(*)(void*, uint32_t, uint32_t, PosKFVector*))(g_base + OFF_SPRITEBASE_SET_SCL_KF);
    auto fn_set_aabb  = (void(*)(void*, uint32_t, const AABB4*))(g_base + OFF_SPRITEBASE_SET_AABB);
    auto fn_en_aabb   = (void(*)(void*, uint32_t, bool))(g_base + OFF_SPRITEBASE_ENABLE_AABB);

    uint32_t movieIdx = fn_add_movie(sb, &jname);
    jstr_free(jname);
    if (movieIdx == UINT32_MAX) return UINT32_MAX;

    char digits[16];
    int n = snprintf(digits, sizeof(digits), "%u", rank);
    if (n < 1) n = 1;
    if (n > 10) n = 10;

    float gap = g_endrace_native_gap;
    if (n == 3 && gap > 0.0f) gap *= 0.70f;
    else if (n >= 4 && gap > 0.0f) gap *= 0.40f;

    float unscaledW = 0.0f;
    for (int i = 0; i < n; ++i) {
        int d = digits[i] - '0';
        if (d < 0 || d > 9) d = 0;
        unscaledW += g_endrace_digits[d].w;
    }
    if (n > 1) unscaledW += (float)(n - 1) * gap;

    // Fit cleanly inside the circular checkered badge (2-digit stays 1.0x, 3/4+ digits scale smoothly).
    float maxW = g_endrace_ref_2w * 1.15f;
    float s = (unscaledW > maxW && maxW > 1.0f) ? (maxW / unscaledW) : 1.0f;
    if (s < 0.25f) s = 0.25f;
    if (s > 1.00f) s = 1.00f;

    float curX = g_endrace_ref_cx - (unscaledW * s) * 0.5f;
    for (int i = 0; i < n; ++i) {
        int d = digits[i] - '0';
        if (d < 0 || d > 9) d = 0;
        const auto& info = g_endrace_digits[d];

        uint32_t trk = fn_add_track(sb, movieIdx);
        if (trk == UINT32_MAX) return UINT32_MAX;
        fn_set_mod(sb, movieIdx, trk, info.mod);
        fn_set_piv(sb, movieIdx, trk, &info.pivot);

        float dw = info.w * s;
        float desiredCX = curX + dw * 0.5f;
        float desiredCY = g_endrace_ref_cy;
        curX += dw + gap * s;

        float px = desiredCX - info.offX * s;
        float py = desiredCY - info.offY * s;
        float sx = info.sclX * s;
        float sy = info.sclY * s;

        auto* pkf = (PositionKeyFrame*)game_op_new(sizeof(PositionKeyFrame));
        if (!pkf) return UINT32_MAX;
        pkf->time = 0; pkf->interp = 1; pkf->pad = 0; pkf->x = px; pkf->y = py;
        PosKFVector pvec{ pkf, pkf + 1, pkf + 1 };
        fn_set_poskf(sb, movieIdx, trk, &pvec);

        auto* skf = (PositionKeyFrame*)game_op_new(sizeof(PositionKeyFrame));
        if (!skf) return UINT32_MAX;
        skf->time = 0; skf->interp = 1; skf->pad = 0; skf->x = sx; skf->y = sy;
        PosKFVector svec{ skf, skf + 1, skf + 1 };
        fn_set_sclkf(sb, movieIdx, trk, &svec);
    }

    static const float kIdMat3[9] = {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f};
    AABB4 aabb{};
    a8pp_call_x8_4(g_base + OFF_SPRITEBASE_COMP_AABB, &aabb, sb,
                   (void*)(uintptr_t)movieIdx, nullptr, (void*)kIdMat3);
    if (!isfinite(aabb.maxX - aabb.minX) || !isfinite(aabb.maxY - aabb.minY) ||
        aabb.maxX <= aabb.minX || aabb.maxY <= aabb.minY) {
        return UINT32_MAX;
    }
    // Preserve native vertical band so SpriteWidget aspect-ratio fitting keeps scaled 3/4-digit ranks inside the ring.
    if (aabb.minY > g_endrace_ref_minY) aabb.minY = g_endrace_ref_minY;
    if (aabb.maxY < g_endrace_ref_maxY) aabb.maxY = g_endrace_ref_maxY;
    fn_set_aabb(sb, movieIdx, &aabb);
    fn_en_aabb(sb, movieIdx, true);

    HUD_DIAG("EndRaceRank built rank=%u movieIdx=%u s=%.2f aabb=[%.1f..%.1f, %.1f..%.1f]",
             rank, movieIdx, s, aabb.minX, aabb.maxX, aabb.minY, aabb.maxY);
    return movieIdx;
}

extern "C" __attribute__((visibility("hidden"), used)) void a8hud_banner_sprite(void* loader, void* req, void* out, void* data) {
    a8pp_call_x8_2((uintptr_t)orig_BannerSprite, out, loader, req);
    if (!out || *(void**)((char*)out + 0x150) != nullptr) return;

    uint32_t rank = banner_rank(data);
    if (rank < 4) return;

    JetString* orig_segs = req ? *(JetString**)req : nullptr;
    JetString* orig_end  = req ? *(JetString**)((char*)req + 8) : nullptr;
    if (!orig_segs || orig_end - orig_segs < 3) return;

    // Destroy empty Sprite produced by failed GetSprite, then load Movie_end_race_10
    // in-place to acquire a valid SharedPtr<SpriteBase> and native UI material.
    ((void(*)(void*))(g_base + 0x477c78))((char*)out + 0x178);
    ((void(*)(void*))(g_base + 0x1c37a64))(out);

    JetString m10{};
    jstr_init(m10, "Movie_end_race_10");
    JetString fake_segs[3] = { orig_segs[0], orig_segs[1], m10 };
    void* fake_req[2] = { fake_segs, fake_segs + 3 };
    a8pp_call_x8_2((uintptr_t)orig_BannerSprite, out, loader, fake_req);
    jstr_free(m10);

    void* sb = *(void**)((char*)out + 0x150);
    if (!sb) return;

    uint32_t movieIdx = get_or_build_endrace_rank_movie(sb, rank);
    if (movieIdx != UINT32_MAX) {
        *(uint32_t*)((char*)out + 0x160) = movieIdx;
    } else {
        SharedPtr empty_sp{nullptr, nullptr};
        ((void(*)(void*, const SharedPtr*))(g_base + 0x602118))((char*)out + 0x150, &empty_sp);
        *(uint32_t*)((char*)out + 0x160) = 0;
    }
}

extern "C" __attribute__((naked)) void a8hud_banner_sprite_shim() {
    asm volatile("ldr x3, [sp, #0x60]\n" "mov x2, x8\n" "b a8hud_banner_sprite\n");
}

// ============================================================================
// Elimination Mode Fast-Pace Preemptive Notification Banner
// Vanilla GameModeRendererBase::ShowBannerMsg (0x00A69008) queues incoming
// messages into a 1-deep pending slot (gmr+0xA548) while Slot 0 (gmr+0xA4F0)
// plays out its full 1500ms animation (250ms fade-in / 750ms hold / 500ms out).
// In fast or high-racer Elimination races, new eliminations arrive faster than
// 1500ms, causing the banner to lag behind and silently drop intermediate hits.
// Here we preempt Slot 0 directly with each new elimination banner and tighten
// the fly-in / fade-out durations adaptively to the live elimination pace so
// every elimination slams onto the screen in real time.
// ============================================================================
struct BannerParams {
    int32_t  style;     // 0 = win/self-elim (6000ms), 1 = other-player-elim (1500ms)
    uint32_t fadeInMs;
    uint32_t fadeOutMs;
    int32_t  totalMs;
    uint32_t color1;
    uint32_t color2;
};
static_assert(sizeof(BannerParams) == 0x18, "BannerParams must be 24 bytes");

using FnShowBannerMsg       = void(*)(void* gmr, const BannerParams* params, const char* text);
using FnElimRendererUpdate  = void(*)(void* gmr, uint32_t dt);
static FnShowBannerMsg      orig_ElimShowBanner     = nullptr;
static FnElimRendererUpdate orig_ElimRendererUpdate = nullptr;

static void*    g_elim_banner_gmr      = nullptr;
static uint64_t g_elim_banner_last_ms  = 0;
static uint32_t g_elim_banner_preempts = 0;

static inline uint64_t hud_mono_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000LL);
}

static void hook_ElimRendererUpdate(void* gmr, uint32_t dt) {
    if (gmr) {
        void* gm = *(void**)((char*)gmr + 0xf788);
        if (gm && *(void***)gm) {
            uint32_t alive = ((uint32_t(*)(void*))(*(void***)gm)[0x398 / 8])(gm);
            uint32_t& prev = *(uint32_t*)((char*)gmr + 0xf7f8);
            if (prev > 0 && alive > prev) {
                // Mid-race Restart raised alive count back to full grid; resync tracker.
                prev = alive;
                g_elim_banner_last_ms  = 0;
                g_elim_banner_preempts = 0;
            }
        }
    }
    if (orig_ElimRendererUpdate) orig_ElimRendererUpdate(gmr, dt);
}

static void hook_ElimShowBanner(void* gmr, const BannerParams* params, const char* text) {
    if (!orig_ElimShowBanner) return;
    if (!gmr || !params || !text || !text[0]) {
        orig_ElimShowBanner(gmr, params, text);
        return;
    }

    auto* p = static_cast<char*>(gmr);
    int32_t cur_dur   = *(int32_t*)(p + 0xa51c);
    int32_t cur_style = *(int32_t*)(p + 0xa4f4);

    // Never let an opponent-eliminated banner preempt a final Win / Player-Eliminated banner.
    if (params->style == 1 && cur_dur != 0 && cur_style == 0) {
        orig_ElimShowBanner(gmr, params, text);
        return;
    }

    bool preempted_other = (cur_dur > 0 && cur_style == 1);

    // Clear Slot 1 (pending queue) so a stale queued message never replays later.
    if (*(int32_t*)(p + 0xa574) != 0 || ((JetString*)(p + 0xa568))->data != nullptr) {
        jstr_free(*(JetString*)(p + 0xa568));
        *(uint8_t*)(p + 0xa548)  = 0;
        *(uint32_t*)(p + 0xa570) = 0;
        *(int32_t*)(p + 0xa574)  = 0;
    }

    // Clear Slot 0 so ShowBannerMsg writes the incoming notification directly into Slot 0.
    if (cur_dur != 0 || ((JetString*)(p + 0xa510))->data != nullptr) {
        jstr_free(*(JetString*)(p + 0xa510));
        *(uint8_t*)(p + 0xa4f0)  = 0;
        *(uint32_t*)(p + 0xa518) = 0;
        *(int32_t*)(p + 0xa51c)  = 0;
    }

    if (params->style != 1) {
        // Win / Player-Eliminated / Disqualified: show immediately with full native timing.
        orig_ElimShowBanner(gmr, params, text);
        return;
    }

    uint64_t now = hud_mono_ms();
    if (gmr != g_elim_banner_gmr) {
        g_elim_banner_gmr      = gmr;
        g_elim_banner_last_ms  = 0;
        g_elim_banner_preempts = 0;
    }
    uint64_t delta_ms = (g_elim_banner_last_ms > 0 && now >= g_elim_banner_last_ms)
                        ? (now - g_elim_banner_last_ms) : 10000ULL;
    g_elim_banner_last_ms = now;

    // Adaptive timing: always keep totalMs > fadeInMs + fadeOutMs and fadeOutMs > 0
    // to satisfy DrawMessage's division invariants (0x00A67320 / 0x00A67454 / 0x00A67594).
    BannerParams tuned = *params;
    uint32_t head_start_ms = 0;
    if (!preempted_other && delta_ms >= 2000ULL) {
        tuned.fadeInMs  = 120u;
        tuned.fadeOutMs = 260u;
        tuned.totalMs   = 1100;
    } else if (delta_ms < 75ULL) {
        // Ultra-rapid (>13 elims/s): swap in-place at full brightness with zero dimming.
        tuned.fadeInMs  = 0u;
        tuned.fadeOutMs = 180u;
        tuned.totalMs   = 750;
    } else if (delta_ms < 200ULL) {
        // Very rapid (5..13 elims/s): 2-frame impact punch + crisp hold.
        tuned.fadeInMs  = 45u;
        tuned.fadeOutMs = 180u;
        tuned.totalMs   = 800;
        head_start_ms   = 15u;
    } else if (delta_ms < 600ULL) {
        // Fast (e.g. 0.333s / 0.5s): 3-frame slam-in + uninterrupted hold until next hit.
        tuned.fadeInMs  = 65u;
        tuned.fadeOutMs = 200u;
        tuned.totalMs   = 900;
        head_start_ms   = 20u;
    } else {
        // Brisk (0.6s..2s): punchy fly-in + smooth exit if no more hits arrive.
        tuned.fadeInMs  = 90u;
        tuned.fadeOutMs = 240u;
        tuned.totalMs   = 1050;
        head_start_ms   = preempted_other ? 25u : 0u;
    }

    orig_ElimShowBanner(gmr, &tuned, text);

    // Skip the alpha==0 first frame when preempting so there is no blank flicker frame.
    if (preempted_other && head_start_ms > 0 && head_start_ms < tuned.fadeInMs) {
        *(uint32_t*)(p + 0xa518) = head_start_ms;
    }

    if (preempted_other) {
        ++g_elim_banner_preempts;
        if (g_elim_banner_preempts <= 5u || (g_elim_banner_preempts % 25u) == 0u) {
            HUD_DIAG("ElimBanner preempt #%u delta=%llums timing=%u/%u/%d head=%u",
                     g_elim_banner_preempts, (unsigned long long)delta_ms,
                     tuned.fadeInMs, tuned.fadeOutMs, tuned.totalMs, head_start_ms);
        }
    }
}

// ============================================================================
// Install all Flying HUD hooks & patches
// ============================================================================
static bool install_all(uintptr_t base) {
    g_base = base;
    reset_rank_cache(nullptr);

    // 1. Rank check at 0x00A63A88: allow ALL ranks >= 1 (skip only rank <= 0!)
    {
        void* site = (void*)(base + OFF_HUD_RANK_CHECK);
        uint8_t* relay = a8hook::alloc_near_relay((uintptr_t)site, 48);
        if (!relay) return false;
        uint8_t* p = relay;
        a8hook::emit32(p, 0x7100055fu); // cmp w10, #1
        a8hook::emit32(p, 0x540000abu); // b.lt +20 (skip)
        a8hook::emit_abs_jump(p, base + OFF_HUD_RANK_RESUME);
        a8hook::emit_abs_jump(p, base + OFF_HUD_RANK_SKIP);
        __builtin___clear_cache((char*)relay, (char*)p);

        int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)site;
        uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
        if (!a8hook::patch_insn32(site, 0x14000000u | imm26)) return false;
    }

    // 2. Movie_Arrow index clamp [1..32] at 0x00A63F68 (single 4-byte B near relay!)
    {
        void* site = (void*)(base + OFF_HUD_ARROW_LOAD);
        uint8_t* relay = a8hook::alloc_near_relay((uintptr_t)site, 64);
        if (!relay) return false;
        uint8_t* p = relay;
        a8hook::emit32(p, 0xb9402728u); // ldr w8, [x25, #0x24]
        a8hook::emit32(p, 0x7100051fu); // cmp w8, #1
        a8hook::emit32(p, 0x52800029u); // mov w9, #1
        a8hook::emit32(p, 0x1a88b128u); // csel w8, w9, w8, lt
        a8hook::emit32(p, 0x7100811fu); // cmp w8, #32
        a8hook::emit32(p, 0x52800409u); // mov w9, #32
        a8hook::emit32(p, 0x1a88c128u); // csel w8, w9, w8, gt
        a8hook::emit32(p, 0x93407d08u); // sxtw x8, w8
        a8hook::emit_abs_jump(p, base + OFF_HUD_ARROW_RESUME);
        __builtin___clear_cache((char*)relay, (char*)p);

        int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)site;
        uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
        if (!a8hook::patch_insn32(site, 0x14000000u | imm26)) return false;
    }

    // 3. Movie_Helmet index clamp [0..31] at 0x00A643C4
    {
        if (!a8hook::ensure_tramp_pool()) return false;
        uint8_t* stub = a8hook::g_tramp_pool + ((a8hook::g_tramp_used + 15) & ~15ULL);
        uint8_t* p = stub;
        uint64_t ret_va = base + OFF_HUD_HELMET_CLAMP + 16;

        a8hook::emit32(p, 0x7100001fu); // cmp w0, #0
        a8hook::emit32(p, 0x1a80b3e0u); // csel w0, wzr, w0, lt
        a8hook::emit32(p, 0x71007c1fu); // cmp w0, #31
        a8hook::emit32(p, 0x528003e9u); // mov w9, #31
        a8hook::emit32(p, 0x1a80c120u); // csel w0, w9, w0, gt
        a8hook::emit32(p, 0x52803308u); // mov w8, #0x198
        a8hook::emit32(p, 0x9b284c08u); // smaddl x8, w0, w8, x19
        a8hook::emit32(p, 0x528dd409u); // mov w9, #0x6ea0
        a8hook::emit32(p, 0x8b090101u); // add x1, x8, x9
        a8hook::emit_abs_jump(p, ret_va);

        a8hook::g_tramp_used = (size_t)(p - a8hook::g_tramp_pool);
        __builtin___clear_cache((char*)stub, (char*)p);

        void* site = (void*)(base + OFF_HUD_HELMET_CLAMP);
        if (!a8hook::set_rwx(site, 16)) return false;
        uint8_t patch[16]; uint8_t* pp = patch;
        a8hook::emit_abs_jump(pp, (uint64_t)stub);
        memcpy(site, patch, 16);
        __builtin___clear_cache((char*)site, (char*)site + 16);
    }

    // 4. Dynamic multi-digit golden rank sprites (standard & Infected)
    bool okBase = a8hook::install_hook((void*)(base + OFF_GMR_GET_POS_SPRITE),
                                       (void*)a8hud_shim_get_pos_base, &orig_GetPosSprite);
    bool okInf  = a8hook::install_hook((void*)(base + OFF_GMR_INF_GET_POS_SPRITE),
                                       (void*)a8hud_shim_get_pos_inf, &orig_InfGetPosSprite);

    // 5. Closest-24 HUD visibility & raycast throttle
    bool draw = *(uint32_t*)(base + 0xa62bb0) == 0x94000348u &&
        a8hook::install_short_call((void*)(base + 0xa62bb0), (void*)hook_DrawFlying, (void**)&orig_DrawFlying);
    bool counter = *(uint32_t*)(base + 0xa641bc) == 0x94480e9eu &&
        a8hook::install_short_call((void*)(base + 0xa641bc), (void*)hook_DrawTransform, (void**)&orig_DrawTransform);
    HUD_LOGI("Flying draw=%d transformCounter=%d", draw, counter);
    bool okVis  = draw && a8hook::install_hook((void*)(base + OFF_HUD_UPDATE_VIS),
                                       (void*)hook_UpdateHudVis, (void**)&orig_UpdateHudVis);

    bool position = a8hook::install_hook((void*)(base + 0xa6ae50),
                                          (void*)a8hud_position_shim, &orig_Position);
    banner_enabled = position && *(uint32_t*)(base + 0xa9c7d8) == 0x943da713u &&
        a8hook::install_short_call((void*)(base + 0xa9c7d8), (void*)a8hud_banner_sprite_shim, &orig_BannerSprite);

    // 6. Elimination mode preemptive notification banner + restart alive-count resync
    bool elimBanner =
        *(uint32_t*)(base + OFF_ELIM_BANNER_WIN_CALL)   == 0x97ffa93fu &&
        *(uint32_t*)(base + OFF_ELIM_BANNER_SELF_CALL)  == 0x97ffa921u &&
        *(uint32_t*)(base + OFF_ELIM_BANNER_OTHER_CALL) == 0x97ffa88fu &&
        a8hook::install_short_call((void*)(base + OFF_ELIM_BANNER_WIN_CALL),
                                   (void*)hook_ElimShowBanner, (void**)&orig_ElimShowBanner) &&
        a8hook::install_short_call((void*)(base + OFF_ELIM_BANNER_SELF_CALL),
                                   (void*)hook_ElimShowBanner, (void**)&orig_ElimShowBanner) &&
        a8hook::install_short_call((void*)(base + OFF_ELIM_BANNER_OTHER_CALL),
                                   (void*)hook_ElimShowBanner, (void**)&orig_ElimShowBanner);
    bool elimUpd = a8hook::patch_vtable_slot(base + OFF_GMR_ELIM_VTABLE, 0x20,
                                             (void*)hook_ElimRendererUpdate, (void**)&orig_ElimRendererUpdate);
    // Keep right-side stunt/combo bar visible while elimination/mid-race banners are shown
    // (still hidden on wrecked / race-finished / HUD-disabled / center-popup via 0x00A62B10..0x00A62BD0).
    bool stuntKeep = *(uint32_t*)(base + OFF_HUD_STUNT_BANNER_SKIP) == 0x35fffa68u &&
                     a8hook::patch_insn32((void*)(base + OFF_HUD_STUNT_BANNER_SKIP), 0xd503201fu);

    HUD_LOGI("Flying HUD base=%d inf=%d vis=%d position=%d banner=%d elimBanner=%d elimUpd=%d stuntKeep=%d",
             okBase, okInf, okVis, position, banner_enabled, (int)elimBanner, (int)elimUpd, (int)stuntKeep);
    return okBase && okInf && okVis && draw && position && banner_enabled;
}

} // namespace a8hud
