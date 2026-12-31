#pragma once
// Clean ARM64 inline hook engine with instruction relocation, dynamic page-size mprotect,
// and +-120MB near-relay B/BL patch helpers.

#include <android/log.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

#ifndef HOOK_LOGI
#define HOOK_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_HOOK", __VA_ARGS__)
#define HOOK_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "A8PP_HOOK", __VA_ARGS__)
#endif

namespace a8hook {

static constexpr size_t TRAMP_POOL_SIZE = 65536;
static uint8_t* g_tramp_pool = nullptr;
static size_t g_tramp_used = 0;

static inline uintptr_t get_page_size() {
    static uintptr_t s_ps = 0;
    if (!s_ps) {
        long ps = sysconf(_SC_PAGESIZE);
        s_ps = (ps > 0) ? (uintptr_t)ps : 4096u;
    }
    return s_ps;
}

static bool ensure_tramp_pool() {
    if (g_tramp_pool) return true;
    void* p = mmap(nullptr, TRAMP_POOL_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        HOOK_LOGE("mmap tramp pool failed");
        return false;
    }
    g_tramp_pool = (uint8_t*)p;
    g_tramp_used = 0;
    return true;
}

static bool set_rwx(void* addr, size_t len) {
    uintptr_t ps = get_page_size();
    uintptr_t start = (uintptr_t)addr & ~(ps - 1);
    uintptr_t end = ((uintptr_t)addr + len + ps - 1) & ~(ps - 1);
    return mprotect((void*)start, end - start, PROT_READ | PROT_WRITE | PROT_EXEC) == 0;
}

static bool set_rw(void* addr, size_t len) {
    uintptr_t ps = get_page_size();
    uintptr_t start = (uintptr_t)addr & ~(ps - 1);
    uintptr_t end = ((uintptr_t)addr + len + ps - 1) & ~(ps - 1);
    return mprotect((void*)start, end - start, PROT_READ | PROT_WRITE) == 0;
}

static inline void emit32(uint8_t*& dst, uint32_t insn) {
    memcpy(dst, &insn, 4);
    dst += 4;
}

static inline void emit64(uint8_t*& dst, uint64_t val) {
    memcpy(dst, &val, 8);
    dst += 8;
}

// Emit absolute jump via X16 (16 bytes):
//   ldr x16, #8   (0x58000050)
//   br  x16       (0xd61f0200)
//   .quad target
static inline void emit_abs_jump(uint8_t*& dst, uint64_t target) {
    emit32(dst, 0x58000050u);
    emit32(dst, 0xd61f0200u);
    emit64(dst, target);
}

// Emit absolute call via X16 (20 bytes):
//   ldr x16, #12  (0x58000070)
//   blr x16       (0xd63f0200)
//   b   #12       (0x14000003)
//   .quad target
static inline void emit_abs_call(uint8_t*& dst, uint64_t target) {
    emit32(dst, 0x58000070u);
    emit32(dst, 0xd63f0200u);
    emit32(dst, 0x14000003u);
    emit64(dst, target);
}

// Relocate a single ARM64 instruction from orig_pc into dst (no signed left-shift UB).
static bool relocate_insn(uint32_t insn, uint64_t orig_pc, uint8_t*& dst) {
    // 1. ADRP: (insn & 0x9F000000) == 0x90000000
    if ((insn & 0x9F000000u) == 0x90000000u) {
        uint32_t rd = insn & 0x1Fu;
        int64_t immlo = (int64_t)((insn >> 29) & 0x3u);
        int64_t immhi = (int64_t)((insn >> 5) & 0x7FFFFu);
        int64_t imm = (immhi << 2) | immlo;
        if (imm & (1LL << 20)) imm -= (1LL << 21);
        uint64_t target_page = (uint64_t)((int64_t)(orig_pc & ~0xFFFULL) + imm * 4096LL);
        emit32(dst, 0x58000040u | rd); // ldr xRd, .+8
        emit32(dst, 0x14000003u);      // b .+12
        emit64(dst, target_page);
        return true;
    }
    // 2. ADR: (insn & 0x9F000000) == 0x10000000
    if ((insn & 0x9F000000u) == 0x10000000u) {
        uint32_t rd = insn & 0x1Fu;
        int64_t immlo = (int64_t)((insn >> 29) & 0x3u);
        int64_t immhi = (int64_t)((insn >> 5) & 0x7FFFFu);
        int64_t imm = (immhi << 2) | immlo;
        if (imm & (1LL << 20)) imm -= (1LL << 21);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm);
        emit32(dst, 0x58000040u | rd);
        emit32(dst, 0x14000003u);
        emit64(dst, target);
        return true;
    }
    // 3. B / BL: (insn & 0x7C000000) == 0x14000000
    if ((insn & 0x7C000000u) == 0x14000000u) {
        bool is_bl = (insn & 0x80000000u) != 0;
        int64_t imm26 = (int64_t)(insn & 0x03FFFFFFu);
        if (imm26 & (1LL << 25)) imm26 -= (1LL << 26);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm26 * 4LL);
        if (is_bl) emit_abs_call(dst, target);
        else       emit_abs_jump(dst, target);
        return true;
    }
    // 4. B.cond: (insn & 0xFF000010) == 0x54000000
    if ((insn & 0xFF000010u) == 0x54000000u) {
        uint32_t cond = insn & 0xFu;
        int64_t imm19 = (int64_t)((insn >> 5) & 0x7FFFFu);
        if (imm19 & (1LL << 18)) imm19 -= (1LL << 19);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm19 * 4LL);
        uint32_t inv = cond ^ 1u;
        emit32(dst, 0x54000000u | (5u << 5) | inv);
        emit_abs_jump(dst, target);
        return true;
    }
    // 5. CBZ / CBNZ: (insn & 0x7E000000) == 0x34000000
    if ((insn & 0x7E000000u) == 0x34000000u) {
        int64_t imm19 = (int64_t)((insn >> 5) & 0x7FFFFu);
        if (imm19 & (1LL << 18)) imm19 -= (1LL << 19);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm19 * 4LL);
        uint32_t inv_insn = (insn ^ 0x01000000u) & 0xFF00001Fu;
        emit32(dst, inv_insn | (5u << 5));
        emit_abs_jump(dst, target);
        return true;
    }
    // 6. TBZ / TBNZ: (insn & 0x7E000000) == 0x36000000
    if ((insn & 0x7E000000u) == 0x36000000u) {
        int64_t imm14 = (int64_t)((insn >> 5) & 0x3FFFu);
        if (imm14 & (1LL << 13)) imm14 -= (1LL << 14);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm14 * 4LL);
        uint32_t inv_insn = (insn ^ 0x01000000u) & 0xFFF8001Fu;
        emit32(dst, inv_insn | (5u << 5));
        emit_abs_jump(dst, target);
        return true;
    }
    // 7. LDR literal (64-bit / 32-bit / SIMD): (insn & 0x3B000000) == 0x18000000
    if ((insn & 0x3B000000u) == 0x18000000u) {
        int64_t imm19 = (int64_t)((insn >> 5) & 0x7FFFFu);
        if (imm19 & (1LL << 18)) imm19 -= (1LL << 19);
        uint64_t target = (uint64_t)((int64_t)orig_pc + imm19 * 4LL);
        uint32_t rt = insn & 0x1Fu;
        bool is_fp = (insn & 0x04000000u) != 0;
        uint32_t opc = (insn >> 30) & 3u;
        emit32(dst, 0x58000060u | 16u); // ldr x16, .+12
        if (!is_fp) {
            if (opc == 0) emit32(dst, 0xB9400200u | rt);
            else if (opc == 1) emit32(dst, 0xF9400200u | rt);
            else emit32(dst, 0xB9800200u | rt);
        } else {
            if (opc == 0) emit32(dst, 0xBD400200u | rt);
            else if (opc == 1) emit32(dst, 0xFD400200u | rt);
            else emit32(dst, 0x3DC00200u | rt);
        }
        emit32(dst, 0x14000003u); // b .+12
        emit64(dst, target);
        return true;
    }

    emit32(dst, insn);
    return true;
}

