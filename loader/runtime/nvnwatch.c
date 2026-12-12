// A Switch 2 game's own NVN, watched: the game draws through its SDK's driver (<folder>/native), and what it asks of the
// graphics processor goes by where this port can't see. A game was closed by the system between its twelfth second and
// its eighteenth with a black screen and no word (2026-11-24): to tell whether that follows its first work for the graphics
// processor, the driver's functions that hand work over (a queue's) and show a picture (a window's) are counted here as the game
// calls them, and with <folder>/nogpu there the lists of commands are never handed over and no picture is shown.
#ifdef __SWITCH2__
#include <stdio.h>

#include <string.h>

#include <switch.h>

#include "nx2.h"
#include "spinlock.h"
void nx2_log(const char *fmt, ...);

typedef u64 (*Fn4)(u64, u64, u64, u64);
typedef void *(*Loader)(const char *);
typedef void *(*GetProc)(void *, const char *);

static GetProc real_get;
static int nogpu;
void nx2_log(const char *fmt, ...);
static void fps_present(u64 queue, u64 window, u64 index);
static void fps_window_made(u64 window, u64 builder);
extern int nx2_fps_view;
enum { WATCHED = 24 };
static struct {
    char name[56];
    Fn4 real;
    u32 calls;
    int held;  // (not done with <folder>/nogpu there)
    int shows;  // (it shows a picture: the game's pictures a second are said by these)
} watched[WATCHED];
static u32 watched_count;

// Each watched call, as it begins and as it ends, kept in a ring that netwatch.c sends to a computer: the call a thread was in when
// the game ended is the one with a beginning and no end.
struct nx2_nvn_mark nx2_nvn_ring[NX2_NVN_RING];
u32 nx2_nvn_ring_in;
static void mark(u32 k, u32 n, u32 phase, u64 a, u64 b, u64 r) {
    const u32 at = __atomic_fetch_add(&nx2_nvn_ring_in, 1, __ATOMIC_RELAXED) % NX2_NVN_RING;
    u64 tls;
    __asm__("mrs %0, tpidrro_el0" : "=r"(tls));
    nx2_nvn_ring[at] = (struct nx2_nvn_mark){.thread = tls, .a = a, .b = b, .r = r, .call = n, .what = (u16)k, .phase = (u16)phase};
}

