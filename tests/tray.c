// Geometry checks exercise every discrete view. The reel and target frames
// below are driven only by keys and calibrated accelerometer readings.
#include "tray.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "display_test.h"

static Game start(void) {
    Game g;
    init_game(&g, NULL);
    key(&g, OK);
    for (int i = 0; i < 51; i++)
        tick(&g, true, 0, 0, -8192);
    assert(g.page == PLAY);
    return g;
}
static void sample(Game *g, int x, int y) {
    tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
}
static void target(const Game *g, const char *name) {
    frame(g);
    char path[128];
    snprintf(path, sizeof path, "reports/frames/%s.rgb565", name);
    FILE *file = fopen(path, "wb");
    assert(file && fwrite(pixel, sizeof pixel, 1, file) == 1 && !fclose(file));
}
static void geometry(void) {
    Game g = start();
    for (int x = -7; x <= 7; x++)
        for (int y = -7; y <= 7; y++) {
            g.tilt = (Point){x, y};
            Camera v = camera(&g);
            Point center = project(v, 120, 168, 0);
            assert(center.x == 120 && center.y == 168);
            for (int i = 0; i < 8; i++) {
                Point p = project(v, i & 1 ? 236 : 4, i & 2 ? 299 : 37, i & 4 ? 15 : -17);
                assert(p.x >= 1 && p.x < W - 1 && p.y >= 34 && p.y < 303);
            }
            for (int n = 0; n < COUNT; n++) {
                const Board *b = boards + n;
                for (int j = 0; j < b->nh; j++) {
                    Point p = project(v, b->hole[j].x, b->hole[j].y, 0);
                    assert(p.x >= 12 && p.x <= W - 12 && p.y >= 46 && p.y <= 291);
                }
            }
            frame(&g);
            // Steady tilt must not keep sending the moving board.
            unsigned long long old = bytes;
            frame(&g);
            assert(bytes == old);
        }
    puts("PASS 225 views, rim and underside in bounds, 31500 projected pit centres, no repeat traffic");
}
static void controls(void) {
    const Point inputs[] = {{2000, 0}, {-2000, 0}, {0, -2000}, {0, 2000}, {1650, -1650}};
    const char *names[] = {"east", "west", "north", "south", "banked"};
    static uint16_t resting[W * H];
    for (int n = 0; n < 5; n++) {
        Game g = start();
        frame(&g);
        memcpy(resting, pixel, sizeof pixel);
        int x = inputs[n].x, y = inputs[n].y;
        int last = -4;
        for (int i = 0; i < 27; i++) {
            Point p = g.tilt;
            sample(&g, x, y);
            frame(&g);
            if (p.x != g.tilt.x || p.y != g.tilt.y) {
                assert(i - last >= 4 && abs(p.x - g.tilt.x) <= 2 && abs(p.y - g.tilt.y) <= 2);
                last = i;
            }
        }
        assert(g.page == PLAY);
        assert(g.tilt.x * x + g.tilt.y * y > 0);
        assert(!memcmp(pixel, resting, W * 34 * 2));
        assert(!memcmp(pixel + W * 303, resting + W * 303, W * 17 * 2));
        int changed = 0;
        for (int i = 34 * W; i < 303 * W; i++)
            changed += pixel[i] != resting[i];
        assert(changed > 25000);
        target(&g, names[n]);
        Camera v = camera(&g);
        Point left = project(v, 4, 37, 15), right = project(v, 236, 37, 15);
        Point lb = project(v, 4, 299, 15), rb = project(v, 236, 299, 15);
        if (x)
            assert((lb.y - left.y - rb.y + right.y) * x > 0);
        if (y)
            assert((right.x - left.x - rb.x + lb.x) * y > 0);
        Point fixed = g.tilt;
        key(&g, OK);
        frame(&g);
        for (int i = 0; i < 60; i++)
            sample(&g, -x, -y);
        assert(g.page == PAUSE && g.tilt.x == fixed.x && g.tilt.y == fixed.y);
        key(&g, OK);
        frame(&g);
        for (int i = 0; i < 40; i++) {
            sample(&g, 0, 0);
            frame(&g);
        }
        assert(!g.tilt.x && !g.tilt.y);
    }
    Game a = start(), m = a;
    m.mode = MIRROR;
    for (int i = 0; i < 30; i++) {
        sample(&a, 1700, -900);
        sample(&m, 1700, -900);
    }
    assert(a.tilt.x > 0 && a.tilt.x == -m.tilt.x && a.tilt.y == m.tilt.y);
    frame(&m);
    key(&m, UP);
    frame(&m);
    assert(m.page == ZERO && !m.tilt.x && !m.tilt.y);
    for (int i = 0; i < 30; i++)
        tick(&a, false, 0, 0, 0);
    assert(a.page == ZERO && !a.tilt.x && !a.tilt.y);
    puts("PASS four directions, diagonal, fixed HUD, bounded cadence, pause, return, mirror, loss and "
         "zero");
}
static void grip(void) {
    Game g;
    init_game(&g, NULL);
    key(&g, OK);
    // Non-level holding position, then a deliberate tilt and a steady hold.
    for (int t = 0; t < 120; t++)
        tick(&g, true, 480, -320, -8100);
    assert(g.page == PLAY && !g.tilt.x && !g.tilt.y);
    frame(&g);
    for (int t = 0; t < 50; t++) {
        tick(&g, true, 480, -1820, -7900);
        frame(&g);
    }
    assert(g.tilt.x > 0 && !g.tilt.y);
    int pose = g.tilt.x;
    unsigned long long old = bytes;
    for (int t = 0; t < 100; t++) {
        tick(&g, true, 480 + t % 53 - 26, -1820 + t % 63 - 31, -7900);
        frame(&g);
        assert(g.page == PLAY && g.tilt.x == pose && !g.tilt.y);
    }
    assert(bytes - old < 100 * 8000);
    printf("PASS calibrated grip, steady nonzero tilt with jitter, %.1f bytes/frame over 100 steps\n",
           (bytes - old) / 100.);
}
static void reel(void) {
    Game g = start();
    FILE *movie = fopen("simulator/build/tray.rgb565", "wb");
    assert(movie);
    int changes = 0;
    for (int t = 0; t < 800; t++) {
        // Slowly roll the device through two loops, then let it settle.
        double angle = 6.283185307179586 * t / 320;
        double amplitude = 1900 * fmin(1., fmax(0., fmin(t - 30, 745 - t) / 54.));
        Point before = g.tilt;
        sample(&g, (int)(sin(angle) * amplitude), (int)(cos(angle) * amplitude));
        changes += before.x != g.tilt.x || before.y != g.tilt.y;
        assert(g.page == PLAY && !g.misses);
        if (!(t % 2)) {
            frame(&g);
            assert(fwrite(pixel, sizeof pixel, 1, movie) == 1);
        }
    }
    assert(!fclose(movie) && changes > 50 && changes <= 200 && !g.tilt.x && !g.tilt.y);
    printf("PASS 8s gravity sweep, %d camera changes and 400 recorded frames\n", changes);
}
int main(void) {
    geometry();
    controls();
    grip();
    reel();
}
