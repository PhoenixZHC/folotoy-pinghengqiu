// End-to-end challenge runs use the public three keys and gravity samples.
// Direct state changes are confined to the isolated mechanism tests.
#include "game.h"
#include "routes.h"
#include "music.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "display_test.h"

static void press(Game *g, int n) {
    for (int i = 0; i < n; i++)
        key(g, DOWN);
    key(g, OK);
}
static void idle(Game *g, int ticks) {
    while (ticks-- > 0)
        tick(g, true, 0, 0, -8192);
}
static Save completed(void) {
    Save s = {.magic = SAVE_MAGIC, .unlocked = 31, .current = 31, .sensitivity = 1, .audio = 2};
    for (int n = 0; n < COUNT; n++) {
        s.best[n] = 9999;
        s.stars[n] = 7;
        s.album[n] = 7;
    }
    return s;
}
static void finish_run(Game *g, int sample) {
    assert(g->page == ZERO);
    idle(g, 55);
    int n = g->level;
    const Point *p = route[n];
    int i = 1;
    for (int t = 0; t < 5000 && g->page == PLAY; t++) {
        if (sample && t % sample == 0)
            frame(g);
        float dx = p[i].x - g->x, dy = p[i].y - g->y;
        if (p[i + 1].x && hypotf(dx, dy) < 4.8f) {
            i++;
            continue;
        }
        float ax = dx * 9 - g->vx, ay = dy * 9 - g->vy;
        float k = fminf(1, 85 / fmaxf(hypotf(ax, ay), 1)) * 23;
        int x = (int)(ax * k), y = (int)(ay * k);
        tick(g, true, y, g->mode == MIRROR ? x : -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
    }
    if (g->page != FALL || !g->scoring)
        fprintf(stderr, "mode %d level %d date %d tick %d pos %.2f %.2f\n", g->mode, n + 1, g->date,
                g->elapsed, g->x, g->y);
    assert(g->page == FALL && g->scoring && !g->misses);
    idle(g, 24);
    assert(g->page == CLEAR && g->reward == 3 && valid_save(&g->save));
    assert(g->save.best[n] == 9999);
    for (int j = 0; j < 65; j++) {
        if (sample && j % 4 == 0)
            frame(g);
        idle(g, 1);
    }
}
static void enter_mode(Game *g, const Save *s, Mode m) {
    init_game(g, s);
    press(g, 3);
    press(g, 0);
    assert(g->page == TRIALS);
    press(g, m - 1);
    assert(g->mode == m);
    if (m == TIMED || m == MIRROR) {
        assert(g->page == SELECTOR);
        press(g, 0);
    }
}
static void trials(void) {
    Game g;
    Save s = completed();
    init_game(&g, NULL);
    press(&g, 3);
    press(&g, 0);
    snap(&g, "locked");
    press(&g, 0);
    assert(g.page == HOME);
    init_game(&g, &s);
    press(&g, 3);
    press(&g, 0);
    snap(&g, "trials");
    for (int m = TIMED; m <= MIRROR; m++) {
        enter_mode(&g, &s, m);
        for (int i = 0; i < COUNT; i++) {
            assert(g.level == i);
            if (i == 21) {
                Game v = g;
                idle(&v, 55);
                snap(&v, m == TIMED ? "timed" : m == MIRROR ? "mirror" : "life");
            }
            finish_run(&g, m == MIRROR ? 5 : 31);
            if (m == LIFE)
                assert(g.save.streak == i + 1);
            else
                assert(race_times(&g.save, m)[i] == (unsigned)g.elapsed && g.new_best);
            if (i == 21 && m == MIRROR)
                snap(&g, "mirror_win");
            press(&g, 0);
        }
        assert(g.page == FINALE);
        if (m == TIMED) {
            snap(&g, "timed_end");
            Game restored;
            Save scores = g.save;
            init_game(&restored, &scores);
            press(&restored, 3);
            press(&restored, 0);
            press(&restored, 0);
            snap(&restored, "race_grid");
        }
        press(&g, 0);
        assert(g.mode == CLASSIC);
    }
    enter_mode(&g, &s, TIMED);
    idle(&g, 2500);
    assert(g.page == FAILED && g.elapsed == 2000);
    snap(&g, "timeout");
    press(&g, 0);
    assert(g.page == ZERO && !g.elapsed);
    enter_mode(&g, &s, LIFE);
    idle(&g, 55);
    Point path[] = {{39, 218}, {141, 218}, {141, 168}};
    int i = 0;
    for (int n = 0; n < 1500 && g.page == PLAY; n++) {
        float dx = path[i].x - g.x, dy = path[i].y - g.y;
        if (i < 2 && hypotf(dx, dy) < 4) {
            i++;
            continue;
        }
        float x = dx * 8 - g.vx, y = dy * 8 - g.vy, f = 1500 / fmaxf(70, hypotf(x, y));
        tick(&g, true, y * f, -x * f, -8050);
    }
    idle(&g, 24);
    assert(g.page == FAILED && g.misses == 1);
    snap(&g, "gameover");
    press(&g, 0);
    finish_run(&g, 0);
    press(&g, 0);
    idle(&g, 55);
    key(&g, OK);
    press(&g, 2);
    assert(g.level == 0 && g.page == ZERO);
    puts("PASS timed, one life, mirror 32/32 each, separate records, timeout, lethal pit, restart");
    s.date = 20240229;
    enter_mode(&g, &s, DAILY);
    uint32_t prior = g.rng;
    key(&g, DOWN);
    assert(g.date == 20250228);
    key(&g, UP);
    key(&g, OK);
    key(&g, OK);
    key(&g, DOWN);
    assert(g.date == 20240229);
    snap(&g, "date");
    key(&g, OK);
    key(&g, OK);
    Game first = g;
    finish_run(&g, 7);
    assert(g.save.daily_best == (unsigned)g.elapsed);
    Save persisted = g.save;
    key(&g, OK);
    assert(g.page == HOME && g.rng == prior);
    enter_mode(&g, &persisted, DAILY);
    for (int j = 0; j < 4; j++)
        key(&g, OK);
    assert(g.flags == first.flags && g.phase == first.phase && g.rng == first.rng &&
           g.level == first.level);
    key(&g, UP);
    assert(g.page == HOME && g.rng == prior);
    puts("PASS daily clear and calibration cancel restore non-daily randomness");
    unsigned seen = 0;
    const int length[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int cases = 0;
    for (int year = 2000; year <= 2099; year++)
        for (int m = 1; m <= 12; m++)
            for (int d = 1; d <= length[m] + (m == 2 && year % 4 == 0); d++) {
                cases++;
                s.date = year * 10000 + m * 100 + d;
                enter_mode(&g, &s, DAILY);
                for (int j = 0; j < 4; j++)
                    key(&g, OK);
                assert((unsigned)g.date == s.date);
                seen |= 1u << g.level;
                finish_run(&g, year == 2026 && d == 1 ? 50 : 0);
                assert(g.new_best && g.save.daily_best);
                key(&g, OK);
                assert(g.page == HOME);
            }
    assert(seen == UINT32_MAX && cases == 36525);
    puts("PASS 36525 daily dates across all 32 boards, leap day, reproducible restart, daily record");
}
static void skins(void) {
    Game g;
    Save s = completed();
    for (int n = 0; n <= 96; n++) {
        for (int j = 0; j < COUNT; j++)
            s.album[j] = n / 3 > j ? 7 : n / 3 == j ? (1u << (n % 3)) - 1 : 0;
        init_game(&g, &s);
        press(&g, 3);
        press(&g, 2);
        assert(g.page == SKINS);
        int skin = n / 12;
        if (skin < 8) {
            press(&g, skin + 1);
            assert(g.page == SKINS && !g.save.skin);
            key(&g, UP);
        } else
            for (int i = 0; i < 8; i++)
                key(&g, DOWN);
        if (n % 12 == 0) {
            char name[20];
            snprintf(name, sizeof name, "skin%d", skin);
            snap(&g, name);
        }
        key(&g, OK);
        assert(g.page == HOME && g.save.skin == skin && g.dirty);
        Save reboot = g.save;
        init_game(&g, &reboot);
        assert(g.save.skin == skin);
    }
    s.magic = ALBUM_MAGIC;
    memset(s.stars, 0xfe, 32);
    assert(load_record(&s, 168) && tally(s.stars) == 32 && tally(s.album) == 96);
    s.stars[2] = 4;
    assert(!valid_save(&s));
    s.stars[2] = 1;
    s.skin = 9;
    assert(!valid_save(&s));
    init_game(&g, NULL);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    key(&g, DOWN);
    snap(&g, "guide2");
    key(&g, DOWN);
    snap(&g, "guide3");
    puts("PASS 97 collection thresholds, 9 selectable skins, old album migration, invalid records");
}
static Game fixture(int n) {
    Game g;
    Save s = completed();
    s.current = n;
    init_game(&g, &s);
    key(&g, OK);
    idle(&g, 55);
    return g;
}
static void mechanics(void) {
    Game g = fixture(18);
    const Board *b = boards + 18;
    g.x = b->goal.x;
    g.y = b->goal.y;
    idle(&g, 1);
    assert(g.page == PLAY && !g.unlocked);
    g.x = b->key.x;
    g.y = b->key.y;
    idle(&g, 1);
    assert(g.unlocked && g.sound[ITEM] == UNLOCK);
    g.x = b->goal.x;
    g.y = b->goal.y;
    idle(&g, 1);
    assert(g.page == FALL && g.scoring);
    g = fixture(26);
    b = boards + 26;
    idle(&g, 130);
    snap(&g, "sealed");
    g.x = b->hole[1].x;
    g.y = b->hole[1].y;
    idle(&g, 120);
    assert(g.page == PLAY && pulse(&g) == 2);
    idle(&g, 50);
    assert(g.page == FALL && !g.scoring);
    g = fixture(24);
    b = boards + 24;
    g.x = b->hole[0].x + 11;
    g.y = b->hole[0].y;
    idle(&g, 1);
    assert(g.vx < 0);
    for (int i = 0; i < 7; i++)
        tick(&g, true, 0, -2050, -7900);
    assert(g.vx > 0);
    for (int n = 8; n <= 10; n += 2) {
        g = fixture(n);
        b = boards + n;
        g.x = b->pad.x;
        g.y = b->pad.y;
        g.vx = 100;
        idle(&g, 1);
        assert(n == 8 ? g.vx > 99 : g.vx < 90);
    }
    g = fixture(25);
    b = boards + 25;
    g.x = b->pad.x;
    g.y = b->pad.y;
    idle(&g, 1);
    assert(speed(&g) > 50);
    // Leaving only the lit edge must not arm another kick.
    g.x = b->pad.x;
    g.y = b->pad.y + 14;
    g.vx = g.vy = 0;
    idle(&g, 1);
    g.x = b->pad.x;
    g.y = b->pad.y;
    idle(&g, 1);
    assert(speed(&g) == 0);
    g.x = b->pad.x;
    g.y = b->pad.y - 24;
    idle(&g, 1);
    g.x = b->pad.x;
    g.y = b->pad.y;
    g.vx = g.vy = 0;
    idle(&g, 1);
    assert(speed(&g) > 50);
    g.on_pad = false;
    g.vy = -90;
    idle(&g, 1);
    assert(speed(&g) < 90);
    puts("PASS booster edge hysteresis, re-entry and cruise cap");
    g = fixture(16);
    b = boards + 16;
    Wall a = slider(&g);
    idle(&g, 100);
    Wall z = slider(&g);
    assert(a.r != z.r || a.b != z.b);
    g.x = b->shutter.x;
    g.y = b->shutter.y;
    idle(&g, 115);
    assert(g.phase < 130 && g.page == PLAY);
    g = fixture(3);
    b = boards + 3;
    Wall w = b->wall[b->spring];
    g.x = (w.x + w.r) / 2;
    g.y = (w.y + w.b) / 2;
    if (w.r - w.x > w.b - w.y) {
        g.y = w.y - 8;
        g.vy = 100;
    } else {
        g.x = w.x - 8;
        g.vx = 100;
    }
    idle(&g, 1);
    assert(g.sound[CONTACT] == BOUNCE && speed(&g) > 80);
    Synth left = {.speed = 25}, right = {.speed = 165};
    int16_t x[800], y[800];
    mix_audio(&left, mix_config(0, 0, 8), x, 800);
    mix_audio(&right, mix_config(0, 0, 8), y, 800);
    int lo = 0, hi = 0;
    for (int i = 0; i < 800; i++) {
        lo += abs(x[i]);
        hi += abs(y[i]);
    }
    assert(hi > lo * 3 && lo > 0 && left.roll != right.roll);
    puts("PASS gate, key, pulse, magnet and counter-tilt, ice, sand, boost, reversing slider, rebound, "
         "rolling sound");
}
static void score_checks(void) {
    Save s = completed();
    s.date = 20240101;
    s.daily_best = 800;
    s.streak = 14;
    s.skin = 5;
    s.magic = STAR_MAGIC;
    memset(s.timed, 0xaa, sizeof s.timed);
    assert(!load_record(&s, 211));
    assert(load_record(&s, 212) && s.skin == 5 && s.streak == 14 && s.daily_best == 800);
    for (int i = 0; i < COUNT; i++)
        assert(!s.timed[i] && !s.mirror[i] && s.best[i] == 9999);
    s.timed[0] = 2001;
    assert(!valid_save(&s));
    s.timed[0] = 0;
    s.mirror[1] = 600000;
    assert(!valid_save(&s));
    s.mirror[1] = 0;
    Game g;
    for (int k = 0; k < 2; k++) {
        Mode m = k ? MIRROR : TIMED;
        enter_mode(&g, &s, m);
        finish_run(&g, 6);
        assert(g.new_best && g.dirty);
        assert(race_times(&g.save, m)[0] == (unsigned)g.elapsed);
        assert(!k ? !g.save.mirror[0] : g.save.timed[0] == s.timed[0]);
        s = g.save;
        enter_mode(&g, &s, m);
        idle(&g, 250);
        assert(g.page == PLAY);
        // Resume after device re-zeroing and replay more slowly.
        key(&g, UP);
        finish_run(&g, 0);
        assert(!g.new_best && !g.dirty && memcmp(&s, &g.save, sizeof s) == 0);
    }
    puts("PASS 212-byte upgrade, invalid times, independent fastest records, slower retry skips storage");
}
static void paint_checks(void) {
    Game g;
    Save s = completed();
    init_game(&g, &s);
    frame(&g);
    for (int i = 0; i < 5; i++) {
        unsigned long long last = bytes;
        key(&g, DOWN);
        frame(&g);
        assert(bytes - last == 2 * 176 * 26 * 2);
    }
    press(&g, 3);
    assert(g.page == MORE);
    frame(&g);
    for (int i = 0; i < 5; i++) {
        unsigned long long last = bytes;
        key(&g, DOWN);
        frame(&g);
        assert(bytes - last == 2 * 176 * 26 * 2);
    }
    key(&g, UP);
    key(&g, OK);
    assert(g.page == HOME);
    press(&g, 2);
    frame(&g);
    for (int i = 0; i < 5; i++) {
        key(&g, DOWN);
        frame(&g);
    }
    key(&g, UP);
    key(&g, OK);
    press(&g, 1);
    frame(&g);
    for (int i = 0; i < 33; i++) {
        int old = g.cursor;
        unsigned long long last = bytes;
        key(&g, UP);
        frame(&g);
        if (g.cursor / 16 == old / 16)
            assert(bytes - last < 24000);
    }
    g = fixture(0);
    frame(&g);
    unsigned long long last = bytes;
    for (int t = 0; t < 500; t++) {
        tick(&g, true, t % 81 - 40, t % 69 - 34, -8192);
        frame(&g);
    }
    assert(bytes - last == 5 * 50 * 18 * 2);
    printf("PASS 500 noisy stationary ticks: %llu bytes, five timer windows, zero ball redraws; menus "
           "and grid match full frames\n",
           bytes - last);
    enter_mode(&g, &s, TIMED);
    int beeps = 0;
    for (int t = 1; t <= 2052; t++) {
        g.sound[ALERT] = SILENT;
        idle(&g, 1);
        if (g.sound[ALERT] == COUNTDOWN)
            beeps++;
        if (t == 1551)
            snap(&g, "countdown");
        if (t % 7 == 0)
            frame(&g);
    }
    assert(g.page == FAILED && beeps == 5);
    g = fixture(26);
    idle(&g, 249);
    snap(&g, "warning");
    assert(pulse(&g) == 2);
    g = fixture(26);
    const Point p = boards[26].hole[1];
    idle(&g, 240);
    g.x = p.x;
    g.y = p.y;
    g.sound[ALERT] = SILENT;
    idle(&g, 1);
    assert(g.sound[ALERT] == WARNING && g.page == PLAY);
    for (int i = 0; i < 55; i++) {
        idle(&g, 1);
        frame(&g);
    }
    assert(g.page == FALL);
    for (int m = 0; m < 2; m++) {
        if (m) {
            enter_mode(&g, &s, MIRROR);
            idle(&g, 55);
        } else
            g = fixture(0);
        frame(&g);
        Point a = boards[0].gems[0];
        g.x = a.x;
        g.y = a.y;
        idle(&g, 1);
        for (int t = 0; t < 25; t++) {
            frame(&g);
            idle(&g, 1);
        }
        frame(&g);
        assert(g.collected == 1 && !g.sparkle);
    }
    puts("PASS five audible ticks, open-pit warning, normal and mirrored HUD pickup flight");
}

int main(void) {
    score_checks();
    paint_checks();
    skins();
    mechanics();
    trials();
}
