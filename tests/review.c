// Boundary checks use the public keys and raw acceleration. Only contact,
// velocity and deadline fixtures set the live coordinates or clock directly.
#include "game.h"
#include "pacing.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "display_test.h"
static unsigned failed;
#define CHECK(x)                                                                                         \
    do {                                                                                                 \
        if (!(x)) {                                                                                      \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                                         \
            failed++;                                                                                    \
        }                                                                                                \
    } while (0)
static Save all(void) {
    Save s = {.magic = SAVE_MAGIC, .current = 31, .unlocked = 31, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < COUNT; i++) {
        s.best[i] = 9999;
        s.stars[i] = 7;
        s.album[i] = 7;
    }
    return s;
}
static void idle(Game *g, int n) {
    while (n-- > 0)
        tick(g, true, 0, 0, -8192);
}
static void choose(Game *g, int n) {
    for (int i = 0; i < n; i++)
        key(g, DOWN);
    key(g, OK);
}
static Game begin(Mode m) {
    Save s = all();
    s.current = 0;
    Game g;
    init_game(&g, &s);
    if (m != CLASSIC) {
        choose(&g, 3);
        choose(&g, 0);
        choose(&g, m - 1);
    }
    if (m != LIFE)
        choose(&g, 0);
    idle(&g, 51);
    assert(g.page == PLAY && g.elapsed == 0);
    return g;
}
static void calibration(void) {
    Game g;
    init_game(&g, NULL);
    key(&g, OK);
    for (int n = 0; n < 36; n++)
        tick(&g, true, 15 * n, 0, -8192);
    CHECK(g.page == ZERO);
    idle(&g, 60);
    CHECK(g.page == PLAY && fabsf(g.cx) < 1.f);
    g = begin(CLASSIC);
    float x = g.x, y = g.y;
    for (int i = 0; i < 25; i++)
        tick(&g, true, 0, -2000, 7900);
    CHECK(g.x == x && g.y == y);
    g = begin(CLASSIC);
    for (int i = 0; i < 12; i++)
        tick(&g, true, 0, -1900, -7950);
    x = g.x;
    y = g.y;
    for (int i = 0; i < 9; i++)
        tick(&g, false, 0, 0, 0);
    CHECK(hypotf(g.x - x, g.y - y) < 4.f);
    g = begin(CLASSIC);
    g.lock = 22;
    key(&g, OK);
    key(&g, OK);
    CHECK(g.lock >= 22);
}
static void deadline(void) {
    Game g = begin(TIMED);
    idle(&g, g.limit);
    CHECK(g.elapsed == g.limit && g.page == FAILED);
    key(&g, UP);
    CHECK(g.page == FAILED);
    g = begin(TIMED);
    g.elapsed = g.limit - 1;
    g.x = boards[0].goal.x;
    g.y = boards[0].goal.y;
    idle(&g, 25);
    CHECK(g.page == CLEAR && g.save.timed[0] == (unsigned)g.limit);
    g = begin(TIMED);
    g.elapsed = g.limit - 5;
    g.x = boards[0].hole[0].x;
    g.y = boards[0].hole[0].y;
    idle(&g, 25);
    CHECK(g.page == FAILED && g.elapsed == g.limit && g.misses == 1);
    g = begin(TIMED);
    g.elapsed = g.limit - 2;
    g.warp = 32;
    idle(&g, 2);
    CHECK(g.page == FAILED && g.elapsed == g.limit);
}
static void calendar_cancel(void) {
    Save s = all();
    s.date = 20250331;
    s.daily_best = 321;
    Game g;
    init_game(&g, &s);
    g.today = 20250401;
    choose(&g, 3);
    choose(&g, 0);
    choose(&g, 3);
    for (int i = 0; i < 4; i++)
        key(&g, OK);
    assert(g.page == ZERO);
    idle(&g, 20);
    key(&g, DOWN);
    CHECK(g.page == HOME && !g.dirty && !memcmp(&s, &g.save, sizeof s));
}
static void interruption(void) {
    Game g = begin(CLASSIC);
    tick(&g, true, 0, 0, 8192);
    snap(&g, "turnover");
    CHECK(g.page == ZERO);
    idle(&g, 51);
    CHECK(g.page == PLAY && g.elapsed == 0);
    key(&g, OK);
    frame(&g);
    for (int i = 0; i < 15; i++)
        tick(&g, false, 0, 0, 0);
    idle(&g, 50);
    snap(&g, "pause_lost");
    key(&g, OK);
    CHECK(g.page == ZERO && g.elapsed == 0);
    idle(&g, 51);
    frame(&g);
    g.x = boards[0].gems[0].x;
    g.y = boards[0].gems[0].y;
    idle(&g, 1);
    frame(&g);
    g.x = boards[0].hole[0].x;
    g.y = boards[0].hole[0].y;
    for (int i = 0; i < 25; i++) {
        idle(&g, 1);
        frame(&g);
    }
    CHECK(g.page == PLAY && g.collected == 1 && g.misses == 1 && g.elapsed == 26);
    snap(&g, "respawn");
    idle(&g, 7);
    key(&g, OK);
    snap(&g, "pause_gem");
    idle(&g, 80);
    key(&g, OK);
    idle(&g, 15);
    CHECK(g.elapsed == 48 && g.lock == 0);
    frame(&g);
    // Pausing or recalibrating late in a respawn must not extend its cost.
    for (int i = 0; i < 2; i++) {
        g = begin(CLASSIC);
        g.x = boards[0].hole[0].x;
        g.y = boards[0].hole[0].y;
        idle(&g, 44);
        CHECK(g.recovering && g.lock == 3);
        key(&g, OK);
        choose(&g, i);
        if (i)
            idle(&g, 36);
        idle(&g, 3);
        CHECK(!g.recovering && !g.lock && g.elapsed == 47);
    }
    // Skip the intervening play frames and return to the same overlay.
    for (int i = 0; i < 2; i++) {
        g = begin(CLASSIC);
        key(&g, i ? OK : UP);
        frame(&g);
        if (i)
            key(&g, OK);
        idle(&g, 51);
        for (int t = 0; t < 22; t++)
            tick(&g, true, 1100, -1100, -8000);
        key(&g, i ? OK : UP);
        frame(&g);
    }
    g = begin(TIMED);
    idle(&g, 1500);
    key(&g, OK);
    idle(&g, 1000);
    frame(&g);
    CHECK(g.elapsed == 1500 && g.page == PAUSE);
    key(&g, OK);
    idle(&g, 12);
    CHECK(g.elapsed == 1500);
    idle(&g, 500);
    CHECK(g.page == FAILED);
    Save s = all();
    s.date = 20250331;
    s.daily_best = 333;
    init_game(&g, &s);
    g.today = 20250401;
    choose(&g, 3);
    choose(&g, 0);
    choose(&g, 3);
    for (int i = 0; i < 4; i++)
        key(&g, OK);
    idle(&g, 36);
    CHECK(g.save.date == 20250401 && g.dirty && !g.save.daily_best);
    puts("PASS paused dropout, flip, timed pause, respawn with pickup and accepted date");
}
static unsigned prng = 5678;
static unsigned rnd(void) {
    prng = prng * 1664525u + 1013904223u;
    return prng >> 8;
}
static void navigate(void) {
    Save s = all();
    Game g;
    init_game(&g, &s);
    choose(&g, 3);
    choose(&g, 0);
    choose(&g, 3);
    frame(&g);
    unsigned long long baseline = bytes;
    for (int i = 0; i < 100; i++) {
        key(&g, rnd() & 1 ? DOWN : UP);
        if (i == 31 || i == 65)
            key(&g, OK);
        frame(&g);
    }
    CHECK(bytes - baseline <= 100 * 114 * 28 * 2);
    printf("PASS 100 date edits, %llu bytes\n", bytes - baseline);
    init_game(&g, NULL);
    choose(&g, 3);
    choose(&g, 2);
    frame(&g);
    baseline = bytes;
    for (int i = 0; i < 30; i++) {
        key(&g, DOWN);
        frame(&g);
        if (!i)
            snap(&g, "skin_goal");
    }
    CHECK(bytes - baseline < 30 * 36000);
    printf("PASS 30 skin selections, %llu bytes\n", bytes - baseline);
    init_game(&g, &s);
    for (int t = 0; t < 5000; t++) {
        int events = 1 + rnd() % 4;
        for (int j = 0; j < events; j++) {
            if (g.page == PLAY && rnd() % 5 != 0)
                break;
            key(&g, (Key)(rnd() % 3));
        }
        int steps = rnd() % 25;
        for (int j = 0; j < steps; j++) {
            int x = rnd() % 3100 - 1550, y = rnd() % 3100 - 1550;
            if (g.page == ZERO)
                x = y = 0;
            tick(&g, rnd() % 11 != 0, x, y, -8000);
        }
        CHECK(valid_save(&g.save));
        frame(&g);
    }
    puts("PASS 5000 randomized menu and motion batches, skipped-frame rendering and DMA equivalence");
}
static void jitter(void) {
    Save s = all();
    Game g;
    for (int i = 0; i < COUNT; i++) {
        s.current = i;
        init_game(&g, &s);
        key(&g, OK);
        idle(&g, 51);
        frame(&g);
        for (int j = 0; j < 1600; j++) {
            int x = rnd() % 3800 - 1900, y = rnd() % 3800 - 1900;
            int n = 1 + rnd() % 13;
            while (n-- > 0)
                tick(&g, true, x, y, -7950);
            if (g.page == CLEAR) {
                choose(&g, 1);
                idle(&g, 51);
            }
            frame(&g);
        }
    }
    puts("PASS 51200 variable-cadence motion comparisons across 32 boards");
}

