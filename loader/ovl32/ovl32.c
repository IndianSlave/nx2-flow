// SPDX-License-Identifier: GPL-2.0-or-later

// ovl32: nx2-flow's in-game overlay for a 32-bit game: the frame rate counter at the top left, and a menu (Plus and Minus held two
// seconds, by default) with what makes sense without the game loader: the frame rate limit, the CPU boost, the counter on or off.
//
// A 32-bit game runs in place of an installed title (Atmosphère on a Switch 1, kaiHEN on a Switch 2), not in the game loader, whose
// overlay (loader/runtime/nvnwatch.c) is 64-bit. This module is one more subsdk in that title's exefs/, and takes some of the
// game's calls to its SDK as rom32 does (rom32.c says how): a name defined here with default visibility is the one rtld gives
// the game, and the SDK's own is found after this module in memory (next_definition).
//
// - NVN: nvnBootstrapLoader, and nvnDeviceGetProcAddress as it gives it, hand the game this module's functions for a few of the
//   driver's: the window's textures, its crop and present interval, and nvnQueuePresentTexture. Before each picture is shown, a
//   list of commands of this module's copies the counter's image (drawn by the processor in a pool of memory of its own) into the
//   window's texture about to be shown. Only copies of a buffer to a texture: nothing of the game's state is touched.
// - The menu: the game is held in its call that shows a picture; the menu is drawn into the pool and shown through the game's own
//   window, its textures taken in turn, until it is closed.
// - The controllers: the game's own calls of nn::hid::GetNpadState(s) are taken here (and given back with nothing pressed while
//   the menu is open or its buttons are held); the menu reads the same functions of the SDK's itself, for the controllers the
//   game read.
// - The settings: a block in this module's data ("OVL32CFG", below), which nx2-flow writes into the NSO as it puts it in exefs/.
//   What is chosen in the menu lasts until the game is closed.
//
// In 32-bit NVN the pointers are 32 bits and the GPU's addresses and the command handles 64: each function is called here through
// a pointer of its own type, so the compiler passes a 64-bit argument as the 32-bit ABI wants (in a pair of registers).
// No C library: it runs on the game's threads, inside their calls. What it does is said to the debugger's output
// (svcOutputDebugString: yuzu's log has it as Debug.Emulated).

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed short s16;
typedef signed int s32;
typedef signed long long s64;

#define HIDDEN __attribute__((visibility("hidden")))
#define EXPORT __attribute__((visibility("default")))

// ---------------------------------------------------------------- the C library's few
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
HIDDEN int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return (u8)*a - (u8)*b;
}
static int eq(const char *a, const char *b) { return !strcmp(a, b); }
static int begins(const char *s, const char *with) {
    while (*with)
        if (*s++ != *with++) return 0;
    return 1;
}
static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

// ---------------------------------------------------------------- the kernel's (svc.S)
u32 ovl_svc_query(void *info, u32 unused, u32 addr) HIDDEN;
void ovl_svc_sleep(u64 ns) HIDDEN;
u64 ovl_svc_tick(void) HIDDEN;
void ovl_svc_debug(const char *s, u32 n) HIDDEN;
extern const u8 ovl_font[] HIDDEN;  // (24x36 cells, 16 a row, from character 32: 8 bytes, 224 widths, the 384-wide atlas)

static u64 tick_freq;
static u64 now(void) { return ovl_svc_tick(); }
static void sleep_ticks(u64 t) {
    if (t) ovl_svc_sleep(t * 1000000000ull / tick_freq);
}

// ---------------------------------------------------------------- what it says (the debugger's output, and rom32's log on the card)
// A Switch 2 shows nothing of svcOutputDebugString: the lines are also kept here and written to rom32's log (sdmc:/nx2-flow/
// rom32-log.txt) through its nx2_rom32_log, once rom32 has the card. Without that function, they are only said to the debugger.
typedef int (*Rom32Log)(const char *);
static char log_buf[16384];
static u32 log_n, log_lost;
static volatile int log_lock;
static Rom32Log rom32_log;
static int rom32_looked;
static void log_take(void) {
    while (__atomic_exchange_n(&log_lock, 1, __ATOMIC_ACQUIRE)) ovl_svc_sleep(100000);
}
static void log_give(void) { __atomic_store_n(&log_lock, 0, __ATOMIC_RELEASE); }
static void log_keep(const char *s, u32 n) {
    log_take();
    if (log_n + n <= sizeof log_buf) memcpy(log_buf + log_n, s, n), log_n += n;
    else log_lost++;
    log_give();
}
static u32 any_definition(const char *name);
// the lines kept, written (on a game's thread, with its SDK running: never from the module's init)
static void log_flush(void) {
    if (!rom32_looked) rom32_looked = 1, rom32_log = (Rom32Log)any_definition("nx2_rom32_log");
    if (!rom32_log || !log_n) return;
    log_take();
    u32 at = 0;
    while (at < log_n) {
        u32 e = at;
        while (e < log_n && log_buf[e] != '\n') e++;
        if (e == log_n) break;  // (a line not ended yet)
        char line[300];
        u32 n = e + 1 - at < sizeof line - 1 ? e + 1 - at : sizeof line - 2;
        memcpy(line, log_buf + at, n);
        if (line[n - 1] != '\n') line[n++] = '\n';
        line[n] = 0;
        if (!rom32_log(line)) break;  // (its log isn't open yet: kept for later)
        at = e + 1;
    }
    for (u32 k = at; k < log_n; k++) log_buf[k - at] = log_buf[k];
    log_n -= at;
    if (log_lost && !log_n) {
        char line[64] = "[ovl32] (lines left out: the buffer was full)\n";
        log_lost = 0;
        rom32_log(line);
    }
    log_give();
}
// a line: the text, with %x (hexadecimal), %u (decimal) and %s in it
static void say(const char *fmt, u32 a, u32 b, u32 c) {
    char line[256];
    const u32 args[3] = {a, b, c};
    u32 n = 0, k = 0;
    for (const char *f = fmt; *f && n < sizeof line - 40; f++) {
        if (f[0] == '%' && (f[1] == 'x' || f[1] == 'u' || f[1] == 's')) {
            const char how = *++f;
            const u32 v = k < 3 ? args[k++] : 0;
            if (how == 's') {
                for (const char *s = (const char *)v; s && *s && n < sizeof line - 40; s++) line[n++] = *s;
            } else if (how == 'x') {
                int started = 0;
                for (int s = 28; s >= 0; s -= 4) {
                    const u32 dgt = (v >> s) & 15;
                    if (dgt || started || !s) line[n++] = (char)(dgt < 10 ? '0' + dgt : 'a' + dgt - 10), started = 1;
                }
            } else {
                char t[12];
                int m = 0;
                u32 x = v;
                do t[m++] = (char)('0' + x % 10), x /= 10;
                while (x);
                while (m) line[n++] = t[--m];
            }
        } else {
            line[n++] = *f;
        }
    }
    line[n] = 0;
    ovl_svc_debug(line, n);
    log_keep(line, n);
}

// ---------------------------------------------------------------- the settings (nx2-flow writes them into the NSO)
// Found by its first 8 bytes in the NSO's file (its data segment isn't compressed); little endian. Version 1:
//   +0  "OVL32CFG"        +8  u32 version (1)      +12 u32 the block's size (96)
//   +16 u32 counter       (1: the frame rate counter shown from the start, 0: only once the menu turns it on)
//   +20 u32 limit         (the frame rate limit: 0 the game's own, 1 unlocked, 30, 60)
//   +24 u32 boost         (the CPU boost: 0 as the game asks for it, 1 always on)
//   +28 u32 overlay       (0: nothing of this module's at all, the game's calls go straight to its SDK)
//   +32 char keys[64]     (the buttons that open the menu, as overlay_keys in nx2-flow: "plus+minus/2,l+up+rstick/0"; empty:
//                          those defaults)
typedef struct {
    char magic[8];
    u32 version, size;
    u32 counter, limit, boost, overlay;
    char keys[64];
} Settings;
_Static_assert(sizeof(Settings) == 96, "the settings block");
__attribute__((used, aligned(8))) static volatile Settings settings = {
    {'O', 'V', 'L', '3', '2', 'C', 'F', 'G'}, 1, sizeof(Settings), 1, 0, 0, 1, "plus+minus/2,l+up+rstick/0"};

static int counter_on = 1, limit = 0, boost = 0, overlay_on = 1;
static int settings_read;
static void read_settings(void) {
    if (settings_read) return;
    settings_read = 1;
    if (settings.version == 1) {
        counter_on = settings.counter != 0;
        limit = (int)settings.limit;
        if (limit != 0 && limit != 1 && limit != 30 && limit != 60) limit = 0;
        boost = settings.boost != 0;
        overlay_on = settings.overlay != 0;
    }
}

