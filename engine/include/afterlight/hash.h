/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_HASH_H
#define AFTERLIGHT_HASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AF_SHA256_DIGEST_SIZE 32U
#define AF_SHA256_HEX_SIZE 65U /* 64 hex chars + NUL terminator. */

typedef struct af_sha256_digest {
    uint8_t bytes[AF_SHA256_DIGEST_SIZE];
} af_sha256_digest;

typedef struct af_sha256_ctx {
    uint32_t state[8];
    uint64_t bit_count;
    uint8_t buffer[64];
    size_t buffer_len;
} af_sha256_ctx;

/* FNV-1a 64-bit non-cryptographic hashing. */
uint64_t af_fnv1a_64_init(void);
uint64_t af_fnv1a_64_update(uint64_t hash, const void *data, size_t size);
uint64_t af_fnv1a_64(const void *data, size_t size);
uint64_t af_fnv1a_64_str(const char *text);

/* IEEE 802.3 CRC32 (polynomial 0xEDB88320). */
uint32_t af_crc32_update(uint32_t crc, const void *data, size_t size);
uint32_t af_crc32(const void *data, size_t size);

/* FIPS 180-4 SHA-256 streaming & file hashing. */
void af_sha256_init(af_sha256_ctx *ctx);
void af_sha256_update(af_sha256_ctx *ctx, const void *data, size_t size);
void af_sha256_final(af_sha256_ctx *ctx, af_sha256_digest *out);
af_sha256_digest af_sha256(const void *data, size_t size);
bool af_sha256_file(const char *path, af_sha256_digest *out);
void af_sha256_to_hex(const af_sha256_digest *digest, char out_hex[AF_SHA256_HEX_SIZE]);
bool af_sha256_equal(const af_sha256_digest *a, const af_sha256_digest *b);

#endif
