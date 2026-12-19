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
typedef signed int s32;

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
// The SD card's file system, as an object in a domain: card_sd in card_session's. On a Switch 1 (Atmosphère: the game's
// main.npdm, as nx2-flow writes it, allows the card) it is opened in the game's own fsp-srv domain; on a Switch 2 (kaiHEN: the
// title's description, which doesn't) through kaiHEN, as its stand-in module does: ldr:ro bound to the game, a HEN session, a
// clone of HEN's own fsp-srv session (full access), made a domain here. Every request of this module's own goes there.
static u32 card_session, card_sd;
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
    u32 rc = svc_send(card_session);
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
// one of the card's objects closed (a domain's close: the object's number, nothing else)
static void fs_call_close(u32 obj) {
    u8 kept[0x100];
    u8 *m = tls();
    memcpy(kept, m, sizeof kept);
    memset(m, 0, 0x100);
    wr32(m, 4), wr32(m + 4, (8 + 16) / 4);
    u8 *d = m + 16;
    d[0] = 2;
    wr32(d + 4, obj);
    svc_send(card_session);
    memcpy(m, kept, sizeof kept);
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
static u32 log_file;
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
    fs_call(card_sd, 1, 0, 0, &b, 0, 0, 0);  // DeleteFile (an earlier start's)
    u8 in[16];
    memset(in, 0, sizeof in);
    fs_call(card_sd, 0, in, sizeof in, &b, 0, 0, 0);  // CreateFile(size 0)
    if (open_file(card_sd, LOG_PATH, 2 | 4, &log_file)) log_file = 0;  // (write, append)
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
// For ovl32, whose own lines have no file of their own (a Switch 2 shows nothing of svcOutputDebugString): a line written to this
// log, under the lock. 1 once the log is open, 0 before (the line is then only given to the debugger). No game imports the name.
__attribute__((visibility("default"))) int nx2_rom32_log(const char *line) {
    if (!line) return log_file != 0;
    take();
    log_put(line);
    const int open = log_file != 0;
    give();
    return open;
}

// ---------------------------------------------------------------- the card, opened once
#ifndef ROM32_HOST_TEST
// A request with no domain on a session of its own (kaiHEN's): a command, the process's id when `pid`, one handle copied when
// `copy`, its arguments; the handle the answer copies, when it has one. In the thread's buffer: what was there is put back after.
static u32 plain_call(u32 session, u32 type, u32 cmd, int pid, u32 copy, const void *in, u32 in_size, u32 *out_handle, u32 *out_word) {
    u8 kept[0x100];
    u8 *m = tls();
    memcpy(kept, m, sizeof kept);
    memset(m, 0, 0x100);
    u8 *p = m + 8;
    const int special = pid || copy;
    if (special) {
        wr32(p, (pid ? 1u : 0u) | (copy ? 1u << 1 : 0u)), p += 4;
        if (pid) p += 8;  // (the kernel writes it)
        if (copy) wr32(p, copy), p += 4;
    }
    u8 *d = m + (((u32)(p - m) + 15) & ~15u);
    wr32(m, type);
    // (the data's size as libnx gives it: 16 bytes of room for the alignment, the header, the payload. kaiHEN's RO and HEN took a
    // message cut to what it uses, but fsp-srv closed the session on it: 0xF601, the SD unopened on a Switch 2, 2026-12-15)
    wr32(m + 4, (16 + 16 + in_size + 3) / 4 | (special ? 1u << 31 : 0u));
    wr32(d, 0x49434653u), wr32(d + 8, cmd);  // "SFCI"
    memcpy(d + 16, in, in_size);
    u32 rc = svc_send(session);
    if (!rc) {
        u32 handle = 0;
        if (rd32(m + 4) >> 31) {
            const u32 sp = rd32(m + 8);
            if ((sp >> 1) & 15) handle = rd32(m + 12 + ((sp & 1) ? 8 : 0));
            else handle = moved_handle(m);  // (an object handed over, outside a domain: its session moved)
        }
        const u8 *r = data_start(m, 0, 0);
        rc = rd32(r) == 0x4F434653u ? rd32(r + 8) : 0x3E8u << 9 | 2;
        if (out_handle) *out_handle = handle;
        if (out_word) *out_word = rd32(r + 16);
    }
    memcpy(m, kept, sizeof kept);
    return rc;
}
typedef u32 (*GetServiceFn)(u32 *, const char *, u32);
typedef u32 (*SmFn)(void);
static GetServiceFn sdk_get_service;
static u32 next_definition(const char *name);
// the SD card through kaiHEN (a Switch 2's): 0 when it is open
static u32 card_through_hen(void) {
    if (!sdk_get_service) sdk_get_service = (GetServiceFn)next_definition("_ZN2nn2sm16GetServiceHandleEPNS_3svc6HandleEPKcj");
    const SmFn sm_init = (SmFn)next_definition("_ZN2nn2sm10InitializeEv"), sm_fini = (SmFn)next_definition("_ZN2nn2sm8FinalizeEv");
    if (!sdk_get_service) return 1;
    u32 ro = 0, hen = 0, root = 0, rc;
    if (sm_init) sm_init();
    rc = sdk_get_service(&ro, "ldr:ro", 6);
    if (sm_fini) sm_fini();
    if (rc) return 0x100000u | rc;
    const u8 zero8[8] = {0};
    rc = plain_call(ro, 4, 65019, 1, 0xFFFF8001u, zero8, 8, 0, 0);  // AttachProcess (the process's own handle)
    if (rc) return 0x200000u | rc;
    rc = plain_call(ro, 4, 65004, 1, 0, zero8, 8, &hen, 0);  // GetHomebrewSession
    if (rc || !hen) return 0x300000u | rc;
    rc = plain_call(hen, 4, 16, 0, 0, 0, 0, &root, 0);  // HEN's GetFilesystemRoot
    if (rc || !root) return 0x400000u | rc;
    // (the root as the stand-in uses it, a session of its own: the card's file system comes as a session moved, which is then made a
    // domain, so that it is reached as the game's own objects are, by object ids)
    u32 sd = 0, object = 0;
    rc = plain_call(root, 4, 18, 0, 0, 0, 0, &sd, 0);  // OpenSdCardFileSystem
    if (rc || !sd) return 0x500000u | rc;
    rc = plain_call(sd, 5, 0, 0, 0, 0, 0, 0, &object);  // ConvertCurrentObjectToDomain
    if (rc || !object) return 0x600000u | rc;
    card_session = sd, card_sd = object;
    return 0;
}
#endif
static int card_state;  // 0: not tried; 1: open; -1: it couldn't be
static u32 card_why;    // (why not, through kaiHEN: card_through_hen's answer)
static u32 card_how;    // (how it was opened: 1 in the game's domain, 2 through kaiHEN)
// The card, from a request of the game's on fsp-srv session `h` (whose object is `root`); under the lock. 1 when it is open
static int card_open(u32 h, u32 root) {
    if (card_state) return card_state > 0;
    card_state = -1;
#ifdef ROM32_HOST_TEST
    card_session = h, card_sd = 1, card_state = 1, card_how = 1;
    (void)root;
    return 1;
#else
    card_session = h;
    u32 rc = fs_call(root, 18, 0, 0, 0, &card_sd, 0, 0);  // OpenSdCardFileSystem, in the game's own domain
    if (!rc && card_sd) {
        card_how = 1;
    } else {
        card_session = 0, card_sd = 0;
        const u32 hen = card_through_hen();
        card_why = hen;
        if (hen) {
            char line[80] = "[rom32] the SD card can't be opened: ";
            u32 n = str_len(line);
            for (int sh = 28; sh >= 0; sh -= 4) line[n++] = "0123456789abcdef"[(rc >> sh) & 15];
            line[n++] = ' ';
            for (int sh = 28; sh >= 0; sh -= 4) line[n++] = "0123456789abcdef"[(hen >> sh) & 15];
            line[n++] = '\n', line[n] = 0;
            svc_debug(line, n);
            return 0;
        }
        card_how = 2;
    }
    card_state = 1;
    log_open();
#ifdef ROM32_KEEP_TEST
    {  // (a test build: nx2_rom32_keep tried at once, as the overlay would; under the lock here, so given up for it)
        int nx2_rom32_keep(const char *, const char *);
        give();
        say("[rom32] keep test: %x %x\n", (u32)nx2_rom32_keep("keeptest", "on"), (u32)nx2_rom32_keep("panel", ""), 0);
        take();
    }
#endif
    say("[rom32] the card is open (%x: 1 in the game's domain, 2 through kaiHEN; session %x, object %x)\n", card_how, card_session,
        card_sd);
    return 1;
#endif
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
    if (!card_open(fs_session, fs_root)) return 0;
    u32 map, got;
    if (open_file(card_sd, MAP_PATH, 1, &map)) {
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
        if (open_file(card_sd, path, 1, &nsp_file[f])) {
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
static void acc_note(u32 h, const u8 *name);  // (below: the save's thumbnail)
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
    u8 acc_name[4] = {0};
    if (name) memcpy(acc_name, name, 4);  // (the answer comes in the same buffer)
    *rc = forward(h, m, size);
    if (name && !*rc) acc_note(moved_handle(m), acc_name);
    if (fs && !*rc) {
        const u32 got = moved_handle(m);
        if (got) {
            take();
            add_fs(got);
            give();
        }
    }
}

// ---------------------------------------------------------------- the game's saves on the SD card
// A game run in another title's place saves into that title's saves, which nx2-flow would swap with the game's own at each
// start. With a folder written into this module's file (rom32_saves: nx2-flow writes it as the game starts, the path on the card
// of the game's slot of saves, one folder per user in it, as the 64-bit stand-in's), the game's account saves (and its save for the console, in "device") are served
// from that folder instead, and the title's are never touched: the game's OpenSaveDataFileSystem (51, or 53 read-only) is
// answered with an object of this module's own; what the game asks of it is sent to the card's file system (card_sd), with the
// user's folder put before each path. The files and directories the card hands back are given to the game as objects of the
// module's own too (the card's domain may be another session's, kaiHEN's), each request to them sent on to the card's.
// Commit and free space are the card's. With no folder, the game's saves are the title's, as before; with one and the card not
// reached, the save is answered "not there": nx2-flow swaps nothing then, and the title's must not be reached.
#define SAVE_OBJECT 0x4E583300u  // (the module's objects: SAVE_OBJECT + their slot)
#define SAVE_SLOTS 96
#define SAVE_USERS 8
#define SAVE_NONE 0x7D402u       // (2002-1002, the file system's "not there")
enum { SlotFree, SlotSave, SlotCard };
static struct {
    u32 kind, real, user;  // (SlotSave: the user's folder; SlotCard: the card's object, in card_session's domain)
} slots[SAVE_SLOTS];
static struct {
    u64 lo, hi;
    u32 ready;
    char prefix[0x240];  // "<slot>/<user id, 32 hex digits>" or "<slot>/device"
} save_users[SAVE_USERS];
static u32 save_user_count;
__attribute__((used)) volatile struct {
    char magic[16];
    char dir[0x200];  // (as kaiHEN and fsp-srv take it: "/nx2-flow/...", without "sdmc:")
} rom32_saves = {"NX2ROM32-SAVES1", {0}};
// ---- the save's thumbnail. A game may give its save a picture (the account service's StoreSaveDataThumbnail, 110) or take it away
// (111): the system keeps it for the title the game runs in the place of, and shows it where the title's users are chosen. With the
// saves on the card both are answered here as done; with the title's own they go to the service.
static u32 acc_handles[8];  // sessions of acc:u0, acc:u1 or acc:su (0: a free place)
static int is_acc(u32 h) {
    for (u32 k = 0; k < 8; k++)
        if (h && acc_handles[k] == h) return 1;
    return 0;
}
// (a session sm gave, by its service's name: the same number may have been a closed session of the account service's)
static void acc_note(u32 h, const u8 *name) {
    const int acc = name[0] == 'a' && name[1] == 'c' && name[2] == 'c' && name[3] == ':';
    if (!h || is_acc(h) == acc) return;
    take();
    for (u32 k = 0; k < 8; k++) {
        if (acc_handles[k] != (acc ? 0 : h)) continue;
        acc_handles[k] = acc ? h : 0;
        break;
    }
    give();
}
// 1: answered here
static int acc_request(u8 *m) {
    if (!rom32_saves.dir[0]) return 0;
    const u32 type = rd32(m) & 0xFFFF;
    const u8 *d = data_start(m, 0, 0);
    if ((type != 4 && type != 6) || d + 32 > m + 0x100) return 0;
    const int domain = rd32(d) != 0x49434653u;  // "SFCI"
    if (domain) d += 16;
    if (rd32(d) != 0x49434653u || (domain && d[-16] != 1)) return 0;
    const u32 cmd = rd32(d + 8);
    if (cmd != 110 && cmd != 111) return 0;
    if (domain) {
        answer(m, 0, "", 0, 0);
        return 1;
    }
    memset(m, 0, 0x100);
    wr32(m + 4, (16 + 16) / 4);
    wr32(m + 16, 0x4F434653u);  // "SFCO", and a result of 0
    return 1;
}

// The game's settings, written into the module by nx2-flow (after its mark NX2ROM32-GAME01): its game.cfg on the card, as fsp-srv takes
// the path (nx2_rom32_keep writes the overlay's choices there), and the console mode the game is told (0 the console's own, 1
// handheld, 2 docked: game.cfg mode=)
__attribute__((used)) volatile struct {
    char magic[16];
    char cfg[0x200];
    u32 mode;
} rom32_game = {"NX2ROM32-GAME01", {0}, 0};
static char saves_dir[0x200];
static int saves_state;  // 0: not read yet; 1: served from saves_dir; -1: no folder (the title's saves, as before)

static int slot_new(u32 kind, u32 real, u32 user) {  // (under the lock)
    for (int k = 0; k < SAVE_SLOTS; k++)
        if (slots[k].kind == SlotFree) {
            slots[k].kind = kind, slots[k].real = real, slots[k].user = user;
            return k;
        }
    return -1;
}
// the folder written into this module, read once
static void saves_read(void) {
    if (saves_state) return;
    u32 n = 0;
    while (n < sizeof saves_dir - 1 && rom32_saves.dir[n]) saves_dir[n] = rom32_saves.dir[n], n++;
    while (n && saves_dir[n - 1] == '/') n--;
    saves_dir[n] = 0;
    saves_state = n && saves_dir[0] == '/' ? 1 : -1;
}
// the user's folder (made on the card): its place in save_users, or -1
static int save_user(u64 lo, u64 hi) {
    int at = -1;
    for (u32 k = 0; k < save_user_count; k++)
        if (save_users[k].lo == lo && save_users[k].hi == hi) at = (int)k;
    if (at < 0) {
        if (save_user_count >= SAVE_USERS) return -1;
        at = (int)save_user_count++;
        char *p = save_users[at].prefix;
        u32 n = 0;
        for (; saves_dir[n]; n++) p[n] = saves_dir[n];
        p[n++] = '/';
        if (lo | hi) {
            for (int half = 0; half < 2; half++)
                for (int shift = 60; shift >= 0; shift -= 4) p[n++] = "0123456789abcdef"[((half ? lo : hi) >> shift) & 15];
        } else {
            for (const char *name = "device"; *name; name++) p[n++] = *name;
        }
        p[n] = 0;
        save_users[at].lo = lo, save_users[at].hi = hi, save_users[at].ready = 0;
    }
    if (!save_users[at].ready) {
        set_path(save_users[at].prefix);
        const Bufs b = {(u32)path_buf, sizeof path_buf, 0, 0, 0, 0};
        const u32 rc = fs_call(card_sd, 2, 0, 0, &b, 0, 0, 0);  // CreateDirectory (there already: 2002-0002)
        if (rc && (rc & 0x3FFFFF) != 0x402) {
            say("[rom32] saves: the folder %x can't be made: %x\n", (u32)at, rc, 0);
            return -1;
        }
        save_users[at].ready = 1;
        say("[rom32] saves: user %x%x served from the card\n", (u32)(hi >> 32), (u32)lo, 0);
    }
    return at;
}
// The game's request to open a save (in a domain: d, the domain's header; its arguments after the request's): 1 if answered here
static int save_open(u32 h, u8 *m, const u8 *d, u32 object) {
    const u8 *raw = d + 32, *attr = raw + 8;
    const u64 program = rd64(attr), lo = rd64(attr + 8), hi = rd64(attr + 16);
    // (the user's save space; an account's save (kind 1, a user) or the console's (kind 3, none); no rank or index; the game's own)
    const int asked = raw[0] == 1 && (attr[0x20] == 1 ? (lo | hi) != 0 : attr[0x20] == 3 && !(lo | hi)) && !attr[0x21] && !attr[0x22] &&
                      !attr[0x23] && !program;
    if (!asked) return 0;
    take();
    saves_read();
    if (saves_state < 0) {
        give();
        return 0;  // (no folder: the title's own saves, as before)
    }
    if (!fs_session) fs_session = h, fs_root = object;
    const int card = card_open(h, object);
    const int user = card ? save_user(lo, hi) : -1;
    const int slot = user >= 0 ? slot_new(SlotSave, card_sd, (u32)user) : -1;
    give();
    if (slot < 0) say("[rom32] saves: the save can't be served (card %x, user %x): answered \"not there\"\n", (u32)card, (u32)user, 0);
#ifdef ROM32_DIAG
    // (a test build: the card's failure through kaiHEN told by the answer, which the console's error report shows: module 480 + the
    // step that failed, the description that step's own result's, below 2048; 2485-0123 was fsp-srv closing the session, 0xF601)
    const u32 none = !card && card_why ? (480u + ((card_why >> 20) & 15)) | (((card_why >> 9) & 0x7FF) << 9) : SAVE_NONE;
#else
    const u32 none = SAVE_NONE;
#endif
    answer(m, slot < 0 ? none : 0, 0, 0, slot < 0 ? 0 : SAVE_OBJECT + (u32)slot);
    return 1;
}
// A request to one of the module's objects: sent on to the card's object (a save's paths given the user's folder)
static int save_request(u8 *m, u32 size, u8 *d, u32 kind, u32 *rc) {
    const u32 at = rd32(d + 4) - SAVE_OBJECT;
    take();
    const u32 what = at < SAVE_SLOTS ? slots[at].kind : SlotFree, real = what ? slots[at].real : 0, user = what ? slots[at].user : 0;
    if (what && kind == 2) slots[at].kind = SlotFree;
    give();
    *rc = 0;
    if (kind == 2) {  // closed: a save's here (the card's file system is kept); one of the card's objects closed there too
        if (what == SlotCard) {
            wr32(d + 4, real);
            *rc = forward(card_session, m, size);
        } else {
            answer(m, 0, 0, 0, 0);
        }
        return 1;
    }
    if (!what || kind != 1) {
        answer(m, SAVE_NONE, 0, 0, 0);
        return 1;
    }
    const u32 cmd = rd32(d + 24);
    char paths[2][0x301];
    if (what == SlotSave) {
        // the paths (the request's pointers, at most two: a rename's) given the user's folder
        const char *prefix = save_users[user % SAVE_USERS].prefix;
        const u32 w0 = rd32(m), w1 = rd32(m + 4);
        u8 *x = m + 8;
        if (w1 >> 31) {
            const u32 sp = rd32(x);
            x += 4 + ((sp & 1) ? 8 : 0) + 4 * (((sp >> 1) & 15) + ((sp >> 5) & 15));
        }
        const u32 nx = (w0 >> 16) & 15;
        for (u32 k = 0; k < nx && k < 2; k++, x += 8) {
            const u32 dw = rd32(x), said_size = dw >> 16;
            const char *said = (const char *)rd32(x + 4);
            char *p = paths[k];
            u32 n = 0;
            for (; prefix[n] && n < 0x300; n++) p[n] = prefix[n];
            const int root = said && said_size >= 2 && said[0] == '/' && !said[1];  // (the save's root is the user's folder itself)
            for (u32 j = 0; said && !root && j < said_size && said[j]; j++) {
                if (n >= 0x300) {
                    answer(m, SAVE_NONE, 0, 0, 0);  // (cut short, it would name another file)
                    return 1;
                }
                p[n++] = said[j];
            }
            for (u32 j = n; j < 0x301; j++) p[j] = 0;
            wr32(x, (dw & 0xFFFF) | 0x301u << 16), wr32(x + 4, (u32)p);
        }
    }
    wr32(d + 4, real);  // (the card's object in place of the module's)
    *rc = forward(card_session, m, size);
    if (*rc) return 1;
    // an object handed back (a save's OpenFile, OpenDirectory: nothing but the object after the result) made one of the module's
    u8 *r = data_start(m, 0, 0);
    if (rd32(r) && rd32(r + 16) == 0x4F434653u && !rd32(r + 24)) {
        if (what == SlotSave && (cmd == 8 || cmd == 9) && rd32(r) == 1) {
            take();
            const int slot = slot_new(SlotCard, rd32(r + 32), 0);
            give();
            if (slot >= 0) {
                wr32(r + 32, SAVE_OBJECT + (u32)slot);
            } else {  // (no room: the card's object closed, and the game told "not there")
                const u32 lost = rd32(r + 32);
                fs_call_close(lost);
                answer(m, SAVE_NONE, 0, 0, 0);
            }
        } else {
            say("[rom32] saves: command %x handed back %x objects, not served\n", cmd, rd32(r), 0);
        }
    }
    return 1;
}

// a message to a session of fsp-srv's: 1 if it was answered here
static int fs_request(u32 h, u8 *m, u32 size, u32 *rc_out) {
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
    *rc_out = 0;
    if (object - SAVE_OBJECT < SAVE_SLOTS) return save_request(m, size, (u8 *)d, kind, rc_out);
    // (a request to open a save brings nothing but its numbers: no buffer, no handle, no process id)
    if (kind == 1 && has_cmd && (cmd == 51 || cmd == 53) && !(rd32(m) >> 16) && !(rd32(m + 4) >> 31) && !d[1] &&
        (d[2] | d[3] << 8) == 0x58 && save_open(h, m, d, object))
        return 1;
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
        u32 rc;
        if (fs_request(h, m, size, &rc)) return rc;
        return forward(h, m, size);
    }
    if (is_acc(h) && acc_request(m)) return 0;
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
    if (!rc && len >= 4) acc_note(*out, (const u8 *)name);
    return rc;
}

// ---------------------------------------------------------------- the console mode (game.cfg mode=), as the game loader tells it
// The game asks nn::oe at its start, and again at each change it is told of: answered here as the mode chosen. The screen's size
// (GetDefaultDisplayResolution) is never given as larger than a Switch's in that mode, as the game loader does: docked to a 4K
// television, a Switch 2 says 3840x2160, and a game made for 1080p then draws far more than it was made for.
typedef s32 (*ModeFn)(void);
typedef void (*ResFn)(s32 *, s32 *);
static ModeFn real_operation, real_performance;
static ResFn real_resolution;
static u32 game_mode(void) {
    const u32 m = rom32_game.mode;
    return m <= 2 ? m : 0;
}
__attribute__((visibility("default"))) s32 _ZN2nn2oe16GetOperationModeEv(void) {
    if (!real_operation) real_operation = (ModeFn)next_definition("_ZN2nn2oe16GetOperationModeEv");
    const u32 m = game_mode();
    static int said;
    if (!said++) say("[rom32] the game asks the console mode: %x (0 the console's, 1 handheld, 2 docked: game.cfg mode=)\n", m, 0, 0);
    if (m) return m == 2 ? 1 : 0;  // (nn::oe::OperationMode: 0 handheld, 1 docked)
    return real_operation ? real_operation() : 0;
}
__attribute__((visibility("default"))) s32 _ZN2nn2oe18GetPerformanceModeEv(void) {
    if (!real_performance) real_performance = (ModeFn)next_definition("_ZN2nn2oe18GetPerformanceModeEv");
    const u32 m = game_mode();
    if (m) return m == 2 ? 1 : 0;  // (nn::oe::PerformanceMode: 0 normal, 1 boost, the docked one)
    return real_performance ? real_performance() : 0;
}
__attribute__((visibility("default"))) void _ZN2nn2oe28GetDefaultDisplayResolutionEPiS1_(s32 *w, s32 *h) {
    if (!real_resolution) real_resolution = (ResFn)next_definition("_ZN2nn2oe28GetDefaultDisplayResolutionEPiS1_");
    if (!real_operation) real_operation = (ModeFn)next_definition("_ZN2nn2oe16GetOperationModeEv");
    if (real_resolution) real_resolution(w, h);
    else *w = 1280, *h = 720;
    const u32 m = game_mode();
    const int small = m ? m == 1 : !real_operation || real_operation() == 0;
    const s32 w1 = small ? 1280 : 1920, h1 = small ? 720 : 1080;
    static int said;
    if (*w > w1 && *w <= 7680 && *h <= 4320) {
        if (!said++) say("[rom32] the game asks how large the screen is: told %x, not the system's %x (width, hexadecimal)\n", (u32)w1, (u32)*w, 0);
        *w = w1, *h = h1;
    }
}

// ---------------------------------------------------------------- the overlay's choices kept (ovl32)
// int nx2_rom32_keep(key, value): game.cfg written with that one key changed (value "" leaves it out, the default), every other line as
// it was. 1 when written; 0 when the card isn't open (rom32 opens it with the game's first save) or game.cfg's place isn't known.
static char keep_text[0x1000], keep_new[0x1000];
static int same_key(const char *line, u32 n, const char *key) {
    u32 k = 0;
    while (key[k] && k < n && line[k] == key[k]) k++;
    return !key[k] && k < n && line[k] == '=';
}
__attribute__((visibility("default"))) int nx2_rom32_keep(const char *key, const char *value) {
    if (!key || !*key || !value) return 0;
    char path[0x200];
    for (u32 k = 0; k < sizeof path; k++) path[k] = rom32_game.cfg[k];
    path[sizeof path - 1] = 0;
    if (path[0] != '/') return 0;
    take();
    if (!card_sd) {
        give();
        return 0;
    }
    // what game.cfg has
    u32 had = 0, file = 0, got = 0;
    if (!open_file(card_sd, path, 1, &file)) {
        while (had < sizeof keep_text - 1 && !file_read(file, had, keep_text + had, sizeof keep_text - 1 - had, &got) && got) had += got;
        fs_call_close(file);
    }
    keep_text[had] = 0;
    // the same, with the key's line changed (or left out, or added at the end)
    u32 n = 0, put = 0;
    const u32 kl = str_len(key), vl = str_len(value);
    for (u32 at = 0; at < had;) {
        u32 e = at;
        while (e < had && keep_text[e] != '\n') e++;
        const u32 len = e - at;
        if (same_key(keep_text + at, len, key)) {
            if (vl && !put && n + kl + vl + 2 < sizeof keep_new) {
                memcpy(keep_new + n, key, kl), n += kl, keep_new[n++] = '=';
                memcpy(keep_new + n, value, vl), n += vl, keep_new[n++] = '\n';
            }
            put = 1;
        } else if (len && n + len + 1 < sizeof keep_new) {
            memcpy(keep_new + n, keep_text + at, len), n += len, keep_new[n++] = '\n';
        }
        at = e + 1;
    }
    if (!put && vl && n + kl + vl + 2 < sizeof keep_new) {
        memcpy(keep_new + n, key, kl), n += kl, keep_new[n++] = '=';
        memcpy(keep_new + n, value, vl), n += vl, keep_new[n++] = '\n';
    }
    // written again: deleted, made, written (the card's file system doesn't write over a longer file's end)
    set_path(path);
    const Bufs b = {(u32)path_buf, sizeof path_buf, 0, 0, 0, 0};
    fs_call(card_sd, 1, 0, 0, &b, 0, 0, 0);  // DeleteFile
    u8 in[16];
    memset(in, 0, sizeof in);
    u32 rc = fs_call(card_sd, 0, in, sizeof in, &b, 0, 0, 0);  // CreateFile(size 0)
    if (!rc) rc = open_file(card_sd, path, 2 | 4, &file);
    if (!rc) {
        u8 w[24];
        memset(w, 0, sizeof w);
        wr32(w, 1), wr64(w + 8, 0), wr64(w + 16, n);  // (option 1: flush)
        const Bufs wb = {0, 0, (u32)keep_new, n, 0, 0};
        rc = n ? fs_call(file, 1, w, sizeof w, &wb, 0, 0, 0) : 0;  // IFile::Write
        fs_call_close(file);
    }
    give();
    say("[rom32] the overlay's choice kept in game.cfg: %x (0: written)\n", rc, 0, 0);
    return !rc;
}
#endif
