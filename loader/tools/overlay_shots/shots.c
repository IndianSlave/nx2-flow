// The overlay drawn on a computer, for the pictures of docs/wiki/Overlay.md: the menu's and the panel's drawing is runtime/nvnwatch.c's
// own (make.py takes it out into part.*.h); what they show is made up here. Writes <name>.raw: width, height, then 4 bytes a pixel
// (red, green, blue and, for the panel, how much of the pixel is text).
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

// ---- what that code asks of the rest of the loader
#include "part.patches.h"
#include "part.hhboost.h"
Nx2Patch nx2_patches[NX2_PATCHES];
volatile int nx2_patch_count, nx2_patches_dirty;
int nx2_compat = 1, nx2_compat_mb_want, nx2_compat_mb_was, nx2_handheld, nx2_hhboost, nx2_hhboost_state = HH_DOCKED;
int nx2_show, nx2_hud_mode, nx2_hud_back, nx2_panel = 1, nx2_hud_alpha = 100, nx2_fps_view = 1, nx2_boost, nx2_wide = 1, nx2_wide_ok = 1;
int nx2_vrr, nx2_mode_forced, nx2_fsr, nx2_limit, nx2_refresh;
int nx2_fps_force, nx2_res_force;
unsigned char *nx2_res_storage;
static struct { int native; } force;  // (nvnforce.h's: the game's own 3D, for the Experimental page)
static int screen_hz, screen_vrr, ov_top_first = 1, menu_open;
static s32 vis_w = 1920, vis_h = 1080;
static float hud_up = 1;
static void no_boost_call(int mode) { (void)mode; }
static void (*real_boost)(int) = no_boost_call;
static u64 armGetSystemTick(void) { return 4; }
static u64 armGetSystemTickFreq(void) { return 10; }
static int fsr_available(void) { return 1; }
static struct {
    int valid;
    u32 ncores, core[8], cpu, mhz, perf;
    int gpu;
    u32 gmem_used, gmem_most, ram_used, ram_most;
    int ram;
} meters;
static struct {
    u32 last_figure;
    int rb_ok, state;
} fps = {60, 1, 1};
static struct {
    s32 w, h;
} rres;
static struct {
    int on;
} fsr;
static struct {
    int shown;
} hud;
enum { BANDS = 16, HIST = 60, HUD_MAX_W = 464, HUD_MAX_H = 352 };
static u8 hist_fps[HIST], hist_cpu[HIST], hist_gpu[HIST];
static u32 hist_n, fps_target = 60;
__asm__(".section .rodata\n.global nx2_font\nnx2_font:\n.incbin \"font.bin\"\n.text\n");

#include "part.pixels.h"
#include "part.canvas.h"
enum { SHOW_CPU = 2, SHOW_GPU = 4, SHOW_RAM = 8, SHOW_RES = 16, SHOW_MODE = 32, SHOW_GRAPHS = 64 };
#include "part.items.h"
#include "part.cat.h"
static u32 fps_colour(u32 f) {
    const u32 r = f * 100 / fps_target;
    return r >= 90 ? RGB(90, 220, 120) : r >= 60 ? RGB(250, 205, 60) : RGB(250, 95, 85);
}
#include "part.menu.h"
static Canvas drawn;
#include "part.panel.h"

