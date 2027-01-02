// liba8pp_racetweaks.so - Asphalt 8++ (arm64-v8a) Unlimited-Racer Engine, HUD & Custom Race Tweaks
// Features:
//  - Native A8 modal popup in GS_QuickRace (triggered by long-press on `select_button`)
//  - Module App GUI live engine configuration via LSPosed XSharedPreferences + JNI
//  - Post-A8++ Race construction override (`0x00CC8028`) + Loading Screen overrides (`0x03054920` & `0x00C496E0`)
//    so the Loading Screen displays exact custom racers, laps, elimination time & knockdown target
//  - Dynamic 1..999999+ multi-digit golden Flying HUD ranks + Movie_Arrow & Helmet clamps + Closest-N throttle
//  - Full 1024+ Racer Optimization Engine (ModelLow, ReflectedModel skip, Ghost-Launch parking,
//    Active Bullet Bubble + Rail Mode mid-stub, 9-lane spread, progressive LOD, Infection spatial grid)
//  - Decimal millisecond Elimination Time + Track::GetGridSpot & GridVecResize fixes

#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <jni.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

#include "arm64_hook.h"
#include "a8pp_config.h"
#include "a8pp_cheats.h"
#include "a8pp_freecam.h"
#include "a8pp_native_ui.h"
#include "a8pp_hud_ext.h"
#include "a8pp_1024_engine.h"
#include "a8pp_leaderboard.h"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_MOD", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_MOD", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "A8PP_MOD", __VA_ARGS__)

// Verified libmyAndroid.so (A8++ arm64-v8a) offsets
static constexpr uint64_t OFF_TRACK_GET_GRIDSPOT     = 0x005560c8; // 12-byte func -> short replace
static constexpr uint64_t OFF_GRID_VEC_RESIZE_CALL   = 0x00affec4; // bl 0xb01464 in RaceSetupSP (prevents null GridSpot)
static constexpr uint64_t OFF_RACE_CTOR_CALLSITE     = 0x00cc8028; // bl 0x624078 (post-A8++ Race ctor)
static constexpr uint64_t OFF_LOADING_A8PP_CALLSITE  = 0x03054920; // bl 0x305485c (GS_RaceEventLoading post-1-lap override!)
static constexpr uint64_t OFF_LOADING_COPY_CALLSITE  = 0x00c496e0; // bl 0x4d929c (secondary event_loading_ads screen!)
static constexpr uint64_t OFF_GS_QUICKRACE_VTABLE    = 0x02812b30; // +0x30 dtor, +0x70 upd, +0xB8 setup, +0xC0 exit, +0x1E0 back, +0x228 select
static constexpr uint64_t OFF_BUTTON_WIDGET_VTABLE   = 0x0287d5b8; // +0xB0 OnTouch

// Global state
static uintptr_t g_lib_base = 0;
static uintptr_t g_lib_end  = 0;
static bool      g_hooks_installed = false;
static bool      g_large_race_safe = false;
static JavaVM*   g_jvm = nullptr;
static jclass    g_hook_cls = nullptr;
static jmethodID g_mid_show_prompt = nullptr;
static jmethodID g_mid_popup_cfg_changed = nullptr;
static jmethodID g_mid_freecam_state_changed = nullptr;
static pthread_mutex_t g_hook_mu = PTHREAD_MUTEX_INITIALIZER;

// ============================================================================
// Minimal Async-Signal-Safe Crash Logger
// ============================================================================
static struct sigaction g_prev_sa[32];

static void write_str_fd(int fd, const char* s) {
    if (fd < 0 || !s) return;
    size_t n = 0;
    while (s[n]) ++n;
    (void)write(fd, s, n);
}

static void write_hex_fd(int fd, uint64_t v) {
    char buf[19];
    buf[0] = '0'; buf[1] = 'x';
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 16; ++i) {
        buf[2 + i] = hex[(v >> (60 - i * 4)) & 0xFu];
    }
    buf[18] = '\0';
    (void)write(fd, buf, 18);
}