static u64 called(u32 k, u64 a, u64 b, u64 c, u64 d) {
    const u32 n = __atomic_add_fetch(&watched[k].calls, 1, __ATOMIC_RELAXED);
    mark(k, n, 0, a, b, 0);
    // (how fast the game runs, in the log: the pictures it showed over each stretch of 256, a few hundred lines at most. A game
    // that is slow where another part of it is not says so here, with what else the log has of that moment.)
    // (and the longest wait between two pictures of the stretch: a game that stops for a moment now and then shows it here,
    // where the stretch's sum hides it)
    static u64 shown_last, shown_longest;
    if (watched[k].shows) {
        __atomic_add_fetch(&nx2_shown, 1, __ATOMIC_RELAXED);
        const u64 now = armGetSystemTick();
        if (shown_last && now - shown_last > shown_longest) shown_longest = now - shown_last;
        shown_last = now;
    }
    if (watched[k].shows && !(n & 255)) {
        static u64 since;
        static u32 lines;
        const u64 now = armGetSystemTick();
        if (since && lines++ < 400) {
            const u64 ms = armTicksToNs(now - since) / 1000000;
            // (and how much of the memory for graphics in the program's name is in use, of what the started-over title has: a
            // game that ends as it loads a new place with this at its top ended for lack of it)
            u64 most = 0, held = 0;
            svcGetInfo(&most, 31, CUR_PROCESS_HANDLE, 0), svcGetInfo(&held, 32, CUR_PROCESS_HANDLE, 0);
            nx2_log("[nvn] 256 pictures shown in %u ms: %u a second, the longest wait between two %u ms; memory for graphics: %u of %u MB in use\n", ms, ms ? 256000 / ms : 0,
                    armTicksToNs(shown_longest) / 1000000, held >> 20, most >> 20);
            shown_longest = 0;
        }
        since = now;
    }
    if (n <= 6 || (n & (n - 1)) == 0)
        nx2_log("[nvn] %s, call %u (%x, %x, %x, %x)%s\n", watched[k].name, (u64)n, a, b, c, d, watched[k].held ? ": not done (<folder>/nogpu)" : "");
    if (!strcmp(watched[k].name, "nvnMemoryPoolInitialize") && nx2_ipclog) {
        const u64 *w = (const u64 *)b;
        nx2_log("[nvn] pool %u: builder %x %x %x %x %x %x\n", (u64)n, w[0], w[1], w[2], w[3], w[4], w[5]);
    }
    if (watched[k].held) return 0;
    // (<folder>/nvnlock: one watched call at a time, whichever thread makes it. A try: the game ended with two of them under way.)
    static u64 owner;
    static u32 depth;
    u64 me;
    __asm__("mrs %0, tpidrro_el0" : "=r"(me));
    if (nx2_nvnlock && __atomic_load_n(&owner, __ATOMIC_ACQUIRE) != me) {
        u64 none = 0;
        u32 spins = 0;
        while (!__atomic_compare_exchange_n(&owner, &none, me, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
            none = 0;
            nx2_spin_backoff(&spins);
        }
    }
    if (nx2_nvnlock) depth++;
    if (nx2_fps_view && watched[k].shows) fps_present(a, b, c);  // (the counter, before the picture: fps=on)
    const u64 r = watched[k].real(a, b, c, d);
    if (nx2_fps_view && (r & 0xFF) && !strcmp(watched[k].name, "nvnWindowInitialize")) fps_window_made(a, b);
    if (nx2_nvnlock && !--depth) __atomic_store_n(&owner, 0, __ATOMIC_RELEASE);
    mark(k, n, 1, a, b, r);
    if (n <= 6) nx2_log("[nvn] %s, call %u: back (%x)\n", watched[k].name, (u64)n, r);
    // (the functions that make something answer whether they could: one that couldn't is always said, with what it was asked)
    if (!(r & 0xFF) && strstr(watched[k].name, "Initialize"))
        nx2_log("[nvn] %s, call %u, COULD NOT: (%x, %x, %x, %x) gave %x\n", watched[k].name, (u64)n, a, b, c, d, r);
    return r;
}
#define ENTRY(k) \
    static u64 entry##k(u64 a, u64 b, u64 c, u64 d) { return called(k, a, b, c, d); }
ENTRY(0) ENTRY(1) ENTRY(2) ENTRY(3) ENTRY(4) ENTRY(5) ENTRY(6) ENTRY(7) ENTRY(8) ENTRY(9) ENTRY(10) ENTRY(11)
ENTRY(12) ENTRY(13) ENTRY(14) ENTRY(15) ENTRY(16) ENTRY(17) ENTRY(18) ENTRY(19) ENTRY(20) ENTRY(21) ENTRY(22) ENTRY(23)
static const Fn4 entries[WATCHED] = {entry0,  entry1,  entry2,  entry3,  entry4,  entry5,  entry6,  entry7,  entry8,  entry9,  entry10, entry11,
                                     entry12, entry13, entry14, entry15, entry16, entry17, entry18, entry19, entry20, entry21, entry22, entry23};

static u64 set_textures(u64 b, u64 n, u64 t, u64 d);
static u64 set_device(u64 b, u64 dev, u64 c, u64 d);
typedef u64 (*FnN)(u64, u64, u64, u64, u64, u64);
static FnN real_set_textures, real_set_device;
static void *fps_device;
static void *get_watched(void *device, const char *name) {
    void *p = real_get(device, name);
    if (device) fps_device = device;
    if (p && nx2_fps_view && !strcmp(name, "nvnWindowBuilderSetTextures")) return real_set_textures = (FnN)p, (void *)set_textures;
    if (p && nx2_fps_view && (!strcmp(name, "nvnWindowBuilderSetDevice") || !strcmp(name, "nvnQueueBuilderSetDevice"))) {
        if (!real_set_device || real_set_device == (FnN)p) return real_set_device = (FnN)p, (void *)set_device;
    }
    // the queue's and the window's functions that take a few whole numbers or pointers, and nothing by value in a vector register
    const int queue = !strncmp(name, "nvnQueue", 8), window = !strncmp(name, "nvnWindow", 9);
    // (and what is made of the game's own memory and data: a pool of memory, a texture, a buffer, a program of shaders)
    const int made = !strcmp(name, "nvnMemoryPoolInitialize") || !strcmp(name, "nvnTextureInitialize") || !strcmp(name, "nvnBufferInitialize") ||
                     !strcmp(name, "nvnProgramInitialize") || !strcmp(name, "nvnProgramSetShaders") || !strcmp(name, "nvnSamplerInitialize") ||
                     !strcmp(name, "nvnCommandBufferInitialize") || !strcmp(name, "nvnTextureFinalize") || !strcmp(name, "nvnMemoryPoolFinalize");
    if (!p || !(queue || window || made)) return p;
    const int work = !strcmp(name, "nvnQueueSubmitCommands") || !strcmp(name, "nvnQueuePresentTexture") || !strcmp(name, "nvnQueuePresentTextureSync") ||
                     !strcmp(name, "nvnQueueFlush") || !strcmp(name, "nvnQueueFinish") || !strcmp(name, "nvnQueueFenceSync") ||
                     !strcmp(name, "nvnQueueInitialize") || !strcmp(name, "nvnWindowInitialize") || !strcmp(name, "nvnWindowAcquireTexture") || made;
    static u32 said;
    if (!work) {
        if (said++ < 80) nx2_log("[nvn] the game asks for %s\n", name);
        return p;
    }
    for (u32 k = 0; k < watched_count; k++)
        if (!strcmp(watched[k].name, name)) return (void *)entries[k];
    if (watched_count >= WATCHED) return p;
    const u32 k = watched_count++;
    strncpy(watched[k].name, name, sizeof watched[k].name - 1);
    watched[k].real = (Fn4)p;
    watched[k].held = ((nogpu & 1) && !strcmp(name, "nvnQueueSubmitCommands")) || ((nogpu & 2) && !strncmp(name, "nvnQueuePresentTexture", 22));
    watched[k].shows = !strncmp(name, "nvnQueuePresentTexture", 22);
    nx2_log("[nvn] the game asks for %s: watched%s\n", name, watched[k].held ? ", and not done (<folder>/nogpu)" : "");
    return (void *)entries[k];
}

static void *loader_watched(const char *name) {
    static Loader real;
    if (!real) real = (Loader)nx2_symbol("nvnBootstrapLoader");
    void *p = real ? real(name) : NULL;
    nx2_log("[nvn] the game's own driver is asked for %s: %p\n", name, (u64)p);
    if (p && !strcmp(name, "nvnDeviceGetProcAddress")) {
        real_get = (GetProc)p;
        return (void *)get_watched;
    }
    return p;
}


// ---------------------------------------------------------------- the pictures a second, on the screen (game.cfg: fps=on)
// Drawn with the game's own driver, as the game shows a picture: a small image of the figure, in a pool of memory of this port's,
// is copied into the window's texture about to be shown, by a list of commands handed to the game's queue before the picture is.
// One list for each of the window's textures, made once; the image is written again when the figure changes. Only the copy of a
// buffer to a texture: nothing of the game's state (its shaders, its targets) is touched.
int nx2_fps_view;

static struct {
    u64 builder, window;
    u32 count;
    u64 tex[8];
} fps_wins[4];
static u32 fps_wins_count;
static u64 set_textures(u64 b, u64 n, u64 t, u64 d) {
    if (n && n <= 8 && t) {
        u32 k = 0;
        while (k < fps_wins_count && fps_wins[k].builder != b) k++;
        if (k == fps_wins_count && k < 4) fps_wins_count++;
        if (k < 4) {
            fps_wins[k].builder = b, fps_wins[k].window = 0, fps_wins[k].count = (u32)n;
            for (u32 j = 0; j < n; j++) fps_wins[k].tex[j] = ((const u64 *)t)[j];
        }
    }
    return real_set_textures(b, n, t, d, 0, 0);
}
static u64 set_device(u64 b, u64 dev, u64 c, u64 d) {
    if (dev) fps_device = (void *)dev;
    return real_set_device(b, dev, c, d, 0, 0);
}
static void fps_window_made(u64 window, u64 builder) {
    for (u32 k = 0; k < fps_wins_count; k++)
        if (fps_wins[k].builder == builder) fps_wins[k].window = window;
}

enum { FPS_W = 152, FPS_H = 36, FPS_SCALE = 4, FPS_POOL = 256 << 10, FPS_CMD = 128 << 10, FPS_CTRL = 16 << 10 };
static const u8 glyphs[13][7] = {  // 0-9, F, P, S: five columns, top row first
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}};
static struct {
    int state;  // 0 not yet, 1 ready, -1 given up
    u8 pool[512] __attribute__((aligned(16)));
    u8 builder[512] __attribute__((aligned(16)));
    u8 cmd[512] __attribute__((aligned(16)));
    u8 *storage;
    u64 gpu;  // the pool's address for the graphics processor
    u8 control[FPS_CTRL] __attribute__((aligned(16)));
    u64 handle[4][8];
    FnN copy, begin, end, submit, height;
    u32 shown_figure;
    u64 since, frames;
} fps;

