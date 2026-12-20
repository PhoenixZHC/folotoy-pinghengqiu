#include "render.h"
#include "art.h"
#include "tray.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

const uint16_t *art;
bool mount_art(const uint16_t *pixels, unsigned bytes) {
    if (!pixels || bytes != art_bytes)
        return false;
    // Perspective sampling uses random texel access. Decks must not be strip indices.
    for (int n = 0; n < COUNT; n++) {
        Sprite s = surface[n];
        if (s.w != W || s.h != 269 || s.off > art_bytes / 2 - W * 269)
            return false;
    }
    art = pixels;
    return true;
}
typedef struct {
    Rect r;
    uint16_t *data;
    const Camera *view;
    bool english;
} Canvas;
static int min(int a, int b) {
    return a < b ? a : b;
}
static int max(int a, int b) {
    return a > b ? a : b;
}
static uint16_t swap(uint16_t v) {
    return __builtin_bswap16(v);
}
static uint16_t *at(Canvas c, int x, int y) {
    return c.data + (y - c.r.y) * c.r.w + (x - c.r.x);
}
// Only the rows whose text differs have an English overlay. Each sprite
// carries its own 16 wire colors, then a row directory and packed spans.
static const uint16_t *translated(Sprite s) {
    unsigned off = s.off & 0x3fffffffu;
    int lo = 0, hi = sizeof english_patches / sizeof *english_patches;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (english_patches[mid].sprite == off)
            return art + english_patches[mid].patch;
        if (english_patches[mid].sprite < off)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}