// ---------------------------------------------------------------- the next module's own: as rtld's search would find it after us
// (rom32.c's: a name this module defines takes the game's calls, and the SDK's own is the first module after this one to define it)
extern const u8 __module_start[] HIDDEN, __bss_end[] HIDDEN;
static int query_region(u32 addr, u32 *base, u32 *size, u32 *perm) {
    u32 info[16];
    memset(info, 0, sizeof info);
    if (ovl_svc_query(info, 0, addr)) return 0;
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

// The system counter's frequency, from the SDK (nn::os::GetSystemTickFrequency is inline, not exported; reading CNTFRQ here ended
// yuzu, 2026-12-15; a Switch 2's counter isn't a Switch's 19.2 MHz). Its Tick and TimeSpan, classes of 8 bytes, are returned
// through memory (r0) and passed in r2 and r3.
static u64 freq_find(void) {
    typedef void (*ToTick)(s64 *, s64);
    const ToTick to_tick = (ToTick)any_definition("_ZN2nn2os13ConvertToTickENS_8TimeSpanE");
    if (to_tick) {
        s64 t = 0;
        to_tick(&t, 1000000000);  // (the ticks of a second)
        say("[ovl32] the system's counter, by nn::os::ConvertToTick: %u a second\n", (u32)t, 0, 0);
        if (t > 1000000 && t < 1000000000) return (u64)t;
    }
    const ToTick to_span = (ToTick)any_definition("_ZN2nn2os17ConvertToTimeSpanENS0_4TickE");
    if (to_span) {
        s64 ns = 0;
        to_span(&ns, 1ll << 32);
        const u64 f = ns > 0 ? ((1ull << 32) * 1000000000ull + (u64)ns / 2) / (u64)ns : 0;
        say("[ovl32] the system's counter, by nn::os::ConvertToTimeSpan: %u a second\n", (u32)f, 0, 0);
        if (f > 1000000 && f < 1000000000) return f;
    }
    const u64 t0 = ovl_svc_tick();  // (measured, roughly: a twentieth of a second slept)
    ovl_svc_sleep(50000000);
    const u64 f = (ovl_svc_tick() - t0) * 20;
    say("[ovl32] the system's counter, measured: about %u a second\n", (u32)f, 0, 0);
    return f ? f : 1;
}
// ---------------------------------------------------------------- every module in memory, and the game's slots for names taken here
// On a Switch 2 a Switch 1 game's process also has the system's code for Switch games (nnCompat), which defines nvnBootstrapLoader
// itself and comes first in rtld's search: the game's call went there, never here, and the overlay drew nothing (2026-12-15). So
// the module's init (rtld calls every module's DT_INIT before the game starts) points the game's own slots for each name taken
// here at this module's, and keeps the system's code's own as the function to call, else what the slots held, else the SDK's.
// (This module is linked -Bsymbolic: its own references to the names it exports, such as the address it writes into those slots,
// are its own; without it they went through its GOT, which rtld bound to nnCompat's nvnBootstrapLoader, 2026-12-16.)
// A 32-bit game's system modules put their MOD0 past their code, in the next region.
typedef struct {
    u32 base, size;
    u32 hash, symtab, strtab, rel, relsz, jmprel, pltrelsz, rela, relasz;
    int compat;  // (the system's code for Switch games: it defines nn::compat:: and nn::ro::LookupNextSymbolForCompat)
} Mod;
static Mod mods[24];
static int mod_count = -1;
static int readable(u32 addr) {
    u32 base, size, perm;
    return query_region(addr, &base, &size, &perm) && (perm & 1);
}
static int mod_read(u32 base, u32 size, Mod *o) {
    const u8 *m = (const u8 *)base;
    const u32 mod0 = rd32(m + 4);
    if ((mod0 & 3) || mod0 > 0x10000000u) return 0;
    if (mod0 + 8 > size && !(readable(base + mod0) && readable(base + mod0 + 7))) return 0;  // (past the code: the system's)
    if (rd32(m + mod0) != 0x30444F4Du) return 0;
    memset(o, 0, sizeof *o);
    o->base = base, o->size = size;
    const u8 *dyn = m + mod0 + (int)rd32(m + mod0 + 4);
    for (int k = 0; k < 128; k++, dyn += 8) {
        const u32 tag = rd32(dyn), v = rd32(dyn + 4);
        if (!tag) break;
        if (tag == 4) o->hash = v;
        else if (tag == 6) o->symtab = v;
        else if (tag == 5) o->strtab = v;
        else if (tag == 17) o->rel = v;
        else if (tag == 18) o->relsz = v;
        else if (tag == 23) o->jmprel = v;
        else if (tag == 2) o->pltrelsz = v;
        else if (tag == 7) o->rela = v;
        else if (tag == 8) o->relasz = v;
    }
    return o->hash && o->symtab && o->strtab;
}
static const u8 *mod_sym(const Mod *o, u32 i) { return (const u8 *)o->base + o->symtab + i * 16; }
static const char *mod_name(const Mod *o, const u8 *sym) { return (const char *)o->base + o->strtab + rd32(sym); }
static u32 mod_nsym(const Mod *o) { return rd32((const u8 *)o->base + o->hash + 4); }
// the address `name` has in module o (0: it doesn't define it)
static u32 mod_defines(const Mod *o, const char *name) {
    const u8 *m = (const u8 *)o->base;
    const u32 nbucket = rd32(m + o->hash), *bucket = (const u32 *)(m + o->hash + 8), *chain = bucket + nbucket;
    if (!nbucket) return 0;
    for (u32 i = bucket[elf_hash(name) % nbucket]; i; i = chain[i]) {
        const u8 *sym = mod_sym(o, i);
        if (eq(mod_name(o, sym), name) && rd32(sym + 4) && *(const u16 *)(sym + 14)) return o->base + rd32(sym + 4);
    }
    return 0;
}
static void mods_find(void) {
    if (mod_count >= 0) return;
    mod_count = 0;
    u32 at = 0;
    for (int regions = 0; regions < 4096 && mod_count < (int)(sizeof mods / sizeof *mods); regions++) {
        u32 base, size, perm;
        if (!query_region(at, &base, &size, &perm) || base + size <= at) break;
        if ((perm & 7) == 5 && mod_read(base, size, &mods[mod_count])) {
            Mod *o = &mods[mod_count++];
            const u32 n = mod_nsym(o);
            for (u32 i = 1; i < n && i < 200000 && !o->compat; i++) {
                const u8 *sym = mod_sym(o, i);
                const char *sn = mod_name(o, sym);
                if (*(const u16 *)(sym + 14) && (begins(sn, "_ZN2nn6compat") || begins(sn, "_ZN2nn2ro25LookupNextSymbolForCompat"))) o->compat = 1;
            }
        }
        at = base + size;
        if (!at) break;  // (the end of the address space)
    }
}
void ovl32_init(void) HIDDEN;
static int mod_is_mine(const Mod *o) { return (u32)ovl32_init - o->base < o->size; }  // (its code holds this module's init)
// `name` in any module but this one: the system's code for Switch games first, then the first module in memory to define it
static u32 any_definition(const char *name) {
    mods_find();
    u32 other = 0;
    for (int k = 0; k < mod_count; k++) {
        if (mod_is_mine(&mods[k])) continue;
        const u32 a = mod_defines(&mods[k], name);
        if (a && mods[k].compat) return a;
        if (a && !other) other = a;
    }
    return other;
}
static int writable(u32 addr) {
    u32 base, size, perm;
    return query_region(addr, &base, &size, &perm) && (perm & 2);
}
// The game's slots for `name` (its modules' relocations of that name, undefined there) pointed at `mine`; *real gets what they
// held when that is a module's definition other than this one's, else the system's code's own, else the first other module's.
static u32 slots_take(const char *name, void *mine, void **real) {
    u32 got = 0, kept = 0, held = 0;
    const u32 best = any_definition(name);
    for (int k = 0; k < mod_count; k++) {
        const Mod *o = &mods[k];
        if (mod_is_mine(o)) continue;
        const u32 tables[3][2] = {{o->rel, o->relsz}, {o->jmprel, o->pltrelsz}, {o->rela, o->relasz}};
        for (int t = 0; t < 3; t++) {
            const u32 step = t == 2 ? 12 : 8;
            for (u32 r = 0; tables[t][0] && r + step <= tables[t][1]; r += step) {
                const u8 *e = (const u8 *)o->base + tables[t][0] + r;
                const u32 info = rd32(e + 4), type = info & 0xFF, si = info >> 8;
                if (!si || (type != 2 && type != 21 && type != 22)) continue;  // (ABS32, GLOB_DAT, JUMP_SLOT)
                const u8 *sym = mod_sym(o, si);
                if (*(const u16 *)(sym + 14) || !eq(mod_name(o, sym), name)) continue;  // (defined there: its own)
                const u32 slot = o->base + rd32(e);
                const u32 v = *(volatile u32 *)slot;
                if (o->compat) continue;  // (the system's code keeps its own calls)
                int theirs = 0;  // (it holds a definition of another module's: what rtld bound it to)
                for (int j = 0; j < mod_count && v && v != (u32)mine; j++)
                    if (!mod_is_mine(&mods[j]) && mod_defines(&mods[j], name) == v) theirs = 1;
                if (!held) held = theirs ? v : best;
                if (v == (u32)mine) {
                    kept++;
                    continue;
                }
                if (writable(slot)) *(volatile u32 *)slot = (u32)mine, got++;
            }
        }
    }
    for (int k = 0; k < mod_count; k++)  // (the system's code's own first)
        if (mods[k].compat && mod_defines(&mods[k], name)) held = mod_defines(&mods[k], name);
    if (real && !*real && held) *real = (void *)held;
    if (got || kept) say("[ovl32] %s: %u of the game's slots pointed here, %u were already;", (u32)name, got, kept);
    if (got || kept) say(" the real one at %x\n", held, 0, 0);
    return got + kept;
}
// the first things done, on the first call of the game's that comes here
static void start(void) {
    static int started;
    if (started) return;
    started = 1;
    read_settings();
    tick_freq = freq_find();
    say("[ovl32] the overlay of nx2-flow for a 32-bit game: counter %u, limit %u, boost %u\n", (u32)counter_on, (u32)limit, (u32)boost);
    say("[ovl32] the system's counter: %u a second; the menu opens with %s\n", (u32)tick_freq, (u32)(const char *)settings.keys, 0);
}

// ---------------------------------------------------------------- the controllers (the game's own calls of nn::hid)
// NpadButton's bits
enum {
    B_A = 1 << 0, B_B = 1 << 1, B_X = 1 << 2, B_Y = 1 << 3, B_LSTICK = 1 << 4, B_RSTICK = 1 << 5, B_L = 1 << 6, B_R = 1 << 7,
    B_ZL = 1 << 8, B_ZR = 1 << 9, B_PLUS = 1 << 10, B_MINUS = 1 << 11, B_LEFT = 1 << 12, B_UP = 1 << 13, B_RIGHT = 1 << 14,
    B_DOWN = 1 << 15,
    B_ANY_LEFT = B_LEFT | 1 << 16 | 1 << 20, B_ANY_UP = B_UP | 1 << 17 | 1 << 21, B_ANY_RIGHT = B_RIGHT | 1 << 18 | 1 << 22,
    B_ANY_DOWN = B_DOWN | 1 << 19 | 1 << 23,
};
// The menu's buttons (overlay_keys), each combination held for its own time first: 0 opens it at once
#define COMBOS 8
static struct {
    u32 buttons;
    u64 wait_ticks, held_since;
    int armed;  // (let go since it last opened the menu)
} combo[COMBOS];
static int combos;
static u32 opened_by;
static const struct {
    const char *name;
    u32 bit;
} button_names[] = {{"a", B_A},       {"b", B_B},         {"x", B_X},       {"y", B_Y},         {"l", B_L},       {"r", B_R},
                    {"zl", B_ZL},     {"zr", B_ZR},       {"plus", B_PLUS}, {"minus", B_MINUS}, {"up", B_UP},     {"down", B_DOWN},
                    {"left", B_LEFT}, {"right", B_RIGHT}, {"lstick", B_LSTICK}, {"rstick", B_RSTICK}};
static int combos_read(const char *text) {  // (nvnwatch.c's ov_combos_read)
    combos = 0;
    const char *p = text;
    while (p && *p && combos < COMBOS) {
        u32 buttons = 0;
        int known = 1, wait = 0;
        char name[16];
        for (;;) {
            u32 n = 0;
            while (*p && *p != '+' && *p != '/' && *p != ',' && n < sizeof name - 1) name[n++] = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p), p++;
            name[n] = 0;
            u32 bit = 0;
            for (u32 k = 0; k < sizeof button_names / sizeof button_names[0]; k++)
                if (eq(name, button_names[k].name)) bit = button_names[k].bit;
            if (!bit) known = 0;
            buttons |= bit;
            if (*p != '+') break;
            p++;
        }
        if (*p == '/') {
            p++;
            while (*p >= '0' && *p <= '9') wait = wait * 10 + (*p++ - '0');
        }
        while (*p && *p != ',') p++, known = 0;
        if (*p == ',') p++;
        if (wait > 10) wait = 10;
        int twice = 0;
        for (int k = 0; k < combos; k++) twice |= combo[k].buttons == buttons;
        if (known && !twice && __builtin_popcount(buttons) >= 2) {
            combo[combos].buttons = buttons, combo[combos].wait_ticks = (u64)wait * tick_freq;
            combo[combos].held_since = 0, combo[combos].armed = 1;
            combos++;
        }
    }
    return combos;
}
static char combo_said[64];  // (the first combination, for the menu's help: "hold + and - for 2 seconds")
static void combos_setup(void) {
    char keys[65];
    for (int k = 0; k < 64; k++) keys[k] = settings.keys[k];
    keys[64] = 0;
    if (!*keys || !combos_read(keys)) combos_read("plus+minus/2,l+up+rstick/0");
    static const char *const shown[16] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "-", "Up", "Down", "Left", "Right", "L stick", "R stick"};
    char *e = combo_said;
    const u32 secs = combos ? (u32)(combo[0].wait_ticks / tick_freq) : 0;
    const char *head = secs ? "hold " : "press ";
    while (*head) *e++ = *head++;
    for (u32 j = 0, n = 0, all = combos ? (u32)__builtin_popcount(combo[0].buttons) : 0; j < 16; j++) {
        if (!combos || !(combo[0].buttons & button_names[j].bit)) continue;
        const char *sep = !n ? "" : n + 1 == all ? " and " : ", ";
        while (*sep) *e++ = *sep++;
        for (const char *t = shown[j]; *t;) *e++ = *t++;
        n++;
    }
    if (secs) {
        const char *t = " for ";
        while (*t) *e++ = *t++;
        if (secs >= 10) *e++ = '1';
        *e++ = (char)('0' + secs % 10);
        for (t = secs == 1 ? " second" : " seconds"; *t;) *e++ = *t++;
    } else {
        const char *t = " together";
        while (*t) *e++ = *t++;
    }
    *e = 0;
}

