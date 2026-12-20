#include "music.h"
#include "pacing.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <assert.h>
#include <string.h>
#include "display_test.h"

static void press(Game *g, Key keycode) {
    key(g, keycode);
    frame(g);
}
static void settings(void) {
    Game g;
    for (int mode = 0; mode < 3; mode++) {
        Save old = {.magic = SAVE_MAGIC, .sensitivity = 1, .audio = mode};
        assert(load_record(&old, 760));
        init_game(&g, &old);
        assert(sound_mix(&g) == mix_config(0, mode == 2 ? 6 : 0, mode ? 8 : 0));
        press(&g, DOWN);
        press(&g, DOWN);
        press(&g, OK);
        press(&g, OK);
        press(&g, OK);
        assert(sound_mix(&g) == mix_config(0, mode == 2 ? 6 : 0, mode ? 8 : 0));
    }
    for (int row = 1; row <= 2; row++) {
        press(&g, DOWN);
        g.dirty = false;
        press(&g, OK);
        for (int i = 0; i < 11; i++)
            press(&g, DOWN);
        assert(!volume(&g, row));
        for (int i = 1; i <= 11; i++) {
            press(&g, UP);
            assert(volume(&g, row) == (i > 10 ? 10 : i));
        }
        assert(!g.dirty);
        press(&g, OK);
        assert(g.dirty && saved_volume(&g.save, row) == 10);
    }
    Save saved = g.save;
    assert(valid_save(&saved));
    init_game(&g, &saved);
    assert(sound_mix(&g) == mix_config(0, 10, 10));
    saved.music_volume = 12;
    assert(!valid_save(&saved));
    saved.music_volume = 0;
    assert(!valid_save(&saved));
    press(&g, OK);
    for (int i = 0; i < 60; i++)
        tick(&g, true, 0, 0, -8192);
    assert(g.page == PLAY);
    frame(&g);
    frame(&g);
    int elapsed = g.elapsed;
    float x = g.x, y = g.y;
    press(&g, OK);
    press(&g, UP);
    press(&g, UP);
    press(&g, OK);
    assert(g.page == OPTIONS && g.from_pause && sound_mix(&g) == mix_config(1, 10, 10));
    for (int i = 0; i < 200; i++)
        tick(&g, true, 1900, 0, -7970);
    assert(g.x == x && g.y == y && elapsed == g.elapsed);
    for (int row = 1; row <= 2; row++) {
        press(&g, DOWN);
        press(&g, OK);
        for (int i = 0; i < 10; i++)
            press(&g, DOWN);
        press(&g, OK);
        assert(sound_mix(&g) == mix_config(1, 0, row == 1 ? 10 : 0));
    }
    press(&g, UP);
    press(&g, UP);
    press(&g, OK);
    assert(sound_mix(&g) == mix_config(1, 6, 8));
    press(&g, UP);
    g.storage_error = true;
    frame(&g);
    for (int i = 0; i < 12; i++)
        tick(&g, false, 0, 0, 0);
    press(&g, OK);
    assert(g.page == PAUSE && g.signal_lost);
    press(&g, OK);
    assert(g.page == ZERO && g.resume);
    puts("PASS legacy modes, independent previews, clamping, confirmed saves, reboot, paused IMU loss");
}

