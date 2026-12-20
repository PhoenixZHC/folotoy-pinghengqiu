#include "game.h"
#include "routes.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#ifdef SCREEN
#include "display_test.h"
#else
#define frame(g) ((void)0)
#define snap(g, s) ((void)0)
#endif
static void step(Game *g, int x, int y) {
    tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
    if (!(g->ticks % 2))
        frame(g);
}
static void wait_for(Game *g, Page p, int ticks) {
    while (g->page != p && ticks-- > 0)
        step(g, 0, 0);
    assert(g->page == p);
}
static void drive(Game *g, int level, int pace) {
    const Point *p = route[level];
    const Board *b = boards + level;
    int i = 1;
    assert(g->page == PLAY);
    for (int t = 0; t < 8000 && g->page == PLAY; t++) {
        float dx = p[i].x - g->x, dy = p[i].y - g->y;
        if (p[i + 1].x && hypotf(dx, dy) < 4.8f) {
            i++;
            continue;
        }
        float ax = dx * 9 - g->vx, ay = dy * 9 - g->vy;
        float s = fminf(1, pace / fmaxf(hypotf(ax, ay), 1));
        step(g, (int)(ax * s * 23), (int)(ay * s * 23));
        assert(g->x >= 19.99 && g->x < 220.01 && g->y >= 49.99 && g->y <= 286.01);
        for (int j = 0; j < b->nw; j++) {
            Wall w = b->wall[j];
            float ex = g->x - fmaxf(w.x, fminf(w.r, g->x)), ey = g->y - fmaxf(w.y, fminf(w.b, g->y));
            assert(ex * ex + ey * ey > 63.94f);
        }
    }
    if (g->page != FALL || !g->scoring) {
        fprintf(stderr, "failed board %d step %d x %.2f y %.2f target %d,%d\n", level + 1, i, g->x, g->y,
                p[i].x, p[i].y);
        abort();
    }
    wait_for(g, CLEAR, 30);
    assert(g->save.best[level] && valid_save(&g->save));
}
int main(void) {
    Game g;
    init_game(&g, NULL);
    snap(&g, "home");
    key(&g, UP);
    assert(g.cursor == 4 && !g.save.english);
    frame(&g);
    key(&g, OK);
    assert(g.page == HOME && g.cursor == 4 && g.save.english && g.dirty);
    frame(&g);
    Save lang = g.save;
    assert(sizeof lang == 760 && load_record(&lang, sizeof lang));
    init_game(&g, &lang);
    assert(g.save.english && !g.dirty);
    snap(&g, "home_en");
    lang.english = 2;
    assert(!valid_save(&lang));
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    assert(g.page == MORE);
    snap(&g, "more_en");
    key(&g, UP);
    frame(&g);
    key(&g, UP);
    key(&g, OK);
    assert(g.page == GUIDE);
    snap(&g, "guide_en");
    key(&g, OK);
    key(&g, DOWN);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == OPTIONS);
    snap(&g, "options_en");
    key(&g, UP);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, OK);
    snap(&g, "zero_en");
    wait_for(&g, PLAY, 60);
    snap(&g, "play_en");
    key(&g, OK);
    snap(&g, "pause_en");
    key(&g, UP);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, UP);
    key(&g, OK);
    key(&g, DOWN);
    assert(!g.save.english && g.dirty && !g.cursor);
    puts("PASS bilingual home, save reload, More, settings and play");
    init_game(&g, NULL);
    key(&g, OK);
    for (int i = 0; i < COUNT; i++) {
        assert(g.level == i && g.page == ZERO);
        if (i == 0)
            snap(&g, "calibrate");
        wait_for(&g, PLAY, 60);
        char name[20];
        snprintf(name, sizeof name, "level%02d", i + 1);
        snap(&g, name);
        assert(!g.collected);
        drive(&g, i, 85);
        assert(!g.save.album[i] && g.save.stars[i] == 3);
        printf("%02d %.2f %d\n", i + 1, g.elapsed * .01, g.misses);
        if (!i) {
            assert(g.earned == 3);
            snap(&g, "clear");
            for (int j = 0; j < 150; j++)
                step(&g, 0, 0);
            snap(&g, "flawless");
        }
        if (i == 7)
            snap(&g, "chapter");
        key(&g, OK);
    }
    assert(g.page == FINALE);
    snap(&g, "finale");
    key(&g, OK);
    assert(g.page == HOME);
    Save s = g.save;
    init_game(&g, &s);
    assert(g.save.unlocked == 31);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == SELECTOR);
    snap(&g, "choose");
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    snap(&g, "more");
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    assert(g.page == GUIDE);
    snap(&g, "guide");
    key(&g, OK);
    key(&g, DOWN);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == OPTIONS);
    snap(&g, "options");
    key(&g, OK);
    assert(!g.save.audio);
    snap(&g, "muted");
    key(&g, DOWN);
    key(&g, OK);
    key(&g, UP);
    snap(&g, "music");
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    for (int j = 0; j < 8; j++)
        key(&g, DOWN);
    snap(&g, "effects");
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.save.sensitivity == 2);
    key(&g, DOWN);
    key(&g, OK);
    assert(g.page == HOME);
    key(&g, OK);
    wait_for(&g, PLAY, 60);
    key(&g, OK);
    assert(g.page == PAUSE);
    snap(&g, "pause");
    key(&g, OK);
    assert(g.page == PLAY);
    for (int i = 0; i < 150; i++)
        tick(&g, false, 0, 0, 0);
    assert(g.page == FAULT);
    snap(&g, "fault");
    wait_for(&g, PLAY, 50);
    puts("PASS");
    return 0;
}