static void crash_handler(int sig, siginfo_t* info, void* uctx_void) {
    auto* uc = (ucontext_t*)uctx_void;
    uint64_t pc = uc ? (uint64_t)uc->uc_mcontext.pc : 0;
    uint64_t lr = uc ? (uint64_t)uc->uc_mcontext.regs[30] : 0;
    uint64_t fault = info ? (uint64_t)info->si_addr : 0;

    int fd = open("/data/data/com.gameloft.asphalt8plusplus/files/a8pp_crash.log",
                  O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd >= 0) {
        write_str_fd(fd, "FATAL sig="); write_hex_fd(fd, (uint64_t)sig);
        write_str_fd(fd, " fault=");    write_hex_fd(fd, fault);
        write_str_fd(fd, " pc=");       write_hex_fd(fd, pc);
        if (g_lib_base && pc >= g_lib_base && pc < g_lib_end) {
            write_str_fd(fd, " (lib+"); write_hex_fd(fd, pc - g_lib_base); write_str_fd(fd, ")");
        }
        write_str_fd(fd, " lr=");       write_hex_fd(fd, lr);
        if (g_lib_base && lr >= g_lib_base && lr < g_lib_end) {
            write_str_fd(fd, " (lib+"); write_hex_fd(fd, lr - g_lib_base); write_str_fd(fd, ")");
        }
        write_str_fd(fd, "\n");
        uint64_t fp = uc ? (uint64_t)uc->uc_mcontext.regs[29] : 0;
        for (int f = 0; f < 10 && fp >= 0x10000 && (fp & 7u) == 0; ++f) {
            uint64_t next_fp = ((uint64_t*)fp)[0];
            uint64_t f_lr    = ((uint64_t*)fp)[1];
            write_str_fd(fd, "  #"); write_hex_fd(fd, (uint64_t)f);
            write_str_fd(fd, " lr="); write_hex_fd(fd, f_lr);
            if (g_lib_base && f_lr >= g_lib_base && f_lr < g_lib_end) {
                write_str_fd(fd, " (lib+"); write_hex_fd(fd, f_lr - g_lib_base); write_str_fd(fd, ")");
            }
            write_str_fd(fd, "\n");
            if (next_fp <= fp || next_fp - fp > 0x100000) break;
            fp = next_fp;
        }
        close(fd);
    }

    if (sig > 0 && sig < 32) {
        sigaction(sig, &g_prev_sa[sig], nullptr);
        raise(sig);
    }
    _exit(128 + sig);
}

static void install_crash_handler() {
    struct sigaction sa{};
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    int sigs[] = { SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE };
    for (int s : sigs) sigaction(s, &sa, &g_prev_sa[s]);
}

// ============================================================================
// JNI bridge called by a8pp_native_ui.h when tapping a value box
// ============================================================================
void jni_show_number_prompt(uint64_t session_id, int param_id, const char* title, int64_t cur_val, const char* hint) {
    if (!g_jvm || !g_hook_cls || !g_mid_show_prompt) return;
    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_jvm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return;
        attached = true;
    }
    jstring jTitle = env->NewStringUTF(title ? title : "Input");
    jstring jHint  = env->NewStringUTF(hint ? hint : "");
    env->CallStaticVoidMethod(g_hook_cls, g_mid_show_prompt,
                              (jlong)session_id, (jint)param_id, jTitle, (jlong)cur_val, jHint);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (jTitle) env->DeleteLocalRef(jTitle);
    if (jHint)  env->DeleteLocalRef(jHint);
    if (attached) g_jvm->DetachCurrentThread();
}

void jni_on_popup_config_changed(int32_t racers, int32_t laps, int32_t elim_ms, int32_t knockdown, int32_t traffic, int32_t no_ai_bikes) {
    if (!g_jvm || !g_hook_cls || !g_mid_popup_cfg_changed) return;
    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_jvm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return;
        attached = true;
    }
    env->CallStaticVoidMethod(g_hook_cls, g_mid_popup_cfg_changed,
                              (jint)racers, (jint)laps, (jint)elim_ms,
                              (jint)knockdown, (jint)traffic, (jint)no_ai_bikes);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (attached) g_jvm->DetachCurrentThread();
}

void jni_on_freecam_state_changed(bool freecam_enabled, bool time_frozen) {
    if (!g_jvm || !g_hook_cls || !g_mid_freecam_state_changed) return;
    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_jvm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return;
        attached = true;
    }
    env->CallStaticVoidMethod(g_hook_cls, g_mid_freecam_state_changed,
                              freecam_enabled ? JNI_TRUE : JNI_FALSE,
                              time_frozen ? JNI_TRUE : JNI_FALSE);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (attached) g_jvm->DetachCurrentThread();
}

