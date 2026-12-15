@ SPDX-License-Identifier: GPL-2.0-or-later
@ rom32's module header: what rtld looks for at a module's start (its MOD0, and from it the dynamic section and the bss).
@ A subsdk's start is never run: rtld only relocates it and resolves names by it.
    .section .text.crt0, "ax"
    .arm
    .hidden __module_start, __bss_start, __bss_end, __module_object
__module_start:
    b .
    .word __mod0 - __module_start
    .align 2
__mod0:
    .ascii "MOD0"
    .word _DYNAMIC - __mod0
    .word __bss_start - __mod0
    .word __bss_end - __mod0
    .word 0
    .word 0
    .word __module_object - __mod0
