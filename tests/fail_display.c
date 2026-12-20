#include "render.h"
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "display_test.h"
static bool reject(Rect r, const uint16_t *p) {
    (void)r;
    (void)p;
    return false;
}
static bool timeout(void) {
    return false;
}
int main(void) {
    Game g;
    init_game(&g, NULL);
    frame(&g);
    key(&g, OK);
    for (int i = 0; i < 80; i++) {
        tick(&g, true, 0, 0, -8192);
        frame(&g);
    }
    // Switch pages with hardware flags set so that every warning position is tested.
    g.audio_error = g.storage_error = true;
    g.battery = 7;
    key(&g, OK);
    frame(&g);
    key(&g, UP);
    key(&g, OK);
    frame(&g);
    key(&g, OK);
    for (int i = 0; i < 125; i++)
        tick(&g, false, 0, 0, 0);
    assert(g.page == FAULT);
    for (int i = 0; i < 3; i++) {
        g.sensor_issue = i;
        frame(&g);
    }
    // Exercise failure during a two-slab update, and refuse all further writes.
    Display d = {.buf = {slab[0], slab[1]}, .submit = send_test, .wait = timeout};
    assert(!present(&d, &g) && d.failed && d.busy && pending);
    unsigned old = blocks;
    key(&g, DOWN);
    assert(!present(&d, &g) && !drain(&d) && blocks == old);
    assert(wait_test());
    d = (Display){.buf = {slab[0], slab[1]}, .submit = reject, .wait = wait_test};
    assert(!present(&d, &g) && d.failed && !d.busy);
    assert(!present(&d, &g) && !drain(&d));
    puts("DMA timeout, rejected submit, no in-flight reuse and UI warnings PASS");
    return 0;
}
