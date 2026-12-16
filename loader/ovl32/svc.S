@ SPDX-License-Identifier: GPL-2.0-or-later
@ ovl32's calls of the kernel (32-bit), each a function of its own: every register the C code may keep is saved around the svc
@ (a Switch 2's kernel was seen to clear registers past the arguments in 64-bit processes; nothing of the kind is risked here).
    .arm
    .section .text.svc, "ax"
    .macro KCALL name, num
    .global \name
    .hidden \name
    .type \name, %function
\name:
    push {r4-r11, lr}
    svc \num
    pop {r4-r11, pc}
    .endm

@ u32 ovl_svc_query(void *info, u32 unused, u32 addr): QueryMemory (r1 comes back with the page's info, not kept)
    KCALL ovl_svc_query, 0x06
@ void ovl_svc_sleep(u64 ns)
    KCALL ovl_svc_sleep, 0x0B
@ u64 ovl_svc_tick(void): GetSystemTick
    KCALL ovl_svc_tick, 0x1E
@ void ovl_svc_debug(const char *s, u32 n): OutputDebugString
    KCALL ovl_svc_debug, 0x27

@ The meters' (the 32-bit registers: each input where the 64-bit call has it, a 64-bit value in a pair, low first)
    .macro FUNC name
    .global \name
    .hidden \name
    .type \name, %function
\name:
    .endm
@ u32 ovl_svc_info(u32 id0, u32 handle, u32 id1_lo, u32 id1_hi, u64 *out): GetInfo (r1 id0, r2 handle, r0 and r3 id1; out in r1, r2)
    FUNC ovl_svc_info
    push {r4-r11, lr}
    mov r4, r0
    mov r0, r2
    mov r2, r1
    mov r1, r4
    svc 0x29
    ldr r12, [sp, #36]
    str r1, [r12]
    str r2, [r12, #4]
    pop {r4-r11, pc}
@ u32 ovl_svc_thread_id(u32 handle, u64 *id): GetThreadId (r1 the handle; out in r1, r2)
    FUNC ovl_svc_thread_id
    push {r1, r4-r11, lr}
    mov r1, r0
    svc 0x25
    ldr r12, [sp]
    str r1, [r12]
    str r2, [r12, #4]
    add sp, sp, #4
    pop {r4-r11, pc}
@ u32 ovl_svc_core_mask(u32 handle, s32 *core, u64 *mask): GetThreadCoreMask (r2 the handle; out the core in r1, the mask in r2, r3)
    FUNC ovl_svc_core_mask
    push {r1, r2, r4-r11, lr}
    mov r2, r0
    svc 0x0E
    ldr r12, [sp]
    str r1, [r12]
    ldr r12, [sp, #4]
    str r2, [r12]
    str r3, [r12, #4]
    add sp, sp, #8
    pop {r4-r11, pc}
@ u32 ovl_svc_wait_address(u32 addr, u32 type, s32 value, u32 timeout_lo, u32 timeout_hi): WaitForAddress (the timeout's high half in r4)
    FUNC ovl_svc_wait_address
    push {r4-r11, lr}
    ldr r4, [sp, #36]
    svc 0x34
    pop {r4-r11, pc}

@ the menu's font: tools/font.py's atlas, the 64-bit overlay's own (loader/runtime/font.bin)
    .section .rodata.ovl_font, "a", %progbits
    .balign 8
    .global ovl_font
    .hidden ovl_font
ovl_font:
    .incbin "../runtime/font.bin"
