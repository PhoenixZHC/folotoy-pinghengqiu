// Run the firmware sampling task verbatim against a scripted sensor and a virtual clock.
#include "music.h"
#include "pacing.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include "display_test.h"

typedef int esp_err_t;
typedef uint32_t TickType_t;
typedef struct {
    int16_t accel[3];
} bsp_motion_sample_t;
typedef struct {
    int16_t a[3];
    uint32_t stamp;
} Reading;
enum { ESP_OK, ESP_ERR_NOT_FOUND, ESP_ERR_NOT_FINISHED, IO_ERROR, BSP_MOTION_ACCEL, samples, pdTRUE };
#define ESP_LOGW(...) ((void)0)
#define pdMS_TO_TICKS(ms) (ms)
static atomic_int issue;
static jmp_buf done;
static unsigned attempt, reads, delivered, now, probes;
static const struct {
    int init, result, valid;
    MotionStatus expected;
} cases[] = {{ESP_ERR_NOT_FOUND, 0, 0, MOTION_ABSENT},
             {IO_ERROR, 0, 0, MOTION_IO},
             {ESP_OK, ESP_ERR_NOT_FINISHED, 2, MOTION_STALE},
             {ESP_ERR_NOT_FOUND, 0, 0, MOTION_IO},
             {ESP_OK, ESP_ERR_NOT_FOUND, 0, MOTION_IO},
             {ESP_OK, ESP_ERR_NOT_FINISHED, 3, MOTION_STALE},
             {ESP_ERR_NOT_FOUND, 0, 0, MOTION_IO},
             {ESP_OK, ESP_ERR_NOT_FINISHED, 3, MOTION_STALE}};
static uint32_t clock_ms(void) {
    return now;
}
static TickType_t xTaskGetTickCount(void) {
    return now;
}
static int bsp_motion_deinit(void) {
    return ESP_OK;
}
static int bsp_motion_init(int mode) {
    assert(mode == BSP_MOTION_ACCEL);
    probes++;
    reads = delivered = 0;
    return cases[attempt].init;
}
static int bsp_motion_read(bsp_motion_sample_t *s) {
    assert(reads < 60);
    *s = (bsp_motion_sample_t){{0, 0, -8192}};
    return reads++ < (unsigned)cases[attempt].valid ? ESP_OK : cases[attempt].result;
}
static void xQueueSend(int queue, const Reading *sample, int wait) {
    assert(queue == samples && !wait && sample->stamp == now && sample->a[2] == -8192 && reads >= 3);
    delivered++;
}
static void vTaskDelay(unsigned delay) {
    now += delay;
}
static int xTaskDelayUntil(TickType_t *next, int delay) {
    *next += delay;
    now = *next;
    if (reads < 3)
        assert(atomic_load(&issue) != MOTION_READY);
    if (delivered)
        assert(atomic_load(&issue) == MOTION_READY);
    return 1;
}
static void ulTaskNotifyTake(int clear, int delay) {
    assert(attempt > 0);
    assert(clear == pdTRUE && (delay == 100 || delay == 2000));
    assert((MotionStatus)atomic_load(&issue) == cases[attempt].expected);
    assert(delivered == (cases[attempt].valid >= 3));
    if (++attempt == sizeof cases / sizeof *cases)
        longjmp(done, 1);
    now += delay;
}
static void vTaskSuspend(void *task) {
    assert(!task && !attempt && probes == 1 && !reads && !delivered);
    assert(atomic_load(&issue) == MOTION_ABSENT);
    longjmp(done, 2);
}
#include "motion_under_test.inc"
int main(void) {
    atomic_store(&issue, MOTION_PENDING);
    switch (setjmp(done)) {
    case 0:
        motion_task(NULL);
        abort();
    case 2:
        break;
    default:
        abort();
    }
    puts("PASS sampling worker stopped after one absent-chip check without retry");
    attempt = 1;
    atomic_store(&issue, MOTION_PENDING);
    if (!setjmp(done))
        motion_task(NULL);
    assert(attempt == sizeof cases / sizeof *cases);
    puts("PASS recoverable bus error, stalled readings, recovery and later dropout");
    Game g;
    init_game(&g, NULL);
    Save saved = g.save;
    begin_motion_check(&g);
    snap(&g, "checking");
    for (int i = 0; i < 31; i++) {
        tick(&g, false, 0, 0, 0);
        update_motion_check(&g, MOTION_ABSENT);
    }
    assert(g.page == MOTION_CHECK && g.sensor_issue == MOTION_ABSENT && !sound_mix(&g));
    snap(&g, "standard");
    unsigned old = blocks;
    for (int i = 0; i < 600; i++) {
        key(&g, (Key)(i % 3));
        tick(&g, false, 0, 0, 0);
        update_motion_check(&g, MOTION_ABSENT);
        assert(g.page == MOTION_CHECK && !g.dirty && !sound_mix(&g));
    }
    assert(!can_retry_motion(&g));
    update_motion_check(&g, MOTION_READY);
    assert(g.page == MOTION_CHECK && g.sensor_issue == MOTION_ABSENT);
    frame(&g);
    assert(blocks == old);
    // A new boot with a bus error still supports OK and automatic recovery.
    init_game(&g, &saved);
    begin_motion_check(&g);
    for (int i = 0; i < 30; i++)
        tick(&g, false, 0, 0, 0);
    update_motion_check(&g, MOTION_IO);
    assert(can_retry_motion(&g));
    key(&g, OK);
    assert(g.page == MOTION_CHECK && g.sensor_issue == MOTION_PENDING);
    frame(&g);
    for (int i = 0; i < 30; i++)
        tick(&g, false, 0, 0, 0);
    update_motion_check(&g, MOTION_IO);
    snap(&g, "sensor_bus");
    update_motion_check(&g, MOTION_STALE);
    snap(&g, "sensor_stale");
    update_motion_check(&g, MOTION_READY);
    assert(g.page == HOME && sound_mix(&g) && !memcmp(&g.save, &saved, sizeof saved));
    frame(&g);
    key(&g, OK);
    for (int i = 0; i < 60; i++)
        tick(&g, true, 0, 0, -8192);
    assert(g.page == PLAY);
    frame(&g);
    tick(&g, true, 0, 0, -8192);
    frame(&g);
    for (int i = 0; i < 150; i++)
        tick(&g, false, 0, 0, 0);
    update_motion_check(&g, MOTION_ABSENT);
    assert(g.page == FAULT && g.resume);
    puts("PASS Motion-only screen, all keys locked, silent wait, unchanged save, home and runtime "
         "recovery path");
}
