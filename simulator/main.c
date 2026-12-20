#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "render.h"
#include "pacing.h"
#include "music.h"
#include <time.h>
#include <errno.h>
#include <assert.h>
static uint16_t image[H][W], slabs[2][CAP];
static bool upload(Rect r, const uint16_t *p) {
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++)
            image[y + r.y][x + r.x] = SDL_SwapBE16(p[y * r.w + x]);
    return true;
}
static bool ready(void) {
    return true;
}
static const char *savepath;
static bool save_file(const Save *s) {
    char tmp[1024];
    if (snprintf(tmp, sizeof tmp, "%s.part", savepath) >= (int)sizeof tmp)
        return false;
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;
    bool ok = fwrite(s, sizeof *s, 1, f) == 1;
    if (fclose(f) != 0)
        ok = false;
    return ok && rename(tmp, savepath) == 0;
}
static bool load_file(Save *s) {
    FILE *f = fopen(savepath, "rb");
    if (!f)
        return errno == ENOENT;
    size_t n = fread(s, 1, sizeof *s, f);
    bool ok = fgetc(f) == EOF && !ferror(f) && load_record(s, n);
    if (!ok)
        *s = (Save){0};
    fclose(f);
    return ok;
}
static void flush_progress(Game *g, bool writable, bool exiting, uint32_t now, uint32_t *last) {
    if (!writable || (!g->dirty && !(g->storage_error && (exiting || now - *last >= 2000))))
        return;
    *last = now;
    g->storage_error = !save_file(&g->save);
    g->dirty = false;
}
static void test_storage(Game *g) {
    // Only used with the disposable --test save. A file cannot be a parent directory.
    const char *original = savepath;
    Save check = {0};
    g->save.audio = 1;
    assert(save_file(&g->save));
    savepath = "simulator/build/test.sav/invalid";
    uint32_t last = 0, start = UINT32_MAX - 500;
    g->save.audio = 2;
    g->dirty = true;
    flush_progress(g, true, false, start, &last);
    assert(g->storage_error && !g->dirty && last == start);
    savepath = original;
    flush_progress(g, true, false, start + 1999, &last);
    assert(g->storage_error && load_file(&check) && check.audio == 1);
    flush_progress(g, true, false, start + 2000, &last);
    assert(!g->storage_error && load_file(&check) && check.audio == 2);
    FILE *bad = fopen(savepath, "wb");
    assert(bad && fputc(42, bad) == 42 && fclose(bad) == 0);
    bool ok = load_file(&check);
    assert(!ok);
    g->dirty = true;
    flush_progress(g, ok, true, start + 2010, &last);
    bad = fopen(savepath, "rb");
    assert(bad && fgetc(bad) == 42 && fgetc(bad) == EOF && fclose(bad) == 0);
    assert(remove(savepath) == 0);
    puts("PASS desktop save retry at 2s across rollover and corrupted file preservation");
}
static void input(Game *g, SDL_Keycode k) {
    if (k == SDLK_UP || k == SDLK_PAGEUP)
        key(g, UP);
    if (k == SDLK_DOWN || k == SDLK_PAGEDOWN)
        key(g, DOWN);
    if (k == SDLK_RETURN || k == SDLK_SPACE || k == SDLK_KP_ENTER)
        key(g, OK);
}
static void event(SDL_Keycode k) {
    SDL_Event e = {.type = SDL_KEYDOWN};
    e.key.keysym.sym = k;
    assert(SDL_PushEvent(&e) == 1);
}
int main(int argc, char **argv) {
    bool test = argc > 1 && !strcmp(argv[1], "--test");
    bool standard = (argc > 1 && !strcmp(argv[1], "--standard")) ||
                    (test && argc > 2 && !strcmp(argv[2], "--standard"));
    savepath = test ? "simulator/build/test.sav" : "simulator/progress.sav";
    if (test)
        remove(savepath);
    FILE *f = fopen("firmware/main/orbit/art.bin", "rb");
    if (!f) {
        perror("art.bin");
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long length = ftell(f);
    rewind(f);
    uint16_t *pixels = malloc(length);
    if (!pixels || fread(pixels, 1, length, f) != (size_t)length || !mount_art(pixels, length))
        return 2;
    fclose(f);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *win = SDL_CreateWindow("星轨  /  ORBIT    •    WASD 体感    ↑ ↓ 选择    Enter 确定",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 480, 640,
                                       SDL_WINDOW_RESIZABLE | (test ? SDL_WINDOW_HIDDEN : 0));
    SDL_Renderer *r = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE) : NULL;
    if (!r) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    SDL_RenderSetLogicalSize(r, W, H);
    SDL_Texture *tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
    if (!tex) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    SDL_AudioSpec spec = {.freq = RATE, .channels = 1, .format = AUDIO_S16SYS, .samples = 256};
    SDL_AudioDeviceID dev =
        SDL_InitSubSystem(SDL_INIT_AUDIO) == 0 ? SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0) : 0;
    if (dev)
        SDL_PauseAudioDevice(dev, 0);
    Save s = {0};
    Game g;
    bool good = load_file(&s);
    init_game(&g, &s);
    if (standard)
        begin_motion_check(&g);
    g.rng ^= (uint32_t)SDL_GetPerformanceCounter();
    g.battery = 83;
    g.storage_error = !good;
    g.audio_error = !dev;
    Synth syn = {0};
    Display d = {.buf = {slabs[0], slabs[1]}, .submit = upload, .wait = ready};
    bool run = true, drop = false, focused = true;
    uint32_t prev = SDL_GetTicks(), last = prev, prev_retry = prev;
    int i = 0;
    while (run) {
        if (test && standard) {
            if (i == 32)
                event(SDLK_DOWN);
            if (i == 33)
                event(SDLK_UP);
            if (i == 34)
                event(SDLK_RETURN);
            if (i == 70)
                event(SDLK_ESCAPE);
        } else if (test) {
            static const SDL_Keycode sequence[] = {
                SDLK_RETURN, SDLK_DOWN,   SDLK_DOWN, SDLK_RETURN, SDLK_DOWN, SDLK_DOWN,   SDLK_RETURN,
                SDLK_DOWN,   SDLK_RETURN, SDLK_UP,   SDLK_RETURN, SDLK_DOWN, SDLK_RETURN, SDLK_RETURN};
            if (!i)
                event(SDLK_RETURN);
            if (i == 77) {
                event(SDLK_RETURN); // Switch back to Chinese.
                event(SDLK_UP);
                event(SDLK_RETURN); // More
                event(SDLK_UP);
            }
            if (i >= 68 && i < 82)
                event(sequence[i - 68]);
            if (i == 76) {
                event(SDLK_UP);
                event(SDLK_RETURN); // English
            }
            if (i == 82 || i == 125 || i == 179 || i == 181) {
                SDL_Event focus = {.type = SDL_WINDOWEVENT};
                focus.window.event =
                    (i == 82 || i == 179) ? SDL_WINDOWEVENT_FOCUS_LOST : SDL_WINDOWEVENT_FOCUS_GAINED;
                assert(SDL_PushEvent(&focus) == 1);
            }
            if (i == 83 || i == 180)
                event(SDLK_DOWN); // Ignored while unfocused.
            if (i == 182) {
                Save unlocked = {
                    .magic = SAVE_MAGIC, .current = 31, .unlocked = 31, .audio = 2, .sensitivity = 1};
                for (int n = 0; n < COUNT; n++)
                    unlocked.best[n] = 1234;
                init_game(&g, &unlocked);
                for (int n = 0; n < 3; n++)
                    event(SDLK_DOWN);
                event(SDLK_SPACE);
                event(SDLK_DOWN);
                event(SDLK_SPACE);
            }
            if (i == 183)
                event(SDLK_PAGEUP);
            if (i == 184) {
                event(SDLK_RETURN);
                for (int n = 0; n < 3; n++)
                    event(SDLK_DOWN);
                event(SDLK_RETURN);
                event(SDLK_RETURN);
                for (int n = 0; n < 4; n++)
                    event(SDLK_DOWN);
                event(SDLK_RETURN);
            }
            if (i >= 185 && i <= 187) {
                event(SDLK_SPACE);
                event(SDLK_PAGEDOWN);
            }
            if (i == 188)
                event(SDLK_RETURN);
            if (i == 189) {
                event(SDLK_DOWN);
                event(SDLK_KP_ENTER);
            }
            if (i == 247)
                event(SDLK_DOWN);
            static const SDL_Keycode levels[] = {
                SDLK_UP,   SDLK_UP,     SDLK_RETURN, SDLK_DOWN,   SDLK_RETURN, SDLK_UP,   SDLK_RETURN,
                SDLK_DOWN, SDLK_RETURN, SDLK_DOWN,   SDLK_RETURN, SDLK_DOWN,   SDLK_DOWN, SDLK_RETURN};
            if (i >= 248 && i < 262)
                event(levels[i - 248]);
            if (i == 262)
                event(SDLK_ESCAPE);
        }
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT)
                run = false;
            if (ev.type == SDL_WINDOWEVENT) {
                if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    focused = false;
                    if (g.page == PLAY)
                        key(&g, OK);
                } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                    focused = true;
                    if (!test)
                        prev = SDL_GetTicks();
                }
            }
            if (focused && ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_ESCAPE)
                    run = false;
                if (k == SDLK_F2)
                    drop = !drop;
                if (g.page == TRIALS) {
                    time_t now = time(NULL);
                    struct tm *tm = localtime(&now);
                    if (tm)
                        g.today = (tm->tm_year + 1900) * 10000 + (tm->tm_mon + 1) * 100 + tm->tm_mday;
                }
                input(&g, k);
            }
        }
        const Uint8 *a = SDL_GetKeyboardState(NULL);
        int force = a[SDL_SCANCODE_LSHIFT] ? 2000 : 780;
        int x = (a[SDL_SCANCODE_D] - a[SDL_SCANCODE_A]) * force;
        int y = (a[SDL_SCANCODE_S] - a[SDL_SCANCODE_W]) * force;
        int mx, my;
        if (SDL_GetMouseState(&mx, &my) & SDL_BUTTON(SDL_BUTTON_LEFT)) {
            float u, v;
            SDL_RenderWindowToLogical(r, mx, my, &u, &v);
            x = (int)fmax(-2000, fmin(2000, (u - W / 2) * 18));
            y = (int)fmax(-2000, fmin(2000, (v - H / 2) * 16));
        }
        if (test && i >= 52 && i < 68)
            y = -1000;
        uint32_t now = test ? prev + 10 : SDL_GetTicks();
        if (!focused)
            prev = now;
        protect_stall(&g, &prev, now);
        while (step_due(&prev, now)) {
            if (standard)
                update_motion_check(&g, MOTION_ABSENT);
            tick(&g, !drop, y, -x, -(int)sqrt(8192. * 8192 - x * x - y * y));
        }
        if (!run)
            bank_stats(&g);
        if (!standard)
            flush_progress(&g, good, !run, now, &prev_retry);
        play_events(&syn, &g);
        if (dev && SDL_GetQueuedAudioSize(dev) < 1600) {
            int16_t pcm[320];
            syn.speed = speed(&g);
            mix_audio(&syn, sound_mix(&g), pcm, 320);
            if (SDL_QueueAudio(dev, pcm, sizeof pcm) != 0)
                g.audio_error = true;
        }
        if (now - last >= 16 || test || i == 0) {
            if (!present(&d, &g) || !drain(&d))
                return 3;
            if (SDL_UpdateTexture(tex, NULL, image, W * 2) || SDL_RenderClear(r) ||
                SDL_RenderCopy(r, tex, NULL, NULL))
                return 4;
            SDL_RenderPresent(r);
            last = now;
        }
        if (test && standard) {
            assert(g.page == MOTION_CHECK && !sound_mix(&g) && !g.dirty);
            assert(g.sensor_issue == (i < 30 ? MOTION_PENDING : MOTION_ABSENT));
            assert(i <= 70);
        } else if (test) {
            if (i == 67)
                assert(g.page == PLAY && g.y < boards[0].start.y);
            if (i == 68)
                assert(g.page == PAUSE);
            if (i == 71)
                assert(g.page == ZERO);
            if (i == 72)
                assert(g.page == HOME);
            if (i == 75)
                assert(g.page == SELECTOR && g.cursor == 1);
            if (i == 76 || i == 77) {
                Save stored = {0};
                assert(load_file(&stored) && stored.english == (i == 76));
                assert(!memcmp(&stored, &g.save, sizeof stored));
                if (i == 76)
                    assert(g.page == HOME && g.cursor == 4);
                else {
                    assert(g.page == MORE && g.cursor == 3);
                    puts("PASS SDL language toggle, disk reload and More navigation");
                }
            }
            if (i == 78)
                assert(g.page == GUIDE);
            if (i == 79)
                assert(g.page == GUIDE && g.cursor == 1);
            if (i == 80)
                assert(g.page == HOME);
            if (i == 81)
                assert(g.page == ZERO);
            if (i == 124)
                assert(g.page == ZERO && g.still == 1);
            if (i == 178)
                assert(g.page == PLAY);
            if (i == 181)
                assert(g.page == PAUSE && g.cursor == 0 && focused);
            if (i == 182)
                assert(g.page == LOGBOOK && g.cursor == 0);
            if (i == 183)
                assert(g.page == LOGBOOK && g.cursor == 3);
            if (i == 184)
                assert(g.page == LAB);
            if (i == 188)
                assert(g.page == SELECTOR && g.mode == CUSTOM);
            if (i == 189)
                assert(g.page == ZERO && g.limit == 2000 && g.level == 1);
            if (i == 246)
                assert(g.page == PLAY && (g.flags & ICE) && (g.flags & MAGNET));
            if (i == 247)
                assert(g.page == PAUSE);
            if (i == 253)
                assert(g.page == OPTIONS && g.editing && sound_mix(&g) == mix_config(1, 7, 8));
            if (i == 261) {
                Save saved = {0};
                assert(g.page == PAUSE && load_file(&saved));
                assert(saved_volume(&saved, 1) == 7 && saved_volume(&saved, 2) == 7);
                puts("PASS SDL paused sound controls, preview, save and return");
            }
            if (i > 262)
                return 5;
        } else
            SDL_Delay(2);
        i++;
    }
    if (test && standard) {
        assert(!g.dirty && !g.storage_error);
        puts("PASS SDL Standard: fixed silent prompt, all three keys locked");
    } else if (test) {
        assert(dev && !g.audio_error);
        test_storage(&g);
        puts("SDL event loop, focus freeze and auto-pause, motion, pause, restart, help, logbook, custom "
             "timer, storage and "
             "audio queue PASS");
    }
    if (dev)
        SDL_CloseAudioDevice(dev);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    free(pixels);
    return 0;
}