static void sprite(Canvas c, Sprite s, int x, int y) {
    int l = max(c.r.x, x), r = min(c.r.x + c.r.w, x + s.w);
    if (l >= r)
        return;
    int t = max(c.r.y, y), b = min(c.r.y + c.r.h, y + s.h);
    if (t >= b)
        return;
    // Bit 31 marks rows indexed in 16-pixel strips. Decode only this window
    // directly into the free DMA slab, including unaligned edge fragments.
    if (s.off & 0x80000000u) {
        const uint16_t *refs = art + (s.off & 0x3fffffffu) + (t - y) * (s.w / 16);
        for (int row = t; row < b; row++, refs += s.w / 16) {
            uint16_t *out = at(c, l, row);
            for (int i = l - x; i < r - x;) {
                int skip = i % 16, n = min(16 - skip, r - x - i);
                unsigned index = refs[i / 16] + ((s.off & 0x40000000u) ? bank_start : 0);
                if (index >= tile_count)
                    index = 0;
                memcpy(out, art + tiles_offset + index * 16 + skip, 2 * n);
                out += n;
                i += n;
            }
        }
    } else {
        for (int row = t; row < b; row++)
            memcpy(at(c, l, row), art + s.off + (row - y) * s.w + l - x, (r - l) * 2);
    }
    if (!c.english)
        return;
    const uint16_t *palette = translated(s);
    if (!palette)
        return;
    for (int row = t; row < b; row++) {
        unsigned pos = palette[16 + row - y];
        if (!pos)
            continue;
        const uint8_t *span = (const uint8_t *)palette + pos;
        int start = x + span[0];
        int left = max(l, start), right = min(r, start + span[1]);
        if (left >= right)
            continue;
        uint16_t *out = at(c, left, row);
        for (int i = left - start; i < right - start; i++) {
            unsigned pair = span[2 + i / 2];
            *out++ = palette[i & 1 ? pair & 15 : pair >> 4];
        }
    }
}
static void plane(Canvas c, Camera v, Wall w, int z, int color);
static void fill(Canvas c, int x, int y, int w, int h, uint16_t col) {
    if (w <= 0 || h <= 0)
        return;
    if (c.view) {
        if (w > 8 || h > 8) {
            plane(c, *c.view, (Wall){x, y, x + w, y + h}, 0, col);
            return;
        }
        Point p = project(*c.view, x + w / 2, y + h / 2, 0);
        x = p.x - w / 2;
        y = p.y - h / 2;
    }
    int l = max(x, c.r.x), r = min(x + w, c.r.x + c.r.w);
    for (int j = max(y, c.r.y); j < min(y + h, c.r.y + c.r.h); j++)
        for (int i = l; i < r; i++)
            *at(c, i, j) = swap(col);
}
static void num(Canvas c, int x, int y, unsigned value, int n) {
    for (int i = n - 1; i >= 0; i--) {
        sprite(c, number[value % 10], x + i * 10, y);
        value /= 10;
    }
}
static void timer(Canvas c, int x, int y, int time, bool full) {
    num(c, x, y, time / 6000, 2);
    sprite(c, number[10], x + 20, y);
    num(c, x + 30, y, time / 100 % 60, 2);
    if (full) {
        sprite(c, number[11], x + 50, y);
        num(c, x + 60, y, time % 100, 2);
    }
}
static void menu(Canvas c, int y, int count, int selected, const int *labels) {
    for (int i = 0; i < count; i++)
        sprite(c, choices[2 * labels[i] + (selected == i)], 32, y + 28 * i);
}
static void decal(Canvas c, unsigned offset, int frame, int cx, int cy, int side) {
    if (c.view) {
        Point p = project(*c.view, cx, cy, 0);
        cx = p.x;
        cy = p.y;
    }
    int x = cx - side / 2, y = cy - side / 2;
    if (x >= c.r.x + c.r.w || x + side <= c.r.x || y >= c.r.y + c.r.h || y + side <= c.r.y)
        return;
    for (int j = max(y, c.r.y); j < min(y + side, c.r.y + c.r.h); j++) {
        for (int i = max(x, c.r.x); i < min(x + side, c.r.x + c.r.w); i++) {
            const uint16_t *p = art + offset + ((frame * side + j - y) * side + i - x) * 2;
            int a = swap(p[1]);
            if (!a)
                continue;
            uint16_t *out = at(c, i, j);
            if (a == 32) {
                *out = *p;
                continue;
            }
            int f = swap(*p), b = swap(*out);
            int rb = (((f & 0xf81f) * a + (b & 0xf81f) * (32 - a)) >> 5) & 0xf81f;
            int green = (((f & 0x7e0) * a + (b & 0x7e0) * (32 - a)) >> 5) & 0x7e0;
            *out = swap(rb | green);
        }
    }
}
static void slots(Canvas c, int x, int y, unsigned mask) {
    for (int i = 0; i < 3; i++)
        decal(c, slot_offset, (mask >> i) & 1, x + i * 17, y, 16);
}
static int total(Canvas c, const Save *s, int x, int y) {
    int count = tally(s->album);
    decal(c, slot_offset, 1, x, y, 16);
    num(c, x + 9, y - 9, count, 2);
    sprite(c, album_total, x + 29, y - 9);
    return count;
}
static void ratings(Canvas c, int x, int y, int mask, int shown) {
    for (int i = 0; i < 3; i++)
        decal(c, rating_offset, i < shown && ((mask >> i) & 1), x + i * 17, y, 16);
}
static void count_stars(Canvas c, const Save *s, int x, int y) {
    decal(c, rating_offset, 1, x, y, 16);
    num(c, x + 9, y - 9, tally(s->stars), 2);
    sprite(c, album_total, x + 29, y - 9);
}
static int breath_frame(const Game *g) {
    int state = pulse(g);
    // Five disappearing bars give an unambiguous warning even without audio.
    return state == 2 ? 2 + (g->clock % 300 - 245) / 11 : state;
}
static Point fleck(const Game *g) {
    int k = g->sparkle - 1, xt = 35 + 17 * g->pickup_id;
    Point p = project(camera(g), g->pickup.x, g->pickup.y, 0);
    int origin = g->mode == MIRROR ? W - 1 - p.x : p.x;
    return (Point){xt + (origin - xt) * k / 24, 311 + (p.y - 311) * k / 24};
}
static int field_frame(const Game *g) {
    Point p = boards[g->level].hole[0];
    float dx = g->x - p.x, dy = g->y - p.y;
    return dx * dx + dy * dy < 29 * 29 ? 1 + (g->clock / 5) % 8 : 0;
}
static int glow(float component) {
    return min(2, max(-2, (int)(component / 820)));
}
static int countdown(const Game *g) {
    return has_deadline(g) ? max(0, g->limit - g->elapsed + 9) / 10 : 0;
}
static void devices(Canvas c, const Game *g, const Board *b) {
    if (b->rotor.x)
        decal(c, arm_offset, g->clock / 8 % 16, b->rotor.x, b->rotor.y, 24);
    if (b->plate.x) {
        if (g->pressed && !g->bonus)
            decal(c, bonus_offset, 0, b->bonus.x, b->bonus.y, 24);
        decal(c, plate_offset, g->pressed, b->plate.x, b->plate.y, 24);
        if (!g->pressed) {
            Wall w = shortcut(b);
            fill(c, w.x, w.y, w.r - w.x, w.b - w.y, 0x28a2);
            for (int j = 0; j < 28; j++)
                fill(c, w.x + (b->axis ? 1 : j), w.y + (b->axis ? j : 1), b->axis ? 4 : 1,
                     b->axis ? 1 : 4, j % 7 < 4 ? 0xfe88 : 0xab81);
        }
    }
    if (b->seal.x && !g->stamped)
        decal(c, seal_offset, g->level / 8, b->seal.x, b->seal.y, 24);
    if (b->blue_a.x) {
        int f = g->clock / 8 % 8;
        decal(c, pair_offset, f, b->blue_a.x, b->blue_a.y, 24);
        decal(c, pair_offset, 7 - f, b->blue_b.x, b->blue_b.y, 24);
    }
    if (b->bridge >= 0) {
        Point a = b->hole[b->bridge];
        decal(c, bridge_offset, bridge_frame(g), a.x, a.y, 24);
    }
    if (b->glass >= 0 && !g->broken) {
        Point a = b->hole[b->glass];
        decal(c, glass_offset, g->cracked, a.x, a.y, 24);
    }
    if (b->repel >= 0) {
        Point a = b->hole[b->repel];
        decal(c, push_offset, 0, a.x, a.y, 24);
    }
    Point p = b->pad;
    if (g->flags & (ICE | SAND))
        decal(c, emblem_offset, (g->flags & ICE) ? 4 : 5, p.x, p.y, 24);
    if (g->flags & BOOST) {
        int dir = b->belt.x > 0 ? 0 : b->belt.y < 0 ? 1 : b->belt.x < 0 ? 2 : 3;
        decal(c, runway_offset, dir * 7 + g->clock / 3 % 7, p.x, p.y, 24);
    }
    if (g->flags & MAGNET) {
        p = b->hole[0];
        int f = field_frame(g);
        if (f)
            decal(c, pull_offset, f - 1, p.x, p.y, 24);
        else
            decal(c, emblem_offset, 8, p.x, p.y, 24);
        for (int i = -1; i <= 1; i += 2) {
            fill(c, p.x + i * 15 - 1, p.y - 1, 2, 2, 0xff29);
            fill(c, p.x - 1, p.y + i * 15 - 1, 2, 2, 0xff29);
        }
    }
    if (g->flags & BREATH) {
        p = b->hole[1];
        int f = breath_frame(g);
        if (f) {
            decal(c, emblem_offset, f == 1 ? 6 : 7, p.x, p.y, 24);
            if (f >= 2)
                for (int i = 0; i < 7 - f; i++)
                    fill(c, p.x - 7 + 3 * i, p.y + 7, 2, 2, 0xffff);
        } else
            for (int i = -1; i <= 1; i += 2)
                fill(c, p.x - 4, p.y + 10 * i - 1, 8, 2, 0x77bf);
    }
    if ((g->flags & GATE) && !g->unlocked) {
        decal(c, emblem_offset, 2, b->key.x, b->key.y, 24);
        decal(c, emblem_offset, 3, b->goal.x, b->goal.y, 24);
    }
    if (g->flags & SLIDER) {
        Wall w = slider(g);
        int len = b->vertical ? w.b - w.y : w.r - w.x;
        fill(c, w.x, w.y, w.r - w.x, w.b - w.y, 0x18c6);
        for (int i = 0; i < len; i++) {
            int x = w.x + (b->vertical ? 1 : i), y = w.y + (b->vertical ? i : 1);
            fill(c, x, y, b->vertical ? 4 : 1, b->vertical ? 1 : 4, (len - i) % 6 < 3 ? 0xfe84 : 0x3186);
        }
        fill(c, w.x, w.y, w.r - w.x, 1, 0xff75);
    }
}
// Reflected light from the rail or floor just outside either side of the
// sphere. Sample the same immutable surface even for partial/translated draws.
static unsigned sample_floor(Sprite s, int x, int y) {
    int pixel = (y - 34) * W + x;
    if (!(s.off & 0x80000000u))
        return swap(art[s.off + pixel]);
    unsigned index = art[(s.off & 0x3fffffffu) + pixel / 16] + ((s.off & 0x40000000u) ? bank_start : 0);
    if (index >= tile_count)
        index = 0;
    return swap(art[tiles_offset + index * 16 + pixel % 16]);
}
static void reflection(Canvas c, const Game *g, int x, int y, int rad, int bx, int by) {
    if (rad < 5)
        return;
    for (int side = -1; side <= 1; side += 2) {
        unsigned light = sample_floor(surface[g->level], bx + side * 10, by + 6);
        for (int j = 0; j < rad; j++) {
            int i = rad - 2 - (j * j) / (rad + 2);
            int px = x + side * i, py = y + j;
            if (px < c.r.x || px >= c.r.x + c.r.w || py < c.r.y || py >= c.r.y + c.r.h)
                continue;
            uint16_t *out = at(c, px, py);
            unsigned base = swap(*out);
            unsigned tint = ((base & 0xf81f) * 5 + (light & 0xf81f) * 3) >> 3;
            unsigned green = ((base & 0x07e0) * 5 + (light & 0x07e0) * 3) >> 3;
            *out = swap((tint & 0xf81f) | (green & 0x07e0));
        }
    }
}
static int glint(const Game *g, int index) {
    if ((g->collected & (1 << index)) || (g->save.album[g->level] & (1 << index)) ||
        g->vx * g->vx + g->vy * g->vy < 100)
        return 0;
    int phase = (g->clock + index * 53) % 160;
    return phase < 16 ? 1 + phase / 4 : 0;
}
// A narrow curved seam on the illuminated hemisphere. Project the rotating
// meridian using integer depth, keeping highlight and floor reflections fixed.
static void seam(Canvas c, int x, int y, int rad, int dx, int dy) {
    static const int8_t sn[24] = {0, 8,  16,  23,  28,  31,  32,  31,  28,  23,  16,  8,
                                  0, -8, -16, -23, -28, -31, -32, -31, -28, -23, -16, -8};
    int phase = (dx + dy * 2) % 48;
    if (phase < 0)
        phase += 48;
    int shift = sn[phase / 2];
    for (int j = -rad + 1; j < rad; j++) {
        int z = rad * rad - j * j;
        int depth = rad;
        while (depth * depth > z)
            depth--;
        int i = (shift * depth - j * 16) / 40;
        if (i * i + j * j >= rad * rad - 2)
            continue;
        int px = x + i, py = y + j;
        if (px < c.r.x || px >= c.r.x + c.r.w || py < c.r.y || py >= c.r.y + c.r.h)
            continue;
        uint16_t *out = at(c, px, py);
        unsigned value = swap(*out);
        *out = swap(((value & 0xf7de) >> 1) + (((j + dy) & 3) == 0 ? 0x6b8f : 0x2966));
    }
}
// Convert the screen ray to an intersection with the local z=0 plane.
// Q8 texel coordinates. The common determinant cancels in the quotient.
static void floor_uv(Camera v, int x, int y, int *u, int *w) {
    int tx = v.d * x - v.b * y, ty = v.a * y - v.b * x;
    int den = (FOCAL * (v.a * v.d - v.b * v.b) - v.vx * tx - v.vy * ty) >> 10;
    *u = (PIVOT_X << 8) + tx * (EYE * 64) / den;
    *w = ((PIVOT_Y - 34) << 8) + ty * (EYE * 64) / den;
}
// Always start at the same 16-pixel grid, even in a one-pixel dirty window.
static void deck(Canvas c, Camera v, Sprite floor) {
    const uint16_t *tex = art + floor.off;
    int end = c.r.x + c.r.w;
    for (int y = c.r.y; y < c.r.y + c.r.h; y++) {
        int x = c.r.x & ~15, u, w;
        floor_uv(v, x - PIVOT_X, y - PIVOT_Y, &u, &w);
        uint16_t *dst = at(c, c.r.x, y);
        for (; x < end; x += 16) {
            int a, b;
            floor_uv(v, x + 16 - PIVOT_X, y - PIVOT_Y, &a, &b);
            int du = (a - u + 8) >> 4, dw = (b - w + 8) >> 4;
            int skip = max(c.r.x - x, 0);
            int i = u + skip * du + 128, j = w + skip * dw + 128;
            int n = min(16, end - x) - skip;
            // A full interior run needs no per-pixel clipping. The mapping is
            // linear within this run, so both endpoints bound all accesses.
            if (du > 0 && i >= (5 << 8) && i + (n - 1) * du < (236 << 8) &&
                (unsigned)(j - (4 << 8)) < (261 << 8) &&
                (unsigned)(j + (n - 1) * dw - (4 << 8)) < (261 << 8)) {
                for (int k = 0; k < n; k++, i += du, j += dw)
                    *dst++ = tex[(j >> 8) * W + (i >> 8)];
            } else {
                for (int k = 0; k < n; k++, i += du, j += dw, dst++) {
                    int px = i >> 8, py = j >> 8;
                    if ((unsigned)(px - 5) < 231 && (unsigned)(py - 4) < 261)
                        *dst = tex[py * W + px];
                }
            }
            u = a;
            w = b;
        }
    }
}
static void cover(uint16_t *pixel, unsigned color, int amount) {
    unsigned back = swap(*pixel), b = 16 - amount;
    unsigned rb = ((color & 0xf81f) * amount + (back & 0xf81f) * b) >> 4;
    unsigned green = ((color & 0x7e0) * amount + (back & 0x7e0) * b) >> 4;
    *pixel = swap((rb & 0xf81f) | (green & 0x7e0));
}
// Scan-convert the projected faces. Evaluate edges at pixel centres in Q4
// so the same edge in adjacent faces and adjacent DMA slabs matches.
static void face(Canvas c, Vertex a, Vertex b, Vertex d, Vertex e, unsigned color) {
    // Walk long rails along their length, shading the fractional coverage
    // of the short axis on both edges. Clip before transposing the slab.
    if (max(max(a.y, b.y), max(d.y, e.y)) <= c.r.y * 16 ||
        min(min(a.y, b.y), min(d.y, e.y)) >= (c.r.y + c.r.h) * 16 ||
        max(max(a.x, b.x), max(d.x, e.x)) <= c.r.x * 16 ||
        min(min(a.x, b.x), min(d.x, e.x)) >= (c.r.x + c.r.w) * 16)
        return;
    bool across = max(max(a.x, b.x), max(d.x, e.x)) - min(min(a.x, b.x), min(d.x, e.x)) >
                  max(max(a.y, b.y), max(d.y, e.y)) - min(min(a.y, b.y), min(d.y, e.y));
    int stride = across ? c.r.w : 1, pitch = across ? 1 : c.r.w;
    if (across) {
        c.r = (Rect){c.r.y, c.r.x, c.r.h, c.r.w};
        a = (Vertex){a.y, a.x};
        b = (Vertex){b.y, b.x};
        d = (Vertex){d.y, d.x};
        e = (Vertex){e.y, e.x};
    }
    Vertex p[5] = {a, b, d, e, a};
    int lo = max(c.r.y, (min(min(a.y, b.y), min(d.y, e.y)) + 7) >> 4);
    int hi = min(c.r.y + c.r.h, (max(max(a.y, b.y), max(d.y, e.y)) + 7) >> 4);
    if (lo >= hi)
        return;
    int first[4], last[4], start[4], slope[4], count = 0;
    for (int i = 0; i < 4; i++) {
        Vertex from = p[i], to = p[i + 1];
        if (from.y > to.y) {
            Vertex tmp = from;
            from = to;
            to = tmp;
        }
        int y0 = max(lo, (from.y + 7) >> 4), y1 = min(hi, (to.y + 7) >> 4);
        if (y1 <= y0)
            continue;
        int dx = (to.x - from.x) * 256 / (to.y - from.y);
        first[count] = y0;
        last[count] = y1;
        start[count] = from.x * 256 + (16 * y0 + 8 - from.y) * dx;
        slope[count++] = 16 * dx;
    }
    for (int y = lo; y < hi; y++) {
        int l = H * 16, r = 0;
        for (int i = 0; i < count; i++) {
            if (y < first[i] || y >= last[i])
                continue;
            int x = (start[i] + 127) >> 8;
            start[i] += slope[i];
            l = min(l, x);
            r = max(r, x);
        }
        l = max(l, c.r.x * 16);
        r = min(r, (c.r.x + c.r.w) * 16);
        if (l >= r)
            continue;
        int left = l >> 4, right = r >> 4;
        uint16_t *line = c.data + (y - c.r.y) * pitch;
        if (left == right) {
            cover(line + (left - c.r.x) * stride, color, r - l);
            continue;
        }
        if (l & 15) {
            cover(line + (left - c.r.x) * stride, color, 16 - (l & 15));
            left++;
        }
        for (int x = left; x < right; x++)
            line[(x - c.r.x) * stride] = swap(color);
        if (r & 15)
            cover(line + (right - c.r.x) * stride, color, r & 15);
    }
}
static void plane(Canvas c, Camera v, Wall w, int z, int color) {
    face(c, vertex(v, w.x, w.y, z), vertex(v, w.r, w.y, z), vertex(v, w.r, w.b, z),
         vertex(v, w.x, w.b, z), color);
}
// A wall is a solid prism. Render only the two sides facing the eye.
static void sides(Canvas c, Camera v, Wall w, int base, int z, int front, int flank) {
    int x = -EYE * v.vx / 256, y = -EYE * v.vy / 256;
    if (x < w.x - PIVOT_X || x > w.r - PIVOT_X) {
        int side = x < w.x - PIVOT_X ? w.x : w.r;
        face(c, vertex(v, side, w.y, base), vertex(v, side, w.b, base), vertex(v, side, w.b, z),
             vertex(v, side, w.y, z), flank);
    }
    if (y < w.y - PIVOT_Y || y > w.b - PIVOT_Y) {
        int side = y < w.y - PIVOT_Y ? w.y : w.b;
        face(c, vertex(v, w.x, side, base), vertex(v, w.r, side, base), vertex(v, w.r, side, z),
             vertex(v, w.x, side, z), front);
    }
}
static void casing(Canvas c, Camera v) {
    Wall box = {4, 37, 236, 299};
    fill(c, 0, 34, W, 269, 0x0927);
    // Soft contact shadow on a stationary, recessed backing.
    Vertex a = vertex(v, 4, 37, -20), b = vertex(v, 236, 37, -20);
    Vertex d = vertex(v, 236, 299, -20), e = vertex(v, 4, 299, -20);
    for (int k = 6; k >= 3; k -= 3) {
        int s = k * 16;
        face(c, (Vertex){a.x - s, a.y - s / 2}, (Vertex){b.x + s, b.y - s / 2},
             (Vertex){d.x + s, d.y + s * 2}, (Vertex){e.x - s, e.y + s * 2}, k == 6 ? 0x08c5 : 0x0063);
    }
    // Bottom plinth, brass inlay and walnut skirt.
    sides(c, v, box, -17, -13, 0x30e3, 0x2042);
    sides(c, v, box, -13, -11, 0xdbcd, 0x9a86);
    sides(c, v, box, -11, 0, 0x7ac6, 0x4964);
}
static void woodwork(Canvas c, Camera v, const Game *g) {
    const Board *b = boards + g->level;
    const Wall rim[] = {{4, 37, 12, 299}, {228, 37, 236, 299}, {12, 37, 228, 42}, {12, 294, 228, 299}};
    // Warm light from the upper left grazes the bevels as the normal rotates.
    int light = (v.vx + v.vy + 30) / 30;
    int top = (g->level < 8 ? 0xe50e : 0xee30) - light * 0x41;
    // Complete all side faces before laying the cap strips across their joins.
    for (int pass = 0; pass < 2; pass++) {
        for (int n = -4; n < b->nw; n++) {
            Wall w = n < 0 ? rim[n + 4] : b->wall[n];
            if (w.b + 35 < c.r.y || w.y - 35 > c.r.y + c.r.h || w.r + 35 < c.r.x ||
                w.x - 35 > c.r.x + c.r.w)
                continue;
            bool spring = n >= 0 && (g->flags & SPRING) && n == b->spring;
            int z = n < 0 ? 15 : 12;
            if (!pass) {
                sides(c, v, w, 0, z, 0x69c4, 0x40e3);
                sides(c, v, w, z - 4, z, 0xa347 - light * 0x21, 0x79c4);
                continue;
            }
            int base = n < 0 ? 0x8b06 : spring ? 0xc944 : top;
            plane(c, v, w, z, 0x69e4);
            plane(c, v, (Wall){w.x, w.y, w.r - 1, w.b - 1}, z, 0xff98);
            plane(c, v, (Wall){w.x + 1, w.y + 1, w.r - 1, w.b - 1}, z, base);
            if (n < 0) {
                if (w.r - w.x > w.b - w.y)
                    plane(c, v, (Wall){w.x, w.y + 2, w.r, w.y + 3}, z, 0xf60c);
                else
                    plane(c, v, (Wall){w.x + 3, w.y, w.x + 4, w.b}, z, 0xf60c);
            }
            if (spring) {
                for (int x = w.x + 2; x < w.r - 1; x += 6)
                    for (int y = w.y + 2; y < w.b - 1; y += 6)
                        plane(c, v, (Wall){x, y, x + 2, y + 2}, z, 0xff49);
            }
        }
    }
    for (int i = 0; i < 4; i++) {
        Point p = project(v, i & 1 ? 232 : 8, i & 2 ? 296 : 40, 15);
        fill(c, p.x - 2, p.y - 2, 5, 6, 0x51a3);
        fill(c, p.x - 3, p.y - 1, 7, 4, 0x6142);
        fill(c, p.x - 1, p.y - 2, 3, 5, 0xdca9);
        fill(c, p.x - 2, p.y - 1, 5, 3, 0xff53);
        fill(c, p.x - 1, p.y - 2, 3, 1, 0xffda);
        for (int j = -1; j <= 1; j++)
            fill(c, p.x + j, p.y - j, 1, 1, 0x7162);
    }
}

