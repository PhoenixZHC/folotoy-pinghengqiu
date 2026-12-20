// Compile the device's restore and worker functions against a fake NVS and queue.
#include "journal.h"
#include <assert.h>
#include <setjmp.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
typedef int esp_err_t;
enum { ESP_OK, ESP_ERR_NVS_NOT_FOUND, IO_ERROR, portMAX_DELAY, save_requests, store };
static struct {
    Slot blob;
    size_t size;
} data[3];
static int index_for(const char *key) {
    if (!strcmp(key, "save_a"))
        return 0;
    if (!strcmp(key, "save_b"))
        return 1;
    assert(!strcmp(key, "progress"));
    return 2;
}
static atomic_bool storage_failed;
static bool fail_write, fail_commit;
static int failed_read = -1, staging;
static Slot staged;
static int nvs_get_blob(int handle, const char *key, void *out, size_t *size) {
    assert(handle == store);
    int i = index_for(key);
    if (i == failed_read || data[i].size > *size)
        return IO_ERROR;
    if (!data[i].size)
        return ESP_ERR_NVS_NOT_FOUND;
    *size = data[i].size;
    memcpy(out, &data[i].blob, *size);
    return ESP_OK;
}
static int nvs_set_blob(int handle, const char *key, const void *src, size_t size) {
    staging = index_for(key);
    assert(handle == store && staging < 2 && size == sizeof staged);
    if (fail_write)
        return IO_ERROR;
    memcpy(&staged, src, size);
    return ESP_OK;
}
static int nvs_commit(int handle) {
    assert(handle == store);
    if (fail_commit)
        return IO_ERROR;
    data[staging].blob = staged;
    data[staging].size = sizeof staged;
    return ESP_OK;
}
static jmp_buf done;
static const Save *queued;
static unsigned attempts, recover_after;
static const Save *supersede;
#define pdMS_TO_TICKS(n) (n)
static void vTaskDelay(unsigned ms) {
    unsigned expected[] = {500, 1000, 2000, 4000, 8000, 16000, 30000, 30000};
    assert(storage_failed && attempts < 8 && ms == expected[attempts]);
    if (!recover_after)
        longjmp(done, 1);
    if (++attempts == recover_after) {
        fail_commit = fail_write = false;
        queued = supersede;
        supersede = NULL;
    }
}
static bool xQueueReceive(int queue, Save *out, int timeout) {
    assert(queue == save_requests && (timeout == portMAX_DELAY || !timeout));
    if (!timeout && !queued)
        return false;
    if (!queued)
        longjmp(done, 1);
    *out = *queued;
    queued = NULL;
    return true;
}
#include "storage_under_test.inc"
static void write_once(const Save *s) {
    queued = s;
    if (!setjmp(done))
        storage_task(NULL);
    assert(!queued);
}
static bool reboot(Save *s) {
    generation = 0;
    next_slot = 0;
    storage_failed = false;
    memset(&record, 0, sizeof record);
    memset(s, 0, sizeof *s);
    return restore(s);
}
int main(void) {
    Save s;
    assert(reboot(&s) && !s.magic && !storage_failed);
    Game g;
    init_game(&g, NULL);
    Save old = g.save;
    old.magic = RACE_MAGIC;
    data[2].size = 468;
    memcpy(&data[2].blob, &old, 468);
    assert(reboot(&s) && valid_save(&s) && !generation);
    s.audio = 1;
    write_once(&s);
    assert(reboot(&s) && s.audio == 1 && generation == 1 && next_slot == 1);
    s.audio = 0;
    fail_write = true;
    write_once(&s);
    assert(storage_failed && next_slot == 1 && generation == 1);
    fail_write = false;
    fail_commit = true;
    write_once(&s);
    assert(storage_failed && reboot(&s) && !storage_failed && s.audio == 1 && generation == 1);
    fail_commit = false;
    s.audio = 0;
    write_once(&s);
    assert(reboot(&s) && s.audio == 0 && generation == 2 && next_slot == 0);
    Slot stable[2] = {data[0].blob, data[1].blob};
    fail_write = true;
    recover_after = 8;
    s.audio = 2;
    write_once(&s);
    assert(attempts == 8 && !storage_failed && reboot(&s) && s.audio == 2 && generation == 3);
    fail_commit = true;
    recover_after = 2;
    attempts = 0;
    Save replacement = s;
    replacement.sensitivity = 2;
    replacement.audio = 1;
    supersede = &replacement;
    write_once(&s);
    assert(attempts == 2 && !storage_failed && reboot(&s) && s.sensitivity == 2 && s.audio == 1 &&
           generation == 4);
    for (int i = 0; i < 2; i++)
        data[i].blob = stable[i];
    assert(reboot(&s) && generation == 2);
    puts("PASS bounded automatic retries, capped at 30s, latest snapshot wins without advancing failed "
         "generation");
    failed_read = 1;
    assert(reboot(&s) && storage_failed && s.audio == 1 && generation == 1);
    failed_read = -1;
    data[1].blob.save.audio = 2;
    assert(reboot(&s) && storage_failed && s.audio == 1 && generation == 1);
    s.sensitivity = 2;
    write_once(&s);
    assert(!storage_failed && reboot(&s) && s.sensitivity == 2 && generation == 2);
    s.audio = 0;
    s.music_volume = 5;
    s.fx_volume = 10;
    write_once(&s);
    assert(reboot(&s) && !s.audio && saved_volume(&s, 1) == 4 && saved_volume(&s, 2) == 9);
    puts("PASS mute and independent volume levels survive NVS slot reload");
    assert(!s.english);
    init_game(&g, &s);
    key(&g, UP);
    key(&g, OK);
    assert(g.dirty && g.save.english);
    write_once(&g.save);
    s.english = 1;
    Save recovered;
    assert(reboot(&recovered) && !memcmp(&s, &recovered, sizeof s));
    puts("PASS language changes survive NVS slot reload and preserve progress and volume");
    data[1].size = 42;
    data[0].size = 39;
    assert(reboot(&s) && s.audio == 2 && valid_save(&s) && storage_failed);
    assert(!memcmp(&data[2].blob, &old, 468));
    data[2].size = 0;
    assert(!reboot(&s) && !s.magic && storage_failed);
    puts("PASS device storage code with fake NVS: legacy import, alternating slots, read/write/commit "
         "faults, fallback and repair");
}
