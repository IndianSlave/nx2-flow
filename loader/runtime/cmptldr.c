// Nintendo's own patches for a Switch game, made as the Switch 2 makes them (game.cfg nintendo_patches).
//
// On a Switch 2 the system program cmptldr (0400000000000052) patches every Switch game as its process is made: it reads the
// game's main and changes words of its code, with one of its routines chosen by the game's program id (or the version of Unity
// or Unreal in it). They are what Nintendo does for each game so that it runs on the Switch 2's cores. A game the loader starts
// is never one the system made a process for: the process is the host's, whose main cmptldr patched as the host's, and the game's
// main is loaded here afterwards. So it went without them. (LayeredFS is the same: the game's process is the title's, under the
// title's program id.)
//
// Here the console's own cmptldr is run on the game's main, in this program, before main is given its access: cmptldr's main is
// read through kaiHEN's fsp-ldr (nothing of it is kept or written anywhere), checked to be a build whose places are known, mapped
// as code of this program and called at the function behind its PatchProcess, with the game's program id and where its parts
// are. In the system it reaches the game's memory through svcMapProcessMemory and svcUnmapProcessMemory, each in a small function
// of its own: those two are made to jump to this file's, which hand it the game's image where the loader unpacked it. Its other
// system calls (svcUnmapProcessMemory's own and CloseHandle on the process handle) are made to answer success. It writes the
// game's code in place; nothing else of the game is handed to it.
//
// The places of a build (the function, its two helpers) were found by the SeedSwap project, which runs the same file in an
// interpreter of its own; they are facts of Nintendo's file, and this file's code is nx2-flow's.
#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "nx2.h"

#define CMPTLDR_PROGRAM 0x0400000000000052ull
#define FAKE_BASE 0x4657c05000ull  // (where the game's main is said to be: cmptldr only reads and writes it through the helpers)

typedef struct {
    const char *version;
    u8 sha256[32];      // (of cmptldr's main as the system has it: the NSO file)
    u32 worker;         // the function behind PatchProcess
    u32 map_helper;     // its svcMapProcessMemory
    u32 unmap_helper;   // its svcUnmapProcessMemory
} Build;

static const Build kBuilds[] = {
    {"23.0.1",
     {0x36, 0x37, 0xfe, 0xaf, 0x1b, 0xcd, 0x9e, 0x1e, 0x1d, 0xc2, 0xcd, 0x7e, 0x15, 0x53, 0x28, 0x3f,
      0x7b, 0x8c, 0x9b, 0xec, 0x2b, 0xc4, 0x13, 0xf8, 0xc7, 0xff, 0x6f, 0x9a, 0x21, 0x02, 0xd9, 0xd3},
     0x8560, 0x2bae0, 0x2ba90},
};

static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u64 rd64(const u8 *p) { return (u64)rd32(p) | (u64)rd32(p + 4) << 32; }
static void wr32(u8 *p, u32 v) { memcpy(p, &v, 4); }
static void wr64(u8 *p, u64 v) { memcpy(p, &v, 8); }

int nx2_unpack_lz4(const u8 *src, u64 n, u8 *out, u64 out_size);  // (game.c's)

// ---------------------------------------------------------------- cmptldr's main, from the system

// kaiHEN's fsp-ldr: the homebrew loader's override when there is one, else asked of HEN (its homebrew session, through ldr:ro).
static Result loader_root(Service *out) {
    Handle h = smGetServiceOverride(smEncodeName("fsp-ldr"));
    if (h != INVALID_HANDLE) {
        serviceCreate(out, h);
        out->own_handle = 0;
        return 0;
    }
    const Handle ro_handle = smGetServiceOverride(smEncodeName("ldr:ro"));
    if (ro_handle == INVALID_HANDLE) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
    Service ro, hen;
    serviceCreate(&ro, ro_handle);
    ro.own_handle = 0;
    Handle hen_handle = INVALID_HANDLE;
    const u64 pid = 0;
    Result rc = serviceDispatchIn(&ro, 65004, pid, .in_send_pid = true, .out_handle_attrs = {SfOutHandleAttr_HipcCopy},
                                  .out_handles = &hen_handle);
    if (R_FAILED(rc)) return rc;
    serviceCreate(&hen, hen_handle);
    h = INVALID_HANDLE;
    rc = serviceDispatch(&hen, 23, .out_handle_attrs = {SfOutHandleAttr_HipcCopy}, .out_handles = &h);  // (GetLoaderRoot)
    serviceClose(&hen);
    if (R_FAILED(rc)) return rc;
    serviceCreate(out, h);
    return 0;
}

