/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/save_slot.h>

#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AF_SAVE_MAGIC_0 'A'
#define AF_SAVE_MAGIC_1 'F'
#define AF_SAVE_MAGIC_2 'S'
#define AF_SAVE_MAGIC_3 'V'
#define AF_SAVE_FORMAT_VERSION 1U

/* Fixed binary header layout:
 *  0..3   magic ("AFSV")
 *  4..7   format_version (u32 LE)
 *  8..11  game_version (u32 LE)
 * 12..19  timestamp_unix (u64 LE)
 * 20..27  play_seconds (f64 IEEE-754 u64 LE)
 * 28..31  payload_size (u32 LE)
 * 32..95  slot_id[64]
 * 96..223 label[128]
 * 224..287 scene_name[64]
 * 288..319 payload_sha256[32]
 * 320..351 envelope_sha256[32] (SHA-256 of bytes 0..319 + payload)
 */
#define AF_SAVE_HEADER_BODY_SIZE 320U
#define AF_SAVE_HEADER_TOTAL_SIZE 352U
#define AF_SAVE_MAX_PAYLOAD_SIZE (64U * 1024U * 1024U)

static void write_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8U) & 0xFFU);
    dst[2] = (uint8_t)((v >> 16U) & 0xFFU);
    dst[3] = (uint8_t)((v >> 24U) & 0xFFU);
}

static uint32_t read_u32_le(const uint8_t *src) {
    return (uint32_t)src[0] | ((uint32_t)src[1] << 8U) | ((uint32_t)src[2] << 16U) | ((uint32_t)src[3] << 24U);
}

static void write_u64_le(uint8_t *dst, uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        dst[i] = (uint8_t)((v >> (i * 8)) & 0xFFULL);
    }
}

static uint64_t read_u64_le(const uint8_t *src) {
    uint64_t v = 0ULL;
    for (int i = 0; i < 8; ++i) {
        v |= ((uint64_t)src[i]) << (i * 8);
    }
    return v;
}

bool af_save_slot_id_valid(const char *slot_id) {
    if (!slot_id || slot_id[0] == '\0') {
        return false;
    }
    size_t len = strlen(slot_id);
    if (len >= AF_SAVE_SLOT_ID_CAPACITY) {
        return false;
    }
    for (size_t i = 0U; i < len; ++i) {
        unsigned char ch = (unsigned char)slot_id[i];
        if (!isalnum(ch) && ch != '_' && ch != '-') {
            return false;
        }
    }
    return true;
}

static bool build_slot_path(char *out, size_t out_cap, const char *dir, const char *slot_id, const char *suffix) {
    if (!dir || dir[0] == '\0' || !af_save_slot_id_valid(slot_id)) {
        return false;
    }
    int n = snprintf(out, out_cap, "%s/%s%s", dir, slot_id, suffix);
    return n > 0 && (size_t)n < out_cap;
}

static bool file_exists(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    fclose(fp);
    return true;
}

static bool copy_file_bytes(const char *src_path, const char *dst_path) {
    FILE *src = fopen(src_path, "rb");
    if (!src) {
        return false;
    }
    FILE *dst = fopen(dst_path, "wb");
    if (!dst) {
        fclose(src);
        return false;
    }
    uint8_t buf[4096];
    bool ok = true;
    for (;;) {
        size_t n = fread(buf, 1U, sizeof(buf), src);
        if (n > 0U && fwrite(buf, 1U, n, dst) != n) {
            ok = false;
            break;
        }
        if (n < sizeof(buf)) {
            if (ferror(src)) {
                ok = false;
            }
            break;
        }
    }
    if (fflush(dst) != 0) {
        ok = false;
    }
    fclose(dst);
    fclose(src);
    return ok;
}

