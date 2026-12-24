/*
 * ChrisPurushaInstaller - what is on offer.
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

// Notes: Docs/code-notes/ciCatalogue.md

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ciCatalogue.h"

#define MAX_FIELDS    (6)
#define MAX_LINE      (1024)

// The next line, without its end; NULL at the end of the text
static const char * next_line(const char * text, char line[MAX_LINE]) {
    size_t length = strcspn(text, "\r\n");

    if (*text == '\0') {
        return NULL;
    }
    snprintf(line, MAX_LINE, "%.*s", (int)((length < MAX_LINE) ? length : (MAX_LINE - 1)), text);
    text += length;
    return (*text != '\0') ? (text + 1) : text;
}

static int split(char * line, char * fields[MAX_FIELDS], int max) {
    int count = 0;

    while ((line != NULL) && (count < max)) {
        fields[count++] = line;

        char * bar = (count < max) ? strchr(line, '|') : NULL;

        if (bar != NULL) {
            *bar = '\0';
        }
        line            = (bar != NULL) ? (bar + 1) : NULL;
    }
    return count;
}

// notes §1 - a name becomes a file name and a web address, so nothing but letters, digits, space, - _ and .
static bool safe_name(const char * name) {
    size_t length = strlen(name);

    return (length > 0) && (length < 48) && (name[0] != '.') && (name[0] != ' ')
           && (strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.") == length);
}

// The glyphs drawn are ASCII's
static void copy_text(char * out, size_t size, const char * from) {
    size_t n = 0;

    for ( ; (*from != '\0') && ((n + 1) < size); from++) {
        if ((*from >= ' ') && (*from <= '~')) {
            out[n++] = *from;
        }
    }

    out[n] = '\0';
}

static tCiSource * source_for(tCiCatalogue * c, const char * repo) {
    for (int i = 0; i < c->sourceCount; i++) {
        if (strcmp(c->sources[i].repo, repo) == 0) {
            return &c->sources[i];
        }
    }

    if (c->sourceCount >= CI_MAX_SOURCES) {
        return NULL;
    }
    tCiSource * s = &c->sources[c->sourceCount++];

    memset(s, 0, sizeof(*s));
    snprintf(s->repo, sizeof(s->repo), "%s", repo);
    return s;
}

static bool add_item(tCiCatalogue * c, const char * repo, bool app, const char * name, const char * group, const char * what) {
    if (!safe_name(name) || (c->itemCount >= CI_MAX_ITEMS)) {
        return false;
    }
    tCiItem * item = &c->items[c->itemCount++];

    memset(item, 0, sizeof(*item));
    snprintf(item->repo, sizeof(item->repo), "%s", repo);
    snprintf(item->name, sizeof(item->name), "%s", name);
    copy_text(item->group, sizeof(item->group), group);
    copy_text(item->what, sizeof(item->what), what);
    item->app = app;
    return true;
}

bool ci_catalogue_parse(tCiCatalogue * c, const char * text) {
    tCiCatalogue * fresh = (tCiCatalogue *)calloc(1, sizeof(tCiCatalogue));
    char           line[MAX_LINE];
    char *         f[MAX_FIELDS];
    bool           good  = false;

    if (fresh == NULL) {
        return false;
    }

    while ((text = next_line(text, line)) != NULL) {
        int n = split(line, f, MAX_FIELDS);

        if ((n < 4) || (line[0] == '#') || !safe_name(f[1]) || (strchr(f[1], ' ') != NULL)) {
            continue;
        }

        if ((n == 6) && (strcmp(f[0], "item") == 0) && (source_for(fresh, f[1]) != NULL)) {
            (void)add_item(fresh, f[1], strcmp(f[2], "app") == 0, f[3], f[4], f[5]);
        } else if ((n == 4) && (strcmp(f[0], "list") == 0) && safe_name(f[2])) {
            tCiSource * s = source_for(fresh, f[1]);

            if (s != NULL) {
                snprintf(s->listFile, sizeof(s->listFile), "%s", f[2]);
                copy_text(s->listGroup, sizeof(s->listGroup), f[3]);
            }
        }
    }
    good = (fresh->itemCount > 0);

    if (good) {
        *c = *fresh;
    }
    free(fresh);
    return good;
}

// notes §3 - a repository's own installer.txt, in place of what the catalogue said of it. It speaks for no other.
bool ci_catalogue_take_repo(tCiCatalogue * c, const char * repo, const char * text) {
    tCiCatalogue * fresh = (tCiCatalogue *)calloc(1, sizeof(tCiCatalogue));
    char           line[MAX_LINE];
    char *         f[MAX_FIELDS];
    int            found = 0;

    if ((fresh == NULL) || !safe_name(repo) || (strchr(repo, ' ') != NULL)) {
        free(fresh);
        return false;
    }
    memcpy(fresh->sources, c->sources, sizeof(fresh->sources));
    fresh->sourceCount = c->sourceCount;

    for (int i = 0; i < c->itemCount; i++) {
        if (strcmp(c->items[i].repo, repo) != 0) {
            fresh->items[fresh->itemCount++] = c->items[i];
        }
    }

    tCiSource *    s     = source_for(fresh, repo);

    if (s != NULL) {
        s->listFile[0] = '\0';
        s->ownFile     = true;
    }

    while ((s != NULL) && ((text = next_line(text, line)) != NULL)) {
        int  n   = split(line, f, 4);
        bool app = (strcmp(f[0], "app") == 0);

        if ((n == 4) && (app || (strcmp(f[0], "plugin") == 0))) {
            found += add_item(fresh, repo, app, f[1], f[2], f[3]) ? 1 : 0;
        } else if ((n == 3) && (strcmp(f[0], "list") == 0) && safe_name(f[1])) {
            snprintf(s->listFile, sizeof(s->listFile), "%s", f[1]);
            copy_text(s->listGroup, sizeof(s->listGroup), f[2]);
            found++;
        }
    }

    if (found > 0) {
        *c = *fresh;
    }
    free(fresh);
    return found > 0;
}

// notes §3 - the repository as `from` has it, which may be with nothing at all
void ci_catalogue_restore_repo(tCiCatalogue * c, const tCiCatalogue * from, const char * repo) {
    int         kept = 0;

    for (int i = 0; i < c->itemCount; i++) {
        if (strcmp(c->items[i].repo, repo) != 0) {
            c->items[kept++] = c->items[i];
        }
    }

    c->itemCount   = kept;

    for (int i = 0; (i < from->itemCount) && (c->itemCount < CI_MAX_ITEMS); i++) {
        if (strcmp(from->items[i].repo, repo) == 0) {
            c->items[c->itemCount++] = from->items[i];
        }
    }

    tCiSource * s    = source_for(c, repo);

    if (s == NULL) {
        return;
    }
    s->listFile[0] = '\0';
    s->ownFile     = false;

    for (int i = 0; i < from->sourceCount; i++) {
        if (strcmp(from->sources[i].repo, repo) == 0) {
            *s = from->sources[i];
        }
    }
}

// notes §4 - its group's place in `from`, then its repository's; what `from` does not know goes last
static int place_of(const tCiItem * item, const tCiCatalogue * from) {
    int group = CI_MAX_ITEMS;
    int repo  = CI_MAX_ITEMS;

    for (int i = from->itemCount - 1; i >= 0; i--) {
        group = (strcmp(from->items[i].group, item->group) == 0) ? i : group;
        repo  = (strcmp(from->items[i].repo, item->repo) == 0) ? i : repo;
    }

    return (group * (CI_MAX_ITEMS + 1)) + repo;
}

void ci_catalogue_order_as(tCiCatalogue * c, const tCiCatalogue * from) {
    for (int i = 1; i < c->itemCount; i++) {
        tCiItem item = c->items[i];
        int     at   = i;

        for ( ; (at > 0) && (place_of(&c->items[at - 1], from) > place_of(&item, from)); at--) {
            c->items[at] = c->items[at - 1];
        }

        c->items[at] = item;
    }
}

static const tCiItem * plugin_of(const tCiCatalogue * c, const char * repo, const char * name) {
    for (int i = 0; i < c->itemCount; i++) {
        if (!c->items[i].app && (strcmp(c->items[i].repo, repo) == 0) && (strcmp(c->items[i].name, name) == 0)) {
            return &c->items[i];
        }
    }

    return NULL;
}

// notes §2
bool ci_catalogue_take_list(tCiCatalogue * c, const tCiSource * source, const char * text) {
    tCiCatalogue * fresh  = (tCiCatalogue *)calloc(1, sizeof(tCiCatalogue));
    char           line[MAX_LINE];
    char *         f[MAX_FIELDS];
    char           repo[sizeof(source->repo)];
    char           group[sizeof(source->listGroup)];
    bool           listed = false;
    int            added  = 0;

    if (fresh == NULL) {
        return false;
    }
    snprintf(repo, sizeof(repo), "%s", source->repo);
    snprintf(group, sizeof(group), "%s", source->listGroup);
    memcpy(fresh->sources, c->sources, sizeof(fresh->sources));
    fresh->sourceCount = c->sourceCount;

    // In the place its first plug-in had, or at the end
    for (int i = 0; i <= c->itemCount; i++) {
        bool theirs = (i < c->itemCount) && !c->items[i].app && (strcmp(c->items[i].repo, repo) == 0);

        if ((theirs || (i == c->itemCount)) && !listed) {
            listed = true;

            while ((text = next_line(text, line)) != NULL) {
                if ((line[0] != '#') && (split(line, f, 2) == 2)) {
                    const tCiItem * known = plugin_of(c, repo, f[0]);    // the catalogue's own words are shorter

                    added += add_item(fresh, repo, false, f[0], group, (known != NULL) ? known->what : f[1]) ? 1 : 0;
                }
            }
        }

        if ((i < c->itemCount) && !theirs && (fresh->itemCount < CI_MAX_ITEMS)) {
            fresh->items[fresh->itemCount++] = c->items[i];
        }
    }

    if (added > 0) {
        *c = *fresh;
    }
    free(fresh);
    return added > 0;
}
