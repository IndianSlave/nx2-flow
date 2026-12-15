// Tries runtime/pace.h on a computer, with a pretend screen and a pretend game: gcc -O1 -o pace_test tests/pace_test.c && ./pace_test
// (from loader/). A game draws for a while, waits here, and then for a free picture of three; the screen shows each for its interval,
// counted in sixtieths of a second or (were it so) in the screen's refreshes.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;
typedef uint64_t u64;
#include "../runtime/pace.h"

enum { FREQ = 31250000 };
static int wrong;
static void check(const char *what, double got, double least, double most) {
    const int ok = got >= least && got <= most;
    wrong += !ok;
    printf("%s %-78s %7.2f (%.1f to %.1f)\n", ok ? "ok   " : "WRONG", what, got, least, most);
}
// The pictures a second over 20 s, and how uneven: the share of pictures not on the screen for the commonest time
static double run(int limit, int refresh, int game, double work_ms, int jitter, int in_refreshes, int hz, double *uneven, double *waited) {
    const int wanted = pace_hz_wanted(limit, refresh), real = wanted == 120 && hz == 120 ? 120 : 60;
    const double tick = (double)FREQ / real;
    u64 at = 0, now = FREQ, shown[4] = {0};
    u32 n = 0, held = 0, spans[64] = {0}, seed = 7;
    double last = 0;
    const u64 from = now + 2 * (u64)FREQ, to = from + 20 * (u64)FREQ;
    const int interval = pace_interval(limit, game);
    while (now < to) {
        seed = seed * 1103515245u + 12345;
        const double ms = work_ms * (1 + (jitter ? ((int)(seed >> 16 & 255) - 128) / 128.0 * jitter / 100 : 0));
        now += (u64)(ms * FREQ / 1000);
        const u64 w = pace_wait(&at, limit, game, wanted, now, FREQ);
        now += w;
        // shown at the first refresh after it is ready and after the one before had its time
        const double stays = in_refreshes ? interval * tick : interval * (double)FREQ / 60;
        double t = last + (interval ? stays : tick);
        if (t < (double)now) t = (double)now;
        double at_refresh = (double)(u64)(t / tick + 0.999) * tick;
        if (n || now >= from) {
            const int span = (int)((at_refresh - last) / tick + 0.5);
            if (n) spans[span < 63 ? span : 63]++;
            n++, held += w != 0;
        }
        last = at_refresh;
        // three pictures: the next is drawn once the one two before has left the screen
        shown[0] = shown[1], shown[1] = shown[2], shown[2] = (u64)at_refresh;
        if (now < shown[1]) now = shown[1];
    }
    u32 best = 0, all = 0;
    for (int k = 0; k < 64; k++) all += spans[k], best = spans[k] > best ? spans[k] : best;
    *uneven = all ? 100.0 * (all - best) / all : 0, *waited = n ? 100.0 * held / n : 0;
    return n / 20.0;
}
static double vsyncs(int limit, int refresh, int hz, double work_ms) {  // (how many the game is told of in a second)
    const int wanted = pace_hz_wanted(limit, refresh);
    const u64 tick = FREQ / (u64)hz;
    u64 now = tick, last = 0, taken = 0;
    u32 n = 0;
    while (now < 20 * (u64)FREQ) {
        for (int k = 0; k < 3; k++) {  // (an event that keeps one signal until it is waited for)
            const u64 newest = now / tick;
            if (newest > taken) taken = newest;
            else now = (newest + 1) * tick, taken = newest + 1;
            if (!pace_vsync_held(limit, wanted) || !pace_vsync_early(last, now, FREQ)) break;
        }
        last = pace_vsync_told(last, now, FREQ), n++;
        now += (u64)(work_ms * FREQ / 1000);
    }
    return n / 20.0;
}