static bool install_hook(void* target_addr, void* hook_fn, void** out_orig) {
    if (!target_addr || !hook_fn) return false;
    if (!ensure_tramp_pool()) return false;
    if (g_tramp_used + 256 > TRAMP_POOL_SIZE) {
        HOOK_LOGE("tramp pool exhausted");
        return false;
    }

    uint8_t* tramp_start = g_tramp_pool + ((g_tramp_used + 15) & ~15ULL);
    uint8_t* dst = tramp_start;
    uint32_t orig_insns[4];
    memcpy(orig_insns, target_addr, 16);

    uint64_t base_pc = (uint64_t)target_addr;
    for (int i = 0; i < 4; ++i) {
        if (!relocate_insn(orig_insns[i], base_pc + (uint64_t)i * 4ULL, dst)) {
            HOOK_LOGE("relocate_insn failed at %p + %d", target_addr, i * 4);
            return false;
        }
    }
    emit_abs_jump(dst, base_pc + 16);
    g_tramp_used = (size_t)(dst - g_tramp_pool);
    __builtin___clear_cache((char*)tramp_start, (char*)dst);

    if (out_orig) *out_orig = (void*)tramp_start;

    if (!set_rwx(target_addr, 16)) {
        HOOK_LOGE("mprotect RWX failed at %p", target_addr);
        return false;
    }
    uint8_t patch[16];
    uint8_t* p = patch;
    emit_abs_jump(p, (uint64_t)hook_fn);
    memcpy(target_addr, patch, 16);
    __builtin___clear_cache((char*)target_addr, (char*)target_addr + 16);
    return true;
}