static void fps_draw(u32 figure) {
    u32 *px = (u32 *)(fps.storage + FPS_CMD);
    const u32 back = 0xC0000000u, ink = 0xFF40FFFFu;  // (black, mostly opaque; a yellow figure. RGBA8 as bytes)
    for (u32 k = 0; k < FPS_W * FPS_H; k++) px[k] = back;
    int chars[6], n = 0;
    if (figure > 999) figure = 999;
    if (figure >= 100) chars[n++] = (int)(figure / 100);
    if (figure >= 10) chars[n++] = (int)(figure / 10 % 10);
    chars[n++] = (int)(figure % 10);
    chars[n++] = -1, chars[n++] = 10, chars[n++] = 11;
    if (n < 6) chars[n++] = 12;
    else chars[5] = 12;
    for (int c = 0; c < n; c++) {
        if (chars[c] < 0) continue;
        const u32 x0 = 4 + (u32)c * 6 * FPS_SCALE, y0 = 4;
        for (u32 y = 0; y < 7; y++)
            for (u32 x = 0; x < 5; x++)
                if (glyphs[chars[c]][y] >> (4 - x) & 1)
                    for (u32 dy = 0; dy < FPS_SCALE; dy++)
                        for (u32 dx = 0; dx < FPS_SCALE; dx++) {
                            const u32 X = x0 + x * FPS_SCALE + dx, Y = y0 + y * FPS_SCALE + dy;
                            if (X < FPS_W && Y < FPS_H) px[(FPS_H - 1 - Y) * FPS_W + X] = ink;
                        }
    }
    fps.shown_figure = figure;
}

