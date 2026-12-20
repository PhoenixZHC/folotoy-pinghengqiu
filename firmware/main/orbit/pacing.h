#pragma once
#include "game.h"
enum { STEP_MS = 10, MAX_BATCH = 12 };
// The step clock is unsigned, including rollover. Keep the fractional remainder.
// An exceptional stall cannot safely be replayed from the sensor queue.
static inline void protect_stall(Game *g, uint32_t *step, uint32_t now) {
    if (now - *step < (MAX_BATCH + 1) * STEP_MS)
        return;
    *step = now;
    if (g->page == PLAY)
        key(g, OK);
    if (g->page == PAUSE || (g->page == OPTIONS && g->from_pause))
        g->signal_lost = true;
    if (g->page == ZERO)
        g->still = 0;
}
static inline bool step_due(uint32_t *step, uint32_t now) {
    if (now - *step < STEP_MS)
        return false;
    *step += STEP_MS;
    return true;
}
static inline bool available_at(uint32_t stamp, uint32_t step) {
    return (int32_t)(step - stamp) >= 0;
}

// Keep the IMU and key scanner live. Only idle, non-playing screens can go dark.
typedef struct {
    uint32_t last;
    int light;
} IdleScreen;
static inline bool idle_key(IdleScreen *s, uint32_t now) {
    bool wake_only = s->light == 0;
    s->last = now;
    return wake_only;
}
static inline int backlight(IdleScreen *s, Page page, uint32_t now) {
    if (page == PLAY || page == FALL || page == ZERO)
        s->last = now;
    uint32_t age = now - s->last;
    return age >= 180000 ? 0 : age >= 60000 ? 18 : 72;
}