static bool patch_insn32(void* addr, uint32_t new_insn) {
    if (!set_rwx(addr, 4)) return false;
    memcpy(addr, &new_insn, 4);
    __builtin___clear_cache((char*)addr, (char*)addr + 4);
    return true;
}

// Patch a vtable slot cleanly using RW permission (no code bytes touched).
static bool patch_vtable_slot(uintptr_t vtable_va, uint64_t slot_off, void* new_fn, void** out_orig) {
    void** slot = (void**)(vtable_va + slot_off);
    if (!set_rw((void*)slot, sizeof(void*))) {
        HOOK_LOGE("mprotect RW failed for vtable slot %p", (void*)slot);
        return false;
    }
    if (out_orig) *out_orig = *slot;
    *slot = new_fn;
    return true;
}

// Allocate an RWX relay within +-120MB of target_va so a single 4-byte B/BL reaches it.
// Maintains multiple pools and scans /proc/self/maps for real free gaps (using
// MAP_FIXED_NOREPLACE) so Android 16 ASLR collisions can never cause silent hook loss.
struct NearPool {
    uint8_t* base;
    size_t   used;
    size_t   cap;
};
static constexpr size_t NEAR_POOL_SIZE = 65536;
static constexpr int    MAX_NEAR_POOLS = 16;
static NearPool g_near_pools[MAX_NEAR_POOLS];
static int      g_near_pool_count = 0;

