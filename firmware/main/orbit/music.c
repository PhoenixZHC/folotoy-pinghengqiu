// Original score for Orbit. Eight eighth notes per bar, MIDI pitches, 0 rests.
// The second eight bars reuse the tune with a new response and accompaniment.
#include "music.h"
#include <string.h>

enum { G, Em, C, D, Am, Bm };
static const uint8_t chords[][5] = {{43, 55, 59, 62, 69}, {40, 55, 59, 64, 66}, {36, 55, 60, 64, 71},
                                    {38, 57, 62, 66, 71}, {45, 57, 60, 64, 67}, {47, 54, 59, 62, 69}};
typedef struct {
    int eighth, overtone;
    uint8_t harmony[8], pattern[8], melody[8][8], response[4][8];
} Song;
static const Song songs[SONGS] = {
    // Observatory. Felt keys, a rising fifth and its answer.
    {6000,
     24,
     {G, D, Em, C, G, Bm, Am, D},
     {1, 0, 3, 2, 0, 4, 0, 2},
     {{71, 0, 74, 0, 0, 69, 67, 0},
      {66, 0, 69, 0, 0, 0, 62, 0},
      {64, 0, 67, 71, 0, 0, 69, 0},
      {67, 0, 0, 64, 0, 0, 0, 0},
      {71, 0, 74, 0, 79, 0, 78, 0},
      {74, 0, 0, 71, 0, 69, 0, 0},
      {72, 0, 71, 0, 69, 0, 64, 0},
      {66, 0, 0, 0, 0, 0, 67, 69}},
     {{79, 0, 78, 0, 74, 0, 71, 0},
      {69, 0, 0, 0, 66, 0, 0, 0},
      {72, 0, 0, 71, 69, 0, 67, 0},
      {69, 0, 0, 0, 0, 0, 0, 0}}},
    // Workshop. Short wooden mallet strokes, syncopated upbeats.
    {4800,
     50,
     {G, Em, Am, D, Bm, Em, C, D},
     {1, 0, 2, 3, 0, 1, 3, 0},
     {{67, 0, 71, 74, 0, 71, 0, 69},
      {67, 0, 64, 0, 0, 0, 62, 0},
      {60, 0, 64, 67, 0, 64, 0, 67},
      {69, 0, 0, 66, 0, 0, 0, 0},
      {71, 0, 0, 69, 66, 0, 62, 0},
      {64, 0, 67, 0, 71, 0, 0, 0},
      {72, 0, 0, 71, 67, 0, 64, 0},
      {62, 0, 66, 0, 69, 0, 0, 0}},
     {{74, 0, 0, 71, 0, 69, 0, 66},
      {67, 0, 71, 0, 76, 0, 74, 0},
      {72, 0, 67, 0, 0, 64, 0, 67},
      {69, 0, 0, 66, 0, 0, 0, 62}}},
    // Ice ruins. Glass harmonics over open suspended chords.
    {6400,
     74,
     {Em, C, G, D, Am, Em, C, Bm},
     {0, 2, 0, 0, 1, 0, 4, 0},
     {{76, 0, 0, 0, 71, 0, 74, 0},
      {72, 0, 0, 0, 0, 67, 0, 0},
      {71, 0, 0, 69, 0, 0, 67, 0},
      {66, 0, 0, 0, 0, 0, 0, 0},
      {69, 0, 0, 0, 72, 0, 76, 0},
      {79, 0, 0, 78, 76, 0, 0, 0},
      {74, 0, 0, 0, 72, 0, 67, 0},
      {71, 0, 0, 0, 0, 0, 0, 0}},
     {{72, 0, 0, 0, 69, 0, 64, 0},
      {67, 0, 0, 0, 71, 0, 0, 0},
      {64, 0, 0, 67, 0, 0, 72, 0},
      {71, 0, 0, 0, 0, 0, 0, 0}}},
    // Clockworks. Off-beat ostinato and a light mechanical backbeat.
    {4240,
     34,
     {Em, Bm, C, D, Em, G, Am, Bm},
     {1, 3, 2, 0, 1, 3, 0, 2},
     {{64, 0, 0, 67, 0, 71, 0, 0},
      {66, 0, 0, 62, 0, 66, 69, 0},
      {67, 0, 0, 64, 0, 60, 0, 0},
      {62, 0, 66, 0, 0, 69, 0, 0},
      {71, 0, 0, 74, 0, 76, 0, 0},
      {74, 0, 71, 0, 0, 67, 0, 0},
      {69, 0, 0, 64, 0, 67, 0, 0},
      {66, 0, 0, 62, 0, 0, 0, 0}},
     {{76, 0, 71, 0, 0, 67, 0, 0},
      {74, 0, 0, 71, 0, 67, 0, 0},
      {72, 0, 0, 69, 0, 67, 0, 64},
      {66, 0, 0, 0, 0, 0, 62, 0}}},
    // Star maze. Long bell tails with a high answering figure.
    {5320,
     42,
     {C, D, Bm, Em, Am, G, C, D},
     {1, 0, 3, 4, 0, 2, 3, 0},
     {{67, 0, 0, 72, 0, 0, 71, 0},
      {69, 0, 74, 0, 0, 0, 78, 0},
      {78, 0, 0, 74, 0, 0, 71, 0},
      {76, 0, 0, 0, 0, 0, 0, 0},
      {72, 0, 0, 76, 0, 0, 79, 0},
      {74, 0, 0, 0, 71, 0, 69, 0},
      {67, 0, 64, 0, 0, 67, 0, 72},
      {69, 0, 0, 0, 0, 0, 0, 0}},
     {{81, 0, 0, 79, 0, 76, 0, 0},
      {79, 0, 74, 0, 0, 71, 0, 0},
      {72, 0, 0, 71, 0, 67, 0, 0},
      {69, 0, 0, 0, 0, 0, 62, 0}}}};
