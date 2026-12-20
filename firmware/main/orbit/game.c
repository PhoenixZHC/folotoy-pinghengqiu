#include "game.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#define R 8.0f
#define MAX_TIME 599999
static float clip(float x, float lo, float hi) {
    return x < lo ? lo : x > hi ? hi : x;
}
static float sq(float v) {
    return v * v;
}
static void page(Game *g, Page p) {
    if (p == OPTIONS)
        g->from_pause = g->page == PAUSE;
    g->editing = false;
    g->page_serial++;
    g->page = p;
    g->ticks = 0;
    g->cursor = 0;
}
void begin_motion_check(Game *g) {
    page(g, MOTION_CHECK);
    g->sensor_issue = MOTION_PENDING;
}
void update_motion_check(Game *g, MotionStatus status) {
    if (g->page != MOTION_CHECK || g->sensor_issue == MOTION_ABSENT)
        return;
    if (status == MOTION_READY) {
        g->sensor_issue = status;
        page(g, HOME);
    } else if (g->ticks >= 30) {
        // Keep manual retry feedback legible even on a quick negative probe.
        g->sensor_issue = status;
    }
}
int tally(const uint8_t *bits) {
    int count = 0;
    for (int i = 0; i < COUNT; i++)
        for (int k = 0; k < 3; k++)
            count += (bits[i] >> k) & 1;
    return count;
}
static int days(int y, int m) {
    return m == 2 ? 28 + (y % 4 == 0) : 30 + ((0xad5 >> (m - 1)) & 1);
}
static bool calendar(uint32_t d) {
    int m = d / 100 % 100;
    return d >= 20000101 && d <= 20991231 && m >= 1 && m <= 12 && d % 100 > 0 &&
           (int)(d % 100) <= days(d / 10000, m);
}
int speed(const Game *g) {
    return g->page == PLAY && !g->warp && !g->lock ? (int)sqrtf(sq(g->vx) + sq(g->vy)) : 0;
}
int time_left(const Game *g) {
    return has_deadline(g) ? ((g->limit - g->elapsed + 99) / 100) * 100 : g->elapsed;
}
const uint32_t *race_times(const Save *s, Mode mode) {
    return mode == TIMED ? s->timed : mode == MIRROR ? s->mirror : s->best;
}
static int limit_for(int n) {
    return 2000 + 500 * (n / 8);
}
int badge_mask(const Save *s) {
    bool flawless = false, timed = true, mirror = true;
    for (int i = 0; i < COUNT; i++) {
        flawless |= !!(s->stars[i] & 2);
        timed &= !!s->timed[i];
        mirror &= !!s->mirror[i];
    }
    return (s->best[0] != 0) | (flawless << 1) | ((s->chain == 3) << 2) | ((s->seals == 15) << 3) |
           ((tally(s->album) == 96) << 4) | ((tally(s->stars) == 96) << 5) | (timed << 6) |
           (mirror << 7) | ((s->streak == 32) << 8) | ((s->rush == 32) << 9);
}
bool complete_album(const Save *s) {
    return badge_mask(s) == 1023 && (s->daily_best || s->times[0]);
}
int book_pages(const Save *s) {
    int n = 0;
    while (n < 30 && s->dates[n])
        n++;
    return 3 + (n ? (n + 5) / 6 : 1) + complete_album(s);
}
static uint32_t sum_stat(uint32_t v, uint32_t extra) {
    return extra > UINT32_MAX - v ? UINT32_MAX : v + extra;
}
// Counters are committed in batches. Only the storage task touches flash.
void bank_stats(Game *g) {
    if (!(g->active || g->clears || g->pits))
        return;
    Save *s = &g->save;
    s->clears = sum_stat(s->clears, g->clears);
    s->pits = sum_stat(s->pits, g->pits);
    s->active = sum_stat(s->active, g->active);
    s->travel = sum_stat(s->travel, (uint32_t)g->travel);
    g->active = g->clears = g->pits = 0;
    g->travel = 0;
    g->dirty = true;
}
uint32_t daily_time(const Save *s, uint32_t date) {
    if (s->date == date)
        return s->daily_best;
    for (int i = 0; i < 30 && s->dates[i]; i++)
        if (s->dates[i] == date)
            return s->times[i];
    return 0;
}
static void record_day(Save *s) {
    if (!s->date || !s->daily_best)
        return;
    int i = 0;
    while (i < 29 && s->dates[i] != s->date)
        i++;
    memmove(s->dates + 1, s->dates, i * sizeof(uint32_t));
    memmove(s->times + 1, s->times, i * sizeof(uint32_t));
    s->dates[0] = s->date;
    s->times[0] = s->daily_best;
}
bool valid_save(const Save *s) {
    if (!s || s->magic != SAVE_MAGIC || s->unlocked >= COUNT || s->current > s->unlocked ||
        s->audio > 2 || s->sensitivity > 2 || s->skin > 8 || s->skin * 12 > tally(s->album) ||
        s->music_volume > MAX_LEVEL + 1 || s->fx_volume > MAX_LEVEL + 1 ||
        (!s->music_volume != !s->fx_volume) || s->streak > COUNT || (s->date && !calendar(s->date)) ||
        s->daily_best > MAX_TIME || (!s->date && s->daily_best))
        return false;
    if (s->english > 1 || s->seals > 15 || s->chain > 3 || s->rush > COUNT ||
        (!s->best[31] && (s->rush || s->dates[0])))
        return false;
    for (int i = 0; i < 30; i++) {
        if (!s->dates[i]) {
            if (s->times[i])
                return false;
            continue;
        }
        if (!calendar(s->dates[i]) || !s->times[i] || s->times[i] > MAX_TIME || (i && !s->dates[i - 1]))
            return false;
        for (int j = 0; j < i; j++)
            if (s->dates[i] == s->dates[j])
                return false;
    }
    for (int i = 0; i < 4; i++)
        if ((s->seals & (1 << i)) && !s->best[8 * i + 7])
            return false;
    for (int i = 0; i < COUNT; i++)
        if (s->score[i] > (boards[i].bonus.x ? 7 : 6) || (!s->best[i] && s->score[i]) ||
            (s->timed[i] > (unsigned)limit_for(i)) || s->mirror[i] > MAX_TIME ||
            (!s->best[COUNT - 1] && (s->timed[i] || s->mirror[i] || s->streak || s->daily_best)) ||
            s->stars[i] > 7 || (s->stars[i] && (!(s->stars[i] & 1) || !s->best[i])) || s->album[i] > 7 ||
            (!s->best[i] && s->album[i]) || (i == s->unlocked && i < COUNT - 1 && s->best[i]) ||
            s->best[i] > MAX_TIME || (i < s->unlocked && !s->best[i]) || (i > s->unlocked && s->best[i]))
            return false;
    return true;
}
bool load_record(Save *s, unsigned length) {
    if (!s)
        return false;
    if (length == offsetof(Save, seals) && s->magic == RACE_MAGIC) {
        memset((uint8_t *)s + length, 0, sizeof *s - length);
        s->magic = SAVE_MAGIC;
        record_day(s);
    } else if (length == offsetof(Save, timed) && s->magic == STAR_MAGIC) {
        memset((uint8_t *)s + length, 0, sizeof *s - length);
        s->magic = SAVE_MAGIC;
        record_day(s);
    } else if ((length == offsetof(Save, album) && s->magic == LEGACY_MAGIC) ||
               (length == offsetof(Save, stars) && s->magic == ALBUM_MAGIC)) {
        memset((uint8_t *)s + length, 0, sizeof *s - length);
        for (int i = 0; i < COUNT; i++)
            s->stars[i] = !!s->best[i];
        s->magic = SAVE_MAGIC;
    } else if (length != sizeof *s)
        return false;
    return valid_save(s);
}
void init_game(Game *g, const Save *s) {
    *g = (Game){
        .save = {.magic = SAVE_MAGIC, .audio = 2, .sensitivity = 1}, .battery = -1, .rng = 0xbde4751u};
    if (valid_save(s)) {
        g->save = *s;
    }
    g->level = g->save.current;
}
static void spawn(Game *g) {
    Point a = boards[g->level].start;
    g->x = a.x;
    g->y = a.y;
    g->vx = g->vy = g->tx = g->ty = 0;
    g->quiet = 0;
    g->spin_x = g->spin_y = 0;
    g->broken = g->cracked = g->blue_lock = false;
    g->chain = g->chain_window = g->toast_time = g->sparks = 0;
    g->on_pad = false;
    g->lock = 22;
    g->recovering = g->misses > 0;
    g->warp = g->sparkle = 0;
    g->hit_cd = 0;
    g->scoring = false;
}
static void calibrate(Game *g, bool resume) {
    page(g, ZERO);
    g->view_x = g->view_y = g->view_clock = 0;
    g->tilt = (Point){0};
    g->still = g->fresh = g->stale = 0;
    g->resume = resume;
    g->quiet = 0;
    g->trim_x = g->trim_y = 0;
    g->pose = 0;
    g->signal_lost = false;
    g->cx = g->cy = g->tx = g->ty = g->vx = g->vy = 0;
}
static void start(Game *g, int n) {
    if (g->mode == RUSH)
        n = g->order[g->stage];
    g->flags = boards[n].flags;
    g->stamped = g->pressed = g->bonus = false;
    g->points = g->longest = 0;
    if (g->mode == CUSTOM || g->mode == RUSH) {
        uint32_t variation = (g->shuffle + g->stage) * 2654435761u;
        int floor = g->mode == RUSH ? 1 + (int)((variation >> 9) % 3) : g->ground;
        int field = g->mode == RUSH ? 1 + (int)((variation >> 17) % 3) : g->field_type;
        if (floor)
            g->flags = (g->flags & ~(ICE | SAND | BOOST)) | (int[]){0, ICE, SAND, BOOST}[floor];
        if (field)
            g->flags =
                (g->flags & ~(MAGNET | BREATH)) | (int[]){0, MAGNET, BREATH, MAGNET | BREATH}[field];
    }
    g->unlocked = false;
    g->clock = g->phase = g->reward = 0;
    g->limit = g->mode == CUSTOM ? (int[]){0, 2000, 3500, 6000}[g->deadline] : limit_for(n);
    g->award = 0;
    g->earned = 0;
    if (g->mode == DAILY) {
        uint32_t seed = (uint32_t)g->date * 2654435761u;
        g->flags = (g->flags & ~(ICE | SAND | BOOST)) | (int[]){ICE, SAND, BOOST}[(seed >> 8) % 3] |
                   ((seed & 256) ? MAGNET : BREATH);
        g->phase = g->clock = seed % 240;
        g->rng = seed;
    }
    g->collected = 0;
    g->level = n;
    g->elapsed = g->misses = 0;
    g->new_best = false;
    spawn(g);
    calibrate(g, false);
}
static void restart(Game *g) {
    if (g->mode == RUSH) {
        g->stage = 0;
        // Fisher-Yates. Use the high bits of each draw for the bounded index.
        for (int i = 0; i < COUNT; i++)
            g->order[i] = i;
        for (int i = COUNT - 1; i > 0; i--) {
            g->rng = g->rng * 1664525u + 1013904223u;
            int j = (int)(((uint64_t)g->rng * (i + 1)) >> 32);
            uint8_t tmp = g->order[j];
            g->order[j] = g->order[i];
            g->order[i] = tmp;
        }
        g->shuffle = g->rng;
    }
    start(g, g->mode == LIFE ? 0 : g->level);
}
static void home(Game *g) {
    bank_stats(g);
    if (g->mode == DAILY)
        g->rng = g->before_daily;
    g->mode = CLASSIC;
    page(g, HOME);
    g->level = g->save.current;
}
static int cycle(int n, int base, int count, int dir) {
    return base + (n - base + count + dir) % count;
}
static void change_date(Game *g, int dir) {
    int y = g->date / 10000, m = g->date / 100 % 100, d = g->date % 100;
    if (g->field == 0)
        y = cycle(y, 2000, 100, dir);
    if (g->field == 1)
        m = cycle(m, 1, 12, dir);
    if (g->field == 2)
        d = cycle(d, 1, days(y, m), dir);
    if (d > days(y, m))
        d = days(y, m);
    g->date = 10000 * y + 100 * m + d;
}
static void store_mix(Game *g, bool enabled, int music, int fx) {
    g->save.music_volume = music + 1;
    g->save.fx_volume = fx + 1;
    g->save.audio = enabled ? 2 : 0;
    g->dirty = true;
}
static void adjust_volume(Game *g, Key k) {
    if (k == OK) {
        if (g->preview != saved_volume(&g->save, g->cursor))
            store_mix(g, audible(g), volume(g, 1), volume(g, 2));
        g->editing = false;
        g->sound[CONTACT] = TAP;
        return;
    }
    if (k == UP && g->preview < MAX_LEVEL)
        g->preview++;
    if (k == DOWN && g->preview > 0)
        g->preview--;
    if (g->cursor == 2) {
        g->sound[ITEM] = PICKUP;
        g->force[ITEM] = 1;
    }
}
void key(Game *g, Key k) {
    if (g->page == MOTION_CHECK) {
        if (k == OK && can_retry_motion(g))
            begin_motion_check(g);
        return;
    }
    if (g->page == OPTIONS && g->editing) {
        adjust_volume(g, k);
        return;
    }
    if (g->page == FALL)
        return;
    int dir = k == UP ? -1 : 1;
    if (k != OK) {
        int size = 0;
        switch (g->page) {
        case TRIALS:
            size = g->save.best[31] ? 6 : 0;
            break;
        case LOGBOOK:
            size = book_pages(&g->save);
            break;
        case LAB:
            size = 6;
            break;
        case SKINS:
            size = 10;
            break;
        case FAILED:
            size = 2;
            break;
        case DATE_PICK:
            if (g->field < 3)
                change_date(g, dir);
            else
                size = 3;
            break;
        case HOME:
        case MORE:
        case PAUSE:
        case OPTIONS:
            size = 5;
            break;
        case SELECTOR:
            size = g->save.unlocked + 2;
            break;
        case CLEAR:
            size = g->mode == DAILY || g->mode == CUSTOM ? 2 : 3;
            break;
        case PLAY:
            if (k == UP)
                calibrate(g, true);
            else
                page(g, PAUSE);
            break;
        case FAULT:
        case ZERO:
            home(g);
            break;
        case GUIDE:
            size = 6;
            break;
        default:
            return;
        }
        if (size)
            g->cursor = (g->cursor + size + dir) % size;
        g->sound[CONTACT] = TAP;
        return;
    }
    int c = g->cursor;
    g->sound[CONTACT] = TAP;
    switch (g->page) {
    case HOME:
        if (!c)
            start(g, g->save.current);
        if (c == 1) {
            page(g, SELECTOR);
            g->cursor = g->save.current;
        }
        if (c == 2)
            page(g, OPTIONS);
        if (c == 3)
            page(g, MORE);
        if (c == 4) {
            g->save.english ^= 1;
            g->dirty = true;
        }
        break;
    case MORE:
        if (!c)
            page(g, TRIALS);
        if (c == 1)
            page(g, LOGBOOK);
        if (c == 2) {
            page(g, SKINS);
            g->cursor = g->save.skin;
        }
        if (c == 3)
            page(g, GUIDE);
        if (c == 4)
            home(g);
        break;
    case LOGBOOK:
        home(g);
        break;
    case LAB:
        if (c == 0)
            g->ground = (g->ground + 1) % 4;
        if (c == 1)
            g->field_type = (g->field_type + 1) % 4;
        if (c == 2)
            g->deadline = (g->deadline + 1) % 4;
        if (c == 3) {
            g->mode = CUSTOM;
            page(g, SELECTOR);
        }
        if (c == 4) {
            g->mode = RUSH;
            restart(g);
        }
        if (c == 5) {
            page(g, TRIALS);
            g->cursor = 4;
        }
        break;
    case SKINS:
        if (c == 9)
            home(g);
        else if (c * 12 <= tally(g->save.album)) {
            g->save.skin = c;
            g->dirty = true;
            home(g);
        }
        break;
    case TRIALS:
        if (!g->save.best[31] || c == 5) {
            home(g);
            break;
        }
        if (c == 4) {
            page(g, LAB);
            break;
        }
        g->mode = c + 1;
        if (g->mode == LIFE)
            start(g, 0);
        else if (g->mode == DAILY) {
            // Keep date-seeded portals independent of future expedition shuffles.
            g->before_daily = g->rng;
            page(g, DATE_PICK);
            g->date = calendar(g->today) ? g->today : g->save.date ? (int)g->save.date : 20260101;
            g->field = 0;
        } else
            page(g, SELECTOR);
        break;
    case DATE_PICK:
        if (g->field < 3) {
            g->field++;
            break;
        }
        if (c == 2) {
            home(g);
            break;
        }
        if (c == 1) {
            g->field = 0;
            g->cursor = 0;
            break;
        }
        start(g, ((uint32_t)g->date * 2654435761u) >> 27);
        break;
    case FAILED:
        if (c)
            home(g);
        else
            restart(g);
        break;
    case SELECTOR:
        if (c > g->save.unlocked)
            home(g);
        else
            start(g, c);
        break;
    case GUIDE:
        home(g);
        break;
    case OPTIONS:
        if (!c) {
            int music = volume(g, 1), fx = volume(g, 2);
            if (!music && !fx) {
                music = DEFAULT_MUSIC;
                fx = DEFAULT_FX;
            }
            store_mix(g, !audible(g), music, fx);
        } else if (c <= 2) {
            g->preview = volume(g, c);
            g->editing = true;
            g->sound[CONTACT] = SILENT;
            if (c == 2) {
                g->sound[ITEM] = PICKUP;
                g->force[ITEM] = 1;
            }
        } else if (c == 3) {
            g->save.sensitivity = (g->save.sensitivity + 1) % 3;
            g->dirty = true;
        } else if (g->from_pause)
            page(g, PAUSE);
        else
            home(g);
        break;
    case PLAY:
        page(g, PAUSE);
        break;
    case PAUSE:
        if (!c) {
            if (g->signal_lost || g->stale >= 4)
                calibrate(g, true);
            else {
                page(g, PLAY);
                if (!g->recovering && g->lock < 12)
                    g->lock = 12;
                g->tx = g->ty = 0;
            }
        }
        if (c == 1)
            calibrate(g, true);
        if (c == 2)
            restart(g);
        if (c == 3)
            page(g, OPTIONS);
        if (c == 4)
            home(g);
        break;
    case FAULT:
    case ZERO:
        calibrate(g, g->resume);
        break;
    case CLEAR:
        if (!c) {
            if (g->mode == CUSTOM) {
                bank_stats(g);
                g->mode = CLASSIC;
                page(g, LAB);
                g->cursor = 3;
            } else if (g->mode == RUSH) {
                if (++g->stage == COUNT)
                    page(g, FINALE);
                else
                    start(g, 0);
            } else if (g->mode == DAILY)
                home(g);
            else if (g->level + 1 == COUNT)
                page(g, FINALE);
            else
                start(g, g->level + 1);
        }
        if (c == 1)
            restart(g);
        if (c == 2)
            home(g);
        break;
    case FINALE:
        home(g);
        break;
    default:
        break;
    }
}
// Trap is open, sealed or warning before reopening. Its clock stops on pause.
int pulse(const Game *g) {
    int t = g->clock % 300;
    return t < 120 ? 0 : t < 245 ? 1 : 2;
}
Wall slider(const Game *g) {
    const Board *b = boards + g->level;
    int x = b->shutter.x, y = b->shutter.y, t = g->phase % 260;
    int reach = (int)clip((abs(t - 130) - 54) * .55f, 0, 28);
    return b->vertical ? (Wall){x - 3, y - 17, x + 3, y - 14 + reach}
                       : (Wall){x - 17, y - 3, x - 14 + reach, y + 3};
}
static float distance2(const Game *g, Wall w) {
    return sq(g->x - clip(g->x, w.x, w.r)) + sq(g->y - clip(g->y, w.y, w.b));
}
static Wall door(const Board *b) {
    int x = b->goal.x, y = b->goal.y;
    return (Wall){x - 9, y - 9, x + 9, y + 9};
}
static void impact(Game *g, float nx, float ny, float d, bool spring) {
    g->x += nx * d;
    g->y += ny * d;
    float normal = g->vx * nx + g->vy * ny;
    if (normal >= 0)
        return;
    if (normal < -30 && !g->hit_cd) {
        g->hit_cd = 7;
        g->sound[CONTACT] = spring ? BOUNCE : HIT;
        g->force[CONTACT] = (int)-normal;
        if (g->force[CONTACT] >= 85) {
            g->sparks = 12;
            g->contact = (Point){(int)(g->x - nx * 7), (int)(g->y - ny * 7)};
        }
    }
    float bounce = spring ? .93f : clip((-normal - 25.f) * .003f, .08f, .36f);
    float f = (normal < -25 ? 1.f + bounce : 1.f) * normal;
    g->vx -= f * nx;
    g->vy -= f * ny;
}
// 0-4: retracted or moving. 5/6: traversable, with warning before closing.
int bridge_frame(const Game *g) {
    int t = g->clock % 400;
    return t < 100 ? 0 : t < 150 ? (t - 100) / 10 : t < 310 ? 5 : t < 360 ? 6 : 4 - (t - 360) / 10;
}
Wall shortcut(const Board *b) {
    int x = b->rail.x, y = b->rail.y;
    return b->axis ? (Wall){x - 3, y - 14, x + 3, y + 14} : (Wall){x - 14, y - 3, x + 14, y + 3};
}
static void turnstile(Game *g, Point p) {
    if (!p.x || sq(g->x - p.x) + sq(g->y - p.y) > sq(20))
        return;
    // Project onto the same rotating capsule used by the 16 sprite angles.
    static const float cosines[] = {1,         .980785f, .92388f,  .83147f,  .707107f,  .55557f,
                                    .382683f,  .19509f,  0,        -.19509f, -.382683f, -.55557f,
                                    -.707107f, -.83147f, -.92388f, -.980785f};
    int k = g->clock / 8 % 16;
    float ux = cosines[k], uy = cosines[abs(k - 8)];
    float x = g->x - p.x, y = g->y - p.y, t = clip(x * ux + y * uy, -9, 9);
    x -= ux * t;
    y -= uy * t;
    float dist = sqrtf(x * x + y * y);
    if (dist >= 10)
        return;
    float nx = dist > .001f ? x / dist : -uy, ny = dist > .001f ? y / dist : ux;
    float push = clip(2.45f * t * (ux * ny - uy * nx), 0, 23);
    impact(g, nx, ny, 10 - dist, false);
    float speed = g->vx * nx + g->vy * ny;
    float extra = clip(push - speed, 0, 23);
    g->vx += extra * nx;
    g->vy += extra * ny;
    float v2 = sq(g->vx) + sq(g->vy);
    if (v2 > sq(180)) {
        float k = 180 / sqrtf(v2);
        g->vx *= k;
        g->vy *= k;
    }
}
static void resolve(Game *g, const Board *b) {
    for (int pass = 0; pass < 3; pass++) {
        if (g->x < 12 + R)
            impact(g, 1, 0, 12 + R - g->x, false);
        if (g->x > 228 - R)
            impact(g, -1, 0, g->x - 228 + R, false);
        if (g->y < 42 + R)
            impact(g, 0, 1, 42 + R - g->y, false);
        if (g->y > 294 - R)
            impact(g, 0, -1, g->y - 294 + R, false);
        bool contact = false;
        for (int i = -3; i < b->nw; i++) {
            if (i == -3 && (!b->rail.x || g->pressed))
                continue;
            if ((i == -2 && (!(g->flags & GATE) || g->unlocked)) || (i == -1 && !(g->flags & SLIDER)))
                continue;
            Wall w = i == -3 ? shortcut(b) : i == -2 ? door(b) : i == -1 ? slider(g) : b->wall[i];
            bool spring = (g->flags & SPRING) && i == b->spring;
            if (g->x <= w.x - R || g->x >= w.r + R || g->y <= w.y - R || g->y >= w.b + R)
                continue;
            float x = g->x - clip(g->x, w.x, w.r), y = g->y - clip(g->y, w.y, w.b);
            float d2 = x * x + y * y;
            if (d2 >= R * R)
                continue;
            contact = true;
            if (d2 > 0) {
                float d = sqrtf(d2);
                impact(g, x / d, y / d, R - d, spring);
            } else {
                float d[] = {g->x - w.x, w.r - g->x, g->y - w.y, w.b - g->y};
                int k = 0;
                for (int j = 1; j < 4; j++)
                    if (d[j] < d[k])
                        k = j;
                impact(g, (k == 1) - (k == 0), (k == 3) - (k == 2), R + d[k], spring);
            }
        }
        if (!contact)
            break;
    }
}
static bool enters(Game *g, float ox, float oy, Point p, float r) {
    float dx = g->x - ox, dy = g->y - oy;
    float t = clip(((p.x - ox) * dx + (p.y - oy) * dy) / (dx * dx + dy * dy + 1e-8f), 0, 1);
    return sq(ox + t * dx - p.x) + sq(oy + t * dy - p.y) <= r * r;
}
// Trim only at rest, close to the original calibration, with a hard radial
// limit. Never learn a held command, a blocked ball or a pause as neutral.
static void sample_tilt(Game *g, int ax, int ay) {
    float x = g->cy - ay, y = ax - g->cx;
    if (!g->stale && !g->lock && !g->vx && !g->vy && x * x + y * y < 85.f * 85.f) {
        if (g->quiet < 100)
            g->quiet++;
        else {
            g->trim_x += (x - g->trim_x) * .005f;
            g->trim_y += (y - g->trim_y) * .005f;
            float m = sq(g->trim_x) + sq(g->trim_y);
            if (m > 32.f * 32.f) {
                float k = 32.f / sqrtf(m);
                g->trim_x *= k;
                g->trim_y *= k;
            }
        }
    } else
        g->quiet = 0;
    x = (x - g->trim_x) * (g->mode == MIRROR ? -1 : 1);
    y -= g->trim_y;
    float dx = x - g->tx, dy = y - g->ty;
    float delta = dx * dx + dy * dy;
    float alpha = delta > 650.f * 650.f ? 0.56f : delta < 150.f * 150.f ? 0.25f : .38f;
    g->tx += alpha * dx;
    g->ty += alpha * dy;
}
// Follow the calibrated gravity vector, never the speed of the marble.
// Hysteresis keeps a steady grip from repeatedly invalidating the whole tray.
static int view_axis(int sample, int *smooth, int was) {
    if (sample < 110 && sample > -110)
        sample = 0;
    if (sample > 1890)
        sample = 1890;
    if (sample < -1890)
        sample = -1890;
    *smooth += (sample - *smooth) / 4;
    int delta = *smooth - was * 270;
    if (delta > 174 || delta < -174)
        return (*smooth + (*smooth < 0 ? -135 : 135)) / 270;
    return was;
}
static void track_tray(Game *g) {
    int x = view_axis((int)g->tx, &g->view_x, g->tilt.x);
    int y = view_axis((int)g->ty, &g->view_y, g->tilt.y);
    if (!g->view_clock && (x != g->tilt.x || y != g->tilt.y)) {
        if (x > g->tilt.x + 2)
            x = g->tilt.x + 2;
        if (x < g->tilt.x - 2)
            x = g->tilt.x - 2;
        if (y > g->tilt.y + 2)
            y = g->tilt.y + 2;
        if (y < g->tilt.y - 2)
            y = g->tilt.y - 2;
        g->tilt = (Point){x, y};
        g->view_clock = 4;
    }
    if (g->view_clock)
        g->view_clock--;
}
static void advance(Game *g) {
    const Board *b = &boards[g->level];
    float ax = g->tx, ay = g->ty, mag = sqrtf(ax * ax + ay * ay);
    float power = 0;
    if (mag > 110) {
        float top = (float[]){2700, 2050, 1480}[g->save.sensitivity];
        float fine = clip((mag - 110.f) / 670.0f, 0, 1);
        power = clip((mag - 110) / (top - 110), 0, 1) * 8.f / mag * (1.f - 0.36f * (1.f - fine));
        // Increase braking only when the tilt opposes the current motion.
        float opposed = -(g->vx * ax + g->vy * ay) / mag;
        if (opposed > 8 && mag > 450.f)
            power *= 1.f + 0.18f * clip((opposed - 8.f) / 50.f, 0, 1);
    }
    // A level board settles faster than an actively tilted one.
    float damping = power == 0 ? .928f : .968f - 0.016f * clip((1800.f - mag) / 1100.f, 0, 1);
    g->clock = (g->clock + 1) % 1200000;
    if ((g->flags & BREATH) && g->clock % 300 == 245 &&
        sq(g->x - b->hole[1].x) + sq(g->y - b->hole[1].y) < sq(46) && g->sound[ALERT] != COUNTDOWN)
        g->sound[ALERT] = WARNING;
    if (g->flags & SLIDER) {
        Wall was = slider(g);
        g->phase++;
        // A slip clutch reverses extension while the ball occupies the swept area.
        if (distance2(g, slider(g)) < 64.01f && distance2(g, slider(g)) < distance2(g, was))
            g->phase = 260 - (g->phase - 1);
        g->phase %= 260;
    }
    if (fabsf(g->x - b->pad.x) <= 13 && fabsf(g->y - b->pad.y) <= 13) {
        // Ice keeps its long neutral glide. A deliberate tilt restores some traction.
        if (g->flags & ICE)
            damping = .991f - .01f * clip(mag / 400, 0, 1);
        if (g->flags & SAND)
            damping = .878f;
        if ((g->flags & BOOST) && !g->on_pad) {
            // A pad raises forward speed to cruising speed without stacking kicks.
            float boost = clip(60 - g->vx * b->belt.x - g->vy * b->belt.y, 0, 60);
            g->vx += b->belt.x * boost;
            g->vy += b->belt.y * boost;
        }
        g->on_pad = true;
    } else if (fabsf(g->x - b->pad.x) > 22 || fabsf(g->y - b->pad.y) > 22) {
        g->on_pad = false;
    }
    bool pulling = false;
    if (b->repel >= 0) {
        Point p = b->hole[b->repel];
        float dx = g->x - p.x, dy = g->y - p.y, d2 = dx * dx + dy * dy;
        if (d2 > 1 && d2 < sq(23)) {
            float dist = sqrtf(d2), f = (23 - dist) * .23f / dist;
            g->vx += dx * f;
            g->vy += dy * f;
            pulling = true;
        }
    }
    if (g->flags & MAGNET) {
        float x = b->hole[0].x - g->x, y = b->hole[0].y - g->y, d2 = x * x + y * y;
        if (d2 > 1 && d2 < 29 * 29) {
            float d = sqrtf(d2);
            pulling = true;
            float f = (29 - d) * .16f / d;
            g->vx += x * f;
            g->vy += y * f;
        }
    }
    g->vx = (g->vx + power * ax) * damping;
    g->vy = (g->vy + power * ay) * damping;
    float v2 = sq(g->vx) + sq(g->vy);
    if (v2 > 180 * 180) {
        float s = 180 / sqrtf(v2);
        g->vx *= s;
        g->vy *= s;
    }
    if (!power && v2 < 4 && !pulling)
        g->vx = g->vy = 0;
    float x = g->x, y = g->y;
    g->x += g->vx * .01f;
    g->y += g->vy * .01f;
    turnstile(g, b->rotor);
    resolve(g, b);
    if (g->travel < 1e9f)
        g->travel += sqrtf(sq(g->x - x) + sq(g->y - y));
    if (b->plate.x && !g->pressed && enters(g, x, y, b->plate, 11)) {
        g->pressed = true;
        g->sound[ITEM] = UNLOCK;
        g->toast = 4;
        g->toast_time = 85;
    }
    if (g->pressed && !g->bonus && enters(g, x, y, b->bonus, 10)) {
        g->bonus = true;
        g->force[ITEM] = 1;
        g->points++;
        g->sound[ITEM] = PICKUP;
        g->toast = 5;
        g->toast_time = 85;
    }
    if (b->seal.x && !g->stamped && enters(g, x, y, b->seal, 11)) {
        g->stamped = true;
        g->sound[ITEM] = MEDAL;
        g->toast = 3;
        g->toast_time = 85;
    }
    if (b->glass >= 0 && !g->broken) {
        Point p = b->hole[b->glass];
        if (enters(g, x, y, p, 10))
            g->cracked = true;
        if (g->cracked && sq(g->x - p.x) + sq(g->y - p.y) > sq(13)) {
            g->broken = true;
            if (!g->sound[ITEM])
                g->sound[ITEM] = SHATTER;
        }
    }
    g->spin_x += g->x - x;
    g->spin_y += g->y - y;
    if ((g->flags & GATE) && !g->unlocked && enters(g, x, y, b->key, 12)) {
        g->unlocked = true;
        g->sound[ITEM] = UNLOCK;
    }
    for (int i = 0; i < 3; i++) {
        if (!(g->collected & (1u << i)) && enters(g, x, y, b->gems[i], 12.f)) {
            g->collected |= 1u << i;
            g->chain = g->chain_window ? g->chain + 1 : 1;
            if (g->chain > g->longest)
                g->longest = g->chain;
            g->points += g->chain;
            g->chain_window = 801;
            g->toast = g->chain - 1;
            g->toast_time = 76;
            g->pickup = b->gems[i];
            g->pickup_id = i;
            g->sparkle = 25;
            g->sound[ITEM] = PICKUP;
            g->force[ITEM] = g->chain;
        }
    }
    if (b->blue_a.x) {
        bool a = enters(g, x, y, b->blue_a, 9), z = enters(g, x, y, b->blue_b, 9);
        if (g->blue_lock) {
            if (!enters(g, x, y, b->blue_a, 15) && !enters(g, x, y, b->blue_b, 15))
                g->blue_lock = false;
        } else if (a || z) {
            g->warp_from = a ? b->blue_a : b->blue_b;
            g->warp_to = a ? b->blue_b : b->blue_a;
            g->blue_lock = true;
            g->warp = 36;
            g->vx = g->vy = g->tx = g->ty = 0;
            g->sound[ITEM] = WARP;
            return;
        }
    }
    if (b->portal.x && enters(g, x, y, b->portal, 9.f)) {
        // Mix the arrival time with a per-session seed. All three exits are
        // prechecked against the board geometry before compiling the level.
        g->rng = (g->rng + (uint32_t)g->elapsed) * 1664525u + 1013904223u;
        g->rng ^= g->rng >> 16;
        g->landing = g->rng % 3;
        g->warp_from = b->portal;
        g->warp_to = b->exits[g->landing];
        g->warp = 36;
        g->vx = g->vy = g->tx = g->ty = 0;
        g->sound[ITEM] = WARP;
        return;
    }
    for (int i = 0; i <= b->nh; i++) {
        bool goal = i == b->nh;
        if ((i == b->bridge && bridge_frame(g) >= 5) || (i == b->glass && !g->broken))
            continue;
        if ((i == 1 && (g->flags & BREATH) && pulse(g) != 0) ||
            (goal && (g->flags & GATE) && !g->unlocked))
            continue;
        Point p = goal ? b->goal : b->hole[i];
        if (!enters(g, x, y, p, goal ? 9.f : 7.8f))
            continue;
        if (!goal) {
            g->pits++;
            g->chain_window = 0;
        }
        g->target = p;
        g->scoring = goal;
        g->sound[RESULT] = goal ? WIN : LOST;
        if (!goal && g->misses < 999)
            g->misses++;
        page(g, FALL);
        break;
    }
}
static void finish(Game *g) {
    Save *s = &g->save;
    int n = g->level, before = tally(s->album) / 12;
    unsigned badges = badge_mask(s);
    g->reward = 1 | (!g->misses ? 2 : 0) | (g->collected == 7 ? 4 : 0);
    if ((g->reward & ~s->stars[n]) || (g->collected & ~s->album[n]))
        g->dirty = true;
    s->stars[n] |= g->reward;
    s->album[n] |= g->collected;
    int skin = tally(s->album) / 12;
    if (skin > before)
        g->award = skin;
    g->clears++;
    if (g->stamped && !(s->seals & (1 << (n / 8)))) {
        s->seals |= 1 << (n / 8);
        g->dirty = true;
    }
    if (g->points > s->score[n]) {
        s->score[n] = g->points;
        g->dirty = true;
    }
    if (g->longest > s->chain) {
        s->chain = g->longest;
        g->dirty = true;
    }
    if (g->mode == RUSH) {
        if (g->stage >= s->rush) {
            s->rush = g->stage + 1;
            g->new_best = true;
        }
    } else if (g->mode == CUSTOM) {
        g->new_best = false;
    } else if (g->mode == LIFE) {
        if (n >= s->streak) {
            s->streak = n + 1;
            g->new_best = true;
        }
    } else {
        uint32_t *best = g->mode == DAILY    ? &s->daily_best
                         : g->mode == TIMED  ? &s->timed[n]
                         : g->mode == MIRROR ? &s->mirror[n]
                                             : &s->best[n];
        g->new_best = !*best || g->elapsed < (int)*best;
        if (g->new_best)
            *best = g->elapsed;
    }
    if (g->mode == CLASSIC) {
        if (s->unlocked == n && n < COUNT - 1)
            s->unlocked++;
        if (s->current != s->unlocked) {
            s->current = s->unlocked;
            g->dirty = true;
        }
    }
    if (g->mode == DAILY && (g->new_best || s->date != s->dates[0])) {
        record_day(s);
        g->dirty = true;
    }
    g->earned = badge_mask(s) & ~badges;
    g->dirty |= g->new_best;
    if (g->dirty)
        bank_stats(g);
    page(g, CLEAR);
}
// Countdown is based on active time, including a portal transition.
static void elapse(Game *g) {
    if (g->active < UINT32_MAX)
        g->active++;
    if (g->chain_window)
        g->chain_window--;
    if (g->toast_time)
        g->toast_time--;
    if (g->sparks)
        g->sparks--;
    if (g->elapsed < MAX_TIME)
        g->elapsed++;
    int left = g->limit - g->elapsed;
    if (has_deadline(g) && left > 0 && left <= 500 && left % 100 == 0 && !g->warp)
        g->sound[ALERT] = COUNTDOWN;
}
static void timeout(Game *g) {
    if (has_deadline(g) && g->elapsed >= g->limit && g->page == PLAY) {
        g->sound[RESULT] = LOST;
        page(g, FAILED);
    }
}
// Restrict the complete calibration window, so a slow ramp cannot pass
// merely by staying close to a drifting mean.
static void steady(Game *g, int ax, int ay, int az) {
    if (az >= 0 || sq(ax) + sq(ay) > sq(4100)) {
        g->still = 0;
        g->pose = 1;
        return;
    }
    if (g->still) {
        if (ax < g->low_x)
            g->low_x = ax;
        if (ax > g->high_x)
            g->high_x = ax;
        if (ay < g->low_y)
            g->low_y = ay;
        if (ay > g->high_y)
            g->high_y = ay;
        if (g->high_x - g->low_x > 200 || g->high_y - g->low_y > 200)
            g->still = 0;
    }
    if (!g->still) {
        g->low_x = g->high_x = ax;
        g->low_y = g->high_y = ay;
        g->cx = ax;
        g->cy = ay;
    }
    g->still++;
    g->pose = 0;
    g->cx += (ax - g->cx) / g->still;
    g->cy += (ay - g->cy) / g->still;
    if (g->still >= 36) {
        if (g->mode == DAILY && g->save.date != (unsigned)g->date) {
            g->save.daily_best = daily_time(&g->save, g->date);
            g->save.date = g->date;
            g->dirty = true;
        }
        page(g, PLAY);
        if (!g->resume || (!g->recovering && g->lock < 15))
            g->lock = 15;
        g->sound[RESULT] = START;
    }
}
void tick(Game *g, bool fresh, int ax, int ay, int az) {
    if (g->ticks < 1000000)
        g->ticks++;
    bool paused = g->page == PAUSE || (g->page == OPTIONS && g->from_pause);
    // Bound deferred statistics without writing on every movement or menu tap.
    if (g->active >= 6000 ||
        (g->ticks == 200 && (paused || g->page == CLEAR || g->page == FAILED || g->page == FINALE ||
                             g->page == FAULT || g->page == ZERO)))
        bank_stats(g);
    if (g->page == FALL) {
        // The arrival tick settles a win. Pit recovery still costs time.
        if (!g->scoring && g->mode != LIFE && g->mode != RUSH &&
            (!has_deadline(g) || g->elapsed < g->limit))
            elapse(g);
        if (g->sparkle)
            g->sparkle--;
        g->spin_x += 1.2f;
        g->spin_y -= .8f;
        float dx = g->x - g->target.x, dy = g->y - g->target.y;
        // Spiral into a pit. The goal keeps its short straight arrival.
        float swirl = g->scoring ? 0 : .31f;
        g->x = g->target.x + .8f * dx - swirl * dy;
        g->y = g->target.y + .8f * dy + swirl * dx;
        if (g->ticks >= 24) {
            if (g->scoring)
                finish(g);
            else if (g->mode == LIFE || g->mode == RUSH) {
                bank_stats(g);
                page(g, FAILED);
            } else {
                spawn(g);
                page(g, PLAY);
                timeout(g);
            }
        }
        return;
    }
    if (g->page != PLAY && g->page != ZERO && !paused && g->page != FAULT)
        return;
    float norm = sq(ax) + sq(ay) + sq(az);
    bool good = fresh && norm >= sq(6700) && norm <= sq(9800);
    if (good)
        g->stale = 0;
    else if (g->stale < 1000)
        g->stale++;
    if (paused) {
        g->quiet = 0;
        if (g->stale >= 10 || (good && az >= 0))
            g->signal_lost = true;
        return;
    }
    if (g->page == FAULT) {
        if (good) {
            if (++g->fresh == 3)
                calibrate(g, g->resume);
        } else
            g->fresh = 0;
        return;
    }
    if (g->page == ZERO) {
        if (g->stale >= 100) {
            page(g, FAULT);
            g->fresh = 0;
            return;
        }
        if (!good) {
            if (g->stale > 4)
                g->still = 0;
            return;
        }
        steady(g, ax, ay, az);
        return;
    }
    if (good && az >= 0) {
        calibrate(g, true);
        g->pose = 1;
        return;
    }
    if (g->stale >= 30) {
        calibrate(g, true);
        return;
    }
    if (g->stale >= (g->warp ? 10 : 4)) {
        g->vx = g->vy = g->tx = g->ty = 0;
        return;
    }
    if (has_deadline(g) && g->elapsed >= g->limit) {
        g->sound[RESULT] = LOST;
        page(g, FAILED);
        return;
    }
    if (g->sparkle)
        g->sparkle--;
    if (g->warp) {
        elapse(g);
        if (--g->warp > 18) {
            g->x += (g->warp_from.x - g->x) * .24f;
            g->y += (g->warp_from.y - g->y) * .24f;
        } else if (g->warp == 18) {
            Point p = g->warp_to;
            g->x = p.x;
            g->y = p.y;
        } else if (!g->warp) {
            g->lock = 18;
        }
        timeout(g);
        return;
    }
    if (good) {
        sample_tilt(g, ax, ay);
        track_tray(g);
    } else
        g->quiet = 0;
    if (g->lock) {
        if (g->recovering) {
            elapse(g);
            timeout(g);
        }
        g->lock--;
        if (!g->lock)
            g->recovering = false;
        return;
    }
    elapse(g);
    if (g->hit_cd)
        g->hit_cd--;
    advance(g);
    timeout(g);
}