// ---- the pictures
static void save(const char *name, const Canvas *c) {
    char path[64];
    snprintf(path, sizeof path, "%s.raw", name);
    FILE *f = fopen(path, "wb");
    fwrite(&c->w, 4, 1, f), fwrite(&c->h, 4, 1, f);
    fwrite(c->px, 4, (size_t)c->w * c->h, f);
    fclose(f);
}
static void panel(const char *name, int mode, int show) {
    nx2_hud_mode = mode, nx2_show = show;
    hud_draw();
    save(name, &drawn);
    if (!nx2_hud_back) return;
    // (a box behind each line: how far down and to the right each one goes, for make.py)
    char path[64];
    snprintf(path, sizeof path, "%s.lines", name);
    FILE *f = fopen(path, "w");
    for (int k = 0; k < lines; k++)
        fprintf(f, "%d %d %d\n", (int)(line_y0[k] * drawn.s + 0.5f), k == lines - 1 ? drawn.h : (int)(line_y1[k] * drawn.s + 0.5f), (int)((line_r[k] + 12) * drawn.s + 0.5f));
    fclose(f);
}
static void page(const char *name, int which, int sel) {
    static u32 px[1280 * 720];
    menu.c = (Canvas){.px = px, .w = 1280, .h = 720, .s = 1};
    menu.page = which, menu.sel = sel, menu.top = 0;
    menu_draw();
    save(name, &menu.c);
}
static void patch(const char *folder, int applied, int want) {
    Nx2Patch *p = &nx2_patches[nx2_patch_count++];
    snprintf(p->folder, sizeof p->folder, "%s", folder);
    p->applied = (s8)applied, p->want = p->on = (s8)want;
}
#define METERS(...) memcpy(&meters, &(__typeof__(meters)){__VA_ARGS__}, sizeof meters)

int main(void) {
    const int full = SHOW_CPU | SHOW_GPU | SHOW_RAM | SHOW_RES | SHOW_MODE;
    patch("1440p", 0, 0), patch("1080p", 1, 1), patch("60fps", 1, 1), patch("No film grain", 0, 0);
    // Tin Robots Parade, docked: the panel's Full, then the menu's pages
    METERS(.valid = 1, .ncores = 6, .core = {58, 41, 33, 22, 18, 9}, .cpu = 30, .mhz = 989, .perf = 0x30001, .gpu = 72, .gmem_used = 70, .gmem_most = 96,
           .ram_used = 2867, .ram_most = 4976, .ram = 57);
    rres.w = 1440, rres.h = 810;
    panel("full", 2, full);
    nx2_hud_mode = 2, nx2_show = full;
    page("menu", PAGE_MAIN, 0);
    page("menu-panel", PAGE_PANEL, 1);
    nx2_patches[0].want = 1, nx2_patches[1].want = 0;
    page("menu-patches", PAGE_PATCHES, 0);
    panel("restart", 2, full);
    nx2_patches[0].want = 0, nx2_patches[1].want = 1;
    // Lantern Harbor, in handheld, with its last 30 seconds: a place that was heavy for it
    for (hist_n = 0; hist_n < HIST; hist_n++) {
        const int k = (int)hist_n, slow = k > 24 && k < 35 ? 5 - (k > 29 ? k - 29 : 29 - k) : 0, wave = k * 7 % 11 + k * 5 % 7;
        hist_fps[k] = (u8)(60 - slow * 5 - (k % 9 == 4)), hist_cpu[k] = (u8)(38 + wave + slow * 3), hist_gpu[k] = (u8)(62 + wave + slow * 4);
    }
    METERS(.valid = 1, .ncores = 6, .core = {64, 52, 47, 35, 21, 14}, .cpu = 38, .mhz = 1100, .perf = 0x30000, .gpu = 66, .gmem_used = 52, .gmem_most = 96,
           .ram_used = 1740, .ram_most = 4976, .ram = 34);
    rres.w = rres.h = 0, nx2_handheld = 1, vis_w = 1920, vis_h = 1080;
    panel("graphs", 3, full | SHOW_GRAPHS);
    // Paper Comet: all on one line, and a box behind each line
    METERS(.valid = 1, .ncores = 6, .core = {31, 24, 12, 8, 0, 0}, .cpu = 12, .mhz = 989, .perf = 0x30001, .gpu = 38, .gmem_used = 34, .gmem_most = 96,
           .ram_used = 1126, .ram_most = 4976, .ram = 22);
    nx2_handheld = 0;
    panel("compact", 1, SHOW_CPU | SHOW_GPU | SHOW_RAM);
    nx2_hud_back = 1;
    panel("lines", 4, SHOW_GPU | SHOW_RAM | SHOW_RES);
    return 0;
}
