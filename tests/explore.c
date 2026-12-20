#include "game.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "display_test.h"

static unsigned steps;
static FILE *tape;
static void advance(Game *g, int x, int y) {
    int z = -(int)sqrt(8192. * 8192 - x * x - y * y);
    if (tape)
        fprintf(tape, "%d %d %d\n", y, -x, z);
    tick(g, true, y, -x, z);
    if (++steps % 5 == 0 || g->warp || g->sparkle)
        frame(g);
}
static void rest(Game *g, int n) {
    for (int i = 0; i < n; i++)
        advance(g, 0, 0);
}
static void follow(Game *g, const Point *points, bool worm) {
    int i = 1;
    int mask = g->collected, initial_misses = g->misses;
    for (int t = 0; t < 10000 && g->page == PLAY && !g->warp; t++) {
        assert(i < 99 && points[i].x);
        float dx = points[i].x - g->x, dy = points[i].y - g->y;
        if (points[i + 1].x && hypotf(dx, dy) < 4.3f) {
            i++;
            continue;
        }
        float x = dx * 8 - g->vx, y = dy * 8 - g->vy, k = fminf(1, 62 / fmaxf(1, hypotf(x, y)));
        g->sound[ITEM] = SILENT;
        advance(g, x * k * 23, y * k * 23);
        if (g->collected != mask) {
            assert(g->sound[ITEM] == PICKUP && (mask & g->collected) == mask);
            mask = g->collected;
            if (!g->level && mask == 7 && !g->misses)
                snap(g, "pickup");
        } else
            assert(g->sound[ITEM] != PICKUP);
    }
    if (g->misses != initial_misses)
        fprintf(stderr, "miss level %d point %d at %.1f %.1f\n", g->level + 1, i, g->x, g->y);
    assert(g->misses == initial_misses);
    if (worm)
        assert(g->page == PLAY && g->warp == 36 && g->sound[ITEM] == WARP);
    else {
        if (g->page != FALL)
            fprintf(stderr, "level %d pos %f,%f target %d %d,%d warp %d gate %d phase %d\n", g->level + 1,
                    g->x, g->y, i, points[i].x, points[i].y, g->warp, g->unlocked, g->phase);
        assert(g->page == FALL && g->scoring);
        rest(g, 24);
        assert(g->page == CLEAR && valid_save(&g->save));
    }
}
static Game begin(int level) {
    Save s = {.magic = SAVE_MAGIC, .unlocked = level, .current = level, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < level; i++)
        s.best[i] = 1111;
    Game g;
    init_game(&g, &s);
    key(&g, OK);
    rest(&g, 55);
    return g;
}
int main(void) {
    Game g;
    init_game(&g, NULL);
    tape = fopen("simulator/build/collect.txt", "w");
    assert(tape);
    for (int i = 0; i < COUNT; i++) {
        fprintf(tape, "start %d\n", i);
        key(&g, OK);
        rest(&g, 55);
        assert(g.level == i && !g.collected && g.page == PLAY);
        follow(&g, collect[i], false);
        assert(g.collected == 7 && g.save.album[i] == 7 && g.save.stars[i] == 7);
        assert(g.award == ((i + 1) % 4 == 0 ? (i + 1) / 4 : 0));
        char file[16];
        snprintf(file, sizeof file, "bank%02d", i + 1);
        snap(&g, file);
        fprintf(tape, "bank %d\n", i);
        if (!i)
            snap(&g, "triplet");
    }
    fclose(tape);
    tape = NULL;
    rest(&g, 27);
    snap(&g, "celebrate");
    rest(&g, 45);
    snap(&g, "stars");
    key(&g, OK);
    assert(g.page == FINALE);
    snap(&g, "master");
    Save s = g.save;
    init_game(&g, &s);
    snap(&g, "fullhouse");
    key(&g, DOWN);
    key(&g, OK);
    snap(&g, "album");
    key(&g, OK);
    rest(&g, 55);
    snap(&g, "silver");
    follow(&g, route[31], false);
    for (int i = 0; i < COUNT; i++)
        assert(g.save.album[i] == 7);
    puts("PASS optional campaign: 32/32, 96/96, zero deaths or portals, persisted collection, replay");
    for (int n = 8; n < COUNT; n++) {
        Game start = begin(n);
        int seen = 0;
        for (int delay = 0; delay < 40 && seen != 7; delay++) {
            g = start;
            rest(&g, delay);
            if (n == 8 && !delay) {
                tape = fopen("simulator/build/warp.txt", "w");
                assert(tape);
            }
            follow(&g, enter[n], true);
            if (tape) {
                fclose(tape);
                tape = NULL;
            }
            int j = g.landing;
            assert(j < 3);
            if (seen & (1 << j))
                continue;
            seen |= 1 << j;
            int mask = g.collected;
            if (n == 8 && !delay) {
                snap(&g, "vortex");
                key(&g, OK);
                rest(&g, 100);
                assert(g.page == PAUSE && g.warp == 36);
                key(&g, OK);
                for (int k = 0; k < 145; k++)
                    tick(&g, false, 0, 0, 0);
                assert(g.page == FAULT && g.warp == 27);
                rest(&g, 39);
                assert(g.page == PLAY);
            }
            while (g.warp) {
                advance(&g, 0, 0);
                if (n == 8 && !delay && g.warp == 12)
                    snap(&g, "landed");
            }
            Point p = boards[n].exits[j];
            assert(g.x == p.x && g.y == p.y && g.vx == 0 && g.vy == 0 && g.lock == 18);
            assert(!g.misses && g.collected == mask);
            rest(&g, 18);
            follow(&g, escape[3 * n + j], false);
        }
        assert(seen == 7);
    }
    puts("PASS 24 portals, 72/72 landings reached by varying entry time, 72/72 exits to goal, pause and "
         "signal loss");
    g = begin(0);
    const Board *b = boards;
    g.x = b->gems[0].x;
    g.y = b->gems[0].y;
    rest(&g, 1);
    assert(g.collected == 1);
    g.sound[ITEM] = SILENT;
    rest(&g, 30);
    assert(g.sound[ITEM] == SILENT);
    g.x = b->hole[0].x;
    g.y = b->hole[0].y;
    rest(&g, 25);
    assert(g.collected == 1 && g.page == PLAY && g.misses == 1);
    follow(&g, route[0], false);
    assert(g.save.album[0] == 1);
    key(&g, DOWN);
    key(&g, OK);
    rest(&g, 55);
    assert(!g.collected && g.save.album[0] == 1);
    g.x = b->gems[1].x;
    g.y = b->gems[1].y;
    rest(&g, 1);
    g.x = b->hole[0].x;
    g.y = b->hole[0].y;
    rest(&g, 25);
    follow(&g, route[0], false);
    assert(g.save.album[0] == 3 && g.save.stars[0] == 1);
    key(&g, DOWN);
    key(&g, OK);
    rest(&g, 55);
    follow(&g, route[0], false);
    assert(g.save.stars[0] == 3);
    key(&g, DOWN);
    key(&g, OK);
    rest(&g, 55);
    g.x = b->hole[0].x;
    g.y = b->hole[0].y;
    rest(&g, 25);
    follow(&g, collect[0], false);
    assert(g.reward == 5 && g.save.stars[0] == 7 && g.save.album[0] == 7);
    puts("PASS independent clear, clean and three-crystal stars merged across retries");
    s = g.save;
    s.magic = LEGACY_MAGIC;
    assert(load_record(&s, 136) && !s.album[0] && s.best[0] && s.unlocked == 1);
    assert(!load_record(&s, 136));
    s.album[0] = 8;
    assert(!valid_save(&s));
    s.album[0] = 0;
    s.album[2] = 1;
    assert(!valid_save(&s));
    puts("PASS duplicate contact, pit reset, replay and per-item union, legacy record and invalid album");
}
