/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_SAVE_SLOT_H
#define AFTERLIGHT_SAVE_SLOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/hash.h>

#define AF_SAVE_SLOT_ID_CAPACITY 64U
#define AF_SAVE_LABEL_CAPACITY 128U
#define AF_SAVE_SCENE_CAPACITY 64U

typedef struct af_save_meta {
    uint32_t game_version;
    uint64_t timestamp_unix;
    double play_seconds;
    uint32_t payload_size;
    char slot_id[AF_SAVE_SLOT_ID_CAPACITY];
    char label[AF_SAVE_LABEL_CAPACITY];
    char scene_name[AF_SAVE_SCENE_CAPACITY];
    af_sha256_digest payload_sha256;
} af_save_meta;

typedef enum af_save_status {
    AF_SAVE_OK = 0,
    AF_SAVE_ERR_INVALID_ARG = 1,
    AF_SAVE_ERR_IO = 2,
    AF_SAVE_ERR_CORRUPT = 3,
    AF_SAVE_ERR_NOT_FOUND = 4
} af_save_status;

bool af_save_slot_id_valid(const char *slot_id);

/* Atomically writes a SHA-256 checksummed save slot with .bak rotation of any prior valid save. */
af_save_status af_save_slot_write(const char *directory, const af_save_meta *meta, const void *payload,
                                  size_t payload_size);

/* Reads and verifies a save slot. Falls back to .bak automatically if the primary file is corrupted.
 * Caller owns *out_payload (free with free()). */
af_save_status af_save_slot_read(const char *directory, const char *slot_id, af_save_meta *out_meta,
                                 uint8_t **out_payload, size_t *out_size, bool *out_recovered_from_backup);

/* Verifies a save slot and returns only its metadata (with .bak fallback). */
af_save_status af_save_slot_peek(const char *directory, const char *slot_id, af_save_meta *out_meta,
                                 bool *out_recovered_from_backup);

/* Removes a save slot and its backup file. */
bool af_save_slot_delete(const char *directory, const char *slot_id);

/* Enumerates valid save slots in directory (sorted newest timestamp_unix first). Returns total valid slots found. */
uint32_t af_save_slot_list(const char *directory, af_save_meta *out_slots, uint32_t max_slots);

#endif
