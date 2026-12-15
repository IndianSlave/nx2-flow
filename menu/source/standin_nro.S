// SPDX-License-Identifier: GPL-2.0-or-later
//
// The stand-in for the homebrew menu (menu/standin, built before this), built into nx2-flow: standin.cpp writes it out.

    .section .rodata.standin_nro, "a"
    .balign 16
    .global kStandInNro
    .global kStandInNroEnd
kStandInNro:
    .incbin STANDIN_NRO /* (the Makefile names it: the Switch 2's, or the Switch 1's) */
kStandInNroEnd:
    .byte 0