// The SDK's functions that give the controllers' state, taken here: GetNpadState (one state) and GetNpadStates (the latest few),
// for the five kinds of state of 0x28 bytes (the sampling number, the buttons, the two sticks, the attributes). The controller's
// id is a const unsigned int&: its mangling, j, is said here also as m (unsigned long) in case the SDK's compiler had it so.
#define PAD_KINDS 20
static const char *const pad_names[PAD_KINDS] = {
    "_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj",       "_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKj",
    "_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKj",       "_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKj",
    "_ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKj",      "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj",
    "_ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj",    "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj",
    "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKj",     "_ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKj",
    "_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKm",       "_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKm",
    "_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKm",       "_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKm",
    "_ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKm",      "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKm",
    "_ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKm",    "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKm",
    "_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKm",     "_ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKm"};
static int pad_many(int k) { return k % 10 >= 5; }
typedef void (*PadOne)(void *, const u32 *);
typedef int (*PadMany)(void *, int, const u32 *);
static void *pad_real[PAD_KINDS];
static int pad_looked[PAD_KINDS];
static u32 pad_ids[PAD_KINDS];  // (the controllers the game read with each: bit n for id n (0 to 7), 8 for 0x10, 9 for 0x20)
static volatile int menu_open, combo_held;
static u64 input_back_at;
static u32 input_hidden;
static int input_hides(void) { return menu_open || combo_held || (input_back_at && now() < input_back_at); }
static u32 combo_in(u32 b) {  // (the buttons of the combinations of two or more that are whole among these)
    u32 got = 0;
    for (int k = 0; k < combos; k++) {
        const u32 c = combo[k].buttons;
        if (combo[k].armed && (b & c) == c) got |= c;
    }
    return got;
}
static void *pad_function(int k) {
    if (!pad_looked[k]) {
        pad_real[k] = (void *)next_definition(pad_names[k]);
        pad_looked[k] = 1;
        say("[ovl32] the game reads its controllers with %s: the SDK's is %x\n", (u32)pad_names[k], (u32)pad_real[k], 0);
    }
    return pad_real[k];
}
static int id_bit(u32 id) { return id < 8 ? (int)id : id == 0x10 ? 8 : id == 0x20 ? 9 : -1; }
static u32 bit_id(int b) { return b < 8 ? (u32)b : b == 8 ? 0x10 : 0x20; }
// after the SDK's: the states given to the game, with nothing pressed in them while the menu has the controllers
static void pad_after(int k, u8 *s, int n, const u32 *id) {
    if (id) {
        const int b = id_bit(*id);
        if (b >= 0) pad_ids[k] |= 1u << b;
    }
    if (!s || n < 1) return;
    if (!input_hides()) {
        if (!combo_in(rd32(s + 8))) return;
        combo_held = 1;  // (until the next picture says)
    }
    input_hidden++;
    for (int j = 0; j < n && j < 64; j++) memset(s + j * 0x28 + 8, 0, 24);  // (the buttons and the two sticks)
}
static u32 pad_calls, pad_said;
static void pad_first(int k) {
    if (!(pad_said & (1u << k))) pad_said |= 1u << k, say("[ovl32] the game reads its controllers with %s (the SDK's at %x)\n", (u32)pad_names[k], (u32)pad_real[k], 0);
    if (!(pad_calls++ & 255)) log_flush();
}
static void pad_one(int k, u8 *s, const u32 *id) {
    start();
    pad_first(k);
    const PadOne f = (PadOne)pad_function(k);
    if (!f) return;
    f(s, id);
    pad_after(k, s, 1, id);
}
static int pad_states(int k, u8 *s, int count, const u32 *id) {
    start();
    pad_first(k);
    const PadMany f = (PadMany)pad_function(k);
    if (!f) return 0;
    const int r = f(s, count, id);
    pad_after(k, s, r < count ? r : count, id);
    return r;
}
#define PAD1(k, sym) \
    EXPORT void sym(u8 *s, const u32 *id) { pad_one(k, s, id); }
