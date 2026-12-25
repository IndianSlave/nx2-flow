// The ways a mod's static hook leaves main's code (loader/runtime/xmod.h), on words written by hand.
//   gcc -Wall -Wextra -fsanitize=address,undefined -o xmod_test loader/tests/xmod_test.c && ./xmod_test
#include "../runtime/xmod.h"
#include <stdio.h>
#include <stdlib.h>

static int bad;
#define CHECK(c) do { if (!(c)) printf("line %d: %s\n", __LINE__, #c), bad++; } while (0)
static uint32_t adrp16(uint64_t at, int64_t to) {
    const int64_t pages = (to >> 12) - (int64_t)(at >> 12);
    return 0x90000010u | (uint32_t)(pages & 3) << 29 | (uint32_t)(pages >> 2 & 0x7FFFF) << 5;
}

int main(void) {
    const uint64_t size = 0x4000;
    uint8_t *code = malloc(size);  // (its exact size: a read past its end is an error the sanitizer says)
    for (uint64_t a = 0; a < size; a += 4) memcpy(code + a, &(uint32_t){0xD503201Fu}, 4);  // nop
    int64_t to;
    int link;
    CHECK(!nx2_code_goes_to(code, 0, size, &to, &link));
    CHECK(nx2_ways_past(code, size, 0x10000) == 0);
    memcpy(code + 0x100, &(uint32_t){0x14000000u | 0x20000 / 4}, 4);  // b +0x20000
    CHECK(nx2_code_goes_to(code, 0x100, size, &to, &link) && to == 0x20100 && !link);
    memcpy(code + 0x200, &(uint32_t){0x94000000u | 0x30000 / 4}, 4);  // bl +0x30000
    CHECK(nx2_code_goes_to(code, 0x200, size, &to, &link) && to == 0x30200 && link);
    memcpy(code + 0x300, &(uint32_t){0x14000000u | (-0x80 / 4 & 0x3FFFFFF)}, 4);  // b -0x80
    CHECK(nx2_code_goes_to(code, 0x300, size, &to, &link) && to == 0x280 && !link);
    CHECK(nx2_ways_past(code, size, 0x10000) == 2);
    CHECK(nx2_ways_past(code, size, 0x30000) == 1);
    CHECK(nx2_ways_past(code, size, 0x40000) == 0);
    // a bridge 3 GB away, one backwards, and one cut by the code's end
    const int64_t far_to = 0xC0123458ll;
    const uint32_t bridge[3] = {adrp16(0x1ABC, far_to), 0x91000210u | (uint32_t)(far_to & 0xFFF) << 10, 0xD61F0200u};
    memcpy(code + 0x1ABC, bridge, 12);
    CHECK(nx2_code_goes_to(code, 0x1ABC, size, &to, &link) && to == far_to && !link);
    CHECK(nx2_ways_past(code, size, 0xC0000000ull) == 1);
    const int64_t back = -0x5FF8;
    const uint32_t behind[3] = {adrp16(0x2000, back), 0x91000210u | (uint32_t)(back & 0xFFF) << 10, 0xD61F0200u};
    memcpy(code + 0x2000, behind, 12);
    CHECK(nx2_code_goes_to(code, 0x2000, size, &to, &link) && to == back);
    memcpy(code + size - 8, bridge, 8);
    CHECK(!nx2_code_goes_to(code, size - 8, size, &to, &link));
    CHECK(!nx2_code_goes_to(code, size, size, &to, &link));
    // a conditional branch and a "cbz" aren't ways out
    memcpy(code + 0x400, &(uint32_t){0x54000040u}, 4), memcpy(code + 0x404, &(uint32_t){0x34000040u}, 4);
    CHECK(!nx2_code_goes_to(code, 0x400, size, &to, &link) && !nx2_code_goes_to(code, 0x404, size, &to, &link));
    free(code);
    printf(bad ? "xmod: %d wrong\n" : "xmod: passed\n", bad);
    return bad != 0;
}
