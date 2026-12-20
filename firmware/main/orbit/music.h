#pragma once
#include "game.h"
enum { RATE = 16000, SONGS = 5, DELAY = 2512 };
typedef struct {
    uint32_t phase, increment;
    int age, length, gain, harmonic;
} Note;
typedef struct {
    Sound id;
    int time, force, previous, tail;
    uint32_t phase;
    Note ring[2];
} Effect;
typedef struct {
    int song, step, within, echo;
    Note bass, pad[2], lead[2], keys[2], partial[2];
    uint32_t shaker;
    int16_t delay[DELAY];
} Score;
typedef struct {
    Score score;
    Effect lane[CHANNELS];
    int speed, envelope, noise, music_gain, fx_gain, duck;
    uint32_t roll, seed;
} Synth;
// One atomic word keeps the score and both level changes on the same sample.
static inline int mix_config(int song, int music, int fx) {
    return (song << 8) | (music << 4) | fx;
}
int sound_mix(const Game *g);
void play_events(Synth *s, Game *g);
void play_fx(Synth *s, Sound fx, int force);
void mix_audio(Synth *s, int config, int16_t *dst, int count);