af_save_status af_save_slot_write(const char *directory, const af_save_meta *meta, const void *payload,
                                  size_t payload_size) {
    if (!directory || !meta || !af_save_slot_id_valid(meta->slot_id) ||
        (payload_size > 0U && !payload) || payload_size > AF_SAVE_MAX_PAYLOAD_SIZE) {
        return AF_SAVE_ERR_INVALID_ARG;
    }

    SDL_CreateDirectory(directory);

    char primary_path[512];
    char backup_path[512];
    char temp_path[512];
    if (!build_slot_path(primary_path, sizeof(primary_path), directory, meta->slot_id, ".afsave") ||
        !build_slot_path(backup_path, sizeof(backup_path), directory, meta->slot_id, ".afsave.bak") ||
        !build_slot_path(temp_path, sizeof(temp_path), directory, meta->slot_id, ".afsave.tmp")) {
        return AF_SAVE_ERR_INVALID_ARG;
    }

    uint8_t header[AF_SAVE_HEADER_TOTAL_SIZE];
    memset(header, 0, sizeof(header));
    header[0] = AF_SAVE_MAGIC_0;
    header[1] = AF_SAVE_MAGIC_1;
    header[2] = AF_SAVE_MAGIC_2;
    header[3] = AF_SAVE_MAGIC_3;
    write_u32_le(header + 4U, AF_SAVE_FORMAT_VERSION);
    write_u32_le(header + 8U, meta->game_version);
    write_u64_le(header + 12U, meta->timestamp_unix);
    uint64_t play_bits = 0ULL;
    memcpy(&play_bits, &meta->play_seconds, sizeof(play_bits));
    write_u64_le(header + 20U, play_bits);
    write_u32_le(header + 28U, (uint32_t)payload_size);

    snprintf((char *)(header + 32U), AF_SAVE_SLOT_ID_CAPACITY, "%s", meta->slot_id);
    snprintf((char *)(header + 96U), AF_SAVE_LABEL_CAPACITY, "%s", meta->label);
    snprintf((char *)(header + 224U), AF_SAVE_SCENE_CAPACITY, "%s", meta->scene_name);

    af_sha256_digest payload_hash = af_sha256(payload, payload_size);
    memcpy(header + 288U, payload_hash.bytes, AF_SHA256_DIGEST_SIZE);

    af_sha256_ctx env_ctx;
    af_sha256_init(&env_ctx);
    af_sha256_update(&env_ctx, header, AF_SAVE_HEADER_BODY_SIZE);
    if (payload_size > 0U) {
        af_sha256_update(&env_ctx, payload, payload_size);
    }
    af_sha256_digest env_hash;
    af_sha256_final(&env_ctx, &env_hash);
    memcpy(header + 320U, env_hash.bytes, AF_SHA256_DIGEST_SIZE);

    FILE *fp = fopen(temp_path, "wb");
    if (!fp) {
        return AF_SAVE_ERR_IO;
    }
    bool wrote = fwrite(header, 1U, sizeof(header), fp) == sizeof(header);
    if (wrote && payload_size > 0U) {
        wrote = fwrite(payload, 1U, payload_size, fp) == payload_size;
    }
    if (wrote && fflush(fp) != 0) {
        wrote = false;
    }
    if (fclose(fp) != 0) {
        wrote = false;
    }
    if (!wrote) {
        remove(temp_path);
        return AF_SAVE_ERR_IO;
    }

    if (file_exists(primary_path)) {
        /* Copy current primary into .bak before atomically replacing primary. */
        (void)copy_file_bytes(primary_path, backup_path);
    }

    remove(primary_path);
    if (rename(temp_path, primary_path) != 0) {
        remove(temp_path);
        return AF_SAVE_ERR_IO;
    }
    return AF_SAVE_OK;
}

