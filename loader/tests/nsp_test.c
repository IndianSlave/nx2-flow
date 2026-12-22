// Reads a game's file on a PC with the game loader's own reader (runtime/nsp.c): opens an NSP or an XCI (its update and add-on
// content beside it, as on the card), lays its package out, and reads pieces of every stream of it through the decryption.
// No game's data is here: it is run with a file of one's own.
//   gcc -O2 -w -I../runtime -I. -o nsp_test nsp_test.c
//   NXKEYS=prod.keys ./nsp_test "game.xci"          (or "game.xci#<title id>", one game of several)
#define NX2_NSP_PC
#include "../runtime/nsp.c"

int main(int argc, char **argv) {
    const char *keys = getenv("NXKEYS");
    u8 *toc;
    u64 toc_size, size;
    u32 packages;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2 || !keys || nx2_nsp_build(argv[1], keys, &toc, &toc_size, &packages, &size)) return puts("FAILED"), 1;
    printf("%u packages; its program: ", packages);
    PfsEntry in[16];
    Sec *exefs = with_update ? &update.exefs : &game.exefs;
    const int n = pfs0_list(rd_sec_data, exefs, in, 16);
    for (int k = 0; k < n; k++) {
        u8 head[0x100];
        if (strcmp(in[k].name, "main.npdm")) continue;
        sec_data(exefs, in[k].at, head, sizeof head);
        printf("%s\n", head[12] & 1 ? "64-bit" : "32-bit");
    }
    static u8 buf[1 << 20];
    u64 bad = 0, good = 0;
    for (u32 s = 1; s < nstreams; s++) {
        const Sec *q = streams[s];
        const u64 all = q->packed ? q->usize : q->patch ? q->psize : q->data_size;
        for (int k = 0; k < 12; k++) {
            const u64 at = all / 12 * k, len = all - at < sizeof buf ? all - at : sizeof buf;
            if (nx2_nsp_read(((u64)s << STREAM_SHIFT) + at, buf, len)) bad++;
            else good++;
        }
    }
    printf("%llu reads right, %llu wrong\n", (unsigned long long)good, (unsigned long long)bad);
    return bad != 0;
}
