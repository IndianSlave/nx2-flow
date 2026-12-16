// SPDX-License-Identifier: GPL-2.0-or-later
//
// The 32-bit overlay module (loader/ovl32, built before this by its build.py), built into nx2-flow: lfs_run.c writes it into a
// 32-bit game's exefs/ at its start, with the game's overlay options in its settings block.

    .section .rodata.ovl32_nso, "a"
    .balign 16
    .global kOvl32Nso
    .global kOvl32NsoEnd
kOvl32Nso:
    .incbin OVL32_NSO /* (the Makefile names it) */
kOvl32NsoEnd:
    .byte 0
