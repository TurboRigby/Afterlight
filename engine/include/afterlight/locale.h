/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_LOCALE_H
#define AFTERLIGHT_LOCALE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct af_locale af_locale;

af_locale *af_locale_create(const char *language_code);
void af_locale_destroy(af_locale *locale);
const char *af_locale_language(const af_locale *locale);
/* Optional fallback table consulted when a key is absent from the active locale. Borrowed pointer. */
void af_locale_set_fallback(af_locale *locale, const af_locale *fallback);

bool af_locale_set(af_locale *locale, const char *key, const char *value);
bool af_locale_load_json(af_locale *locale, const char *path);
size_t af_locale_count(const af_locale *locale);

/* Returns localized string, or fallback match, or key itself if missing. */
const char *af_locale_get(const af_locale *locale, const char *key);
/* Resolves "<key>.zero" (when count==0), "<key>.one" (when count==1), or "<key>.other" (with fallback to "<key>"). */
const char *af_locale_get_plural(const af_locale *locale, const char *key, int64_t count);

/* Formats a localized template replacing {0}..{7} placeholders with args[0..arg_count-1].
   Returns required length excluding NUL terminator. */
size_t af_locale_format(const af_locale *locale, const char *key, const char *const *args, size_t arg_count, char *out,
                        size_t out_capacity);

#endif