// ============================================================================
// Shared Race / EventDef Config Applier (used by BOTH Race ctor & Loading Screen!)
// ============================================================================
static void apply_race_config(void* race_obj, const RaceTweaksConfig& cfg, bool is_loading_screen = false) {
    if (!race_obj) return;
    auto* p = static_cast<uint8_t*>(race_obj);
    int32_t mode = *(int32_t*)(p + 0x20);

    if (cfg.racers > 0) {
        if (mode == 2 && !is_loading_screen) {
            // Knockdown / Takedown: strictly 1 Player + 1 Predator Rival (or solo if racers==1).
            // All extra cars become red-dot respawning target/victim cars in GameModeTakedownSP!
            *(int32_t*)(p + 0x3c) = (cfg.racers <= 1) ? 1 : 2;
        } else if (cfg.racers > 16 && !g_large_race_safe) {
            LOGW("Refusing large racer count (%d): essential engine hooks incomplete", cfg.racers);
        } else {
            *(int32_t*)(p + 0x3c) = cfg.racers;
        }
    }

    if (cfg.traffic > 0) {
        *(uint8_t*)(p + 0x43) = 1; // Race::m_trafficEnabled (0x625730) — Quick Race defaults to 0!
    }

    switch (mode) {
        case 0: // Normal / Classic
        case 3: // Lap-based
        case 5: // Infection
        case 6:
        case 7:
        case 8:
        case 9:
            if (cfg.laps > 0) *(int32_t*)(p + 0x28) = cfg.laps;
            break;
        case 1: // Elimination (p1=+0x28 initial delay, p2=+0x2C interval sec; exact ms handled by hook_GetElimIntMs)
            if (cfg.elim_ms > 0) {
                int32_t disp_sec = (int32_t)(((int64_t)cfg.elim_ms + 500LL) / 1000LL);
                if (disp_sec < 1) disp_sec = 1;
                *(int32_t*)(p + 0x2c) = disp_sec;
            }
            break;
        case 2: // Knockdown target only. +0x2C is native match duration.
            if (cfg.knockdown > 0) *(int32_t*)(p + 0x28) = cfg.knockdown;
            break;
        default: // Mode 4 (Drift) & special modes: preserve native mode fields
            break;
    }
}

// ============================================================================
// Hook 1: Post-A8++ Race Construction Override at 0x00CC8028 (`bl 0x624078`)
// ============================================================================
using FnRaceCtor = void*(*)(void* dest, void* event_src, void* launch_desc);
static FnRaceCtor orig_RaceCtor = nullptr;

static void* hook_RaceCtorCall(void* dest, void* event_src, void* launch_desc) {
    void* ret = orig_RaceCtor(dest, event_src, launch_desc);
    if (dest) {
        auto* p = static_cast<uint8_t*>(dest);
        uint32_t launch_type = *(uint32_t*)(p + 0xdc);
        if (launch_type == 4) { // Quick Race launch
            RaceTweaksConfig snap = cfg_snapshot();
            uint8_t orig_traf = *(uint8_t*)(p + 0x43);
            int32_t mode = *(int32_t*)(p + 0x20);
            apply_race_config(dest, snap, false);
            RaceTweaksConfig effective = snap;
            effective.racers = *(int32_t*)(p + 0x3c);
            int32_t tkd_victims = -1;
            if (mode == 2 && snap.racers > 0) {
                tkd_victims = (snap.racers <= 2) ? 0 : (snap.racers - 2);
            }
            a8eng::on_quickrace_launched(effective, mode, tkd_victims);
            uint8_t* gfx = *(uint8_t**)(g_lib_base + a8eng::OFF_GLOBAL_GFX_SETTINGS);
            uint8_t gfx_traf = gfx ? gfx[0x2b1] : 0xff;
            LOGI("QuickRace constructed: mode=%d p1=%d p2=%d racers=%d tkdVictims=%d traf=%u->%u(gfx=%u) launch=%u (cfg: R=%d L=%d E=%dms KD=%d T=%d)",
                 mode, *(int32_t*)(p + 0x28), *(int32_t*)(p + 0x2c),
                 *(int32_t*)(p + 0x3c), tkd_victims, (unsigned)orig_traf, (unsigned)*(uint8_t*)(p + 0x43),
                 (unsigned)gfx_traf, launch_type,
                 snap.racers, snap.laps, snap.elim_ms, snap.knockdown, snap.traffic);
        } else if (!a8cheat::is_launch_type_offline_sp(launch_type)) {
            LOGI("Online/Multiplayer race constructed (launch=%u) -> single-player cheats locked", launch_type);
        }
    }
    return ret;
}

