#pragma once
#include "game.h"
#include <stddef.h>

// One NVS blob per slot. The original "progress" key is read only for migration.
typedef struct {
    uint32_t generation;
    Save save;
    uint32_t checksum;
} Slot;
_Static_assert(sizeof(Save) == 760 && sizeof(Slot) == 768, "Unexpected progress layout");
static inline uint32_t checksum_slot(const Slot *s) {
    const uint8_t *data = (const uint8_t *)s;
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < offsetof(Slot, checksum); i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}
static inline bool intact_slot(const Slot *s, size_t size) {
    return size == sizeof *s && s->checksum == checksum_slot(s) && valid_save(&s->save);
}
static inline bool newer_slot(uint32_t candidate, uint32_t current) {
    uint32_t diff = candidate - current;
    return diff && diff < 0x80000000u;
}
