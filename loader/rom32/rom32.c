// SPDX-License-Identifier: GPL-2.0-or-later

// rom32: a 32-bit game's files given to it from its NSP on the card, with nothing unpacked but its code.
//
// A 32-bit game can't run in the game loader's process (64-bit, made so when it was created), so nx2-flow starts it in place of
// an installed title: its exefs/ goes where Atmosphère (kaiHEN, on a Switch 2) takes a title's code, with its own main.npdm,
// which makes the process 32-bit. Its RomFS isn't unpacked: this module is put in that exefs/ as one more subsdk, and the game's
// own SDK hands it every message to a service:
//
//   The SDK's nn::sf::hipc::SendSyncRequest(handle, message, size) is exported and called through its PLT, and rtld resolves a
//   name by the modules in their load order (rtld, main, subsdk0..9, sdk): defined here too, in a subsdk, it is this one that the
//   whole game calls. Whatever isn't the game's files goes to the kernel as the SDK's own function sends it (svc 0x21, or 0x22
//   for a message outside the thread's buffer), with the same answer.
//
// The game's files: the SDK asks the file system service (fsp-srv, a domain) for "the data storage of the current process"
// (command 200), which would be the title's. It is answered here with an object of this module's own id in the domain
// (ROM_OBJECT, as the game loader's rom.c does), and that object's reads are served from the NSP: rom32.map, written by
// nx2-flow with the console's keys, says where each stretch of the RomFS image is in the NSP's file (or its update's) and how it
// is encrypted (AES-CTR: key, the counter's upper half, the stretch's place in its NCA). The NSP is read through the same
// session (the SD card's file system opened in the game's domain: the game's main.npdm, as nx2-flow writes it, allows it).
//
// No C library, no thread-local storage of its own: it runs on the game's threads, inside their calls to the SDK. What it does is
// written to sdmc:/nx2-flow/rom32-log.txt (and to the debugger's output, svcOutputDebugString).

#include "aes.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

#define MAP_PATH "/nx2-flow/rom32.map"
#define LOG_PATH "/nx2-flow/rom32-log.txt"
#define ROM_OBJECT 0x4E583200u   // (the storage's id in the domain, as the SDK is told: none of the service's own are this high)
#define BOUNCE_SIZE (1u << 20)   // (reads of the NSP, decrypted here before they are copied to the game's buffer)
#define TABLES_SIZE (6u << 20)   // (the map's two tables, in memory: its stretches, and its blocks when the RomFS is compressed)
#define BLOCK_MAX 0x40000u       // (the largest compressed block taken: LZ4 blocks are 64 KB)

// ---------------------------------------------------------------- the C library's few
#define HIDDEN __attribute__((visibility("hidden")))
#ifdef ROM32_HOST_TEST
#include <string.h>
#else
HIDDEN void *memcpy(void *d, const void *s, unsigned n) {
    u8 *a = d;
    const u8 *b = s;
    while (n--) *a++ = *b++;
    return d;
}
HIDDEN void *memset(void *d, int c, unsigned n) {
    u8 *a = d;
    while (n--) *a++ = (u8)c;
    return d;
}
#endif
static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u64 rd64(const u8 *p) { return rd32(p) | (u64)rd32(p + 4) << 32; }
static void wr32(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8), p[2] = (u8)(v >> 16), p[3] = (u8)(v >> 24); }
static void wr64(u8 *p, u64 v) { wr32(p, (u32)v), wr32(p + 4, (u32)(v >> 32)); }
static u32 str_len(const char *s) {
    u32 n = 0;
    while (s[n]) n++;
    return n;
}