// ============================================================================
// Hook 1b: Loading Screen Override (0x03054920 -> bl 0x305485c in GS_RaceEventLoading!)
// ============================================================================
using FnLoadingA8ppOverride = void(*)(void* screen);
static FnLoadingA8ppOverride orig_LoadingA8ppOverride = nullptr;

static void hook_LoadingA8ppOverride(void* screen) {
    orig_LoadingA8ppOverride(screen);
    if (screen) {
        uint32_t launch_type = *(uint32_t*)((char*)screen + 0x96c);
        if (launch_type == 4) { // Quick Race loading screen!
            RaceTweaksConfig snap = cfg_snapshot();
            void* evt_copy = (char*)screen + 0x890;
            apply_race_config(evt_copy, snap, true);
            LOGI("GS_RaceEventLoading synced: mode=%d p1=%d p2=%d racers=%d",
                 *(int32_t*)((char*)evt_copy + 0x20), *(int32_t*)((char*)evt_copy + 0x28),
                 *(int32_t*)((char*)evt_copy + 0x2c), *(int32_t*)((char*)evt_copy + 0x3c));
        }
    }
}

using FnEventDefCopy = void(*)(void* dst_evt, void* src_evt);
static FnEventDefCopy orig_LoadingCopyEvent = nullptr;

static void hook_LoadingCopyEvent(void* dst_evt, void* src_evt) {
    orig_LoadingCopyEvent(dst_evt, src_evt);
    if (dst_evt) {
        uint32_t launch_type = *(uint32_t*)((char*)dst_evt + 0xdc);
        if (launch_type == 4) {
            RaceTweaksConfig snap = cfg_snapshot();
            apply_race_config(dst_evt, snap, true);
            LOGI("Secondary LoadingScreen synced: mode=%d p1=%d p2=%d racers=%d",
                 *(int32_t*)((char*)dst_evt + 0x20), *(int32_t*)((char*)dst_evt + 0x28),
                 *(int32_t*)((char*)dst_evt + 0x2c), *(int32_t*)((char*)dst_evt + 0x3c));
        }
    }
}

// ============================================================================
// Hook 2: Track::GetGridSpot (0x005560C8) -> safe modulo wrap for unlimited racers
// ============================================================================
static void* hook_GetGridSpot(void* grid_mgr, uint32_t idx) {
    uintptr_t begin = *(uintptr_t*)((char*)grid_mgr + 0x18);
    uintptr_t end   = *(uintptr_t*)((char*)grid_mgr + 0x20);
    if (!begin || end <= begin) return nullptr;
    size_t count = (end - begin) / sizeof(void*);
    if (count == 0) return nullptr;
    void** arr = (void**)begin;
    return arr[idx % count];
}

// ============================================================================
// Hook 2b: RaceSetupSP grid_spots vector resize (0x00AFFEC4 -> bl 0xB01464)
// ============================================================================
using FnGridVecResize = void(*)(void* vec, size_t new_count);
static FnGridVecResize orig_GridVecResize = nullptr;

static void hook_GridVecResize(void* vec, size_t new_count) {
    uintptr_t beg = vec ? *(uintptr_t*)((char*)vec + 0x00) : 0;
    uintptr_t end = vec ? *(uintptr_t*)((char*)vec + 0x08) : 0;
    size_t orig_n = (beg && end > beg) ? ((end - beg) / sizeof(void*)) : 0;
    a8eng::g_native_grid_spots = orig_n < 8 ? 8 : orig_n > 16 ? 16 : (int)orig_n;
    orig_GridVecResize(vec, new_count);

    if (vec && new_count > orig_n && orig_n > 0) {
        void** arr = *(void***)((char*)vec + 0x00);
        if (arr) {
            for (size_t i = orig_n; i < new_count; ++i) {
                arr[i] = arr[i % orig_n];
            }
            LOGI("RaceSetupSP grid_spots expanded %zu -> %zu (cycled valid spots, zero nulls)", orig_n, new_count);
        }
    }
}

// ============================================================================
// Hook 3: GS_QuickRace Vtable-Specific Lifecycle & UI Hooks
// ============================================================================
using FnQRVoid = void(*)(void* screen);
static FnQRVoid orig_QRSetupUI    = nullptr;
static FnQRVoid orig_QRUpdate     = nullptr;
static FnQRVoid orig_QRExit       = nullptr;
static FnQRVoid orig_QRDtor       = nullptr;
static FnQRVoid orig_QRBack       = nullptr;
static FnQRVoid orig_QROnSelect   = nullptr;

