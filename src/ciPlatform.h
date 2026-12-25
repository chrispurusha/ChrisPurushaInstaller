/*
 * ChrisPurushaInstaller - what the Mac does for it.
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

#ifndef __CI_PLATFORM_H__
#define __CI_PLATFORM_H__

#include <stdbool.h>
#include <stddef.h>

#if defined (_WIN32)
#define CI_FORMATS    (1)       // VST3
#define CI_WHEEL      (54.0)    // a notch of the wheel is one line there: a row of the list
#define CI_APP        ".exe"
#define CI_BIN        "the Recycle Bin"
#elif defined (__linux__)
#define CI_FORMATS    (1)       // VST3
#define CI_WHEEL      (54.0)
#define CI_APP        ".app"    // SynthLib's word for a program there: its synthlibUpdate.md §12
#define CI_BIN        "the Trash"
#define CI_HELP       (1)       // no menu bar, so a button
#else
#define CI_FORMATS    (2)       // VST3, Audio Unit
#define CI_WHEEL      (1.0)
#define CI_APP        ".app"
#define CI_BIN        "the Trash"
#endif

// A small text file by https, off the calling thread; done on any thread, text NULL when it could not be had
void ci_fetch_text(const char * url, const char * userAgent, void (*done)(const char * text));
// What a release's download holds, "|name|name|", as ci_fetch_text gives text; false when there is no asking, notes §7
bool ci_fetch_contents(const char * url, long bytes, const char * userAgent, void (*done)(const char * text));
int ci_public_repos(const char * json, const char * owner, char names[][48], int max); // from GitHub's list; no forks
void ci_bundle_version(const char * path, char * out, size_t len);                     // "" when it does not say
bool ci_app_running(const char * path);
const char * ci_builtin_catalogue(void);                                               // Resources/catalogue.txt
const char * ci_cache_folder(void);
void ci_clear_cache(void);
void ci_find_version(const char * data, size_t size, char * out, size_t len);          // in a program's own bytes; not the Mac
#if defined (CI_HELP)
void ci_show_help(void);
#endif

#endif // __CI_PLATFORM_H__
