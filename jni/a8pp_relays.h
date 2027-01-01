#pragma once
#include "arm64_hook.h"

// Copy only local PC-relative references. The last word before the literal is
// replaced by a direct B for lateral hooks, leaving even IP0/IP1 intact.
asm(R"ARM(
.pushsection .text.a8relay,"ax",%progbits
.macro a8relay name, mode
.balign 16
.hidden \name
.global \name
\name:
.if \mode == 2
    ldr s0, [x20, #0x17c]
.endif
    sub sp, sp, #704
    stp x0, x1, [sp]
    stp x2, x3, [sp, #16]
    stp x4, x5, [sp, #32]
    stp x6, x7, [sp, #48]
    stp x8, x9, [sp, #64]
    stp x10, x11, [sp, #80]
    stp x12, x13, [sp, #96]
    stp x14, x15, [sp, #112]
    stp x16, x17, [sp, #128]
    stp x18, x30, [sp, #144]
    mrs x9, nzcv
    mrs x10, fpcr
    mrs x11, fpsr
    stp x9, x10, [sp, #160]
    str x11, [sp, #176]
    stp q0, q1, [sp, #192]
    stp q2, q3, [sp, #224]
    stp q4, q5, [sp, #256]
    stp q6, q7, [sp, #288]
    stp q8, q9, [sp, #320]
    stp q10, q11, [sp, #352]
    stp q12, q13, [sp, #384]
    stp q14, q15, [sp, #416]
    stp q16, q17, [sp, #448]
    stp q18, q19, [sp, #480]
    stp q20, q21, [sp, #512]
    stp q22, q23, [sp, #544]
    stp q24, q25, [sp, #576]
    stp q26, q27, [sp, #608]
    stp q28, q29, [sp, #640]
    stp q30, q31, [sp, #672]
.if \mode == 1
    add x2, sp, #752
    add x3, sp, #736
    mov x0, x19
    mov x1, x21
.elseif \mode == 5
    mov x0, x19
    mov x1, x29
    mov x2, x25
.elseif \mode == 2
    mov x1, x0
    mov x0, x20
.elseif \mode == 6
    mov x0, x19
.elseif \mode == 7
    mov x0, x19
    mov x1, x23
.else
    mov x0, x19
    mov x1, x25
.endif
    ldr x16, 1f
    blr x16
.if \mode == 5
    str w0, [sp, #80] // w10 = ready flag, zero extend as LDRB
    str wzr, [sp, #84]
.elseif \mode == 2
    str s0, [sp, #192]
.elseif \mode == 0 || \mode == 7
    str x0, [sp, #128]
.endif
    ldp q0, q1, [sp, #192]
    ldp q2, q3, [sp, #224]
    ldp q4, q5, [sp, #256]
    ldp q6, q7, [sp, #288]
    ldp q8, q9, [sp, #320]
    ldp q10, q11, [sp, #352]
    ldp q12, q13, [sp, #384]
    ldp q14, q15, [sp, #416]
    ldp q16, q17, [sp, #448]
    ldp q18, q19, [sp, #480]
    ldp q20, q21, [sp, #512]
    ldp q22, q23, [sp, #544]
    ldp q24, q25, [sp, #576]
    ldp q26, q27, [sp, #608]
    ldp q28, q29, [sp, #640]
    ldp q30, q31, [sp, #672]
    ldp x9, x10, [sp, #160]
    ldr x11, [sp, #176]
    msr nzcv, x9
    msr fpcr, x10
    msr fpsr, x11
    ldp x0, x1, [sp]
    ldp x2, x3, [sp, #16]
    ldp x4, x5, [sp, #32]
    ldp x6, x7, [sp, #48]
    ldp x8, x9, [sp, #64]
    ldp x10, x11, [sp, #80]
    ldp x12, x13, [sp, #96]
    ldp x14, x15, [sp, #112]
    ldp x16, x17, [sp, #128]
    ldp x18, x30, [sp, #144]
    add sp, sp, #704
.if \mode == 0
    br x16
.elseif \mode == 7
    ldr x8, [x19]
    br x16
.elseif \mode == 1
    fcmp s10, #0.0
    nop
.else
    nop
.endif
1:  .quad 0
.hidden \name\()_end
.global \name\()_end
\name\()_end:
.endm
a8relay a8_decide, 0
a8relay a8_rail, 1
a8relay a8_phys, 2
a8relay a8_hud_ready, 5
a8relay a8_infect_spread, 6
a8relay a8_gm_tail, 7
.purgem a8relay

// Ultra-lightweight loop-head skip relay for GameModeBase::Update (0x00A42ED4).
// At 0xA42ED4 zero caller-saved registers are live; callee-saved regs (x19..x27, d9)
// are preserved automatically by AAPCS64 C++ helper gm_loop_head_decide.
.balign 16
.hidden a8_gm_head
.global a8_gm_head
a8_gm_head:
    ldr x23, [x25]
    mov x0, x19
    mov x1, x23
    mov w2, w20
    mov x3, x25 // slot in GameModeBase +0xb8..+0xc0, valid only inside this loop
    ldr x16, 1f
    blr x16
    br  x0
1:  .quad 0
.hidden a8_gm_head_end
.global a8_gm_head_end
a8_gm_head_end:

// Replaces BL 14b9bdc at 14a4288. x0/x1/x2 already hold the sort
// arguments. Native x19 and the original saved LR survive the helper.
// x0 returns either the native writeback or the native epilogue.
.balign 16
.hidden a8_tp_sort
.global a8_tp_sort
a8_tp_sort:
    mov x3, x19
    ldr x16, 1f
    blr x16
    br x0
1:  .quad 0
.hidden a8_tp_sort_end
.global a8_tp_sort_end
a8_tp_sort_end:

// Both texture budget calls use x8. BL to this relay supplies the original LR.
.balign 4
.hidden a8_texture_size
.global a8_texture_size
a8_texture_size:
    cbz x8, 1f
    br x8
// No caller-saved state is live on the native skip path. Capture the
    // original budget caller before BLR. Never dereference the suspect object.
1:  ldr x1, [sp, #0x28]
    mov x2, x30
    mov x3, x21
    mov x4, x22
    ldr x16, 2f
    blr x16
    nop
    nop // relocated to B 0x1c45404
2:  .quad 0
.hidden a8_texture_size_end
.global a8_texture_size_end
a8_texture_size_end:
.popsection
)ARM");

extern "C" {
extern const uint8_t a8_decide[], a8_decide_end[];
extern const uint8_t a8_rail[], a8_rail_end[];
extern const uint8_t a8_texture_size[], a8_texture_size_end[];
extern const uint8_t a8_hud_ready[], a8_hud_ready_end[];
extern const uint8_t a8_phys[], a8_phys_end[];
extern const uint8_t a8_infect_spread[], a8_infect_spread_end[];
extern const uint8_t a8_gm_tail[], a8_gm_tail_end[];
extern const uint8_t a8_gm_head[], a8_gm_head_end[];
extern const uint8_t a8_tp_sort[], a8_tp_sort_end[];
}

namespace a8hook {
static bool direct_branch(uintptr_t from, uintptr_t to, uint32_t& word) {
    int64_t diff = (int64_t)to - (int64_t)from;
    if ((diff & 3) || diff < -(1LL<<27) || diff >= (1LL<<27)) return false;
    word = 0x14000000u | ((uint32_t)(diff / 4) & 0x03ffffffu);
    return true;
}

static bool guard_texture_size(uintptr_t base, uintptr_t offset, uintptr_t logger) {
    uintptr_t site = base + offset;
    if (*(uint32_t*)site != 0xd63f0100u ||
        (uintptr_t)a8_texture_size_end - (uintptr_t)a8_texture_size != 48) return false;
    auto* relay = alloc_near_relay(site, 48);
    uint32_t call, skip;
    if (!relay || !direct_branch(site, (uintptr_t)relay, call) ||
        !direct_branch((uintptr_t)relay + 36, base + 0x1c45404, skip)) return false;
    memcpy(relay, a8_texture_size, 36);
    memcpy(relay + 36, &skip, 4);
    memcpy(relay + 40, &logger, 8);
    __builtin___clear_cache((char*)relay, (char*)relay + 48);
    return patch_insn32((void*)site, call | 0x80000000u);
}

static bool install_mid(uintptr_t site, const uint8_t* start, const uint8_t* end,
                        uintptr_t helper, uintptr_t resume) {
    size_t n = (uintptr_t)end - (uintptr_t)start;
    if (n < 12 || n > 512) return false;
    uint8_t* relay = alloc_near_relay(site, n);
    uint32_t branch;
    if (!relay || !direct_branch(site, (uintptr_t)relay, branch)) return false;
    memcpy(relay, start, n);
    memcpy(relay + n - 8, &helper, 8);
    if (resume) {
        uint32_t tail;
        if (!direct_branch((uintptr_t)relay + n - 12, resume, tail)) return false;
        memcpy(relay + n - 12, &tail, 4);
    }
    __builtin___clear_cache((char*)relay, (char*)relay + n);
    return patch_insn32((void*)site, branch);
}
}
