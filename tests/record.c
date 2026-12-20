// Capture unmodified display and audio outputs while replaying ordinary controls.
#include "render.h"
#include "music.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static FILE *pcm;
static Game g;
static Synth s;
static uint16_t vram[H][W], slab[2][CAP];
static int count;
static bool drop;
static bool submit(Rect r, const uint16_t *p) {
    for (int i = 0; i < r.h; i++)
        memcpy(&vram[r.y + i][r.x], p + r.w * i, r.w * 2);
    return true;
}
static bool done(void) {
    return true;
}
static Display d = {.buf = {slab[0], slab[1]}, .submit = submit, .wait = done};
static void advance(int x, int y) {
    tick(&g, !drop, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
    play_events(&s, &g);
    int16_t out[160];
    s.speed = speed(&g);
    mix_audio(&s, sound_mix(&g), out, 160);
    assert(fwrite(out, sizeof out, 1, pcm) == 1);
    if (count++ % 2 == 0) {
        assert(present(&d, &g) && drain(&d));
        assert(fwrite(vram, sizeof vram, 1, stdout) == 1);
    }
}
static void hold(int n) {
    while (n-- > 0)
        advance(0, 0);
}
static void follow(const Point *p) {
    int i = 1;
    for (int n = 0; n < 6000 && g.page == PLAY && !g.warp; n++) {
        float dx = p[i].x - g.x, dy = p[i].y - g.y;
        if (p[i + 1].x && hypotf(dx, dy) < 4.8) {
            i++;
            continue;
        }
        float ax = dx * 9 - g.vx, ay = dy * 9 - g.vy, k = fminf(1, 58 / fmaxf(1, hypotf(ax, ay)));
        advance(ax * k * 23 * (g.mode == MIRROR ? -1 : 1), ay * k * 23);
    }
    if (g.page != FALL && !g.warp)
        fprintf(stderr, "Follow level %d page %d mode %d position %.2f %.2f t %d target %d %d\n",
                g.level + 1, g.page, g.mode, g.x, g.y, g.elapsed, p[i].x, p[i].y);
    assert(g.page == FALL || g.warp);
}
int main(void) {
    FILE *f = fopen("firmware/main/orbit/art.bin", "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    rewind(f);
    uint16_t *artwork = malloc(len);
    assert(fread(artwork, len, 1, f) == 1);
    fclose(f);
    assert(mount_art(artwork, len));
    pcm = fopen("simulator/build/record.pcm", "wb");
    assert(pcm);
    init_game(&g, NULL);
    g.battery = 84;
    hold(130);
    key(&g, OK);
    hold(95);
    follow(collect[0]);
    hold(155);
    assert(g.page == CLEAR && g.save.album[0] == 7);
    key(&g, UP);
    hold(44);
    key(&g, OK);
    hold(100);
    Save save = {.magic = SAVE_MAGIC, .unlocked = 8, .current = 8, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < 8; i++)
        save.best[i] = 1111;
    save.album[0] = 7;
    init_game(&g, &save);
    g.battery = 84;
    key(&g, OK);
    hold(100);
    follow(enter[8]);
    assert(g.warp);
    fprintf(stderr, "Portal entered at %.2f s, exit %d\n", count * .01, g.landing);
    hold(125);
    follow(escape[24 + g.landing]);
    hold(190);
    assert(g.page == CLEAR && !g.misses);
    // A completed save lets this recording show the workshop and challenges.
    save = (Save){.magic = SAVE_MAGIC, .current = 31, .unlocked = 31, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < 32; i++) {
        save.best[i] = 1600;
        save.stars[i] = save.album[i] = 7;
    }
    init_game(&g, &save);
    g.battery = 84;
    hold(80);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    key(&g, DOWN);
    key(&g, DOWN);
    key(&g, OK);
    hold(65);
    for (int i = 0; i < 8; i++) {
        key(&g, DOWN);
        hold(32);
    }
    hold(65);
    key(&g, OK);
    hold(45);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    hold(85);
    key(&g, DOWN);
    hold(50);
    key(&g, DOWN);
    hold(85);
    key(&g, OK);
    for (int i = 0; i < 12; i++)
        key(&g, UP);
    hold(80);
    key(&g, OK);
    hold(85);
    assert(g.level == 21 && g.mode == MIRROR && g.page == PLAY);
    follow(route[21]);
    hold(150);
    assert(g.page == CLEAR && g.unlocked && !g.misses);
    key(&g, UP);
    key(&g, OK);
    hold(60);
    key(&g, OK);
    hold(90);
    assert(g.level == 31 && g.mode == CLASSIC);
    follow(route[31]);
    hold(145);
    assert(g.page == CLEAR && !g.misses);
    key(&g, OK);
    hold(135);
    // Show unlock and risk feedback with ordinary input, using separate saves.
    save = (Save){.magic = SAVE_MAGIC, .unlocked = 3, .current = 3, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < 3; i++) {
        save.best[i] = 999;
        save.stars[i] = save.album[i] = 7;
    }
    init_game(&g, &save);
    key(&g, OK);
    hold(65);
    follow(collect[3]);
    hold(190);
    assert(g.page == CLEAR && g.award == 1);
    save.current = 26;
    save.unlocked = 31;
    for (int i = 0; i < 32; i++) {
        save.best[i] = 999;
        save.stars[i] = 3;
    }
    init_game(&g, &save);
    key(&g, OK);
    hold(394);
    assert(g.page == PLAY);
    init_game(&g, &save);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    key(&g, OK);
    key(&g, OK);
    assert(g.page == ZERO && g.mode == TIMED);
    // Leave the board level until the countdown reaches six seconds.
    for (int j = 0; j < 1451; j++)
        tick(&g, true, 0, 0, -8192);
    hold(110);
    follow(route[0]);
    hold(175);
    assert(g.page == CLEAR && g.save.timed[0]);
    key(&g, UP);
    key(&g, OK);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    hold(125);
    key(&g, OK);
    hold(155);
    assert(g.page == SELECTOR);
    key(&g, OK);
    hold(90);
    assert(g.page == PLAY);
    key(&g, OK);
    hold(85);
    drop = true;
    hold(160);
    drop = false;
    assert(g.page == PAUSE && g.signal_lost);
    key(&g, OK);
    assert(g.page == ZERO);
    hold(105);
    assert(g.page == PLAY);
    // Visit the paired portals and the new challenges with a completed save.
    save = (Save){.magic = SAVE_MAGIC, .unlocked = 31, .current = 9, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < COUNT; i++) {
        save.best[i] = 9999;
        save.stars[i] = save.album[i] = 7;
    }
    init_game(&g, &save);
    key(&g, OK);
    hold(70);
    follow(tours[9 * 6 + 1]);
    assert(g.blue_lock && g.warp);
    hold(120);
    init_game(&g, &save);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    hold(100);
    key(&g, DOWN);
    hold(110);
    key(&g, DOWN);
    hold(120);
    key(&g, OK);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    hold(155);
    key(&g, DOWN);
    hold(155);
    key(&g, OK);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    for (int i = 0; i < 4; i++)
        key(&g, DOWN);
    hold(85);
    key(&g, OK);
    hold(55);
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    key(&g, DOWN);
    key(&g, OK);
    key(&g, OK);
    key(&g, DOWN);
    hold(100);
    key(&g, OK);
    for (int i = 0; i < 4; i++)
        key(&g, DOWN);
    hold(75);
    key(&g, OK);
    hold(245);
    assert(g.page == PLAY && g.mode == CUSTOM && g.level == 4 && g.limit == 3500);
    follow(route[4]);
    hold(125);
    assert(g.page == CLEAR);
    key(&g, OK);
    key(&g, DOWN);
    hold(95);
    key(&g, OK);
    hold(100);
    assert(g.mode == RUSH && g.page == PLAY);
    follow(route[g.level]);
    hold(130);
    assert(g.page == CLEAR);
    key(&g, OK);
    hold(115);
    assert(g.stage == 1 && g.mode == RUSH);
    // Show braking and pit recovery with normal tilt samples on a fresh board.
    init_game(&g, NULL);
    key(&g, OK);
    hold(65);
    for (int n = 0; n < 60; n++)
        advance(300, 0);
    for (int n = 0; n < 12; n++)
        advance(1600, 0);
    for (int n = 0; n < 30 && g.vx > 0; n++)
        advance(-1600, 0);
    assert(g.vx <= 0);
    hold(40);
    Point pit[] = {{39, 269}, {39, 218}, {141, 218}, {141, 168}, {0, 0}};
    follow(pit);
    assert(!g.scoring && g.misses == 1);
    fprintf(stderr, "Pit entered at %.2f s\n", count * .01);
    hold(130);
    assert(g.page == PLAY && g.misses == 1);
    fclose(pcm);
    free(artwork);
    return 0;
}