// ---------------------------------------------------------------- the kernel's (32-bit calling convention)
#ifdef ROM32_HOST_TEST
#include "host_test.h"  // (a test on a computer: the card's files read with the C library; nothing below is the kernel's)
#else
static inline u8 *tls(void) {
    u8 *p;
    __asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(p));
    return p;
}
static u32 svc_send(u32 h) {
    register u32 r0 __asm__("r0") = h;
    __asm__ volatile("svc 0x21" : "+r"(r0) : : "r1", "r2", "r3", "memory");
    return r0;
}
static u32 svc_send_user(void *b, u32 s, u32 h) {
    register u32 r0 __asm__("r0") = (u32)b;
    register u32 r1 __asm__("r1") = s;
    register u32 r2 __asm__("r2") = h;
    __asm__ volatile("svc 0x22" : "+r"(r0), "+r"(r1), "+r"(r2) : : "r3", "memory");
    return r0;
}
static void svc_debug(const char *s, u32 n) {
    register u32 r0 __asm__("r0") = (u32)s;
    register u32 r1 __asm__("r1") = n;
    __asm__ volatile("svc 0x27" : "+r"(r0), "+r"(r1) : : "r2", "r3", "memory");
}
static void svc_sleep(u64 ns) {
    register u32 r0 __asm__("r0") = (u32)ns;
    register u32 r1 __asm__("r1") = (u32)(ns >> 32);
    __asm__ volatile("svc 0x0B" : "+r"(r0), "+r"(r1) : : "r2", "r3", "memory");
}
// QueryMemory: what the region at `addr` is (into `info`, 0x40 bytes room: the kernel's struct, read by query_region)
static u32 svc_query(void *info, u32 addr) {
    register u32 r0 __asm__("r0") = (u32)info;
    register u32 r1 __asm__("r1") = 0;
    register u32 r2 __asm__("r2") = addr;
    __asm__ volatile("svc 0x06" : "+r"(r0), "+r"(r1), "+r"(r2) : : "r3", "memory");
    return r0;
}
#endif

// the SDK's own function, as it is (sdk: push; compare the message with the thread's buffer; svc 0x21 or 0x22; a closed session's
// result made the library's): what everything not answered here goes through
static u32 forward(u32 h, u8 *m, u32 size) {
    u32 rc = m == tls() ? svc_send(h) : svc_send_user(m, size, h);
    if (rc && (rc & 0x3FFFFFu) == 0xF601u) rc = 0x25A0Bu;
    return rc;
}

// ---------------------------------------------------------------- one lock for the module's state (the game's threads)
static volatile int lock_word;
static void take(void) {
    while (__atomic_exchange_n(&lock_word, 1, __ATOMIC_ACQUIRE)) svc_sleep(50000);
}
static void give(void) { __atomic_store_n(&lock_word, 0, __ATOMIC_RELEASE); }

// ---------------------------------------------------------------- what is known of the sessions
static u32 fs_handles[64];
static u32 fs_count;
static int is_fs(u32 h) {
    for (u32 k = 0; k < fs_count; k++)
        if (fs_handles[k] == h) return 1;
    return 0;
}
static void add_fs(u32 h) {
    if (!is_fs(h) && fs_count < sizeof fs_handles / sizeof *fs_handles) fs_handles[fs_count++] = h;
}

// ---------------------------------------------------------------- a message's parts (the same layout on both consoles)
// where its data starts (16-byte aligned from the message's start), and its first B (receive) buffer, if it has one
static u8 *data_start(u8 *m, u32 *b_addr, u32 *b_size) {
    const u32 w0 = rd32(m), w1 = rd32(m + 4);
    u32 o = 8;
    if (w1 >> 31) {
        const u32 s = rd32(m + 8);
        o += 4 + ((s & 1) ? 8 : 0) + (((s >> 1) & 15) + ((s >> 5) & 15)) * 4;
    }
    o += ((w0 >> 16) & 15) * 8;
    const u32 na = (w0 >> 20) & 15, nb = (w0 >> 24) & 15, nw = (w0 >> 28) & 15;
    if (b_addr) *b_addr = *b_size = 0;
    if (nb && b_addr) {
        const u8 *p = m + o + na * 12;
        *b_size = rd32(p);
        *b_addr = rd32(p + 4);
    }
    o += (na + nb + nw) * 12;
    return m + ((o + 15) & ~15u);
}
// the handle a reply moved (0: none)
static u32 moved_handle(const u8 *m) {
    if (!(rd32(m + 4) >> 31)) return 0;
    const u32 s = rd32(m + 8);
    const u32 copies = (s >> 1) & 15, moves = (s >> 5) & 15;
    if (!moves) return 0;
    return rd32(m + 12 + ((s & 1) ? 8 : 0) + copies * 4);
}
// an answer in a domain: the domain's header, the result, the data, the object handed over (0: none) (rom.c's)
static void answer(u8 *m, u32 result, const void *raw, u32 raw_size, u32 object) {
    memset(m, 0, 0x100);
    u8 *d = m + 0x10;
    wr32(d, object ? 1 : 0);
    d += 16;
    wr32(d, 0x4F434653u), wr32(d + 8, result);  // "SFCO"
    d += 16;
    memcpy(d, raw, raw_size);
    d += raw_size;
    if (object) wr32(d, object), d += 4;
    wr32(m + 4, (u32)(d - m - 8 + 8 + 3) / 4);
}