static af_save_status read_single_file(const char *path, af_save_meta *out_meta, uint8_t **out_payload,
                                       size_t *out_size) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return AF_SAVE_ERR_NOT_FOUND;
    }

    uint8_t header[AF_SAVE_HEADER_TOTAL_SIZE];
    if (fread(header, 1U, sizeof(header), fp) != sizeof(header)) {
        fclose(fp);
        return AF_SAVE_ERR_CORRUPT;
    }

    if (header[0] != AF_SAVE_MAGIC_0 || header[1] != AF_SAVE_MAGIC_1 || header[2] != AF_SAVE_MAGIC_2 ||
        header[3] != AF_SAVE_MAGIC_3 || read_u32_le(header + 4U) != AF_SAVE_FORMAT_VERSION) {
        fclose(fp);
        return AF_SAVE_ERR_CORRUPT;
    }

    uint32_t payload_size = read_u32_le(header + 28U);
    if (payload_size > AF_SAVE_MAX_PAYLOAD_SIZE) {
        fclose(fp);
        return AF_SAVE_ERR_CORRUPT;
    }

    uint8_t *payload = NULL;
    if (payload_size > 0U) {
        payload = (uint8_t *)malloc(payload_size);
        if (!payload) {
            fclose(fp);
            return AF_SAVE_ERR_IO;
        }
        if (fread(payload, 1U, payload_size, fp) != payload_size) {
            free(payload);
            fclose(fp);
            return AF_SAVE_ERR_CORRUPT;
        }
    }

    /* Reject trailing garbage bytes. */
    uint8_t extra = 0U;
    if (fread(&extra, 1U, 1U, fp) != 0U) {
        free(payload);
        fclose(fp);
        return AF_SAVE_ERR_CORRUPT;
    }
    fclose(fp);

    /* Verify both payload digest and envelope digest. */
    af_sha256_digest stored_payload_hash;
    af_sha256_digest stored_env_hash;
    memcpy(stored_payload_hash.bytes, header + 288U, AF_SHA256_DIGEST_SIZE);
    memcpy(stored_env_hash.bytes, header + 320U, AF_SHA256_DIGEST_SIZE);

    af_sha256_digest actual_payload_hash = af_sha256(payload, payload_size);
    if (!af_sha256_equal(&stored_payload_hash, &actual_payload_hash)) {
        free(payload);
        return AF_SAVE_ERR_CORRUPT;
    }

    af_sha256_ctx env_ctx;
    af_sha256_init(&env_ctx);
    af_sha256_update(&env_ctx, header, AF_SAVE_HEADER_BODY_SIZE);
    if (payload_size > 0U) {
        af_sha256_update(&env_ctx, payload, payload_size);
    }
    af_sha256_digest actual_env_hash;
    af_sha256_final(&env_ctx, &actual_env_hash);
    if (!af_sha256_equal(&stored_env_hash, &actual_env_hash)) {
        free(payload);
        return AF_SAVE_ERR_CORRUPT;
    }

    if (out_meta) {
        memset(out_meta, 0, sizeof(*out_meta));
        out_meta->game_version = read_u32_le(header + 8U);
        out_meta->timestamp_unix = read_u64_le(header + 12U);
        uint64_t play_bits = read_u64_le(header + 20U);
        memcpy(&out_meta->play_seconds, &play_bits, sizeof(out_meta->play_seconds));
        out_meta->payload_size = payload_size;
        memcpy(out_meta->slot_id, header + 32U, AF_SAVE_SLOT_ID_CAPACITY - 1U);
        memcpy(out_meta->label, header + 96U, AF_SAVE_LABEL_CAPACITY - 1U);
        memcpy(out_meta->scene_name, header + 224U, AF_SAVE_SCENE_CAPACITY - 1U);
        out_meta->payload_sha256 = stored_payload_hash;
    }

    if (out_payload) {
        *out_payload = payload;
    } else {
        free(payload);
    }
    if (out_size) {
        *out_size = payload_size;
    }
    return AF_SAVE_OK;
}

af_save_status af_save_slot_read(const char *directory, const char *slot_id, af_save_meta *out_meta,
                                 uint8_t **out_payload, size_t *out_size, bool *out_recovered_from_backup) {
    if (out_recovered_from_backup) {
        *out_recovered_from_backup = false;
    }
    if (out_payload) {
        *out_payload = NULL;
    }
    if (out_size) {
        *out_size = 0U;
    }
    if (!directory || !af_save_slot_id_valid(slot_id)) {
        return AF_SAVE_ERR_INVALID_ARG;
    }

    char primary_path[512];
    char backup_path[512];
    if (!build_slot_path(primary_path, sizeof(primary_path), directory, slot_id, ".afsave") ||
        !build_slot_path(backup_path, sizeof(backup_path), directory, slot_id, ".afsave.bak")) {
        return AF_SAVE_ERR_INVALID_ARG;
    }

    af_save_status st = read_single_file(primary_path, out_meta, out_payload, out_size);
    if (st == AF_SAVE_OK) {
        return AF_SAVE_OK;
    }

    af_save_status bak_st = read_single_file(backup_path, out_meta, out_payload, out_size);
    if (bak_st == AF_SAVE_OK) {
        if (out_recovered_from_backup) {
            *out_recovered_from_backup = true;
        }
        return AF_SAVE_OK;
    }
    return (st == AF_SAVE_ERR_CORRUPT || bak_st == AF_SAVE_ERR_CORRUPT) ? AF_SAVE_ERR_CORRUPT : AF_SAVE_ERR_NOT_FOUND;
}