static u8 *read_cmptldr(u64 *size) {
    Service ldr;
    Result rc = loader_root(&ldr);
    if (R_FAILED(rc)) {
        nx2_log("[cmpt] kaiHEN's fsp-ldr can't be had (%x): Nintendo's patches can't be made\n", (u64)rc);
        return NULL;
    }
    const struct {
        u8 attributes;
        u8 storage;
        u8 pad[6];
        u64 program;
    } in = {1, NcmStorageId_BuiltInSystem, {0}, CMPTLDR_PROGRAM};
    static u8 code_info[0x1a4];
    FsFileSystem code;
    memset(&code, 0, sizeof code);
    rc = serviceDispatchIn(&ldr, 0, in, .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_Out}, .buffers = {{code_info, sizeof code_info}},
                           .out_num_objects = 1, .out_objects = &code.s);
    serviceClose(&ldr);
    if (R_FAILED(rc)) {
        nx2_log("[cmpt] cmptldr's code can't be opened (%x)\n", (u64)rc);
        return NULL;
    }
    FsFile f;
    s64 fsize = 0;
    u8 *buf = NULL;
    rc = fsFsOpenFile(&code, "/main", FsOpenMode_Read, &f);
    if (R_SUCCEEDED(rc)) {
        rc = fsFileGetSize(&f, &fsize);
        if (R_SUCCEEDED(rc) && fsize > 0x100 && fsize < (16 << 20) && (buf = nx2_big_alloc((u64)fsize, 0))) {
            u64 got = 0;
            rc = fsFileRead(&f, 0, buf, (u64)fsize, FsReadOption_None, &got);
            if (R_SUCCEEDED(rc) && got != (u64)fsize) rc = MAKERESULT(Module_Libnx, LibnxError_IoError);
        }
        fsFileClose(&f);
    }
    fsFsClose(&code);
    if (!buf || R_FAILED(rc)) {
        nx2_log("[cmpt] cmptldr's main can't be read (%x, %u bytes)\n", (u64)rc, (u64)fsize);
        if (buf) nx2_big_free(buf);
        return NULL;
    }
    *size = (u64)fsize;
    return buf;
}

// ---------------------------------------------------------------- the game's image, handed to cmptldr

static u8 *g_game;      // (the game's main as the loader unpacked it)
static u64 g_game_size;
static int g_maps;

static u32 map_game(u64 *out, u32 handle, u64 remote, u64 size) {
    (void)handle;
    if (remote < FAKE_BASE || remote - FAKE_BASE > g_game_size || size > g_game_size - (remote - FAKE_BASE)) return 0xd401;
    *out = (u64)(g_game + (remote - FAKE_BASE));
    g_maps++;
    return 0;
}
static u32 unmap_game(u64 local, u32 handle, u64 remote, u64 size) {
    (void)local, (void)handle, (void)remote, (void)size;
    return 0;  // (the window is the image itself: nothing to put back)
}

typedef u32 (*Worker)(u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64);
typedef struct {
    Worker worker;
    u64 args[21];
    u32 result;
    volatile int done;
} Call;
static void call_thread(void *arg) {
    Call *c = arg;
    const u64 *a = c->args;
    c->result = c->worker(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15], a[16],
                          a[17], a[18], a[19], a[20]);
    c->done = 1;
}

// (a sum of each page of the game's image, before and after: how much cmptldr changed, and where)
static u32 page_sum(const u8 *p, u64 n) {
    u32 h = 2166136261u;
    for (u64 i = 0; i + 4 <= n; i += 4) h = (h ^ rd32(p + i)) * 16777619u;
    return h;
}

