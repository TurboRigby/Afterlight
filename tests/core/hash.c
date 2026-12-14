/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/hash.h>

#include <stdio.h>
#include <string.h>

static int fail(const char *msg) {
    fprintf(stderr, "hash test failed: %s\n", msg);
    return 1;
}

static bool check_sha(const char *input, const char *expected_hex) {
    af_sha256_digest d = af_sha256(input, strlen(input));
    char hex[AF_SHA256_HEX_SIZE];
    af_sha256_to_hex(&d, hex);
    return strcmp(hex, expected_hex) == 0;
}

int main(void) {
    /* Official NIST FIPS 180-4 SHA-256 test vectors. */
    if (!check_sha("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")) {
        return fail("SHA-256 empty vector failed");
    }
    if (!check_sha("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")) {
        return fail("SHA-256 'abc' vector failed");
    }
    const char *multi = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    if (!check_sha(multi, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")) {
        return fail("SHA-256 multi-block vector failed");
    }

    /* Streaming update in irregular chunks must match one-shot digest. */
    af_sha256_ctx ctx;
    af_sha256_init(&ctx);
    af_sha256_update(&ctx, multi, 7U);
    af_sha256_update(&ctx, multi + 7U, 19U);
    af_sha256_update(&ctx, multi + 26U, strlen(multi) - 26U);
    af_sha256_digest streamed;
    af_sha256_final(&ctx, &streamed);
    af_sha256_digest oneshot = af_sha256(multi, strlen(multi));
    if (!af_sha256_equal(&streamed, &oneshot)) {
        return fail("SHA-256 streaming mismatch");
    }

    /* File hashing round-trip. */
    const char *tmp_path = "afterlight_hash_test.tmp";
    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) {
        return fail("failed to create temp file");
    }
    fwrite(multi, 1U, strlen(multi), fp);
    fclose(fp);
    af_sha256_digest file_digest;
    bool file_ok = af_sha256_file(tmp_path, &file_digest);
    remove(tmp_path);
    if (!file_ok || !af_sha256_equal(&file_digest, &oneshot)) {
        return fail("SHA-256 file hash mismatch");
    }

    /* Standard IEEE 802.3 CRC32 check vector ("123456789" == 0xCBF43926). */
    uint32_t crc = af_crc32("123456789", 9U);
    if (crc != 0xCBF43926U) {
        return fail("CRC32 standard check vector failed");
    }
    uint32_t crc_split = af_crc32_update(af_crc32("1234", 4U), "56789", 5U);
    if (crc_split != crc) {
        return fail("CRC32 incremental update failed");
    }

    /* FNV-1a-64 check vectors. */
    if (af_fnv1a_64_str("") != 0xcbf29ce484222325ULL) {
        return fail("FNV-1a-64 empty vector failed");
    }
    if (af_fnv1a_64_str("foobar") != 0x85944171f73967e8ULL) {
        return fail("FNV-1a-64 'foobar' vector failed");
    }
    uint64_t h = af_fnv1a_64_update(af_fnv1a_64_str("foo"), "bar", 3U);
    if (h != af_fnv1a_64_str("foobar")) {
        return fail("FNV-1a-64 incremental update failed");
    }

    return 0;
}
