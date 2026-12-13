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
typedef u64 (*Fn4)(u64, u64, u64, u64);
static void fps_after_present(u64 queue, u64 window, u64 index, Fn4 present);
extern int nx2_fps_view, nx2_overlay;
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
    if (nx2_overlay && watched[k].shows) fps_present(a, b, c);  // (the overlay: the counter, before the picture)
    const u64 r = watched[k].real(a, b, c, d);
    if (nx2_overlay && watched[k].shows) fps_after_present(a, b, c, watched[k].real);  // (and its menu, when asked for)
    if (nx2_overlay && (r & 0xFF) && !strcmp(watched[k].name, "nvnWindowInitialize")) fps_window_made(a, b);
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
static FnN real_set_textures, real_set_device, real_set_interval, real_set_crop;
static u64 set_crop(u64 window, u64 x, u64 y, u64 w, u64 h, u64 f);
static u64 set_interval(u64 window, u64 interval, u64 c, u64 d);
static void *fps_device;
static void *get_watched(void *device, const char *name) {
    void *p = real_get(device, name);
    if (device) fps_device = device;
    if (p && nx2_overlay && !strcmp(name, "nvnWindowBuilderSetTextures")) return real_set_textures = (FnN)p, (void *)set_textures;
    if (p && nx2_overlay && !strcmp(name, "nvnWindowSetPresentInterval")) return real_set_interval = (FnN)p, (void *)set_interval;
    if (p && nx2_overlay && !strcmp(name, "nvnWindowSetCrop")) return real_set_crop = (FnN)p, (void *)set_crop;
    if (p && nx2_overlay && (!strcmp(name, "nvnWindowBuilderSetDevice") || !strcmp(name, "nvnQueueBuilderSetDevice"))) {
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


// ---------------------------------------------------------------- the loader's overlay: the pictures a second, and a menu
// Drawn with the game's own driver, as the game shows a picture. Images of this loader's, in a pool of memory of its own, are copied
// into the window's texture about to be shown, by lists of commands handed to the game's queue before the picture is. Only copies
// of a buffer to a texture: nothing of the game's state (its shaders, its targets) is touched.
// - The pictures a second (game.cfg fps=on, or the menu): a small image at the top left of what the screen shows of the texture
//   (the window's crop: a game that draws fewer pixels than the texture has shows only a part of it, scaled up).
// - The menu (Plus and Minus held two seconds): the game is held in its call that shows a picture (its thread that draws waits
//   there, and a game's other threads wait for that one), and the menu is shown full screen through the game's own window, with
//   textures of that window taken in turn. The game sees nothing of the buttons pressed meanwhile: it isn't running.
// - The frame rate (the menu): the game's frames shown as soon as they are ready (present interval 0), at most 120 a second.
// game.cfg overlay=off leaves all of this out (and the memory it takes).
int nx2_fps_view, nx2_overlay = 1;
extern u64 nx2_hid_shmem;  // (svc.c: the game's controllers' shared memory, as its SDK maps it)
// The frame rate (the menu, or game.cfg framerate=unlocked/120): 0 the game's own; 1 unlocked (present interval 0, at most 120
// a second); 2 the same, and the game told of a 120 Hz screen (below: its waits for the display's vsync come twice as often).
int fps_unlock;
static int game_interval = 1;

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
static u64 set_interval(u64 window, u64 interval, u64 c, u64 d) {  // (the game's own figure, kept; 0 while the frame rate is unlocked)
    game_interval = (int)interval;
    return real_set_interval(window, fps_unlock ? 0 : interval, c, d, 0, 0);
}
// The crop each window was given by the game (nvnWindowGetCrop told the whole texture in handheld, where a game showed 1280x720 of
// its 1920x1080: the menu was seen cut and the counter not at all, 2026-12-12)
static struct {
    u64 window;
    s32 r[4];
} crops[4];
int nx2_mode_forced;  // 0 the console's own, 1 handheld, 2 docked
static s32 layer_crop[4];  // (the game's own layer crop, x y w h: 0 0 0 0 none seen)
static u64 set_crop(u64 window, u64 x, u64 y, u64 w, u64 h, u64 f) {
    u32 k = 0;
    while (k < 4 && crops[k].window && crops[k].window != window) k++;
    if (k < 4) {
        const s32 r[4] = {(s32)x, (s32)y, (s32)w, (s32)h};
        static u32 says;
        if (memcmp(crops[k].r, r, sizeof r) && says++ < 24) nx2_log("[overlay] the game crops its window %x to %ux%u from %u,%u\n", window, w, h, x, y);
        crops[k].window = window, memcpy(crops[k].r, r, sizeof r);
    }
    return real_set_crop(window, x, y, w, h, f);
}
static void fps_window_made(u64 window, u64 builder) {
    for (u32 k = 0; k < fps_wins_count; k++)
        if (fps_wins[k].builder == builder) fps_wins[k].window = window;
}

// The pool: lists of commands (two halves, used in turn), the counter's image, the menu's image (as big as a 1080p screen).
enum { FPS_W = 152, FPS_H = 36, FPS_SCALE = 4, OV_HALF = 64 << 10, OV_FPS_AT = 128 << 10, OV_MENU_AT = 256 << 10, FPS_CTRL = 16 << 10 };
enum { MENU_MAX_W = 1920, MENU_MAX_H = 1080, OV_RECORDS = 48 };
_Static_assert(OV_MENU_AT + MENU_MAX_W * MENU_MAX_H * 4 <= NX2_OVERLAY_POOL, "the overlay's pool");
static const u8 glyphs[13][7] = {  // 0-9, F, P, S: five columns, top row first
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}};
typedef u64 (*Fn8)(u64, u64, u64, u64, u64, u64, u64, u64);
static struct {
    int state;  // 0 not yet, 1 ready, -1 given up
    u8 pool[512] __attribute__((aligned(16)));
    u8 builder[512] __attribute__((aligned(16)));
    u8 cmd[512] __attribute__((aligned(16)));
    u8 sync[512] __attribute__((aligned(16)));
    int sync_made;
    u8 *storage;
    u64 gpu;  // the pool's address for the graphics processor
    u8 control[2][FPS_CTRL] __attribute__((aligned(16)));
    u32 half, used;  // (the half of the command memory being filled, and how many lists were made in it)
    u64 handle[4][8];
    s32 at[4][8][2];  // (where each texture's list puts the counter)
    FnN copy, begin, end, submit, height, width, crop, cb_cmd, cb_ctrl, acquire, sync_init, sync_wait, interval;
    u32 shown_figure, last_figure;
    u64 since, frames, held_since, last_present;
    int interval_now, want_menu;
    int asked_120;     // (the display service told 120 Hz is welcome: -1 never told)
    int vrr_sent;      // (the variable refresh told to the display service: 0 nothing told, as nx2_vrr)
    u64 recheck_at;    // (when the screen's refresh rate is asked again, after a wish: 0 none)
} fps = {.interval_now = -1, .asked_120 = -1};
int nx2_vrr;  // variable refresh: 0 as the game's compat code left it, 1 on, 2 off
#ifdef __SWITCH2__
extern u32 nx2_vi2_session;
extern u64 nx2_vi2_compat_allowed;
extern int nx2_vi2_compat_said;
u32 nx2_vi2_set(u64 allowed, u64 mask, u32 *hz, int *vrr);
u32 nx2_vi2_refresh(int *vrr);
#endif
static u32 screen_hz;  // (the screen's refresh rate as the display service last said it: 0 not known)

static void fps_draw(u32 figure) {
    u32 *px = (u32 *)(fps.storage + OV_FPS_AT);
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
#define STEP(what) (nx2_log("[overlay] %s\n", what), nx2_log_flush())  // (said and written before a first step: to find one that ends the game)
static void fps_setup(void) {
    void *dev = fps_device;
    nx2_log("[overlay] made at the first picture: the device %p\n", (u64)dev), nx2_log_flush();
    if (!dev || !real_get) return;
#define PROC(n) ((FnN)real_get(dev, n))
    const FnN pb_defaults = PROC("nvnMemoryPoolBuilderSetDefaults"), pb_device = PROC("nvnMemoryPoolBuilderSetDevice"),
              pb_storage = PROC("nvnMemoryPoolBuilderSetStorage"), pb_flags = PROC("nvnMemoryPoolBuilderSetFlags"),
              pool_init = PROC("nvnMemoryPoolInitialize"), pool_addr = PROC("nvnMemoryPoolGetBufferAddress"),
              cb_init = PROC("nvnCommandBufferInitialize");
    fps.cb_cmd = PROC("nvnCommandBufferAddCommandMemory"), fps.cb_ctrl = PROC("nvnCommandBufferAddControlMemory");
    fps.copy = PROC("nvnCommandBufferCopyBufferToTexture"), fps.begin = PROC("nvnCommandBufferBeginRecording");
    fps.height = PROC("nvnTextureGetHeight"), fps.width = PROC("nvnTextureGetWidth"), fps.crop = PROC("nvnWindowGetCrop");
    fps.end = PROC("nvnCommandBufferEndRecording"), fps.submit = PROC("nvnQueueSubmitCommands");
    fps.acquire = PROC("nvnWindowAcquireTexture"), fps.sync_init = PROC("nvnSyncInitialize"), fps.sync_wait = PROC("nvnSyncWait");
    fps.interval = real_set_interval ? real_set_interval : PROC("nvnWindowSetPresentInterval");
#undef PROC
    fps.state = -1;
    if (!pb_defaults || !pb_device || !pb_storage || !pb_flags || !pool_init || !pool_addr || !cb_init || !fps.cb_cmd || !fps.cb_ctrl || !fps.copy ||
        !fps.begin || !fps.end || !fps.submit || !fps.height || !fps.width) {
        nx2_log("[overlay] the game's driver lacks a function the overlay needs: no overlay\n");
        return;
    }
    // (taken when the game was opened, on the loader's thread: nothing of the C library on a game's thread, whose thread-local
    // data is its SDK's; aligned_alloc here ended the game at its first picture, 2026-12-12)
    extern u8 *nx2_fps_storage;
    fps.storage = nx2_fps_storage;
    if (!fps.storage) {
        nx2_log("[overlay] no memory for the overlay's pool\n");
        return;
    }
    memset(fps.storage, 0, OV_MENU_AT);
    STEP("the pool");
    pb_defaults((u64)fps.builder, 0, 0, 0, 0, 0);
    pb_device((u64)fps.builder, (u64)dev, 0, 0, 0, 0);
    pb_storage((u64)fps.builder, (u64)fps.storage, NX2_OVERLAY_POOL, 0, 0, 0);
    pb_flags((u64)fps.builder, 0x2 | 0x20, 0, 0, 0, 0);  // (the processor's writes uncached, the graphics processor's reads cached)
    if (!(pool_init((u64)fps.pool, (u64)fps.builder, 0, 0, 0, 0) & 0xFF)) {
        nx2_log("[overlay] the overlay's pool of memory couldn't be made\n");
        return;
    }
    fps.gpu = pool_addr((u64)fps.pool, 0, 0, 0, 0, 0);
    STEP("the list of commands");
    if (!(cb_init((u64)fps.cmd, (u64)dev, 0, 0, 0, 0) & 0xFF)) {
        nx2_log("[overlay] the overlay's list of commands couldn't be made\n");
        return;
    }
    fps.cb_cmd((u64)fps.cmd, (u64)fps.pool, 0, OV_HALF, 0, 0);
    fps.cb_ctrl((u64)fps.cmd, (u64)fps.control[0], FPS_CTRL, 0, 0, 0);
    fps_draw(0);
    fps.state = 1;
    nx2_log("[overlay] ready (the pool at %x): Plus and Minus held two seconds open its menu%s\n", fps.gpu,
            nx2_fps_view ? "; the pictures a second are shown (game.cfg: fps=on)" : "");
}

// A list of commands that copies an image of the pool into a texture. The command memory's halves are used in turn: a half is
// given again only after the other has had its lists, long after the graphics processor is done with them.
static u64 ov_record(u64 tex, const s32 *region, u64 offset) {
    if (fps.used >= OV_RECORDS) {
        fps.half ^= 1, fps.used = 0;
        fps.cb_cmd((u64)fps.cmd, (u64)fps.pool, fps.half * OV_HALF, OV_HALF, 0, 0);
        fps.cb_ctrl((u64)fps.cmd, (u64)fps.control[fps.half], FPS_CTRL, 0, 0, 0);
        memset(fps.handle, 0, sizeof fps.handle);
    }
    fps.used++;
    fps.begin((u64)fps.cmd, 0, 0, 0, 0, 0);
    fps.copy((u64)fps.cmd, fps.gpu + offset, tex, 0, (u64)region, 0);
    return fps.end((u64)fps.cmd, 0, 0, 0, 0, 0);
}

// What the screen shows of a window's texture: its crop, or all of it. (A texture's first row is the screen's bottom.)
static void ov_visible(u64 window, u64 tex, s32 v[4]) {
    const s32 tw = (s32)fps.width(tex, 0, 0, 0, 0, 0), th = (s32)fps.height(tex, 0, 0, 0, 0, 0);
    s32 r[4] = {0, 0, 0, 0};
    u32 k = 0;
    while (k < 4 && crops[k].window != window) k++;
    if (k < 4) memcpy(r, crops[k].r, sizeof r);  // (what the game set)
    else if (fps.crop) fps.crop(window, (u64)r, 0, 0, 0, 0);
    const int whole = r[2] <= 0 || r[3] <= 0 || r[0] < 0 || r[1] < 0 || r[0] + r[2] > tw || r[1] + r[3] > th;
    v[0] = whole ? 0 : r[0], v[1] = whole ? 0 : r[1], v[2] = whole ? tw : r[2], v[3] = whole ? th : r[3];
    // (a Switch game under compat, in handheld, with no crop of its own seen: it draws the Switch's handheld 1280x720 at the bottom
    // left of a 1920x1080 texture, and that is what the screen shows; nvnWindowGetCrop told the whole texture, 2026-12-12)
    // (the game's own nn::vi::SetLayerCrop first, when it set one inside the texture: it follows the mode the game was told)
    extern int nx2_compat, nx2_handheld;
    const s32 *lc = layer_crop;
    const int layer = k == 4 && lc[2] > 0 && lc[3] > 0 && lc[0] >= 0 && lc[1] >= 0 && lc[0] + lc[2] <= tw && lc[1] + lc[3] <= th;
    if (layer) memcpy(v, lc, sizeof layer_crop);
    const int handheld = nx2_mode_forced ? nx2_mode_forced == 1 : nx2_handheld == 1;
    if (!layer && k == 4 && nx2_compat && handheld && v[0] == 0 && v[1] == 0 && v[2] == 1920 && v[3] == 1080) v[2] = 1280, v[3] = 720;
    static s32 said[4], says;
    if (memcmp(said, v, sizeof said) && says < 40) {
        says++, memcpy(said, v, sizeof said);
        nx2_log("[overlay] the screen shows %ux%u of the texture (%ux%u) from %u,%u%s\n", (u64)v[2], (u64)v[3], (u64)tw, (u64)th, (u64)v[0],
                (u64)v[1], whole ? "" : k < 4 ? " (the crop the game set)" : " (the window's crop)");
    }
}

// The game's controllers, read from its own shared memory with hid (read only): the buttons of every controller connected.
static u64 ov_buttons(void) {
    const u64 at = __atomic_load_n(&nx2_hid_shmem, __ATOMIC_RELAXED);
    if (!at) return 0;
    const HidSharedMemory *m = (const HidSharedMemory *)at;
    u64 b = 0;
    for (int i = 0; i < 10; i++) {
        const HidNpadInternalState *s = &m->npad.entries[i].internal_state;
        const HidNpadCommonLifo *l[3] = {&s->full_key_lifo, &s->handheld_lifo, &s->joy_dual_lifo};
        for (int j = 0; j < 3; j++) {
            const u64 tail = l[j]->header.tail;
            if (!l[j]->header.count || tail >= 17) continue;
            const HidNpadCommonState *st = &l[j]->storage[tail].state;
            if (st->attributes & HidNpadAttribute_IsConnected) b |= st->buttons;
        }
    }
    static int said;
    if (b && !said++) nx2_log("[overlay] the controllers are read (buttons %x)\n", b);
    return b;
}

// ---- the menu, drawn by the processor into the pool: the look of the console's settings (dark), in 720ths of the screen's height
extern const u8 nx2_font[];  // tools/font.py's atlas (font.s): 24x36 cells, 16 a row, from character 32
typedef struct {
    u32 *px;
    s32 w, h;
    float s;  // pixels for one 720th of the height
} Canvas;
#define RGB(r, g, b) (0xFF000000u | (u32)(b) << 16 | (u32)(g) << 8 | (u32)(r))
static const u32 C_BACK = RGB(45, 45, 45), C_ROW = RGB(52, 52, 52), C_LINE = RGB(78, 78, 78), C_HEAD = RGB(105, 105, 105), C_TEXT = RGB(255, 255, 255),
                 C_DIM = RGB(170, 170, 170), C_ACCENT = RGB(0, 200, 230);
static u32 mix(u32 a, u32 b, u32 t) {  // (a toward b by t of 255)
    u32 o = 0xFF000000u;
    for (int sh = 0; sh < 24; sh += 8) o |= ((((a >> sh) & 255) * (255 - t) + ((b >> sh) & 255) * t) / 255) << sh;
    return o;
}
static void fill(Canvas *c, float x, float y, float w, float h, u32 col) {
    s32 x0 = (s32)(x * c->s + 0.5f), y0 = (s32)(y * c->s + 0.5f), x1 = (s32)((x + w) * c->s + 0.5f), y1 = (s32)((y + h) * c->s + 0.5f);
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    for (s32 y = y0; y < y1; y++) {
        u32 *row = c->px + (u64)(c->h - 1 - y) * c->w;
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
        if (ch < 224) w += nx2_font[8 + ch] * size / 36.0f;
    }
    return w;
}
// text with its top at y, `size` the character cell's height, over `under` (a known colour: nothing is read back)
static void text(Canvas *c, float x, float y, float size, const char *s, u32 col, u32 under) {
    const u16 aw = 384;
    const u8 *atlas = nx2_font + 8 + 224;
    const float k = size / 36.0f * c->s;  // (pixels for one of the atlas's)
    float px = x * c->s;
    const s32 py = (s32)(y * c->s);
    const s32 gw = (s32)(24 * k + 1), gh = (s32)(36 * k + 1);
    for (; *s; s++) {
        const u32 ch = (u8)*s < 32 ? 0 : (u8)*s - 32;
        if (ch >= 224) continue;
        const u32 cx = ch % 16 * 24, cy = ch / 16 * 36;
        for (s32 dy = 0; dy < gh; dy++) {
            const s32 Y = py + dy;
            if (Y < 0 || Y >= c->h) continue;
            const float v = dy / k - 0.5f;
            const s32 v0 = (s32)(v < 0 ? -1 : v);
            const float fv = v - v0;
            u32 *row = c->px + (u64)(c->h - 1 - Y) * c->w;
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
                if (a >= 4) row[X] = mix(under, col, a > 255 ? 255 : (u32)a);
            }
        }
        px += nx2_font[8 + ch] * k;
    }
}
static void disc(Canvas *c, float cx, float cy, float r, u32 col, u32 under) {
    const float X = cx * c->s, Y = cy * c->s, R = r * c->s;
    for (s32 y = (s32)(Y - R - 1); y <= (s32)(Y + R + 1); y++) {
        if (y < 0 || y >= c->h) continue;
        u32 *row = c->px + (u64)(c->h - 1 - y) * c->w;
        for (s32 x = (s32)(X - R - 1); x <= (s32)(X + R + 1); x++) {
            if (x < 0 || x >= c->w) continue;
            const float dx = x + 0.5f - X, dy = y + 0.5f - Y;
            float d2 = dx * dx + dy * dy, e = R + 0.5f;
            if (d2 >= e * e) continue;
            // (a pixel's coverage at the edge, roughly)
            float over = R + 0.5f - __builtin_sqrtf(d2);
            row[x] = over >= 1 ? col : mix(under, col, (u32)(over * 255));
        }
    }
}
static void button(Canvas *c, float right, float y, const char *letter, const char *label) {  // a hint at the bottom: a round button and its word
    const float lw = text_w(label, 26);
    text(c, right - lw, y, 26, label, C_TEXT, C_BACK);
    const float cx = right - lw - 22;
    disc(c, cx, y + 16, 15, C_TEXT, C_BACK);
    text(c, cx - text_w(letter, 22) / 2, y + 4, 22, letter, C_BACK, C_TEXT);
}

enum { MENU_ROWS = 5 };
static void mode_chosen(void);
static struct {
    Canvas c;
    int sel;
    float rows_x, rows_w, row_y0, row_h;
} menu;
static void menu_rows_border(u64 now) {  // the chosen row's outline, which glows slowly as on the console
    Canvas *c = &menu.c;
    const u64 period = armGetSystemTickFreq() * 6 / 5, p = now % period;
    const u32 t = (u32)(p < period / 2 ? p * 510 / period : (period - p) * 510 / period);
    const u32 col = mix(RGB(0, 170, 215), RGB(120, 240, 250), t > 255 ? 255 : t);
    frame(c, menu.rows_x, menu.row_y0 + menu.sel * menu.row_h, menu.rows_w, menu.row_h, 4, col);
}
static void menu_draw(void) {
    Canvas *c = &menu.c;
    const float W = c->w / c->s, H = 720;
    fill(c, 0, 0, W, H, C_BACK);
    // the heading
    text(c, 64, 28, 32, "Game settings", C_TEXT, C_BACK);
    const float tw = text_w("nx2-flow loader", 22);
    text(c, W - 64 - tw, 36, 22, "nx2-flow loader", C_DIM, C_BACK);
    fill(c, 30, 88, W - 60, 1.5f, C_HEAD);
    // the list at the left (one section: this one)
    fill(c, 52, 122, 4, 40, C_ACCENT);
    text(c, 72, 124, 28, "Display", C_ACCENT, C_BACK);
    // the section's rows
    menu.rows_x = 420, menu.rows_w = W - 420 - 64, menu.row_y0 = 112, menu.row_h = 68;
    const char *labels[MENU_ROWS] = {"Frame-rate counter", "Frame rate", "Console mode", "Variable refresh (VRR)", "Back to the game"};
    static const char *const rates[3] = {"Game's own", "Unlocked", "120 (experimental)"};
    static const char *const modes[3] = {"The console's", "Handheld", "Docked"};
    static const char *const vrrs[3] = {"Unchanged", "On", "Off"};
    const char *values[MENU_ROWS] = {nx2_fps_view ? "On" : "Off", rates[fps_unlock % 3], modes[nx2_mode_forced % 3], vrrs[nx2_vrr % 3], ""};
    for (int k = 0; k < MENU_ROWS; k++) {
        const float y = menu.row_y0 + k * menu.row_h;
        const u32 back = k == menu.sel ? C_ROW : C_BACK;
        fill(c, menu.rows_x, y, menu.rows_w, menu.row_h, back);
        if (k == 0) fill(c, menu.rows_x, y, menu.rows_w, 1, C_LINE);
        fill(c, menu.rows_x, y + menu.row_h - 1, menu.rows_w, 1, C_LINE);
        text(c, menu.rows_x + 24, y + 16, 28, labels[k], C_TEXT, back);
        if (*values[k]) text(c, menu.rows_x + menu.rows_w - 24 - text_w(values[k], 28), y + 16, 28, values[k], C_ACCENT, back);
    }
    // what the chosen row does
    static const char *const about[MENU_ROWS][2] = {
        {"Shows how many pictures a second the game shows,", "at the top left of the screen."},
        {"Unlocked: pictures shown when ready (120 at most). 120: the screen", "is asked for 120 Hz. Experimental: a game may run too fast."},
        {"What the game is told: handheld uses its handheld picture size,", "docked its docked size (sharper on the handheld screen)."},
        {"Lets the screen follow the game's frame rate when it drops.", "The handheld screen has it; most TVs don't. Unchanged: as set."},
        {"Closes this menu. Hold + and - for two seconds", "to open it again."}};
    const float ay = menu.row_y0 + MENU_ROWS * menu.row_h + 26;
    text(c, menu.rows_x + 8, ay, 24, about[menu.sel][0], C_DIM, C_BACK);
    text(c, menu.rows_x + 8, ay + 32, 24, about[menu.sel][1], C_DIM, C_BACK);
    // the bottom: what was measured before the menu opened, and the buttons
    fill(c, 30, H - 72, W - 60, 1.5f, C_HEAD);
    char now[48] = "Before this menu: ";  // (no snprintf: the C library, on a game's thread)
    char *e = now + strlen(now);
    u32 f = fps.last_figure > 999 ? 999 : fps.last_figure;
    if (f >= 100) *e++ = (char)('0' + f / 100);
    if (f >= 10) *e++ = (char)('0' + f / 10 % 10);
    *e++ = (char)('0' + f % 10);
    memcpy(e, " fps", 5);
    text(c, 64, H - 52, 24, now, C_DIM, C_BACK);
    button(c, W - 64, H - 52, "B", "Back");
    button(c, W - 64 - text_w("Back", 26) - 70, H - 52, "A", "OK");
    menu_rows_border(armGetSystemTick());
}

// The menu, run on the game's thread that shows pictures, just after it showed one: the game waits here until the menu is closed.
static void menu_run(u64 queue, u64 window, u64 last, Fn4 present) {
    if (fps.state != 1 || !fps.acquire || !fps.sync_init || !fps.sync_wait) {
        nx2_log("[overlay] the menu can't be shown: the game's driver lacks a function it needs\n");
        return;
    }
    u32 w = 0;
    while (w < fps_wins_count && fps_wins[w].window != window) w++;
    if (w == fps_wins_count || last >= fps_wins[w].count) return;
    if (!fps.sync_made) {
        STEP("the menu's sync");
        if (!(fps.sync_init((u64)fps.sync, (u64)fps_device, 0, 0, 0, 0) & 0xFF)) {
            nx2_log("[overlay] the menu's sync couldn't be made\n");
            return;
        }
        fps.sync_made = 1;
    }
    s32 v[4];
    ov_visible(window, fps_wins[w].tex[last], v);
    menu.c.w = v[2] < MENU_MAX_W ? v[2] : MENU_MAX_W, menu.c.h = v[3] < MENU_MAX_H ? v[3] : MENU_MAX_H;
    menu.c.px = (u32 *)(fps.storage + OV_MENU_AT), menu.c.s = menu.c.h / 720.0f;
    const s32 region[6] = {v[0] + (v[2] - menu.c.w) / 2, v[1] + (v[3] - menu.c.h) / 2, 0, menu.c.w, menu.c.h, 1};
    menu.sel = 0;
    menu_draw();
    nx2_log("[overlay] the menu is open (%ux%u); the game waits\n", (u64)menu.c.w, (u64)menu.c.h), nx2_log_flush();
    const u64 PLUS = HidNpadButton_Plus, MINUS = HidNpadButton_Minus, A = HidNpadButton_A, B = HidNpadButton_B;
    const u64 UP = HidNpadButton_AnyUp, DOWN = HidNpadButton_AnyDown, LEFT = HidNpadButton_AnyLeft, RIGHT = HidNpadButton_AnyRight;
    const u64 ALL = PLUS | MINUS | A | B | UP | DOWN | LEFT | RIGHT | HidNpadButton_X | HidNpadButton_Y;
    u64 prev = ov_buttons();
    int opening = 1, closing = 0, shown = 0;
    for (u32 n = 0; n < 60u * 60 * 30; n++) {  // (half an hour at most)
        const u64 b = ov_buttons(), pressed = b & ~prev;
        prev = b;
        if (opening) opening = (b & (PLUS | MINUS)) != 0;  // (the buttons that opened it, let go first)
        else if (closing) {
            if (!(b & ALL)) break;  // (and the ones that closed it: the game sees none of them)
        } else if (pressed) {
            int changed = 1;
            if (pressed & UP) menu.sel = (menu.sel + MENU_ROWS - 1) % MENU_ROWS;
            else if (pressed & DOWN) menu.sel = (menu.sel + 1) % MENU_ROWS;
            else if (pressed & (B | PLUS)) closing = 1, changed = 0;
            else if (pressed & (A | LEFT | RIGHT)) {
                if (menu.sel == 0) nx2_fps_view = !nx2_fps_view;
                else if (menu.sel == 1) fps_unlock = (fps_unlock + ((pressed & LEFT) ? 2 : 1)) % 3;
                else if (menu.sel == 2) nx2_mode_forced = (nx2_mode_forced + ((pressed & LEFT) ? 2 : 1)) % 3, mode_chosen();
                else if (menu.sel == 3) nx2_vrr = (nx2_vrr + ((pressed & LEFT) ? 2 : 1)) % 3;
                else if (pressed & A) closing = 1;
            } else changed = 0;
            if (changed) menu_draw();
            if (changed)
                nx2_log("[overlay] menu: row %u; counter %s, frame rate %s, console mode %s, variable refresh %s\n", (u64)menu.sel,
                        nx2_fps_view ? "on" : "off", fps_unlock == 2 ? "120 (the screen asked for 120 Hz)" : fps_unlock ? "unlocked" : "the game's own",
                        nx2_mode_forced == 2 ? "docked" : nx2_mode_forced == 1 ? "handheld" : "the console's", nx2_vrr == 1 ? "on" : nx2_vrr == 2 ? "off" : "unchanged");
        }
        menu_rows_border(armGetSystemTick());
        // a texture of the window, the menu copied into it, shown
        int idx = -1;
        if (!shown) STEP("the menu: a texture taken");
        const u32 got = (u32)fps.acquire(window, (u64)fps.sync, (u64)&idx, 0, 0, 0);
        if (got != 0 || idx < 0 || (u32)idx >= fps_wins[w].count) {
            nx2_log("[overlay] the window gave no texture (%x, %d): the menu is closed\n", (u64)got, idx);
            break;
        }
        const u32 waited = (u32)fps.sync_wait((u64)fps.sync, 500000000ull, 0, 0, 0, 0);  // (until it is free: once a picture of the screen's)
        if (waited >= 2) nx2_log("[overlay] the texture taken for the menu wasn't free in half a second (%u)\n", (u64)waited);
        const u64 h = ov_record(fps_wins[w].tex[idx], region, OV_MENU_AT);
        if (h) fps.submit(queue, 1, (u64)&h, 0, 0, 0);
        present(queue, window, (u64)idx, 0);
        if (!shown++) STEP("the menu: shown");
        if (waited >= 2) break;
    }
    fps.since = 0, fps.frames = 0;  // (the time in the menu isn't the game's)
    nx2_log("[overlay] the menu is closed; the game goes on\n"), nx2_log_flush();
}

static void fps_present(u64 queue, u64 window, u64 index) {
    if (!fps.state) fps_setup();
    if (fps.state != 1 || index >= 8) return;
    const u64 now = armGetSystemTick(), freq = armGetSystemTickFreq();
    // the menu: Plus and Minus held two seconds
    const u64 b = ov_buttons(), both = HidNpadButton_Plus | HidNpadButton_Minus;
    if ((b & both) == both) {
        if (!fps.held_since) fps.held_since = now;
        else if (now - fps.held_since >= freq * 2) fps.want_menu = 1, fps.held_since = 0;
    } else fps.held_since = 0;
    // the frame rate: the game's own present interval, or 0 (at most 120 a second, paced here)
    if (fps.interval && fps.interval_now != (fps_unlock != 0)) {
        fps.interval(window, fps_unlock ? 0 : (u64)game_interval, 0, 0, 0, 0);
        nx2_log("[overlay] the present interval: %u%s\n", (u64)(fps_unlock ? 0 : game_interval), fps_unlock ? " (up to 120 fps)" : " (the game's own)");
        fps.interval_now = fps_unlock != 0;
    }
#ifdef __SWITCH2__
    // "120 (experimental)": the display service asked for 120 Hz as a Switch 2 game asks (svc.c), withdrawn with another mode. The
    // screen changes where the system and the screen allow it (the handheld screen); a TV at 60 Hz stays so.
    if (nx2_vi2_session && fps.asked_120 != (fps_unlock == 2) && (fps_unlock == 2 || fps.asked_120 == 1)) {
        u32 hz;
        int vrr;
        const u32 rc = nx2_vi2_set(fps_unlock == 2 ? 2 : nx2_vi2_compat_allowed, 2, &hz, &vrr);
        fps.asked_120 = fps_unlock == 2;
        screen_hz = hz;
        nx2_log("[overlay] the display service %s 120 Hz: result %x; the screen now: %u Hz%s\n", fps.asked_120 ? "asked for" : "told no more of",
                (u64)rc, (u64)hz, vrr ? ", variable refresh" : "");
        fps.recheck_at = now + freq;
    }
    // Variable refresh (the handheld screen has it; a TV at 60 Hz doesn't): allowed or not as a Switch 2 game says it, rate bit 63.
    // ("Unchanged" after a choice, where nnCompat never said its own: nothing to give back; it stays until the game starts again)
    if (nx2_vi2_session && fps.vrr_sent != nx2_vrr && !nx2_vrr && !nx2_vi2_compat_said) fps.vrr_sent = 0;
    if (nx2_vi2_session && fps.vrr_sent != nx2_vrr) {
        const u64 VRR = 1ull << 63;
        u32 hz;
        int vrr;
        const u32 rc = nx2_vi2_set(nx2_vrr == 1 ? VRR : nx2_vrr == 2 ? 0 : nx2_vi2_compat_allowed, VRR, &hz, &vrr);
        fps.vrr_sent = nx2_vrr;
        screen_hz = hz;
        nx2_log("[overlay] variable refresh %s: result %x; the screen now: %u Hz%s\n",
                nx2_vrr == 1 ? "allowed" : nx2_vrr == 2 ? "not allowed" : "as the compat code left it", (u64)rc, (u64)hz, vrr ? ", variable refresh" : "");
        fps.recheck_at = now + freq;
    }
    if (fps.recheck_at && now >= fps.recheck_at) {
        int vrr;
        screen_hz = nx2_vi2_refresh(&vrr);
        fps.recheck_at = 0;
        nx2_log("[overlay] a second later, the screen: %u Hz%s\n", (u64)screen_hz, vrr ? ", variable refresh" : "");
    }
#endif
    if (fps_unlock && fps.last_present) {
        const u64 least = freq / 120, since = now - fps.last_present;
        if (since < least) svcSleepThread((s64)armTicksToNs(least - since));
    }
    fps.last_present = armGetSystemTick();
    // the pictures a second
    fps.frames++;
    if (!fps.since) fps.since = now;
    const u64 ticks = now - fps.since;
    if (ticks >= freq / 2) {
        const u32 figure = (u32)((fps.frames * freq + ticks / 2) / ticks);
        fps.last_figure = figure;
        if (nx2_fps_view && figure != fps.shown_figure) fps_draw(figure);
        fps.frames = 0, fps.since = now;
    }
    if (!nx2_fps_view) return;
    u32 w = 0;
    while (w < fps_wins_count && fps_wins[w].window != window) w++;
    if (w == fps_wins_count || index >= fps_wins[w].count) {
        static int said;
        if (!said++) nx2_log("[overlay] the window shown (%x) isn't one whose textures were seen: no counter on it\n", window);
        return;
    }
    s32 v[4];
    ov_visible(window, fps_wins[w].tex[index], v);
    const s32 x = v[0] + 16, y = v[3] > FPS_H + 32 ? v[1] + v[3] - 16 - FPS_H : v[1];
    if (!fps.handle[w][index] || fps.at[w][index][0] != x || fps.at[w][index][1] != y) {
        const s32 region[6] = {x, y, 0, FPS_W, FPS_H, 1};
        fps.handle[w][index] = ov_record(fps_wins[w].tex[index], region, OV_FPS_AT);
        fps.at[w][index][0] = x, fps.at[w][index][1] = y;
        if (!fps.handle[w][index]) return;
    }
    fps.submit(queue, 1, (u64)&fps.handle[w][index], 0, 0, 0);
}
static void fps_after_present(u64 queue, u64 window, u64 index, Fn4 present) {
    if (!fps.want_menu) return;
    fps.want_menu = 0;
    menu_run(queue, window, index, present);
}

// ---- 120 (experimental): the game told of a screen that refreshes 120 times a second. A game paces itself on the display's vsync
// event (a thread of one waits on it, counts, and wakes its loop of frames): of two waits on that event, one waits for the real
// vsync, the next comes back half a period after it. A game that counts its time in vsyncs runs too fast with this.
static void *vsync_events[4];
static u32 (*real_get_vsync)(void *, void *);
static void (*real_wait_event)(void *);
static u64 vsync_last[4], vsync_period[4];
static u8 vsync_half[4];
static u32 get_vsync_watched(void *event, void *display) {
    const u32 r = real_get_vsync(event, display);
    if (!r)
        for (int k = 0; k < 4; k++)
            if (!vsync_events[k] || vsync_events[k] == event) {
                vsync_events[k] = event;
                nx2_log("[overlay] the game's vsync event: %p (frame rate 120 makes it come twice as often)\n", event);
                break;
            }
    return r;
}
static void wait_event_watched(void *event) {
    int k = 0;
    if (fps_unlock == 2 && event)
        while (k < 4 && vsync_events[k] != event) k++;
    if (fps_unlock != 2 || !event || k == 4) {
        real_wait_event(event);
        return;
    }
    const u64 freq = armGetSystemTickFreq();
    if (vsync_half[k]) {  // (the made-up vsync, half a period after the real one)
        vsync_half[k] = 0;
        const u64 at = vsync_last[k] + vsync_period[k] / 2, now = armGetSystemTick();
        if (now < at) svcSleepThread((s64)armTicksToNs(at - now));
        return;
    }
    real_wait_event(event);
    const u64 now = armGetSystemTick(), since = now - vsync_last[k];
    vsync_period[k] = vsync_last[k] && since > freq / 240 && since < freq / 30 ? since : freq / 60;
    vsync_last[k] = now;
    // (a screen the display service put at 120 Hz has its own vsyncs that often: none made up then, or the game would be told 240)
    const int real_120 = screen_hz == 120 || (vsync_last[k] && vsync_period[k] < freq / 90);
    vsync_half[k] = !real_120;
    static int said, said_real;
    if (!real_120 && !said++) nx2_log("[overlay] frame rate 120: the vsync waits come twice as often\n");
    if (real_120 && !said_real++) nx2_log("[overlay] frame rate 120: the screen's own vsyncs come 120 times a second; none made up\n");
}

// ---- The console's mode, as the game is told: its own (the console's), handheld or docked. The game asks nn::oe::GetOperationMode
// and GetPerformanceMode, and learns of a change from the system's notification messages (30: the operation mode changed, 31: the
// performance mode), which a thread of it reads with TryPopNotificationMessage once WaitAny says the messages' event is signalled.
// A change made in the menu is two such messages made up here, and that thread woken: its WaitAny on that multiwait comes back every
// 100 ms to look. The game then picks its size again (its docked size on the handheld screen too) and sets its layer's crop.
static int (*real_op_mode)(void), (*real_perf_mode)(void);
static u8 (*real_try_pop)(u32 *);
static void *(*real_notif_event)(void);
static void (*real_holder_init)(void *, void *), (*real_link)(void *, void *);
static void *(*real_wait_any)(void *), *(*real_timed_wait_any)(void *, s64);
static void (*real_layer_crop)(void *, int, int, int, int);
static void *notif_event, *notif_holder, *notif_mw;
static u32 notif_pending;  // (bit 0: message 30 to give, bit 1: 31)
static int op_mode_watched(void) { return nx2_mode_forced ? nx2_mode_forced == 2 : real_op_mode(); }
static int perf_mode_watched(void) { return nx2_mode_forced ? nx2_mode_forced == 2 : real_perf_mode(); }
static u8 try_pop_watched(u32 *message) {
    const u32 p = __atomic_load_n(&notif_pending, __ATOMIC_ACQUIRE);
    for (u32 bit = 0; bit < 2; bit++)
        if (p & (1u << bit)) {
            __atomic_fetch_and(&notif_pending, ~(1u << bit), __ATOMIC_ACQ_REL);
            *message = 30 + bit;
            return 1;
        }
    return real_try_pop(message);
}
static void *notif_event_watched(void) {
    void *e = real_notif_event();
    notif_event = e;
    return e;
}
static void holder_init_watched(void *holder, void *event) {
    real_holder_init(holder, event);
    if (event && event == notif_event) notif_holder = holder;
}
static void link_watched(void *mw, void *holder) {
    real_link(mw, holder);
    if (holder && holder == notif_holder && mw != notif_mw) {  // (linked anew on every wait: said once)
        notif_mw = mw;
        nx2_log("[overlay] the game's thread for the system's messages waits on %p: a console mode chosen in the menu reaches it\n", mw);
    }
}
static void *wait_any_watched(void *mw) {
    if (!mw || mw != notif_mw || !real_timed_wait_any) return real_wait_any(mw);
    for (;;) {
        if (__atomic_load_n(&notif_pending, __ATOMIC_ACQUIRE)) return notif_holder;
        void *got = real_timed_wait_any(mw, 100000000ll);
        if (got) return got;
    }
}
static void layer_crop_watched(void *layer, int x, int y, int w, int h) {
    real_layer_crop(layer, x, y, w, h);
    layer_crop[0] = x, layer_crop[1] = y, layer_crop[2] = w, layer_crop[3] = h;
    nx2_log("[overlay] the game crops its layer: %d,%d %dx%d\n", (s64)x, (s64)y, (s64)w, (s64)h);
}
// (the menu's row changed: the game told, if it can be)
static void mode_chosen(void) {
    if (!real_op_mode || !notif_mw) {
        nx2_log("[overlay] console mode: the game's thread for the system's messages wasn't seen; the game learns of it when it next asks\n");
        return;
    }
    __atomic_fetch_or(&notif_pending, 3u, __ATOMIC_ACQ_REL);
}

// (gl2.c asks, for a game whose graphics are its own SDK's)
void *nx2_nvn_watch(const char *name) {
#define WATCH(sym, real, mine)                         \
    if (nx2_overlay && !strcmp(name, sym)) {           \
        *(void **)&real = nx2_symbol(name);            \
        return real ? (void *)mine : NULL;             \
    }
    WATCH("_ZN2nn2oe16GetOperationModeEv", real_op_mode, op_mode_watched)
    WATCH("_ZN2nn2oe18GetPerformanceModeEv", real_perf_mode, perf_mode_watched)
    WATCH("_ZN2nn2oe25TryPopNotificationMessageEPj", real_try_pop, try_pop_watched)
    WATCH("_ZN2nn2oe27GetNotificationMessageEventEv", real_notif_event, notif_event_watched)
    WATCH("_ZN2nn2os25InitializeMultiWaitHolderEPNS0_19MultiWaitHolderTypeEPNS0_15SystemEventTypeE", real_holder_init, holder_init_watched)
    WATCH("_ZN2nn2os19LinkMultiWaitHolderEPNS0_13MultiWaitTypeEPNS0_19MultiWaitHolderTypeE", real_link, link_watched)
    WATCH("_ZN2nn2vi12SetLayerCropEPNS0_5LayerEiiii", real_layer_crop, layer_crop_watched)
    if (nx2_overlay && !strcmp(name, "_ZN2nn2os7WaitAnyEPNS0_13MultiWaitTypeE")) {
        *(void **)&real_wait_any = nx2_symbol(name);
        *(void **)&real_timed_wait_any = nx2_symbol("_ZN2nn2os12TimedWaitAnyEPNS0_13MultiWaitTypeENS_8TimeSpanE");
        return real_wait_any ? (void *)wait_any_watched : NULL;
    }
#undef WATCH
    if (nx2_overlay && !strcmp(name, "_ZN2nn2vi20GetDisplayVsyncEventEPNS_2os15SystemEventTypeEPNS0_7DisplayE")) {
        real_get_vsync = (u32 (*)(void *, void *))nx2_symbol(name);
        return real_get_vsync ? (void *)get_vsync_watched : NULL;
    }
    if (nx2_overlay && !strcmp(name, "_ZN2nn2os15WaitSystemEventEPNS0_15SystemEventTypeE")) {
        real_wait_event = (void (*)(void *))nx2_symbol(name);
        return real_wait_event ? (void *)wait_event_watched : NULL;
    }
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
