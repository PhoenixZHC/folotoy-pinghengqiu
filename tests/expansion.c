#include "game.h"
#include "journal.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "display_test.h"
static Save completed(void) {
    Save s = {.magic = SAVE_MAGIC, .current = 31, .unlocked = 31, .audio = 2, .sensitivity = 1};
    for (int i = 0; i < COUNT; i++) {
        s.stars[i] = s.album[i] = 7;
        s.best[i] = 9999;
    }
    return s;
}
static void choose(Game *g, int n) {
    while (n-- > 0)
        key(g, DOWN);
    key(g, OK);
}
// Feed exactly the same tilt samples to the RV32 replay.
static FILE *tape;
static void begin_tape(int level) {
    char path[100];
    snprintf(path, sizeof path, "simulator/build/side%d.txt", level);
    tape = fopen(path, "w");
    assert(tape);
}
static void end_tape(const Game *g) {
    if (!tape)
        return;
    fprintf(tape, "clear %d %d %d %d\n", g->elapsed, g->save.seals, g->save.score[g->level],
            (int)g->save.travel);
    assert(!fclose(tape));
    tape = NULL;
}
static void idle(Game *g, int n) {
    if (tape)
        fprintf(tape, "wait %d\n", n);
    while (n-- > 0)
        tick(g, true, 0, 0, -8192);
}
static Game begin(int n) {
    Save s = completed();
    s.current = n;
    Game g;
    init_game(&g, &s);
    key(&g, OK);
    idle(&g, 55);
    assert(g.page == PLAY && g.level == n);
    return g;
}
static bool aim(Game *g, Point p) {
    float dx = p.x - g->x, dy = p.y - g->y;
    float ax = dx * 8 - g->vx, ay = dy * 8 - g->vy;
    float k = fminf(1, 62 / fmaxf(1, hypotf(ax, ay))) * 23;
    int x = ax * k, y = ay * k;
    if (tape)
        fprintf(tape, "%d %d\n", x, y);
    tick(g, true, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
    return hypotf(dx, dy) < 4.3f;
}
static void walk(Game *g, const Point *path, bool reverse, bool paint) {
    int end = 0;
    while (path[end + 1].x)
        end++;
    assert(end > 0);
    int i = reverse ? end - 1 : 1;
    for (int t = 0; t < 12000 && g->page == PLAY && !g->warp; t++) {
        if (paint && t % 9 == 0)
            frame(g);
        if (aim(g, path[i])) {
            if ((reverse && i == 0) || (!reverse && i == end))
                return;
            i += reverse ? -1 : 1;
        }
    }
    if (g->page == PLAY && !g->warp) {
        fprintf(stderr, "No progress on %d toward %d,%d from %.1f,%.1f\n", g->level + 1, path[i].x,
                path[i].y, g->x, g->y);
        abort();
    }
}
static void finish(Game *g, bool paint) {
    if (g->page == ZERO)
        idle(g, 55);
    walk(g, route[g->level], false, paint);
    if (g->page != FALL || !g->scoring)
        fprintf(stderr, "clear failed %d mode %d page %d at %.1f %.1f\n", g->level + 1, g->mode, g->page,
                g->x, g->y);
    assert(g->page == FALL && g->scoring && !g->misses);
    idle(g, 24);
    assert(g->page == CLEAR && valid_save(&g->save));
    end_tape(g);
    if (paint)
        frame(g);
}
static void pockets(void) {
    int seals = 0, blue = 0, plates = 0;
    Save s = completed();
    for (int i = 0; i < COUNT; i++) {
        const Board *b = boards + i;
        if (b->blue_a.x) {
            for (int side = 1; side <= 2; side++) {
                Game g = begin(i);
                if (i == 9 && side == 1)
                    snap(&g, "blue");
                if (i == 9 && side == 1)
                    begin_tape(i);
                walk(&g, tours[i * 6 + side], false, true);
                assert(g.warp == 36 && g.blue_lock);
                idle(&g, 95);
                Point p = side == 1 ? b->blue_b : b->blue_a;
                assert(g.page == PLAY && !g.warp && g.x == p.x && g.y == p.y && g.blue_lock);
                if (tape)
                    fprintf(tape, "land %d %d\n", p.x, p.y);
                const Point *out = tours[i * 6 + 3 - side];
                int n = 0;
                while (out[n + 1].x)
                    n++;
                for (int t = 0; t < 300 && g.blue_lock; t++)
                    aim(&g, out[n - 1]);
                assert(!g.blue_lock);
                for (int t = 0; t < 400 && !g.warp; t++)
                    aim(&g, p);
                assert(g.warp == 36);
                idle(&g, 60);
                walk(&g, tours[i * 6 + side], true, true);
                finish(&g, true);
                blue++;
            }
        }
        if (b->plate.x) {
            Game g = begin(i);
            Game blocked = g;
            int dx = b->axis ? 1 : 0, dy = 1 - dx;
            blocked.x = b->rail.x - 12 * dx;
            blocked.y = b->rail.y - 12 * dy;
            blocked.vx = 150 * dx;
            blocked.vy = 150 * dy;
            idle(&blocked, 1);
            assert((blocked.x - b->rail.x) * dx + (blocked.y - b->rail.y) * dy <= -10.99f);
            assert(blocked.vx * dx + blocked.vy * dy < 0 && !blocked.pressed);
            if (i == 5)
                begin_tape(i);
            walk(&g, tours[i * 6 + 4], false, true);
            assert(g.pressed);
            if (i == 5)
                snap(&g, "open_rail");
            if (tape)
                fputs("screen open_rail\n", tape);
            const Point *leg = tours[i * 6 + 5];
            walk(&g, leg, false, true);
            assert(g.bonus);
            int points = g.points;
            idle(&g, 4);
            assert(g.points == points);
            walk(&g, leg, true, true);
            walk(&g, tours[i * 6 + 4], true, true);
            finish(&g, true);
            assert(g.save.score[i] >= points);
            plates++;
        }
        if (b->seal.x) {
            Game g;
            s.current = i;
            init_game(&g, &s);
            key(&g, OK);
            idle(&g, 55);
            if (i == 7)
                snap(&g, "relic");
            if (i == 7)
                begin_tape(i);
            walk(&g, tours[i * 6], false, true);
            assert(g.stamped && !(g.save.seals & (1 << (i / 8))));
            walk(&g, tours[i * 6], true, true);
            finish(&g, true);
            assert(g.save.seals & (1 << (i / 8)));
            s = g.save;
            if (i == 7)
                snap(&g, "relic_win");
            seals++;
        }
    }
    assert(s.seals == 15 && seals == 4 && blue == 8 && plates == 8);
    printf("PASS %d seal runs, %d two-way round trips and %d switch runs, all via tilt to goal\n", seals,
           blue, plates);
}
static void lab(Game *g, const Save *s) {
    init_game(g, s);
    choose(g, 3);
    choose(g, 0);
    choose(g, 4);
    assert(g->page == LAB);
}
static void verify_order(const Game *g) {
    uint32_t seen = 0;
    for (int i = 0; i < COUNT; i++) {
        assert(g->order[i] < COUNT);
        seen |= 1u << g->order[i];
    }
    assert(seen == UINT32_MAX && g->order[0] == g->level);
}
static void permutations(void) {
    Save s = completed();
    unsigned first = 0;
    for (int trial = 0; trial < 4096; trial++) {
        Game g;
        lab(&g, &s);
        g.rng = trial;
        choose(&g, 4);
        verify_order(&g);
        first |= 1u << g.level;
        uint8_t copy[COUNT];
        memcpy(copy, g.order, COUNT);
        idle(&g, 55);
        key(&g, OK);
        choose(&g, 2);
        assert(g.page == ZERO && !g.stage && memcmp(g.order, copy, COUNT));
        verify_order(&g);
    }
    assert(first == UINT32_MAX);
    puts("PASS 4096 expedition shuffles and restarts, 32 distinct first boards");
}
static void modes(void) {
    permutations();
    Save s = completed();
    Game g;
    for (int d = 0; d < 4; d++)
        for (int a = 0; a < 4; a++)
            for (int b = 0; b < 4; b++)
                for (int n = 0; n < COUNT; n++) {
                    lab(&g, &s);
                    for (int i = 0; i < a; i++)
                        key(&g, OK);
                    key(&g, DOWN);
                    for (int i = 0; i < b; i++)
                        key(&g, OK);
                    key(&g, DOWN);
                    for (int k = 0; k < d; k++)
                        key(&g, OK);
                    key(&g, DOWN);
                    if (a == 1 && b == 2 && n == 0 && d == 2)
                        snap(&g, "lab");
                    key(&g, OK);
                    choose(&g, n);
                    assert(g.level == n && g.mode == CUSTOM);
                    int terrain = ICE | SAND | BOOST, field = MAGNET | BREATH;
                    int surfaces[] = {boards[n].flags & terrain, ICE, SAND, BOOST};
                    int hazards[] = {boards[n].flags & field, MAGNET, BREATH, MAGNET | BREATH};
                    int limits[] = {0, 2000, 3500, 6000};
                    assert((g.flags & terrain) == surfaces[a] && (g.flags & field) == hazards[b] &&
                           g.limit == limits[d]);
                    assert(has_deadline(&g) == (d != 0));
                    if (a == 1 && b == 2 && n == 4 && d == 2) {
                        idle(&g, 55);
                        snap(&g, "custom");
                    }
                    finish(&g, false);
                    assert(g.save.best[n] == s.best[n] && !g.save.timed[n] && !g.save.mirror[n]);
                    key(&g, OK);
                    assert(g.page == LAB);
                }
    lab(&g, &s);
    choose(&g, 4);
    unsigned seen = 0;
    for (int i = 0; i < COUNT; i++) {
        assert(g.mode == RUSH && g.stage == i && !(seen & (1u << g.level)));
        seen |= 1u << g.level;
        if (!i) {
            idle(&g, 55);
            snap(&g, "rush");
        }
        finish(&g, true);
        assert(g.save.rush == i + 1 && g.save.streak == 0);
        key(&g, OK);
    }
    assert(g.page == FINALE && seen == 0xffffffffu);
    snap(&g, "rush_win");
    lab(&g, &s);
    choose(&g, 4);
    idle(&g, 55);
    g.x = boards[g.level].hole[0].x;
    g.y = boards[g.level].hole[0].y;
    idle(&g, 25);
    assert(g.page == FAILED && g.save.pits == 1);
    key(&g, OK);
    assert(g.page == ZERO && g.stage == 0 && !g.misses);
    lab(&g, &s);
    frame(&g);
    for (int row = 0; row < 3; row++) {
        for (int k = 0; k < 5; k++) {
            unsigned long long old = bytes;
            key(&g, OK);
            frame(&g);
            assert(bytes - old == 176 * 26 * 2);
        }
        key(&g, DOWN);
        frame(&g);
    }
    key(&g, OK);
    frame(&g);
    key(&g, DOWN);
    frame(&g);
    key(&g, OK);
    idle(&g, 51);
    assert(g.limit == 2000 && has_deadline(&g));
    idle(&g, 1999);
    frame(&g);
    key(&g, OK);
    idle(&g, 100);
    key(&g, OK);
    idle(&g, 13);
    frame(&g);
    assert(g.page == FAILED && !g.save.timed[1]);
    key(&g, OK);
    assert(g.page == ZERO && g.level == 1 && g.limit == 2000);
    puts("PASS 2048 custom combinations and 32 distinct expedition stages, independent records, defeat "
         "and restart");
}
static void mechanisms(void) {
    int glass = 0, bridges = 0, arms = 0, push = 0;
    for (int i = 0; i < COUNT; i++) {
        const Board *b = boards + i;
        if (b->glass >= 0) {
            Game g = begin(i);
            Point p = b->hole[b->glass];
            g.x = p.x;
            g.y = p.y;
            idle(&g, 1);
            frame(&g);
            assert(g.cracked && !g.broken && g.page == PLAY);
            g.x = b->start.x;
            g.y = b->start.y;
            idle(&g, 2);
            frame(&g);
            assert(g.broken);
            g.x = p.x;
            g.y = p.y;
            idle(&g, 1);
            assert(g.page == FALL && !g.scoring);
            idle(&g, 24);
            frame(&g);
            assert(!g.broken && !g.cracked && g.misses == 1);
            glass++;
        }
        if (b->bridge >= 0) {
            Game g = begin(i);
            Point p = b->hole[b->bridge];
            idle(&g, 146);
            assert(bridge_frame(&g) == 5);
            if (i == 4)
                snap(&g, "bridge");
            g.x = p.x;
            g.y = p.y;
            idle(&g, 160);
            assert(g.page == PLAY && bridge_frame(&g) == 6);
            key(&g, OK);
            idle(&g, 120);
            assert(bridge_frame(&g) == 6);
            key(&g, OK);
            idle(&g, 62);
            assert(g.page == FALL && !g.scoring);
            bridges++;
        }
        if (b->rotor.x) {
            Game g = begin(i);
            const Point *path = tours[i * 6 + 3];
            int n = 0;
            while (path[n + 1].x)
                n++;
            assert(n > 0);
            Point p = b->rotor, prev = path[n - 1];
            int dx = (prev.x > p.x) - (prev.x < p.x), dy = (prev.y > p.y) - (prev.y < p.y);
            assert(abs(dx) + abs(dy) == 1);
            g.clock = dx ? 64 : 0;
            g.x = p.x + dx * 8 + dy * 5;
            g.y = p.y + dy * 8 - dx * 5;
            idle(&g, 1);
            assert((g.x - p.x) * dx + (g.y - p.y) * dy >= 9.9f && g.vx * dx + g.vy * dy > 0);
            arms++;
        }
        if (b->repel >= 0) {
            Game g = begin(i);
            Point p = b->hole[b->repel];
            int tested = 0;
            for (int k = 0; k < 4; k++) {
                int dx = (k == 0) - (k == 1), dy = (k == 2) - (k == 3);
                g = begin(i);
                g.x = p.x + dx * 11;
                g.y = p.y + dy * 11;
                if (g.x < 21 || g.x > 219 || g.y < 51 || g.y > 285)
                    continue;
                bool clear = true;
                for (int j = 0; j < b->nw; j++) {
                    Wall w = b->wall[j];
                    if (g.x > w.x - 9 && g.x < w.r + 9 && g.y > w.y - 9 && g.y < w.b + 9)
                        clear = false;
                }
                if (!clear)
                    continue;
                idle(&g, 1);
                assert(g.page == PLAY && g.vx * dx + g.vy * dy > 0);
                tested++;
            }
            assert(tested);
            push++;
        }
    }
    Game g = begin(0);
    for (int i = 0; i < 3; i++) {
        Point p = boards[0].gems[i];
        g.x = p.x;
        g.y = p.y;
        idle(&g, 1);
        frame(&g);
        if (i == 1) {
            key(&g, OK);
            idle(&g, 1200);
            key(&g, OK);
            idle(&g, 12);
        }
    }
    assert(g.points == 6 && g.longest == 3);
    snap(&g, "combo");
    g.x = boards[0].goal.x;
    g.y = boards[0].goal.y;
    idle(&g, 25);
    assert(g.save.chain == 3 && g.save.score[0] == 6);
    g = begin(0);
    g.x = boards[0].gems[0].x;
    g.y = boards[0].gems[0].y;
    idle(&g, 802);
    g.x = boards[0].gems[1].x;
    g.y = boards[0].gems[1].y;
    idle(&g, 1);
    assert(g.points == 2 && g.longest == 1);
    printf("PASS %d bridges, %d breakable tiles, %d arms, %d repulsors and timed combos\n", bridges,
           glass, arms, push);
}
static void books(void) {
    Save s = completed();
    Game g;
    init_game(&g, &s);
    choose(&g, 3);
    choose(&g, 1);
    snap(&g, "logbook");
    key(&g, DOWN);
    snap(&g, "grades");
    key(&g, DOWN);
    snap(&g, "badges");
    key(&g, DOWN);
    snap(&g, "empty_days");
    key(&g, OK);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    key(&g, UP);
    key(&g, UP);
    key(&g, OK);
    for (int i = 0; i < 3; i++)
        key(&g, DOWN);
    snap(&g, "guide4");
    key(&g, DOWN);
    snap(&g, "guide5");
    key(&g, DOWN);
    snap(&g, "guide6");
    s.magic = RACE_MAGIC;
    s.date = 20251231;
    s.daily_best = 456;
    assert(load_record(&s, 468) && s.dates[0] == 20251231 && s.times[0] == 456);
    for (int i = 1; i <= 31; i++) {
        init_game(&g, &s);
        g.today = 20260100 + i;
        choose(&g, 3);
        choose(&g, 0);
        choose(&g, 3);
        for (int j = 0; j < 4; j++)
            key(&g, OK);
        finish(&g, false);
        key(&g, OK);
        s = g.save;
    }
    assert(s.dates[29] == 20260102 && s.dates[0] == 20260131 && s.clears == 31 && s.travel && s.active);
    unsigned old = s.times[29];
    init_game(&g, &s);
    g.today = 20260102;
    choose(&g, 3);
    choose(&g, 0);
    choose(&g, 3);
    for (int j = 0; j < 4; j++)
        key(&g, OK);
    idle(&g, 205);
    assert(g.save.daily_best == old);
    finish(&g, false);
    assert(!g.new_best && g.save.dates[0] == 20260102 && g.save.times[0] == old);
    s = g.save;
    s.seals = 15;
    s.streak = s.rush = 32;
    s.chain = 3;
    for (int i = 0; i < COUNT; i++) {
        s.score[i] = 6;
        s.timed[i] = s.mirror[i] = 1000;
    }
    assert(complete_album(&s) && valid_save(&s));
    init_game(&g, &s);
    choose(&g, 3);
    choose(&g, 1);
    snap(&g, "statistics");
    key(&g, DOWN);
    snap(&g, "platinum");
    key(&g, DOWN);
    snap(&g, "honors");
    key(&g, DOWN);
    snap(&g, "days");
    for (int i = 0; i < 5; i++)
        key(&g, DOWN);
    snap(&g, "perfect");
    key(&g, DOWN);
    assert(!g.cursor);
    s.dates[1] = s.dates[0];
    assert(!valid_save(&s));
    puts("PASS 468-byte migration, 30 unique daily entries, best preserved, counters, badges, perfect "
         "book");
}
static void storage(void) {
    Slot previous = {.generation = UINT32_MAX, .save = completed()};
    previous.checksum = checksum_slot(&previous);
    Slot latest = {.generation = 0, .save = completed()};
    latest.save.rush = 2;
    latest.checksum = checksum_slot(&latest);
    assert(intact_slot(&previous, sizeof previous) && intact_slot(&latest, sizeof latest));
    assert(newer_slot(0, UINT32_MAX) && !newer_slot(UINT32_MAX, 0) && !newer_slot(1, 1));
    for (size_t i = 0; i < sizeof latest; i++) {
        assert(!intact_slot(&latest, i));
        for (int bit = 1; bit < 256; bit *= 2) {
            Slot corrupted = latest;
            ((unsigned char *)&corrupted)[i] ^= bit;
            assert(!intact_slot(&corrupted, sizeof corrupted));
        }
    }
    latest.save.rush = 33;
    latest.checksum = checksum_slot(&latest);
    assert(!intact_slot(&latest, sizeof latest));
    puts("PASS save slots, generation wrap, 768 truncations, 6144 single-bit faults and invalid payload");
}
int main(void) {
    storage();
    books();
    modes();
    pockets();
    mechanisms();
}
