/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/locale.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_locale *en = af_locale_create("en");
    af_locale *fr = af_locale_create("fr");
    CHECK(en && fr && strcmp(af_locale_language(fr), "fr") == 0);

    FILE *f = fopen("locale-en.json", "wb");
    CHECK(f != NULL);
    fputs("{\"greet\":\"Hello, {0}! You found {1} keys.\",\"keys.zero\":\"No keys\",\"keys.one\":\"One key\","
          "\"keys.other\":\"Many keys\",\"fallback_only\":\"Archive\"}",
          f);
    fclose(f);

    CHECK(af_locale_load_json(en, "locale-en.json"));
    CHECK(af_locale_count(en) == 5u);
    CHECK(af_locale_set(fr, "greet", "Bonjour, {0} ! Vous avez {1} cles."));
    af_locale_set_fallback(fr, en);

    /* Primary & fallback lookup */
    CHECK(strcmp(af_locale_get(fr, "fallback_only"), "Archive") == 0);
    CHECK(strcmp(af_locale_get(fr, "missing.key"), "missing.key") == 0);

    /* Plural forms */
    CHECK(strcmp(af_locale_get_plural(en, "keys", 0), "No keys") == 0);
    CHECK(strcmp(af_locale_get_plural(en, "keys", 1), "One key") == 0);
    CHECK(strcmp(af_locale_get_plural(en, "keys", 5), "Many keys") == 0);

    /* Placeholder interpolation */
    const char *args[] = {"Ada", "3"};
    char buf[128] = {0};
    af_locale_format(en, "greet", args, 2, buf, sizeof(buf));
    CHECK(strcmp(buf, "Hello, Ada! You found 3 keys.") == 0);
    af_locale_format(fr, "greet", args, 2, buf, sizeof(buf));
    CHECK(strcmp(buf, "Bonjour, Ada ! Vous avez 3 cles.") == 0);

    remove("locale-en.json");
    af_locale_destroy(fr);
    af_locale_destroy(en);
    puts("Afterlight locale: JSON string tables, fallback chains, plurals and formatting passed.");
    return 0;
}