static void hook_QRSetupUI(void* screen) {
    orig_QRSetupUI(screen);
    a8ui::attach_to_quickrace(screen);
}

static void hook_QRUpdate(void* screen) {
    a8ui::tick_update(screen);
    if (orig_QRUpdate) orig_QRUpdate(screen);
}

static void hook_QRExit(void* screen) {
    a8ui::cleanup_quickrace(screen);
    if (orig_QRExit) orig_QRExit(screen);
}

static void hook_QRDtor(void* screen) {
    a8ui::cleanup_quickrace(screen);
    if (orig_QRDtor) orig_QRDtor(screen);
}

static void hook_QRBack(void* screen) {
    if (screen == a8ui::g_qr_screen && a8ui::is_popup_open()) {
        a8ui::request_popup_close();
        return;
    }
    if (orig_QRBack) orig_QRBack(screen);
}

static void hook_QROnSelect(void* screen) {
    if (screen == a8ui::g_qr_screen && a8ui::is_popup_open()) {
        UI_LOGI("Secondary guard blocked OnSelectClicked while popup open");
        return;
    }
    a8eng::g_quickrace_select = a8eng::mono_us();
    if (orig_QROnSelect) orig_QROnSelect(screen);
}

// ============================================================================
// Find libmyAndroid.so mapped range & install all hooks atomically
// ============================================================================
struct LibRange { uintptr_t base; uintptr_t end; };

static int phdr_cb(struct dl_phdr_info* info, size_t, void* data) {
    if (info->dlpi_name && strstr(info->dlpi_name, "libmyAndroid.so")) {
        auto* r = (LibRange*)data;
        r->base = (uintptr_t)info->dlpi_addr;
        uintptr_t max_end = r->base;
        for (int i = 0; i < info->dlpi_phnum; ++i) {
            if (info->dlpi_phdr[i].p_type == PT_LOAD) {
                uintptr_t seg_end = r->base + info->dlpi_phdr[i].p_vaddr + info->dlpi_phdr[i].p_memsz;
                if (seg_end > max_end) max_end = seg_end;
            }
        }
        r->end = max_end;
        return 1;
    }
    return 0;
}

static LibRange find_libmyandroid_range() {
    LibRange r{0, 0};
    dl_iterate_phdr(phdr_cb, &r);
    return r;
}

