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

@ the menu's font: tools/font.py's atlas, the 64-bit overlay's own (loader/runtime/font.bin)
    .section .rodata.ovl_font, "a", %progbits
    .balign 8
    .global ovl_font
    .hidden ovl_font
ovl_font:
    .incbin "../runtime/font.bin"
