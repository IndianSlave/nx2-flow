// rom32's reads tried on a computer: host_test <rom32.map> <game.nsp> <out> <at> <size> [<at> <size>...]: each stretch of the
// game's RomFS image as rom32 gives it, one after another in <out> (compared with tools' own reading of the NSP).
#define ROM32_HOST_TEST 1
#include "rom32.c"
int main(int argc, char **argv) {
    if (argc < 6) return 2;
    host_map = argv[1], host_nsp[0] = argv[2];
    if (!open_all()) return 1;
    FILE *out = fopen(argv[3], "wb");
    static u8 buf[1 << 22];
    for (int k = 4; k + 1 < argc; k += 2) {
        const u64 at = strtoull(argv[k], 0, 0);
        const u32 n = (u32)strtoul(argv[k + 1], 0, 0);
        const u32 rc = rom_read(at, buf, n);
        if (rc) { printf("read %llx %x: %x\n", at, n, rc); return 3; }
        fwrite(buf, 1, n, out);
    }
    fclose(out);
    printf("ok\n");
    return 0;
}
