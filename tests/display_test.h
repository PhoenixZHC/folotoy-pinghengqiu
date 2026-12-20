#include "render.h"
#include <string.h>
#include <limits.h>
static uint16_t pixel[W * H], check[W * H], slab[2][CAP], shadow[CAP], *raw;
static const uint16_t *pending;
static Rect window;
static unsigned frames, blocks, rolling_frames;
static unsigned long long bytes, rolling_bytes;
static bool send_test(Rect r, const uint16_t *src) {
    assert(!pending && r.x >= 0 && r.y >= 0 && r.x + r.w <= W && r.y + r.h <= H && r.w * r.h <= CAP);
    assert(r.w % 2 == 0);
    pending = src;
    window = r;
    memcpy(shadow, src, r.w * r.h * 2);
    blocks++;
    bytes += r.w * r.h * 2;
    return true;
}
static bool wait_test(void) {
    Rect r = window;
    assert(pending && !memcmp(shadow, pending, r.w * r.h * 2));
    for (int i = 0; i < r.h; i++)
        memcpy(pixel + (r.y + i) * W + r.x, pending + i * r.w, r.w * 2);
    pending = NULL;
    return true;
}
static Display screen = {.buf = {slab[0], slab[1]}, .submit = send_test, .wait = wait_test};
static void report(void) {
    printf("%u frames compared, %u transfers, %.1f bytes per motion frame across %u frames\n", frames,
           blocks, (double)rolling_bytes / rolling_frames, rolling_frames);
    free(raw);
}
static void frame(const Game *g) {
    if (!raw) {
        FILE *f = fopen("firmware/main/orbit/art.bin", "rb");
        assert(f);
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        rewind(f);
        raw = malloc(size);
        assert(raw && fread(raw, 1, size, f) == (size_t)size && mount_art(raw, size));
        fclose(f);
        atexit(report);
    }
    bool moving = g->page == PLAY && screen.last.page == PLAY;
    unsigned long long old = bytes;
    assert(present(&screen, g));
    assert(drain(&screen));
    if (moving) {
        rolling_frames++;
        rolling_bytes += bytes - old;
    }
    paint_window(g, (Rect){0, 0, W, H}, check);
    if (memcmp(check, pixel, sizeof pixel)) {
        for (int i = 0; i < W * H; i++)
            if (pixel[i] != check[i]) {
                fprintf(stderr,
                        "render mismatch frame %u at %d,%d page %d level %d cursor %d ticks %d got %04x "
                        "expected %04x\n",
                        frames, i % W, i / W, g->page, g->level + 1, g->cursor, g->ticks, pixel[i],
                        check[i]);
                abort();
            }
    }
    assert(!pixel[0] && !pixel[W - 1] && !pixel[W * H - 1]);
    frames++;
}
static inline void snap(const Game *g, const char *name) {
    frame(g);
    char file[200];
    snprintf(file, sizeof file, "reports/%s.raw", name);
    FILE *f = fopen(file, "wb");
    assert(f);
    assert(fwrite(pixel, sizeof pixel, 1, f) == 1);
    fclose(f);
}
