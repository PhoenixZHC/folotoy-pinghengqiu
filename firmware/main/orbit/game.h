#pragma once
#include <stdbool.h>
#include <stdint.h>
enum {
    COUNT = 32,
    W = 240,
    H = 320,
    CAP = 240 * 20,
    SAVE_MAGIC = 0x53540107,
    RACE_MAGIC = 0x53540106,
    STAR_MAGIC = 0x53540105,
    ALBUM_MAGIC = 0x53540104,
    LEGACY_MAGIC = 0x53540103
};
typedef struct {
    int16_t x, y;
} Point;
typedef struct {
    int16_t x, y, r, b;
} Wall;
typedef struct {
    Point start, goal;
    int nw, nh;
    Wall wall[42];
    Point hole[12], gems[3], portal, exits[3];
    int flags, spring, vertical;
    Point key, pad, belt, shutter;
    Point seal, blue_a, blue_b, rotor, plate, rail, bonus;
    int axis, bridge, glass, repel;
} Board;
enum { SPRING = 1, ICE = 2, SAND = 4, SLIDER = 8, GATE = 16, MAGNET = 32, BOOST = 64, BREATH = 128 };
typedef enum { CLASSIC, TIMED, LIFE, MIRROR, DAILY, CUSTOM, RUSH } Mode;
extern const Board boards[COUNT];
typedef enum {
    HOME,
    SELECTOR,
    GUIDE,
    OPTIONS,
    ZERO,
    PLAY,
    FALL,
    PAUSE,
    CLEAR,
    FINALE,
    FAULT,
    TRIALS,
    SKINS,
    DATE_PICK,
    FAILED,
    LOGBOOK,
    LAB,
    MOTION_CHECK,
    MORE
} Page;
typedef enum { MOTION_READY, MOTION_ABSENT, MOTION_IO, MOTION_STALE, MOTION_PENDING } MotionStatus;
typedef enum { UP, DOWN, OK } Key;
typedef enum {
    SILENT,
    TAP,
    HIT,
    LOST,
    WIN,
    START,
    PICKUP,
    WARP,
    BOUNCE,
    UNLOCK,
    COUNTDOWN,
    WARNING,
    SHATTER,
    MEDAL
} Sound;
enum { CONTACT, ITEM, ALERT, RESULT, CHANNELS };
static inline int sound_channel(Sound id) {
    return id == TAP || id == HIT || id == BOUNCE   ? CONTACT
           : id == WARNING || id == COUNTDOWN       ? ALERT
           : id == WIN || id == LOST || id == START ? RESULT
                                                    : ITEM;
}
typedef struct {
    uint32_t magic, best[COUNT];
    uint8_t unlocked, current, audio, sensitivity;
    uint8_t album[COUNT];
    uint8_t stars[COUNT], skin, streak;
    // Formerly reserved. Zero pair means legacy audio mode, otherwise store level + 1.
    uint8_t music_volume, fx_volume;
    uint32_t date, daily_best;
    uint32_t timed[COUNT], mirror[COUNT];
    uint8_t seals, chain, rush, english; // Reserved zero in prior saves means Chinese.
    uint8_t score[COUNT];
    uint32_t dates[30], times[30];
    uint32_t clears, pits, travel, active;
} Save;
typedef struct {
    Save save;
    Page page;
    int cursor, level, elapsed, misses, ticks, still, stale, fresh, lock, hit_cd, battery;
    float x, y, vx, vy, tx, ty, cx, cy;
    Point target;
    bool scoring, dirty, new_best, resume, storage_error, audio_error;
    Sound sound[CHANNELS];
    int force[CHANNELS];
    MotionStatus sensor_issue;
    uint32_t rng;
    uint8_t collected, warp, landing, sparkle;
    Point pickup;
    Mode mode;
    int flags, phase, clock, limit, date, field, today, reward, pickup_id;
    bool unlocked, on_pad;
    uint8_t award;
    float spin_x, spin_y;
    int low_x, high_x, low_y, high_y;
    int pose, quiet;
    float trim_x, trim_y;
    bool signal_lost, recovering;
    uint32_t page_serial; // Detect reentry when display frames are skipped.
    int ground, field_type, stage, deadline;
    uint32_t shuffle;
    uint8_t order[COUNT];
    unsigned earned;
    bool stamped, pressed, bonus, cracked, broken, blue_lock;
    int chain, longest, chain_window, points, toast, toast_time;
    Point warp_from, warp_to;
    int sparks;
    Point contact;
    uint32_t clears, pits, active;
    float travel;
    uint32_t before_daily;
    // Display-only, in board coordinates. Never feeds back into physics.
    int view_x, view_y, view_clock;
    Point tilt;
    bool from_pause, editing;
    int preview;
} Game;
enum { DEFAULT_MUSIC = 6, DEFAULT_FX = 8, MAX_LEVEL = 10 };
static inline int saved_volume(const Save *s, int row) {
    if (row == 1)
        return s->music_volume ? s->music_volume - 1 : s->audio == 1 ? 0 : DEFAULT_MUSIC;
    return s->fx_volume ? s->fx_volume - 1 : DEFAULT_FX;
}
static inline int volume(const Game *g, int row) {
    if (g->page == OPTIONS && g->editing && g->cursor == row)
        return g->preview;
    return saved_volume(&g->save, row);
}
static inline bool audible(const Game *g) {
    bool adjusting = g->page == OPTIONS && g->editing && g->preview != saved_volume(&g->save, g->cursor);
    return (g->save.audio || adjusting) && (volume(g, 1) || volume(g, 2));
}
int bridge_frame(const Game *g);
Wall shortcut(const Board *b);
int badge_mask(const Save *s);
bool complete_album(const Save *s);
int book_pages(const Save *s);
int tally(const uint8_t *bits);
Wall slider(const Game *g);
int pulse(const Game *g);
int speed(const Game *g);
const uint32_t *race_times(const Save *s, Mode mode);
static inline bool has_deadline(const Game *g) {
    return g->mode == TIMED || (g->mode == CUSTOM && g->deadline);
}
uint32_t daily_time(const Save *s, uint32_t date);
int time_left(const Game *g);
void bank_stats(Game *g);
static inline bool can_retry_motion(const Game *g) {
    return g->page == MOTION_CHECK && (g->sensor_issue == MOTION_IO || g->sensor_issue == MOTION_STALE);
}
void begin_motion_check(Game *g);
void update_motion_check(Game *g, MotionStatus status);
void init_game(Game *g, const Save *s);
bool load_record(Save *s, unsigned length);
bool valid_save(const Save *s);
void key(Game *g, Key k);
void tick(Game *g, bool fresh, int ax, int ay, int az);
