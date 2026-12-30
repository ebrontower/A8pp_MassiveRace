#pragma once
#include "a8pp_1024_engine.h"

namespace a8board {
constexpr uintptr_t RESULT_VT = 0x27d1d50;
constexpr uintptr_t MAIN_VT = 0x27d7de0;
constexpr uintptr_t SECONDARY_VT = 0x27d7d30;
constexpr uintptr_t ALTERNATE_VT = 0x27d8020;

using WidgetFn = void(*)(void*);
static uint32_t (*orig_ResultCount)(void*);
static WidgetFn orig_CreateRows, orig_UpdateRows, orig_InitSecondary, orig_CreateSecondary, orig_UpdateSecondary;
static WidgetFn orig_CreateAlternate, orig_UpdateAlternate;
static bool enabled, secondary_enabled, alternate_enabled;
static thread_local void* active;

static uint32_t hook_ResultCount(void* results) {
    uint32_t count = orig_ResultCount(results);
    uint32_t limit = (uint32_t)ecfg_snapshot().leaderboard_limit;
    if (limit < 8u) limit = 8u;
    return enabled && active && active == results && count > limit ? limit : count;
}

// Derived widgets share the exact same row iterators and results offset.
static bool standard(uintptr_t vt) {
    return vt == MAIN_VT || vt == 0x27d7e48 || vt == 0x27d7eb0 ||
           vt == 0x27d7f18 || vt == 0x27dd9b8;
}

static void scoped_rows(void* widget, WidgetFn original, uintptr_t expected = 0) {
    if (!enabled || !widget) return original(widget);
    uintptr_t vt = *(uintptr_t*)widget - a8eng::g_base;
    if (expected ? vt != expected : !standard(vt)) return original(widget);
    if ((vt == SECONDARY_VT && !secondary_enabled) || (vt == ALTERNATE_VT && !alternate_enabled))
        return original(widget);
    void* results = *(void**)((char*)widget + (expected ? 0x50 : 0x38));
    if (!results || *(uintptr_t*)results != a8eng::g_base + RESULT_VT) return original(widget);
    // Only constrain Count in the widget. Native Row keeps its original index
    // and ABI, including for position/reward code outside the leaderboard.
    void* saved = active;
    active = results;
    original(widget);
    active = saved;
}

static void create(void* w) { scoped_rows(w, orig_CreateRows); }
static void update(void* w) { scoped_rows(w, orig_UpdateRows); }
static void init_secondary(void* w) { scoped_rows(w, orig_InitSecondary, SECONDARY_VT); }
static void create_secondary(void* w) { scoped_rows(w, orig_CreateSecondary, SECONDARY_VT); }
static void update_secondary(void* w) { scoped_rows(w, orig_UpdateSecondary, SECONDARY_VT); }

static void create_alternate(void* w) { scoped_rows(w, orig_CreateAlternate, ALTERNATE_VT); }
static void update_alternate(void* w) { scoped_rows(w, orig_UpdateAlternate, ALTERNATE_VT); }

static bool install_all(uintptr_t base) {
    auto patch = [base](uintptr_t slot, uintptr_t expected, void* replacement, void** orig) {
        if (*(uintptr_t*)(base + slot) != base + expected) return false;
        return a8hook::patch_vtable_slot(base + slot, 0, replacement, orig);
    };
    enabled = patch(RESULT_VT + 0x20, 0xa70c40, (void*)hook_ResultCount, (void**)&orig_ResultCount) &&
              patch(MAIN_VT + 0x40, 0xaa8910, (void*)create, (void**)&orig_CreateRows) &&
              patch(MAIN_VT + 0x48, 0xaa8fa4, (void*)update, (void**)&orig_UpdateRows);
    if (!enabled) return false;
    // +0x10 also scans all rows to choose an initial scroll position.
    secondary_enabled = patch(SECONDARY_VT + 0x10, 0xaa4a20, (void*)init_secondary, (void**)&orig_InitSecondary) &&
                        patch(SECONDARY_VT + 0x40, 0xaa4f10, (void*)create_secondary, (void**)&orig_CreateSecondary) &&
                        patch(SECONDARY_VT + 0x48, 0xaa5444, (void*)update_secondary, (void**)&orig_UpdateSecondary);
    alternate_enabled = patch(ALTERNATE_VT + 0x40, 0xaac388, (void*)create_alternate, (void**)&orig_CreateAlternate) &&
                        patch(ALTERNATE_VT + 0x48, 0xaac998, (void*)update_alternate, (void**)&orig_UpdateAlternate);
    constexpr uintptr_t derived[] = {0x27d7e48, 0x27d7eb0, 0x27d7f18, 0x27dd9b8};
    for (uintptr_t vt : derived) {
        if (*(uintptr_t*)(base + vt + 0x40) != base + 0xaa8910 ||
            *(uintptr_t*)(base + vt + 0x48) != base + 0xaa8fa4 ||
            !a8hook::set_rw((void*)(base + vt + 0x40), 16)) continue;
        a8hook::patch_vtable_slot(base + vt, 0x40, (void*)create, nullptr);
        a8hook::patch_vtable_slot(base + vt, 0x48, (void*)update, nullptr);
    }
    ENG_LOGI("Leaderboard clamp installed (limit=%d) secondary=%d alternate=%d",
             ecfg_snapshot().leaderboard_limit, secondary_enabled, alternate_enabled);
    return true;
}
} // namespace a8board
