#pragma once
#include "game.h"
typedef struct {
    int x, y, w, h;
} Rect;
typedef struct {
    // Host and device both present big-endian RGB565 buffers in the same order.
    uint16_t *buf[2];
    bool (*submit)(Rect r, const uint16_t *data);
    bool (*wait)(void);
    int next;
    bool busy, valid, failed;
    // Small fixed queue for merging overlapping damage before DMA.
    Rect dirty[12];
    int count;
    Game last;
} Display;
extern const uint16_t *art;
bool mount_art(const uint16_t *pixels, unsigned bytes);
bool present(Display *d, const Game *g);
bool drain(Display *d);
void paint_window(const Game *g, Rect r, uint16_t *buf);
