#pragma once
// A mod's static hook as its patch leaves it in main's code (exlaunch's EXL_STATIC_HOOKS): a branch (b, bl), or a bridge of three
// words for a module further than a branch reaches (adrp x16; add x16, x16, #lo; br x16; the adrp reaches 4 GB either way). game.c
// counts those that go past main's end, whole.c sends each to where the mod's module is mapped. No console code, for the test in
// loader/tests/xmod_test.c.
#include <stdint.h>
#include <string.h>

// Whether the word at `a` of a module's code (`text`, `size` bytes) begins a way to `*target`, both from the module's start; and
// whether it is a call (`*link`), which must stay one.
static inline int nx2_code_goes_to(const uint8_t *text, uint64_t a, uint64_t size, int64_t *target, int *link) {
    uint32_t w[3] = {0};
    if (a + 4 > size) return 0;
    memcpy(w, text + a, a + 12 <= size ? 12 : 4);
    *link = 0;
    if ((w[0] & 0x7C000000u) == 0x14000000u) {  // b, bl
        *link = w[0] >> 31;
        *target = (int64_t)a + (int64_t)((int32_t)(w[0] << 6) >> 6) * 4;
        return 1;
    }
    if ((w[0] & 0x9F00001Fu) == 0x90000010u && (w[1] & 0xFFC003FFu) == 0x91000210u && w[2] == 0xD61F0200u) {
        const uint32_t imm21 = (w[0] >> 5 & 0x7FFFFu) << 2 | (w[0] >> 29 & 3u);  // (pages of 4 KB, signed)
        *target = (int64_t)(a & ~0xFFFull) + ((int64_t)((int32_t)(imm21 << 11) >> 11) * 4096) + (int64_t)(w[1] >> 10 & 0xFFFu);
        return 1;
    }
    return 0;
}
// How many of a module's ways lead past its own end (its bss counted), where the console's loader puts the modules after it
static inline uint32_t nx2_ways_past(const uint8_t *text, uint64_t size, uint64_t end) {
    uint32_t n = 0;
    for (uint64_t a = 0; a + 4 <= size; a += 4) {
        int64_t to;
        int link;
        if (nx2_code_goes_to(text, a, size, &to, &link) && to >= (int64_t)end && to < (int64_t)end + (256ll << 20)) n++;
    }
    return n;
}