void nx2_log_flush(void);
#define STEP(what) (nx2_log("[fps] %s\n", what), nx2_log_flush())  // (said and written before each step: to find one that ends the game)
static void fps_setup(void) {
    void *dev = fps_device;
    nx2_log("[fps] made at the first picture: the device %p\n", (u64)dev), nx2_log_flush();
    if (!dev || !real_get) return;
#define PROC(n) ((FnN)real_get(dev, n))
    const FnN pb_defaults = PROC("nvnMemoryPoolBuilderSetDefaults"), pb_device = PROC("nvnMemoryPoolBuilderSetDevice"),
              pb_storage = PROC("nvnMemoryPoolBuilderSetStorage"), pb_flags = PROC("nvnMemoryPoolBuilderSetFlags"),
              pool_init = PROC("nvnMemoryPoolInitialize"), pool_addr = PROC("nvnMemoryPoolGetBufferAddress"),
              cb_init = PROC("nvnCommandBufferInitialize"), cb_cmd = PROC("nvnCommandBufferAddCommandMemory"),
              cb_ctrl = PROC("nvnCommandBufferAddControlMemory");
    fps.copy = PROC("nvnCommandBufferCopyBufferToTexture"), fps.begin = PROC("nvnCommandBufferBeginRecording");
    fps.height = PROC("nvnTextureGetHeight");
    fps.end = PROC("nvnCommandBufferEndRecording"), fps.submit = PROC("nvnQueueSubmitCommands");
#undef PROC
    fps.state = -1;
    if (!pb_defaults || !pb_device || !pb_storage || !pb_flags || !pool_init || !pool_addr || !cb_init || !cb_cmd || !cb_ctrl || !fps.copy ||
        !fps.begin || !fps.end || !fps.submit) {
        nx2_log("[fps] the game's driver lacks a function the counter needs: no counter\n");
        return;
    }
    // (taken when the game was opened, on the loader's thread: nothing of the C library on a game's thread, whose thread-local
    // data is its SDK's; aligned_alloc here ended the game at its first picture, 2026-12-12)
    extern u8 *nx2_fps_storage;
    fps.storage = nx2_fps_storage;
    if (!fps.storage) {
        nx2_log("[fps] no memory for the counter's pool\n");
        return;
    }
    memset(fps.storage, 0, FPS_POOL);
    STEP("the pool's builder");
    pb_defaults((u64)fps.builder, 0, 0, 0, 0, 0);
    pb_device((u64)fps.builder, (u64)dev, 0, 0, 0, 0);
    pb_storage((u64)fps.builder, (u64)fps.storage, FPS_POOL, 0, 0, 0);
    pb_flags((u64)fps.builder, 0x2 | 0x20, 0, 0, 0, 0);  // (the processor's writes uncached, the graphics processor's reads cached)
    STEP("the pool");
    if (!(pool_init((u64)fps.pool, (u64)fps.builder, 0, 0, 0, 0) & 0xFF)) {
        nx2_log("[fps] the counter's pool of memory couldn't be made\n");
        return;
    }
    STEP("the pool's address");
    fps.gpu = pool_addr((u64)fps.pool, 0, 0, 0, 0, 0);
    STEP("the list of commands");
    if (!(cb_init((u64)fps.cmd, (u64)dev, 0, 0, 0, 0) & 0xFF)) {
        nx2_log("[fps] the counter's list of commands couldn't be made\n");
        return;
    }
    cb_cmd((u64)fps.cmd, (u64)fps.pool, 0, FPS_CMD, 0, 0);
    cb_ctrl((u64)fps.cmd, (u64)fps.control, FPS_CTRL, 0, 0, 0);
    STEP("the first image");
    fps_draw(0);
    fps.state = 1;
    nx2_log("[fps] the pictures a second are shown at the screen's top left (game.cfg: fps=on); the pool at %x\n", fps.gpu);
}