static long long energy(const int16_t *buf, int n) {
    long long energy = 0;
    for (int i = 0; i < n; i++)
        energy += (int)buf[i] * buf[i];
    return energy;
}
static int peak(const int16_t *buf, int count) {
    int max = 0;
    for (int i = 0; i < count; i++)
        if (abs(buf[i]) > max)
            max = abs(buf[i]);
    return max;
}
static void mix_tests(void) {
    int16_t buf[9600], ref[9600];
    for (int bus = 0; bus < 2; bus++) {
        long long prev = -1;
        for (int level = 0; level <= 10; level++) {
            Synth s = {0};
            if (bus)
                play_fx(&s, WIN, 0);
            mix_audio(&s, mix_config(0, bus ? 0 : level, bus ? level : 0), buf, 9600);
            long long e = energy(buf, 9600);
            assert(e > prev && (level || !e));
            prev = e;
        }
    }
    int high = 0;
    for (int size = 160; size <= 320; size += 80) {
        Synth s = {.speed = 190};
        play_fx(&s, WIN, 0);
        play_fx(&s, PICKUP, 3);
        play_fx(&s, WARNING, 0);
        play_fx(&s, HIT, 230);
        for (int i = 0; i < 9600; i += size) {
            mix_audio(&s, mix_config(3, 10, 10), buf + i, size);
            if (!i) {
                for (int j = 0; j < CHANNELS; j++)
                    assert(s.lane[j].id);
                assert(s.duck > 500);
            }
        }
        high = peak(buf, 9600);
        if (size == 160)
            memcpy(ref, buf, sizeof ref);
        else
            assert(!memcmp(buf, ref, sizeof ref));
        s.speed = 0;
        mix_audio(&s, 0, buf, 9600);
        assert(!energy(buf + 1024, 9600 - 1024));
        play_fx(&s, WIN, 0);
        mix_audio(&s, 0, buf, 240);
        mix_audio(&s, mix_config(0, 0, 10), buf, 9600);
        assert(!energy(buf, 9600));
    }
    assert(high > 5000 && high < 31500);
    _Static_assert(offsetof(Synth, speed) == sizeof(Score) + sizeof(Effect) * CHANNELS, "speed layout");
    FILE *offset = fopen("simulator/build/speed.offset", "w");
    assert(offset);
    fprintf(offset, "%zu", offsetof(Synth, speed));
    fclose(offset);
    FILE *pcm = fopen("simulator/build/overlap.pcm", "wb");
    assert(pcm && fwrite(ref, sizeof ref, 1, pcm) == 1);
    fclose(pcm);
    printf("PASS 11 levels per bus, silence, four simultaneous cues, ducking, 160/240/320 block "
           "identity, peak %d, synth %zu bytes\n",
           high, sizeof(Synth));
}
static void previews(void) {
    static const int eighth[SONGS] = {6000, 4800, 6400, 4240, 5320};
    FILE *f = fopen("simulator/build/score.pcm", "wb");
    assert(f);
    int16_t buf[320];
    for (int song = 0; song < SONGS; song++) {
        Game g = {.page = song ? PLAY : HOME, .level = song ? (song - 1) * 8 : 0, .save = {.audio = 2}};
        assert(sound_mix(&g) == mix_config(song, 6, 8));
        Synth s = {0};
        int max = 0;
        int length = eighth[song] * 128;
        for (int i = 0; i < length; i += 320) {
            mix_audio(&s, mix_config(song, 9, 0), buf, 320);
            assert(energy(buf, 320) > 0);
            int p = peak(buf, 320);
            if (p > max)
                max = p;
            assert(fwrite(buf, sizeof buf, 1, f) == 1);
        }
        assert(!s.score.within && !s.score.step && max > 4000 && max < 26000);
        int last = buf[319];
        mix_audio(&s, mix_config(song, 9, 0), buf, 320);
        int delta = abs(buf[0] - last);
        assert(delta < 1000);
        mix_audio(&s, mix_config((song + 1) % SONGS, 9, 0), buf, 320);
        for (int j = 0; j < 4; j++)
            mix_audio(&s, mix_config((song + 1) % SONGS, 9, 0), buf, 320);
        assert(s.score.song == (song + 1) % SONGS);
        printf("PASS score %d loop %.2fs peak %d seam delta %d\n", song, (double)length / RATE, max,
               delta);
    }
    fclose(f);
    f = fopen("simulator/build/cues.pcm", "wb");
    assert(f);
    Synth s = {0};
    const int order[] = {TAP,     START, HIT,       BOUNCE,  PICKUP, PICKUP, PICKUP, UNLOCK,
                         SHATTER, WARP,  COUNTDOWN, WARNING, LOST,   MEDAL,  WIN};
    for (unsigned i = 0; i < sizeof order / sizeof *order; i++) {
        play_fx(&s, order[i], order[i] == PICKUP ? (int)i - 3 : 180);
        for (int k = 0; k < 50; k++) {
            s.speed = i == 1 && k > 10 ? 4 * (k - 10) : 0;
            mix_audio(&s, mix_config(0, 0, 8), buf, 320);
            assert(fwrite(buf, sizeof buf, 1, f) == 1);
        }
    }
    fclose(f);
    puts("PASS five scores, 13 cues, triple pickup and speed-sensitive rolling");
}
// Capture actual settings frames and mix, advancing by two 10 ms game ticks per video frame.
static void reel(void) {
    static const struct {
        int frame;
        Key key;
    } inputs[] = {{45, DOWN},  {60, DOWN},  {90, OK},    {150, DOWN}, {190, OK},   {230, UP},
                  {250, UP},   {270, UP},   {290, UP},   {360, DOWN}, {370, DOWN}, {380, DOWN},
                  {390, DOWN}, {400, DOWN}, {410, DOWN}, {420, DOWN}, {430, DOWN}, {440, DOWN},
                  {450, DOWN}, {500, OK},   {540, DOWN}, {570, OK},   {605, DOWN}, {635, DOWN},
                  {665, DOWN}, {695, UP},   {725, UP},   {755, UP},   {795, OK},   {835, UP},
                  {855, OK},   {875, UP},   {890, UP},   {905, UP},   {920, UP},   {935, UP},
                  {950, UP},   {980, OK},   {1000, UP},  {1030, OK},  {1100, OK}};
    FILE *frames = fopen("simulator/build/levels.rgb565", "wb");
    FILE *audio = fopen("simulator/build/levels.pcm", "wb");
    assert(frames && audio);
    Game g;
    init_game(&g, NULL);
    Synth s = {0};
    unsigned index = 0;
    for (int i = 0; i < 1200; i++) {
        if (index < sizeof inputs / sizeof *inputs && inputs[index].frame == i)
            key(&g, inputs[index++].key);
        if (i == 475)
            assert(sound_mix(&g) == 8);
        if (i == 1050)
            assert(!sound_mix(&g));
        tick(&g, true, 0, 0, -8192);
        tick(&g, true, 0, 0, -8192);
        if (!i || (index && inputs[index - 1].frame == i))
            frame(&g);
        assert(fwrite(pixel, sizeof pixel, 1, frames) == 1);
        int16_t buf[320];
        play_events(&s, &g);
        mix_audio(&s, sound_mix(&g), buf, 320);
        if (i > 1030 && i < 1100)
            assert(!energy(buf, 320));
        assert(fwrite(buf, sizeof buf, 1, audio) == 1);
    }
    assert(sound_mix(&g) == mix_config(0, 6, 8));
    fclose(frames);
    fclose(audio);
    puts("PASS 24s sound settings reel, zero music, mute and recall");
}
int main(void) {
    settings();
    mix_tests();
    previews();
    reel();
}