static void try_install_hooks() {
    pthread_mutex_lock(&g_hook_mu);
    if (g_hooks_installed) {
        pthread_mutex_unlock(&g_hook_mu);
        return;
    }

    LibRange r = find_libmyandroid_range();
    if (!r.base) {
        pthread_mutex_unlock(&g_hook_mu);
        return;
    }

    g_lib_base   = r.base;
    g_lib_end    = r.end;
    a8ui::g_base = r.base;
    a8fc::g_base = r.base;
    LOGI("Found libmyAndroid.so @ %p..%p! Installing verified v2 hooks...", (void*)r.base, (void*)r.end);

    cfg_load();
    RaceTweaksConfig c = cfg_snapshot();
    EngineConfig ec = ecfg_snapshot();
    LOGI("Loaded config: racers=%d laps=%d elim_ms=%d kd=%d traffic=%d | engine: maxVis=%d far=%dm rail=[%d..%dm] phys=%d",
         c.racers, c.laps, c.elim_ms, c.knockdown, c.traffic,
         ec.max_vis_cars, ec.far_horizon_m, ec.rail_min_vis_m, ec.rail_max_vis_m, ec.max_phys_cars);

    // Core race & loading screen hooks
    bool okCtor    = a8hook::install_short_call((void*)(r.base + OFF_RACE_CTOR_CALLSITE),
                                                (void*)hook_RaceCtorCall, (void**)&orig_RaceCtor);
    bool okLoad1   = a8hook::install_short_call((void*)(r.base + OFF_LOADING_A8PP_CALLSITE),
                                                (void*)hook_LoadingA8ppOverride, (void**)&orig_LoadingA8ppOverride);
    bool okLoad2   = a8hook::install_short_call((void*)(r.base + OFF_LOADING_COPY_CALLSITE),
                                                (void*)hook_LoadingCopyEvent, (void**)&orig_LoadingCopyEvent);
    bool okGrid    = a8hook::install_short_replace((void*)(r.base + OFF_TRACK_GET_GRIDSPOT),
                                                   (void*)hook_GetGridSpot);
    bool okGridVec = a8hook::install_short_call((void*)(r.base + OFF_GRID_VEC_RESIZE_CALL),
                                                (void*)hook_GridVecResize, (void**)&orig_GridVecResize);

    // Flying HUD > 32 & 1024+ Engine hooks
    a8hud::g_hud_car_visible = a8eng::hud_car_visible;
    a8hud::g_hud_sync_pose   = a8eng::hud_sync_marker_pose;
    a8hud::g_large_race = a8eng::is_large_race;
    bool okHud = a8hud::install_all(r.base);
    a8eng::EngineHookStatus eng = a8eng::install_all(r.base);
    a8cheat::CheatHookStatus cht = a8cheat::install_all(r.base);
    a8fc::g_on_state_changed = jni_on_freecam_state_changed;
    a8fc::FreeCamHookStatus fch = a8fc::install_hooks(r.base);
    bool board = a8board::install_all(r.base);
    LOGI("Scoped leaderboard installed=%d", (int)board);
    g_large_race_safe = eng.pool && okHud && eng.aiNames && eng.createAI && okGrid && okGridVec &&
                        eng.aiUpdate && eng.scheduler && eng.railHook && eng.railStub && eng.setup &&
                        eng.remRacer && eng.shutdown && eng.addInt && eng.remInt && eng.guard;

    // QR-specific vtable hooks
    uintptr_t qr_vt = r.base + OFF_GS_QUICKRACE_VTABLE;
    bool okSetup  = a8hook::patch_vtable_slot(qr_vt, 0xB8,  (void*)hook_QRSetupUI,  (void**)&orig_QRSetupUI);
    bool okUpd    = a8hook::patch_vtable_slot(qr_vt, 0x70,  (void*)hook_QRUpdate,   (void**)&orig_QRUpdate);
    bool okExit   = a8hook::patch_vtable_slot(qr_vt, 0xC0,  (void*)hook_QRExit,     (void**)&orig_QRExit);
    bool okDtor   = a8hook::patch_vtable_slot(qr_vt, 0x30,  (void*)hook_QRDtor,     (void**)&orig_QRDtor);
    bool okBack   = a8hook::patch_vtable_slot(qr_vt, 0x1E0, (void*)hook_QRBack,     (void**)&orig_QRBack);
    bool okSel    = a8hook::patch_vtable_slot(qr_vt, 0x228, (void*)hook_QROnSelect, (void**)&orig_QROnSelect);

    // ButtonWidget+0xB0 touch hook for native UP->CANCEL Select long-press
    bool okTouch  = a8hook::patch_vtable_slot(r.base + OFF_BUTTON_WIDGET_VTABLE, 0xB0,
                                              (void*)a8ui::hook_ButtonTouch, (void**)&a8ui::orig_ButtonTouch);

    g_hooks_installed = true;
    LOGI("Hooks ready: ctor=%d load1=%d load2=%d grid=%d gridVec=%d hud=%d largeSafe=%d board=%d pools=%d | QR: setup=%d upd=%d exit=%d dtor=%d back=%d sel=%d touch=%d",
         (int)okCtor, (int)okLoad1, (int)okLoad2, (int)okGrid, (int)okGridVec, (int)okHud, (int)g_large_race_safe,
         (int)board, a8hook::g_near_pool_count,
         (int)okSetup, (int)okUpd, (int)okExit, (int)okDtor, (int)okBack, (int)okSel, (int)okTouch);
    {
        char init_path[sizeof(g_cfg_path)];
        pthread_mutex_lock(&g_cfg_mu);
        snprintf(init_path, sizeof(init_path), "%s", g_cfg_path);
        pthread_mutex_unlock(&g_cfg_mu);
        char* leaf = strrchr(init_path, '/');
        if (leaf && size_t(init_path + sizeof(init_path) - leaf) >= sizeof("/a8pp_init.log")) {
            strcpy(leaf, "/a8pp_init.log");
            if (FILE* f = fopen(init_path, "w")) {
                fprintf(f, "lib=%p..%p pools=%d cfg(R=%d L=%d E=%d KD=%d T=%d) eng(vis=%d far=%d rail=%d..%d phys=%d)\n",
                        (void*)r.base, (void*)r.end, a8hook::g_near_pool_count,
                        c.racers, c.laps, c.elim_ms, c.knockdown, c.traffic,
                        ec.max_vis_cars, ec.far_horizon_m, ec.rail_min_vis_m, ec.rail_max_vis_m, ec.max_phys_cars);
                fprintf(f, "core: ctor=%d load1=%d load2=%d grid=%d gridVec=%d hud=%d board=%d largeSafe=%d\n",
                        (int)okCtor, (int)okLoad1, (int)okLoad2, (int)okGrid, (int)okGridVec,
                        (int)okHud, (int)board, (int)g_large_race_safe);
                fprintf(f, "eng: pool=%d aiNames=%d createAI=%d shutdown=%d remRacer=%d addInt=%d remInt=%d "
                           "pFin=%d hudText=%d aiUpd=%d rail=%d/%d sched=%d frust=%d vis=%d/%d/%d "
                           "wheels=%d setup=%d guard=%d bike=%d dir=%d elim=%d traffic=%d hudFix=%d blink=%d\n",
                        (int)eng.pool, (int)eng.aiNames, (int)eng.createAI, (int)eng.shutdown, (int)eng.remRacer,
                        (int)eng.addInt, (int)eng.remInt, (int)eng.pFin, (int)eng.hudText, (int)eng.aiUpdate,
                        (int)eng.railHook, (int)eng.railStub, (int)eng.scheduler, (int)eng.frustum,
                        (int)eng.carRender, (int)eng.carLod, (int)eng.carXform, (int)eng.wheels, (int)eng.setup,
                        (int)eng.guard, (int)eng.bike, (int)eng.dirThrot, (int)eng.elimMs, (int)eng.traffic,
                        (int)eng.hudFix, (int)eng.blinkCap);
                fprintf(f, "freecam: all=%d pause=%d appSusp=%d top=%d gui=%d stunt=%d frust=%d pvs=%d visZ=%d cull=%d lod=%d pfx=%d oil=%d lut=%d wrkFx=%d\n", (int)fch.allHud, (int)fch.hudPause, (int)fch.appSusp, (int)fch.topHud, (int)fch.guiHud, (int)fch.stuntHud, (int)fch.frustum, (int)fch.pvsUpd, (int)fch.visZone, (int)fch.sceneCull, (int)fch.modelLod, (int)fch.postFx, (int)fch.screenOil, (int)fch.lutLayer, (int)fch.wreckFx);
                fprintf(f, "cheat: wreck=%d td=%d col=%d nitro=%d nTrq=%d wheel=%d spd=%d grav=%d skipCin=%d skipCd=%d\n",
                        (int)cht.setWrecked, (int)cht.applyTakedown, (int)cht.onCollision,
                        (int)cht.nitroUpdate, (int)cht.nitroTorque, (int)cht.wheelForces,
                        (int)cht.clampSpeed, (int)cht.gravity, (int)cht.skipCin, (int)cht.skipCd);
                fprintf(f, "qr: setup=%d upd=%d exit=%d dtor=%d back=%d sel=%d touch=%d\n",
                        (int)okSetup, (int)okUpd, (int)okExit, (int)okDtor, (int)okBack, (int)okSel, (int)okTouch);
                fclose(f);
            }
        }
    }
    pthread_mutex_unlock(&g_hook_mu);
}