int main(void) {
    double u, w;
    for (int in = 0; in < 2; in++) {
        printf("-- the present interval counted in %s\n", in ? "the screen's refreshes" : "sixtieths of a second");
        check("game of 30, its own limit, 60 Hz", run(0, 0, 2, 8, 20, in, 120, &u, &w), 29.5, 30.5);
        check("   pictures that waited here (%)", w, 0, 0);
        check("game of 30, its own limit, 120 Hz", run(0, 2, 2, 8, 20, in, 120, &u, &w), 29.5, 30.6);
        check("   pictures that waited here (%)", w, 0, in ? 100 : 1);
        check("game of 60, its own limit, 120 Hz", run(0, 2, 1, 8, 20, in, 120, &u, &w), 59.0, 61.1);
        check("   pictures that waited here (%)", w, 0, in ? 100 : 1);
        check("   uneven (%)", u, 0, in ? 6 : 1);
        check("game of 60, its own limit, 120 Hz, a screen that stays at 60", run(0, 2, 1, 8, 20, in, 60, &u, &w), 59.5, 60.5);
        check("game of 60, its own limit, 120 Hz, work of 15 ms +-40%", run(0, 2, 1, 15, 40, in, 120, &u, &w), 56, 61.1);
        check("game of 60, limit 30, 60 Hz", run(30, 0, 1, 8, 20, in, 120, &u, &w), 29.5, 30.5);
        check("game of 30, limit 60, 60 Hz", run(60, 0, 2, 8, 20, in, 120, &u, &w), 59.5, 60.5);
        check("game of 60, limit 30, 120 Hz", run(30, 2, 1, 8, 20, in, 120, &u, &w), 29.5, 30.6);
        check("limit 40, 120 Hz", run(40, 0, 1, 8, 20, in, 120, &u, &w), 39.5, 40.5);
        check("   uneven (%)", u, 0, 10);
        check("limit 40, 60 Hz (uneven: 40 doesn't go into 60)", run(40, 1, 1, 8, 20, in, 120, &u, &w), 39.0, 40.5);
        check("limit 40, work of 30 ms: as fast as it goes", run(40, 0, 1, 30, 0, in, 120, &u, &w), 29, 34);
        check("limit 120, 120 Hz", run(120, 0, 1, 4, 20, in, 120, &u, &w), 112, 120.5);
        check("limit 120, a screen that stays at 60", run(120, 0, 1, 4, 20, in, 60, &u, &w), 59, 60.5);
        check("unlocked, 60 Hz", run(1, 0, 2, 4, 20, in, 120, &u, &w), 59, 60.5);
        check("unlocked, 120 Hz", run(1, 2, 2, 4, 20, in, 120, &u, &w), 112, 120.5);
    }
    printf("-- the vsyncs a game is told of\n");
    check("its own limit, the screen at 120 Hz", vsyncs(0, 2, 120, 5), 59.5, 60.5);
    check("its own limit, the screen at 120 Hz, work of 12 ms", vsyncs(0, 2, 120, 12), 59, 60.5);
    check("its own limit, the screen at 120 Hz, work of 14 ms", vsyncs(0, 2, 120, 14), 59, 60.5);
    check("its own limit, the screen at 120 Hz, work of 16 ms", vsyncs(0, 2, 120, 16), 57, 61);
    check("its own limit, the screen at 120 Hz, work of 20 ms", vsyncs(0, 2, 120, 20), 39, 60.5);
    check("its own limit, 120 Hz asked for, the screen at 60", vsyncs(0, 2, 60, 5), 59.5, 60.5);
    check("unlocked, the screen at 120 Hz", vsyncs(1, 2, 120, 5), 119, 120.5);
    printf("-- the rest\n");
    int l = 0, seen = 0;
    do l = pace_limit_next(l, 0), seen++, wrong += l && pace_limit(pace_limit_said(l)) != l;
    while (l && seen < 20);
    check("the limits, one after another and back to the game's own", seen, 6, 6);
    check("back from the game's own: 120", pace_limit_next(0, 1), 120, 120);
    check("limit 120 on a screen at 60: the most to expect", pace_most(120, 1, 60), 60, 60);
    check("no limit, a game of 30: the most to expect", pace_most(0, 2, 120), 30, 30);
    printf("%d wrong\n", wrong);
    return wrong != 0;
}