// ---------------------------------------------------------------- this module's own requests, in the game's fsp-srv domain
static u32 fs_session, fs_root;  // (the session and the object the game asked its data storage of)
typedef struct {
    u32 x_addr, x_size;  // a pointer sent (a path)
    u32 a_addr, a_size;  // a buffer sent
    u32 b_addr, b_size;  // a buffer received
} Bufs;
static u32 fs_call_here(u32 obj, u32 cmd, const void *in, u32 in_size, const Bufs *bf, u32 *out_obj, void *out, u32 out_size) {
    u8 *m = tls();
    memset(m, 0, 0x100);
    const u32 nx = bf && bf->x_size, na = bf && bf->a_size, nb = bf && bf->b_size;
    u8 *p = m + 8;
    if (nx) wr32(p, bf->x_size << 16), wr32(p + 4, bf->x_addr), p += 8;
    if (na) wr32(p, bf->a_size), wr32(p + 4, bf->a_addr), wr32(p + 8, 1), p += 12;  // (mode 1: non-secure memory allowed)
    if (nb) wr32(p, bf->b_size), wr32(p + 4, bf->b_addr), wr32(p + 8, 1), p += 12;
    const u32 payload = 16 + in_size;
    wr32(m, 4u | nx << 16 | na << 20 | nb << 24);
    wr32(m + 4, (16 + 16 + payload + 3) / 4);
    u8 *d = m + (((u32)(p - m) + 15) & ~15u);
    d[0] = 1, d[1] = 0, d[2] = (u8)payload, d[3] = (u8)(payload >> 8);
    wr32(d + 4, obj);
    d += 16;
    wr32(d, 0x49434653u), wr32(d + 8, cmd);  // "SFCI"
    memcpy(d + 16, in, in_size);
    u32 rc = svc_send(fs_session);
    if (rc) return rc;
    u8 *r = data_start(m, 0, 0);
    const u32 objects = rd32(r);
    r += 16;
    if (rd32(r) != 0x4F434653u) return 0x3E8u << 9 | 2;  // (no "SFCO": not the reply of a domain)
    rc = rd32(r + 8);
    if (rc) return rc;
    memcpy(out, r + 16, out_size);
    if (out_obj) *out_obj = objects ? rd32(r + 16 + out_size) : 0;
    return 0;
}
// A request of this module's own, in the thread's buffer: what was there (the game's message, when one is on its way, as when the
// log is written in the middle of it) put back after. Without it a line of the log took the place of the game's request, and
// its save wasn't opened (the game stopped at its title screen, 2026-12-15)
static u32 fs_call(u32 obj, u32 cmd, const void *in, u32 in_size, const Bufs *bf, u32 *out_obj, void *out, u32 out_size) {
    u8 kept[0x100];
    memcpy(kept, tls(), sizeof kept);
    const u32 rc = fs_call_here(obj, cmd, in, in_size, bf, out_obj, out, out_size);
    memcpy(tls(), kept, sizeof kept);
    return rc;
}
static char path_buf[0x301];
static void set_path(const char *s) {
    u32 n = 0;
    for (; s[n] && n < sizeof path_buf - 1; n++) path_buf[n] = s[n];
    for (; n < sizeof path_buf; n++) path_buf[n] = 0;
}
#ifndef ROM32_HOST_TEST
static u32 open_file(u32 fs, const char *path, u32 mode, u32 *file) {
    set_path(path);
    const Bufs b = {(u32)path_buf, sizeof path_buf, 0, 0, 0, 0};
    return fs_call(fs, 8, &mode, 4, &b, file, 0, 0);  // IFileSystem::OpenFile
}
static u32 file_read(u32 file, u64 offset, void *to, u32 size, u32 *got) {
    u8 in[24];
    memset(in, 0, sizeof in);
    wr64(in + 8, offset), wr64(in + 16, size);
    const Bufs b = {0, 0, 0, 0, (u32)to, size};
    u8 out[8];
    const u32 rc = fs_call(file, 0, in, sizeof in, &b, 0, out, 8);  // IFile::Read
    *got = rc ? 0 : rd32(out);
    return rc;
}
#else
static u32 open_file(u32 fs, const char *path, u32 mode, u32 *file) { (void)fs, (void)mode; return host_open_file(path, file); }
static u32 file_read(u32 file, u64 offset, void *to, u32 size, u32 *got) {
    FILE *f = host_files[file - 1];
    fseeko(f, (off_t)offset, SEEK_SET);
    *got = (u32)fread(to, 1, size, f);
    return 0;
}
#endif

