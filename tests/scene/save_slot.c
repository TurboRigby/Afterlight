/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/save_slot.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *msg) {
    fprintf(stderr, "save_slot test failed: %s\n", msg);
    return 1;
}

int main(void) {
    const char *dir = "afterlight_save_slot_test_dir";

    /* Path-traversal slot IDs must be rejected. */
    if (af_save_slot_id_valid("../escape") || af_save_slot_id_valid("a/b") || af_save_slot_id_valid("")) {
        return fail("invalid slot IDs accepted");
    }
    if (!af_save_slot_id_valid("slot_01-auto")) {
        return fail("valid slot ID rejected");
    }

    /* Write v1 to slot_1. */
    af_save_meta meta1;
    memset(&meta1, 0, sizeof(meta1));
    meta1.game_version = 26U;
    meta1.timestamp_unix = 1700000100ULL;
    meta1.play_seconds = 123.5;
    snprintf(meta1.slot_id, sizeof(meta1.slot_id), "slot_1");
    snprintf(meta1.label, sizeof(meta1.label), "Campfire Checkpoint");
    snprintf(meta1.scene_name, sizeof(meta1.scene_name), "forest.afterlight.json");
    const char *payload1 = "{\"hp\":100,\"gold\":42}";

    if (af_save_slot_write(dir, &meta1, payload1, strlen(payload1)) != AF_SAVE_OK) {
        return fail("write slot_1 v1 failed");
    }

    /* Overwrite slot_1 with v2 so v1 is rotated into .bak. */
    af_save_meta meta2 = meta1;
    meta2.timestamp_unix = 1700000200ULL;
    meta2.play_seconds = 250.25;
    snprintf(meta2.label, sizeof(meta2.label), "Summit Checkpoint");
    const char *payload2 = "{\"hp\":85,\"gold\":99}";
    if (af_save_slot_write(dir, &meta2, payload2, strlen(payload2)) != AF_SAVE_OK) {
        return fail("write slot_1 v2 failed");
    }

    /* Read back v2 cleanly. */
    af_save_meta loaded;
    uint8_t *buf = NULL;
    size_t sz = 0U;
    bool recovered = false;
    if (af_save_slot_read(dir, "slot_1", &loaded, &buf, &sz, &recovered) != AF_SAVE_OK) {
        return fail("read slot_1 v2 failed");
    }
    if (recovered || sz != strlen(payload2) || memcmp(buf, payload2, sz) != 0 ||
        strcmp(loaded.label, "Summit Checkpoint") != 0 || fabs(loaded.play_seconds - 250.25) > 1e-6) {
        free(buf);
        return fail("slot_1 v2 contents mismatch");
    }
    free(buf);

    /* Write a second newer slot_2 for listing order verification. */
    af_save_meta meta3 = meta2;
    meta3.timestamp_unix = 1700000999ULL;
    snprintf(meta3.slot_id, sizeof(meta3.slot_id), "slot_2");
    snprintf(meta3.label, sizeof(meta3.label), "Boss Gate");
    if (af_save_slot_write(dir, &meta3, "boss", 4U) != AF_SAVE_OK) {
        return fail("write slot_2 failed");
    }

    af_save_meta list[8];
    uint32_t count = af_save_slot_list(dir, list, 8U);
    if (count != 2U || strcmp(list[0].slot_id, "slot_2") != 0 || strcmp(list[1].slot_id, "slot_1") != 0) {
        return fail("slot list newest-first order failed");
    }

    /* Corrupt a byte inside slot_1.afsave and verify automatic .bak recovery to v1. */
    char corrupt_path[256];
    snprintf(corrupt_path, sizeof(corrupt_path), "%s/slot_1.afsave", dir);
    FILE *fp = fopen(corrupt_path, "r+b");
    if (!fp) {
        return fail("failed to open slot_1 for corruption test");
    }
    fseek(fp, 355L, SEEK_SET);
    int b = fgetc(fp);
    fseek(fp, 355L, SEEK_SET);
    fputc(b ^ 0xFF, fp);
    fclose(fp);

    if (af_save_slot_read(dir, "slot_1", &loaded, &buf, &sz, &recovered) != AF_SAVE_OK) {
        return fail("expected backup recovery after primary corruption");
    }
    if (!recovered || sz != strlen(payload1) || memcmp(buf, payload1, sz) != 0 ||
        strcmp(loaded.label, "Campfire Checkpoint") != 0) {
        free(buf);
        return fail("backup recovery did not return intact v1 save");
    }
    free(buf);

    /* Corrupt slot_2 (which has no .bak) and ensure AF_SAVE_ERR_CORRUPT is returned. */
    snprintf(corrupt_path, sizeof(corrupt_path), "%s/slot_2.afsave", dir);
    fp = fopen(corrupt_path, "r+b");
    if (!fp) {
        return fail("failed to open slot_2 for corruption test");
    }
    fseek(fp, 100L, SEEK_SET);
    fputc('X', fp);
    fclose(fp);
    if (af_save_slot_peek(dir, "slot_2", &loaded, &recovered) != AF_SAVE_ERR_CORRUPT) {
        return fail("corrupted slot without backup should report AF_SAVE_ERR_CORRUPT");
    }

    /* Clean up. */
    af_save_slot_delete(dir, "slot_1");
    af_save_slot_delete(dir, "slot_2");
    remove(dir);
    return 0;
}
