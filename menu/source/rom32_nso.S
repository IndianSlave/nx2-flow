// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Switch 1's 32-bit module (loader/rom32, built before this by its build.py), built into nx2-flow: extract.cpp writes it into
// a 32-bit game's exefs/ when the game is prepared in place of unpacked.

    .section .rodata.rom32_nso, "a"
    .balign 16
    .global kRom32Nso
    .global kRom32NsoEnd
kRom32Nso:
    .incbin ROM32_NSO /* (the Makefile names it) */
kRom32NsoEnd:
    .byte 0