#define PADN(k, sym) \
    EXPORT int sym(u8 *s, int n, const u32 *id) { return pad_states(k, s, n, id); }
PAD1(0, _ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj)
PAD1(1, _ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKj)
PAD1(2, _ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKj)
PAD1(3, _ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKj)
PAD1(4, _ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKj)
PADN(5, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj)
PADN(6, _ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj)
PADN(7, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj)
PADN(8, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKj)
PADN(9, _ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKj)
PAD1(10, _ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKm)
PAD1(11, _ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKm)
PAD1(12, _ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKm)
PAD1(13, _ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKm)
PAD1(14, _ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKm)
PADN(15, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKm)
PADN(16, _ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKm)
PADN(17, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKm)
PADN(18, _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKm)
PADN(19, _ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKm)
static void *const pad_mine[PAD_KINDS] = {
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj,    (void *)_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKj,
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKj,    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKj,
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKj,   (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj,
    (void *)_ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj, (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj,
    (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKj,  (void *)_ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKj,
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKm,    (void *)_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKm,
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKm,    (void *)_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKm,
    (void *)_ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKm,   (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKm,
    (void *)_ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKm, (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKm,
    (void *)_ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyLeftStateEiRKm,  (void *)_ZN2nn3hid13GetNpadStatesEPNS0_17NpadJoyRightStateEiRKm};
// The buttons held now, on every controller the game read (by the SDK's own functions: the game set up hid before it read them)
static u32 buttons_now(void) {
    u32 b = 0;
    u8 st[0x40] __attribute__((aligned(8)));
    for (int k = 0; k < PAD_KINDS; k++) {
        if (!pad_ids[k] || !pad_real[k]) continue;
        for (int i = 0; i < 10; i++) {
            if (!(pad_ids[k] & (1u << i))) continue;
            const u32 id = bit_id(i);
            memset(st, 0, sizeof st);
            if (pad_many(k)) {
                if (((PadMany)pad_real[k])(st, 1, &id) < 1) continue;
            } else ((PadOne)pad_real[k])(st, &id);
            if (rd32(st + 0x20) & 1) b |= rd32(st + 8);  // (connected: its buttons)
        }
    }
    return b;
}

// ---------------------------------------------------------------- the game's NVN: the functions taken, and those the overlay uses
typedef struct {
    s32 x, y, z, w, h, d;
} Region;  // (NVNcopyRegion)
static struct {
    void (*pb_defaults)(void *);
    void (*pb_device)(void *, void *);
    void (*pb_storage)(void *, void *, u32);
    void (*pb_flags)(void *, s32);
    u32 (*pool_init)(void *, void *);
    u64 (*pool_addr)(const void *);
    u32 (*cb_init)(void *, void *);
    void (*cb_cmd)(void *, void *, s32, u32);
    void (*cb_ctrl)(void *, void *, u32);
    void (*begin)(void *);
    u64 (*end)(void *);
    void (*copy)(void *, u64, const void *, const void *, const Region *, s32);
    void (*tex_copy)(void *, const void *, const void *, const Region *, const void *, const void *, const Region *, s32);
    void (*submit)(void *, s32, const u64 *);
    s32 (*width)(const void *);
    s32 (*height)(const void *);
    s32 (*format)(const void *);
    void (*crop)(const void *, s32 *);
    s32 (*acquire)(void *, void *, s32 *);
    u32 (*sync_init)(void *, void *);
    s32 (*sync_wait)(void *, u64);
    void (*fence)(void *, void *, s32, s32);
    void (*flush)(void *);
    s32 (*origin)(const void *);
    s32 (*cmd_free)(const void *);
    s32 (*ctrl_free)(const void *);
    s32 (*builder_count)(const void *);
    void *(*builder_texture)(const void *, s32);
} nv;
typedef void *(*BootFn)(const char *);
typedef void *(*GetProcFn)(void *, const char *);
static BootFn real_boot;
static GetProcFn real_get;
static void *device;
static void (*real_present)(void *, void *, s32);
static void (*real_set_textures)(void *, s32, void *const *);
static u32 (*real_window_init)(void *, void *);
static void (*real_set_crop)(void *, s32, s32, s32, s32);
static void (*real_set_interval)(void *, s32);
static void (*real_wb_device)(void *, void *), (*real_qb_device)(void *, void *);
static int top_first;  // (the game's windows have their origin at the upper left: a texture's first row is the screen's top)

// the windows: their builders' textures, and the crop the game gave each
static struct {
    void *builder, *window;
    u32 count;
    int pf;  // (1 + its pixels' layout, 0 not looked at yet)
    void *tex[8];
} wins[4];
static u32 win_count;
static struct {
    void *window;
    s32 r[4];
} crops[4];
static int game_interval = 1;

static void set_textures(void *b, s32 n, void *const *t) {
    if (n > 0 && n <= 8 && t) {
        u32 k = 0;
        while (k < win_count && wins[k].builder != b) k++;
        if (k == win_count && k < 4) win_count++;
        if (k < 4) {
            wins[k].builder = b, wins[k].window = 0, wins[k].count = (u32)n, wins[k].pf = 0;
            for (s32 j = 0; j < n; j++) wins[k].tex[j] = t[j];
        }
    }
    real_set_textures(b, n, t);
}
static u32 window_init(void *window, void *builder) {
    const u32 r = real_window_init(window, builder);
    if (!(r & 0xFF)) return r;
    int known = 0;
    for (u32 k = 0; k < win_count; k++)
        if (wins[k].builder == builder) wins[k].window = window, known = 1;
    say("[ovl32] a window made (%x, builder %x)%s\n", (u32)window, (u32)builder, (u32)(known ? "" : ": its textures weren't seen"));
    if (known || !real_get || !device) return r;
    // (a builder whose textures weren't set through this: the newer drivers tell them)
    *(void **)&nv.builder_count = real_get(device, "nvnWindowBuilderGetNumTextures");
    *(void **)&nv.builder_texture = real_get(device, "nvnWindowBuilderGetTexture");
    const s32 n = nv.builder_count && nv.builder_texture ? nv.builder_count(builder) : 0;
    if (n <= 0 || n > 8) return r;
    u32 k = 0;
    while (k < win_count && wins[k].window != window) k++;
    if (k == win_count && k < 4) win_count++;
    if (k == 4) return r;
    wins[k].builder = builder, wins[k].window = window, wins[k].count = (u32)n, wins[k].pf = 0;
    for (s32 j = 0; j < n; j++) wins[k].tex[j] = nv.builder_texture(builder, j);
    return r;
}
static void set_crop(void *window, s32 x, s32 y, s32 w, s32 h) {
    u32 k = 0;
    while (k < 4 && crops[k].window && crops[k].window != window) k++;
    if (k < 4) {
        static u32 says;
        if ((crops[k].r[0] != x || crops[k].r[1] != y || crops[k].r[2] != w || crops[k].r[3] != h) && says++ < 16)
            say("[ovl32] the game crops its window to %ux%u from %x\n", (u32)w, (u32)h, (u32)(x | y << 16));
        crops[k].window = window, crops[k].r[0] = x, crops[k].r[1] = y, crops[k].r[2] = w, crops[k].r[3] = h;
    }
    real_set_crop(window, x, y, w, h);
}
#include "../runtime/pace.h"  // (the frame rate limit's sums, the 64-bit overlay's own)
static int interval_now = -1;
static void set_interval(void *window, s32 interval) {  // (the game's own figure, kept; the limit's while there is one)
    game_interval = interval;
    real_set_interval(window, pace_interval(limit, game_interval));
}
static void wb_device(void *b, void *d) {
    if (d) device = d;
    real_wb_device(b, d);
}
static void qb_device(void *b, void *d) {
    if (d) device = d;
    real_qb_device(b, d);
}
static void present(void *queue, void *window, s32 index);

static void *get_proc(void *dev, const char *name);
// the driver's function `name` is `p`: the game is given this module's in its place for those it watches
static void *watched(const char *name, void *p) {
    if (!p || !overlay_on) return p;
#define TAKE(n, real, mine)                                \
    if (eq(name, n)) {                                     \
        if (!real) *(void **)&real = p;                    \
        return (void *)mine;                               \
    }
    if (eq(name, "nvnDeviceGetProcAddress")) {
        if (!real_get) real_get = (GetProcFn)p;
        return (void *)get_proc;
    }
    TAKE("nvnQueuePresentTexture", real_present, present)
    TAKE("nvnWindowBuilderSetTextures", real_set_textures, set_textures)
    TAKE("nvnWindowInitialize", real_window_init, window_init)
    TAKE("nvnWindowSetCrop", real_set_crop, set_crop)
    TAKE("nvnWindowSetPresentInterval", real_set_interval, set_interval)
    TAKE("nvnWindowBuilderSetDevice", real_wb_device, wb_device)
    TAKE("nvnQueueBuilderSetDevice", real_qb_device, qb_device)
#undef TAKE
    return p;
}
static void *get_proc(void *dev, const char *name) {
    if (dev) device = dev;
    void *p = real_get(dev, name);
    return watched(name, p);
}
// nvnBootstrapLoader(const char *): the game's first call to its driver
EXPORT void *nvnBootstrapLoader(const char *name) {
    start();
    if (!real_boot) {
        real_boot = (BootFn)next_definition("nvnBootstrapLoader");
        say("[ovl32] the SDK's nvnBootstrapLoader: %x\n", (u32)real_boot, 0, 0);
        if (!real_boot) return 0;
    }
    // The system's code for Switch games asks for the next nvnBootstrapLoader after its own (nn::ro::LookupNextSymbolForCompat):
    // this one, before the SDK. Its calls get the SDK's, as they are, and the game's go through the system's code (2026-12-16).
    static BootFn sdk_boot;
    if (!sdk_boot) sdk_boot = (BootFn)next_definition("nvnBootstrapLoader");
    const u32 from = (u32)__builtin_return_address(0);
    for (int k = 0; k < mod_count; k++)
        if (mods[k].compat && from - mods[k].base < mods[k].size) return sdk_boot ? sdk_boot(name) : 0;
    void *p = real_boot(name);
    static u32 said;
    if (said++ < 8) say("[ovl32] the game asks its driver for %s: %x%s\n", (u32)name, (u32)p, (u32)((u32)real_boot == (u32)sdk_boot ? "" : " (through the system's code for Switch games)"));
    return watched(name, p);
}

// ---------------------------------------------------------------- nn::oe::SetCpuBoostMode: the game's own wish, kept
static void (*real_boost)(s32);
static int boost_looked, boost_game, boost_sent;
static void boost_find(void) {
    if (boost_looked) return;
    boost_looked = 1;
    real_boost = (void (*)(s32))next_definition("_ZN2nn2oe15SetCpuBoostModeENS0_12CpuBoostModeE");
}
EXPORT void _ZN2nn2oe15SetCpuBoostModeENS0_12CpuBoostModeE(s32 mode) {
    start();
    boost_find();
    boost_game = mode;
    say("[ovl32] the game asks for the CPU boost %u%s\n", (u32)mode, (u32)(boost ? " (always on, from the menu)" : ""), 0);
    if (!real_boost) return;
    boost_sent = boost ? 1 : mode;
    real_boost(boost_sent);
}

// ---------------------------------------------------------------- the overlay's pool: lists of commands, the counter, the menu
// [0, 128K) the lists of commands, two halves used in turn; [128K, 384K) the counter's two images (drawn in turn); then the menu's
// image (a 720p screen at most: on a larger one it is shown in the middle). In this module's bss: aligned for a pool.
enum { CMD_HALF = 64 << 10, CNT_AT = 128 << 10, CNT_BYTES = 128 << 10, CNT_MAX_W = 320, CNT_MAX_H = 96, MENU_AT = 384 << 10 };
enum { MENU_MAX_W = 1280, MENU_MAX_H = 720, POOL_SIZE = MENU_AT + MENU_MAX_W * MENU_MAX_H * 4, CTRL = 16 << 10, RECORDS = 48 };
_Static_assert(CNT_MAX_W * CNT_MAX_H * 4 <= CNT_BYTES, "the counter's image");
_Static_assert(POOL_SIZE % 4096 == 0, "a pool's size");
static u8 pool_memory[POOL_SIZE] __attribute__((aligned(4096)));
static struct {
    int state;  // 0 not yet, 1 ready, -1 given up
    u8 pool[512] __attribute__((aligned(16)));
    u8 builder[512] __attribute__((aligned(16)));
    u8 cmd[512] __attribute__((aligned(16)));
    u8 sync[512] __attribute__((aligned(16)));
    u8 fsync[512] __attribute__((aligned(16)));
    int sync_made, fsync_made, fenced;
    u64 gpu;
    u8 control[2][CTRL] __attribute__((aligned(16)));
    u32 half, used;
    u64 since, frames;
    u32 figure;
    int want_menu;
    u64 paced_at;
    int paced_for;
} ov = {.paced_for = -1};

#define PROC(n) real_get(device, n)
static void setup(void) {
    say("[ovl32] made at the first picture: the device %x\n", (u32)device, 0, 0);
    ov.state = -1;
    if (!device || !real_get) return;
#define GET(field, n) *(void **)&nv.field = PROC(n)
    GET(pb_defaults, "nvnMemoryPoolBuilderSetDefaults"), GET(pb_device, "nvnMemoryPoolBuilderSetDevice");
    GET(pb_storage, "nvnMemoryPoolBuilderSetStorage"), GET(pb_flags, "nvnMemoryPoolBuilderSetFlags");
    GET(pool_init, "nvnMemoryPoolInitialize"), GET(pool_addr, "nvnMemoryPoolGetBufferAddress");
    GET(cb_init, "nvnCommandBufferInitialize"), GET(cb_cmd, "nvnCommandBufferAddCommandMemory");
    GET(cb_ctrl, "nvnCommandBufferAddControlMemory"), GET(begin, "nvnCommandBufferBeginRecording");
    GET(end, "nvnCommandBufferEndRecording"), GET(copy, "nvnCommandBufferCopyBufferToTexture");
    GET(tex_copy, "nvnCommandBufferCopyTextureToTexture");
    GET(submit, "nvnQueueSubmitCommands"), GET(width, "nvnTextureGetWidth"), GET(height, "nvnTextureGetHeight");
    GET(format, "nvnTextureGetFormat"), GET(crop, "nvnWindowGetCrop"), GET(acquire, "nvnWindowAcquireTexture");
    GET(sync_init, "nvnSyncInitialize"), GET(sync_wait, "nvnSyncWait"), GET(fence, "nvnQueueFenceSync");
    GET(flush, "nvnQueueFlush"), GET(origin, "nvnDeviceGetWindowOriginMode");
    GET(cmd_free, "nvnCommandBufferGetCommandMemoryFree"), GET(ctrl_free, "nvnCommandBufferGetControlMemoryFree");
#undef GET
    if (!real_set_interval) *(void **)&real_set_interval = PROC("nvnWindowSetPresentInterval");
    top_first = nv.origin && (nv.origin(device) & 0xFF) == 1;
    say("[ovl32] the window's origin: %s\n", (u32)(!nv.origin ? "not told (the lower left)" : top_first ? "the upper left" : "the lower left"), 0, 0);
    if (!nv.pb_defaults || !nv.pb_device || !nv.pb_storage || !nv.pb_flags || !nv.pool_init || !nv.pool_addr || !nv.cb_init ||
        !nv.cb_cmd || !nv.cb_ctrl || !nv.begin || !nv.end || !nv.copy || !nv.submit || !nv.width || !nv.height) {
        say("[ovl32] the game's driver lacks a function the overlay needs: no overlay\n", 0, 0, 0);
        return;
    }
    nv.pb_defaults(ov.builder);
    nv.pb_device(ov.builder, device);
    nv.pb_storage(ov.builder, pool_memory, POOL_SIZE);
    nv.pb_flags(ov.builder, 0x2 | 0x20);  // (the processor's writes uncached, the graphics processor's reads cached)
    if (!(nv.pool_init(ov.pool, ov.builder) & 0xFF)) {
        say("[ovl32] the overlay's pool of memory couldn't be made\n", 0, 0, 0);
        return;
    }
    ov.gpu = nv.pool_addr(ov.pool);
    if (!(nv.cb_init(ov.cmd, device) & 0xFF)) {
        say("[ovl32] the overlay's list of commands couldn't be made\n", 0, 0, 0);
        return;
    }
    nv.cb_cmd(ov.cmd, ov.pool, 0, CMD_HALF);
    nv.cb_ctrl(ov.cmd, ov.control[0], CTRL);
    ov.state = 1;
    say("[ovl32] ready (the pool at %x%x, %u bytes)\n", (u32)(ov.gpu >> 32), (u32)ov.gpu, POOL_SIZE);
}
// a list of commands: the command memory's halves are used in turn, a half given again only long after its lists were done
static void list_begin(void) {
    const int low = nv.cmd_free && nv.ctrl_free && (nv.cmd_free(ov.cmd) < (24 << 10) || nv.ctrl_free(ov.cmd) < (4 << 10));
    if (ov.used >= RECORDS || low) {
        ov.half ^= 1, ov.used = 0;
        nv.cb_cmd(ov.cmd, ov.pool, (s32)(ov.half * CMD_HALF), CMD_HALF);
        nv.cb_ctrl(ov.cmd, ov.control[ov.half], CTRL);
    }
    ov.used++;
    nv.begin(ov.cmd);
}
static u64 copy_list(void *tex, const Region *r, u32 offset) {
    list_begin();
    nv.copy(ov.cmd, ov.gpu + offset, tex, 0, r, 0);
    return nv.end(ov.cmd);
}

// What the screen shows of a window's texture: its crop, or all of it
static void visible(void *window, void *tex, s32 v[4]) {
    const s32 tw = nv.width(tex), th = nv.height(tex);
    s32 r[4] = {0, 0, 0, 0};
    u32 k = 0;
    while (k < 4 && crops[k].window != window) k++;
    if (k < 4) memcpy(r, crops[k].r, sizeof r);
    else if (nv.crop) nv.crop(window, r);
    const int whole = r[2] <= 0 || r[3] <= 0 || r[0] < 0 || r[1] < 0 || r[0] + r[2] > tw || r[1] + r[3] > th;
    v[0] = whole ? 0 : r[0], v[1] = whole ? 0 : r[1], v[2] = whole ? tw : r[2], v[3] = whole ? th : r[3];
    static s32 said[4], says;
    if ((said[0] != v[0] || said[1] != v[1] || said[2] != v[2] || said[3] != v[3]) && says < 16) {
        says++, memcpy(said, v, sizeof said);
        say("[ovl32] the screen shows %ux%u of the texture (%x)\n", (u32)v[2], (u32)v[3], (u32)(tw | th << 16));
    }
}

// The overlay's pixels are drawn as 8 bits a colour, red first, and given in the window's own layout (nvnwatch.c's)
enum { PF_RGBA8, PF_BGRA8, PF_RGB10A2, PF_NONE };
static u32 px_to(u32 c, int pf) {
    const u32 r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255;
    if (pf == PF_BGRA8) return (c & 0xFF00FF00u) | r << 16 | b;
    if (pf == PF_RGB10A2) return 0xC0000000u | (b << 2 | b >> 6) << 20 | (g << 2 | g >> 6) << 10 | (r << 2 | r >> 6);
    return c;
}
static int win_format(u32 w, void *tex) {
    if (!wins[w].pf) {
        const u32 f = nv.format ? (u32)nv.format(tex) : 0x25;
        const int pf = f == 0x3D ? PF_RGB10A2 : f >= 0x99 && f <= 0x9C ? PF_BGRA8 : f == 0x25 || f == 0x37 || f == 0x38 || f == 0x6D ? PF_RGBA8 : PF_NONE;
        wins[w].pf = pf + 1;
        static const char *const is[] = {"8 bits a colour", "8 bits a colour, blue first", "10 bits a colour", "not one the overlay can draw in"};
        say("[ovl32] the window's texture format %x: %s\n", f, (u32)is[pf], 0);
    }
    return wins[w].pf - 1;
}

// ---------------------------------------------------------------- drawing, by the processor (nvnwatch.c's, in 720ths of the height)
typedef struct {
    u32 *px;
    s32 w, h;
    float s;  // pixels for one 720th of the height
    int pf;
} Canvas;
#define RGB(r, g, b) (0xFF000000u | (u32)(b) << 16 | (u32)(g) << 8 | (u32)(r))
static const u32 C_BACK = RGB(45, 45, 45), C_ROW = RGB(52, 52, 52), C_LINE = RGB(78, 78, 78), C_HEAD = RGB(105, 105, 105),
                 C_TEXT = RGB(255, 255, 255), C_DIM = RGB(170, 170, 170), C_ACCENT = RGB(0, 200, 230), C_HUD = RGB(16, 16, 16);
static u32 mix(u32 a, u32 b, u32 t) {
    u32 o = 0;
    for (int sh = 0; sh < 32; sh += 8) o |= ((((a >> sh) & 255) * (255 - t) + ((b >> sh) & 255) * t) / 255) << sh;
    return o;
}
static u32 *row_of(Canvas *c, s32 y) { return c->px + (top_first ? y : c->h - 1 - y) * c->w; }
static void fill(Canvas *c, float x, float y, float w, float h, u32 col) {
    s32 x0 = (s32)(x * c->s + 0.5f), y0 = (s32)(y * c->s + 0.5f), x1 = (s32)((x + w) * c->s + 0.5f), y1 = (s32)((y + h) * c->s + 0.5f);
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    col = px_to(col, c->pf);
    for (s32 y = y0; y < y1; y++) {
        u32 *row = row_of(c, y);
        for (s32 x = x0; x < x1; x++) row[x] = col;
    }
}
static void frame(Canvas *c, float x, float y, float w, float h, float t, u32 col) {
    fill(c, x, y, w, t, col), fill(c, x, y + h - t, w, t, col), fill(c, x, y, t, h, col), fill(c, x + w - t, y, t, h, col);
}
static float text_w(const char *s, float size) {
    float w = 0;
    for (; *s; s++) {
        const u32 ch = (u8)*s < 32 ? 0 : (u8)*s - 32;
        if (ch < 224) w += ovl_font[8 + ch] * size / 36.0f;
    }
    return w;
}
static void text(Canvas *c, float x, float y, float size, const char *s, u32 col, u32 under) {
    const s32 aw = 384;
    const u8 *atlas = ovl_font + 8 + 224;
    const float k = size / 36.0f * c->s;
    float px = x * c->s;
    const s32 py = (s32)(y * c->s);
    const s32 gw = (s32)(24 * k + 1), gh = (s32)(36 * k + 1);
    for (; *s; s++) {
        const u32 ch = (u8)*s < 32 ? 0 : (u8)*s - 32;
        if (ch >= 224) continue;
        const s32 cx = (s32)(ch % 16 * 24), cy = (s32)(ch / 16 * 36);
        for (s32 dy = 0; dy < gh; dy++) {
            const s32 Y = py + dy;
            if (Y < 0 || Y >= c->h) continue;
            const float v = dy / k - 0.5f;
            const s32 v0 = (s32)(v < 0 ? -1 : v);
            const float fv = v - v0;
            u32 *row = row_of(c, Y);
            for (s32 dx = 0; dx < gw; dx++) {
                const s32 X = (s32)px + dx;
                if (X < 0 || X >= c->w) continue;
                const float u = dx / k - 0.5f;
                const s32 u0 = (s32)(u < 0 ? -1 : u);
                const float fu = u - u0;
                float a = 0;
                for (int j = 0; j < 2; j++)
                    for (int i = 0; i < 2; i++) {
                        const s32 U = u0 + i, V = v0 + j;
                        if (U < 0 || V < 0 || U >= 24 || V >= 36) continue;
                        a += atlas[(cy + V) * aw + cx + U] * (i ? fu : 1 - fu) * (j ? fv : 1 - fv);
                    }
                if (a >= 4) row[X] = px_to(mix(under, col, a > 255 ? 255 : (u32)a), c->pf);
            }
        }
        px += ovl_font[8 + ch] * k;
    }
}
static void disc(Canvas *c, float cx, float cy, float r, u32 col, u32 under) {
    const float X = cx * c->s, Y = cy * c->s, R = r * c->s;
    for (s32 y = (s32)(Y - R - 1); y <= (s32)(Y + R + 1); y++) {
        if (y < 0 || y >= c->h) continue;
        u32 *row = row_of(c, y);
        for (s32 x = (s32)(X - R - 1); x <= (s32)(X + R + 1); x++) {
            if (x < 0 || x >= c->w) continue;
            const float dx = x + 0.5f - X, dy = y + 0.5f - Y;
            const float d2 = dx * dx + dy * dy, e = R + 0.5f;
            if (d2 >= e * e) continue;
            const float over = R + 0.5f - __builtin_sqrtf(d2);
            row[x] = px_to(over >= 1 ? col : mix(under, col, (u32)(over * 255)), c->pf);
        }
    }
}
static void toggle(Canvas *c, float right, float y, int on, u32 under) {
    const float w = 60, h = 32, r = h / 2, x = right - w;
    const u32 col = on ? C_ACCENT : RGB(92, 92, 92);
    disc(c, x + r, y + r, r, col, under), disc(c, x + w - r, y + r, r, col, under);
    fill(c, x + r, y, w - 2 * r, h, col);
    disc(c, on ? x + w - r : x + r, y + r, r - 4, C_TEXT, col);
}
static void button(Canvas *c, float right, float y, const char *letter, const char *label) {
    const float lw = text_w(label, 26);
    text(c, right - lw, y, 26, label, C_TEXT, C_BACK);
    const float cx = right - lw - 22;
    disc(c, cx, y + 16, 15, C_TEXT, C_BACK);
    text(c, cx - text_w(letter, 22) / 2, y + 4, 22, letter, C_BACK, C_TEXT);
}
static char *cat(char *e, const char *t) {
    while (*t) *e++ = *t++;
    *e = 0;
    return e;
}
static char *cat_u(char *e, u32 v) {
    char t[12];
    int n = 0;
    do t[n++] = (char)('0' + v % 10), v /= 10;
    while (v);
    while (n) *e++ = t[--n];
    *e = 0;
    return e;
}

// ---------------------------------------------------------------- the frame rate counter
// Its colour, against the most this game shows (nvnwatch.c's): green from 90 of each 100 of it, yellow from 60, red below.
static u32 fps_target = 60, fps_peak16 = 60 << 4;
static void fps_target_update(u32 f) {
    const u32 most = pace_most(limit, game_interval, 60);
    fps_peak16 = f << 4 > fps_peak16 ? f << 4 : fps_peak16 > 4 ? fps_peak16 - 4 : 0;
    const u32 peak = fps_peak16 >> 4, seen = peak <= 33 ? 30 : peak <= 43 ? 40 : peak <= 65 ? 60 : 120;
    fps_target = seen < most ? seen : most;
}
static u32 fps_colour(u32 f) {
    const u32 r = f * 100 / (fps_target ? fps_target : 60);
    return r >= 90 ? RGB(90, 220, 120) : r >= 60 ? RGB(250, 205, 60) : RGB(250, 95, 85);
}
static struct {
    s32 w[2], h[2];
    int shown;   // (the image ready: 0 or 1; -1 none)
    u32 figure;  // (what it says, its layout and its size: drawn anew when one changes)
    int pf, top;
    float sc;
} cnt = {.shown = -1};
static void counter_draw(int pf, s32 vis_h) {
    float sc = vis_h / 720.0f;
    if (sc > 1.5f) sc = 1.5f;
    if (sc < 0.5f) sc = 0.5f;
    if (cnt.shown >= 0 && cnt.figure == ov.figure && cnt.pf == pf && cnt.top == top_first && cnt.sc == sc) return;
    char t[16];
    cat_u(t, ov.figure);
    const float W = 12 + text_w(t, 32) + 6 + text_w("fps", 20) + 12, H = 8 + 38 + 8;
    const int b = cnt.shown == 0 ? 1 : 0;  // (the other image: the one shown may still be copied)
    Canvas c = {.px = (u32 *)(pool_memory + CNT_AT + b * CNT_BYTES), .w = (s32)(W * sc + 0.5f), .h = (s32)(H * sc + 0.5f), .s = sc, .pf = pf};
    if (c.w > CNT_MAX_W) c.w = CNT_MAX_W;
    if (c.h > CNT_MAX_H) c.h = CNT_MAX_H;
    fill(&c, 0, 0, W, H, C_HUD);
    text(&c, 12, 8, 32, t, fps_colour(ov.figure), C_HUD);
    text(&c, 12 + text_w(t, 32) + 6, 18, 20, "fps", C_TEXT, C_HUD);
    cnt.w[b] = c.w, cnt.h[b] = c.h;
    cnt.figure = ov.figure, cnt.pf = pf, cnt.top = top_first, cnt.sc = sc;
    cnt.shown = b;
}

// ---------------------------------------------------------------- the menu
enum { ROW_LIMIT, ROW_BOOST, ROW_COUNTER, ROW_BACK, ROWS };
static struct {
    Canvas c;
    int sel;
    float rows_x, rows_w, row_y0, row_h;
    s32 vis_w, vis_h;
} menu;
static const char *limit_said(int l) { return !l ? "Game's own" : l == 1 ? "Unlocked" : l == 30 ? "30 fps" : "60 fps"; }
static int limit_next(int l, int back) {
    static const int order[4] = {0, 1, 30, 60};
    int k = 0;
    while (k < 3 && order[k] != l) k++;
    return order[(k + (back ? 3 : 1)) % 4];
}
static void menu_border(u64 t) {  // the chosen row's outline, which glows slowly as on the console
    Canvas *c = &menu.c;
    const u64 period = tick_freq * 6 / 5, p = t % period;
    const u32 g = (u32)(p < period / 2 ? p * 510 / period : (period - p) * 510 / period);
    const u32 col = mix(RGB(0, 170, 215), RGB(120, 240, 250), g > 255 ? 255 : g);
    frame(c, menu.rows_x, menu.row_y0 + menu.sel * menu.row_h, menu.rows_w, menu.row_h, 4, col);
}
static void menu_draw(void) {
    Canvas *c = &menu.c;
    const float W = c->w / c->s, H = 720;
    fill(c, 0, 0, W, H, C_BACK);
    text(c, 64, 28, 32, "Game settings", C_TEXT, C_BACK);
    const float tw = text_w("nx2-flow overlay", 22);
    text(c, W - 64 - tw, 36, 22, "nx2-flow overlay", C_DIM, C_BACK);
    fill(c, 30, 88, W - 60, 1.5f, C_HEAD);
    // at the left: what was measured just before
    char t[64];
    const float x = 52;
    text(c, x, 106, 20, "Just before this menu", C_DIM, C_BACK);
    cat_u(t, ov.figure);
    text(c, x, 128, 60, t, fps_colour(ov.figure), C_BACK);
    text(c, x + text_w(t, 60) + 10, 156, 26, "fps", C_TEXT, C_BACK);
    cat_u(cat(cat_u(cat(t, "Picture: "), (u32)menu.vis_w), "x"), (u32)menu.vis_h);
    text(c, x, 220, 24, t, C_TEXT, C_BACK);
    cat_u(cat(t, "Present interval: "), (u32)game_interval);
    text(c, x, 250, 24, t, C_DIM, C_BACK);
    text(c, x, 280, 24, "A 32-bit game", C_DIM, C_BACK);
    fill(c, 400, 104, 1.5f, 530, C_LINE);
    // the rows
    menu.rows_x = 420, menu.rows_w = W - 420 - 64, menu.row_y0 = 108, menu.row_h = 54;
    static const char *const labels[ROWS] = {"Frame rate limit", "CPU boost", "Frame rate counter", "Back to the game"};
    const char *values[ROWS] = {limit_said(limit), !real_boost ? "Not available" : boost ? "Always on (slower GPU)" : "Game's own", "", ""};
    const int sw[ROWS] = {-1, -1, counter_on, -1};
    for (int k = 0; k < ROWS; k++) {
        const float y = menu.row_y0 + k * menu.row_h;
        const u32 back = k == menu.sel ? C_ROW : C_BACK;
        fill(c, menu.rows_x, y, menu.rows_w, menu.row_h, back);
        if (k == 0) fill(c, menu.rows_x, y, menu.rows_w, 1, C_LINE);
        fill(c, menu.rows_x, y + menu.row_h - 1, menu.rows_w, 1, C_LINE);
        text(c, menu.rows_x + 24, y + 11, 28, labels[k], C_TEXT, back);
        if (sw[k] >= 0) toggle(c, menu.rows_x + menu.rows_w - 24, y + 11, sw[k], back);
        else if (*values[k]) text(c, menu.rows_x + menu.rows_w - 24 - text_w(values[k], 28), y + 11, 28, values[k], C_ACCENT, back);
    }
    static const char *const about[ROWS][2] = {
        {"The most pictures a second: a game that can't make them stays below.", "Experimental: a game may run too fast or too slow. Set it back then."},
        {"Always on: a faster CPU, but the system slows the GPU down for it.", "Made for loading screens: most games lose frames while playing."},
        {"The pictures a second, at the top left", "of the screen."},
        {"Closes this menu. To open it again,", combo_said}};
    static const char *const no_boost[2] = {"Not available: this game's SDK has no CPU boost", "(it came with a later one)."};
    const char *const *ab = menu.sel == ROW_BOOST && !real_boost ? no_boost : about[menu.sel];
    const float ay = menu.row_y0 + 8 * menu.row_h + 18;
    text(c, menu.rows_x + 8, ay, 24, ab[0], C_DIM, C_BACK);
    text(c, menu.rows_x + 8, ay + 32, 24, ab[1], C_DIM, C_BACK);
    fill(c, 30, H - 72, W - 60, 1.5f, C_HEAD);
    text(c, 64, H - 52, 24, "The game waits while this menu is open", C_DIM, C_BACK);
    button(c, W - 64, H - 52, "B", "Back");
    button(c, W - 64 - text_w("Back", 26) - 70, H - 52, "A", "OK");
    menu_border(now());
}
static void menu_run(void *queue, void *window, s32 last) {
    if (!nv.acquire || !nv.sync_init || !nv.sync_wait) {
        say("[ovl32] the menu can't be shown: the game's driver lacks a function it needs\n", 0, 0, 0);
        return;
    }
    u32 w = 0;
    while (w < win_count && wins[w].window != window) w++;
    if (w == win_count || (u32)last >= wins[w].count) return;
    const int pf = win_format(w, wins[w].tex[last]);
    if (pf == PF_NONE) return;
    if (!ov.sync_made) {
        if (!(nv.sync_init(ov.sync, device) & 0xFF)) {
            say("[ovl32] the menu's sync couldn't be made\n", 0, 0, 0);
            return;
        }
        ov.sync_made = 1;
    }
    if (!ov.fsync_made && nv.fence && nv.flush) ov.fsync_made = (nv.sync_init(ov.fsync, device) & 0xFF) != 0;
    s32 v[4];
    visible(window, wins[w].tex[last], v);
    menu.vis_w = v[2], menu.vis_h = v[3];
    menu.c.w = v[2] < MENU_MAX_W ? v[2] : MENU_MAX_W, menu.c.h = v[3] < MENU_MAX_H ? v[3] : MENU_MAX_H;
    if (menu.c.w * 9 > menu.c.h * 16) menu.c.w = menu.c.h * 16 / 9;  // (16:9 at most, in the middle of a wider screen)
    menu.c.px = (u32 *)(pool_memory + MENU_AT), menu.c.s = menu.c.h / 720.0f, menu.c.pf = pf;
    const Region region = {v[0] + (v[2] - menu.c.w) / 2, v[1] + (v[3] - menu.c.h) / 2, 0, menu.c.w, menu.c.h, 1};
    const s32 tw = nv.width(wins[w].tex[last]), th = nv.height(wins[w].tex[last]);
    const Region game_whole = {0, 0, 0, menu.c.w < v[2] || menu.c.h < v[3] ? tw : 0, th, 1};  // (none when the menu fills the screen)
    menu.sel = 0;
    ov.fenced = 0;
    const u32 hidden0 = input_hidden;
    menu_open = 1;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    menu_draw();
    say("[ovl32] the menu is open (%ux%u); the game waits\n", (u32)menu.c.w, (u32)menu.c.h, 0);
    const u32 ALL = B_PLUS | B_MINUS | B_A | B_B | B_ANY_UP | B_ANY_DOWN | B_ANY_LEFT | B_ANY_RIGHT | B_X | B_Y;
    u32 prev = buttons_now();
    int opening = 1, closing = 0, shown = 0;
    for (u32 n = 0; n < 60u * 60 * 30; n++) {  // (half an hour at most)
        const u32 b = buttons_now(), pressed = b & ~prev;
        prev = b;
        if (opening) opening = (b & (opened_by ? opened_by : B_PLUS | B_MINUS)) != 0;  // (the buttons that opened it, let go first)
        else if (closing) {
            if (!(b & ALL)) break;  // (and the ones that closed it: the game sees none of them)
        } else if (pressed) {
            int changed = 1;
            const int back = (pressed & B_ANY_LEFT) != 0;
            if (pressed & B_ANY_UP) menu.sel = (menu.sel + ROWS - 1) % ROWS;
            else if (pressed & B_ANY_DOWN) menu.sel = (menu.sel + 1) % ROWS;
            else if (pressed & (B_B | B_PLUS)) closing = 1, changed = 0;
            else if (pressed & (B_A | B_ANY_LEFT | B_ANY_RIGHT)) {
                if (menu.sel == ROW_LIMIT) limit = limit_next(limit, back);
                else if (menu.sel == ROW_BOOST) boost = real_boost ? !boost : 0;
                else if (menu.sel == ROW_COUNTER) counter_on = !counter_on;
                else if (menu.sel == ROW_BACK && (pressed & B_A)) closing = 1, changed = 0;
                else changed = 0;
            } else changed = 0;
            if (changed) {
                // (the copy of the image before, done first: drawn over while the graphics processor still copied it, it flickered)
                if (ov.fenced) nv.sync_wait(ov.fsync, 100000000ull), ov.fenced = 0;
                menu_draw();
                say("[ovl32] menu: row %u; limit %s, boost %u", (u32)menu.sel, (u32)limit_said(limit), (u32)boost);
                say(", counter %u\n", (u32)counter_on, 0, 0);
            }
        }
        if (ov.fenced) nv.sync_wait(ov.fsync, 100000000ull), ov.fenced = 0;
        menu_border(now());
        // a texture of the window, the menu copied into it, shown
        s32 idx = -1;
        const s32 got = nv.acquire(window, ov.sync, &idx);
        if (got != 0 || idx < 0 || (u32)idx >= wins[w].count) {
            say("[ovl32] the window gave no texture (%x, %x): the menu is closed\n", (u32)got, (u32)idx, 0);
            break;
        }
        const s32 waited = nv.sync_wait(ov.sync, 500000000ull);  // (until it is free)
        if (waited >= 2) say("[ovl32] the texture taken for the menu wasn't free in half a second (%u)\n", (u32)waited, 0, 0);
        // (the game's last picture first, in every texture the menu is shown in: around a menu smaller than the screen, the
        // textures' own older pictures would take turns)
        list_begin();
        if (idx != last && nv.tex_copy && game_whole.w > 0) nv.tex_copy(ov.cmd, wins[w].tex[last], 0, &game_whole, wins[w].tex[idx], 0, &game_whole, 0);
        nv.copy(ov.cmd, ov.gpu + MENU_AT, wins[w].tex[idx], 0, &region, 0);
        const u64 h = nv.end(ov.cmd);
        if (h) nv.submit(queue, 1, &h);
        if (h && ov.fsync_made) nv.fence(queue, ov.fsync, 0, 0), nv.flush(queue), ov.fenced = 1;  // (all commands done)
        real_present(queue, window, idx);
        if (!shown++) say("[ovl32] the menu: shown\n", 0, 0, 0);
        if (waited >= 2) break;
    }
    ov.since = 0, ov.frames = 0;  // (the time in the menu isn't the game's)
    input_back_at = now() + tick_freq / 5;  // (what was pressed here is still among the states the game may ask for)
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    menu_open = 0;
    say("[ovl32] the menu is closed; the game goes on (it read its controllers %u times meanwhile: told of nothing pressed)\n",
        input_hidden - hidden0, 0, 0);
}

// ---------------------------------------------------------------- each picture the game shows
static void before_present(void *queue, void *window, s32 index) {
    log_flush();
    if (!ov.state) {
        combos_setup();
        boost_find();
        setup();
    }
    if (ov.state != 1 || index < 0 || index >= 8) return;
    const u64 t = now();
    // the menu: any of its combinations, held for its time (none: at once)
    const u32 b = buttons_now();
    static u32 let_go;  // (the buttons of a combination that was whole, until the last of them is let go)
    let_go = combo_in(b) | (b & let_go ? let_go : 0);
    combo_held = let_go != 0;
    for (int k = 0; k < combos; k++) {
        if ((b & combo[k].buttons) != combo[k].buttons) {
            combo[k].held_since = 0, combo[k].armed = 1;
            continue;
        }
        if (!combo[k].armed || ov.want_menu) continue;
        if (!combo[k].held_since) combo[k].held_since = t;
        if (t - combo[k].held_since >= combo[k].wait_ticks) {
            ov.want_menu = 1, opened_by = combo[k].buttons;
            combo[k].armed = 0, combo[k].held_since = 0;
        }
    }
    // the frame rate limit: the game's own present interval, or the limit's
    if (real_set_interval && interval_now != limit) {
        real_set_interval(window, pace_interval(limit, game_interval));
        say("[ovl32] the present interval: %u (the limit: %s)\n", (u32)pace_interval(limit, game_interval), (u32)limit_said(limit), 0);
        interval_now = limit;
    }
    // the CPU boost: always on, or as the game asks (a choice in the menu takes effect here)
    if (real_boost && boost_sent != (boost ? 1 : boost_game)) {
        boost_sent = boost ? 1 : boost_game;
        real_boost(boost_sent);
        say("[ovl32] the CPU boost: %u asked (%s)\n", (u32)boost_sent, (u32)(boost ? "always on" : "the game's own"), 0);
    }
    const int choice = limit | (game_interval & 15) << 16;
    if (ov.paced_for != choice) ov.paced_for = choice, ov.paced_at = 0;
    sleep_ticks(pace_wait(&ov.paced_at, limit, game_interval, 0, now(), tick_freq));
    // the pictures a second
    ov.frames++;
    if (!ov.since) ov.since = t;
    const u64 ticks = t - ov.since;
    if (ticks >= tick_freq / 2) {
        ov.figure = (u32)((ov.frames * tick_freq + ticks / 2) / ticks);
        fps_target_update(ov.figure);
        ov.frames = 0, ov.since = t;
        static u32 says;
        if (says++ % 120 == 0) say("[ovl32] %u pictures a second\n", ov.figure, 0, 0);
    }
    u32 w = 0;
    while (w < win_count && wins[w].window != window) w++;
    if (w == win_count || (u32)index >= wins[w].count) {
        static int said;
        if (!said++) say("[ovl32] the window shown (%x) isn't one whose textures were seen: no counter on it\n", (u32)window, 0, 0);
        return;
    }
    if (!counter_on || !ov.figure) return;
    void *tex = wins[w].tex[index];
    s32 v[4];
    visible(window, tex, v);
    const int pf = win_format(w, tex);
    if (pf == PF_NONE) return;
    counter_draw(pf, v[3]);
    const int hb = cnt.shown;
    if (hb < 0) return;
    const s32 hw = cnt.w[hb], hh = cnt.h[hb];
    if (hw <= 0 || hh <= 0 || hw + 32 > v[2] || hh + 32 > v[3]) return;
    const s32 x = v[0] + 16, y = top_first ? v[1] + 16 : v[1] + v[3] - 16 - hh;
    const Region r = {x, y, 0, hw, hh, 1};
    const u64 h = copy_list(tex, &r, CNT_AT + (u32)hb * CNT_BYTES);
    if (h) nv.submit(queue, 1, &h);
    static int said;
    if (!said++) say("[ovl32] the counter is drawn (%ux%u at %x)\n", (u32)hw, (u32)hh, (u32)(x | y << 16));
}
static void present(void *queue, void *window, s32 index) {
    static volatile int inside;  // (one picture at a time: the menu shows its own through the game's function)
    if (inside) {
        real_present(queue, window, index);
        return;
    }
    inside = 1;
    before_present(queue, window, index);
    real_present(queue, window, index);
    if (ov.want_menu) {
        ov.want_menu = 0;
        menu_run(queue, window, index);
    }
    inside = 0;
}
// The module's init: rtld calls it before the game starts (and before the SDK is up: only memory is read and written here)
HIDDEN void ovl32_init(void) {
    read_settings();
    if (!overlay_on) return;
    mods_find();
    int compat = 0;
    for (int k = 0; k < mod_count; k++) compat += mods[k].compat;
    say("[ovl32] init: %u modules in memory, %u of them the system's code for Switch games\n", (u32)mod_count, (u32)compat, 0);
    if (!slots_take("nvnBootstrapLoader", (void *)nvnBootstrapLoader, (void **)&real_boot))
        say("[ovl32] init: no module of the game's asks for nvnBootstrapLoader\n", 0, 0, 0);
    if (slots_take("_ZN2nn2oe15SetCpuBoostModeENS0_12CpuBoostModeE", (void *)_ZN2nn2oe15SetCpuBoostModeENS0_12CpuBoostModeE, (void **)&real_boost))
        boost_looked = 1;
    for (int k = 0; k < PAD_KINDS; k++)
        if (slots_take(pad_names[k], pad_mine[k], &pad_real[k])) pad_looked[k] = 1;
}
