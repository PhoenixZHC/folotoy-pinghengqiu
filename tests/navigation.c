// Deterministic hand-operated sequence for the bilingual navigation reel.
#include "render.h"
#include "music.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;
static Synth synth;
static FILE *audio;
static uint16_t image[H][W], slabs[2][CAP];

static bool copy(Rect area, const uint16_t *pixels) {
    for (int row = 0; row < area.h; row++)
        memcpy(&image[area.y + row][area.x], pixels + row * area.w, 2 * area.w);
    return true;
}

static bool done(void) {
    return true;
}

static Display display = {.buf = {slabs[0], slabs[1]}, .submit = copy, .wait = done};

static void show(Page page, int cursor, int frames) {
    assert(game.page == page && game.cursor == cursor);
    for (int i = 0; i < frames; i++) {
        for (int t = 0; t < 4; t++) {
            tick(&game, true, 0, 0, -8192);
            play_events(&synth, &game);
            int16_t samples[160];
            mix_audio(&synth, sound_mix(&game), samples, 160);
            assert(fwrite(samples, sizeof samples, 1, audio) == 1);
        }
        assert(present(&display, &game) && drain(&display));
        assert(fwrite(image, sizeof image, 1, stdout) == 1);
    }
}

static void press(Key button, Page page, int cursor, int frames) {
    key(&game, button);
    show(page, cursor, frames);
}

int main(void) {
    FILE *f = fopen("firmware/main/orbit/art.bin", "rb");
    assert(f && !fseek(f, 0, SEEK_END));
    long len = ftell(f);
    rewind(f);
    uint16_t *pixels = malloc(len);
    assert(pixels && fread(pixels, len, 1, f) == 1 && mount_art(pixels, len));
    fclose(f);
    audio = fopen("simulator/build/navigation.pcm", "wb");
    assert(audio);
    init_game(&game, NULL);
    game.battery = 86;
    show(HOME, 0, 35);
    press(UP, HOME, 4, 19);
    press(OK, HOME, 4, 39);
    assert(game.save.english);
    press(UP, HOME, 3, 14);
    press(OK, MORE, 0, 33);
    press(UP, MORE, 4, 11);
    press(UP, MORE, 3, 14);
    press(OK, GUIDE, 0, 40);
    press(OK, HOME, 0, 16);
    press(UP, HOME, 4, 13);
    press(OK, HOME, 4, 30);
    assert(!game.save.english);
    press(UP, HOME, 3, 13);
    press(OK, MORE, 0, 35);
    press(UP, MORE, 4, 14);
    press(OK, HOME, 0, 24);
    fclose(audio);
    free(pixels);
}