// ---------------------------------------------------------------- the call

int nx2_cmpt_patch(u8 *img, const u64 mem[3], const u64 size[3], u32 api_off, u32 api_size, u64 program_id) {
    u64 file_size = 0;
    u8 *file = read_cmptldr(&file_size);
    if (!file) return -1;
    u8 digest[32];
    sha256CalculateHash(digest, file, file_size);
    const Build *b = NULL;
    for (unsigned k = 0; k < sizeof kBuilds / sizeof *kBuilds; k++)
        if (!memcmp(digest, kBuilds[k].sha256, 32)) b = &kBuilds[k];
    if (!b) {
        nx2_log("[cmpt] the system's cmptldr is a build this doesn't know (its sum begins %x): no patches made\n",
                (u64)(digest[0] << 24 | digest[1] << 16 | digest[2] << 8 | digest[3]));
        nx2_big_free(file);
        return -1;
    }
    // Its main unpacked, with its bss, a page of its own for what it takes for its thread's (TLS: the system gives it one of its
    // own; here it would be this program's thread's, libnx's), and a page after that for the two jumps out of it.
    const u32 flags = rd32(file + 0x0C);
    u64 cm[3], cs[3];
    for (int s = 0; s < 3; s++) cm[s] = rd32(file + 0x10 + s * 0x10 + 4), cs[s] = rd32(file + 0x10 + s * 0x10 + 8);
    const u64 page = 0x1000, bss = rd32(file + 0x3C);
    const u64 tls = (cm[2] + cs[2] + bss + page - 1) & ~(page - 1);
    const u64 data_end = tls + page;
    const u64 total = data_end + page;
    if (cm[0] || (cm[1] & (page - 1)) || (cm[2] & (page - 1)) || cm[1] < cs[0] || cm[2] < cm[1] + cs[1] || b->worker >= cs[0] ||
        b->map_helper + 4 > cs[0] || b->unmap_helper + 4 > cs[0]) {
        nx2_log("[cmpt] cmptldr's main isn't of the shape expected\n");
        nx2_big_free(file);
        return -1;
    }
    u8 *code = nx2_big_alloc(total, 0);
    if (!code) {
        nx2_log("[cmpt] no memory for cmptldr's %u KB\n", total >> 10);
        nx2_big_free(file);
        return -1;
    }
    memset(code, 0, total);
    int bad = 0;
    for (int s = 0; s < 3 && !bad; s++) {
        const u64 off = rd32(file + 0x10 + s * 0x10), packed = rd32(file + 0x60 + s * 4);
        if (!(flags >> s & 1)) bad = off + cs[s] > file_size || (memcpy(code + cm[s], file + off, cs[s]), 0);
        else bad = off + packed > file_size || nx2_unpack_lz4(file + off, packed, code + cm[s], cs[s]);
    }
    nx2_big_free(file);
    virtmemLock();
    u8 *at = virtmemFindCodeMemory(total, page);
    VirtmemReservation *rv = at ? virtmemAddReservation(at, total) : NULL;
    virtmemUnlock();
    if (bad || !rv) {
        nx2_log("[cmpt] cmptldr's main can't be unpacked or placed\n");
        nx2_big_free(code);
        return -1;
    }
    // Its relocations, as its own start would make them, for where it is mapped (only relative ones: it imports nothing).
    const u64 mod0 = rd32(code + 4);
    const u64 dyn = mod0 + (s64)(s32)rd32(code + mod0 + 4);
    u64 rela = 0, rela_size = 0, relr = 0, relr_size = 0;
    for (u64 d = dyn; d + 16 <= data_end && rd64(code + d); d += 16) {
        const u64 tag = rd64(code + d), v = rd64(code + d + 8);
        if (tag == 7) rela = v;
        else if (tag == 8) rela_size = v;
        else if (tag == 36) relr = v;
        else if (tag == 35) relr_size = v;
    }
    for (u64 i = 0; rela && i + 24 <= rela_size && !bad; i += 24) {
        const u64 where = rd64(code + rela + i), info = rd64(code + rela + i + 8), add = rd64(code + rela + i + 16);
        if ((u32)info == 1027 && where + 8 <= data_end) wr64(code + where, (u64)at + add);
        else if ((u32)info) bad = 1;  // (a relocation of a kind it shouldn't have: not run)
    }
    for (u64 i = 0, where = 0; relr && i + 8 <= relr_size && !bad; i += 8) {
        const u64 e = rd64(code + relr + i);
        if (!(e & 1)) {
            if (e + 8 > data_end) { bad = 1; break; }
            wr64(code + e, rd64(code + e) + (u64)at);
            where = e + 8;
        } else {
            for (unsigned bit = 0; bit < 63; bit++)
                if (e >> (bit + 1) & 1 && where + 8 * bit + 8 <= data_end) wr64(code + where + 8 * bit, rd64(code + where + 8 * bit) + (u64)at);
            where += 8 * 63;
        }
    }
    // The two helpers jump to this file's functions (through the page after its data), and its other system calls answer success.
    u8 *jumps = code + data_end;
    const u64 targets[2] = {(u64)map_game, (u64)unmap_game};
    const u32 helpers[2] = {b->map_helper, b->unmap_helper};
    for (int k = 0; k < 2; k++) {
        u8 *j = jumps + 16 * k;
        wr32(j, 0x58000050u);      // ldr x16, #8
        wr32(j + 4, 0xd61f0200u);  // br x16
        wr64(j + 8, targets[k]);
        const s64 delta = (s64)(data_end + 16 * k) - (s64)helpers[k];
        wr32(code + helpers[k], 0x14000000u | ((u32)(delta >> 2) & 0x03ffffffu));  // b <jump>
    }
    unsigned calls = 0, others = 0, tls_reads = 0, tls_far = 0;
    for (u64 o = 0; o + 4 <= cs[0]; o += 4) {
        const u32 w = rd32(code + o);
        if ((w & 0xffffffe0u) == 0xd53bd060u) {  // mrs xN, tpidrro_el0: made adr xN, <its own page> (zeros, as the interpreter's)
            const s64 d = (s64)tls - (s64)o;
            if (d < (1 << 20)) wr32(code + o, 0x10000000u | ((u32)d & 3) << 29 | ((u32)(d >> 2) & 0x7ffffu) << 5 | (w & 31)), tls_reads++;
            else tls_far++;
            continue;
        }
        if ((w & 0xffe0001fu) != 0xd4000001u) continue;
        const u32 n = (w >> 5) & 0xffff;
        calls++;
        if (n == 0x75 || n == 0x16) wr32(code + o, 0xd2800000u);  // mov x0, #0
        else others++, wr32(code + o, 0x52800000u | (0xe401u << 5));  // mov w0, #0xe401 (refused, never the kernel's)
    }
    if (tls_far) {
        nx2_log("[cmpt] cmptldr reads its thread's memory too far from its own page (%u places): not run\n", (u64)tls_far);
        virtmemLock(), virtmemRemoveReservation(rv), virtmemUnlock();
        nx2_big_free(code);
        return -1;
    }
    const Handle self = envGetOwnProcessHandle() != INVALID_HANDLE ? envGetOwnProcessHandle() : CUR_PROCESS_HANDLE;
    armDCacheFlush(code, total);
    Result rc = svcMapProcessCodeMemory(self, (u64)at, (u64)code, total);
    if (R_SUCCEEDED(rc)) rc = svcSetProcessMemoryPermission(self, (u64)at, cm[1], Perm_Rx);
    if (R_SUCCEEDED(rc) && cs[1]) rc = svcSetProcessMemoryPermission(self, (u64)at + cm[1], (cm[2] - cm[1]), Perm_R);
    if (R_SUCCEEDED(rc)) rc = svcSetProcessMemoryPermission(self, (u64)at + cm[2], data_end - cm[2], Perm_Rw);
    if (R_SUCCEEDED(rc)) rc = svcSetProcessMemoryPermission(self, (u64)at + data_end, page, Perm_Rx);
    if (R_FAILED(rc)) {
        nx2_log("[cmpt] cmptldr can't be mapped as code (%x)\n", (u64)rc);
        svcUnmapProcessCodeMemory(self, (u64)at, (u64)code, total);
        virtmemLock(), virtmemRemoveReservation(rv), virtmemUnlock();
        nx2_big_free(code);
        return -1;
    }
    armICacheInvalidate(at, total);

    // What of the game's image changed, page by page.
    const u64 image_size = mem[2] + size[2], pages = (image_size + page - 1) / page;
    u32 *before = nx2_big_alloc((pages * 4 + page - 1) & ~(page - 1), 0);
    for (u64 p = 0; before && p < pages; p++) before[p] = page_sum(img + p * page, p * page + page <= image_size ? page : image_size - p * page);
    g_game = img, g_game_size = image_size, g_maps = 0;
    // The arguments as the PatchProcess handler gives them to it: the process handle, the program id, then the main module's
    // place and parts (in registers, then on the stack), no second module, and that the game is 64-bit.
    static Call call;
    memset(&call, 0, sizeof call);
    call.worker = (Worker)(at + b->worker);
    u64 *a = call.args;
    a[0] = 0, a[1] = 0xbeef, a[2] = program_id, a[3] = 0, a[4] = FAKE_BASE, a[5] = mem[0], a[6] = size[0], a[7] = mem[1];
    a[8] = size[1], a[9] = mem[2], a[10] = size[2], a[11] = api_off, a[12] = api_size;  // (a[13..19]: no second module)
    a[20] = 1;
    Thread t;
    const u64 started = armGetSystemTick();
    rc = threadCreate(&t, call_thread, &call, NULL, 0x100000, 0x2c, -2);
    if (R_SUCCEEDED(rc)) rc = threadStart(&t);
    int waited_out = 0;
    if (R_SUCCEEDED(rc)) {
        // (at most a minute: the system takes about a second for a large game; far longer is a loop, and the game is let go on)
        waited_out = R_FAILED(waitSingleHandle(t.handle, 60000000000ull));
        if (!waited_out) threadClose(&t);
    }
    const u64 ms = armTicksToNs(armGetSystemTick() - started) / 1000000;
    unsigned changed = 0, outside = 0;
    for (u64 p = 0; before && p < pages && !waited_out; p++) {
        const u64 n = p * page + page <= image_size ? page : image_size - p * page;
        if (page_sum(img + p * page, n) != before[p]) {
            changed++;
            if (p * page + n > mem[0] + size[0]) outside++;
        }
    }
    if (before) nx2_big_free(before);
    if (R_FAILED(rc)) nx2_log("[cmpt] its thread can't be started (%x)\n", (u64)rc);
    else if (waited_out) nx2_log("[cmpt] cmptldr %s hasn't ended after a minute: the game goes on as it is now\n", b->version);
    else if (call.result) nx2_log("[cmpt] cmptldr %s answered %x for %016lx (%u ms): nothing is said to be made\n", b->version, (u64)call.result, program_id, ms);
    else if (!changed) nx2_log("[cmpt] cmptldr %s has no patches for %016lx (%u ms, %d windows)\n", b->version, program_id, ms, (s64)g_maps);
    else nx2_log("[cmpt] Nintendo's patches for %016lx made by the system's cmptldr %s: %u pages of main changed%s (%u ms)\n", program_id,
                 b->version, (u64)changed, outside ? ", some outside its code" : "", ms);
    nx2_log("[cmpt] (%u of its system calls answered here, %u reads of its thread's memory given its own page)\n", (u64)calls, (u64)tls_reads);
    if (others) nx2_log("[cmpt] (%u of cmptldr's %u system calls were of a kind not expected: answered with a refusal)\n", (u64)others, (u64)calls);
    if (!waited_out) {
        svcUnmapProcessCodeMemory(self, (u64)at, (u64)code, total);
        virtmemLock(), virtmemRemoveReservation(rv), virtmemUnlock();
        nx2_big_free(code);
    }
    return R_SUCCEEDED(rc) && !waited_out && !call.result ? (int)changed : -1;
}
