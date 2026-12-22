// Synthetic, console-key-free regression fixture for sparse NCA sections. Uses only
// invented bytes and a deterministic fake AES key, not a real game or key file.
// gcc -O2 -I../runtime -I. -o nsp_sparse_test nsp_sparse_test.c
#define NX2_NSP_PC
#include "../runtime/nsp.c"
#include <assert.h>

static void w16(u8 *p, u16 v) { memcpy(p, &v, 2); }
static void w32(u8 *p, u32 v) { memcpy(p, &v, 4); }
static void w64(u8 *p, u64 v) { memcpy(p, &v, 8); }
static void write_at(FILE *f, u64 at, const u8 *b, size_t n) {
    assert(!fseeko(f, (off_t)at, SEEK_SET));
    assert(fwrite(b, 1, n, f) == n);
    assert(!fflush(f));
}
static void entry(u8 *p, u64 virt, u64 phys, u32 hole) {
    w64(p, virt); w64(p + 8, phys); w32(p + 16, hole);
}
static void node_header(u8 *p, u32 index, u32 count, u64 end) {
    w32(p, index); w32(p + 4, count); w64(p + 8, end);
}
int main(void) {
    scratch = malloc(CHUNK + 64); assert(scratch);
    NspFile file = {0}; Nca nca = {0}; Sec s = {0};
    file.pc.f = tmpfile(); assert(file.pc.f);
    nca.file = &file; nca.base = 0x1000; nca.size = 0x9000; nca.has_key = 1;
    file.size = file.pc.size = nca.base + nca.size;
    for (int i = 0; i < 16; i++) nca.key[i] = (u8)(i * 7 + 1);
    assert(!fseeko(file.pc.f, (off_t)file.size - 1, SEEK_SET)); assert(fputc(0, file.pc.f) != EOF); fflush(file.pc.f);
    const u64 phys = 0x800, table = 0x400, logical = 0x2000, length = 0x200;
    const u16 gen = 7;
    u8 *fh = nca.h + 0x400;
    w32(nca.h + 0x240, logical / 0x200); w32(nca.h + 0x244, (logical + length) / 0x200);
    fh[2] = 1; fh[3] = 2; fh[4] = 3;
    w64(fh + 0x48, length); w32(fh + 0x140, 0x01020304); w32(fh + 0x144, 0x11223344);
    w64(fh + 0x148, table); w64(fh + 0x150, 2 * SPARSE_NODE);
    memcpy(fh + 0x158, "BKTR", 4); w32(fh + 0x15C, 1); w32(fh + 0x160, 3);
    w64(fh + 0x168, phys); w16(fh + 0x170, gen);
    Sec crypto = { .nca = &nca };
    for (int k = 0; k < 8; k++) crypto.ctr[k] = fh[0x147 - k];
    u8 node[SPARSE_NODE] = {0};
    node_header(node, 0, 1, length);
    ctr_crypt(&crypto, node, sizeof node, phys + table, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table, node, sizeof node);
    memset(node, 0, sizeof node); node_header(node, 0, 3, length);
    entry(node + 16, 0, 0x80, 0); entry(node + 36, 0x80, 0, 1); entry(node + 56, 0x100, 0x200, 0);
    ctr_crypt(&crypto, node, sizeof node, phys + table + SPARSE_NODE, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table + SPARSE_NODE, node, sizeof node);
    u8 expected[length], raw[length], out[length];
    for (size_t i = 0; i < length; i++) expected[i] = (u8)(i * 3 + 5);
    memcpy(raw, expected, length); ctr_crypt(&crypto, raw, length, logical, 0, 0);
    write_at(file.pc.f, nca.base + phys + 0x80, raw, 0x80);
    write_at(file.pc.f, nca.base + phys + 0x200, raw + 0x100, 0x100);
    memset(raw + 0x80, 0, 0x80); ctr_crypt(&crypto, raw, length, logical, 0, 0);
    assert(!sec_open(&s, &nca, 0)); assert(s.sparse && s.sparse_count == 3);
    assert(!sec_raw(&s, 0, out, length, 0, 0)); assert(!memcmp(out, raw, length));
    // Reads spanning mapped ranges, holes, and unaligned offsets.
    assert(!sec_raw(&s, 0x70, out, 0xB5, 0, 0)); assert(!memcmp(out, raw + 0x70, 0xB5));
    assert(sec_raw(&s, length - 1, out, 2, 0, 0));
    nx2_big_free(s.sparse_extents);
    // A deliberately empty base section maps no extents and returns ciphertext zeros.
    w32(fh + 0x160, 0); assert(!sec_open(&s, &nca, 0)); assert(!s.sparse_count);
    assert(!sparse_cipher_read(&s, 0, out, length)); for (size_t i = 0; i < length; i++) assert(!out[i]);
    // A malformed entry count must fail closed instead of reading beyond its NCA.
    w32(fh + 0x160, 0xffffffff); assert(sec_open(&s, &nca, 0));
    // A table that spans two leaf buckets: only the last range of the first
    // leaf and the first range of the second leaf contain data.
    nca.size = 0x10000; file.size = file.pc.size = nca.base + nca.size;
    assert(!fseeko(file.pc.f, (off_t)file.size - 1, SEEK_SET)); assert(fputc(0, file.pc.f) != EOF); fflush(file.pc.f);
    const u32 first = SPARSE_PER_LEAF, total = first + 1;
    const u64 split = (u64)first * 16, virtual_end = (split + 16 + 511) & ~511ull;
    fh[4] = 1; w32(nca.h + 0x244, (logical + virtual_end) / 0x200); w64(fh + 0x48, virtual_end);
    w64(fh + 0x150, 3 * SPARSE_NODE); w32(fh + 0x160, total);
    memset(node, 0, sizeof node); node_header(node, 0, 2, virtual_end);
    w64(node + 16, 0); w64(node + 24, split);
    ctr_crypt(&crypto, node, sizeof node, phys + table, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table, node, sizeof node);
    memset(node, 0, sizeof node); node_header(node, 0, first, split);
    for (u32 k = 0; k < first; k++) entry(node + 16 + k * 20, (u64)k * 16, 0x80, k != first - 1);
    ctr_crypt(&crypto, node, sizeof node, phys + table + SPARSE_NODE, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table + SPARSE_NODE, node, sizeof node);
    memset(node, 0, sizeof node); node_header(node, 1, 1, virtual_end);
    entry(node + 16, split, 0x200, 0);
    ctr_crypt(&crypto, node, sizeof node, phys + table + 2 * SPARSE_NODE, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table + 2 * SPARSE_NODE, node, sizeof node);
    memset(raw, 0xA5, 16); write_at(file.pc.f, nca.base + phys + 0x80, raw, 16);
    memset(raw, 0x5A, (size_t)(virtual_end - split)); write_at(file.pc.f, nca.base + phys + 0x200, raw, virtual_end - split);
    assert(!sec_open(&s, &nca, 0)); assert(s.sparse_count == total);
    assert(!sec_raw(&s, split - 32, out, 48, 0, 0));
    for (int k = 0; k < 48; k++) assert(out[k] == (k < 16 ? 0 : k < 32 ? 0xA5 : 0x5A));
    nx2_big_free(s.sparse_extents);
    // Malformed virtual or physical mappings are rejected.
    memset(node, 0, sizeof node); node_header(node, 1, 1, virtual_end);
    entry(node + 16, split, nca.size, 0);
    ctr_crypt(&crypto, node, sizeof node, phys + table + 2 * SPARSE_NODE, 1, (u32)gen << 16);
    write_at(file.pc.f, nca.base + phys + table + 2 * SPARSE_NODE, node, sizeof node);
    assert(sec_open(&s, &nca, 0));
    // The ordinary (non-sparse) section path still performs direct reads.
    memset(fh + 0x148, 0, 0x30); w32(nca.h + 0x244, (logical + length) / 0x200); w64(fh + 0x48, length);
    write_at(file.pc.f, nca.base + logical, expected, length);
    assert(!sec_open(&s, &nca, 0)); assert(!s.sparse);
    assert(!sec_raw(&s, 1, out, length - 1, 0, 0)); assert(!memcmp(out, expected + 1, length - 1));
    // A sparse base package with no executable must not get a fake ExeFS
    // stream; its metadata can still be listed before the update supplies code.
    Opened sparse_base = {0}; sparse_base.sparse_program = 1;
    u32 root, exe, rom, meta_size; u64 meta_at;
    assert(!package_tree("base", &sparse_base, NULL, NULL, &root, &exe, &rom));
    assert(root != NONE && exe == NONE && rom == NONE);
    assert(!package_facts(&sparse_base, "synthetic.xci", &meta_at, &meta_size));
    assert(meta_size > 0 && nstreams == 1);
    nx2_big_free(t.pool); nx2_big_free(t.dirs); nx2_big_free(t.files); nx2_big_free(t.children); free(facts);
    fclose(file.pc.f); free(scratch); puts("sparse NCA tests passed"); return 0;
}
