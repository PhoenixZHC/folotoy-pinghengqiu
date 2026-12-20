#include "render.h"
#include "pacing.h"
#include "journal.h"
#include "music.h"
#include "bsp_display.h"
#include "bsp_motion.h"
#include "bsp_i2c.h"
#include "bsp_battery.h"
#include "bsp_audio.h"
#include "bsp_button.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <stdatomic.h>
#include <string.h>

extern const uint8_t art_begin[] asm("_binary_art_bin_start");
extern const uint8_t art_end[] asm("_binary_art_bin_end");
static DMA_ATTR uint16_t pixels[2][CAP];
static SemaphoreHandle_t sent;
// Only the application task updates these counters. No logging in the ISR.
static struct {
    unsigned frames, late, worst_ms, max_age_ms, reads, missing;
    uint32_t dma_us, bytes, last_ms;
} perf;
static QueueHandle_t samples, keys, save_requests;
static atomic_int pending[CHANNELS];
static atomic_int roll_speed, audio_mode, charge = -1, issue = MOTION_PENDING;
static atomic_bool sound_failed, storage_failed;
static TaskHandle_t sampler;
static nvs_handle_t store;
static IdleScreen idle = {.light = 72};
typedef struct {
    int16_t a[3];
    uint32_t stamp;
} Reading;
static uint32_t clock_ms(void) {
    return esp_timer_get_time() / 1000;
}
static bool IRAM_ATTR on_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *ev,
                              void *ctx) {
    BaseType_t woke = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &woke);
    return woke == pdTRUE;
}
static bool submit(Rect r, const uint16_t *data) {
    perf.bytes += r.w * r.h * 2;
    return esp_lcd_panel_draw_bitmap(bsp_display_panel(), r.x, r.y, r.x + r.w, r.y + r.h, data) == ESP_OK;
}
static bool wait_dma(void) {
    int64_t before = esp_timer_get_time();
    bool ok = xSemaphoreTake(sent, pdMS_TO_TICKS(100)) == pdTRUE;
    perf.dma_us += (uint32_t)(esp_timer_get_time() - before);
    return ok;
}
static void button(bsp_btn_t b, bsp_btn_ev_t ev, void *ctx) {
    if (ev != BSP_BTN_PRESS)
        return;
    Key k = b == BSP_BTN_UP ? UP : b == BSP_BTN_DOWN ? DOWN : OK;
    xQueueSend(keys, &k, 0);
}
static void motion_task(void *arg) {
    unsigned retry = 0;
    bool known = false;
    for (;;) {
        esp_err_t e = bsp_motion_deinit();
        if (e == ESP_OK) {
            e = bsp_motion_init(BSP_MOTION_ACCEL);
            if (e == ESP_ERR_NOT_FOUND && !known) {
                // The BSP already tried both addresses. Keep the task handle valid
                // for any in-flight notification, but never probe again this boot.
                atomic_store(&issue, MOTION_ABSENT);
                ESP_LOGW("orbit", "Motion hardware required");
                for (;;)
                    vTaskSuspend(NULL);
            }
            if (e == ESP_OK)
                known = true;
        }
        uint32_t last = clock_ms(), started = last;
        TickType_t next = xTaskGetTickCount();
        int good = 0;
        bool streaming = false;
        esp_err_t last_read = ESP_OK;
        while (e == ESP_OK && clock_ms() - last < 500 && (streaming || clock_ms() - started < 500)) {
            bsp_motion_sample_t s;
            esp_err_t res = bsp_motion_read(&s);
            last_read = res;
            if (res == ESP_OK) {
                if (clock_ms() - last > 100)
                    good = 0;
                last = clock_ms();
                if (good < 3)
                    good++;
                if (good >= 3) {
                    streaming = true;
                    Reading sample = {{s.accel[0], s.accel[1], s.accel[2]}, last};
                    xQueueSend(samples, &sample, 0);
                    retry = 0;
                    atomic_store(&issue, MOTION_READY);
                }
            }
            if (!xTaskDelayUntil(&next, pdMS_TO_TICKS(10))) {
                vTaskDelay(1);
                next = xTaskGetTickCount();
            }
        }
        if (e == ESP_OK && last_read != ESP_ERR_NOT_FINISHED)
            e = last_read;
        // After successful identification a failed read or re-init is recoverable.
        atomic_store(&issue, e == ESP_OK ? MOTION_STALE : MOTION_IO);
        ESP_LOGW("orbit", "Motion stalled (%s), retrying", esp_err_to_name(e));
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(retry ? 2000 : 100));
        retry = 1;
    }
}
static void audio_task(void *arg) {
    static Synth s;
    int16_t pcm[240];
    while (!atomic_load(&sound_failed)) {
        for (int i = 0; i < CHANNELS; i++) {
            int cue = atomic_exchange(&pending[i], 0);
            if (cue)
                play_fx(&s, cue & 255, cue >> 8);
        }
        s.speed = atomic_load(&roll_speed);
        mix_audio(&s, atomic_load(&audio_mode), pcm, 240);
        if (bsp_audio_write(pcm, sizeof pcm) != ESP_OK)
            atomic_store(&sound_failed, true);
    }
    vTaskDelete(NULL);
}
static const char *const slots[] = {"save_a", "save_b"};
static int next_slot;
static uint32_t generation;
// Owned by app_main during restore and by the storage task thereafter.
static Slot record;
static bool restore(Save *out) {
    bool found = false, damaged = false;
    for (int i = 0; i < 2; i++) {
        size_t size = sizeof record;
        esp_err_t rc = nvs_get_blob(store, slots[i], &record, &size);
        if (rc == ESP_ERR_NVS_NOT_FOUND)
            continue;
        if (rc != ESP_OK || !intact_slot(&record, size)) {
            damaged = true;
            continue;
        }
        if (!found || newer_slot(record.generation, generation)) {
            *out = record.save;
            generation = record.generation;
            next_slot = 1 - i;
            found = true;
        }
    }
    if (damaged)
        atomic_store(&storage_failed, true);
    if (found)
        return true;
    size_t size = sizeof *out;
    esp_err_t rc = nvs_get_blob(store, "progress", out, &size);
    if (rc == ESP_OK && load_record(out, size))
        return true;
    memset(out, 0, sizeof *out);
    // If no copy could be read, leave the existing data alone.
    return rc == ESP_ERR_NVS_NOT_FOUND && !damaged;
}
static void storage_task(void *arg) {
    for (;;) {
        if (!xQueueReceive(save_requests, &record.save, portMAX_DELAY))
            continue;
        unsigned backoff = 500;
        for (;;) {
            if (!valid_save(&record.save)) {
                atomic_store(&storage_failed, true);
                break;
            }
            record.generation = generation + 1;
            record.checksum = checksum_slot(&record);
            if (nvs_set_blob(store, slots[next_slot], &record, sizeof record) == ESP_OK &&
                nvs_commit(store) == ESP_OK) {
                generation = record.generation;
                next_slot = 1 - next_slot;
                atomic_store(&storage_failed, false);
                break;
            }
            atomic_store(&storage_failed, true);
            // Reuse the failed generation. One queued snapshot supersedes older progress.
            vTaskDelay(pdMS_TO_TICKS(backoff));
            if (backoff < 30000)
                backoff = backoff >= 15000 ? 30000 : backoff * 2;
            xQueueReceive(save_requests, &record.save, 0);
        }
    }
}
static void battery_task(void *arg) {
    esp_err_t e = bsp_battery_init();
    if (e != ESP_OK && e != ESP_ERR_TIMEOUT) {
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        atomic_store(&charge, bsp_battery_soc());
        vTaskDelay(pdMS_TO_TICKS(15000));
    }
}
static void dispatch(Game *g) {
    atomic_store(&roll_speed, speed(g));
    atomic_store(&audio_mode, idle.light ? sound_mix(g) : 0);
    // Coalesce bursts within each layer. Impacts cannot displace alerts.
    for (int i = 0; i < CHANNELS; i++) {
        if (g->sound[i]) {
            atomic_store(&pending[i], (g->force[i] << 8) | g->sound[i]);
            g->sound[i] = SILENT;
        }
    }
    if (g->dirty) {
        xQueueOverwrite(save_requests, &g->save);
        g->dirty = false;
    }
}
void app_main(void) {
    static Game game;
    static Display lcd = {.buf = {pixels[0], pixels[1]}, .submit = submit, .wait = wait_dma};
    ESP_ERROR_CHECK(mount_art((const uint16_t *)art_begin, art_end - art_begin) ? ESP_OK
                                                                                : ESP_ERR_INVALID_SIZE);
    sent = xSemaphoreCreateBinary();
    samples = xQueueCreate(MAX_BATCH + 2, sizeof(Reading));
    keys = xQueueCreate(8, sizeof(Key));
    save_requests = xQueueCreate(1, sizeof(Save));
    ESP_ERROR_CHECK(sent && samples && keys && save_requests ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(bsp_display_init());
    esp_lcd_panel_io_callbacks_t callbacks = {.on_color_trans_done = on_done};
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(bsp_display_io(), &callbacks, sent));
    Save s = {0};
    bool ready =
        nvs_flash_init() == ESP_OK && nvs_open("orbit", NVS_READWRITE, &store) == ESP_OK && restore(&s);
    if (ready)
        ready = xTaskCreate(storage_task, "save", 4096, NULL, 2, NULL) == pdPASS;
    if (!ready)
        atomic_store(&storage_failed, true);
    init_game(&game, &s);
    begin_motion_check(&game);
    game.rng ^= (uint32_t)esp_timer_get_time();
    dispatch(&game);
    ESP_ERROR_CHECK(present(&lcd, &game) && drain(&lcd) ? ESP_OK : ESP_FAIL);
    bsp_display_backlight(72);
    ESP_ERROR_CHECK(bsp_button_init(button, NULL));
    bool bus = bsp_i2c_init() == ESP_OK;

    bool audio = bus && bsp_audio_init() == ESP_OK && bsp_audio_set_format(RATE, 16, 1) == ESP_OK;
    if (audio) {
        bsp_audio_set_volume(52);
        audio = xTaskCreate(audio_task, "score", 4096, NULL, 4, NULL) == pdPASS;
    }
    if (!audio)
        atomic_store(&sound_failed, true);
    ESP_ERROR_CHECK(
        xTaskCreate(motion_task, "motion", 4096, NULL, 5, &sampler) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    if (bus && xTaskCreate(battery_task, "charge", 3072, NULL, 1, NULL) != pdPASS)
        ESP_LOGW("orbit", "No battery task");
    ESP_LOGI("orbit", "32 boards, heap %u, DMA largest %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    uint32_t step = clock_ms(), frame = step;
    int cadence = 0;
    uint32_t report = step;
    idle.last = step;
    for (;;) {
        Key k;
        while (xQueueReceive(keys, &k, 0)) {
            if (idle_key(&idle, clock_ms()))
                continue;
            if ((game.page == FAULT || can_retry_motion(&game)) && k == OK)
                xTaskNotifyGive(sampler);
            key(&game, k);
            dispatch(&game);
        }
        uint32_t now = clock_ms();
        protect_stall(&game, &step, now);
        while (step_due(&step, now)) {
            Reading r = {0}, head;
            bool fresh = false;
            // Never use a later tilt to replay an earlier physics tick.
            while (xQueuePeek(samples, &head, 0) == pdTRUE && available_at(head.stamp, step)) {
                xQueueReceive(samples, &r, 0);
                fresh = (step - r.stamp) < STEP_MS;
            }
            if (fresh) {
                unsigned age = now - r.stamp;
                if (age > perf.max_age_ms)
                    perf.max_age_ms = age;
                perf.reads++;
            } else
                perf.missing++;
            if (game.page == MOTION_CHECK && game.sensor_issue != MOTION_ABSENT)
                update_motion_check(&game, atomic_load(&issue));
            tick(&game, fresh, r.a[0], r.a[1], r.a[2]);
            dispatch(&game);
        }
        int light = backlight(&idle, game.page, now);
        if (light != idle.light) {
            idle.light = light;
            bsp_display_backlight(light);
            atomic_store(&audio_mode, light ? sound_mix(&game) : 0);
        }
        if (!light) {
            // No outstanding DMA here. Retain the last frame until a wake key.
            frame = now;
        } else if ((int32_t)(now - frame) >= 0) {
            game.battery = atomic_load(&charge);
            game.storage_error = atomic_load(&storage_failed);
            game.audio_error = atomic_load(&sound_failed);
            if (game.page == FAULT)
                game.sensor_issue = atomic_load(&issue);
            if (!present(&lcd, &game) || !drain(&lcd)) {
                ESP_LOGE("orbit", "Transfer fault, resetting without reusing DMA buffers");
                esp_restart();
            }
            if (game.page == PLAY) {
                uint32_t done = clock_ms();
                if (perf.last_ms) {
                    unsigned ms = done - perf.last_ms;
                    perf.frames++;
                    if (ms > 20)
                        perf.late++;
                    if (ms > perf.worst_ms)
                        perf.worst_ms = ms;
                }
                perf.last_ms = done;
            } else
                perf.last_ms = 0;
            frame += cadence == 0 ? 16 : 17;
            cadence = (cadence + 1) % 3;
            if ((int32_t)(now - frame) > 20)
                frame = now + 16;
        }
        if (now - report >= 10000) {
            ESP_LOGI("orbit",
                     "%u ms: play intervals %u late>20ms %u max %u ms, samples %u gaps %u max age %u ms, "
                     "pixels %u bytes DMA wait %u us, heap min %u",
                     (unsigned)(now - report), perf.frames, perf.late, perf.worst_ms, perf.reads,
                     perf.missing, perf.max_age_ms, (unsigned)perf.bytes, (unsigned)perf.dma_us,
                     (unsigned)esp_get_minimum_free_heap_size());
            uint32_t last = perf.last_ms;
            memset(&perf, 0, sizeof perf);
            perf.last_ms = last;
            report = now;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