static void* watcher_thread(void*) {
    for (int i = 0; i < 15000; ++i) {
        pthread_mutex_lock(&g_hook_mu);
        bool done = g_hooks_installed;
        pthread_mutex_unlock(&g_hook_mu);
        if (done) break;
        try_install_hooks();
        usleep(200000);
    }
    return nullptr;
}

// ============================================================================
// JNI Entrypoints
// ============================================================================
extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    g_jvm = vm;
    install_crash_handler();
    LOGI("liba8pp_racetweaks.so JNI_OnLoad (arm64-v8a v2)");
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeInit(JNIEnv* env, jclass cls, jstring jCfgDir) {
    if (!g_hook_cls && cls) {
        g_hook_cls = (jclass)env->NewGlobalRef(cls);
        g_mid_show_prompt = env->GetStaticMethodID(
            g_hook_cls, "showNumberPrompt", "(JILjava/lang/String;JLjava/lang/String;)V");
        g_mid_popup_cfg_changed = env->GetStaticMethodID(
            g_hook_cls, "onPopupConfigChanged", "(IIIIII)V");
        g_mid_freecam_state_changed = env->GetStaticMethodID(
            g_hook_cls, "onNativeFreeCamStateChanged", "(ZZ)V");
    }
    if (jCfgDir) {
        const char* s = env->GetStringUTFChars(jCfgDir, nullptr);
        if (s) {
            cfg_set_dir(s);
            env->ReleaseStringUTFChars(jCfgDir, s);
        }
    }
    cfg_load();
    try_install_hooks();
    pthread_mutex_lock(&g_hook_mu);
    bool done = g_hooks_installed;
    pthread_mutex_unlock(&g_hook_mu);
    if (!done) {
        pthread_t th;
        pthread_create(&th, nullptr, watcher_thread, nullptr);
        pthread_detach(th);
    }
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetConfigDir(JNIEnv* env, jclass, jstring jCfgDir) {
    if (jCfgDir) {
        const char* s = env->GetStringUTFChars(jCfgDir, nullptr);
        if (s) {
            cfg_set_dir(s);
            env->ReleaseStringUTFChars(jCfgDir, s);
            cfg_load();
        }
    }
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeApplyEngineConfig(JNIEnv* env, jclass, jintArray jValues) {
    if (!jValues) return;
    jsize len = env->GetArrayLength(jValues);
    if (len <= 0) return;
    jint* ptr = env->GetIntArrayElements(jValues, nullptr);
    if (ptr) {
        ecfg_apply_array(ptr, (int)len);
        env->ReleaseIntArrayElements(jValues, ptr, JNI_ABORT);
        a8eng::on_engine_config_updated();
    }
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeApplyRaceConfig(
    JNIEnv*, jclass, jlong guiTs, jint racers, jint laps, jint elimMs, jint knockdown, jint traffic) {
    cfg_apply_from_gui((int64_t)guiTs, (int32_t)racers, (int32_t)laps,
                       (int32_t)elimMs, (int32_t)knockdown, (int32_t)traffic);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeOnLibraryLoaded(JNIEnv*, jclass) {
    try_install_hooks();
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeOnNumberEntered(JNIEnv*, jclass, jlong sessionId, jint paramId, jlong val) {
    a8ui::queue_number_from_java((uint64_t)sessionId, (int)paramId, (int64_t)val);
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsPopupOpen(JNIEnv*, jclass) {
    return a8ui::is_popup_open() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeRequestClosePopup(JNIEnv*, jclass) {
    a8ui::request_popup_close();
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeApplyEngineConfigAndSave(JNIEnv* env, jclass, jintArray jValues) {
    if (!jValues) return;
    jsize len = env->GetArrayLength(jValues);
    if (len <= 0) return;
    jint* ptr = env->GetIntArrayElements(jValues, nullptr);
    if (ptr) {
        ecfg_apply_array(ptr, (int)len);
        env->ReleaseIntArrayElements(jValues, ptr, JNI_ABORT);
        ecfg_save();
        a8eng::on_engine_config_updated();
    }
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetTimeFrozen(JNIEnv*, jclass, jboolean frozen) {
    a8fc::set_time_frozen(frozen == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetStealthHideHud(JNIEnv*, jclass, jboolean hidden) {
    a8fc::set_stealth_hide_hud(hidden == JNI_TRUE);
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsTimeFrozen(JNIEnv*, jclass) {
    return a8fc::is_time_frozen() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetFreeCamEnabled(JNIEnv*, jclass, jboolean enabled) {
    a8fc::set_freecam_enabled(enabled == JNI_TRUE);
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsFreeCamEnabled(JNIEnv*, jclass) {
    return a8fc::is_freecam_enabled() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetFreeCamMove(JNIEnv*, jclass, jfloat fwd, jfloat right, jfloat up) {
    a8fc::set_freecam_move(fwd, right, up);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeAddFreeCamLook(JNIEnv*, jclass, jfloat dyaw, jfloat dpitch) {
    a8fc::add_freecam_look(dyaw, dpitch);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetFreeCamSpeed(JNIEnv*, jclass, jfloat speedMps) {
    a8fc::set_freecam_speed(speedMps);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetRangePreview(JNIEnv*, jclass, jint paramIndex, jboolean dragging) {
    a8range::set_preview((int)paramIndex, dragging == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeSetUiLang(JNIEnv*, jclass, jboolean isEn) {
    a8ui::set_ui_lang(isEn == JNI_TRUE);
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsInRace(JNIEnv*, jclass) {
    return a8fc::is_in_race_scene() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsGamePaused(JNIEnv*, jclass) {
    return a8fc::is_game_paused() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_a8pp_racetweaks_RaceTweaksHook_nativeIsSinglePlayerAllowed(JNIEnv*, jclass) {
    return a8cheat::is_singleplayer_allowed() ? JNI_TRUE : JNI_FALSE;
}

} // extern "C"
