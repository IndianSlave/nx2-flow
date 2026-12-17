// SPDX-License-Identifier: GPL-2.0-or-later

// ovl32: nx2-flow's in-game overlay for a 32-bit game: the game loader's panel at the top left (the frame rate, the CPU, GPU and
// memory meters, the picture's size, the console's mode, graphs; solid or see-through), and its menu (Plus and Minus held two seconds,
// by default) with what works without the game loader: the frame rate limit, the console's mode (for the next start: rom32 tells
// the game), the CPU boost, and the panel's settings. What is chosen is kept in the game's game.cfg through rom32.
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
// - The settings: a block in this module's data ("OVL32CFG", below), which nx2-flow writes into the NSO as it puts it in exefs/,
//   with the game's game.cfg in it. What is chosen in the menu is written back to game.cfg by rom32 (nx2_rom32_keep), when it's there.
// - The meters: the game's threads from nn::os's own list, their time from the kernel (GetInfo); the graphics processor's time from
//   timestamps around each frame; the memory from the heap's pieces found used. Each call of the kernel's only if the game's own
//   code makes it (the kernel ends a process that makes one its description doesn't allow).
//
// In 32-bit NVN the pointers are 32 bits and the GPU's addresses and the command handles 64: each function is called here through
// a pointer of its own type, so the compiler passes a 64-bit argument as the 32-bit ABI wants (in a pair of registers).
// No C library: it runs on the game's threads, inside their calls. What it does is said to the debugger's output
// (svcOutputDebugString: yuzu's log has it as Debug.Emulated) and written to rom32's log on the card.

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
u32 ovl_svc_info(u32 id0, u32 handle, u32 id1_lo, u32 id1_hi, u64 *out) HIDDEN;
u32 ovl_svc_thread_id(u32 handle, u64 *id) HIDDEN;
u32 ovl_svc_core_mask(u32 handle, s32 *core, u64 *mask) HIDDEN;
u32 ovl_svc_wait_address(u32 addr, u32 type, s32 value, u32 timeout_lo, u32 timeout_hi) HIDDEN;
enum { CUR_THREAD = 0xFFFF8000u, CUR_PROCESS = 0xFFFF8001u };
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
// Found by its first 8 bytes in the NSO's file (its data segment isn't compressed); little endian. Version 2:
//   +0  "OVL32CFG"        +8  u32 version (2)      +12 u32 the block's size (SETTINGS_SIZE: nx2-flow writes no more than that)
//   +16 u32 counter       (1: the frame rate shown from the start: game.cfg fps=on)
//   +20 u32 limit         (the frame rate limit: 0 the game's own, 1 unlocked, 30, 60)
//   +24 u32 boost         (the CPU boost: 0 as the game asks for it, 1 always on)
//   +28 u32 overlay       (0: nothing of this module's at all, the game's calls go straight to its SDK)
//   +32 char keys[64]     (the buttons that open the menu, as overlay_keys in nx2-flow: "plus+minus/2,l+up+rstick/0"; empty:
//                          those defaults)
//   +96 char text[]       (NUL-ended: the game's game.cfg as it is, "key=value" lines, then nx2-flow's own console=switch1 or
//                          switch2 and restart=, the keys the game takes only as it starts: "mode". Version 1 had none of it: 96 bytes)
// The game.cfg keys used, as the game loader has them: fps, framerate, boost, mode, show, panel, panelshown, panelback, opacity,
// gputime. A choice made in the menu is written back to game.cfg by rom32 (nx2_rom32_keep), as the game loader's keep.c does.
enum { SETTINGS_SIZE = 2048 };
typedef struct {
    char magic[8];
    u32 version, size;
    u32 counter, limit, boost, overlay;
    char keys[64];
    char text[SETTINGS_SIZE - 96];
} Settings;
_Static_assert(sizeof(Settings) == SETTINGS_SIZE, "the settings block");
__attribute__((used, aligned(8))) static volatile Settings settings = {
    {'O', 'V', 'L', '3', '2', 'C', 'F', 'G'}, 2, sizeof(Settings), 1, 0, 0, 1, "plus+minus/2,l+up+rstick/0", ""};

#include "../runtime/pace.h"  // (the frame rate limit's sums, the 64-bit overlay's own)
static int limit = 0, boost = 0, overlay_on = 1;
// The panel at the top left (the game loader's, nvnwatch.c): the frame rate and what show_items says, 0 to all of it hidden by
// panel_on; its mode (0 the frame rate, 1 one line, 2 a line for each, 3 and graphs, 4 chosen thing by thing), a box behind each
// line only (hud_back), and how much of its background hides the game (hud_alpha, percent: under 100 it is blended with the game).
enum { SHOW_CPU = 2, SHOW_GPU = 4, SHOW_RAM = 8, SHOW_RES = 16, SHOW_MODE = 32, SHOW_GRAPHS = 64, SHOW_RESTART = 1 << 10 };
static int fps_view = 1, show_items, hud_mode = 4, panel_on = 1, hud_back, hud_alpha = 100, gputime = 1;
// The console's mode the game is told (rom32 answers nn::oe with game.cfg mode=: 0 the console's own, 1 handheld, 2 docked): what it
// was told at its start, and what the menu chose for the next one. console: 1 a Switch, 2 a Switch 2 (0 not said).
static int mode_start, mode_now, console;
static const int mode_items[4] = {0, SHOW_CPU | SHOW_GPU | SHOW_RAM, SHOW_CPU | SHOW_GPU | SHOW_RAM | SHOW_RES | SHOW_MODE,
                                  SHOW_CPU | SHOW_GPU | SHOW_RAM | SHOW_RES | SHOW_MODE | SHOW_GRAPHS};
static void hud_set_mode(int m) {
    hud_mode = m;
    if (m >= 0 && m < 4) fps_view = 1, show_items = mode_items[m];
}
static int has_word(const char *list, const char *w) {  // (w in a list such as "cpu,ram")
    for (const char *p = list; *p; p++) {
        u32 k = 0;
        while (w[k] && p[k] == w[k]) k++;
        if (!w[k] && (p == list || p[-1] == ',' || p[-1] == ' ') && (!p[k] || p[k] == ',' || p[k] == ' ')) return 1;
    }
    return 0;
}
static int settings_read;
static void read_settings(void) {
    if (settings_read) return;
    settings_read = 1;
    if (settings.version < 1) return;
    fps_view = settings.counter != 0;
    limit = (int)settings.limit;
    if (limit != 0 && limit != 1 && limit != 30 && limit != 60) limit = 0;
    boost = settings.boost != 0;
    overlay_on = settings.overlay != 0;
    if (settings.version < 2 || settings.size <= 96) return;
    static char text[SETTINGS_SIZE - 96 + 1];
    u32 n = 0;
    const u32 most = settings.size - 96 < sizeof text - 1 ? settings.size - 96 : sizeof text - 1;
    while (n < most && settings.text[n]) text[n] = settings.text[n], n++;
    text[n] = 0;
    char shown[64] = "", panel[16] = "";
    for (char *p = text; *p;) {
        char *key = p, *value = 0;
        while (*p && *p != '\n' && *p != '\r') {
            if (*p == '=' && !value) *p = 0, value = p + 1;
            p++;
        }
        if (*p) *p++ = 0;
        if (!value) continue;
        if (eq(key, "fps")) fps_view = eq(value, "on");
        else if (eq(key, "framerate")) {
            const int l = pace_limit(value);
            limit = l == 40 ? 30 : l == 120 ? 60 : l;  // (40 and 120 need a 120 Hz screen: the nearest below)
        } else if (eq(key, "boost")) boost = eq(value, "always");
        else if (eq(key, "mode")) mode_start = eq(value, "docked") ? 2 : eq(value, "handheld") ? 1 : 0;
        else if (eq(key, "show")) {
            u32 k = 0;
            while (value[k] && k < sizeof shown - 1) shown[k] = value[k], k++;
            shown[k] = 0;
        } else if (eq(key, "panel")) {
            u32 k = 0;
            while (value[k] && k < sizeof panel - 1) panel[k] = value[k], k++;
            panel[k] = 0;
        } else if (eq(key, "panelshown")) panel_on = !eq(value, "off");
        else if (eq(key, "panelback")) hud_back = eq(value, "lines");
        else if (eq(key, "opacity")) hud_alpha = eq(value, "75") ? 75 : eq(value, "50") ? 50 : eq(value, "25") ? 25 : 100;
        else if (eq(key, "gputime")) gputime = !eq(value, "off");
        else if (eq(key, "console")) console = eq(value, "switch2") ? 2 : eq(value, "switch1") ? 1 : 0;
    }
    static const char *const items[5] = {"cpu", "gpu", "ram", "res", "mode"};
    for (int k = 0; k < 5; k++)
        if (has_word(shown, items[k])) show_items |= 2 << k;
    if (has_word(shown, "graphs")) show_items |= SHOW_GRAPHS;
    static const char *const modes[4] = {"fps", "compact", "full", "graphs"};
    for (int k = 0; k < 4; k++)
        if (eq(panel, modes[k])) hud_set_mode(k);
    mode_now = mode_start;
}

