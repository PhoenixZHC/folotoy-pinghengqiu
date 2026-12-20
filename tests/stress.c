#include "render.h"
#include "music.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
_Static_assert(offsetof(Game, page) == 760 && offsetof(Game, x) == 808, "RV32 simulator layout");
static void run(Game *g, int x, int y, int ticks) {
    for (int i = 0; i < ticks; i++)
        tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
}
static Game begin(void) {
    Game g;
    init_game(&g, NULL);
    key(&g, OK);
    run(&g, 0, 0, 60);
    assert(g.page == PLAY);
    return g;
}
static void control(void) {
    Game g = begin();
    float x = g.x, y = g.y;
    for (int i = 0; i < 1000; i++)
        run(&g, (i % 17) * 5 - 40, (i % 13) * 6 - 40, 1);
    assert(g.x == x && g.y == y);
    run(&g, 1600, 0, 12);
    assert(g.x > x && g.vx > 40);
    float v = g.vx;
    x = g.x;
    run(&g, 0, 0, 18);
    assert(g.x > x && g.vx > 0 && g.vx < v);
    run(&g, -2100, 0, 14);
    assert(g.vx < 0);
    key(&g, OK);
    float stop = g.x;
    int time = g.elapsed;
    run(&g, 0, 1400, 300);
    assert(g.page == PAUSE && g.x == stop && g.elapsed == time);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == ZERO);
    run(&g, 0, 6000, 80);
    assert(g.page == ZERO);
    run(&g, 432, 0, 100);
    assert(g.x == stop && g.page == PLAY);
    key(&g, UP);
    run(&g, 0, 0, 60);
    run(&g, 0, -1850, 9);
    for (int i = 0; i < 10; i++)
        tick(&g, false, 0, 0, 0);
    time = g.elapsed;
    stop = g.y;
    for (int i = 0; i < 19; i++)
        tick(&g, false, 0, 0, 0);
    assert(g.elapsed == time && g.y == stop);
    tick(&g, false, 0, 0, 0);
    assert(g.page == ZERO);
    run(&g, 0, 0, 40);
    assert(g.page == PLAY && g.vx == 0 && g.vy == 0);
    key(&g, DOWN);
    key(&g, UP);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, DOWN);
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, OK);
    for (int i = 0; i < 120; i++)
        tick(&g, true, 0, 0, 0);
    assert(g.page == FAULT);
    key(&g, OK);
    assert(g.page == ZERO);
    run(&g, 0, 0, 50);
    assert(g.page == PLAY);
    puts("zero / tilt / brake / drift / pause / leave / fault / restart PASS");
}
static void drops(void) {
    // Drive from a real spawn to the first visible trap without changing position.
    Game g = begin();
    const Board *b = boards;
    Point way[] = {{39, 218}, {141, 218}, {141, 168}};
    int target = 0;
    for (int t = 0; t < 2000 && g.page == PLAY; t++) {
        float dx = way[target].x - g.x, dy = way[target].y - g.y;
        if (hypotf(dx, dy) < 3 && target < 2) {
            target++;
            continue;
        }
        float ax = 8 * dx - g.vx, ay = 8 * dy - g.vy;
        float k = fminf(1, 70 / fmaxf(1, hypotf(ax, ay)));
        run(&g, ax * k * 24, ay * k * 24, 1);
    }
    if (g.page != FALL)
        fprintf(stderr, "missed actual pit %.2f, %.2f target %d; pit %d %d\n", g.x, g.y, target,
                b->hole[0].x, b->hole[0].y);
    assert(g.page == FALL && !g.scoring && g.misses == 1);
    run(&g, 0, 0, 24);
    assert(g.page == PLAY && g.x == b->start.x && g.y == b->start.y && !g.vx && !g.vy);
    int n = 0;
    for (int i = 0; i < COUNT; i++) {
        const Board *level = boards + i;
        for (int j = 0; j < level->nh; j++) {
            // Isolated trigger test for each pocket, separate from end-to-end play.
            g = begin();
            g.level = i;
            g.broken = true; /* Test the underlying pit after the glass breaks. */
            g.x = level->hole[j].x;
            g.y = level->hole[j].y;
            run(&g, 0, 0, 1);
            if (g.page != FALL)
                fprintf(stderr, "board %d pit %d pos %.2f %.2f source %d %d\n", i + 1, j, g.x, g.y,
                        level->hole[j].x, level->hole[j].y);
            assert(g.page == FALL && !g.scoring && g.sound[RESULT] == LOST);
            run(&g, 0, 0, 24);
            assert(g.x == level->start.x && g.y == level->start.y && g.misses == 1);
            n++;
        }
    }
    printf("one real fall and %d isolated trap/reset cases PASS\n", n);
}
static void physics(void) {
    unsigned seed = 2917;
    int hits = 0;
    for (int n = 0; n < 32; n++) {
        const Board *b = boards + n;
        Save s = {.magic = SAVE_MAGIC, .unlocked = n, .current = n, .audio = 1, .sensitivity = n % 3};
        for (int u = 0; u < n; u++)
            s.best[u] = 123;
        Game g;
        init_game(&g, &s);
        key(&g, OK);
        run(&g, 0, 0, 60);
        assert(g.level == n);
        for (int t = 0; t < 90000; t++) {
            if (g.page == CLEAR) {
                key(&g, DOWN);
                key(&g, OK);
                run(&g, 0, 0, 60);
            }
            if (t % 44 == 0)
                seed = seed * 1664525u + 1013904223u;
            int x = (seed & 4095) - 2048, y = ((seed >> 12) & 4095) - 2048;
            run(&g, x, y, 1);
            if (g.sound[CONTACT] == HIT)
                hits++;
            g.sound[CONTACT] = SILENT;
            if (g.page == PLAY) {
                assert(g.x > 19.98f && g.x < 220.02f && g.y > 49.98f && g.y < 286.02f);
                assert(hypotf(g.vx, g.vy) < 180.1);
                for (int i = -3; i < b->nw; i++) {
                    if (i == -3 && (!b->rail.x || g.pressed))
                        continue;
                    if (i == -2 && (!(g.flags & GATE) || g.unlocked))
                        continue;
                    if (i == -1 && !(g.flags & SLIDER))
                        continue;
                    Wall w = i == -3 ? shortcut(b)
                             : i == -2
                                 ? (Wall){b->goal.x - 9, b->goal.y - 9, b->goal.x + 9, b->goal.y + 9}
                             : i == -1 ? slider(&g)
                                       : b->wall[i];
                    float dx = g.x - fmaxf(w.x, fminf(w.r, g.x)), dy = g.y - fmaxf(w.y, fminf(w.b, g.y));
                    if (hypotf(dx, dy) < 7.97) {
                        fprintf(stderr, "level %d tick %d overlap %f at %.2f %.2f\n", n + 1, t,
                                8 - hypotf(dx, dy), g.x, g.y);
                        abort();
                    }
                }
            }
        }
    }
    assert(hits > 1000);
    printf("2880000 physical steps (8 simulated hours) across 32 boards, %d collision events PASS\n",
           hits);
}
static void saves(void) {
    Game g = begin();
    Save s = g.save;
    assert(valid_save(&s));
    for (int i = 32; i < 256; i++) {
        s.unlocked = i;
        assert(!valid_save(&s));
    }
    s = g.save;
    s.best[2] = 123;
    assert(!valid_save(&s));
    s = g.save;
    s.magic++;
    init_game(&g, &s);
    assert(valid_save(&g.save) && g.page == HOME && !g.save.unlocked);
    puts("save recovery and unlock boundaries PASS");
}
static void audio(void) {
    Synth s = {0};
    int16_t buf[240];
    FILE *f = fopen("reports/music.pcm", "wb");
    assert(f);
    int peak = 0;
    for (int i = 0; i < 1600; i++) {
        if (i == 250)
            play_fx(&s, HIT, 210);
        if (i == 350)
            play_fx(&s, LOST, 0);
        if (i == 480)
            play_fx(&s, WIN, 0);
        mix_audio(&s, mix_config(0, 6, 8), buf, 240);
        assert(fwrite(buf, sizeof buf, 1, f) == 1);
        for (int j = 0; j < 240; j++)
            if (abs(buf[j]) > peak)
                peak = abs(buf[j]);
    }
    fclose(f);
    assert(peak > 2500 && peak < 30000);
    for (int i = TAP; i <= MEDAL; i++) {
        play_fx(&s, i, 80);
        mix_audio(&s, mix_config(0, 0, 8), buf, 240);
        int sum = 0;
        for (int j = 0; j < 240; j++)
            sum += abs(buf[j]);
        assert(sum > 2000);
        mix_audio(&s, 0, buf, 240);
        for (int j = 128; j < 240; j++)
            assert(!buf[j]);
    }
    printf("13 effects, silence and 24s mix PASS peak %d/32767\n", peak);
}
int main(void) {
    control();
    drops();
    physics();
    saves();
    audio();
    return 0;
}