int sound_mix(const Game *g) {
    if (g->page == MOTION_CHECK)
        return 0;
    bool board = g->page == PLAY || g->page == FALL || g->page == ZERO || g->page == FAULT ||
                 g->page == PAUSE || g->page == CLEAR || g->page == FAILED ||
                 (g->page == OPTIONS && g->from_pause);
    int song = board ? 1 + g->level / 8 : 0;
    return audible(g) ? mix_config(song, volume(g, 1), volume(g, 2)) : mix_config(song, 0, 0);
}
// 32-bit phase increments at 16 kHz for C2 .. B2.
static uint32_t tuning(int pitch) {
    static const uint32_t octave[] = {17557394, 18601411, 19707509, 20879378, 22120931, 23436310,
                                      24829905, 26306368, 27870626, 29527900, 31283720, 33143947};
    int key = pitch - 36;
    return octave[key % 12] << (key / 12);
}
// Parabolic sine approximation. The reduced argument keeps all products signed 32-bit.
static int sine(uint32_t phase) {
    int x = (int)(phase >> 16) - 32768;
    return (x * (32768 - (x < 0 ? -x : x))) >> 14;
}
static void note(Note *n, int pitch, int length, int gain, int harmonic) {
    *n = (Note){.increment = tuning(pitch), .length = length, .gain = gain, .harmonic = harmonic};
}
static int voice(Note *n, int attack) {
    if (n->age >= n->length)
        return 0;
    int t = n->age++;
    int e = 256 - (t * 256 / n->length);
    if (attack < 1000)
        e = (e * e) >> 8;
    if (t < attack)
        e = e * t / attack;
    n->phase += n->increment;
    int tone = sine(n->phase) + ((sine(n->phase * 2) * n->harmonic * e) >> 16);
    return (((tone * e) >> 8) * n->gain) >> 8;
}
static void arrange(Score *s, const Song *song) {
    int bar = s->step / 8, i = s->step % 8, len = song->eighth;
    const uint8_t *ch = chords[song->harmony[bar % 8]];
    if (!i) {
        note(&s->pad[0], ch[2], 8 * len, 22, 8);
        note(&s->pad[1], ch[3], 8 * len, 18, 4);
    }
    if (!i || i == 4)
        note(&s->bass, ch[0] + (i && s->song == 3 ? 12 : 0), 4 * len, i ? 32 : 47, 92);
    int k = song->pattern[i];
    if (bar >= 8 && i == 6 && !k)
        k = 3;
    if (k)
        note(&s->keys[i % 2], ch[k] + (s->song == 2 ? 12 : 0), 2 * len, 18, song->overtone);
    int pitch = bar >= 12 ? song->response[bar - 12][i] : song->melody[bar % 8][i];
    if (pitch) {
        Note *a = s->lead;
        int remaining0 = a[0].length - a[0].age, remaining1 = a[1].length - a[1].age;
        int length = s->song == 2 ? 4 * len : s->song == 1 || s->song == 3 ? 2 * len : 3 * len;
        int j = remaining0 > remaining1;
        note(&a[j], pitch, length, i % 2 ? 43 : 55, song->overtone);
        // Inharmonic mallet transients, a glass partial, a reed and a detuned choir.
        if (s->song) {
            static const int ratio[] = {0, 3940, 2710, 3000, 1004};
            static const int level[] = {0, 22, 19, 16, 24};
            Note *p = &s->partial[j];
            int duration = s->song == 1 ? 1400 : s->song == 2 ? len * 2 : length;
            note(p, pitch, duration, level[s->song], 0);
            p->increment = (p->increment / 1000) * ratio[s->song];
        }
    }
}
static int score_sample(Score *s) {
    const Song *song = &songs[s->song];
    if (!s->within)
        arrange(s, song);
    int v = voice(&s->bass, 160);
    int bright = 0;
    for (int i = 0; i < 2; i++) {
        v += voice(&s->pad[i], 3200);
        bright += voice(&s->lead[i], s->song == 4 ? 360 : 80) + voice(&s->keys[i], 48);
        bright += voice(&s->partial[i], s->song == 4 ? 620 : 48);
    }
    int tail = s->delay[s->echo];
    s->delay[s->echo] = (bright + tail) / 4;
    s->echo = (s->echo + 1) % DELAY;
    v += bright + tail;
    int t = s->within;
    if ((s->song == 3 || s->song == 1) && t < 960 && !(s->step & 1)) {
        int e = (960 - t) >> 2;
        int drum = (s->step & 2) ? sine((uint32_t)t * 208000000u) / 3
                                 : sine((uint32_t)t * (62000000u - t * 28000u));
        v += ((drum * e) >> 8) * e / (s->song == 3 ? 1800 : 3300);
    }
    if (s->song == 3 && t < 1000 && (s->step & 1)) {
        s->shaker = s->shaker * 1664525u + 1013904223u;
        int n = (int)(s->shaker >> 17) - 16384;
        int e = (1000 - t) >> 2;
        v += ((n * e) >> 8) * e / 5800;
    }
    if (++s->within == song->eighth) {
        s->within = 0;
        s->step = (s->step + 1) % 128;
    }
    return v;
}
// The key/collision, item, alert and resolution layers decay independently.
void play_fx(Synth *s, Sound id, int force) {
    if (id <= SILENT || id > MEDAL)
        return;
    int lane = sound_channel(id);
    Effect *e = &s->lane[lane];
    *e = (Effect){.id = id, .force = force < 0 ? 0 : force > 240 ? 240 : force, .tail = e->previous};
}
void play_events(Synth *s, Game *g) {
    for (int i = 0; i < CHANNELS; i++) {
        play_fx(s, g->sound[i], g->force[i]);
        g->sound[i] = SILENT;
    }
}
typedef struct {
    int spacing, length, gain;
    uint8_t pitch[6];
} Chime;
static const Chime chime[MEDAL + 1] = {
    [TAP] = {1200, 970, 66, {79}},
    [START] = {1120, 2240, 82, {67, 74}},
    [PICKUP] = {1040, 2080, 89, {79, 86}},
    [UNLOCK] = {1270, 2540, 86, {62, 69, 74}},
    [COUNTDOWN] = {1600, 1550, 110, {84}},
    [WARNING] = {1550, 2450, 107, {78, 71}},
    [MEDAL] = {1730, 3460, 90, {74, 79, 83, 86}},
    [WIN] = {1900, 3800, 98, {67, 71, 74, 79, 83, 86}},
};
static int effect(Effect *e, int noise) {
    if (!e->id)
        return 0;
    int t = e->time++, v = 0;
    const Chime *c = chime + e->id;
    if (c->spacing) {
        int index = t / c->spacing;
        if (index < 6 && t % c->spacing == 0 && c->pitch[index]) {
            int up = e->id != PICKUP ? 0 : e->force == 3 ? 7 : e->force == 2 ? 4 : 0;
            note(&e->ring[index % 2], c->pitch[index] + up, c->length, c->gain, index ? 32 : 58);
        }
        v = voice(&e->ring[0], 32) + voice(&e->ring[1], 32);
        if ((index >= 5 || !c->pitch[index + 1]) && e->ring[0].age >= e->ring[0].length &&
            e->ring[1].age >= e->ring[1].length)
            e->id = SILENT;
    } else {
        int hz, gain, duration;
        switch (e->id) {
        case HIT:
            hz = 310 - e->force / 2 + 25000 / (t + 45);
            duration = 1220;
            gain = 55 + e->force / 3;
            break;
        case BOUNCE:
            hz = 260 + 156000 / (t + 124);
            duration = 3850;
            gain = 84 + e->force / 6;
            break;
        case LOST:
            hz = 110 + 72000 / (t / 4 + 148);
            duration = 9400;
            gain = 120;
            break;
        case WARP:
            hz = t < 2900 ? 1080 - t / 3 : 114 + (t - 2900) / 3;
            duration = 7200;
            gain = 82;
            break;
        default: // Several scattered glass chips with independent attacks.
            duration = 4500;
            if (t == 0 || t == 580 || t == 1550 || t == 2550) {
                int pitch = t == 0 ? 89 : t == 580 ? 99 : t == 1550 ? 92 : 96;
                note(&e->ring[t == 580 || t == 2550], pitch, 1500, t ? 44 - t / 100 : 54, 72);
            }
            v = voice(&e->ring[0], 10) + voice(&e->ring[1], 10);
            if (t < 880)
                v += noise * (880 - t) / 1800;
            if (t + 1 == duration)
                e->id = SILENT;
            return e->previous = v;
        }
        e->phase += (uint32_t)hz * (UINT32_MAX / RATE);
        int env = 256 - t * 256 / duration;
        if (e->id == WARP)
            env = t < duration - 1200 ? 215 : (duration - t) * 215 / 1200;
        if (e->id == HIT)
            env = (env * env) >> 8;
        if (t < 24)
            env = env * t / 24;
        int body = sine(e->phase) + sine(e->phase * 2) / 4;
        if (e->id == WARP)
            body += sine(e->phase * 3 + (uint32_t)t * 16000000u) / 3 + noise / 10;
        if (e->id == HIT && t < 160)
            body += noise * (160 - t) / 240;
        v = ((body * env) >> 8) * gain / 256;
        if (t + 1 == duration)
            e->id = SILENT;
    }
    if (t < 48)
        v += e->tail * (48 - t) / 48;
    return e->previous = v;
}
static int approach(int v, int target, int step) {
    return v < target - step ? v + step : v > target + step ? v - step : target;
}
void mix_audio(Synth *s, int config, int16_t *dst, int count) {
    // Perceptual gain curve in Q10. Declick even when the screen goes to sleep.
    static const int gain[] = {0, 50, 76, 110, 158, 222, 308, 425, 580, 780, 1024};
    unsigned song = (unsigned)config >> 8, bg = (config >> 4) & 15, fx = config & 15;
    if (song >= SONGS || bg > MAX_LEVEL || fx > MAX_LEVEL)
        song = bg = fx = 0;
    for (int i = 0; i < count; i++) {
        if ((int)song != s->score.song && !s->music_gain) {
            memset(&s->score, 0, sizeof s->score);
            s->score.song = song;
        }
        bool change = (int)song != s->score.song;
        s->music_gain = approach(s->music_gain, change ? 0 : gain[bg], change ? 1 : 5);
        s->fx_gain = approach(s->fx_gain, gain[fx], 8);
        int v = 0;
        bool alert = s->fx_gain && (s->lane[ALERT].id || s->lane[RESULT].id);
        s->duck = approach(s->duck, alert ? 590 : 0, alert ? 6 : 1);
        if (s->music_gain)
            v = ((score_sample(&s->score) * s->music_gain) >> 10) * (1024 - s->duck) >> 10;
        if (s->fx_gain) {
            s->seed = s->seed * 1664525u + 1013904223u;
            int noise = (int)(s->seed >> 17) - 16384;
            int physical = effect(&s->lane[CONTACT], noise) + effect(&s->lane[ITEM], noise);
            s->envelope = approach(s->envelope, s->speed > 260 ? 260 : s->speed, 1);
            if (s->envelope) {
                s->noise += (noise - s->noise) >> 2;
                s->roll += (85 + s->envelope) * (UINT32_MAX / RATE);
                physical += (s->noise + sine(s->roll) / 5) * s->envelope / 1150;
            }
            int cues = effect(&s->lane[ALERT], noise) + effect(&s->lane[RESULT], noise);
            v += (cues + (physical * (1024 - s->duck) >> 10)) * s->fx_gain >> 10;
        } else if (s->envelope || s->lane[CONTACT].id || s->lane[ITEM].id || s->lane[ALERT].id ||
                   s->lane[RESULT].id) {
            memset(s->lane, 0, sizeof s->lane);
            s->envelope = 0;
        }
        // Compress exceptional coincident peaks, retaining headroom for the DAC.
        int a = v < 0 ? -v : v;
        if (a > 24576) {
            int over = a - 24576;
            a = 24576 + over * 6656 / (over + 6656);
            v = v < 0 ? -a : a;
        }
        dst[i] = (int16_t)v;
    }
}