// ---------------------------------------------------------------- the next module's own: as rtld's search would find it after us
// A name this module defines takes the game's calls in place of the SDK's (rtld resolves a name by the first module, in the order
// they are in memory, that has it: rtld, main, subsdk0..9, sdk). For one whose work is done by the SDK's own, the SDK's is found
// here as rtld would find it without us: the next modules in memory, each read by its MOD0 and its dynamic section's hash table.
#ifndef ROM32_HOST_TEST
extern const u8 __module_start[] HIDDEN, __bss_end[] HIDDEN;
// a region of memory: its start, its size and its permission (QueryMemory's struct, its addresses either 32 or 64 bits wide)
static int query_region(u32 addr, u32 *base, u32 *size, u32 *perm) {
    u32 info[16];
    memset(info, 0, sizeof info);
    if (svc_query(info, addr)) return 0;
    if (info[1] == 0 && info[3] == 0) *base = info[0], *size = info[2], *perm = info[6];  // (u64 base, u64 size, state, attr, perm)
    else *base = info[0], *size = info[1], *perm = info[4];                               // (u32 base, u32 size, state, attr, perm)
    return *size != 0;
}
static u32 elf_hash(const char *n) {
    u32 h = 0;
    while (*n) {
        h = (h << 4) + (u8)*n++;
        const u32 g = h & 0xF0000000u;
        if (g) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}
// the address of `name` in the first module after this one that defines it; 0 if none does
static u32 next_definition(const char *name) {
    u32 at = ((u32)__bss_end + 0xFFF) & ~0xFFFu;
    for (int regions = 0; regions < 256; regions++) {
        u32 base, size, perm;
        if (!query_region(at, &base, &size, &perm)) return 0;
        if (base + size <= at) return 0;
        if ((perm & 7) == 5) {  // (read and execute: a module's code, its MOD0 named by its second word)
            const u8 *m = (const u8 *)base;
            const u32 mod0 = rd32(m + 4);
            if (mod0 < size && rd32(m + mod0) == 0x30444F4Du) {
                const u8 *dyn = m + mod0 + (int)rd32(m + mod0 + 4);
                u32 hash = 0, symtab = 0, strtab = 0;
                for (int k = 0; k < 64; k++, dyn += 8) {
                    const u32 tag = rd32(dyn), v = rd32(dyn + 4);
                    if (!tag) break;
                    if (tag == 4) hash = v;
                    else if (tag == 6) symtab = v;
                    else if (tag == 5) strtab = v;
                }
                if (hash && symtab && strtab) {
                    const u32 nbucket = rd32(m + hash), *bucket = (const u32 *)(m + hash + 8), *chain = bucket + nbucket;
                    for (u32 i = bucket[elf_hash(name) % nbucket]; i; i = chain[i]) {
                        const u8 *sym = m + symtab + i * 16;
                        const char *sn = (const char *)(m + strtab + rd32(sym));
                        u32 k = 0;
                        while (name[k] && sn[k] == name[k]) k++;
                        if (!name[k] && !sn[k] && rd32(sym + 4) && *(const u16 *)(sym + 14)) return base + rd32(sym + 4);
                    }
                }
            }
        }
        at = base + size;
    }
    return 0;
}
#endif

// ---------------------------------------------------------------- the log (on the card), once the card is open
static u32 sd_fs, log_file;
static u64 log_at;
static char log_line[256];
static void log_put(const char *s) {
    svc_debug(s, str_len(s));
    if (!log_file) return;
    const u32 n = str_len(s);
    u8 in[24];
    memset(in, 0, sizeof in);
    wr32(in, 1), wr64(in + 8, log_at), wr64(in + 16, n);  // (option 1: flush)
    const Bufs b = {0, 0, (u32)s, n, 0, 0};
    if (!fs_call(log_file, 1, in, sizeof in, &b, 0, 0, 0)) log_at += n;  // IFile::Write
}
static void log_open(void) {
    set_path(LOG_PATH);
    const Bufs b = {(u32)path_buf, sizeof path_buf, 0, 0, 0, 0};
    fs_call(sd_fs, 1, 0, 0, &b, 0, 0, 0);  // DeleteFile (an earlier start's)
    u8 in[16];
    memset(in, 0, sizeof in);
    fs_call(sd_fs, 0, in, sizeof in, &b, 0, 0, 0);  // CreateFile(size 0)
    if (open_file(sd_fs, LOG_PATH, 2 | 4, &log_file)) log_file = 0;  // (write, append)
    log_at = 0;
}
// a line: the text, then numbers in hexadecimal where it has %x (no other conversion)
static void say(const char *fmt, u32 a, u32 b, u32 c) {
    const u32 args[3] = {a, b, c};
    u32 n = 0, k = 0;
    for (const char *f = fmt; *f && n < sizeof log_line - 12; f++) {
        if (f[0] == '%' && f[1] == 'x') {
            f++;
            const u32 v = k < 3 ? args[k++] : 0;
            int started = 0;
            for (int s = 28; s >= 0; s -= 4) {
                const u32 dgt = (v >> s) & 15;
                if (dgt || started || !s) log_line[n++] = (char)(dgt < 10 ? '0' + dgt : 'a' + dgt - 10), started = 1;
            }
        } else {
            log_line[n++] = *f;
        }
    }
    log_line[n] = 0;
    log_put(log_line);
}

// ---------------------------------------------------------------- the map: where the RomFS image is in the NSP
// rom32.map (nx2-flow writes it; little endian):
//   "NXR32MAP", u32 version (2), u32 extents, u64 the image's size, u32 files, u32 blocks,
//   files x char[0x300] (each a path on the card, "/nx2-flow/games/..."), 4 x 16 bytes of keys,
//   extents x {u64 its place in the stream, u64 its size, u64 its place in its file, u64 its place in its NCA (the counter's lower
//              half, by 16 bytes), u8 the counter's upper half [8], u8 file, u8 key, u8 crypto (1 none, 3 AES-CTR), u8 [5]},
//   blocks x {u64 its place in the image, u64 its place in the stream, u32 its size there, u8 kind, u8 [3]}
// The stream is the RomFS section's data as it is in the NCA, decrypted (an update's: with its patch laid over the game's). A
// later game's RomFS is compressed: the image is then made of blocks of the stream, each kept as it is (kind 0), zeros (1), or
// compressed by LZ4 (3), in the order of their places in the image (a block ends where the next begins). With no blocks, the
// image is the stream.
typedef struct {
    u64 at, size, file_at, nca_at;
    u8 prefix[8];
    u8 file, key, crypto, pad[5];
} Extent;
typedef struct {
    u64 at, from;
    u32 size;
    u8 kind, pad[3];
} Block;
#define MAP_HEAD (8 + 4 + 4 + 8 + 4 + 4)
static u8 tables[TABLES_SIZE] __attribute__((aligned(8)));
static Extent *extents;
static Block *blocks;
static u32 extent_count, block_count;
static u64 image_size;
static u8 packed[BLOCK_MAX] __attribute__((aligned(16)));    // (a compressed block as it is in the stream)
static u8 unpacked[BLOCK_MAX] __attribute__((aligned(16)));  // (the last block decompressed, and where it is in the image)
static u64 unpacked_at = ~0ull;
static u32 unpacked_size;
static u32 nsp_file[2];
static Aes128 keys[4];
static u8 bounce[BOUNCE_SIZE] __attribute__((aligned(0x1000)));
static int ready;  // 1: the map and the NSP open; -1: they couldn't be (the title's own storage is given then)

static int open_all(void) {
    if (ready) return ready > 0;
    ready = -1;
#ifdef ROM32_HOST_TEST
    sd_fs = 1;
#endif
    if (!sd_fs && (fs_call(fs_root, 18, 0, 0, 0, &sd_fs, 0, 0) || !sd_fs)) {  // OpenSdCardFileSystem
        svc_debug("[rom32] the SD card can't be opened\n", 36);
        return 0;
    }
    log_open();
    say("[rom32] nx2-flow's 32-bit game files: the card is open (fsp-srv session %x, object %x)\n", fs_session, fs_root, 0);
    u32 map, got;
    if (open_file(sd_fs, MAP_PATH, 1, &map)) {
        say("[rom32] " MAP_PATH " can't be opened: the title's own files are given\n", 0, 0, 0);
        return 0;
    }
    // the head, the files' paths and the keys
    static u8 head[MAP_HEAD + 2 * 0x300 + 64];
    if (file_read(map, 0, head, sizeof head, &got) || got < MAP_HEAD || rd32(head) != 0x3352584Eu || rd32(head + 8) != 2) {
        say("[rom32] the map isn't one (read %x bytes)\n", got, 0, 0);
        return 0;
    }
    extent_count = rd32(head + 12);
    image_size = rd64(head + 16);
    const u32 files = rd32(head + 24);
    block_count = rd32(head + 28);
    const u64 need = (u64)extent_count * sizeof(Extent) + (u64)block_count * sizeof(Block);
    if (need > TABLES_SIZE || !extent_count || files < 1 || files > 2) {
        say("[rom32] the map has %x stretches, %x blocks and %x files: too many\n", extent_count, block_count, files);
        return 0;
    }
    extents = (Extent *)tables;
    blocks = (Block *)(tables + extent_count * sizeof(Extent));
    const u8 *key_at = head + MAP_HEAD + files * 0x300;
    for (u32 k = 0; k < 4; k++) aes128_init(&keys[k], key_at + 16 * k);
    const u32 table_at = MAP_HEAD + files * 0x300 + 64, bytes = (u32)need;
    for (u32 done = 0; done < bytes;) {
        const u32 part = bytes - done < BOUNCE_SIZE ? bytes - done : BOUNCE_SIZE;
        if (file_read(map, table_at + done, bounce, part, &got) || got != part) {
            say("[rom32] the map's table can't be read\n", 0, 0, 0);
            return 0;
        }
        memcpy(tables + done, bounce, part);
        done += part;
    }
    for (u32 f = 0; f < files; f++) {
        char path[0x301];
        memcpy(path, head + MAP_HEAD + f * 0x300, 0x300);
        path[0x300] = 0;
        if (open_file(sd_fs, path, 1, &nsp_file[f])) {
            say("[rom32] file %x of the map can't be opened: the title's own files are given\n", f, 0, 0);
            log_put(path), log_put("\n");
            return 0;
        }
    }
    say("[rom32] the game's RomFS: %x MB in %x stretches of its NSP, %x file(s)\n", (u32)(image_size >> 20), extent_count, files);
    if (block_count) say("[rom32] compressed: %x blocks\n", block_count, 0, 0);
    ready = 1;
    return 1;
}

// the stretch the image's byte `at` is in
static const Extent *extent_of(u64 at) {
    u32 lo = 0, hi = extent_count;
    while (hi - lo > 1) {
        const u32 mid = (lo + hi) / 2;
        if (extents[mid].at <= at) lo = mid;
        else hi = mid;
    }
    const Extent *e = &extents[lo];
    return extent_count && at >= e->at && at < e->at + e->size ? e : 0;
}

static u32 reads_said;
static u32 stream_read(u64 at, u8 *to, u32 size) {
    while (size) {
        const Extent *e = extent_of(at);
        if (!e) return 0x2EE202u;  // (out of range: fs's)
        const u64 in = at - e->at;
        u32 n = size;
        if (n > e->size - in) n = (u32)(e->size - in);
        if (n > BOUNCE_SIZE - 32) n = BOUNCE_SIZE - 32;
        const u64 nca = e->nca_at + in;
        const u32 skew = e->crypto == 3 ? (u32)(nca & 15) : 0;
        const u32 want = e->crypto == 3 ? (skew + n + 15) & ~15u : n;
        u32 got = 0;
        const u32 rc = file_read(nsp_file[e->file & 1], e->file_at + in - skew, bounce, want, &got);
        if (rc || got < skew + n) {
            say("[rom32] the NSP's read at %x failed: %x (%x read)\n", (u32)(e->file_at + in - skew), rc, got);
            return rc ? rc : 0x2EE202u;
        }
        if (e->crypto == 3) aes128_ctr(&keys[e->key & 3], e->prefix, (nca - skew) >> 4, bounce, want);
        memcpy(to, bounce + skew, n);
        to += n, at += n, size -= n;
    }
    return 0;
}

// an LZ4 block decompressed: its size, or -1 if it isn't one that fits
static int lz4_block(const u8 *in, u32 in_size, u8 *out, u32 out_size) {
    const u8 *ip = in, *const iend = in + in_size;
    u8 *op = out, *const oend = out + out_size;
    while (ip < iend) {
        const u32 token = *ip++;
        u32 lit = token >> 4;
        if (lit == 15) {
            u32 b;
            do {
                if (ip >= iend) return -1;
                b = *ip++;
                lit += b;
            } while (b == 255);
        }
        if ((u32)(iend - ip) < lit || (u32)(oend - op) < lit) return -1;
        memcpy(op, ip, lit);
        op += lit, ip += lit;
        if (ip >= iend) break;  // (the last sequence has no match)
        if (iend - ip < 2) return -1;
        const u32 off = ip[0] | (u32)ip[1] << 8;
        ip += 2;
        if (!off || off > (u32)(op - out)) return -1;
        u32 len = token & 15;
        if (len == 15) {
            u32 b;
            do {
                if (ip >= iend) return -1;
                b = *ip++;
                len += b;
            } while (b == 255);
        }
        len += 4;
        if ((u32)(oend - op) < len) return -1;
        const u8 *from = op - off;
        while (len--) *op++ = *from++;
    }
    return (int)(op - out);
}

// the block the image's byte `at` is in
static u32 block_of(u64 at) {
    u32 lo = 0, hi = block_count;
    while (hi - lo > 1) {
        const u32 mid = (lo + hi) / 2;
        if (blocks[mid].at <= at) lo = mid;
        else hi = mid;
    }
    return lo;
}
static u32 rom_read(u64 at, u8 *to, u32 size) {
    if (!block_count) return stream_read(at, to, size);
    while (size) {
        const u32 k = block_of(at);
        const Block *b = &blocks[k];
        const u64 end = k + 1 < block_count ? blocks[k + 1].at : image_size;
        if (at < b->at || at >= end) return 0x2EE202u;
        const u64 in = at - b->at;
        u32 n = size;
        if (n > end - at) n = (u32)(end - at);
        u32 rc = 0;
        if (b->kind == 0) rc = stream_read(b->from + in, to, n);
        else if (b->kind == 1) memset(to, 0, n);
        else if (b->kind == 3) {
            const u64 whole = end - b->at;
            if (whole > BLOCK_MAX || b->size > BLOCK_MAX) {
                say("[rom32] a compressed block at %x is too large: %x bytes\n", (u32)b->at, (u32)whole, 0);
                return 0x2EE202u;
            }
            if (unpacked_at != b->at) {
                rc = stream_read(b->from, packed, b->size);
                if (rc) return rc;
                const int got = lz4_block(packed, b->size, unpacked, (u32)whole);
                if (got != (int)whole) {
                    say("[rom32] the block at %x isn't LZ4 that fits (%x of %x)\n", (u32)b->at, (u32)got, (u32)whole);
                    unpacked_at = ~0ull;
                    return 0x2EE202u;
                }
                unpacked_at = b->at, unpacked_size = (u32)whole;
            }
            memcpy(to, unpacked + in, n);
        } else {
            say("[rom32] a block of a kind not known (%x) at %x\n", b->kind, (u32)b->at, 0);
            return 0x2EE202u;
        }
        if (rc) return rc;
        to += n, at += n, size -= n;
    }
    return 0;
}

// ---------------------------------------------------------------- the messages
static void sm_request(u32 h, u8 *m, u32 size, u32 *rc) {
    // sm:'s GetService, in either form: the name of the service whose session it gives
    const u32 type = rd32(m) & 0xFFFF;
    const u8 *name = 0;
    if (type == 17) name = m + 8;  // (the shorter form, TIPC: the command in the type, the name at once)
    else if (type == 4) {
        const u8 *d = data_start(m, 0, 0);
        if (rd32(d) == 0x49434653u && rd32(d + 8) == 1) name = d + 16;
    }
    static u32 sm_said;
    if (name && sm_said < 32) {  // (the first services the game asks for, in the kernel's debug output: what rom32 sees)
        u32 w0 = 0, w1 = 0;
        memcpy(&w0, name, 4), memcpy(&w1, name + 4, 4);
        sm_said++;
        say("[rom32] sm: %x %x (type %x)\n", w0, w1, type);
    }
    const int fs = name && name[0] == 'f' && name[1] == 's' && name[2] == 'p' && name[3] == '-' && name[4] == 's' &&
                   name[5] == 'r' && name[6] == 'v' && !name[7];
    *rc = forward(h, m, size);
    if (fs && !*rc) {
        const u32 got = moved_handle(m);
        if (got) {
            take();
            add_fs(got);
            give();
        }
    }
}

// a message to a session of fsp-srv's: 1 if it was answered here
static int fs_request(u32 h, u8 *m) {
    const u32 type = rd32(m) & 0xFFFF;
    if (type != 4 && type != 6) return 0;
    u32 buf, buf_size;
    const u8 *d = data_start(m, &buf, &buf_size);
    if (d + 32 > m + 0x100) return 0;
    const u32 kind = d[0], object = rd32(d + 4);
    const int has_cmd = rd32(d + 16) == 0x49434653u;
    const u32 cmd = has_cmd ? rd32(d + 24) : ~0u;
    static u32 fs_said;
    if (fs_said < 24 && object != ROM_OBJECT)  // (the first requests to fsp-srv, in the kernel's debug output)
        fs_said++, say("[rom32] fsp-srv: type %x, %x, command %x\n", type, rd32(d), has_cmd ? cmd : rd32(d + 8));
    if (object != ROM_OBJECT) {
        if (kind != 1 || !has_cmd || (cmd != 200 && cmd != 205)) {
            if (rd32(d) == 0x49434653u && rd32(d + 8) == 200 && !reads_said++)
                svc_debug("[rom32] fsp-srv isn't a domain: the title's own files are given\n", 64);
            return 0;
        }
        if (cmd == 205 && d[32] != 0) return 0;  // (another program's of the title)
        u8 saved[0x100];  // (the game's message, as it was: this module's own requests use the thread's buffer)
        memcpy(saved, m, sizeof saved);
        take();
        if (!fs_session) fs_session = h, fs_root = object;
        const int ok = open_all();
        if (ok) say("[rom32] the SDK asks for the process's data storage (command %x): given the NSP's\n", cmd, 0, 0);
        give();
        if (!ok) {
            memcpy(m, saved, sizeof saved);
            return 0;
        }
        answer(m, 0, 0, 0, ROM_OBJECT);
        return 1;
    }
    if (kind == 2) {  // the object closed
        answer(m, 0, 0, 0, 0);
        return 1;
    }
    if (cmd == 0) {  // Read(offset, size) into the buffer
        const u64 offset = rd64(d + 32), size = rd64(d + 40);
        u32 rc = 0;
        if (size > buf_size || offset > image_size || size > image_size - offset) rc = 0x2EE202u;
        else if (size) {
            take();
            rc = rom_read(offset, (u8 *)buf, (u32)size);
            if (reads_said < 8 || rc) say("[rom32] read %x bytes at %x: %x\n", (u32)size, (u32)offset, rc), reads_said++;
            give();
        }
        answer(m, rc, 0, 0, 0);
        return 1;
    }
    if (cmd == 4) {  // GetSize
        u8 out[8];
        wr64(out, image_size);
        answer(m, 0, out, 8, 0);
        return 1;
    }
    static const u8 zeros[0x40];
    answer(m, 0, zeros, 0x40, 0);  // (OperateRange and the like: done, nothing to say)
    return 1;
}

// The SDK's nn::sf::hipc::SendSyncRequest(nn::svc::Handle, void*, unsigned int): every message the game sends a service.
__attribute__((visibility("default"))) u32 _ZN2nn2sf4hipc15SendSyncRequestENS_3svc6HandleEPvj(u32 h, void *message, u32 size) {
    u8 *m = message;
    const u32 type = rd32(m) & 0xFFFF;
    static u32 calls;
    if (!calls++) say("[rom32] the game's requests go through rom32 (the first: type %x, size %x)\n", type, size, 0);
    if (is_fs(h)) {
        if (type == 5 || type == 7) {  // a control message (7: with the thread's context): a clone of the session is fsp-srv's too
            const u32 rc = forward(h, m, size);
            const u32 got = rc ? 0 : moved_handle(m);
            if (got) take(), add_fs(got), give();
            return rc;
        }
        if (fs_request(h, m)) return 0;
        return forward(h, m, size);
    }
    if (type == 17 || type == 4) {
        u32 rc;
        sm_request(h, m, size, &rc);
        return rc;
    }
    return forward(h, m, size);
}

#ifndef ROM32_HOST_TEST
// nn::sm::GetServiceHandle(nn::svc::Handle *, const char *, unsigned): the SDK asks sm for its services here, with its own message
// to sm (not through the function above). Done by the SDK's own; a session of fsp-srv's it gives is noted
typedef u32 (*GetServiceFn)(u32 *, const char *, u32);
static GetServiceFn sdk_get_service;
__attribute__((visibility("default"))) u32 _ZN2nn2sm16GetServiceHandleEPNS_3svc6HandleEPKcj(u32 *out, const char *name, u32 len) {
    if (!sdk_get_service) {
        sdk_get_service = (GetServiceFn)next_definition("_ZN2nn2sm16GetServiceHandleEPNS_3svc6HandleEPKcj");
        if (!sdk_get_service) {
            say("[rom32] the SDK's nn::sm::GetServiceHandle wasn't found: the game can't be served\n", 0, 0, 0);
            return 0x1A801u;  // (svc's NotFound: the game stops here rather than run without its services)
        }
    }
    const u32 rc = sdk_get_service(out, name, len);
    const int fs = !rc && len == 7 && name[0] == 'f' && name[1] == 's' && name[2] == 'p' && name[3] == '-' && name[4] == 's' &&
                   name[5] == 'r' && name[6] == 'v';
    static u32 said;
    if (said < 32) {
        u32 w0 = 0, w1 = 0;
        memcpy(&w0, name, len < 4 ? len : 4);
        if (len > 4) memcpy(&w1, name + 4, len - 4 < 4 ? len - 4 : 4);
        said++;
        say("[rom32] sm: %x %x: %x\n", w0, w1, rc);
    }
    if (fs) {
        take();
        add_fs(*out);
        give();
    }
    return rc;
}
#endif
