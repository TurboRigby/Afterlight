/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/hash.h>

#include <stdio.h>
#include <string.h>

#define AF_FNV1A_64_OFFSET 14695981039346656037ULL
#define AF_FNV1A_64_PRIME 1099511628211ULL

uint64_t af_fnv1a_64_init(void) {
    return AF_FNV1A_64_OFFSET;
}

uint64_t af_fnv1a_64_update(uint64_t hash, const void *data, size_t size) {
    if (!data || size == 0U) {
        return hash;
    }
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0U; i < size; ++i) {
        hash ^= (uint64_t)p[i];
        hash *= AF_FNV1A_64_PRIME;
    }
    return hash;
}

uint64_t af_fnv1a_64(const void *data, size_t size) {
    return af_fnv1a_64_update(AF_FNV1A_64_OFFSET, data, size);
}

uint64_t af_fnv1a_64_str(const char *text) {
    if (!text) {
        return AF_FNV1A_64_OFFSET;
    }
    return af_fnv1a_64(text, strlen(text));
}

uint32_t af_crc32_update(uint32_t crc, const void *data, size_t size) {
    if (!data || size == 0U) {
        return crc;
    }
    uint32_t state = ~crc;
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0U; i < size; ++i) {
        state ^= (uint32_t)p[i];
        for (int bit = 0; bit < 8; ++bit) {
            uint32_t mask = (uint32_t)(-(int32_t)(state & 1U));
            state = (state >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return ~state;
}

uint32_t af_crc32(const void *data, size_t size) {
    return af_crc32_update(0U, data, size);
}

/* FIPS 180-4 SHA-256 round constants. */
static const uint32_t k_sha256[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
};

static uint32_t rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32U - n));
}

static void sha256_transform(af_sha256_ctx *ctx, const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = ((uint32_t)block[i * 4 + 0] << 24U) | ((uint32_t)block[i * 4 + 1] << 16U) |
               ((uint32_t)block[i * 4 + 2] << 8U) | ((uint32_t)block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotr32(w[i - 15], 7U) ^ rotr32(w[i - 15], 18U) ^ (w[i - 15] >> 3U);
        uint32_t s1 = rotr32(w[i - 2], 17U) ^ rotr32(w[i - 2], 19U) ^ (w[i - 2] >> 10U);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];
    uint32_t f = ctx->state[5];
    uint32_t g = ctx->state[6];
    uint32_t h = ctx->state[7];

    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = rotr32(e, 6U) ^ rotr32(e, 11U) ^ rotr32(e, 25U);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + k_sha256[i] + w[i];
        uint32_t S0 = rotr32(a, 2U) ^ rotr32(a, 13U) ^ rotr32(a, 22U);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

void af_sha256_init(af_sha256_ctx *ctx) {
    if (!ctx) {
        return;
    }
    ctx->state[0] = 0x6a09e667U;
    ctx->state[1] = 0xbb67ae85U;
    ctx->state[2] = 0x3c6ef372U;
    ctx->state[3] = 0xa54ff53aU;
    ctx->state[4] = 0x510e527fU;
    ctx->state[5] = 0x9b05688cU;
    ctx->state[6] = 0x1f83d9abU;
    ctx->state[7] = 0x5be0cd19U;
    ctx->bit_count = 0ULL;
    ctx->buffer_len = 0U;
}

void af_sha256_update(af_sha256_ctx *ctx, const void *data, size_t size) {
    if (!ctx || !data || size == 0U) {
        return;
    }
    const uint8_t *p = (const uint8_t *)data;
    ctx->bit_count += (uint64_t)size * 8ULL;

    if (ctx->buffer_len > 0U) {
        size_t need = 64U - ctx->buffer_len;
        if (size < need) {
            memcpy(ctx->buffer + ctx->buffer_len, p, size);
            ctx->buffer_len += size;
            return;
        }
        memcpy(ctx->buffer + ctx->buffer_len, p, need);
        sha256_transform(ctx, ctx->buffer);
        p += need;
        size -= need;
        ctx->buffer_len = 0U;
    }

    while (size >= 64U) {
        sha256_transform(ctx, p);
        p += 64U;
        size -= 64U;
    }

    if (size > 0U) {
        memcpy(ctx->buffer, p, size);
        ctx->buffer_len = size;
    }
}

void af_sha256_final(af_sha256_ctx *ctx, af_sha256_digest *out) {
    if (!ctx || !out) {
        return;
    }
    ctx->buffer[ctx->buffer_len++] = 0x80U;
    if (ctx->buffer_len > 56U) {
        memset(ctx->buffer + ctx->buffer_len, 0, 64U - ctx->buffer_len);
        sha256_transform(ctx, ctx->buffer);
        ctx->buffer_len = 0U;
    }
    memset(ctx->buffer + ctx->buffer_len, 0, 56U - ctx->buffer_len);
    for (int i = 0; i < 8; ++i) {
        ctx->buffer[56 + i] = (uint8_t)((ctx->bit_count >> (56 - i * 8)) & 0xFFULL);
    }
    sha256_transform(ctx, ctx->buffer);

    for (int i = 0; i < 8; ++i) {
        out->bytes[i * 4 + 0] = (uint8_t)((ctx->state[i] >> 24U) & 0xFFU);
        out->bytes[i * 4 + 1] = (uint8_t)((ctx->state[i] >> 16U) & 0xFFU);
        out->bytes[i * 4 + 2] = (uint8_t)((ctx->state[i] >> 8U) & 0xFFU);
        out->bytes[i * 4 + 3] = (uint8_t)(ctx->state[i] & 0xFFU);
    }
}

af_sha256_digest af_sha256(const void *data, size_t size) {
    af_sha256_ctx ctx;
    af_sha256_digest out;
    af_sha256_init(&ctx);
    af_sha256_update(&ctx, data, size);
    af_sha256_final(&ctx, &out);
    return out;
}

bool af_sha256_file(const char *path, af_sha256_digest *out) {
    if (!path || !out) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    af_sha256_ctx ctx;
    af_sha256_init(&ctx);
    uint8_t buf[4096];
    for (;;) {
        size_t n = fread(buf, 1U, sizeof(buf), fp);
        if (n > 0U) {
            af_sha256_update(&ctx, buf, n);
        }
        if (n < sizeof(buf)) {
            if (ferror(fp)) {
                fclose(fp);
                return false;
            }
            break;
        }
    }
    fclose(fp);
    af_sha256_final(&ctx, out);
    return true;
}

void af_sha256_to_hex(const af_sha256_digest *digest, char out_hex[AF_SHA256_HEX_SIZE]) {
    static const char hex_digits[] = "0123456789abcdef";
    if (!digest || !out_hex) {
        return;
    }
    for (size_t i = 0U; i < AF_SHA256_DIGEST_SIZE; ++i) {
        out_hex[i * 2U + 0U] = hex_digits[(digest->bytes[i] >> 4U) & 0xFU];
        out_hex[i * 2U + 1U] = hex_digits[digest->bytes[i] & 0xFU];
    }
    out_hex[AF_SHA256_HEX_SIZE - 1U] = '\0';
}

bool af_sha256_equal(const af_sha256_digest *a, const af_sha256_digest *b) {
    if (!a || !b) {
        return false;
    }
    uint8_t diff = 0U;
    for (size_t i = 0U; i < AF_SHA256_DIGEST_SIZE; ++i) {
        diff |= (uint8_t)(a->bytes[i] ^ b->bytes[i]);
    }
    return diff == 0U;
}
