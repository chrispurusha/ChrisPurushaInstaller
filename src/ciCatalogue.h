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

#ifndef __CI_CATALOGUE_H__
#define __CI_CATALOGUE_H__

#include <stdbool.h>

#define CI_OWNER          "chrispurusha"    // the only GitHub account anything is fetched from
#define CI_MAX_ITEMS      (96)
#define CI_MAX_SOURCES    (24)

typedef struct {
    char repo[48];
    char name[48];
    char what[320];
    bool app;            // <name>.app
    bool script;         // <name>, a folder of Ableton Live's; neither: <name>.vst3 and <name>.component
} tCiItem;

typedef struct {
    char repo[48];
    char listFile[48];   // "" when its items are the catalogue's
    bool ownFile;        // it has an installer.txt, notes §3
} tCiSource;

typedef struct {
    tCiItem   items[CI_MAX_ITEMS];
    int       itemCount;
    tCiSource sources[CI_MAX_SOURCES];
    int       sourceCount;
} tCiCatalogue;

// Each leaves the catalogue as it was and returns false when the text holds nothing of use
bool ci_catalogue_parse(tCiCatalogue * c, const char * text);
bool ci_catalogue_take_repo(tCiCatalogue * c, const char * repo, const char * text);            // notes §3
void ci_catalogue_restore_repo(tCiCatalogue * c, const tCiCatalogue * from, const char * repo); // notes §3
void ci_catalogue_order_as(tCiCatalogue * c, const tCiCatalogue * from);                        // notes §4
bool ci_catalogue_take_list(tCiCatalogue * c, const tCiSource * source, const char * text);     // notes §2

#endif // __CI_CATALOGUE_H__