static uint8_t* alloc_near_relay(uintptr_t target_va, size_t need_bytes) {
    if (need_bytes == 0 || need_bytes > NEAR_POOL_SIZE - 16) return nullptr;
    auto in_range = [&](uintptr_t p) {
        int64_t d = (int64_t)p - (int64_t)target_va;
        return d >= -(120LL << 20) && d <= (120LL << 20);
    };
    auto try_pool = [&](NearPool& pool) -> uint8_t* {
        if (!pool.base) return nullptr;
        size_t off = (pool.used + 15u) & ~15u;
        if (off + need_bytes > pool.cap) return nullptr;
        uintptr_t start = (uintptr_t)pool.base + off;
        if (!in_range(start) || !in_range(start + need_bytes - 1)) return nullptr;
        pool.used = off + need_bytes;
        return (uint8_t*)start;
    };
    for (int i = 0; i < g_near_pool_count; ++i) {
        if (uint8_t* out = try_pool(g_near_pools[i])) return out;
    }

    auto commit_pool = [&](void* p) -> uint8_t* {
        if (p == MAP_FAILED) return nullptr;
        uintptr_t pa = (uintptr_t)p;
        if (!in_range(pa) || !in_range(pa + NEAR_POOL_SIZE - 1)) {
            munmap(p, NEAR_POOL_SIZE);
            return nullptr;
        }
        if (g_near_pool_count < MAX_NEAR_POOLS) {
            g_near_pools[g_near_pool_count++] = {(uint8_t*)p, need_bytes, NEAR_POOL_SIZE};
        }
        HOOK_LOGI("Allocated near relay pool #%d @ %p (target=%p, delta=%+lldMB)",
                  g_near_pool_count, p, (void*)target_va,
                  (long long)(((int64_t)pa - (int64_t)target_va) >> 20));
        return (uint8_t*)p;
    };

    // Scan /proc/self/maps for actual free >=64KB virtual address gaps within +-114MB.
    constexpr uint64_t SEARCH_DIST = 114ULL << 20;
    uint64_t search_lo = (target_va > SEARCH_DIST + 0x10000000ULL) ? (target_va - SEARCH_DIST) : 0x10000000ULL;
    uint64_t search_hi = target_va + SEARCH_DIST;
    search_lo = (search_lo + 0xFFFFULL) & ~0xFFFFULL;
    search_hi = search_hi & ~0xFFFFULL;

    struct Cand { uint64_t addr; uint64_t dist; };
    Cand cands[32];
    int cand_cnt = 0;
    auto add_gap = [&](uint64_t g_lo, uint64_t g_hi) {
        uint64_t alo = (g_lo + 0xFFFFULL) & ~0xFFFFULL;
        uint64_t ahi = g_hi & ~0xFFFFULL;
        if (ahi < alo + NEAR_POOL_SIZE) return;
        uint64_t pick;
        if (target_va <= alo) pick = alo;
        else if (target_va >= ahi - NEAR_POOL_SIZE) pick = ahi - NEAR_POOL_SIZE;
        else pick = target_va & ~0xFFFFULL;
        uint64_t dist = (pick >= target_va) ? (pick - target_va) : (target_va - pick);
        if (cand_cnt < 32) {
            int k = cand_cnt++;
            while (k > 0 && cands[k - 1].dist > dist) { cands[k] = cands[k - 1]; --k; }
            cands[k] = {pick, dist};
        } else if (dist < cands[31].dist) {
            int k = 31;
            while (k > 0 && cands[k - 1].dist > dist) { cands[k] = cands[k - 1]; --k; }
            cands[k] = {pick, dist};
        }
    };

    if (FILE* f = fopen("/proc/self/maps", "r")) {
        char line[512];
        uint64_t prev_end = search_lo;
        while (fgets(line, sizeof(line), f)) {
            char* dash = nullptr;
            uint64_t v_lo = strtoull(line, &dash, 16);
            if (!dash || *dash != '-') continue;
            uint64_t v_hi = strtoull(dash + 1, nullptr, 16);
            if (v_hi <= search_lo) continue;
            if (v_lo >= search_hi) {
                if (prev_end < search_hi) add_gap(prev_end, search_hi);
                prev_end = search_hi;
                break;
            }
            if (v_lo > prev_end) add_gap(prev_end, v_lo);
            if (v_hi > prev_end) prev_end = v_hi;
        }
        if (prev_end < search_hi) add_gap(prev_end, search_hi);
        fclose(f);
    }

    for (int i = 0; i < cand_cnt; ++i) {
        void* p = mmap((void*)(uintptr_t)cands[i].addr, NEAR_POOL_SIZE,
                       PROT_READ | PROT_WRITE | PROT_EXEC,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p == MAP_FAILED && (errno == EOPNOTSUPP || errno == EINVAL)) {
            p = mmap((void*)(uintptr_t)cands[i].addr, NEAR_POOL_SIZE,
                     PROT_READ | PROT_WRITE | PROT_EXEC,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        }
        if (uint8_t* out = commit_pool(p)) return out;
    }

    // Fallback hint sweep if /proc/self/maps was inaccessible or raced.
    const int sgns[2] = {-1, 1};
    for (int64_t step = 4; step <= 112; step += 4) {
        for (int sgn : sgns) {
            int64_t hint_i = (int64_t)(target_va & ~0xFFFFULL) + sgn * (step << 20);
            if (hint_i < 0x10000000LL) continue;
            void* p = mmap((void*)(uintptr_t)hint_i, NEAR_POOL_SIZE,
                           PROT_READ | PROT_WRITE | PROT_EXEC,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (uint8_t* out = commit_pool(p)) return out;
        }
    }
    HOOK_LOGE("alloc_near_relay failed for %p (cands=%d pools=%d)", (void*)target_va, cand_cnt, g_near_pool_count);
    return nullptr;
}

// Install a 4-byte B replacement (for tiny functions like 12-byte Track::GetGridSpot).
static bool install_short_replace(void* target_addr, void* replace_fn) {
    uint8_t* relay = alloc_near_relay((uintptr_t)target_addr, 32);
    if (!relay) {
        HOOK_LOGE("alloc_near_relay failed for %p", target_addr);
        return false;
    }
    uint8_t* p = relay;
    emit_abs_jump(p, (uint64_t)replace_fn);
    __builtin___clear_cache((char*)relay, (char*)p);

    int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)target_addr;
    uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
    uint32_t b_insn = 0x14000000u | imm26;
    return patch_insn32(target_addr, b_insn);
}

// Install a 4-byte BL call-site replacement (e.g. `bl 0x624078` at 0x00CC8028).
// Returns the original BL target address in *out_orig_target if non-null.
static bool install_short_call(void* bl_site, void* wrapper_fn, void** out_orig_target = nullptr) {
    uint32_t orig_insn = 0;
    memcpy(&orig_insn, bl_site, 4);
    if (out_orig_target ? (orig_insn & 0xFC000000u) != 0x94000000u : orig_insn != 0xd63f0100u) {
        HOOK_LOGE("install_short_call: unsupported call at %p (0x%08x)", bl_site, orig_insn);
        return false;
    }
    if (out_orig_target) {
        int64_t orig_imm26 = (int64_t)(orig_insn & 0x03FFFFFFu);
        if (orig_imm26 & (1LL << 25)) orig_imm26 -= (1LL << 26);
        *out_orig_target = (void*)((int64_t)(uintptr_t)bl_site + orig_imm26 * 4LL);
    }

    uint8_t* relay = alloc_near_relay((uintptr_t)bl_site, 32);
    if (!relay) {
        HOOK_LOGE("alloc_near_relay failed for BL site %p", bl_site);
        return false;
    }
    uint8_t* p = relay;
    emit_abs_jump(p, (uint64_t)wrapper_fn);
    __builtin___clear_cache((char*)relay, (char*)p);

    int64_t diff = (int64_t)(uintptr_t)relay - (int64_t)(uintptr_t)bl_site;
    uint32_t imm26 = (uint32_t)((diff / 4LL) & 0x03FFFFFFLL);
    uint32_t bl_insn = 0x94000000u | imm26;
    return patch_insn32(bl_site, bl_insn);
}

} // namespace a8hook

