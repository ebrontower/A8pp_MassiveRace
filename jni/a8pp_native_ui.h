#pragma once
// 100% Native Asphalt 8 `gin` modal Race Tweaks panel in GS_QuickRace.
// Triggered ONLY by long-pressing bottom-right `select_button` (>= 450ms); Quick Race UI stays 100% vanilla.
// Built strictly on verified ARM64 vtable slots, GuiMgr+0x9E8 virtual display sizing,
// detached GuiMgr::PushWidget modal isolation, and native CANCEL touch conversion.

#include <android/log.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "arm64_hook.h"
#include "a8pp_config.h"

#define UI_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_UI", __VA_ARGS__)
#define UI_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_UI", __VA_ARGS__)
#define UI_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "A8PP_UI", __VA_ARGS__)

// Implemented in a8pp_racetweaks.cpp (JNI bridge to RaceTweaksHook)
extern void jni_show_number_prompt(uint64_t session_id, int param_id, const char* title, int64_t cur_val, const char* hint);
extern void jni_on_popup_config_changed(int32_t racers, int32_t laps, int32_t elim_ms, int32_t knockdown, int32_t traffic, int32_t no_ai_bikes);

namespace a8ui {

// Verified libmyAndroid.so (A8++ arm64-v8a) offsets
static constexpr uint64_t OFF_GUIMGR_PTR          = 0x028e3230;
static constexpr uint64_t OFF_GUIMGR_GET_LOADER   = 0x01a13870;
static constexpr uint64_t OFF_GUIMGR_GET_SIZE     = 0x019fc4b8; // returns const Vec2f* (&guiMgr+0x9E8)
static constexpr uint64_t OFF_GUIMGR_PUSH_WIDGET  = 0x01a131f4;
static constexpr uint64_t OFF_GUIMGR_POP_WIDGET   = 0x01a13240;
static constexpr uint64_t OFF_GUILOADER_LOAD      = 0x01a0e978;
static constexpr uint64_t OFF_GUIREQ_SET_PATH     = 0x00477d24;
static constexpr uint64_t OFF_GUIREQ_DESTROY_VEC  = 0x00436188;
static constexpr uint64_t OFF_JET_STRING_CTOR     = 0x01ba97c4;
static constexpr uint64_t OFF_JET_STRING_ASSIGN   = 0x004596f0;
static constexpr uint64_t OFF_BTN_CONNECT_CLICK   = 0x00cd2dcc;
static constexpr uint64_t OFF_CBTN_CONNECT_CLICK  = 0x00daa530;
static constexpr uint64_t OFF_MENUSTATE_TRACK_CN  = 0x00e5ac3c;
static constexpr uint64_t OFF_GS_QUICKRACE_VT     = 0x02812b30;
static constexpr uint64_t OFF_BUTTON_WIDGET_VT    = 0x0287d5b8;
static constexpr uint64_t OFF_RTTI_BUTTON_WIDGET  = 0x028e51c0;
static constexpr uint64_t OFF_RTTI_COMPOUND_BTN   = 0x028e89c8;

// Verified Widget / WidgetContainer / LabelWidget / ButtonWidget vtable slots
static constexpr uint64_t VT_RTTI_IS_OF_TYPE      = 0x000;
static constexpr uint64_t VT_WIDGET_SET_VISIBLE   = 0x030;
static constexpr uint64_t VT_WIDGET_SET_POS       = 0x038;
static constexpr uint64_t VT_WIDGET_SET_SIZE      = 0x058;
static constexpr uint64_t VT_WIDGET_SET_MIN_SIZE  = 0x060;
static constexpr uint64_t VT_WIDGET_SET_MAX_SIZE  = 0x068;
static constexpr uint64_t VT_WIDGET_SET_STRETCH   = 0x078;
static constexpr uint64_t VT_WIDGET_SET_NAME      = 0x0a0;
static constexpr uint64_t VT_WIDGET_UPDATE        = 0x0d0;
static constexpr uint64_t VT_WIDGET_SET_ENABLED   = 0x108;
static constexpr uint64_t VT_WIDGET_UPDATE_LAYOUT = 0x110;
static constexpr uint64_t VT_LABEL_SET_TEXT       = 0x168;
static constexpr uint64_t VT_WC_GET_CHILD_COUNT   = 0x190;
static constexpr uint64_t VT_WC_GET_CHILD         = 0x198;
static constexpr uint64_t VT_WC_FIND_WIDGET       = 0x1b8;
static constexpr uint64_t VT_WC_ADD_CHILD         = 0x1c0;
static constexpr uint64_t VT_WC_REMOVE_CHILD      = 0x1d0;
static constexpr uint64_t VT_WC_REMOVE_ALL        = 0x1e0;
static constexpr uint64_t VT_CBTN_SET_TEXT        = 0x240;
static constexpr uint64_t OFF_BTN_SIGNAL          = 0x4d8;
static constexpr uint64_t OFF_CBTN_SIGNAL         = 0x290;

struct Vec2f { float x, y; };

struct SharedPtr {
    void* px;
    void* pn;
};

struct JetString {
    void* data;
};

struct GuiLoadReq {
    uint8_t  path_vec[0x18];
    JetString path_jstr;
    uint32_t flags;
    uint32_t pad0;
    uint64_t pad1;
    uint8_t  pad2;
    uint8_t  pad3[7];
};

struct BindSlot {
    void (*fn)(void*);
    uint64_t zero;
    void* arg;
};

struct BindSlot2 {
    void (*fn)(void*, uint64_t);
    uint64_t zero;
    void* arg0;
    uint64_t arg1;
};

static uintptr_t g_base = 0;

static inline void sp_addref(const SharedPtr& sp) {
    if (sp.pn) {
        int32_t* use_cnt = (int32_t*)((char*)sp.pn + 8);
        __atomic_add_fetch(use_cnt, 1, __ATOMIC_RELAXED);
    }
}

static inline SharedPtr sp_copy(const SharedPtr& src) {
    sp_addref(src);
    return src;
}

static inline void sp_release(SharedPtr& sp) {
    if (!sp.pn) { sp.px = nullptr; return; }
    int32_t* use_cnt = (int32_t*)((char*)sp.pn + 8);
    if (__atomic_sub_fetch(use_cnt, 1, __ATOMIC_ACQ_REL) == 0) {
        void** vt = *(void***)sp.pn;
        ((void(*)(void*))vt[2])(sp.pn); // dispose() (+0x10)
        int32_t* weak_cnt = (int32_t*)((char*)sp.pn + 12);
        if (__atomic_sub_fetch(weak_cnt, 1, __ATOMIC_ACQ_REL) == 0) {
            ((void(*)(void*))vt[3])(sp.pn); // destroy() (+0x18)
        }
    }
    sp.px = nullptr;
    sp.pn = nullptr;
}

static inline void weak_release(SharedPtr& sp) {
    if (!sp.pn) { sp.px = nullptr; return; }
    int32_t* weak_cnt = (int32_t*)((char*)sp.pn + 12);
    if (__atomic_sub_fetch(weak_cnt, 1, __ATOMIC_ACQ_REL) == 0) {
        void** vt = *(void***)sp.pn;
        ((void(*)(void*))vt[3])(sp.pn); // destroy() (+0x18)
    }
    sp.px = nullptr;
    sp.pn = nullptr;
}

static inline bool widget_is_of_type(void* w, uint64_t rtti_off) {
    if (!w) return false;
    void** vt = *(void***)w;
    return ((bool(*)(void*, void*))vt[VT_RTTI_IS_OF_TYPE / 8])(w, (void*)(g_base + rtti_off));
}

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

static inline SharedPtr load_bgin(const char* path) {
    SharedPtr out{nullptr, nullptr};
    void* guiMgr = *(void**)(g_base + OFF_GUIMGR_PTR);
    if (!guiMgr) return out;
    void* loader = ((void*(*)(void*))(g_base + OFF_GUIMGR_GET_LOADER))(guiMgr);
    if (!loader) return out;
    GuiLoadReq req{};
    req.flags = 8;
    ((void(*)(void*, const char*, uint32_t))(g_base + OFF_GUIREQ_SET_PATH))(&req, path, (uint32_t)strlen(path));
    a8pp_call_x8_2(g_base + OFF_GUILOADER_LOAD, &out, loader, &req);
    // Destroy temporary GuiLoadReq resources (matches 0xC407FC..0xC4083C)
    jstr_free(req.path_jstr);
    ((void(*)(void*))(g_base + OFF_GUIREQ_DESTROY_VEC))(&req);
    return out;
}

static inline SharedPtr find_widget(void* container, const char* name) {
    SharedPtr out{nullptr, nullptr};
    if (!container || !name) return out;
    JetString js;
    jstr_init(js, name);
    void** vt = *(void***)container;
    a8pp_call_x8_2((uint64_t)vt[VT_WC_FIND_WIDGET / 8], &out, container, &js);
    jstr_free(js);
    return out;
}

static inline Vec2f get_gui_screen_size(float* out_scale = nullptr) {
    void* guiMgr = *(void**)(g_base + OFF_GUIMGR_PTR);
    if (!guiMgr) return {0.0f, 0.0f};
    if (out_scale) *out_scale = *(float*)((char*)guiMgr + 0xcc);
    const Vec2f* sz = ((const Vec2f*(*)(void*))(g_base + OFF_GUIMGR_GET_SIZE))(guiMgr);
    return sz ? *sz : Vec2f{0.0f, 0.0f};
}

static inline void widget_set_visible(void* w, bool vis) {
    if (!w) return;
    void** vt = *(void***)w;
    ((void(*)(void*, bool))vt[VT_WIDGET_SET_VISIBLE / 8])(w, vis);
}

static inline void widget_set_enabled(void* w, bool en) {
    if (!w) return;
    void** vt = *(void***)w;
    ((void(*)(void*, bool))vt[VT_WIDGET_SET_ENABLED / 8])(w, en);
}

static inline void widget_set_pos(void* w, float x, float y) {
    if (!w) return;
    Vec2f p{x, y};
    void** vt = *(void***)w;
    ((void(*)(void*, const Vec2f*))vt[VT_WIDGET_SET_POS / 8])(w, &p);
}

static inline void widget_set_size(void* w, float sx, float sy) {
    if (!w) return;
    Vec2f sz{sx, sy};
    void** vt = *(void***)w;
    ((void(*)(void*, const Vec2f*))vt[VT_WIDGET_SET_SIZE / 8])(w, &sz);
}

static inline void widget_set_min_max_size(void* w, float minx, float miny, float maxx, float maxy) {
    if (!w) return;
    Vec2f mn{minx, miny};
    Vec2f mx{maxx, maxy};
    void** vt = *(void***)w;
    ((void(*)(void*, const Vec2f*))vt[VT_WIDGET_SET_MIN_SIZE / 8])(w, &mn);
    ((void(*)(void*, const Vec2f*))vt[VT_WIDGET_SET_MAX_SIZE / 8])(w, &mx);
}

static inline void widget_set_stretch(void* w, float f) {
    if (!w) return;
    void** vt = *(void***)w;
    ((void(*)(void*, float))vt[VT_WIDGET_SET_STRETCH / 8])(w, f);
}

static inline void widget_set_name(void* w, const char* name) {
    if (!w || !name) return;
    JetString js;
    jstr_init(js, name);
    void** vt = *(void***)w;
    ((void(*)(void*, const JetString*))vt[VT_WIDGET_SET_NAME / 8])(w, &js);
    jstr_free(js);
}

static inline void widget_update(void* w, uint32_t dt = 0) {
    if (!w) return;
    void** vt = *(void***)w;
    ((void(*)(void*, uint32_t))vt[VT_WIDGET_UPDATE / 8])(w, dt);
}

static inline void widget_update_layout(void* w, bool immediate = false) {
    if (!w) return;
    void** vt = *(void***)w;
    ((void(*)(void*, bool))vt[VT_WIDGET_UPDATE_LAYOUT / 8])(w, immediate);
}

static inline void label_set_text(void* w, const char* txt, uint32_t policy = 0) {
    if (!w) return;
    JetString js;
    jstr_init(js, txt);
    void** vt = *(void***)w;
    ((void(*)(void*, const JetString*, uint32_t))vt[VT_LABEL_SET_TEXT / 8])(w, &js, policy);
    jstr_free(js);
}

static inline uint32_t container_child_count(void* c) {
    if (!c) return 0;
    void** vt = *(void***)c;
    return ((uint32_t(*)(void*))vt[VT_WC_GET_CHILD_COUNT / 8])(c);
}

static inline SharedPtr container_get_child_copy(void* c, uint32_t idx) {
    if (!c || idx >= container_child_count(c)) return {nullptr, nullptr};
    void** vt = *(void***)c;
    SharedPtr* borrowed = ((SharedPtr*(*)(void*, uint32_t))vt[VT_WC_GET_CHILD / 8])(c, idx);
    if (!borrowed || !borrowed->px) return {nullptr, nullptr};
    return sp_copy(*borrowed);
}

static inline bool container_add_child(void* c, const SharedPtr& child) {
    if (!c || !child.px) return false;
    void** vt = *(void***)c;
    uint32_t res = ((uint32_t(*)(void*, const SharedPtr*))vt[VT_WC_ADD_CHILD / 8])(c, &child);
    return res != 0xFFFFFFFFu;
}

static inline void container_remove_child(void* c, const SharedPtr& child) {
    if (!c || !child.px) return;
    void** vt = *(void***)c;
    ((void(*)(void*, const SharedPtr*))vt[VT_WC_REMOVE_CHILD / 8])(c, &child);
}

static inline void container_remove_all(void* c) {
    if (!c) return;
    void** vt = *(void***)c;
    ((void(*)(void*))vt[VT_WC_REMOVE_ALL / 8])(c);
}

static inline void detach_from_parent(const SharedPtr& w) {
    if (!w.px) return;
    void* parent = *(void**)((char*)w.px + 0x58);
    if (parent) container_remove_child(parent, w);
}

static inline bool guimgr_is_top(void* widget_px) {
    if (!widget_px) return false;
    void* guiMgr = *(void**)(g_base + OFF_GUIMGR_PTR);
    if (!guiMgr) return false;
    uintptr_t beg = *(uintptr_t*)((char*)guiMgr + 0xe0);
    uintptr_t end = *(uintptr_t*)((char*)guiMgr + 0xe8);
    if (!beg || end <= beg) return false;
    SharedPtr* back = (SharedPtr*)(end - sizeof(SharedPtr));
    return back->px == widget_px;
}

static inline void guimgr_push_popup(const SharedPtr& popup) {
    if (!popup.px) return;
    void* guiMgr = *(void**)(g_base + OFF_GUIMGR_PTR);
    if (!guiMgr || guimgr_is_top(popup.px)) return;
    ((void(*)(void*, const SharedPtr*))(g_base + OFF_GUIMGR_PUSH_WIDGET))(guiMgr, &popup);
}

static inline void guimgr_pop_popup(void* widget_px) {
    if (!widget_px) return;
    void* guiMgr = *(void**)(g_base + OFF_GUIMGR_PTR);
    if (!guiMgr || !guimgr_is_top(widget_px)) return;
    ((void(*)(void*))(g_base + OFF_GUIMGR_POP_WIDGET))(guiMgr);
}

static void cbtn_cb_trampoline(void* fn_ptr, uint64_t arg) {
    if (fn_ptr) ((void(*)(void*))fn_ptr)((void*)arg);
}

static inline void connect_button_click(void* screen, void* btn, void (*cb)(void*), void* arg) {
    if (!screen || !btn || !cb) return;
    SharedPtr conn{nullptr, nullptr};
    if (widget_is_of_type(btn, OFF_RTTI_BUTTON_WIDGET)) {
        BindSlot slot{cb, 0, arg};
        a8pp_call_x8_2(g_base + OFF_BTN_CONNECT_CLICK, &conn, (char*)btn + OFF_BTN_SIGNAL, &slot);
        ((void(*)(void*, SharedPtr*))(g_base + OFF_MENUSTATE_TRACK_CN))(screen, &conn);
        weak_release(conn);
    } else if (widget_is_of_type(btn, OFF_RTTI_COMPOUND_BTN)) {
        BindSlot2 slot{cbtn_cb_trampoline, 0, (void*)cb, (uint64_t)(uintptr_t)arg};
        a8pp_call_x8_2(g_base + OFF_CBTN_CONNECT_CLICK, &conn, (char*)btn + OFF_CBTN_SIGNAL, &slot);
        ((void(*)(void*, SharedPtr*))(g_base + OFF_MENUSTATE_TRACK_CN))(screen, &conn);
        weak_release(conn);
    } else {
        UI_LOGW("connect_button_click: unsupported widget %p", btn);
    }
}

// ============================================================================
// Native A8 Quick Race Parameter Panel State
// ============================================================================
enum ParamId : int {
    PARAM_RACERS      = 0,
    PARAM_LAPS        = 1,
    PARAM_ELIM_SEC    = 2,
    PARAM_KNOCKDOWN   = 3,
    PARAM_TRAFFIC     = 4,
    PARAM_AI_VEH_TYPE = 5,
    PARAM_COUNT       = 6
};

static const char* PARAM_LABELS_EN[PARAM_COUNT] = {
    "RACERS",
    "LAPS",
    "ELIM SEC",
    "KNOCKDOWN",
    "TRAFFIC",
    "AI VEHICLES"
};

static const char* PARAM_LABELS_ZH[PARAM_COUNT] = {
    "参赛人数",
    "比赛圈数",
    "淘汰间隔",
    "撞毁目标",
    "交通车数",
    "AI车型"
};

static const char* PARAM_TITLES_EN[PARAM_COUNT] = {
    "Racers Count (Unrestricted)",
    "Laps Count (Unrestricted)",
    "Elimination Interval (Sec, e.g. 0.333)",
    "Knockdown Target Limit",
    "Traffic Flow (0 = Default)",
    "AI Vehicle Type"
};

static const char* PARAM_TITLES_ZH[PARAM_COUNT] = {
    "参赛车手总数（无上限）",
    "比赛圈数（无上限）",
    "淘汰赛间隔时间（秒，如 0.333）",
    "撞毁模式目标数",
    "交通车总数（0 = 默认）",
    "AI 使用车辆类型"
};

struct SelectGesture {
    void*    screen    = nullptr;
    uint32_t pointerId = 0;
    int64_t  downMs    = 0;
    bool     tracking  = false;
    bool     consumed  = false;
};

struct PendingNumber {
    bool     has_value = false;
    uint64_t session   = 0;
    int      param_id  = 0;
    int64_t  value     = 0;
};

static void*     g_qr_screen     = nullptr;
static void*     g_qr_root       = nullptr; // [screen + 0x268] screen_generic_event
static void*     g_bottom_bar    = nullptr; // [screen + 0x418] bottom_bar
static void*     g_select_btn    = nullptr; // [screen + 0x458] select_button
static SharedPtr g_popup_sp{nullptr, nullptr};
static void*     g_title_lbl             = nullptr;
static void*     g_reset_btn             = nullptr;
static void*     g_ok_btn                = nullptr;
static void*     g_name_lbls[PARAM_COUNT] = {};
static void*     g_val_btns[PARAM_COUNT]  = {};
static volatile int32_t g_ui_is_en       = 0;
static volatile bool g_popup_visible     = false;
static volatile bool g_req_open      = false;
static volatile bool g_req_close     = false;
static uint64_t  g_session_id    = 0;
static SelectGesture g_select_gesture;

static pthread_mutex_t g_mailbox_mu = PTHREAD_MUTEX_INITIALIZER;
static PendingNumber   g_pending_num;

static int64_t monotonic_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static int64_t wall_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static inline void set_ui_lang(bool is_en) {
    __atomic_store_n(&g_ui_is_en, is_en ? 1 : 0, __ATOMIC_RELEASE);
}

static inline bool ui_is_en() {
    return __atomic_load_n(&g_ui_is_en, __ATOMIC_ACQUIRE) != 0;
}

static void notify_java_cfg_sync() {
    RaceTweaksConfig c = cfg_snapshot();
    EngineConfig ec = ecfg_snapshot();
    jni_on_popup_config_changed(c.racers, c.laps, c.elim_ms, c.knockdown, c.traffic, ec.ai_vehicle_type);
}

static void format_param_val(int id, const RaceTweaksConfig& c, const EngineConfig& ec, bool en, char* buf, size_t cap) {
    const char* def_s = en ? "DEF" : "默认";
    switch (id) {
        case PARAM_RACERS:
            if (c.racers <= 0) snprintf(buf, cap, "%s", def_s);
            else snprintf(buf, cap, "%d", c.racers);
            break;
        case PARAM_LAPS:
            if (c.laps <= 0) snprintf(buf, cap, "%s", def_s);
            else snprintf(buf, cap, "%d", c.laps);
            break;
        case PARAM_ELIM_SEC:
            if (c.elim_ms <= 0) snprintf(buf, cap, "%s", def_s);
            else if (c.elim_ms % 1000 == 0) snprintf(buf, cap, "%ds", c.elim_ms / 1000);
            else if (c.elim_ms % 100 == 0) snprintf(buf, cap, "%d.%ds", c.elim_ms / 1000, (c.elim_ms % 1000) / 100);
            else if (c.elim_ms % 10 == 0) snprintf(buf, cap, "%d.%02ds", c.elim_ms / 1000, (c.elim_ms % 1000) / 10);
            else snprintf(buf, cap, "%d.%03ds", c.elim_ms / 1000, c.elim_ms % 1000);
            break;
        case PARAM_KNOCKDOWN:
            if (c.knockdown <= 0) snprintf(buf, cap, "%s", def_s);
            else snprintf(buf, cap, "%d", c.knockdown);
            break;
        case PARAM_TRAFFIC:
            if (c.traffic <= 0) snprintf(buf, cap, "%s", def_s);
            else snprintf(buf, cap, "%d", c.traffic);
            break;
        case PARAM_AI_VEH_TYPE:
            if (ec.ai_vehicle_type == 1) snprintf(buf, cap, "%s", en ? "CARS" : "仅汽车");
            else if (ec.ai_vehicle_type == 2) snprintf(buf, cap, "%s", en ? "BIKES" : "仅摩托");
            else snprintf(buf, cap, "%s", en ? "ALL" : "全部");
            break;
        default:
            snprintf(buf, cap, "-");
            break;
    }
}

static void refresh_panel_labels() {
    RaceTweaksConfig c = cfg_snapshot();
    EngineConfig ec = ecfg_snapshot();
    bool en = ui_is_en();
    if (g_title_lbl) label_set_text(g_title_lbl, en ? "MASSIVE RACE" : "赛事参数设置", 0);
    if (g_reset_btn) label_set_text(g_reset_btn, en ? "RESET" : "重置", 0);
    if (g_ok_btn)    label_set_text(g_ok_btn,    en ? "OK" : "确定", 0);
    char buf[64];
    for (int i = 0; i < PARAM_COUNT; ++i) {
        if (g_name_lbls[i]) {
            label_set_text(g_name_lbls[i], en ? PARAM_LABELS_EN[i] : PARAM_LABELS_ZH[i], 0);
        }
        if (g_val_btns[i]) {
            format_param_val(i, c, ec, en, buf, sizeof(buf));
            label_set_text(g_val_btns[i], buf, 0);
        }
    }
}

// Called from Android UI thread via JNI -> stores into mutex mailbox; consumed on game thread!
static void queue_number_from_java(uint64_t session_id, int param_id, int64_t val) {
    pthread_mutex_lock(&g_mailbox_mu);
    g_pending_num.has_value = true;
    g_pending_num.session   = session_id;
    g_pending_num.param_id  = param_id;
    g_pending_num.value     = val;
    pthread_mutex_unlock(&g_mailbox_mu);
}

static void process_pending_number_input() {
    PendingNumber pn{};
    pthread_mutex_lock(&g_mailbox_mu);
    if (g_pending_num.has_value) {
        pn = g_pending_num;
        g_pending_num.has_value = false;
    }
    pthread_mutex_unlock(&g_mailbox_mu);

    if (!pn.has_value) return;
    if (pn.session != g_session_id) {
        UI_LOGI("Ignoring stale numeric input for session %llu (cur=%llu)",
                (unsigned long long)pn.session, (unsigned long long)g_session_id);
        return;
    }
    int32_t v = clamp_nonneg_i32(pn.value);
    pthread_mutex_lock(&g_cfg_mu);
    switch (pn.param_id) {
        case PARAM_RACERS:    g_cfg.racers = v; break;
        case PARAM_LAPS:      g_cfg.laps = v; break;
        case PARAM_ELIM_SEC:  g_cfg.elim_ms = (v > 0 && v < 50) ? 50 : v; break;
        case PARAM_KNOCKDOWN: g_cfg.knockdown = v; break;
        case PARAM_TRAFFIC:   g_cfg.traffic = v; break;
        default: break;
    }
    int64_t now_ts = wall_ms();
    if (now_ts <= g_cfg.gui_ts) now_ts = g_cfg.gui_ts + 1;
    g_cfg.gui_ts = now_ts;
    pthread_mutex_unlock(&g_cfg_mu);
    cfg_save();
    refresh_panel_labels();
    notify_java_cfg_sync();
    UI_LOGI("Applied keyboard input param=%d -> %d", pn.param_id, v);
}

static void request_popup_open() {
    g_req_close = false;
    g_req_open  = true;
}

static void request_popup_close() {
    g_req_open  = false;
    g_req_close = true;
}

static bool is_popup_open() {
    return g_popup_visible;
}

static bool open_popup_now() {
    if (!g_popup_sp.px || g_popup_visible) return false;

    float scale = 0.0f;
    Vec2f screen = get_gui_screen_size(&scale);
    if (screen.x <= 1.0f || screen.y <= 1.0f) {
        UI_LOGE("Invalid GuiMgr virtual size (%.2f x %.2f)", screen.x, screen.y);
        return false;
    }

    void* popup = g_popup_sp.px;
    refresh_panel_labels();

    widget_set_pos(popup, 0.0f, 0.0f);
    widget_set_enabled(popup, true);
    widget_set_visible(popup, true);
    widget_set_size(popup, screen.x, screen.y);
    widget_update_layout(popup, true);
    widget_update(popup, 0);

    guimgr_push_popup(g_popup_sp);
    if (!guimgr_is_top(popup)) {
        widget_set_visible(popup, false);
        UI_LOGE("GuiMgr::PushWidget did not place popup on top");
        return false;
    }

    g_popup_visible = true;
    Vec2f psz = *(Vec2f*)((char*)popup + 0x38);
    UI_LOGI("Opened modal popup: virt=(%.2fx%.2f) scale=%.3f popup_sz=(%.2fx%.2f)",
            screen.x, screen.y, scale, psz.x, psz.y);
    return true;
}

static bool close_popup_now() {
    if (!g_popup_sp.px) {
        g_popup_visible = false;
        return false;
    }
    cfg_save();
    if (guimgr_is_top(g_popup_sp.px)) {
        guimgr_pop_popup(g_popup_sp.px);
    }
    widget_set_visible(g_popup_sp.px, false);
    g_popup_visible = false;
    UI_LOGI("Closed native Race Tweaks popup");
    return true;
}

// ============================================================================
// Native Button Callbacks (Game Thread)
// ============================================================================
static void cb_close_popup(void*) {
    request_popup_close();
}

static void cb_reset_all(void*) {
    pthread_mutex_lock(&g_cfg_mu);
    g_cfg.racers = 0;
    g_cfg.laps = 0;
    g_cfg.elim_ms = 0;
    g_cfg.knockdown = 0;
    g_cfg.traffic = 0;
    int64_t now_ts = wall_ms();
    if (now_ts <= g_cfg.gui_ts) now_ts = g_cfg.gui_ts + 1;
    g_cfg.gui_ts = now_ts;
    g_ecfg.ai_vehicle_type = 0;
    pthread_mutex_unlock(&g_cfg_mu);
    cfg_save();
    ecfg_save();
    refresh_panel_labels();
    notify_java_cfg_sync();
}

static void step_param(int id, int dir) {
    bool touched_engine = false;
    pthread_mutex_lock(&g_cfg_mu);
    switch (id) {
        case PARAM_RACERS:
            g_cfg.racers = step_preset(g_cfg.racers, PRESET_RACERS, sizeof(PRESET_RACERS)/4, dir);
            break;
        case PARAM_LAPS:
            g_cfg.laps = step_preset(g_cfg.laps, PRESET_LAPS, sizeof(PRESET_LAPS)/4, dir);
            break;
        case PARAM_ELIM_SEC:
            g_cfg.elim_ms = step_preset(g_cfg.elim_ms, PRESET_ELIM_MS, sizeof(PRESET_ELIM_MS)/4, dir);
            break;
        case PARAM_KNOCKDOWN:
            g_cfg.knockdown = step_preset(g_cfg.knockdown, PRESET_KNOCKDOWN, sizeof(PRESET_KNOCKDOWN)/4, dir);
            break;
        case PARAM_TRAFFIC:
            g_cfg.traffic = step_preset(g_cfg.traffic, PRESET_TRAFFIC, sizeof(PRESET_TRAFFIC)/4, dir);
            break;
        case PARAM_AI_VEH_TYPE:
            g_ecfg.ai_vehicle_type = (g_ecfg.ai_vehicle_type + (dir >= 0 ? 1 : 2)) % 3;
            touched_engine = true;
            break;
    }
    if (!touched_engine) {
        int64_t now_ts = wall_ms();
        if (now_ts <= g_cfg.gui_ts) now_ts = g_cfg.gui_ts + 1;
        g_cfg.gui_ts = now_ts;
    }
    pthread_mutex_unlock(&g_cfg_mu);
    if (touched_engine) ecfg_save();
    else cfg_save();
    refresh_panel_labels();
    notify_java_cfg_sync();
}

static void cb_dec(void* arg) { step_param((int)(intptr_t)arg, -1); }
static void cb_inc(void* arg) { step_param((int)(intptr_t)arg, +1); }

static void cb_edit(void* arg) {
    int id = (int)(intptr_t)arg;
    if (id == PARAM_AI_VEH_TYPE) {
        step_param(PARAM_AI_VEH_TYPE, +1);
        return;
    }
    RaceTweaksConfig c = cfg_snapshot();
    int64_t cur = 0;
    if (id == PARAM_RACERS) cur = c.racers;
    else if (id == PARAM_LAPS) cur = c.laps;
    else if (id == PARAM_ELIM_SEC) cur = c.elim_ms;
    else if (id == PARAM_KNOCKDOWN) cur = c.knockdown;
    else if (id == PARAM_TRAFFIC) cur = c.traffic;
    bool en = ui_is_en();
    const char* title = en ? PARAM_TITLES_EN[id] : PARAM_TITLES_ZH[id];
    const char* hint = (id == PARAM_ELIM_SEC)
        ? (en ? "Enter seconds (0 = Default; decimals ok, e.g. 0.1, 0.333, 0.5, 30)"
              : "输入秒数（0 = 默认；支持小数，如 0.1、0.333、0.5、30）")
        : (en ? "Enter any number (0 = Default; e.g. 1024, 2048, 4096, 10000)"
              : "输入任意非负整数（0 = 默认；如 1024、2048、4096、10000）");
    jni_show_number_prompt(g_session_id, id, title, cur, hint);
}

// ============================================================================
// Select Button Long-Press Touch Hook (ButtonWidget vtable +0xB0 @ 0x0287D668)
// Uses A8++'s native UP(3) -> CANCEL(4) phase conversion so GuiMgr drops capture cleanly
// and OnClicked never fires after a long-press!
// ============================================================================
using FnButtonTouch = void(*)(void* button, const Vec2f* parentOrigin, void* event);
static FnButtonTouch orig_ButtonTouch = nullptr;

static void hook_ButtonTouch(void* button, const Vec2f* origin, void* event) {
    if (button != g_select_btn || !g_qr_screen || !event) {
        orig_ButtonTouch(button, origin, event);
        return;
    }

    auto* bytes = static_cast<uint8_t*>(event);
    uint32_t id = *(uint32_t*)(bytes + 0x00);
    uint32_t& phase = *(uint32_t*)(bytes + 0x04);
    int64_t now = monotonic_ms();
    auto& g = g_select_gesture;

    if (phase == 1) { // DOWN
        orig_ButtonTouch(button, origin, event);
        bool pressed = (*(uint8_t*)((char*)button + 0x508)) != 0;
        void* owner  = *(void**)(bytes + 0x38);
        if (!g_popup_visible && !g.tracking && pressed && owner == button) {
            g.screen    = g_qr_screen;
            g.pointerId = id;
            g.downMs    = now;
            g.tracking  = true;
            g.consumed  = false;
        }
        return;
    }

    bool matching = g.tracking && g.screen == g_qr_screen && g.pointerId == id;
    if (!matching) {
        orig_ButtonTouch(button, origin, event);
        return;
    }

    if (phase == 3) { // UP
        if (!g.consumed && (now - g.downMs) >= 450) {
            g.consumed = true;
            request_popup_open();
        }
        if (g.consumed) {
            // Convert UP -> native CANCEL(4) so button cancels cleanly & GuiMgr drops capture
            phase = 4;
            orig_ButtonTouch(button, origin, event);
            phase = 3;
            UI_LOGI("Select UP converted to native CANCEL (long-press consumed)");
        } else {
            orig_ButtonTouch(button, origin, event);
        }
        g = {};
        return;
    }

    orig_ButtonTouch(button, origin, event);

    if (phase == 4) { // CANCEL
        g = {};
        return;
    }

    if (phase == 2) { // MOVE
        bool pressed = (*(uint8_t*)((char*)button + 0x508)) != 0;
        void* owner  = *(void**)(bytes + 0x38);
        if (!pressed || owner != button) {
            g = {};
        }
    }
}

static void tick_update(void* screen) {
    if (screen != g_qr_screen) return;

    process_pending_number_input();

    // Check hold duration while finger remains down on select_button
    auto& g = g_select_gesture;
    if (g.tracking && !g.consumed && g.screen == screen && g_select_btn && !g_popup_visible) {
        bool pressed = (*(volatile uint8_t*)((char*)g_select_btn + 0x508)) != 0;
        if (!pressed) {
            g = {};
        } else if ((monotonic_ms() - g.downMs) >= 450) {
            g.consumed = true;
            request_popup_open();
            UI_LOGI("Long-press threshold reached (>=450ms) -> requesting popup open");
        }
    }

    // Execute queued modal transitions cleanly on game thread (outside touch dispatch)
    if (g_req_close) {
        g_req_close = false;
        close_popup_now();
    } else if (g_req_open) {
        g_req_open = false;
        open_popup_now();
    }
}

// ============================================================================
// Native Panel Construction Helpers
// ============================================================================
// Clear a ButtonWidget's normal background sprite (verified Sprite::m_resource at +0x510 + 0x150 = +0x660)
static inline void clear_btn_normal_bg(void* btn) {
    if (!btn) return;
    auto* norm_bg = (SharedPtr*)((char*)btn + 0x660);
    sp_release(*norm_bg);
}

// Extract a bare, icon-free ButtonWidget (`action_button`) from popups/template_popup_button_stack
static SharedPtr make_clean_btn(void* screen, const char* unique_name, const char* text, float stretch,
                                void (*cb)(void*), void* arg, void** out_btn = nullptr) {
    SharedPtr stack = load_bgin("popups/template_popup_button_stack");
    if (!stack.px) return stack;

    SharedPtr btn = find_widget(stack.px, "action_button");
    if (btn.px) {
        detach_from_parent(btn);
        if (unique_name) widget_set_name(btn.px, unique_name);
        widget_set_min_max_size(btn.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
        widget_set_stretch(btn.px, stretch);
        label_set_text(btn.px, text, 0);
        if (cb) connect_button_click(screen, btn.px, cb, arg);
        if (out_btn) *out_btn = btn.px;
    }
    sp_release(stack);
    return btn;
}

// Extract a crisp bold white shadowed LabelWidget (`MM_White_Text_shadow`) with NO background
static SharedPtr make_white_label(const char* unique_name, const char* text, float stretch) {
    SharedPtr tmp = load_bgin("popups/popup_generic_message");
    SharedPtr lbl{nullptr, nullptr};
    if (tmp.px) {
        lbl = find_widget(tmp.px, "content_label");
        if (lbl.px) {
            detach_from_parent(lbl);
            if (unique_name) widget_set_name(lbl.px, unique_name);
            widget_set_min_max_size(lbl.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
            widget_set_stretch(lbl.px, stretch);
            label_set_text(lbl.px, text, 0);
        }
        sp_release(tmp);
    }
    return lbl;
}

// Build a 100% transparent, background-free clickable value cell:
// StackContainer holding [MM_White_Text_shadow bold white label] + [native transparent cancel_button hitbox]
static SharedPtr make_clickable_value(void* screen, const char* unique_name, const char* text, float stretch,
                                      void (*cb)(void*), void* arg, void** out_label) {
    SharedPtr tpl = load_bgin("popups/template_popup_button_stack");
    if (!tpl.px) return tpl;
    SharedPtr cell = find_widget(tpl.px, "Stack Container");
    detach_from_parent(cell);
    sp_release(tpl);

    SharedPtr trans_tpl = load_bgin("popups/template_cancel_button_container_transparent");
    SharedPtr btn = trans_tpl.px ? find_widget(trans_tpl.px, "cancel_button") : SharedPtr{nullptr, nullptr};
    detach_from_parent(btn);
    sp_release(trans_tpl);

    if (!cell.px || !btn.px) {
        sp_release(cell);
        sp_release(btn);
        return {nullptr, nullptr};
    }

    container_remove_all(cell.px);
    if (unique_name) widget_set_name(cell.px, unique_name);
    widget_set_min_max_size(cell.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
    widget_set_stretch(cell.px, stretch);

    char nm[48];
    snprintf(nm, sizeof(nm), "%s_lbl", unique_name ? unique_name : "val");
    SharedPtr lbl = make_white_label(nm, text, 1.0f);
    if (lbl.px) {
        container_add_child(cell.px, lbl);
        if (out_label) *out_label = lbl.px;
    }

    snprintf(nm, sizeof(nm), "%s_hit", unique_name ? unique_name : "val");
    widget_set_name(btn.px, nm);
    widget_set_min_max_size(btn.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
    widget_set_stretch(btn.px, 1.0f);
    label_set_text(btn.px, "", 0);
    if (cb) connect_button_click(screen, btn.px, cb, arg);
    container_add_child(cell.px, btn);

    sp_release(lbl);
    sp_release(btn);
    return cell;
}

// Extract one reusable horizontal spring from a throwaway row template
static SharedPtr make_hspring(const char* unique_name, float stretch) {
    SharedPtr tmp = load_bgin("popups/template_locked_event_normal_row");
    SharedPtr sp{nullptr, nullptr};
    if (tmp.px) {
        SharedPtr box = find_widget(tmp.px, "container");
        if (box.px && container_child_count(box.px) > 0) {
            sp = container_get_child_copy(box.px, 0); // Horizontal Spring
            if (sp.px) {
                detach_from_parent(sp);
                if (unique_name) widget_set_name(sp.px, unique_name);
                widget_set_stretch(sp.px, stretch);
            }
        }
        sp_release(box);
        sp_release(tmp);
    }
    return sp;
}

static void cleanup_quickrace(void* screen) {
    if (screen && g_qr_screen && screen != g_qr_screen) return;

    ++g_session_id;
    pthread_mutex_lock(&g_mailbox_mu);
    g_pending_num.has_value = false;
    pthread_mutex_unlock(&g_mailbox_mu);

    g_select_gesture = {};
    g_req_open  = false;
    g_req_close = false;

    if (g_popup_sp.px) {
        if (guimgr_is_top(g_popup_sp.px)) {
            guimgr_pop_popup(g_popup_sp.px);
        }
        widget_set_visible(g_popup_sp.px, false);
        sp_release(g_popup_sp);
    }
    g_popup_visible = false;
    g_qr_screen     = nullptr;
    g_qr_root       = nullptr;
    g_bottom_bar    = nullptr;
    g_select_btn    = nullptr;
    g_title_lbl     = nullptr;
    g_reset_btn     = nullptr;
    g_ok_btn        = nullptr;
    for (int i = 0; i < PARAM_COUNT; ++i) {
        g_name_lbls[i] = nullptr;
        g_val_btns[i]  = nullptr;
    }
}

// Build detached full-screen native A8 popup (pushed via GuiMgr::PushWidget on long-press `select_button`)
static void attach_to_quickrace(void* screen) {
    if (!screen) return;
    if (*(void**)screen != (void*)(g_base + OFF_GS_QUICKRACE_VT)) return;

    // Always rebuild cleanly against current Quick Race widget identities
    cleanup_quickrace(nullptr);
    ++g_session_id;

    g_qr_screen  = screen;
    g_qr_root    = *(void**)((char*)screen + 0x268); // screen_generic_event (NOT +0x418!)
    g_bottom_bar = *(void**)((char*)screen + 0x418); // bottom_bar (untouched!)
    g_select_btn = *(void**)((char*)screen + 0x458); // select_button
    if (!g_select_btn && g_bottom_bar) {
        SharedPtr sel = find_widget(g_bottom_bar, "select_button");
        g_select_btn = sel.px;
        sp_release(sel);
    }

    UI_LOGI("Attached to GS_QuickRace=%p root=%p bottom_bar=%p select=%p (session=%llu)",
            screen, g_qr_root, g_bottom_bar, g_select_btn, (unsigned long long)g_session_id);

    // 1. Load popups/popup_locked_event (preserve outer frame, bg_blue, AspectRatioContainer006)
    SharedPtr popup = load_bgin("popups/popup_locked_event");
    if (!popup.px) {
        UI_LOGE("Failed to load popups/popup_locked_event!");
        return;
    }
    widget_set_name(popup.px, "a8pp_race_tweaks_popup");

    SharedPtr vroot = find_widget(popup.px, "Vertical Container000");
    if (!vroot.px) {
        UI_LOGE("Vertical Container000 not found in popup_locked_event!");
        sp_release(popup);
        return;
    }

    // Acquire strong refs to native header, vertical springs, footer container, and OK button
    // Header path: Vertical Container000[0] (middle) -> [0] (Vertical Container) -> [0] (header Margin Container)
    SharedPtr header{nullptr, nullptr};
    SharedPtr middle = container_get_child_copy(vroot.px, 0);
    if (middle.px) {
        SharedPtr inner_v = container_get_child_copy(middle.px, 0);
        if (inner_v.px) {
            header = container_get_child_copy(inner_v.px, 0);
            sp_release(inner_v);
        }
        sp_release(middle);
    }

    SharedPtr title = find_widget(popup.px, "Event_Title_Label");
    g_title_lbl = title.px;
    if (title.px) label_set_text(title.px, ui_is_en() ? "MASSIVE RACE" : "赛事参数设置", 0);
    sp_release(title);

    SharedPtr v_sp_top = find_widget(popup.px, "Vertical Spring099");
    SharedPtr v_sp_bot = find_widget(popup.px, "Vertical Spring097");
    SharedPtr footer   = find_widget(popup.px, "tos_accept_container");
    SharedPtr ok_btn   = find_widget(popup.px, "accept_button");

    // Detach preserved parts BEFORE clearing Vertical Container000
    detach_from_parent(header);
    detach_from_parent(v_sp_top);
    detach_from_parent(v_sp_bot);
    detach_from_parent(footer);
    detach_from_parent(ok_btn);

    container_remove_all(vroot.px);

    // 2. Add header (weight 13.5) + top spacer (weight 1.5)
    if (header.px) {
        widget_set_name(header.px, "a8pp_header");
        widget_set_min_max_size(header.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
        widget_set_stretch(header.px, 13.5f);
        container_add_child(vroot.px, header);
    }
    if (v_sp_top.px) {
        widget_set_name(v_sp_top.px, "a8pp_vsp_top");
        widget_set_stretch(v_sp_top.px, 1.5f);
        container_add_child(vroot.px, v_sp_top);
    }

    // 3. Build 6 sleek transparent rows directly inside Vertical Container000 (6 * 11.5 = 69%):
    //    NO clunky white row background bar, bold white shadowed labels, borderless bold white clickable values!
    int built_rows = 0;
    for (int i = 0; i < PARAM_COUNT; ++i) {
        SharedPtr row_tpl = load_bgin("popups/template_locked_event_normal_row");
        if (!row_tpl.px) continue;

        SharedPtr hbox = find_widget(row_tpl.px, "container");
        if (!hbox.px) {
            sp_release(row_tpl);
            continue;
        }

        // Preserve 2 native Horizontal Springs, detach bare transparent `hbox` from `row_tpl` (drops Movie_white_50!)
        SharedPtr sp_l = container_get_child_copy(hbox.px, 0);
        SharedPtr sp_r = (container_child_count(hbox.px) >= 5)
            ? container_get_child_copy(hbox.px, 4)
            : make_hspring("a8pp_spr_fb", 4.0f);

        detach_from_parent(sp_l);
        detach_from_parent(sp_r);
        container_remove_all(hbox.px);
        detach_from_parent(hbox);
        sp_release(row_tpl);

        char nm[32];
        snprintf(nm, sizeof(nm), "a8pp_row_%d", i);
        widget_set_name(hbox.px, nm);
        widget_set_min_max_size(hbox.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
        widget_set_stretch(hbox.px, 11.5f); // 6 * 11.5 = 69% of inner height

        // Reconstruct horizontal row: [pad 4] [BOLD WHITE LABEL 40] [< 10] [BOLD WHITE VALUE 32] [> 10] [pad 4] = 100
        if (sp_l.px) {
            snprintf(nm, sizeof(nm), "a8pp_spl_%d", i);
            widget_set_name(sp_l.px, nm);
            widget_set_stretch(sp_l.px, 4.0f);
            container_add_child(hbox.px, sp_l);
        }

        snprintf(nm, sizeof(nm), "a8pp_lbl_%d", i);
        SharedPtr name_lbl = make_white_label(nm, ui_is_en() ? PARAM_LABELS_EN[i] : PARAM_LABELS_ZH[i], 40.0f);
        if (name_lbl.px) {
            g_name_lbls[i] = name_lbl.px;
            container_add_child(hbox.px, name_lbl);
        }

        char n_dec[32], n_val[32], n_inc[32];
        snprintf(n_dec, sizeof(n_dec), "a8pp_dec_%d", i);
        snprintf(n_val, sizeof(n_val), "a8pp_val_%d", i);
        snprintf(n_inc, sizeof(n_inc), "a8pp_inc_%d", i);

        SharedPtr b_dec = make_clean_btn(screen, n_dec, "<", 10.0f, cb_dec, (void*)(intptr_t)i);
        void* val_lbl_ptr = nullptr;
        SharedPtr b_val = make_clickable_value(screen, n_val, "DEF", 32.0f, cb_edit, (void*)(intptr_t)i, &val_lbl_ptr);
        SharedPtr b_inc = make_clean_btn(screen, n_inc, ">", 10.0f, cb_inc, (void*)(intptr_t)i);

        bool ok_dec = b_dec.px && container_add_child(hbox.px, b_dec);
        bool ok_val = b_val.px && container_add_child(hbox.px, b_val);
        bool ok_inc = b_inc.px && container_add_child(hbox.px, b_inc);
        if (ok_val) g_val_btns[i] = val_lbl_ptr;

        if (sp_r.px) {
            snprintf(nm, sizeof(nm), "a8pp_spr_%d", i);
            widget_set_name(sp_r.px, nm);
            widget_set_stretch(sp_r.px, 4.0f);
            container_add_child(hbox.px, sp_r);
        }

        if (container_add_child(vroot.px, hbox)) {
            ++built_rows;
        } else {
            g_val_btns[i] = nullptr;
            UI_LOGW("Failed to add row %d (dec=%d val=%d inc=%d)", i, (int)ok_dec, (int)ok_val, (int)ok_inc);
        }

        sp_release(b_dec);
        sp_release(b_val);
        sp_release(b_inc);
        sp_release(sp_l);
        sp_release(sp_r);
        sp_release(name_lbl);
        sp_release(hbox);
    }

    // 4. Rebuild balanced Footer: [spring 18] [RESET 28] [spring 8] [OK 28] [spring 18] = 100
    if (footer.px) {
        SharedPtr f_spl = container_get_child_copy(footer.px, 0);
        SharedPtr f_spr = (container_child_count(footer.px) >= 3)
            ? container_get_child_copy(footer.px, 2)
            : make_hspring("a8pp_fspr", 18.0f);
        SharedPtr f_mid = make_hspring("a8pp_fmid", 8.0f);

        detach_from_parent(f_spl);
        detach_from_parent(f_spr);
        container_remove_all(footer.px);

        widget_set_name(footer.px, "a8pp_footer");
        widget_set_min_max_size(footer.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
        widget_set_stretch(footer.px, 13.0f);

        if (f_spl.px) {
            widget_set_name(f_spl.px, "a8pp_fspl");
            widget_set_stretch(f_spl.px, 18.0f);
            container_add_child(footer.px, f_spl);
        }
        SharedPtr rst = make_clean_btn(screen, "a8pp_reset_btn", ui_is_en() ? "RESET" : "重置", 28.0f, cb_reset_all, nullptr, &g_reset_btn);
        if (rst.px) container_add_child(footer.px, rst);
        if (f_mid.px) container_add_child(footer.px, f_mid);
        if (ok_btn.px) {
            g_ok_btn = ok_btn.px;
            widget_set_name(ok_btn.px, "a8pp_ok_btn");
            widget_set_min_max_size(ok_btn.px, 0.0f, 0.0f, 5000.0f, 5000.0f);
            widget_set_stretch(ok_btn.px, 28.0f);
            label_set_text(ok_btn.px, ui_is_en() ? "OK" : "确定", 0);
            connect_button_click(screen, ok_btn.px, cb_close_popup, nullptr);
            container_add_child(footer.px, ok_btn);
        }
        if (f_spr.px) {
            widget_set_name(f_spr.px, "a8pp_fspr");
            widget_set_stretch(f_spr.px, 18.0f);
            container_add_child(footer.px, f_spr);
        }

        container_add_child(vroot.px, footer);

        sp_release(rst);
        sp_release(f_spl);
        sp_release(f_mid);
        sp_release(f_spr);
    }

    if (v_sp_bot.px) {
        widget_set_name(v_sp_bot.px, "a8pp_vsp_bot");
        widget_set_stretch(v_sp_bot.px, 3.0f);
        container_add_child(vroot.px, v_sp_bot);
    }

    sp_release(header);
    sp_release(v_sp_top);
    sp_release(v_sp_bot);
    sp_release(footer);
    sp_release(ok_btn);
    sp_release(vroot);

    // Keep popup detached & hidden until user long-presses select_button
    g_popup_sp      = popup;
    g_popup_visible = false;
    widget_set_visible(g_popup_sp.px, false);
    refresh_panel_labels();

    UI_LOGI("Native A8 Race Tweaks modal ready (%d rows, detached from Quick Race)", built_rows);
}

} // namespace a8ui
