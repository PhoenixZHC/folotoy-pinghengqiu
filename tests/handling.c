// Simulate a slightly tilted resting grip, noise and missed samples. Use only
// normal keys and accelerometer readings, including for replay and selection.
#include "game.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned random_state = 3127, samples, gaps;
static int noise(void) {
    random_state = 1664525u * random_state + 1013904223u;
    return (int)((random_state >> 16) % 81) - 40;
}
static void tilt(Game *g, int x, int y) {
    int ax = 480 + y + noise(), ay = -320 - x + noise();
    int az = -(int)sqrt(8192. * 8192 - ax * ax - ay * ay) + noise();
    bool fresh = (++samples % 17) > 0 && samples % 103 > 2;
    gaps += !fresh;
    tick(g, fresh, ax, ay, az);
}
static void complete(Game *g, int n, int delay) {
    assert(g->page == ZERO && g->level == n);
    for (int j = 0; j < 70 + delay; j++)
        tilt(g, 0, 0);
    assert(g->page == PLAY && g->x == boards[n].start.x && g->y == boards[n].start.y);
    int i = 1;
    const Point *r = route[n];
    for (int j = 0; j < 6000 && g->page == PLAY; j++) {
        float dx = r[i].x - g->x, dy = r[i].y - g->y;
        if (r[i + 1].x && hypotf(dx, dy) < 4.5f) {
            i++;
            continue;
        }
        float x = 8 * dx - g->vx, y = 8 * dy - g->vy;
        float factor = fminf(1, 62 / fmaxf(1, hypotf(x, y))) * 23;
        tilt(g, (int)(x * factor), (int)(y * factor));
    }
    if (g->page != FALL || !g->scoring)
        fprintf(stderr, "sensitivity %d, board %d, pos %.1f %.1f\n", g->save.sensitivity, n + 1, g->x,
                g->y);
    assert(g->page == FALL && g->scoring && g->misses == 0);
    for (int j = 0; j < 24; j++)
        tilt(g, 0, 0);
    assert(g->page == CLEAR && valid_save(&g->save));
}
int main(void) {
    for (int mode = 0; mode < 3; mode++) {
        Game g;
        init_game(&g, NULL);
        key(&g, DOWN);
        key(&g, DOWN);
        key(&g, OK);
        assert(g.page == OPTIONS);
        key(&g, DOWN);
        key(&g, DOWN);
        key(&g, DOWN);
        for (int i = 0; i < (mode + 2) % 3; i++)
            key(&g, OK);
        key(&g, DOWN);
        key(&g, OK);
        Save saved = g.save;
        init_game(&g, &saved);
        assert(g.page == HOME && g.save.sensitivity == mode);
        for (int n = 0; n < COUNT; n++) {
            key(&g, OK);
            complete(&g, n, 0);
            assert(g.new_best && g.save.best[n] == (unsigned)g.elapsed);
        }
        key(&g, OK);
        assert(g.page == FINALE);
        key(&g, OK);
        saved = g.save;
        init_game(&g, &saved);
        key(&g, DOWN);
        key(&g, OK);
        assert(g.page == SELECTOR && g.cursor == 31);
        for (int i = 0; i < 16; i++)
            key(&g, UP);
        assert(g.cursor == 15);
        key(&g, DOWN);
        assert(g.cursor == 16);
        key(&g, UP);
        key(&g, OK);
        complete(&g, 15, 1000);
        assert(!g.new_best && memcmp(&g.save, &saved, sizeof saved) == 0);
        key(&g, UP);
        key(&g, OK);
        key(&g, OK);
        assert(g.page == ZERO && g.level == 31);
        printf("sensitivity %d: 32/32, reboot, 17->16, slower replay preserves record PASS\n", mode);
    }
    printf("%u samples including %u missing, grip offset (+480,-320), noise +/-40 counts PASS\n", samples,
           gaps);
}