// Out-of-line ARM64 indirect-return call bridges (X8 = out_ptr).
// Prevents Clang -O2 from assuming caller-saved SIMD registers survive across BLR.
extern "C" __attribute__((noinline, naked))
void a8pp_call_x8_2(uint64_t fn_addr, void* out_x8, void* a0, void* a1) {
    asm volatile(
        "mov x16, x0\n"
        "mov x8, x1\n"
        "mov x0, x2\n"
        "mov x1, x3\n"
        "br  x16\n"
    );
}

extern "C" __attribute__((noinline, naked))
void a8pp_call_x8_4(uint64_t fn_addr, void* out_x8, void* a0, void* a1, void* a2, void* a3) {
    asm volatile(
        "mov x16, x0\n"
        "mov x8, x1\n"
        "mov x0, x2\n"
        "mov x1, x3\n"
        "mov x2, x4\n"
        "mov x3, x5\n"
        "br  x16\n"
    );
}

extern "C" __attribute__((noinline, naked))
void a8pp_call_x8_5(uint64_t fn_addr, void* out_x8, void* a0, void* a1, void* a2, void* a3, void* a4) {
    asm volatile(
        "mov x16, x0\n"
        "mov x8, x1\n"
        "mov x0, x2\n"
        "mov x1, x3\n"
        "mov x2, x4\n"
        "mov x3, x5\n"
        "mov x4, x6\n"
        "br  x16\n"
    );
}
