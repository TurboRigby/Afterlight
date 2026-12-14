/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/locale.h>
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct locale_entry {
    char *key;
    char *value;
} locale_entry;

struct af_locale {
    char language[16];
    locale_entry *entries;
    size_t count;
    size_t capacity;
    const af_locale *fallback;
};

static char *dup_str(const char *s) {
    size_t n = strlen(s) + 1u;
    char *copy = malloc(n);
    if (copy)
        memcpy(copy, s, n);
    return copy;
}

af_locale *af_locale_create(const char *language_code) {
    af_locale *loc = calloc(1, sizeof(*loc));
    if (!loc)
        return NULL;
    snprintf(loc->language, sizeof(loc->language), "%s", (language_code && language_code[0]) ? language_code : "en");
    return loc;
}

void af_locale_destroy(af_locale *loc) {
    if (!loc)
        return;
    for (size_t i = 0; i < loc->count; ++i) {
        free(loc->entries[i].key);
        free(loc->entries[i].value);
    }
    free(loc->entries);
    free(loc);
}

const char *af_locale_language(const af_locale *loc) {
    return loc ? loc->language : "";
}

void af_locale_set_fallback(af_locale *loc, const af_locale *fallback) {
    if (loc && fallback != loc)
        loc->fallback = fallback;
}

static const char *lookup_local(const af_locale *loc, const char *key) {
    if (!loc || !key || !key[0])
        return NULL;
    for (size_t i = 0; i < loc->count; ++i)
        if (strcmp(loc->entries[i].key, key) == 0)
            return loc->entries[i].value;
    return NULL;
}

bool af_locale_set(af_locale *loc, const char *key, const char *value) {
    if (!loc || !key || !key[0] || !value)
        return false;
    for (size_t i = 0; i < loc->count; ++i) {
        if (strcmp(loc->entries[i].key, key) == 0) {
            char *nv = dup_str(value);
            if (!nv)
                return false;
            free(loc->entries[i].value);
            loc->entries[i].value = nv;
            return true;
        }
    }
    if (loc->count == loc->capacity) {
        size_t nc = loc->capacity ? loc->capacity * 2u : 32u;
        locale_entry *ne = realloc(loc->entries, nc * sizeof(locale_entry));
        if (!ne)
            return false;
        loc->entries = ne;
        loc->capacity = nc;
    }
    char *k = dup_str(key);
    char *v = dup_str(value);
    if (!k || !v) {
        free(k);
        free(v);
        return false;
    }
    loc->entries[loc->count++] = (locale_entry){.key = k, .value = v};
    return true;
}

bool af_locale_load_json(af_locale *loc, const char *path) {
    if (!loc || !path)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        fclose(f);
        return false;
    }
    char *buf = malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    const cJSON *item = NULL;
    bool ok = true;
    cJSON_ArrayForEach(item, root) {
        if (cJSON_IsString(item) && item->string && item->string[0]) {
            if (!af_locale_set(loc, item->string, item->valuestring)) {
                ok = false;
                break;
            }
        }
    }
    cJSON_Delete(root);
    return ok;
}

size_t af_locale_count(const af_locale *loc) {
    return loc ? loc->count : 0u;
}

const char *af_locale_get(const af_locale *loc, const char *key) {
    if (!key)
        return "";
    const char *v = lookup_local(loc, key);
    if (v)
        return v;
    if (loc && loc->fallback) {
        v = lookup_local(loc->fallback, key);
        if (v)
            return v;
    }
    return key;
}

const char *af_locale_get_plural(const af_locale *loc, const char *key, int64_t count) {
    if (!key || !key[0])
        return "";
    char kbuf[128];
    const char *suffix = count == 0 ? "zero" : (count == 1 || count == -1 ? "one" : "other");
    if (snprintf(kbuf, sizeof(kbuf), "%s.%s", key, suffix) < (int)sizeof(kbuf)) {
        const char *v = lookup_local(loc, kbuf);
        if (v)
            return v;
        if (loc && loc->fallback) {
            v = lookup_local(loc->fallback, kbuf);
            if (v)
                return v;
        }
    }
    if (count == 0 && snprintf(kbuf, sizeof(kbuf), "%s.other", key) < (int)sizeof(kbuf)) {
        const char *v = lookup_local(loc, kbuf);
        if (v)
            return v;
        if (loc && loc->fallback) {
            v = lookup_local(loc->fallback, kbuf);
            if (v)
                return v;
        }
    }
    return af_locale_get(loc, key);
}

size_t af_locale_format(const af_locale *loc, const char *key, const char *const *args, size_t arg_count, char *out,
                        size_t out_capacity) {
    const char *tmpl = af_locale_get(loc, key);
    size_t needed = 0u;
    for (const char *p = tmpl; *p; ) {
        if (p[0] == '{' && p[1] >= '0' && p[1] <= '7' && p[2] == '}') {
            size_t idx = (size_t)(p[1] - '0');
            if (args && idx < arg_count && args[idx]) {
                for (const char *a = args[idx]; *a; ++a) {
                    if (out && needed + 1u < out_capacity)
                        out[needed] = *a;
                    needed++;
                }
                p += 3;
                continue;
            }
        }
        if (out && needed + 1u < out_capacity)
            out[needed] = *p;
        needed++;
        p++;
    }
    if (out && out_capacity > 0u)
        out[needed < out_capacity ? needed : (out_capacity - 1u)] = '\0';
    return needed;
}