// ---------------------------------------------------------------- the next module's own: as rtld's search would find it after us
// (rom32.c's: a name this module defines takes the game's calls, and the SDK's own is the first module after this one to define it)
extern const u8 __module_start[] HIDDEN, __bss_end[] HIDDEN;
static int query_state(u32 addr, u32 *base, u32 *size, u32 *perm, u32 *state) {
    u32 info[16];
    memset(info, 0, sizeof info);
    if (ovl_svc_query(info, 0, addr)) return 0;
    if (info[1] == 0 && info[3] == 0) *base = info[0], *size = info[2], *state = info[4], *perm = info[6];  // (u64 base, u64 size, state, attr, perm)
    else *base = info[0], *size = info[1], *state = info[2], *perm = info[4];                               // (u32 base, u32 size, state, attr, perm)
    return *size != 0;
}
static int query_region(u32 addr, u32 *base, u32 *size, u32 *perm) {
    u32 state;
    return query_state(addr, base, size, perm, &state);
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
// `name` in the game's own modules only (not this one, nor the system's code for Switch games): the game's SDK, or rom32
static u32 game_definition(const char *name) {
    mods_find();
    for (int k = 0; k < mod_count; k++) {
        if (mod_is_mine(&mods[k]) || mods[k].compat) continue;
        const u32 a = mod_defines(&mods[k], name);
        if (a) return a;
    }
    return 0;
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
static void keep_start(void);
// the first things done, on the first call of the game's that comes here
static void start(void) {
    static int started;
    if (started) return;
    started = 1;
    read_settings();
    tick_freq = freq_find();
    say("[ovl32] the overlay of nx2-flow for a 32-bit game (settings %u): limit %u, boost %u", settings.version, (u32)limit, (u32)boost);
    say("; panel %u (frame rate %u, shows %x", (u32)panel_on, (u32)fps_view, (u32)show_items);
    say(", mode %u, background %u, opacity %u)", (u32)hud_mode, (u32)hud_back, (u32)hud_alpha);
    say("; console mode %u; console %u\n", (u32)mode_start, (u32)console, 0);
    say("[ovl32] the system's counter: %u a second; the menu opens with %s\n", (u32)tick_freq, (u32)(const char *)settings.keys, 0);
    keep_start();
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
    void (*to_buffer)(void *, const void *, const void *, const Region *, u64, s32);
    void (*report)(void *, s32, u64);
    u64 (*ts_ns)(const void *, const void *);
    void (*invalidate)(const void *, s32, u32);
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
static void (*real_submit)(void *, s32, const u64 *);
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
static void submit_watched(void *queue, s32 n, const u64 *handles);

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
    TAKE("nvnQueueSubmitCommands", real_submit, submit_watched)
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

// ---------------------------------------------------------------- the overlay's pools: lists of commands, the panel, the menu
// [0, 128K) the lists of commands, two halves used in turn; [128K, 132K) the reports the graphics processor writes (the see-through
// panel's, and the timestamps of the GPU meter); [132K, 136K) the timestamps' lists; then the panel's two images (drawn in turn);
// then the menu's image (a 720p screen at most: on a larger one it is shown in the middle). The see-through panel's two blends are
// made where the menu's image goes: never both at once. In this module's bss: aligned for a pool. The pixels under a see-through
// panel are read back into a pool of their own, which the processor reads through its cache.
enum { CMD_HALF = 64 << 10, REPORT_AT = 128 << 10, MARK_AT = 132 << 10, MARK_SIZE = 4 << 10, HUD_AT = 136 << 10 };
enum { HUD_MAX_W = 400, HUD_MAX_H = 352, HUD_BYTES = 0x8A000, MENU_AT = HUD_AT + 2 * HUD_BYTES, UPL_AT = MENU_AT };
enum { MENU_MAX_W = 1280, MENU_MAX_H = 720, POOL_SIZE = MENU_AT + MENU_MAX_W * MENU_MAX_H * 4, CTRL = 16 << 10, RECORDS = 48 };
_Static_assert(HUD_MAX_W * HUD_MAX_H * 4 <= HUD_BYTES, "the panel's image");
_Static_assert(2 * HUD_BYTES <= MENU_MAX_W * MENU_MAX_H * 4, "the see-through panel's blends");
_Static_assert(POOL_SIZE % 4096 == 0 && HUD_BYTES % 4096 == 0, "a pool's size");
static u8 pool_memory[POOL_SIZE] __attribute__((aligned(4096)));
static u8 rb_memory[2 * HUD_BYTES] __attribute__((aligned(4096)));
static struct {
    int state;  // 0 not yet, 1 ready, -1 given up
    u8 pool[512] __attribute__((aligned(16)));
    u8 builder[512] __attribute__((aligned(16)));
    u8 cmd[512] __attribute__((aligned(16)));
    u8 sync[512] __attribute__((aligned(16)));
    u8 fsync[512] __attribute__((aligned(16)));
    u8 rbpool[512] __attribute__((aligned(16)));
    u8 mcmd[512] __attribute__((aligned(16)));
    u8 mctrl[2048] __attribute__((aligned(16)));
    int sync_made, fsync_made, fenced, rb_ok;
    u64 rbgpu;
    u64 gpu;
    u8 control[2][CTRL] __attribute__((aligned(16)));
    u32 half, used;
    u64 since, frames;
    u32 figure;
    int want_menu;
    u64 paced_at;
    int paced_for;
} ov = {.paced_for = -1};

static void gpu_setup(void);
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
    GET(to_buffer, "nvnCommandBufferCopyTextureToBuffer"), GET(report, "nvnCommandBufferReportCounter");
    GET(ts_ns, "nvnDeviceGetTimestampInNanoseconds"), GET(invalidate, "nvnMemoryPoolInvalidateMappedRange");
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
    memset(pool_memory + REPORT_AT, 0, MARK_AT - REPORT_AT);
    // (the see-through panel's: the frame's pixels under the panel read back into it, read by the processor through its cache)
    if (nv.to_buffer && nv.report && nv.invalidate) {
        nv.pb_defaults(ov.builder);
        nv.pb_device(ov.builder, device);
        nv.pb_storage(ov.builder, rb_memory, sizeof rb_memory);
        nv.pb_flags(ov.builder, 0x4 | 0x20);  // (the processor's reads cached, the graphics processor's too)
        ov.rb_ok = (nv.pool_init(ov.rbpool, ov.builder) & 0xFF) != 0;
        if (ov.rb_ok) ov.rbgpu = nv.pool_addr(ov.rbpool);
    }
    say("[ovl32] the see-through panel: %s\n", (u32)(ov.rb_ok ? "possible" : "not possible (the driver lacks a function, or its pool couldn't be made)"), 0, 0);
    gpu_setup();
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

// ---------------------------------------------------------------- the frame rate's colour, and a meter's
// Against the most this game shows (nvnwatch.c's): green from 90 of each 100 of it, yellow from 60, red below.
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
static u32 level(u32 pct) { return pct < 60 ? RGB(90, 220, 120) : pct < 85 ? RGB(250, 205, 60) : RGB(250, 95, 85); }
static char *cat_gb(char *e, u32 mb) {  // (one decimal)
    e = cat_u(e, mb / 1024);
    *e++ = '.';
    return cat(cat_u(e, (u32)((u64)(mb % 1024) * 10 / 1024)), " GB");
}

// ---------------------------------------------------------------- the meters: measured twice a second, on the game's thread that
// shows its pictures, and shown in the menu (as they were just before it opened) and, those chosen, in the panel
static struct {
    int valid;
    u32 ncores, core[6], id[6];  // (percent of each of the game's cores its threads used, each on the core it prefers; that core's number)
    u32 cpu, mhz;         // (percent of all of them; the processor's clock, measured: 0 not known)
    int cpu_known;        // (0: the game's threads couldn't be found)
    int gpu;              // (percent of the time the graphics processor worked on the game's frames: -1 not known)
    int ram;              // (percent of the game's memory it has used: -1 not known)
    u32 ram_used, ram_most;  // (MB)
} meters = {.gpu = -1, .ram = -1};
enum { HIST = 60 };  // (the last 30 seconds, a look each half second)
static u8 hist_fps[HIST], hist_cpu[HIST], hist_gpu[HIST];  // (gpu 255: not known)
static u32 hist_n;
static s32 vis_w, vis_h;  // (what the screen shows of the game's picture)

// A call of the kernel's made for the meters is one the game's own code makes: the kernel lets a process make only those its
// description allows, and another one ends it. Looked for once: `svc n` in the code of the game's modules (not this one's, nor the
// system's code for Switch games).
enum { SVC_INFO, SVC_TID, SVC_CORE, SVC_WAIT, SVCS };
static const u32 svc_nums[SVCS] = {0x29, 0x25, 0x0E, 0x34};
static int svc_ok[SVCS];  // (1 the game makes it, -1 it doesn't; 0 not looked for)
static void svcs_look(void) {
    if (svc_ok[0]) return;
    mods_find();
    for (int s = 0; s < SVCS; s++) {
        const u32 want = 0xEF000000u | svc_nums[s];
        svc_ok[s] = -1;
        for (int k = mod_count - 1; k >= 0 && svc_ok[s] < 0; k--) {
            const Mod *o = &mods[k];
            if (mod_is_mine(o) || o->compat) continue;
            const volatile u32 *w = (const volatile u32 *)o->base;
            for (u32 i = 0, n = o->size / 4; i < n; i++)
                if (w[i] == want) {
                    svc_ok[s] = 1;
                    break;
                }
        }
    }
    say("[ovl32] the game's code calls GetInfo %u, GetThreadId %u, GetThreadCoreMask %u", (u32)(svc_ok[0] > 0), (u32)(svc_ok[1] > 0), (u32)(svc_ok[2] > 0));
    say(", WaitForAddress %u (the meters make only those)\n", (u32)(svc_ok[3] > 0), 0, 0);
}

// The game's threads: nn::os keeps a list of them all (a node of two pointers, the last one before, the next one after, in each
// thread's ThreadType), and each one's handle. Where those are in a ThreadType is found in the calling thread's own: the word whose
// thread id (GetThreadId) is this thread's, and the two words that point at a node whose own words point back. Looked at again
// each ten seconds (threads come and go).
static u32 th[96], th_n;
static int th_how;  // (0 not looked; 1 the game's threads; 2 this thread only; -1 none)
static u32 th_hoff, th_noff;  // (+1: found)
static int handle_like(u32 h) { return h && (h >> 15) && (h >> 15) < 0x8000u && (h & 0x7FFFu) < 0x1000u; }
typedef const u8 *(*CurThreadFn)(void);
static void threads_find(void) {
    static CurThreadFn cur;
    static int looked, said = -9;
    th_n = 0;
    if (svc_ok[SVC_TID] != 1 || svc_ok[SVC_INFO] != 1) {
        th_how = -1;
        if (said != th_how) say("[ovl32] the CPU meter: not possible (the game doesn't make the kernel's calls it needs)\n", 0, 0, 0), said = th_how;
        return;
    }
    if (!looked) looked = 1, cur = (CurThreadFn)game_definition("_ZN2nn2os16GetCurrentThreadEv");
    u64 mine = 0;
    const u8 *me = cur ? cur() : 0;
    const int known = me && !ovl_svc_thread_id(CUR_THREAD, &mine) && readable((u32)me) && readable((u32)me + 0x3FC);
    for (u32 off = 0; known && !th_hoff && off < 0x400; off += 4) {
        const u32 h = rd32(me + off);
        u64 id = 0;
        if (handle_like(h) && !ovl_svc_thread_id(h, &id) && id == mine) th_hoff = off + 1;
    }
    for (u32 off = 0; known && th_hoff && !th_noff && off < 0x40; off += 4) {
        const u32 node = (u32)me + off, p = rd32(me + off), nx = rd32(me + off + 4);
        if (p && nx && p != node && nx != node && !(p & 3) && !(nx & 3) && readable(p) && readable(nx) && rd32((const u8 *)nx) == node &&
            rd32((const u8 *)p + 4) == node)
            th_noff = off + 1;
    }
    if (known && th_hoff) th[th_n++] = rd32(me + th_hoff - 1);
    th_how = 2;
    if (known && th_hoff && th_noff) {
        const u32 head = (u32)me + th_noff - 1;
        u32 node = rd32((const u8 *)head + 4);
        int closed = 0;
        for (int k = 0; k < 160 && th_n < 96; k++) {
            if (node == head) {
                closed = 1;
                break;
            }
            if ((node & 3) || !readable(node)) break;
            const u32 at = node - (th_noff - 1) + th_hoff - 1;
            if (readable(at)) {
                const u32 h = rd32((const u8 *)at);
                u64 id = 0;
                int twice = 0;
                for (u32 j = 0; j < th_n; j++) twice |= th[j] == h;
                if (!twice && handle_like(h) && !ovl_svc_thread_id(h, &id)) th[th_n++] = h;
            }
            node = rd32((const u8 *)node + 4);
        }
        if (closed && th_n > 1) th_how = 1;
        else th_n = 1;
    }
    if (!th_n) th[0] = CUR_THREAD, th_n = 1;
    if (said != th_how) {
        said = th_how;
        if (th_how == 1) say("[ovl32] the CPU meter: %u threads of the game's (nn::os's list: its node at +%x, a thread's handle at +%x)\n", th_n, th_noff - 1, th_hoff - 1);
        else say("[ovl32] the CPU meter: the game's threads couldn't be found (handle %x, list %x): not shown\n", th_hoff, th_noff, 0);
    }
}

// The processor's clock: a chain of additions, each waiting for the one before (one a cycle), timed by the system's counter. The
// shortest of two, so that a moment given to another thread doesn't count.
static u32 cpu_mhz(void) {
    u64 best = ~0ull;
    for (int t = 0; t < 2; t++) {
        u32 x = 0, n = 2000;
        const u64 t0 = now();
        __asm__ volatile("1:\n\t.rept 40\n\tadd %0, %0, #1\n\t.endr\n\tsubs %1, %1, #1\n\tbne 1b" : "+r"(x), "+r"(n) : : "cc");
        const u64 d = now() - t0;
        if (d && d < best) best = d;
    }
    return best == ~0ull ? 0 : (u32)(80000ull * tick_freq / best / 1000000);
}

// How much of its memory the game uses (nvnwatch.c's): most games take all of their heap as they start and share it out themselves,
// so the kernel's figure is always full. But the heap starts clear: each 64 KB of it found with something other than zero has been
// used. The look is the kernel's (WaitForAddress, "wait if this is zero", no time to wait): an address that can't be read is an
// answer, not a fault. A piece found used isn't looked at again.
enum { RAM_PIECE = 0x10000, RAM_PIECES = 1 << 16 };
static u32 ram_map[RAM_PIECES / 32], ram_found, ram_rounds;
static u32 heap_at, heap_size;
static u64 heap_told;
static void heap_measure(void) {  // (the regions of heap from the heap region's start, and the memory the process was told of)
    u64 v = 0;
    if (svc_ok[SVC_INFO] != 1) return;
    if (!heap_at && !ovl_svc_info(4, CUR_PROCESS, 0, 0, &v)) heap_at = (u32)v;
    if (!heap_told && !ovl_svc_info(6, CUR_PROCESS, 0, 0, &v)) heap_told = v;
    u32 size = 0, at = heap_at;
    for (int k = 0; k < 256 && at; k++) {
        u32 b, s, p, st;
        if (!query_state(at, &b, &s, &p, &st) || (st & 0xFF) != 5 || b + s <= at) break;  // (5: the heap's)
        size += b + s - at, at = b + s;
    }
    heap_size = size;
}
static void ram_look(u32 looks) {
    static u32 base, last, at_piece, rnd = 1;
    const u32 n = heap_size / RAM_PIECE < RAM_PIECES ? heap_size / RAM_PIECE : RAM_PIECES;
    if (heap_at != base || n < last) memset(ram_map, 0, sizeof ram_map), ram_found = ram_rounds = at_piece = 0;  // (another heap, or a smaller one)
    base = heap_at, last = n;
    if (!n || svc_ok[SVC_WAIT] != 1) return;
    for (u32 k = 0; k < looks; at_piece++) {
        if (at_piece >= n) {
            at_piece = 0, ram_rounds++;
            break;
        }
        if (ram_map[at_piece / 32] >> (at_piece % 32) & 1) continue;
        rnd = rnd * 1664525u + 1013904223u, k++;
        const u32 rc = ovl_svc_wait_address(heap_at + at_piece * RAM_PIECE + (rnd >> 18) * 4, 2, 0, 0, 0);  // (2: wait if equal)
        if (rc == 0xFA01 || rc == 0xD401) ram_map[at_piece / 32] |= 1u << (at_piece % 32), ram_found++;  // (not zero, or lent to something)
    }
}
static void ram_sample(void) {
    heap_measure();
    const u64 used = (u64)ram_found * RAM_PIECE;
    u64 most = heap_size >= heap_told / 4 ? heap_size : heap_told;
    if (most < used) most = used;
    const int known = most && heap_size && svc_ok[SVC_WAIT] == 1 && ram_rounds;
    meters.ram_used = (u32)(used >> 20), meters.ram_most = (u32)(most >> 20);
    meters.ram = known ? (int)(used * 100 / most) : -1;
    static int said = -10;
    if (known && meters.ram >= said + 10) {
        said = meters.ram - meters.ram % 10;
        say("[ovl32] the game has used %u MB of its %u MB of memory (%u%)\n", meters.ram_used, meters.ram_most, (u32)meters.ram);
    }
}

// The console's mode the game is told: game.cfg's, or nn::oe's (rom32's answer, the console's own when nothing was chosen)
typedef s32 (*OpModeFn)(void);
static OpModeFn op_mode;
static int op_looked;
static s32 op_now = -1;
static void mode_look(void) {
    if (mode_start) return;
    if (!op_looked) op_looked = 1, op_mode = (OpModeFn)game_definition("_ZN2nn2oe16GetOperationModeEv");
    if (op_mode) op_now = op_mode();
}
static char *cat_mode(char *e) {
    if (mode_start) return cat(e, mode_start == 2 ? "Docked (chosen)" : "Handheld (chosen)");
    return cat(e, op_now == 0 ? "Handheld" : op_now == 1 ? "Docked" : "Not known");
}

// The graphics processor's time for each frame: a timestamp before the game's first list of commands after a picture, and one as it
// shows the next, in lists of their own made once (the game's own lists to its queue pass through submit_watched). Read four frames
// later. Only while the panel shows it.
static struct {
    int on;
    void *queue;  // (the queue that shows the pictures)
    u32 slot;
    volatile int started, pending[4];
    u64 mark[4][2];
    volatile u32 busy_us, frames;
} gt;
static void gpu_setup(void) {
    if (!gputime || !nv.report || !nv.ts_ns) {
        say("[ovl32] the GPU meter: not measured (%s)\n", (u32)(gputime ? "the driver lacks a function" : "game.cfg gputime=off"), 0, 0);
        return;
    }
    if (!(nv.cb_init(ov.mcmd, device) & 0xFF)) return;
    nv.cb_cmd(ov.mcmd, ov.pool, MARK_AT, MARK_SIZE);
    nv.cb_ctrl(ov.mcmd, ov.mctrl, sizeof ov.mctrl);
    for (u32 k = 0; k < 8; k++) {
        nv.begin(ov.mcmd);
        nv.report(ov.mcmd, 0, ov.gpu + REPORT_AT + 64 + k * 16);  // (NVN_COUNTER_TYPE_TIMESTAMP)
        gt.mark[k / 2][k % 2] = nv.end(ov.mcmd);
        if (!gt.mark[k / 2][k % 2]) return;
    }
    gt.on = 1;
    say("[ovl32] the GPU meter: measured while the panel shows it\n", 0, 0, 0);
}
static int gpu_wanted(void) { return gt.on && panel_on && (show_items & SHOW_GPU) && !menu_open; }
static void gpu_read(u32 s) {
    u8 *r = pool_memory + REPORT_AT + 64 + s * 32;
    const u64 raw0 = *(volatile u64 *)(r + 8), raw1 = *(volatile u64 *)(r + 24);
    if (raw0 && raw1) {
        const u64 a = nv.ts_ns(device, r), b = nv.ts_ns(device, r + 16);
        if (b > a && b - a < 1000000000ull) __atomic_add_fetch(&gt.busy_us, (u32)((b - a) / 1000), __ATOMIC_RELAXED), __atomic_add_fetch(&gt.frames, 1, __ATOMIC_RELAXED);
    }
    memset(r, 0, 32);
    gt.pending[s] = 0;
}
static void submit_watched(void *queue, s32 n, const u64 *handles) {
    if (gpu_wanted() && queue == gt.queue && !gt.started) {
        const u32 s = gt.slot;
        if (gt.pending[s]) gpu_read(s);
        real_submit(queue, 1, &gt.mark[s][0]);
        gt.started = 1;
    }
    real_submit(queue, n, handles);
}
static void gpu_frame_ends(void *queue) {
    if (!gt.on || ov.state != 1) return;
    if (!gt.queue) gt.queue = queue;
    if (queue != gt.queue || !gt.started) return;
    nv.submit(queue, 1, &gt.mark[gt.slot][1]);
    gt.pending[gt.slot] = 1;
    gt.slot = (gt.slot + 1) % 4;
    gt.started = 0;
}

static int panel_items(void) { return panel_on ? (fps_view ? 1 : 0) | show_items : 0; }
static int restart_waiting(void) { return mode_now != mode_start; }  // (the console's mode: the game is told only as it starts)
static int drawn_items(void) { return panel_items() | (restart_waiting() ? SHOW_RESTART : 0); }
static void meters_sample(u64 elapsed) {
    svcs_look();
    static u64 pmask, walked;
    if (!pmask) {
        u64 v = 0;
        // (the cores the game may use, as its process says: 0 to 3 on a Switch 1, the six on a Switch 2 (0x3f, over a Switch 1
        // title too); a core it may not use isn't shown)
        if (svc_ok[SVC_INFO] == 1 && !ovl_svc_info(0, CUR_PROCESS, 0, 0, &v)) pmask = v & 0x3F;
        if (!pmask) pmask = 7;
    }
    if (!th_how || now() - walked > tick_freq * 10) threads_find(), walked = now();
    // the processor: for each of the game's threads, the time it ran since the last look, on the core it prefers
    static u32 prev_h[96], prev_n;
    static u64 prev_t[96];
    u32 new_h[96], nn = 0;
    u64 new_t[96], used[6] = {0};
    for (u32 k = 0; k < th_n && th_how >= 1; k++) {
        const u32 h = th[k];
        u64 total = 0;
        if (ovl_svc_info(25, h, 0xFFFFFFFFu, 0xFFFFFFFFu, &total)) continue;  // (25: the thread's ticks, on every core)
        s32 core = -1;
        u64 cm = 0;
        if (svc_ok[SVC_CORE] == 1) ovl_svc_core_mask(h, &core, &cm);
        if (core < 0 || core > 5) core = (cm & 0x3F) ? __builtin_ctz((u32)cm & 0x3F) : 0;
        for (u32 j = 0; j < prev_n; j++)
            if (prev_h[j] == h) {
                used[core] += total >= prev_t[j] ? total - prev_t[j] : 0;
                break;
            }
        new_h[nn] = h, new_t[nn] = total, nn++;
    }
    memcpy(prev_h, new_h, nn * 4), memcpy(prev_t, new_t, nn * 8), prev_n = nn;
    const u32 busy = __atomic_exchange_n(&gt.busy_us, 0, __ATOMIC_RELAXED), frames = __atomic_exchange_n(&gt.frames, 0, __ATOMIC_RELAXED);
    if (!elapsed) return;
    u32 n = 0;
    u64 all = 0;
    for (u32 c = 0; c < 6; c++)
        if (pmask >> c & 1) {
            const u64 pct = used[c] * 100 / elapsed;
            meters.id[n] = c;
            meters.core[n++] = pct > 100 ? 100 : (u32)pct;
            all += used[c];
        }
    meters.cpu_known = th_how == 1 && nn > 0;
    meters.ncores = meters.cpu_known ? n : 0;
    meters.cpu = n ? (u32)(all * 100 / elapsed / n) : 0;
    if (meters.cpu > 100) meters.cpu = 100;
    if ((panel_items() & SHOW_CPU) || !meters.valid) meters.mhz = cpu_mhz();
    const u64 us = elapsed * 1000000ull / tick_freq;
    meters.gpu = frames && us ? (int)((u64)busy * 100 / us > 100 ? 100 : (u64)busy * 100 / us) : -1;
    ram_sample();
    if (panel_items() & SHOW_MODE) mode_look();
    meters.valid = 1;
}
static void hist_push(void) {
    const u32 k = hist_n++ % HIST;
    hist_fps[k] = (u8)(ov.figure > 255 ? 255 : ov.figure);
    hist_cpu[k] = (u8)meters.cpu;
    hist_gpu[k] = meters.gpu >= 0 ? (u8)meters.gpu : 255;
}

// ---------------------------------------------------------------- the panel at the top left (nvnwatch.c's): a line for each thing
// shown (or all on one), in 720ths of the screen's height. Drawn by the processor in hud_src (cached memory, 8 bits a colour, red
// first, the background's alpha 0 so that text keeps its coverage in it), then given in the window's layout to one of two images in
// the pool, in bands: one, the whole of it, or one for each line (panelback=lines). Drawn anew twice a second and at each change.
enum { BANDS = 16 };
static const u32 C_HUD0 = 0x00101010u, C_GRAPH = RGB(44, 44, 44), C_RED = RGB(200, 40, 35), C_WARN = RGB(255, 90, 80);
static struct {
    volatile int shown;  // (the image ready: 0 or 1; -1 none)
    s32 w[2], h[2];
    s32 nb[2], by[2][BANDS], bh[2][BANDS], bw[2][BANDS];
    u32 boff[2][BANDS];
    int trans[2];  // (made see-through: hud_src holds it, each pixel's share of the game in its alpha byte)
    int pf, dirty;
    s32 for_h;  // (the screen's height it was drawn for)
} hud = {.shown = -1, .pf = -1};
static u32 hud_src[HUD_MAX_W * HUD_MAX_H];
static int hud_src_of = -1;  // (the image hud_src is of)
static float hud_right;      // (how far the line being drawn reaches)
static float line_y0[BANDS], line_y1[BANDS], line_r[BANDS];
static int lines;
static void hud_text(Canvas *c, float x, float y, float size, const char *t, u32 col) {
    text(c, x, y, size, t, col, C_HUD0);
    const float r = x + text_w(t, size);
    if (r > hud_right) hud_right = r;
}
static void hud_line(float y0, float y1) {  // (a line drawn: its band)
    if (lines < BANDS) line_y0[lines] = y0, line_y1[lines] = y1, line_r[lines] = hud_right, lines++;
    hud_right = 0;
}
static void hud_graph(Canvas *c, float y, const char *label, const u8 *h, int is_fps, float W) {
    const float x0 = 64, gw = W - 12 - x0, gh = 26, bw = gw / HIST;
    text(c, 12, y + 2, 20, label, C_DIM, C_HUD0);
    fill(c, x0, y, gw, gh, C_GRAPH);
    const u32 n = hist_n < HIST ? hist_n : HIST, top = is_fps ? (fps_target ? fps_target : 60) : 100;
    for (u32 k = 0; k < n; k++) {  // (the newest at the right)
        const u32 v = h[(hist_n - n + k) % HIST];
        if (v == 255 && !is_fps) continue;
        const float hgt = gh * (v > top ? 1.0f : (float)v / top);
        if (hgt > 0.5f) fill(c, x0 + (HIST - n + k) * bw, y + gh - hgt, bw > 2 ? bw - 1 : bw, hgt, is_fps ? fps_colour(v) : level(v));
    }
    hud_right = W - 12;
}
static void hud_draw(int pf) {
    const int items = drawn_items(), note = items & SHOW_RESTART, note_only = items == SHOW_RESTART;
    if (!items || vis_h <= 0) return;
    const int b = hud.shown == 0 ? 1 : 0;  // (the other image: the one shown may still be copied)
    float sc = vis_h / 720.0f;
    if (sc > 1.5f) sc = 1.5f;
    if (sc < 0.5f) sc = 0.5f;
    const int one_line = hud_mode == 1 || note_only;
    const char *const note_text = note_only ? "Restart to apply" : "Restart";
    char tf[16], tc[16], tg[16], tm[16], tx[64];
    cat_u(tf, ov.figure);
    if (meters.cpu_known) cat(cat_u(tc, meters.cpu), "%");
    else cat(tc, "-");
    if (meters.gpu >= 0) cat(cat_u(tg, (u32)meters.gpu), "%");
    else cat(tg, "-");
    if (meters.ram >= 0) cat(cat_u(tm, (u32)meters.ram), "%");
    else cat(tm, "-");
    float W = 300, H = 16;
    if (one_line) {  // (its width from what it says)
        W = 12 + ((items & 1) ? text_w(tf, 32) + 6 + text_w("fps", 20) + 16 : 0);
        if (items & SHOW_CPU) W += text_w("CPU", 18) + 6 + text_w(tc, 24) + 16;
        if (items & SHOW_GPU) W += text_w("GPU", 18) + 6 + text_w(tg, 24) + 16;
        if (items & SHOW_RAM) W += text_w("RAM", 18) + 6 + text_w(tm, 24) + 16;
        if (note) W += text_w(note_text, 18) + 16;
        W += 12 - 16;
        H = note_only ? 30 : 8 + 38 + 8;
    } else {
        if (items & 1) H += 40;
        if (items & SHOW_CPU) H += 30 + (meters.ncores ? 24 : 0);
        if (items & SHOW_GPU) H += 30;
        if (items & SHOW_RAM) H += 30;
        if (items & SHOW_RES) H += 30;
        if (items & SHOW_MODE) H += 30;
        if (items & SHOW_GRAPHS) H += 3 * 32 + 4;
        if (note) H += 30;
    }
    if (sc > HUD_MAX_H / H) sc = HUD_MAX_H / H;  // (all of it fits in its image)
    if (sc > HUD_MAX_W / W) sc = HUD_MAX_W / W;
    Canvas c = {.px = hud_src, .w = (s32)(W * sc + 0.5f), .h = (s32)(H * sc + 0.5f), .s = sc, .pf = PF_RGBA8};
    if (c.w > HUD_MAX_W) c.w = HUD_MAX_W;
    if (c.h > HUD_MAX_H) c.h = HUD_MAX_H;
    if (vis_w > 0 && c.w > vis_w - 32) c.w = vis_w - 32;
    if (c.w <= 0 || c.h <= 0) return;
    fill(&c, 0, 0, W, H, C_HUD0);
    lines = 0, hud_right = 0;
    if (one_line) {
        float x = 12;
        const float y = 8;
        if (items & 1) {
            hud_text(&c, x, y, 32, tf, fps_colour(ov.figure));
            x += text_w(tf, 32) + 6;
            hud_text(&c, x, y + 10, 20, "fps", C_TEXT);
            x += text_w("fps", 20) + 16;
        }
        const char *names[3] = {"CPU", "GPU", "RAM"}, *vals[3] = {tc, tg, tm};
        const u32 cols[3] = {meters.cpu_known ? level(meters.cpu) : C_DIM, meters.gpu >= 0 ? level((u32)meters.gpu) : C_DIM, C_TEXT};
        for (int k = 0; k < 3; k++) {
            if (!(items & (SHOW_CPU << k))) continue;
            hud_text(&c, x, y + 11, 18, names[k], C_DIM);
            x += text_w(names[k], 18) + 6;
            hud_text(&c, x, y + 6, 24, vals[k], cols[k]);
            x += text_w(vals[k], 24) + 16;
        }
        if (note) {
            const float nw = text_w(note_text, 18);
            if (note_only) fill(&c, 0, 0, W, H, C_RED);
            else fill(&c, x - 6, y + 8, nw + 12, 26, C_RED);
            text(&c, x, note_only ? 5 : y + 11, 18, note_text, C_TEXT, C_RED);
            hud_right = x + nw;
        }
        hud_line(0, H);
    } else {
        float y = 8;
        if (items & 1) {
            hud_text(&c, 12, y, 36, tf, fps_colour(ov.figure));
            hud_text(&c, 12 + text_w(tf, 36) + 8, y + 10, 22, "fps", C_TEXT);
            hud_line(y - 8, y + 40);
            y += 40;
        }
        if (items & SHOW_CPU) {
            const float y0 = y;
            hud_text(&c, 12, y, 24, "CPU", C_TEXT);
            hud_text(&c, 70, y, 24, tc, meters.cpu_known ? level(meters.cpu) : C_DIM);
            if (meters.mhz) cat(cat_u(tx, meters.mhz), " MHz"), hud_text(&c, 70 + text_w(tc, 24) + 16, y + 2, 22, tx, C_DIM);
            y += 30;
            if (meters.ncores) {  // (a bar for each core)
                const float bw = (W - 24 - (meters.ncores - 1) * 6) / meters.ncores;
                for (u32 k = 0; k < meters.ncores; k++) {
                    const float x = 12 + k * (bw + 6), hgt = 18 * meters.core[k] / 100.0f;
                    fill(&c, x, y, bw, 18, RGB(52, 52, 52));
                    if (hgt > 0.5f) fill(&c, x, y + 18 - hgt, bw, hgt, level(meters.core[k]));
                }
                hud_right = W - 12;
                y += 24;
            }
            hud_line(y0 == 8 ? 0 : y0, y);
        }
        if (items & SHOW_GPU) {
            hud_text(&c, 12, y, 24, "GPU", C_TEXT);
            hud_text(&c, 70, y, 24, tg, meters.gpu >= 0 ? level((u32)meters.gpu) : C_DIM);
            hud_line(y == 8 ? 0 : y, y + 30);
            y += 30;
        }
        if (items & SHOW_RAM) {
            hud_text(&c, 12, y, 24, "RAM", C_TEXT);
            hud_text(&c, 70, y, 24, tm, meters.ram >= 0 ? level((u32)meters.ram) : C_DIM);
            char *e = tx;
            if (meters.ram >= 0) {
                e = cat_u(e, meters.ram_used / 1024);
                *e++ = '.';
                e = cat(cat_u(e, (u32)((u64)(meters.ram_used % 1024) * 10 / 1024)), " of ");
            } else e = cat(e, "of ");
            cat_gb(e, meters.ram_most);
            hud_text(&c, 70 + text_w(tm, 24) + 16, y + 2, 22, tx, C_DIM);
            hud_line(y == 8 ? 0 : y, y + 30);
            y += 30;
        }
        if (items & SHOW_RES) {
            cat_u(cat(cat_u(tx, (u32)vis_w), "x"), (u32)vis_h);
            hud_text(&c, 12, y, 24, tx, C_TEXT);
            hud_line(y == 8 ? 0 : y, y + 30);
            y += 30;
        }
        if (items & SHOW_MODE) {
            cat_mode(tx);
            hud_text(&c, 12, y, 24, tx, C_TEXT);
            hud_line(y == 8 ? 0 : y, y + 30);
            y += 30;
        }
        if (items & SHOW_GRAPHS) {
            const float y0 = y;
            y += 2;
            hud_graph(&c, y, "FPS", hist_fps, 1, W), y += 32;
            hud_graph(&c, y, "CPU", hist_cpu, 0, W), y += 32;
            hud_graph(&c, y, "GPU", hist_gpu, 0, W), y += 32;
            hud_line(y0 == 8 ? 0 : y0, y + 2);
        }
        if (note) {
            hud_text(&c, 12, y, 24, "Restart to apply changes", C_WARN);
            hud_line(y == 8 ? 0 : y, y + 30);
        }
        if (lines) line_y1[lines - 1] = H;  // (the last line takes the padding below)
    }
    // the bands: one, or one for each line; each one's pixels put one after another in the pool
    int nb = 0;
    if (!hud_back || one_line || !lines) hud.by[b][0] = 0, hud.bh[b][0] = c.h, hud.bw[b][0] = c.w, nb = 1;
    else
        for (int k = 0; k < lines; k++) {
            const s32 y0 = (s32)(line_y0[k] * sc + 0.5f), y1 = k == lines - 1 ? c.h : (s32)(line_y1[k] * sc + 0.5f);
            s32 w = (s32)((line_r[k] + 12) * sc + 0.5f);
            if (w > c.w) w = c.w;
            if (y1 <= y0 || w <= 0) continue;
            // (the image is kept in the texture's order of rows: from its bottom row up, a line from y0 to y1 down from the top is
            // rows c.h - y1 to c.h - y0; with the origin at the upper left, rows y0 to y1)
            const s32 top = y1 > c.h ? c.h : y1;
            hud.by[b][nb] = top_first ? y0 : c.h - top, hud.bh[b][nb] = top - y0, hud.bw[b][nb] = w, nb++;
        }
    u8 *const pool = pool_memory + HUD_AT + b * HUD_BYTES;
    u32 off = 0;
    static s32 row_w[HUD_MAX_H];  // (how much of each row a band covers: beside it, a see-through panel shows the game alone)
    for (s32 r = 0; r < c.h; r++) row_w[r] = 0;
    for (int k = 0; k < nb; k++) {
        const s32 y0 = hud.by[b][k], h = hud.bh[b][k], w = hud.bw[b][k];
        hud.boff[b][k] = off;
        u32 *to = (u32 *)(pool + off);
        for (s32 r = 0; r < h; r++) {  // (opaque: every pixel's alpha 255)
            const u32 *from = hud_src + (y0 + r) * c.w;
            for (s32 x = 0; x < w; x++) *to++ = px_to(from[x] | 0xFF000000u, pf);
            row_w[y0 + r] = w;
        }
        off = (off + (u32)(w * h * 4) + 255) & ~255u;
    }
    // see-through: each pixel's share of the game's in its alpha byte (the background's, the opacity's rest; text's, less by its
    // coverage; beside the bands, all of it), for the blend with the pixels read back
    const u32 a8 = hud_alpha >= 100 ? 255 : (u32)(hud_alpha > 0 ? hud_alpha : 0) * 255 / 100;
    if (a8 < 255)
        for (s32 r = 0; r < c.h; r++)
            for (s32 x = 0; x < c.w; x++) {
                u32 *p = &hud_src[r * c.w + x];
                const u32 v = (255 - (*p >> 24)) * (255 - a8), k = x < row_w[r] ? (v + 1 + (v >> 8)) >> 8 : 255;  // (v / 255)
                *p = (*p & 0xFFFFFFu) | k << 24;
            }
    hud_src_of = b;
    hud.trans[b] = a8 < 255;
    hud.nb[b] = nb;
    hud.w[b] = c.w, hud.h[b] = c.h;
    hud.shown = b;
}

// The see-through panel: each frame, the pixels under the panel are read back into one of two places (and a report written once
// they are), and the newest read that is done is blended with the panel by the processor into one of two images, which this frame
// copies over the game's. The panel shows the game as it was a frame before.
static u32 px_from(u32 c, int pf) {  // (a pixel of the game's, as 8 bits a colour, red first)
    if (pf == PF_BGRA8) return (c & 0xFF00FF00u) | (c & 255) << 16 | (c >> 16 & 255);
    if (pf == PF_RGB10A2) return 0xFF000000u | (c >> 22 & 255) << 16 | (c >> 12 & 255) << 8 | (c >> 2 & 255);
    return c;
}
static void hud_blend(u32 *out, const u32 *src, const u32 *game, u32 n, int pf) {
    const s32 hr = C_HUD & 255, hg = C_HUD >> 8 & 255, hb = C_HUD >> 16 & 255;
    for (u32 i = 0; i < n; i++) {
        const u32 p = src[i], k = p >> 24;
        if (!k) {
            out[i] = px_to(p | 0xFF000000u, pf);
            continue;
        }
        if (k == 255) {
            out[i] = pf < PF_RGB10A2 ? game[i] | 0xFF000000u : game[i];
            continue;
        }
        // (no division: the processor has none in 32-bit code built for armv7-a, and a call for each pixel took 29 ms in yuzu)
        const u32 g = pf == PF_RGBA8 ? game[i] : px_from(game[i], pf);
        const s32 k8 = (s32)(k + (k >> 7));  // (k / 255 as k8 / 256)
        s32 r = (s32)(p & 255) + ((((s32)(g & 255) - hr) * k8) >> 8), gg = (s32)(p >> 8 & 255) + ((((s32)(g >> 8 & 255) - hg) * k8) >> 8),
            bb = (s32)(p >> 16 & 255) + ((((s32)(g >> 16 & 255) - hb) * k8) >> 8);
        r = r < 0 ? 0 : r > 255 ? 255 : r, gg = gg < 0 ? 0 : gg > 255 ? 255 : gg, bb = bb < 0 ? 0 : bb > 255 ? 255 : bb;
        const u32 o = 0xFF000000u | (u32)bb << 16 | (u32)gg << 8 | (u32)r;
        out[i] = pf == PF_RGBA8 ? o : px_to(o, pf);
    }
}
static struct {
    u32 n;          // (frames)
    int ready[2];   // (a read back into the place: not blended yet)
    s32 at[2][4];   // (where it was read: x y w h)
    int hb[2];      // (the panel's image of then)
    int pub;        // (the newest blend: -1 none)
    s32 uat[2][4];  // (where each blend goes)
    u32 blends;
    u64 ticks;
} tr = {.pub = -1};
static int tr_wanted(void) { return hud_alpha < 100 && ov.rb_ok && !menu_open && drawn_items(); }
static void tr_blend(int hb) {
    const int s = (int)((tr.n + 1) % 2);  // (the place the frame before read into)
    if (!tr.ready[s] || !*(volatile u64 *)(pool_memory + REPORT_AT + s * 16 + 8)) return;
    tr.ready[s] = 0;
    const s32 *g = tr.at[s];
    if (tr.hb[s] != hb || hud_src_of != hb || !hud.trans[hb] || hud.w[hb] != g[2] || hud.h[hb] != g[3]) return;
    const u64 t0 = now();
    const u32 n = (u32)(g[2] * g[3]);
    nv.invalidate(ov.rbpool, (s32)(s * HUD_BYTES), n * 4);  // (what the graphics processor wrote, not old lines of the cache)
    const int u = tr.pub < 0 ? 0 : (tr.pub + 1) % 2;
    hud_blend((u32 *)(pool_memory + UPL_AT + u * HUD_BYTES), hud_src, (const u32 *)(rb_memory + s * HUD_BYTES), n, hud.pf);
    memcpy(tr.uat[u], g, sizeof tr.uat[u]);
    tr.pub = u;
    tr.ticks += now() - t0, tr.blends++;
    if (tr.blends == 1 || tr.blends == 600)
        say("[ovl32] see-through panel: %u blends of %u pixels, %u us each\n", tr.blends, n, (u32)(tr.ticks * 1000000 / tick_freq / tr.blends));
}
static void hud_copy(void *queue, void *tex, const s32 v[4]) {
    const int hb = hud.shown;
    if (!drawn_items() || hb < 0) return;
    const s32 hw = hud.w[hb], hh = hud.h[hb];
    if (hw <= 0 || hh <= 0 || hw > v[2] || hh > v[3]) return;
    const s32 x = v[0] + 16, y = v[3] <= hh + 32 ? v[1] : top_first ? v[1] + 16 : v[1] + v[3] - 16 - hh;
    const Region region = {x, y, 0, hw, hh, 1};
    list_begin();
    if (hud.trans[hb] && tr_wanted()) {
        tr_blend(hb);
        const u32 s = tr.n % 2;
        memset(pool_memory + REPORT_AT + s * 16, 0, 16);
        tr.at[s][0] = x, tr.at[s][1] = y, tr.at[s][2] = hw, tr.at[s][3] = hh, tr.hb[s] = hb;
        const int u = tr.pub, use = u >= 0 && tr.uat[u][0] == x && tr.uat[u][1] == y && tr.uat[u][2] == hw && tr.uat[u][3] == hh;
        nv.to_buffer(ov.cmd, tex, 0, &region, ov.rbgpu + s * HUD_BYTES, 0);
        nv.report(ov.cmd, 0, ov.gpu + REPORT_AT + s * 16);
        if (use) nv.copy(ov.cmd, ov.gpu + UPL_AT + (u32)u * HUD_BYTES, tex, 0, &region, 0);
        else
            for (int k = 0; k < hud.nb[hb]; k++) {
                const Region r = {x, y + hud.by[hb][k], 0, hud.bw[hb][k], hud.bh[hb][k], 1};
                nv.copy(ov.cmd, ov.gpu + HUD_AT + (u32)hb * HUD_BYTES + hud.boff[hb][k], tex, 0, &r, 0);
            }
        tr.ready[s] = 1, tr.n++;
    } else
        for (int k = 0; k < hud.nb[hb]; k++) {  // (the image's row r is the texture's row y + r: a band of rows from by, bw wide)
            const Region r = {x, y + hud.by[hb][k], 0, hud.bw[hb][k], hud.bh[hb][k], 1};
            nv.copy(ov.cmd, ov.gpu + HUD_AT + (u32)hb * HUD_BYTES + hud.boff[hb][k], tex, 0, &r, 0);
        }
    const u64 h = nv.end(ov.cmd);
    if (h) nv.submit(queue, 1, &h);
    static int said;
    if (h && !said++) say("[ovl32] the panel is drawn (%ux%u at %x)\n", (u32)hw, (u32)hh, (u32)(x | y << 16));
}

// ---------------------------------------------------------------- what is changed in the menu, kept in the game's game.cfg
// The choices as game.cfg has them (the game loader's keep.c: the default leaves the key out); one that differs from what the file
// had is written by rom32 (nx2_rom32_keep: that key only, every other line as it was). It can't before rom32 has the card open (at
// the game's first save): tried again twice a second until then.
enum { K_FRAMERATE, K_MODE, K_BOOST, K_FPS, K_SHOW, K_PANEL, K_SHOWN, K_BACK, K_OPACITY, KEYS };
static const char *const keep_keys[KEYS] = {"framerate", "mode", "boost", "fps", "show", "panel", "panelshown", "panelback", "opacity"};
typedef char Values[KEYS][40];
static Values kept;
static int kept_made;
typedef int (*KeepFn)(const char *, const char *);
static void values(Values v) {
    static const char *const items[5] = {"cpu", "gpu", "ram", "res", "mode"};
    static const char *const modes[4] = {"fps", "compact", "full", "graphs"};
    memset(v, 0, sizeof(Values));
    cat(v[K_FRAMERATE], pace_limit_said(limit));
    cat(v[K_MODE], mode_now == 2 ? "docked" : mode_now ? "handheld" : "");
    cat(v[K_BOOST], boost ? "always" : "");
    cat(v[K_FPS], fps_view ? "on" : "");
    char *e = v[K_SHOW];
    for (int k = 0; k < 5; k++)
        if (show_items & 2 << k) e = cat(cat(e, e != v[K_SHOW] ? "," : ""), items[k]);
    if (hud_mode == 4 && (show_items & SHOW_GRAPHS)) cat(cat(e, e != v[K_SHOW] ? "," : ""), "graphs");
    cat(v[K_PANEL], hud_mode >= 0 && hud_mode < 4 ? modes[hud_mode] : "");
    cat(v[K_SHOWN], panel_on ? "" : "off");
    cat(v[K_BACK], hud_back ? "lines" : "");
    if (hud_alpha < 100) cat_u(v[K_OPACITY], (u32)hud_alpha);
}
static void keep_start(void) {  // (what game.cfg says as the game starts)
    values(kept);
    kept_made = 1;
}
static void keep_step(void) {
    static KeepFn keep;
    static int looked, said_wait;
    if (!kept_made) return;
    static Values nowv;
    values(nowv);
    int differs = 0;
    for (int k = 0; k < KEYS; k++) differs |= !eq(nowv[k], kept[k]);
    if (!differs) return;
    if (!looked) looked = 1, keep = (KeepFn)any_definition("nx2_rom32_keep");
    if (!keep) {
        say("[ovl32] rom32 has no nx2_rom32_keep: what is changed in the menu lasts until the game closes\n", 0, 0, 0);
        memcpy(kept, nowv, sizeof kept);
        return;
    }
    for (int k = 0; k < KEYS; k++) {
        if (eq(nowv[k], kept[k])) continue;
        if (!keep(keep_keys[k], nowv[k])) {
            if (!said_wait++) say("[ovl32] game.cfg can't be written yet (rom32 opens the card at the game's first save): tried again later\n", 0, 0, 0);
            return;
        }
        memcpy(kept[k], nowv[k], sizeof kept[k]);
        say("[ovl32] kept in game.cfg: %s=%s\n", (u32)keep_keys[k], (u32)nowv[k], 0);
    }
}

// ---------------------------------------------------------------- the menu (nvnwatch.c's, with the rows that work for a 32-bit game)
enum { PAGE_MAIN, PAGE_PANEL };
enum { ROW_LIMIT, ROW_MODE, ROW_BOOST, ROW_PANEL_ON, ROW_PANEL_PAGE, ROW_BACK, ROWS_MAIN };
enum { ROWS_PANEL = 11, MENU_SHOWN = 8, MENU_ROWS = 11 };
static const int opacities[4] = {100, 75, 50, 25};
static int op_index(int a) {
    int op = 0;
    while (op < 3 && opacities[op] > a) op++;
    return op;
}
static struct {
    Canvas c;
    int sel, top, page;
    float rows_x, rows_w, row_y0, row_h;
} menu;
static int menu_rows(void) { return menu.page ? ROWS_PANEL : ROWS_MAIN; }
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
    frame(c, menu.rows_x, menu.row_y0 + (menu.sel - menu.top) * menu.row_h, menu.rows_w, menu.row_h, 4, col);
}
// the meters at the left: as they were just before the menu opened
static void menu_meters(Canvas *c) {
    const float x = 52, w = 330, r = x + w;
    char t[64];
    text(c, x, 106, 20, "Just before this menu", C_DIM, C_BACK);
    cat_u(t, ov.figure);
    text(c, x, 128, 60, t, fps_colour(ov.figure), C_BACK);
    text(c, x + text_w(t, 60) + 10, 156, 26, "fps", C_TEXT, C_BACK);
    if (!meters.valid) {
        text(c, x, 220, 24, "Measuring: open the menu", C_DIM, C_BACK);
        text(c, x, 250, 24, "again in a moment.", C_DIM, C_BACK);
        return;
    }
    // the processor
    float y = 206;
    text(c, x, y, 28, "CPU", C_TEXT, C_BACK);
    if (meters.cpu_known) cat(cat_u(t, meters.cpu), "%");
    else cat(t, "not known");
    text(c, x + 72, y, 28, t, meters.cpu_known ? level(meters.cpu) : C_DIM, C_BACK);
    if (meters.mhz) cat(cat_u(t, meters.mhz), " MHz"), text(c, r - text_w(t, 24), y + 4, 24, t, C_TEXT, C_BACK);
    y += 38;
    if (meters.ncores) {
        const u32 n = meters.ncores;
        const float bw = (w - (n - 1) * 10) / n, bh = 60;
        for (u32 k = 0; k < n; k++) {
            const float bx = x + k * (bw + 10), hgt = bh * meters.core[k] / 100.0f;
            fill(c, bx, y, bw, bh, C_ROW);
            frame(c, bx, y, bw, bh, 1, C_LINE);
            if (hgt > 0.5f) fill(c, bx + 1, y + bh - hgt, bw - 2, hgt, level(meters.core[k]));
            cat_u(t, meters.id[k]);
            text(c, bx + (bw - text_w(t, 18)) / 2, y + bh + 2, 18, t, C_DIM, C_BACK);
        }
        y += bh + 30;
    }
    // the graphics processor
    text(c, x, y, 28, "GPU", C_TEXT, C_BACK);
    if (meters.gpu >= 0) cat(cat_u(t, (u32)meters.gpu), "%");
    else cat(t, !gt.on ? "not known" : panel_on && (show_items & SHOW_GPU) ? "not known" : "off (Show: GPU)");
    text(c, x + 72, y, 28, t, meters.gpu >= 0 ? level((u32)meters.gpu) : C_DIM, C_BACK);
    y += 36;
    fill(c, x, y, w, 12, C_ROW);
    if (meters.gpu > 0) fill(c, x, y, w * meters.gpu / 100.0f, 12, level((u32)meters.gpu));
    // the memory
    y += 34;
    text(c, x, y, 28, "RAM", C_TEXT, C_BACK);
    if (meters.ram >= 0) cat(cat_u(t, (u32)meters.ram), "%");
    else cat(t, svc_ok[SVC_WAIT] != 1 || (panel_on && (show_items & SHOW_RAM)) ? "not known" : "off (Show: RAM)");
    text(c, x + 72, y, 28, t, meters.ram >= 0 ? level((u32)meters.ram) : C_DIM, C_BACK);
    y += 34;
    fill(c, x, y, w, 12, C_ROW);
    if (meters.ram > 0) fill(c, x, y, w * meters.ram / 100.0f, 12, level((u32)meters.ram));
    y += 18;
    char *e = t;
    *e = 0;
    if (meters.ram >= 0) {
        e = cat_u(cat(e, "Used: "), meters.ram_used / 1024);
        *e++ = '.';
        e = cat(cat_u(e, (u32)((u64)(meters.ram_used % 1024) * 10 / 1024)), " of ");
    }
    if (meters.ram_most) cat(cat_gb(e, meters.ram_most), " for the game");
    text(c, x, y, 22, t, C_DIM, C_BACK);
    // the picture and the mode
    y += 34;
    cat_u(cat(cat_u(cat(t, "Picture: "), (u32)vis_w), "x"), (u32)vis_h);
    text(c, x, y, 24, t, C_TEXT, C_BACK);
    y += 30;
    cat_mode(cat(t, "Mode: "));
    text(c, x, y, 24, t, C_TEXT, C_BACK);
    y += 30;
    cat_u(cat(t, "Present interval: "), (u32)game_interval);
    text(c, x, y, 24, t, C_DIM, C_BACK);
}
static void menu_draw(void) {
    Canvas *c = &menu.c;
    const float W = c->w / c->s, H = 720;
    fill(c, 0, 0, W, H, C_BACK);
    text(c, 64, 28, 32, menu.page ? "Game settings  >  Performance panel" : "Game settings", C_TEXT, C_BACK);
    const float tw = text_w("nx2-flow overlay", 22);
    text(c, W - 64 - tw, 36, 22, "nx2-flow overlay", C_DIM, C_BACK);
    fill(c, 30, 88, W - 60, 1.5f, C_HEAD);
    menu_meters(c);
    fill(c, 400, 104, 1.5f, 530, C_LINE);
    // the rows, MENU_SHOWN of them at a time
    const int rows = menu_rows();
    menu.rows_x = 420, menu.rows_w = W - 420 - 64, menu.row_y0 = 108, menu.row_h = 54;
    if (menu.sel < menu.top) menu.top = menu.sel;
    if (menu.sel >= menu.top + MENU_SHOWN) menu.top = menu.sel - MENU_SHOWN + 1;
    if (menu.top > rows - MENU_SHOWN) menu.top = rows > MENU_SHOWN ? rows - MENU_SHOWN : 0;
    static const char *const main_labels[ROWS_MAIN] = {"Frame rate limit", "Console mode", "CPU boost", "Performance panel", "Panel settings", "Back to the game"};
    static const char *const panel_labels[ROWS_PANEL] = {"Opacity", "Panel mode", "Show: frame rate", "Show: CPU", "Show: GPU", "Show: RAM", "Show: resolution",
                                                         "Show: console mode", "Show: graphs", "Background", "Back"};
    static const char *const panel_modes[5] = {"Frame rate", "Compact", "Full", "Graphs", "Custom"};
    static const char *const modes[3] = {"The console's", "Handheld", "Docked"};
    static const char *const opac[4] = {"Solid", "75%", "50%", "25%"};
    const int op = op_index(hud_alpha);
    int sw[MENU_ROWS];  // (a row that is on or off: a switch, -1 for none)
    const char *values_said[MENU_ROWS];
    for (int k = 0; k < MENU_ROWS; k++) sw[k] = -1, values_said[k] = "";
    const char *const *labels = menu.page ? panel_labels : main_labels;
    static char mode_said[40];
    if (!menu.page) {
        values_said[ROW_LIMIT] = limit_said(limit);
        cat(cat(mode_said, modes[mode_now % 3]), mode_now != mode_start ? " (restart)" : "");
        values_said[ROW_MODE] = mode_said;
        values_said[ROW_BOOST] = !real_boost ? "Not available" : boost ? "Always on (slower GPU)" : "Game's own";
        sw[ROW_PANEL_ON] = panel_items() != 0;
        values_said[ROW_PANEL_PAGE] = ">";
    } else {
        values_said[0] = !ov.rb_ok ? "Solid (not possible)" : opac[op];
        values_said[1] = panel_modes[hud_mode >= 0 && hud_mode < 5 ? hud_mode : 4];
        sw[2] = fps_view != 0;
        for (int k = 0; k < 6; k++) sw[3 + k] = (show_items & (SHOW_CPU << k)) != 0;
        values_said[9] = hud_back ? "Behind each line" : "One box";
    }
    for (int i = 0; i < MENU_SHOWN && menu.top + i < rows; i++) {
        const int k = menu.top + i;
        const float y = menu.row_y0 + i * menu.row_h;
        const u32 back = k == menu.sel ? C_ROW : C_BACK;
        fill(c, menu.rows_x, y, menu.rows_w, menu.row_h, back);
        if (i == 0) fill(c, menu.rows_x, y, menu.rows_w, 1, C_LINE);
        fill(c, menu.rows_x, y + menu.row_h - 1, menu.rows_w, 1, C_LINE);
        text(c, menu.rows_x + 24, y + 11, 28, labels[k], C_TEXT, back);
        if (sw[k] >= 0) toggle(c, menu.rows_x + menu.rows_w - 24, y + 11, sw[k], back);
        else if (*values_said[k]) text(c, menu.rows_x + menu.rows_w - 24 - text_w(values_said[k], 28), y + 11, 28, values_said[k], C_ACCENT, back);
    }
    // (where the list is: a bar at its right, when it doesn't all fit)
    const float lh = MENU_SHOWN * menu.row_h, bx = menu.rows_x + menu.rows_w + 14;
    if (rows > MENU_SHOWN) {
        fill(c, bx, menu.row_y0, 4, lh, C_ROW);
        fill(c, bx, menu.row_y0 + lh * menu.top / rows, 4, lh * MENU_SHOWN / rows, C_DIM);
    }
    // what the chosen row does
    static const char *const about_main[ROWS_MAIN][2] = {
        {"The most pictures a second: a game that can't make them stays below.", "Experimental: a game may run too fast or too slow. Set it back then."},
        {"Handheld or docked, as the game is told: its picture's size and detail,", "not the console's speeds. A 32-bit game needs a restart for it."},
        {"Always on: a faster CPU, but the system slows the GPU down for it.", "Made for loading screens: most games lose frames while playing."},
        {"The panel at the top left of the screen, on or off. What it shows", "is kept: Panel settings."},
        {"What the panel shows, its look and how much of the game", "shows through it."},
        {"Closes this menu. To open it again,", combo_said}};
    static const char *const about_panel[ROWS_PANEL][2] = {
        {"How much the panel's background hides the game. See-through: the", "game under it shows a frame late, and costs a little more."},
        {"Frame rate, Compact (one line), Full, Graphs (the last 30 seconds).", "Custom: the rows below."},
        {"The pictures a second, in the panel at the top left", "of the screen."},
        {"How busy the processor's cores are (each thread of the game's on the", "core it prefers) and their clock, in the panel."},
        {"How busy the graphics processor is with the game's frames, in the", "panel. Measured only while this is on."},
        {"The memory the game has used since it started, of all it can use, in", "the panel. Measured only while this is on."},
        {"The size of the picture the screen shows,", "in the panel."},
        {"Docked or handheld, as the game is told,", "in the panel."},
        {"Graphs of the frame rate, the CPU and the GPU", "over the last 30 seconds, in the panel."},
        {"Behind each line: the box only as wide as each line, so the panel", "covers less of the game."},
        {"Back to the game's settings.", ""}};
    static const char *const no_boost[2] = {"Not available: this game's SDK has no CPU boost", "(it came with a later one)."};
    const char *const *ab = menu.page ? about_panel[menu.sel] : menu.sel == ROW_BOOST && !real_boost ? no_boost : about_main[menu.sel];
    const float ay = menu.row_y0 + MENU_SHOWN * menu.row_h + 18;
    text(c, menu.rows_x + 8, ay, 24, ab[0], C_DIM, C_BACK);
    text(c, menu.rows_x + 8, ay + 32, 24, ab[1], C_DIM, C_BACK);
    // the bottom: the buttons
    fill(c, 30, H - 72, W - 60, 1.5f, C_HEAD);
    if (restart_waiting()) text(c, 64, H - 52, 24, "Some changes wait for a restart: close the game and open it again", C_WARN, C_BACK);
    else text(c, 64, H - 52, 24, "The game waits while this menu is open", C_DIM, C_BACK);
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
    // (the graphics processor done with the last picture first: the see-through panel's blends are where the menu is drawn)
    if (ov.fsync_made) nv.fence(queue, ov.fsync, 0, 0), nv.flush(queue), nv.sync_wait(ov.fsync, 500000000ull);
    s32 v[4];
    visible(window, wins[w].tex[last], v);
    vis_w = v[2], vis_h = v[3];
    menu.c.w = v[2] < MENU_MAX_W ? v[2] : MENU_MAX_W, menu.c.h = v[3] < MENU_MAX_H ? v[3] : MENU_MAX_H;
    if (menu.c.w * 9 > menu.c.h * 16) menu.c.w = menu.c.h * 16 / 9;  // (16:9 at most, in the middle of a wider screen)
    menu.c.px = (u32 *)(pool_memory + MENU_AT), menu.c.s = menu.c.h / 720.0f, menu.c.pf = pf;
    const Region region = {v[0] + (v[2] - menu.c.w) / 2, v[1] + (v[3] - menu.c.h) / 2, 0, menu.c.w, menu.c.h, 1};
    const s32 tw = nv.width(wins[w].tex[last]), th = nv.height(wins[w].tex[last]);
    const Region game_whole = {0, 0, 0, menu.c.w < v[2] || menu.c.h < v[3] ? tw : 0, th, 1};  // (none when the menu fills the screen)
    menu.sel = 0, menu.top = 0, menu.page = PAGE_MAIN;
    ov.fenced = 0;
    mode_look();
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
            const int back = (pressed & B_ANY_LEFT) != 0, rows = menu_rows();
            if (pressed & B_ANY_UP) menu.sel = (menu.sel + rows - 1) % rows;
            else if (pressed & B_ANY_DOWN) menu.sel = (menu.sel + 1) % rows;
            else if (pressed & B_PLUS) closing = 1, changed = 0;
            else if (pressed & B_B) {  // (back a page, or closed)
                if (menu.page) menu.page = PAGE_MAIN, menu.sel = ROW_PANEL_PAGE, menu.top = 0;
                else closing = 1, changed = 0;
            } else if ((pressed & (B_A | B_ANY_LEFT | B_ANY_RIGHT)) && !menu.page) {
                if (menu.sel == ROW_LIMIT) limit = limit_next(limit, back);
                else if (menu.sel == ROW_MODE) mode_now = (mode_now + (back ? 2 : 1)) % 3;
                else if (menu.sel == ROW_BOOST) boost = real_boost ? !boost : 0;
                else if (menu.sel == ROW_PANEL_ON) {  // (off: hidden, what it shows kept; on: as it was, or the frame rate when nothing was chosen)
                    if (panel_items()) panel_on = 0;
                    else {
                        panel_on = 1;
                        if (!((fps_view ? 1 : 0) | show_items)) hud_set_mode(0);
                    }
                } else if (menu.sel == ROW_PANEL_PAGE) {
                    if (back) changed = 0;
                    else menu.page = PAGE_PANEL, menu.sel = 0, menu.top = 0;
                } else if (menu.sel == ROW_BACK && (pressed & B_A)) closing = 1, changed = 0;
                else changed = 0;
            } else if (pressed & (B_A | B_ANY_LEFT | B_ANY_RIGHT)) {  // (the panel's page: a choice there turns the panel on)
                if (menu.sel == 0) hud_alpha = ov.rb_ok ? opacities[(op_index(hud_alpha) + (back ? 3 : 1)) % 4] : 100;
                else if (menu.sel == 1) hud_set_mode(hud_mode >= 4 ? (back ? 3 : 0) : (hud_mode + (back ? 3 : 1)) % 4), panel_on = 1;
                else if (menu.sel == 2) fps_view = !fps_view, hud_mode = 4, panel_on = 1;
                else if (menu.sel >= 3 && menu.sel <= 8) show_items ^= 2 << (menu.sel - 3), hud_mode = 4, panel_on = 1;
                else if (menu.sel == 9) hud_back = !hud_back;
                else if (menu.sel == 10 && (pressed & B_A)) menu.page = PAGE_MAIN, menu.sel = ROW_PANEL_PAGE, menu.top = 0;
                else changed = 0;
            } else changed = 0;
            if (changed) {
                // (the copy of the image before, done first: drawn over while the graphics processor still copied it, it flickered)
                if (ov.fenced) nv.sync_wait(ov.fsync, 100000000ull), ov.fenced = 0;
                menu_draw();
                say("[ovl32] menu: page %u row %u; limit %s", (u32)menu.page, (u32)menu.sel, (u32)limit_said(limit));
                say(", boost %u, console mode %u (at the start %u)", (u32)boost, (u32)mode_now, (u32)mode_start);
                say("; panel %u, frame rate %u, shows %x", (u32)panel_on, (u32)fps_view, (u32)show_items);
                say(" (mode %u, background %u, opacity %u)\n", (u32)hud_mode, (u32)hud_back, (u32)hud_alpha);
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
    gt.started = 0;               // (nor is the graphics processor's)
    tr.pub = -1, tr.ready[0] = tr.ready[1] = 0;  // (the blends were where the menu was drawn)
    hud.dirty = 1;
    input_back_at = now() + tick_freq / 5;  // (what was pressed here is still among the states the game may ask for)
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    menu_open = 0;
    say("[ovl32] the menu is closed; the game goes on (it read its controllers %u times meanwhile: told of nothing pressed)\n",
        input_hidden - hidden0, 0, 0);
    keep_step();
}

// ---------------------------------------------------------------- each picture the game shows
// ---------------------------------------------------------------- the console's startup logo
// A title's control data says who takes the startup logo off the screen: the console, or the title (nn::oe::FinishStartupLogo).
// Under a title that does it itself (the Switch 2's donor), a game that leaves it to the console keeps the logo's bands over its
// picture as long as it runs. The 64-bit stand-in module ends it in 64-bit games; a 32-bit game has no stand-in, so it is done here
// as the stand-in does it in Switch games: through the SDK's function, once its applet objects are there, two seconds after the
// game's first picture. A game that asks by itself later isn't asked again (its slots come here): a second end may close it.
typedef void (*LogoFn)(void);
typedef void **(*AppFunctionsFn)(void);
static LogoFn real_logo;
static int logo_done;  // (asked for: by the game, or here)
static u64 logo_first, logo_next;
static void logo_finish(void) {  // the game's own call
    if (__atomic_exchange_n(&logo_done, 1, __ATOMIC_ACQ_REL)) {
        say("[ovl32] the game ends the startup logo itself: it was already, not asked again\n", 0, 0, 0);
        return;
    }
    if (real_logo) real_logo();
}
static void logo_end(void) {
    if (logo_done || console != 2 || !tick_freq) return;
    const u64 t = now();
    if (!logo_first) logo_first = t, logo_next = t + 2 * tick_freq;
    if ((s64)(t - logo_next) < 0) return;
    logo_next = t + tick_freq;  // (not yet: a second later)
    static int looked;
    static AppFunctionsFn functions;
    if (!looked) {
        looked = 1;
        if (!real_logo) real_logo = (LogoFn)any_definition("_ZN2nn2oe17FinishStartupLogoEv");
        functions = (AppFunctionsFn)any_definition("_ZN2nn2am23GetApplicationFunctionsEv");
        say("[ovl32] the startup logo: nn::oe::FinishStartupLogo at %x, nn::am::GetApplicationFunctions at %x\n", (u32)real_logo, (u32)functions, 0);
    }
    if (!real_logo || !functions) {
        logo_done = 1;
        say("[ovl32] the startup logo: the game's code can't end it\n", 0, 0, 0);
        return;
    }
    u32 base, size, perm;  // (on a thread with room for the SDK's call)
    const u32 here = (u32)&base;
    if (!query_region(here, &base, &size, &perm) || here - base < 0x3000) return;
    void **f = functions();
    if (!f || !*f) return;
    if (__atomic_exchange_n(&logo_done, 1, __ATOMIC_ACQ_REL)) return;
    real_logo();
    say("[ovl32] the startup logo ended (%u ms after the first picture)\n", (u32)((t - logo_first) * 1000 / tick_freq), 0, 0);
}

static void before_present(void *queue, void *window, s32 index) {
    log_flush();
    if (!ov.state) {
        combos_setup();
        boost_find();
        setup();
    }
    logo_end();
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
    // the pictures a second, and the meters
    ov.frames++;
    if (!ov.since) ov.since = t;
    const u64 ticks = t - ov.since;
    if (ticks >= tick_freq / 2) {
        ov.figure = (u32)((ov.frames * tick_freq + ticks / 2) / ticks);
        fps_target_update(ov.figure);
        ov.frames = 0, ov.since = t;
        meters_sample(ticks);
        hist_push();
        hud.dirty = 1;
        keep_step();
        static u32 says;
        if (says++ % 120 == 0) say("[ovl32] %u pictures a second\n", ov.figure, 0, 0);
    }
    // (the memory's looks: only while the panel shows it, as many as take 0.3 ms of each picture at most. In yuzu sixteen each
    // picture took the game from 30 pictures a second to 13, and the time isn't seen here)
    static u32 looks = 8;
    if ((panel_items() & SHOW_RAM) && svc_ok[SVC_WAIT] == 1 && heap_size) {
        const u32 most = 64, budget = (u32)(tick_freq * 3 / 10000);
        const u64 l0 = now();
        ram_look(looks < most ? looks : most);
        const u32 took = (u32)(now() - l0);
        if (took > budget) looks = looks > 2 ? looks / 2 : 1;
        else if (took < budget / 4 && looks < most) looks += looks / 4 + 1;
        static int said;
        if (looks == 1 && !said++) say("[ovl32] the memory meter: one look a picture (each of the kernel's calls is slow here)\n", 0, 0, 0);
    }
    u32 w = 0;
    while (w < win_count && wins[w].window != window) w++;
    if (w == win_count || (u32)index >= wins[w].count) {
        static int said;
        if (!said++) say("[ovl32] the window shown (%x) isn't one whose textures were seen: no panel on it\n", (u32)window, 0, 0);
        return;
    }
    if (!drawn_items() || !ov.figure) return;
    void *tex = wins[w].tex[index];
    s32 v[4];
    visible(window, tex, v);
    vis_w = v[2], vis_h = v[3];
    const int pf = win_format(w, tex);
    if (pf == PF_NONE) return;
    if (pf != hud.pf || v[3] != hud.for_h) hud.pf = pf, hud.for_h = v[3], hud.shown = -1, tr.pub = -1, hud.dirty = 1;
    if (hud.dirty) hud.dirty = 0, hud_draw(pf);
    hud_copy(queue, tex, v);
}
static void present(void *queue, void *window, s32 index) {
    static volatile int inside;  // (one picture at a time: the menu shows its own through the game's function)
    if (inside) {
        real_present(queue, window, index);
        return;
    }
    inside = 1;
    before_present(queue, window, index);
    gpu_frame_ends(queue);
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
    slots_take("_ZN2nn2oe17FinishStartupLogoEv", (void *)logo_finish, (void **)&real_logo);
}
