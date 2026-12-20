// A deliberately imperfect controller. Only its delayed observations of
// position, quantized velocity and preplanned turns guide the next tilt.
// This measures sensitivity to the model, not a player's probability of winning.
#include "game.h"
#include "routes.h"
#include <math.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
enum { TRIES = 48, MAX_STEPS = 6000 };
#ifndef SAMPLE_BASE
#define SAMPLE_BASE 917u
#endif
typedef struct {
    float x, y, vx, vy;
} Observation;
static unsigned seed;
static int noise(unsigned range) {
    seed = seed * 1664525u + 1013904223u;
    return (int)((seed >> 8) % (2 * range + 1)) - (int)range;
}
static Game begin(int n) {
    Save s = {.magic = SAVE_MAGIC, .unlocked = n, .current = n, .sensitivity = 1};
    for (int i = 0; i < n; i++)
        s.best[i] = 999;
    Game g;
    init_game(&g, &s);
    key(&g, OK);
    for (int i = 0; i < 51; i++)
        tick(&g, true, 0, 0, -8192);
    assert(g.page == PLAY && g.level == n);
    return g;
}
static void tilt(Game *g, int x, int y) {
    tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
}
static int attempt(int n, int delay, int run) {
    seed = SAMPLE_BASE + run + 119 * n + delay * 12347;
    Game g = begin(n);
    Observation history[31];
    int i = 1, x = 0, y = 0;
    for (int t = 0; t < MAX_STEPS; t++) {
        history[t % 31] =
            (Observation){roundf(g.x), roundf(g.y), 5 * roundf(g.vx / 5), 5 * roundf(g.vy / 5)};
        if (t % 10 == 0) {
            Observation o = history[(t < delay ? 0 : t - delay) % 31];
            Point p = turns[n][i];
            if (hypotf(p.x - o.x, p.y - o.y) < 8 && turns[n][i + 1].x)
                p = turns[n][++i];
            float dx = p.x - o.x, dy = p.y - o.y;
            // Human-scale commands, small rotation and strength errors.
            float gain = 2.6f;
            float a = dx * gain - o.vx, b = dy * gain - o.vy;
            float k = fminf(1, 1050.f / fmaxf(hypotf(a, b) * 16, 1)) * 16 * (1 + .01f * noise(12));
            float theta = noise(6) * .0174533f;
            x = roundf(k * (a - b * theta) / 100) * 100;
            y = roundf(k * (b + a * theta) / 100) * 100;
        }
        int nx = noise(65), ny = noise(65);
        tilt(&g, x + nx, y + ny);
        if (g.page == FALL)
            return g.scoring ? 0 : 1;
        if (g.warp)
            return 2;
        assert(g.page == PLAY && isfinite(g.x) && isfinite(g.y));
    }
    return 3;
}
static void measurements(void) {
    Game g = begin(0);
    for (int t = 0; t < 60; t++)
        tilt(&g, 300, 0);
    float fine = g.x - boards[0].start.x;
    g = begin(0);
    for (int t = 0; t < 12; t++)
        tilt(&g, 1600, 0);
    float initial = g.vx, x = g.x;
    int t = 0;
    while (g.vx > 0 && t < 60) {
        tilt(&g, -1600, 0);
        t++;
    }
    printf("600 ms gentle tilt: %.3f px, reverse from %.2f px/s: %d ms and %.3f px\n", fine, initial,
           t * 10, g.x - x);
}
int main(void) {
    measurements();
    puts("Board   100ms 200ms 300ms   pit portal cutoff");
    int total[3] = {0}, fail[4] = {0};
    for (int n = 0; n < COUNT; n++) {
        int result[4] = {0};
        printf("%02d     ", n + 1);
        for (int k = 0; k < 3; k++) {
            int wins = 0;
            for (int i = 0; i < TRIES; i++) {
                int r = attempt(n, 10 * (k + 1), i);
                wins += r == 0;
                result[r]++;
                fail[r]++;
            }
            total[k] += wins;
            printf("%5d ", wins);
        }
        printf(" %5d %5d %5d\n", result[1], result[2], result[3]);
    }
    printf("Clean clears per %d: %d / %d / %d; pits %d, portals %d, 60s cutoffs %d\n", COUNT * TRIES,
           total[0], total[1], total[2], fail[1], fail[2], fail[3]);
    // Fixed regression floor for this deterministic controller.
    assert(total[0] == COUNT * TRIES && total[1] == COUNT * TRIES && total[2] == COUNT * TRIES);
    assert(total[0] + total[1] + total[2] + fail[1] + fail[2] + fail[3] == 3 * COUNT * TRIES);
}
