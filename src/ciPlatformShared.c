/*
 * ChrisPurushaInstaller - what the installer asks of Windows.
 *
 * Copyright (C) 2026 Chris Turner
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/ciPlatformWin.md. What Windows and Linux both need, and the Mac has from Foundation.

#if !defined (__APPLE__)

#include <stdio.h>
#include <string.h>

#include "ciPlatform.h"
#include "synthlibJson.h"

// One repository: its name when it is the owner's own, public, and neither a fork nor archived
static bool read_repo(tJson * j, const char * owner, char name[48], bool * good) {
    char login[64] = "", full[128] = "";
    bool isPrivate = true, fork = true, archived = true, ok = json_take(j, '{');

    while (ok) {
        char key[48];

        ok = json_string(j, key, sizeof(key)) && json_take(j, ':');

        if (!ok) {
            break;
        }

        if (strcmp(key, "full_name") == 0) {
            ok = json_string_or_null(j, full, sizeof(full));
        } else if (strcmp(key, "private") == 0) {
            ok = json_bool(j, &isPrivate);
        } else if (strcmp(key, "fork") == 0) {
            ok = json_bool(j, &fork);
        } else if (strcmp(key, "archived") == 0) {
            ok = json_bool(j, &archived);
        } else {
            ok = json_skip(j);
        }

        if (!json_take(j, ',')) {
            break;
        }
    }
    char * slash = strchr(full, '/');

    if (slash != NULL) {
        snprintf(login, sizeof(login), "%.*s", (int)(slash - full), full);
        snprintf(name, 48, "%s", slash + 1);
    }
    *good = (slash != NULL) && (strlen(slash + 1) < 48) && (strcmp(login, owner) == 0) && !isPrivate && !fork && !archived;
    return ok && json_take(j, '}');
}

int ci_public_repos(const char * json, const char * owner, char names[][48], int max) {
    tJson j     = {json, json + strlen(json)};
    int   count = 0;

    if (!json_take(&j, '[')) {
        return 0;
    }

    while (count < max) {
        bool good = false;

        if (!read_repo(&j, owner, names[count], &good)) {
            break;
        }
        count += good ? 1 : 0;

        if (!json_take(&j, ',')) {
            break;
        }
    }
    return count;
}

// notes §2 - the text at p, if it is a version and ends there
static size_t version_length(const char * p, const char * end) {
    const char * at = p + ((*p == 'V') ? 1 : 0);

    for (int part = 0; part < 3; part++) {
        const char * digits = at;

        while ((at < end) && (*at >= '0') && (*at <= '9')) {
            at++;
        }

        if ((at == digits) || (at - digits > 4) || (at >= end) || ((part < 2) && (*at++ != '.'))) {
            return 0;
        }
    }

    if (*at == '-') {
        while ((at < end) && ((*at == '-') || (*at == '.') || ((*at >= '0') && (*at <= '9')) || ((*at >= 'a') && (*at <= 'z')))) {
            at++;
        }
    }
    return ((at < end) && (*at == '\0') && (at - p < 64)) ? (size_t)(at - p) : 0;
}

void ci_find_version(const char * data, size_t size, char * out, size_t len) {
    const char * end = data + size;

    out[0] = '\0';

    for (const char * p = data + 1; p < end; p++) {
        bool   tagged = (*p == 'V');

        if ((!tagged && ((*p < '0') || (*p > '9'))) || (p[-1] >= ' ')) {
            continue;
        }
        size_t n      = version_length(p, end);

        if ((n == 0) || ((n == 6) && (memcmp(p, "V0.0.1", 6) == 0))) {    // the update check's own test
            continue;
        }

        if (tagged || (out[0] == '\0')) {
            snprintf(out, len, "%.*s", (int)n - (tagged ? 1 : 0), p + (tagged ? 1 : 0));
        }

        if (tagged) {
            return;
        }
        p += n;
    }
}

#endif // !__APPLE__