af_save_status af_save_slot_peek(const char *directory, const char *slot_id, af_save_meta *out_meta,
                                 bool *out_recovered_from_backup) {
    return af_save_slot_read(directory, slot_id, out_meta, NULL, NULL, out_recovered_from_backup);
}

bool af_save_slot_delete(const char *directory, const char *slot_id) {
    char primary_path[512];
    char backup_path[512];
    if (!build_slot_path(primary_path, sizeof(primary_path), directory, slot_id, ".afsave") ||
        !build_slot_path(backup_path, sizeof(backup_path), directory, slot_id, ".afsave.bak")) {
        return false;
    }
    bool removed = false;
    if (remove(primary_path) == 0) {
        removed = true;
    }
    if (remove(backup_path) == 0) {
        removed = true;
    }
    return removed;
}

typedef struct slot_list_ctx {
    const char *directory;
    af_save_meta *items;
    uint32_t count;
    uint32_t capacity;
} slot_list_ctx;

static SDL_EnumerationResult SDLCALL enumerate_slot_cb(void *userdata, const char *dirname, const char *fname) {
    (void)dirname;
    slot_list_ctx *ctx = (slot_list_ctx *)userdata;
    size_t len = strlen(fname);
    const char *ext = ".afsave";
    size_t ext_len = 7U;
    if (len <= ext_len || strcmp(fname + len - ext_len, ext) != 0) {
        return SDL_ENUM_CONTINUE;
    }
    size_t id_len = len - ext_len;
    if (id_len >= AF_SAVE_SLOT_ID_CAPACITY) {
        return SDL_ENUM_CONTINUE;
    }
    char slot_id[AF_SAVE_SLOT_ID_CAPACITY];
    memcpy(slot_id, fname, id_len);
    slot_id[id_len] = '\0';
    if (!af_save_slot_id_valid(slot_id)) {
        return SDL_ENUM_CONTINUE;
    }

    af_save_meta meta;
    if (af_save_slot_peek(ctx->directory, slot_id, &meta, NULL) != AF_SAVE_OK) {
        return SDL_ENUM_CONTINUE;
    }
    if (ctx->count == ctx->capacity) {
        uint32_t next_cap = (ctx->capacity == 0U) ? 16U : (ctx->capacity * 2U);
        af_save_meta *grown = (af_save_meta *)realloc(ctx->items, sizeof(af_save_meta) * next_cap);
        if (!grown) {
            return SDL_ENUM_FAILURE;
        }
        ctx->items = grown;
        ctx->capacity = next_cap;
    }
    ctx->items[ctx->count++] = meta;
    return SDL_ENUM_CONTINUE;
}

static int compare_meta_newest(const void *a, const void *b) {
    const af_save_meta *ma = (const af_save_meta *)a;
    const af_save_meta *mb = (const af_save_meta *)b;
    if (ma->timestamp_unix < mb->timestamp_unix) {
        return 1;
    }
    if (ma->timestamp_unix > mb->timestamp_unix) {
        return -1;
    }
    return strcmp(ma->slot_id, mb->slot_id);
}

uint32_t af_save_slot_list(const char *directory, af_save_meta *out_slots, uint32_t max_slots) {
    if (!directory || directory[0] == '\0') {
        return 0U;
    }
    slot_list_ctx ctx = {directory, NULL, 0U, 0U};
    if (!SDL_EnumerateDirectory(directory, enumerate_slot_cb, &ctx)) {
        free(ctx.items);
        return 0U;
    }
    if (ctx.count > 1U) {
        qsort(ctx.items, ctx.count, sizeof(af_save_meta), compare_meta_newest);
    }
    if (out_slots && max_slots > 0U) {
        uint32_t copy_n = (ctx.count < max_slots) ? ctx.count : max_slots;
        memcpy(out_slots, ctx.items, sizeof(af_save_meta) * copy_n);
    }
    uint32_t total = ctx.count;
    free(ctx.items);
    return total;
}