static void fps_present(u64 queue, u64 window, u64 index) {
    if (!fps.state) fps_setup();
    if (fps.state != 1 || index >= 8) return;
    fps.frames++;
    const u64 now = armGetSystemTick();
    if (!fps.since) fps.since = now;
    const u64 ticks = now - fps.since, freq = armGetSystemTickFreq();
    if (ticks >= freq / 2) {
        const u32 figure = (u32)((fps.frames * freq + ticks / 2) / ticks);
        if (figure != fps.shown_figure) fps_draw(figure);
        fps.frames = 0, fps.since = now;
    }
    u32 w = 0;
    while (w < fps_wins_count && fps_wins[w].window != window) w++;
    if (w == fps_wins_count || index >= fps_wins[w].count) {
        static int said;
        if (!said++) nx2_log("[fps] the window shown (%x) isn't one whose textures were seen: no counter on it\n", window);
        return;
    }
    if (!fps.handle[w][index]) {
        // (x, y, z, width, height, depth. A window's texture has its first row at the screen's bottom: the image is written
        // bottom row first, and put 16 rows below the texture's last, which is the screen's top; seen at the bottom, upside
        // down, without this, 2026-12-12)
        const s32 high = fps.height ? (s32)fps.height((u64)fps_wins[w].tex[index], 0, 0, 0, 0, 0) : 0;
        const s32 region[6] = {16, high > FPS_H + 32 ? high - 16 - FPS_H : 16, 0, FPS_W, FPS_H, 1};
        STEP("recording the copy");
        fps.begin((u64)fps.cmd, 0, 0, 0, 0, 0);
        fps.copy((u64)fps.cmd, fps.gpu + FPS_CMD, fps_wins[w].tex[index], 0, (u64)region, 0);
        fps.handle[w][index] = fps.end((u64)fps.cmd, 0, 0, 0, 0, 0);
        nx2_log("[fps] the copy to texture %u of window %u (%x): commands %x\n", index, (u64)w, fps_wins[w].tex[index], fps.handle[w][index]);
        if (!fps.handle[w][index]) return;
    }
    static u32 submits;
    if (submits++ < 2) STEP("handing the copy over");
    fps.submit(queue, 1, (u64)&fps.handle[w][index], 0, 0, 0);
    if (submits < 3) STEP("handed over");
}

// (gl2.c asks, for a game whose graphics are its own SDK's)
void *nx2_nvn_watch(const char *name) {
    if (strcmp(name, "nvnBootstrapLoader")) return NULL;
    nogpu = 0;
    FILE *f = fopen(NX2_F("nogpu"), "rb");
    // (the file says which: "submit", "present", or anything else for both)
    if (f) {
        char what[16] = {0};
        fread(what, 1, sizeof what - 1, f);
        fclose(f);
        nogpu = !strncmp(what, "submit", 6) ? 1 : !strncmp(what, "present", 7) ? 2 : 3;
    }
    // (<folder>/nvnnative: the game's driver as its SDK has it, with nothing of this in between. The watching stays the rule: the
    // log's pictures a second, its longest wait between two and the memory for graphics in use come from it, and so does what
    // a report of a game that ended says of its last call. For a game that the watching itself is in the way of; pull request
    // 17, by ptichalouf, after nx2-relink's pull request 27 by cosminneamtiu, which made the native way the rule.)
    if (!nogpu && !nx2_nvnlock) {
        f = fopen(NX2_F("nvnnative"), "rb");
        if (f) {
            static int said;
            fclose(f);
            if (!said++) nx2_log("[nvn] <folder>/nvnnative: the game's driver is not watched, and the log has no line of how fast the game runs\n");
            return NULL;
        }
    }
    return (void *)loader_watched;
}
#endif