static void playfield(Canvas c, const Game *g) {
    const Board *b = boards + g->level;
    if (c.r.y >= 303 || c.r.y + c.r.h <= 34)
        return;
    if (g->mode == MIRROR)
        c.r.x = W - c.r.x - c.r.w;
    int bottom = min(c.r.y + c.r.h, 303);
    if (c.r.y < 34) {
        c.data += (34 - c.r.y) * c.r.w;
        c.r.y = 34;
    }
    c.r.h = bottom - c.r.y;
    Camera v = camera(g);
    casing(c, v);
    deck(c, v, surface[g->level]);
    c.view = &v;
    devices(c, g, b);
    for (int i = 0; i < 3; i++) {
        Point p = b->gems[i];
        if (!(g->collected & (1 << i)))
            decal(c, crystal_offset, (g->save.album[g->level] >> i) & 1, p.x, p.y, 24);
        int gleam = glint(g, i);
        if (gleam) {
            int u = p.x + gleam - 5, v = p.y - 6;
            int len = gleam <= 2 ? gleam : 5 - gleam;
            fill(c, u - len, v, 2 * len + 1, 1, 0xffff);
            fill(c, u, v - len, 1, 2 * len + 1, 0xffff);
        }
    }
    if (b->portal.x)
        decal(c, vortex_offset, (g->elapsed / 6) % 8, b->portal.x, b->portal.y, 24);
    int x = (int)(g->x + .5f), y = (int)(g->y + .5f);
    int size = g->page == FALL ? min(8, g->ticks * 9 / 24) : 0;
    if (g->warp)
        size = min(8, min(g->warp, 36 - g->warp) / 2);
    if (g->page == FALL && g->scoring)
        decal(c, jump_offset, g->ticks / 3, b->goal.x, b->goal.y, 24);
    c.view = NULL;
    woodwork(c, v, g);
    Point contact = project(v, x, y, 0);
    Point center = project(v, x, y, 8 - size);
    // Contact shadow stays on the floor as the centre of the ball moves above it.
    if (!size) {
        for (int dy = -5; dy <= 5; dy++) {
            int half = 7 - (dy * dy) / 5;
            int row = contact.y + dy + 2;
            if (row < c.r.y || row >= c.r.y + c.r.h)
                continue;
            for (int col = max(c.r.x, contact.x + 1 - half);
                 col <= min(c.r.x + c.r.w - 1, contact.x + 1 + half); col++) {
                uint16_t *out = at(c, col, row);
                unsigned val = swap(*out);
                *out = swap(((val & 0xf7de) >> 1) + ((val & 0xe79c) >> 2));
            }
        }
    }
    int bx = x, by = y;
    x = center.x;
    y = center.y;
    decal(c, marble_offset, g->save.skin * 9 + size, x, y, 24);
    // Rotating surface grain and specular reflection stay inside the sphere.
    int rad = 7 - size;
    if (rad > 1 && x + rad >= c.r.x && x - rad < c.r.x + c.r.w && y + rad >= c.r.y &&
        y - rad < c.r.y + c.r.h) {
        reflection(c, g, x, y, rad, bx, by);
        seam(c, x, y, rad, (int)g->spin_x, (int)g->spin_y);
        int hx = glow(g->tx), hy = glow(g->ty);
        fill(c, x + (-2 + min(2, max(-2, hx))) * rad / 7, y + (-3 + min(2, max(-2, hy))) * rad / 7, 2, 1,
             0xffff);
    }
    c.view = &v;
    if (g->sparks) {
        int reach = 2 + (12 - g->sparks) / 2;
        for (int i = 0; i < 4; i++) {
            int dx = i < 2 ? reach : -reach, dy = (i % 2 ? 1 : -1) * (reach - 1);
            fill(c, g->contact.x + dx, g->contact.y + dy, g->sparks > 5 ? 2 : 1, 1,
                 g->sparks > 6 ? 0xfffa : 0xfbc5);
        }
    }
    if (g->warp)
        decal(c, jump_offset, (g->warp * 8 / 19) % 8, bx, by, 24);
    if (g->sparkle) {
        decal(c, flash_offset, (25 - g->sparkle) * 8 / 25, g->pickup.x, g->pickup.y, 24);
    }
    if (g->mode == MIRROR) {
        for (int j = max(34, c.r.y); j < min(303, c.r.y + c.r.h); j++)
            for (int i = 0; i < c.r.w / 2; i++) {
                uint16_t *a = at(c, c.r.x + i, j), *z = at(c, c.r.x + c.r.w - i - 1, j), tmp = *a;
                *a = *z;
                *z = tmp;
            }
    }
}
static void flight(Canvas c, const Game *g) {
    Point a = fleck(g);
    fill(c, a.x - 3, a.y, 7, 1, 0xff45);
    fill(c, a.x, a.y - 3, 1, 7, 0xff45);
    fill(c, a.x - 1, a.y - 1, 3, 3, 0xfffa);
}
static int trial_count(const Save *s, Mode mode) {
    int n = 0;
    const uint32_t *best = race_times(s, mode);
    for (int i = 0; i < COUNT; i++)
        n += !!best[i];
    return n;
}
static void logbook(Canvas c, const Game *g) {
    const Save *s = &g->save;
    int page = g->cursor;
    bool perfect = complete_album(s) && page == book_pages(s) - 1;
    sprite(c, books[perfect ? 4 : min(3, page)], 0, 0);
    if (perfect)
        return;
    if (!page) {
        int score = 0;
        for (int i = 0; i < COUNT; i++)
            score += s->score[i] * 100;
        unsigned totals[] = {s->clears, s->pits, s->active / 6000, s->travel, score, s->chain, s->rush};
        for (int row = 0; row < 7; row++) {
            unsigned value = totals[row];
            int digits = 1;
            for (unsigned n = value; n >= 10; n /= 10)
                digits++;
            num(c, 216 - digits * 10, 94 + 26 * row, value, digits);
        }
    } else if (page == 1) {
        for (int i = 0; i < 4; i++) {
            int stars = 0, gems = 0, wins = 0, y = 104 + 44 * i;
            for (int j = 8 * i; j < 8 * i + 8; j++) {
                wins += !!s->best[j];
                for (int q = 0; q < 3; q++) {
                    stars += s->stars[j] >> q & 1;
                    gems += s->album[j] >> q & 1;
                }
            }
            bool got = s->seals & (1 << i);
            if (got)
                decal(c, seal_offset, i, 34, y + 6, 24);
            else
                decal(c, rating_offset, 0, 34, y + 6, 16);
            int grade = got && stars + gems == 48 ? 4 : stars == 24 ? 3 : wins == 8 ? 2 : wins ? 1 : 0;
            sprite(c, grades[grade], 162, y - 9);
            fill(c, 55, y + 13, 156, 4, 0x1988);
            if (stars + gems)
                fill(c, 55, y + 13, (stars + gems) * 156 / 48, 4, 0x77da);
        }
    } else if (page == 2) {
        int mask = badge_mask(s);
        for (int i = 0; i < 10; i++)
            decal(c, rating_offset, (mask >> i) & 1, 30 + i % 2 * 102, 104 + i / 2 * 36, 16);
    } else {
        if (!s->times[0])
            sprite(c, emptylog, 35, 155);
        for (int j = 0; j < 6; j++) {
            int index = (page - 3) * 6 + j;
            if (index >= 30 || !s->dates[index])
                break;
            unsigned d = s->dates[index];
            int y = 96 + j * 30;
            num(c, 20, y, d / 10000, 4);
            sprite(c, number[12], 60, y);
            num(c, 70, y, d / 100 % 100, 2);
            sprite(c, number[12], 90, y);
            num(c, 100, y, d % 100, 2);
            timer(c, 137, y, s->times[index], true);
        }
    }
}
static bool low_charge(const Game *g) {
    return g->battery >= 0 && g->battery < 15;
}
// Rotate new awards without taking over the controls or delaying the next level.
static int banner(const Game *g) {
    bool chapter_end = g->mode == CLASSIC && g->level % 8 == 7;
    int n = chapter_end;
    for (unsigned mask = g->earned; mask; mask >>= 1)
        n += mask & 1;
    if (!n)
        return -1;
    int k = g->ticks / 150 % n;
    if (chapter_end && k-- == 0)
        return 10;
    for (int i = 0; i < 10; i++)
        if ((g->earned & (1u << i)) && k-- == 0)
            return i;
    return -1;
}
enum { HOME_Y = 119, HOME_STEP = 34 };
static void scene(Canvas c, const Game *g) {
    int sel = g->cursor;
    switch (g->page) {
    case MOTION_CHECK: {
        int index = g->sensor_issue == MOTION_ABSENT  ? 1
                    : g->sensor_issue == MOTION_IO    ? 2
                    : g->sensor_issue == MOTION_STALE ? 3
                                                      : 0;
        sprite(c, motion_screens[index], 0, 0);
        return;
    }
    case HOME:
    case MORE: {
        bool main = g->page == HOME;
        sprite(c, main ? title_bg : more_bg, 0, 0);
        count_stars(c, &g->save, 30, 18);
        total(c, &g->save, 113, 18);
        if (main) {
            num(c, 179, 54, g->save.current + 1, 2);
            sprite(c, home_count, 199, 53);
        }
        int home_labels[] = {g->save.best[0] ? 0 : 16, 1, 2, 34, 35};
        int more_labels[] = {17, 26, 18, 3, 7};
        const int *labels = main ? home_labels : more_labels;
        for (int i = 0; i < 5; i++)
            sprite(c, choices[2 * labels[i] + (sel == i)], 32, HOME_Y + HOME_STEP * i);
        break;
    }
    case GUIDE:
        sprite(c, (Sprite[]){guide_bg, guide0, guide1, lesson0, lesson1, lesson2}[sel], 0, 0);
        break;
    case LOGBOOK:
        logbook(c, g);
        break;
    case LAB:
        sprite(c, hub, 0, 0);
        sprite(c, lab_title, 27, 26);
        sprite(c, lab_help, 21, 62);
        sprite(c, grounds[g->ground * 2 + (sel == 0)], 32, 87);
        sprite(c, fields[g->field_type * 2 + (sel == 1)], 32, 115);
        sprite(c, deadlines[g->deadline * 2 + (sel == 2)], 32, 143);
        menu(c, 171, 3, sel - 3, (int[]){28, 29, 30});
        if (sel == 4) {
            sprite(c, score_count, 71, 259);
            num(c, 111, 259, g->save.rush, 2);
            sprite(c, home_count, 132, 258);
        } else if (sel == 3)
            sprite(c, choose_lab, 52, 260);
        break;
    case TRIALS:
        sprite(c, hub, 0, 0);
        sprite(c, headings[0], 30, 33);
        if (!g->save.best[31]) {
            sprite(c, info[0], 21, 110);
            num(c, 95, 146, g->save.unlocked, 2);
            sprite(c, home_count, 116, 145);
            menu(c, 231, 1, 0, (int[]){7});
        } else {
            sprite(c, info[(int[]){14, 13, 10, 11, 16, 1}[sel]], 21, 76);
            if (sel == 0 || sel == 2) {
                sprite(c, score_count, 74, 101);
                num(c, 109, 101, trial_count(&g->save, sel ? MIRROR : TIMED), 2);
                sprite(c, home_count, 129, 100);
            } else if (sel == 1 || sel == 5) {
                num(c, 95, 101, g->save.streak, 2);
                sprite(c, home_count, 116, 100);
            } else if (sel == 3 && g->save.daily_best) {
                num(c, 41, 101, g->save.date / 100 % 100, 2);
                sprite(c, number[13], 61, 101);
                num(c, 71, 101, g->save.date % 100, 2);
                timer(c, 112, 101, g->save.daily_best, true);
            }
            menu(c, 121, 6, sel, (int[]){19, 20, 21, 22, 27, 7});
        }
        break;
    case SKINS: {
        sprite(c, hub, 0, 0);
        sprite(c, headings[1], 30, 31);
        int n = sel == 9 ? g->save.skin : sel;
        int held = total(c, &g->save, 96, 79);
        decal(c, preview_offset, n, 120, 129, 72);
        seam(c, 120, 129, 22, g->ticks / 4, 0);
        sprite(c, skin_names[n], 60, 166);
        for (int i = 0; i < 9; i++) {
            int x = 28 + i * 23;
            decal(c, marble_offset, i * 9, x, 205, 24);
            fill(c, x - 7, 217, 14, sel == i ? 3 : 1,
                 sel == i         ? 0xfe68
                 : i * 12 <= held ? 0x7ff9
                                  : 0x4208);
        }
        sprite(c, info[held < 12 * n ? 2 : n == g->save.skin ? 4 : 3], 21, 227);
        if (held < 12 * n) {
            sprite(c, improve, 77, 253);
            num(c, 116, 253, n * 12 - held, 2);
            decal(c, slot_offset, 1, 149, 262, 16);
        } else
            sprite(c, sel == 9 ? back : back_dim, 77, 253);
        break;
    }
    case DATE_PICK:
        sprite(c, hub, 0, 0);
        sprite(c, headings[2], 30, 34);
        sprite(c, info[5], 21, 77);
        num(c, 68, 106, g->date / 10000, 4);
        sprite(c, number[12], 110, 106);
        num(c, 122, 106, g->date / 100 % 100, 2);
        sprite(c, number[12], 144, 106);
        num(c, 156, 106, g->date % 100, 2);
        if (g->field < 3) {
            fill(c, (int[]){68, 122, 156}[g->field], 127, g->field ? 20 : 40, 3, 0xfe68);
            sprite(c, info[6], 21, 163);
        } else {
            uint32_t best_day = daily_time(&g->save, g->date);
            if (best_day) {
                sprite(c, info[7], 21, 137);
                timer(c, 80, 160, best_day, true);
            }
            menu(c, 192, 3, sel, (int[]){24, 25, 7});
        }
        break;
    case FAILED:
        sprite(c, hub, 0, 0);
        sprite(c, headings[has_deadline(g) ? 3 : 4], 30, 45);
        sprite(c, names[g->level], 83, 101);
        sprite(c, info[g->mode == RUSH ? 17 : g->mode == LIFE ? 8 : 9], 21, 139);
        sprite(c, !has_deadline(g) ? this_time : missed, 34, 171);
        num(c, 102, 171,
            g->mode == RUSH   ? g->stage
            : g->mode == LIFE ? g->level
                              : g->misses,
            !has_deadline(g) ? 2 : 3);
        if (g->mode == LIFE || g->mode == RUSH) {
            sprite(c, trial_max, 137, 171);
            num(c, 178, 171, g->mode == RUSH ? g->save.rush : g->save.streak, 2);
        } else
            slots(c, 157, 180, g->collected);
        menu(c, 208, 2, sel, (int[]){23, 7});
        break;
    case OPTIONS: {
        sprite(c, settings_bg, 0, 0);
        int items[] = {audible(g), 2, 3, 4 + g->save.sensitivity, g->from_pause ? 8 : 7};
        for (int i = 0; i < 5; i++) {
            int state = sel != i ? 0 : g->editing ? 2 : 1;
            int y = 88 + 36 * i;
            sprite(c, audio_rows[3 * items[i] + state], 20, y);
            if (i == 1 || i == 2)
                sprite(c, volume_marks[3 * volume(g, i) + state], 97, y + 4);
        }
        if (!g->storage_error) {
            bool channel = sel == 1 || sel == 2;
            if (!audible(g) || channel)
                sprite(c, mix_hints[audible(g) ? 4 : channel ? 3 : 2], 8, 270);
        }
        sprite(c, mix_hints[g->editing], 8, 294);
        break;
    }
    case SELECTOR: {
        sprite(c, select_bg, 0, 0);
        bool exit = sel > g->save.unlocked;
        int pick = exit ? g->save.current : sel;
        int first = pick / 16 * 16;
        const uint32_t *best = race_times(&g->save, g->mode);
        sprite(c, chapter[pick / 8], 19, 59);
        sprite(c, first ? page2 : page1, 181, 59);
        ratings(c, 132, 68, g->save.stars[pick], 3);
        if (g->mode != CLASSIC)
            sprite(c, mode_tag[g->mode], 26, 8);
        for (int i = 0; i < 16; i++) {
            int n = first + i, kind = sel == n                       ? 2
                                      : n > g->save.unlocked         ? 0
                                      : g->mode != CUSTOM && best[n] ? 1
                                                                     : 3;
            int x = 29 + (i % 4) * 48, y = 91 + (i / 4) * 36;
            sprite(c, cells[n * 4 + kind], x, y);
            if (g->mode == CLASSIC && n <= g->save.unlocked) {
                for (int j = 0; j < 3; j++)
                    decal(c, tiny_star_offset, ((g->save.stars[n] >> j) & 1) * (kind == 2 ? 2 : 1),
                          x + 10 + j * 9, y + 24, 8);
            } else if (g->mode != CUSTOM && best[n])
                fill(c, x + 9, y + 23, 21, 2, kind == 2 ? 0x2986 : 0x77f9);
        }
        sprite(c, names[pick], 23, 238);
        slots(c, 132, 43, g->save.album[pick]);
        if (g->mode == CUSTOM)
            sprite(c, unranked, 101, 239);
        else {
            sprite(c, record, 101, 239);
            if (best[pick])
                timer(c, 136, 239, best[pick], true);
            else
                for (int k = 0; k < 5; k++)
                    sprite(c, number[12], 151 + k * 10, 239);
        }
        sprite(c, exit ? back : back_dim, 77, 263);
        break;
    }
    case FINALE:
        sprite(c, final_bg, 0, 0);
        if (g->mode == CLASSIC) {
            sprite(c, all_modes, 40, 169);
            sprite(c, all_stars, 40, 238);
        } else {
            sprite(c, finished[g->mode - 1], 40, 158);
            int done = g->mode == RUSH   ? g->save.rush
                       : g->mode == LIFE ? g->save.streak
                                         : trial_count(&g->save, g->mode);
            num(c, 95, 180, done, 2);
            sprite(c, home_count, 115, 179);
            if (done == COUNT)
                sprite(c, all_stars, 40, 238);
        }
        count_stars(c, &g->save, 47, 274);
        if (total(c, &g->save, 144, 274) == COUNT * 3 && g->mode == CLASSIC)
            sprite(c, master, 40, 238);
        break;
    default:
        sprite(c, hud_top, 0, 0);
        sprite(c, hud_bottom, 0, 303);

        if (g->page != PLAY && g->page != FALL)
            fill(c, 0, 303, 240, 17, 0x08c5);
        if (g->page == PAUSE || g->page == CLEAR)
            sprite(c, note, 32, 303);
        if (g->page == ZERO)
            sprite(c, hold, 45, 303);
        sprite(c, names[g->level], 13, 9);
        timer(c, 98, 10, time_left(g), false);
        num(c, 191, 10, g->misses, 3);
        if (low_charge(g)) {
            // The gap between the board name and timer remains clear in every mode.
            fill(c, 86, 15, 10, 7, 0xfac7);
            fill(c, 96, 17, 1, 3, 0xfac7);
            fill(c, 87, 16, 8, 5, 0x08c5);
            fill(c, 88, 17, 2, 3, 0xfac7);
        }
        if (has_deadline(g)) {
            int left = countdown(g);
            fill(c, 13, 30, 210, 3, 0x1988);
            fill(c, 13, 30, 210 * left / (g->limit / 10), 3, left > 50 ? 0x77fa : 0xfa66);
        }
        if (g->page == PLAY || g->page == FALL)
            slots(c, 35, 311, g->collected & ~(g->sparkle ? (1 << g->pickup_id) : 0));
        if ((g->page == PLAY || g->page == FALL) && (g->mode != CLASSIC || (g->flags & GATE))) {
            fill(c, 85, 303, 140, 17, 0x08c5);
            sprite(c, mode_tag[g->mode], 79, 303);
            if (g->flags & GATE)
                sprite(c, g->unlocked ? key_taken : key_needed, 149, 303);
            else if (has_deadline(g))
                sprite(c, countdown(g) > 50 ? remaining : last_secs, 149, 303);
            if (has_deadline(g) && !(g->flags & GATE))
                num(c, 183, 303, time_left(g) / 100, 2);
        }
        if ((g->page == PLAY || g->page == FALL) && g->toast_time) {
            if (g->mode == CLASSIC && !(g->flags & GATE))
                fill(c, 78, 303, 148, 17, 0x08c5);
            sprite(c, chains[g->toast], 76, 303);
        } else if ((g->page == PLAY || g->page == FALL) && g->mode == RUSH && !(g->flags & GATE)) {
            num(c, 155, 303, g->stage + 1, 2);
            sprite(c, number[13], 175, 303);
            num(c, 185, 303, 32, 2);
        }
        if (g->page == PLAY && g->recovering) {
            fill(c, 78, 303, 148, 17, 0x08c5);
            sprite(c, reclaim, 111, 303);
        }
        playfield(c, g);
        if (g->sparkle && (g->page == PLAY || g->page == FALL))
            flight(c, g);
        if (g->page != PLAY && g->page != FALL) {
            // Darken the tray behind modal cards, leaving the HUD legible.
            for (int y = max(c.r.y, 34); y < min(c.r.y + c.r.h, 303); y++)
                for (int x = c.r.x; x < c.r.x + c.r.w; x++) {
                    uint16_t *p = at(c, x, y);
                    unsigned value = swap(*p);
                    *p = swap(((value & 0xf7de) >> 1) + ((value & 0xc718) >> 3));
                }
        }
        if (g->page == PAUSE) {
            sprite(c, pause_box, 20, 40);
            sprite(c, mode_tag[g->mode], 37, 85);
            slots(c, 153, 94, g->collected);
            if (g->signal_lost)
                sprite(c, lost_pause, 26, 283);
            else if (low_charge(g) && !g->storage_error)
                sprite(c, low_power, 96, 283);
            menu(c, 120, 5, sel, (int[]){4, 5, g->mode == RUSH ? 32 : g->mode == LIFE ? 23 : 6, 33, 7});
        } else if (g->page == ZERO) {
            sprite(c, zero_box, 20, 85);
            if (g->pose)
                sprite(c, level_device, 37, 152);
            if (g->mode == CLASSIC && !(g->level % 8) && !g->resume)
                sprite(c, chapter[g->level / 8], 80, 127);
            fill(c, 46, 185, g->still * 147 / 36, 5, 0x77b9);
        } else if (g->page == FAULT) {
            sprite(c, error_box, 20, 86);
            sprite(c,
                   g->sensor_issue == MOTION_ABSENT ? missing
                   : g->sensor_issue == MOTION_IO   ? bus_error
                                                    : lost_data,
                   36, 154);
        } else if (g->page == CLEAR) {
            sprite(c, g->new_best ? result1 : result0, 20, 43);
            timer(c, 106, 110, g->elapsed, true);
            num(c, 156, 132, g->misses, 3);
            slots(c, 104, 162, g->collected);
            ratings(c, 163, 162, g->reward, min(3, g->ticks / 12 + 1));
            if (g->new_best && g->ticks < 60) {
                for (int i = 0; i < 2; i++)
                    decal(c, flash_offset, (g->ticks / 3) % 8, 45 + 150 * i, 94, 24);
            }
            if (g->award) {
                sprite(c, skin_award, 32, 174);
                sprite(c, skin_names[g->award], 94, 174);
                decal(c, marble_offset, g->award * 9, 108, 185, 24);
            }
            int notice = banner(g);
            if (notice >= 0 && !g->storage_error) {
                bool chapter_end = notice == 10;
                fill(c, 22, 282, 196, 21, 0x08c5);
                fill(c, 22, 282, 196, 1, 0xd5ad);
                fill(c, 22, 302, 196, 1, 0x326d);
                decal(c, chapter_end ? seal_offset : rating_offset, chapter_end ? g->level / 8 : 1, 49,
                      292, chapter_end ? 24 : 16);
                sprite(c, chapter_end ? chapter_clear : new_badge, 63, 283);
                sprite(c, chapter_end ? chapter[g->level / 8] : honor_names[notice],
                       chapter_end ? 112 : 102, 283);
            }
            if (g->points || g->stamped) {
                fill(c, 24, 303, 192, 17, 0x08c5);
                sprite(c, points, 71, 303);
                num(c, 111, 303, g->points * 100, 3);
                if (g->stamped)
                    decal(c, seal_offset, g->level / 8, 166, 307, 24);
            }
            menu(c, g->award ? 199 : 184, g->mode == DAILY || g->mode == CUSTOM ? 2 : 3, sel,
                 (int[]){g->mode == CUSTOM                               ? 31
                         : g->mode == DAILY                              ? 7
                         : (g->mode == RUSH ? g->stage : g->level) == 31 ? 9
                                                                         : 8,
                         g->mode == RUSH   ? 32
                         : g->mode == LIFE ? 23
                                           : 6,
                         7});
        }
    }
    if (g->page >= TRIALS || g->page == HOME || g->page == OPTIONS || g->page == GUIDE ||
        g->page == SELECTOR || g->page == FINALE) {
        if (g->battery >= 0) {
            fill(c, 191, 13, 23, 11, 0xb679);
            fill(c, 214, 16, 2, 5, 0xb679);
            fill(c, 192, 14, 21, 9, 0x0906);
            fill(c, 193, 15, max(1, g->battery * 19 / 100), 7, g->battery < 15 ? 0xfac7 : 0x7778);
        }
        if (g->audio_error && (g->page == HOME || g->page == MORE))
            sprite(c, nosound, 18, 38);
        else if (g->audio_error)
            sprite(c, nosound, 150, 10);
    }
    if (g->storage_error && (g->page == SKINS || g->page == DATE_PICK || g->page == OPTIONS ||
                             (g->page == PAUSE && !g->signal_lost)))
        sprite(c, unsaved, 80, g->page == OPTIONS ? 271 : 280);
    if (g->storage_error && g->page == CLEAR) {
        fill(c, 22, 282, 196, 21, 0x08c5);
        sprite(c, unsaved, 80, 284);
    }
    if (g->storage_error && g->page == HOME) {
        fill(c, 22, 294, 196, 18, 0x08c5);
        sprite(c, unsaved, 80, 295);
    }
}
void paint_window(const Game *g, Rect r, uint16_t *buf) {
    Canvas c = {r, buf, NULL, g->save.english};
    scene(c, g);
    for (int y = r.y; y < r.y + r.h; y++) {
        int dy = 29 - min(y, H - 1 - y);
        if (dy < 0)
            continue;
        int inset = 0;
        while ((29 - inset) * (29 - inset) + dy * dy > 29 * 29)
            inset++;
        for (int x = r.x; x < min(r.x + r.w, inset); x++)
            *at(c, x, y) = 0;
        for (int x = max(W - inset, r.x); x < r.x + r.w; x++)
            *at(c, x, y) = 0;
    }
}
bool drain(Display *d) {
    if (d->failed)
        return false;
    if (d->busy && !d->wait()) {
        d->failed = true;
        return false;
    }
    d->busy = false;
    return true;
}
static bool transfer(Display *d, const Game *g, Rect r) {
    while (r.h) {
        Rect slab = r;
        slab.h = min(r.h, CAP / r.w);
        // Paint only the free slab. The previous slab can still be on the wire.
        uint16_t *p = d->buf[d->next];
        paint_window(g, slab, p);
        if (!drain(d) || !d->submit(slab, p)) {
            d->failed = true;
            return false;
        }
        d->busy = true;
        d->next ^= 1;
        r.y += slab.h;
        r.h -= slab.h;
    }
    return true;
}
static bool flush_regions(Display *d, const Game *g) {
    for (int i = 0; i < d->count; i++)
        if (!transfer(d, g, d->dirty[i]))
            return false;
    d->count = 0;
    return true;
}
static bool send(Display *d, const Game *g, Rect r) {
    // All coordinates are now in panel space, including mirrored boards.
    // Merge only when the bounding box does not increase the pixel budget.
    for (int i = 0; i < d->count;) {
        Rect a = d->dirty[i];
        if (a.x + a.w < r.x || r.x + r.w < a.x || a.y + a.h < r.y || r.y + r.h < a.y) {
            i++;
            continue;
        }
        int x = min(a.x, r.x), y = min(a.y, r.y);
        int w = max(a.x + a.w, r.x + r.w) - x, h = max(a.y + a.h, r.y + r.h) - y;
        if (w * h > a.w * a.h + r.w * r.h || w * h > CAP) {
            i++;
            continue;
        }
        r = (Rect){x, y, w, h};
        d->dirty[i] = d->dirty[--d->count];
        i = 0;
    }
    if (d->count == (int)(sizeof d->dirty / sizeof d->dirty[0]) && !flush_regions(d, g))
        return false;
    d->dirty[d->count++] = r;
    return true;
}
static bool region(Display *d, const Game *g, Rect r) {
    // A camera change already queued a full tray. HUD updates remain separate.
    if (d->last.tilt.x != g->tilt.x || d->last.tilt.y != g->tilt.y)
        return true;
    // Include billboard overhang and the parallax of the sphere above the plane.
    Camera v = camera(g);
    int l = W, t = H, right = 0, bottom = 0;
    for (int i = 0; i < 4; i++) {
        Point p = project(v, r.x + (i & 1 ? r.w : 0), r.y + (i & 2 ? r.h : 0), 0);
        l = min(l, p.x);
        t = min(t, p.y);
        right = max(right, p.x);
        bottom = max(bottom, p.y);
    }
    l = max(0, l - 6) & ~1;
    right = min(W, right + 7) & ~1;
    t = max(34, t - 7);
    bottom = min(303, bottom + 7);
    int width = right - l;
    if (g->mode == MIRROR)
        l = W - right;
    return send(d, g, (Rect){l, t, width, bottom - t});
}
static bool refresh_item(Display *d, const Game *g, Point p) {
    return region(d, g, (Rect){(p.x - 12) & ~1, p.y - 12, 26, 24});
}
static bool flash_area(Display *d, const Game *g, Point center) {
    return send(d, g, (Rect){(center.x - 12) & ~1, center.y - 12, 26, 24});
}
static bool clear_fleck(Display *d, const Game *g, const Game *which) {
    Point a = fleck(which);
    return send(d, g, (Rect){(a.x - 4) & ~1, a.y - 4, 10, 9});
}
// Compare the quantized inputs used by the shader, not raw noisy samples.
static bool texture_changed(const Game *g, const Game *p) {
    return glow(g->tx) != glow(p->tx) || glow(g->ty) != glow(p->ty) || (int)g->spin_x != (int)p->spin_x ||
           (int)g->spin_y != (int)p->spin_y;
}
static bool rolling(Page p) {
    return p == PLAY || p == FALL;
}
bool present(Display *d, const Game *g) {
    if (d->failed)
        return false;
    const Game *p = &d->last;
    bool moving = rolling(p->page) && rolling(g->page);
    bool menu_change = p->cursor != g->cursor;
    bool top_menu = g->page == HOME || g->page == MORE;
    bool simple_menu =
        top_menu || g->page == PAUSE || g->page == FAILED || g->page == TRIALS || g->page == OPTIONS;
    bool cell_change = g->page == SELECTOR && p->cursor <= g->save.unlocked &&
                       g->cursor <= g->save.unlocked && p->cursor / 16 == g->cursor / 16;
    bool edit_date = g->page == DATE_PICK && g->field < 3 && p->field < 3;
    bool edit_skin = g->page == SKINS;
    bool edit_lab = g->page == LAB;
    bool full = (g->page == ZERO && g->resume != p->resume) || (moving && g->limit != p->limit) ||
                (moving && g->mode == RUSH && p->stage != g->stage) || p->mode != g->mode ||
                (!edit_date && (p->date != g->date || p->field != g->field)) || !d->valid ||
                (g->page == PAUSE && p->signal_lost != g->signal_lost) ||
                (g->page == ZERO && p->pose != g->pose) || (g->page == CLEAR && p->ticks > g->ticks) ||
                (moving && p->flags != g->flags) || p->level != g->level ||
                (!moving && (p->page != g->page || p->page_serial != g->page_serial)) ||
                (menu_change && !simple_menu && !cell_change && !edit_skin && !edit_lab) ||
                (!moving && p->storage_error != g->storage_error) ||
                ((g->page == FAULT || g->page == MOTION_CHECK) && p->sensor_issue != g->sensor_issue) ||
                (!moving && p->audio_error != g->audio_error) ||
                memcmp(&p->save, &g->save, g->page == LOGBOOK ? sizeof(Save) : offsetof(Save, clears)) ||
                (g->battery != p->battery && !moving);
    if (full) {
        if (!send(d, g, (Rect){0, 0, W, H}))
            return false;
    } else if (g->page == OPTIONS) {
        for (int i = 0; i < 5; i++) {
            bool focus = (i == p->cursor || i == g->cursor) && (menu_change || p->editing != g->editing);
            bool changed = (i == 0 && audible(p) != audible(g)) ||
                           ((i == 1 || i == 2) && volume(p, i) != volume(g, i));
            if ((focus || changed) && !send(d, g, (Rect){20, 88 + 36 * i, 208, 33}))
                return false;
        }
        if ((menu_change || p->editing != g->editing || audible(p) != audible(g)) &&
            !send(d, g, (Rect){8, 270, 224, 44}))
            return false;
    } else if (edit_lab) {
        for (int row = 0; row < 6; row++) {
            bool changed = (row == 0 && p->ground != g->ground) ||
                           (row == 1 && p->field_type != g->field_type) ||
                           (row == 2 && p->deadline != g->deadline);
            if ((changed || (menu_change && (row == g->cursor || row == p->cursor))) &&
                !send(d, g, (Rect){32, 87 + 28 * row, 176, 26}))
                return false;
        }
        if (menu_change && !send(d, g, (Rect){52, 258, 136, 20}))
            return false;
    } else if (edit_date && (p->field != g->field || p->date != g->date)) {
        if (!send(d, g, (Rect){66, 104, 114, 28}))
            return false;
    } else if (edit_skin && !menu_change && p->ticks / 8 != g->ticks / 8) {
        if (!send(d, g, (Rect){96, 106, 48, 46}))
            return false;
    } else if (edit_skin && menu_change) {
        if (!send(d, g, (Rect){84, 93, 72, 72}) || !send(d, g, (Rect){60, 166, 120, 22}) ||
            !send(d, g, (Rect){20, 217, 200, 4}) || !send(d, g, (Rect){20, 227, 200, 20}) ||
            !send(d, g, (Rect){76, 253, 88, 26}))
            return false;
    } else if (cell_change && menu_change) {
        for (int j = 0; j < 2; j++) {
            int i = (j ? g->cursor : p->cursor) % 16;
            if (!send(d, g, (Rect){28 + (i % 4) * 48, 91 + (i / 4) * 36, 40, 31}))
                return false;
        }
        if (!send(d, g, (Rect){18, 59, 82, 18}) || !send(d, g, (Rect){124, 35, 52, 41}) ||
            !send(d, g, (Rect){22, 238, 194, 20}))
            return false;
    } else if (simple_menu && menu_change) {
        int stride = top_menu ? HOME_STEP : 28;
        int y = top_menu ? HOME_Y : g->page == PAUSE ? 120 : g->page == TRIALS ? 121 : 208;
        if (!send(d, g, (Rect){32, y + stride * p->cursor, 176, 26}) ||
            !send(d, g, (Rect){32, y + stride * g->cursor, 176, 26}))
            return false;
        if (g->page == TRIALS && !send(d, g, (Rect){20, 76, 200, 45}))
            return false;
    } else if (moving) {
        bool swing = p->tilt.x != g->tilt.x || p->tilt.y != g->tilt.y;
        if (swing && !send(d, g, (Rect){0, 34, W, 269}))
            return false;
        if (low_charge(p) != low_charge(g) && !send(d, g, (Rect){86, 15, 12, 7}))
            return false;
        int x = g->x + .5f, y = g->y + .5f, ox = p->x + .5f, oy = p->y + .5f;
        const Board *b = boards + g->level;
        if (b->seal.x && g->stamped != p->stamped && !refresh_item(d, g, b->seal))
            return false;
        if (b->rotor.x && g->clock / 8 % 16 != p->clock / 8 % 16 && !refresh_item(d, g, b->rotor))
            return false;
        if (b->blue_a.x && g->clock / 8 % 8 != p->clock / 8 % 8 &&
            (!refresh_item(d, g, b->blue_a) || !refresh_item(d, g, b->blue_b)))
            return false;
        if (b->plate.x && (g->pressed != p->pressed || g->bonus != p->bonus) &&
            !refresh_item(d, g, b->bonus))
            return false;
        if (b->plate.x && g->pressed != p->pressed) {
            Wall w = shortcut(b);
            if (!refresh_item(d, g, b->plate) ||
                !region(d, g, (Rect){w.x & ~1, w.y, w.r - w.x + 2, w.b - w.y}))
                return false;
        }
        if (b->bridge >= 0 && bridge_frame(g) != bridge_frame(p) &&
            !refresh_item(d, g, b->hole[b->bridge]))
            return false;
        if (b->glass >= 0 && (g->cracked != p->cracked || g->broken != p->broken) &&
            !refresh_item(d, g, b->hole[b->glass]))
            return false;
        if (!!g->toast_time != !!p->toast_time || (g->toast_time && g->toast != p->toast)) {
            if (!send(d, g, (Rect){76, 303, 150, 17}))
                return false;
        }
        for (int j = 0; j < 3; j++)
            if (glint(g, j) != glint(p, j) &&
                !region(d, g, (Rect){(b->gems[j].x - 7) & ~1, b->gems[j].y - 9, 12, 7}))
                return false;
        if ((g->sparks || p->sparks) &&
            (g->sparks != p->sparks || g->contact.x != p->contact.x || g->contact.y != p->contact.y)) {
            if (p->sparks && !region(d, g, (Rect){(p->contact.x - 8) & ~1, p->contact.y - 7, 18, 15}))
                return false;
            if (g->sparks && !region(d, g, (Rect){(g->contact.x - 8) & ~1, g->contact.y - 7, 18, 15}))
                return false;
        }
        if (g->recovering != p->recovering && !send(d, g, (Rect){78, 303, 148, 17}))
            return false;
        if ((g->flags & MAGNET) && field_frame(g) != field_frame(p) && !refresh_item(d, g, b->hole[0]))
            return false;
        if ((g->flags & GATE) && p->unlocked != g->unlocked)
            if (!refresh_item(d, g, b->key) || !refresh_item(d, g, b->goal) ||
                !send(d, g, (Rect){148, 303, 72, 16}))
                return false;
        if ((g->flags & SLIDER) && g->phase != p->phase) {
            Wall before = slider(p), after = slider(g);
            if ((before.r != after.r || before.b != after.b) &&
                !region(d, g,
                        b->vertical ? (Rect){(before.x - 1) & ~1, before.y, 8, 32}
                                    : (Rect){before.x & ~1, before.y, 32, 6}))
                return false;
        }
        if ((g->flags & BOOST) && p->clock / 3 != g->clock / 3 && !refresh_item(d, g, b->pad))
            return false;
        if ((g->flags & BREATH) && breath_frame(p) != breath_frame(g) && !refresh_item(d, g, b->hole[1]))
            return false;
        if (((p->page == FALL && p->scoring) || (g->page == FALL && g->scoring)) &&
            !refresh_item(d, g, b->goal))
            return false;
        if (b->portal.x && p->elapsed / 6 != g->elapsed / 6 && !refresh_item(d, g, b->portal))
            return false;
        if (p->collected != g->collected) {
            for (int i = 0; i < 3; i++)
                if (((p->collected ^ g->collected) & (1 << i)) && !refresh_item(d, g, b->gems[i]))
                    return false;
        }
        if (p->collected != g->collected || (p->sparkle && (!g->sparkle || p->pickup_id != g->pickup_id)))
            if (!send(d, g, (Rect){26, 303, 52, 16}))
                return false;
        if (p->sparkle != g->sparkle || (g->sparkle && (p->pickup_id != g->pickup_id || swing))) {
            if (p->sparkle && !clear_fleck(d, g, p))
                return false;
            if (g->sparkle && !clear_fleck(d, g, g))
                return false;
            if (p->sparkle &&
                (!g->sparkle || g->pickup_id != p->pickup_id ||
                 (25 - g->sparkle) * 8 / 25 != (25 - p->sparkle) * 8 / 25) &&
                !refresh_item(d, g, p->pickup))
                return false;
            if (g->sparkle && (!p->sparkle || p->pickup.x != g->pickup.x || p->pickup.y != g->pickup.y) &&
                !refresh_item(d, g, g->pickup))
                return false;
        }
        if (texture_changed(g, p) || x != ox || y != oy || p->warp != g->warp || p->page == FALL ||
            g->page == FALL) {
            // Tight alpha bounds validated by tests/artwork.py. Portal waves still use 24x24.
            int before = (g->warp || p->warp) ? 12 : 9, after = (g->warp || p->warp) ? 12 : 11;
            int left = (min(x, ox) - before) & ~1, right = (max(x, ox) + after + 1) & ~1;
            int top = min(y, oy) - before, bottom = max(y, oy) + after;
            if ((right - left) * (bottom - top) > 1400) {
                if (!region(d, g, (Rect){(ox - 12) & ~1, oy - 12, 26, 24}) ||
                    !region(d, g, (Rect){(x - 12) & ~1, y - 12, 26, 24}))
                    return false;
            } else if (!region(d, g, (Rect){left, top, right - left, bottom - top}))
                return false;
        }
        if (countdown(p) != countdown(g)) {
            int a = 210 * countdown(p) / (p->limit / 10), bwidth = 210 * countdown(g) / (g->limit / 10);
            int from = ((countdown(p) > 50) != (countdown(g) > 50)) ? 0 : min(a, bwidth);
            int to = max(a, bwidth);
            int l = (13 + from) & ~1, r = (14 + to) & ~1;
            if (from < to && !send(d, g, (Rect){l, 30, r - l, 3}))
                return false;
        }
        if (time_left(p) / 100 != time_left(g) / 100) {
            if (!send(d, g, (Rect){98, 10, 50, 18}))
                return false;
            if (has_deadline(g) && !(g->flags & GATE) && !send(d, g, (Rect){148, 303, 56, 17}))
                return false;
        }
        if (p->misses != g->misses && !send(d, g, (Rect){190, 10, 32, 18}))
            return false;
    } else if (g->page == CLEAR && g->ticks != p->ticks) {
        if (banner(g) != banner(p) && !send(d, g, (Rect){22, 280, 196, 24}))
            return false;
        if (p->ticks < 60) {
            if (p->ticks / 12 != g->ticks / 12 && !send(d, g, (Rect){154, 154, 52, 16}))
                return false;
            if (g->new_best && p->ticks / 3 != g->ticks / 3 &&
                (!flash_area(d, g, (Point){45, 94}) || !flash_area(d, g, (Point){195, 94})))
                return false;
        }
    } else if (g->page == ZERO && g->still != p->still) {
        if (!send(d, g, (Rect){46, 185, 148, 5}))
            return false;
    }
    if (!flush_regions(d, g))
        return false;
    d->last = *g;
    d->valid = true;
    return true;
}
