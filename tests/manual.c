// A deliberately slow discrete controller. Decide only ten times per
// second, quantize the requested tilt and hold it until the next decision.
#include "game.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef CAPTURE
#include "render.h"
#include "music.h"
#include <string.h>
static uint16_t lcd[H][W], slabs[2][CAP];
static bool send_rect(Rect r, const uint16_t *p) {
    for (int y = 0; y < r.h; y++)
        memcpy(&lcd[r.y + y][r.x], p + y * r.w, r.w * 2);
    return true;
}
static bool complete(void) {
    return true;
}
static Display display = {.buf = {slabs[0], slabs[1]}, .submit = send_rect, .wait = complete};
static FILE *sound;
static Synth synth;
static int ticks;
static void capture(Game *g) {
    play_events(&synth, g);
    int16_t block[160];
    synth.speed = speed(g);
    mix_audio(&synth, sound_mix(g), block, 160);
    assert(fwrite(block, sizeof block, 1, sound) == 1);
    if (ticks++ % 2 == 0) {
        assert(present(&display, g) && drain(&display));
        assert(fwrite(lcd, sizeof lcd, 1, stdout) == 1);
    }
}
#endif
static void input(Game *g, int x, int y) {
    tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
#ifdef CAPTURE
    capture(g);
#endif
}
static float clamp(float a, float b, float c) {
    return fminf(c, fmaxf(b, a));
}
static int command(float error, float speed) {
#ifdef KEYBOARD
    return roundf(clamp((error * 4 - speed) * .035f, -1, 1)) * 780;
#else
    return roundf(clamp((error * 4 - speed) * .05f, -3, 3)) * 460;
#endif
}
int main(void) {
    Game g;
    init_game(&g, NULL);
#ifdef CAPTURE
    FILE *f = fopen("firmware/main/orbit/art.bin", "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    rewind(f);
    uint16_t *pixels = malloc(len);
    assert(pixels && fread(pixels, len, 1, f) == 1 && mount_art(pixels, len));
    fclose(f);
    sound = fopen("simulator/build/tour.pcm", "wb");
    assert(sound);
    for (int k = 0; k < 100; k++)
        input(&g, 0, 0);
#endif
    float nearest = 999, rail = 999;
    for (int n = 0; n < COUNT; n++) {
#ifdef CAPTURE
        fprintf(stderr, "%02d   %02d:%02d.%02d  ", n + 1, ticks / 6000, ticks / 100 % 60, ticks % 100);
#endif
        key(&g, OK);
        assert(g.page == ZERO && g.level == n);
        for (int i = 0; i < 55; i++)
            input(&g, 0, 0);
        assert(g.page == PLAY);
        const Board *b = boards + n;
        int i = 1;
        float margin = 999, wm = 999;
        for (int t = 0; t < 600 && g.page == PLAY; t++) {
            Point p = turns[n][i];
            if (hypotf(p.x - g.x, p.y - g.y) < 6 && turns[n][i + 1].x)
                p = turns[n][++i];
            int x = command(p.x - g.x, g.vx);
            int y = command(p.y - g.y, g.vy);
            for (int k = 0; k < 10 && g.page == PLAY; k++) {
                input(&g, x, y);
                for (int u = 0; u < b->nh; u++) {
                    float dist = hypotf(g.x - b->hole[u].x, g.y - b->hole[u].y) - 19;
                    margin = fminf(margin, dist);
                }
                for (int u = 0; u < b->nw; u++) {
                    Wall w = b->wall[u];
                    float d = hypotf(g.x - clamp(g.x, w.x, w.r), g.y - clamp(g.y, w.y, w.b)) - 8;
                    wm = fminf(wm, d);
                }
                wm = fminf(wm, fminf(fminf(g.x - 20, 220 - g.x), fminf(g.y - 50, 286 - g.y)));
            }
        }
        fprintf(stderr, "%02d  %5.2f s    hole %5.2f px    wall %5.2f px\n", n + 1, g.elapsed * .01,
                margin, wm);

        assert(g.page == FALL && g.scoring && !g.misses);
        for (int k = 0; k < 24; k++)
            input(&g, 0, 0);
        assert(g.page == CLEAR);
        for (int k = 0; k < 70; k++)
            input(&g, 0, 0);
        nearest = fminf(nearest, margin);
        rail = fminf(rail, wm);
    }
#ifdef KEYBOARD
    const char *label = "WASD equivalent";
#else
    const char *label = "7-step input";
#endif
    assert(nearest >= 8 && rail >= 3);
    fprintf(stderr, "10 Hz %s, 32/32 PASS, minimum sampled hole margin %.2f px, wall %.2f px\n", label,
            nearest, rail);
    key(&g, OK);
    assert(g.page == FINALE);
#ifdef CAPTURE
    for (int k = 0; k < 180; k++)
        input(&g, 0, 0);
    fclose(sound);
    free(pixels);
#endif
}