static void pace(void) {
    Game g = begin(TIMED);
    uint32_t step = UINT32_MAX - 35, now = step;
    // Cover normal cadence, transient stalls across rollover and deadline.
    unsigned ms = 0;
    for (int n = 0; ms < 20000; n++) {
        unsigned gap = (unsigned[]){17, 16, 81, 120, 9, 16, 54}[n % 7];
        if (gap > 20000 - ms)
            gap = 20000 - ms;
        now += gap;
        ms += gap;
        protect_stall(&g, &step, now);
        int batch = 0;
        while (step_due(&step, now)) {
            CHECK(available_at(step - 3, step) && !available_at(step + 1, step));
            idle(&g, 1);
            batch++;
        }
        CHECK(batch <= MAX_BATCH && g.elapsed == (int)(ms / 10));
    }
    CHECK(g.page == FAILED);
    g = begin(CLASSIC);
    protect_stall(&g, &step, now + 130);
    CHECK(g.page == PAUSE && g.signal_lost);
    key(&g, OK);
    idle(&g, 12);
    CHECK(g.page == ZERO && g.still == 12);
    protect_stall(&g, &step, now + 290);
    CHECK(!g.still && g.page == ZERO);
    puts("PASS clock rollover, jitter, bounded catchup, exact timer and stall protection");
}
static void neutral(void) {
    Game g = begin(CLASSIC);
    float x = g.x, y = g.y;
    for (int i = 0; i < 1200; i++)
        tick(&g, true, 36, -52, -8192);
    CHECK(g.x == x && g.y == y);
    CHECK(hypotf(g.trim_x, g.trim_y) > 30 && hypotf(g.trim_x, g.trim_y) < 32.01f);
    tick(&g, true, 0, -1900, -8020);
    CHECK(!g.quiet);
    key(&g, UP);
    CHECK(g.trim_x == 0 && g.trim_y == 0);
    idle(&g, 51);
    for (int i = 0; i < 200; i++)
        tick(&g, true, 0, -1600, -8000);
    CHECK(g.trim_x == 0 && g.trim_y == 0);
    puts("PASS neutral trim capped at 32 counts, deliberate tilt excluded, recalibration resets trim");
}
static void release_checks(void) {
    Game g = begin(CLASSIC);
    frame(&g);
    unsigned long long before = bytes;
    g.battery = 14;
    snap(&g, "battery");
    CHECK(bytes - before == 168);
    g.battery = 15;
    frame(&g);
    g.battery = 0;
    frame(&g);
    key(&g, OK);
    snap(&g, "battery_pause");
    g.storage_error = true;
    frame(&g);
    g.signal_lost = true;
    frame(&g);
    g = begin(CLASSIC);
    idle(&g, 6000);
    frame(&g);
    before = bytes;
    CHECK(!g.dirty && g.active == 6000);
    idle(&g, 1);
    frame(&g);
    CHECK(g.dirty && g.save.active == 6000 && g.active == 1 && bytes == before);
    g.dirty = false;
    key(&g, OK);
    idle(&g, 199);
    CHECK(!g.dirty);
    idle(&g, 1);
    CHECK(g.dirty && g.save.active == 6001 && !g.active);
    g.dirty = false;
    idle(&g, 200);
    CHECK(!g.dirty);
    IdleScreen s = {.last = UINT32_MAX - 16000, .light = 72};
    uint32_t base = s.last;
    CHECK(backlight(&s, HOME, base + 59999) == 72);
    CHECK(backlight(&s, HOME, base + 60000) == 18);
    s.light = backlight(&s, HOME, base + 180000);
    CHECK(s.light == 0 && idle_key(&s, base + 190000));
    s.light = backlight(&s, HOME, base + 190000);
    CHECK(s.light == 72 && !idle_key(&s, base + 190001));
    CHECK(backlight(&s, PLAY, base + 390000) == 72);
    CHECK(backlight(&s, ZERO, base + 690000) == 72);
    Save complete = all();
    init_game(&g, &complete);
    choose(&g, 3);
    choose(&g, 2);
    frame(&g);
    before = bytes;
    for (int i = 0; i < 24; i++) {
        idle(&g, 8);
        frame(&g);
        if (i == 6)
            snap(&g, "steel");
    }
    CHECK(bytes - before == 24 * 48 * 46 * 2);
    puts("PASS low battery enter/exit, idle rollover and wake, minute/pause checkpoints, 24 animated "
         "previews");
}
int main(void) {
    release_checks();
    pace();
    neutral();
    interruption();
    navigate();
    jitter();
    calibration();
    deadline();
    calendar_cancel();
    Game g = begin(CLASSIC);
    frame(&g);
    idle(&g, 3);
    frame(&g);
    if (failed)
        return 1;
    puts("PASS calibration drift, face down, missing input, resume, timeout, final-tick win, cancelled "
         "date");
    return 0;
}
