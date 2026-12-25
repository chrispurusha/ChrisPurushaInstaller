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

// Notes: Docs/code-notes/ciPlatformWin.md

#if defined (_WIN32)

#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "ciPlatform.h"
#include "synthlibUpdate.h"
#include "synthlibUpdateWin.h"

#define WIDE_PATH         (1024)
#define TEXT_MAX_BYTES    (1024 * 1024)
#define TAIL_BYTES        (64L * 1024)
#define MAX_BINARIES      (64)

static void to_wide(const char * text, wchar_t * out, int count) {
    if (MultiByteToWideChar(CP_UTF8, 0, text, -1, out, count) == 0) {
        out[0] = L'\0';
    }
}

// ---- Fetching ---------------------------------------------------------------------------------------------------

typedef struct {
    char url[256];
    char userAgent[96];
    long bytes;              // above 0: the names in a zip of this size
    void (*done)(const char * text);
} tFetch;

static unsigned little(const unsigned char * p, int bytes) {
    unsigned value = 0;

    for (int i = bytes - 1; i >= 0; i--) {
        value = (value << 8) | p[i];
    }

    return value;
}

// notes §1 - from a zip's last bytes, "|name|name|" of what is at the top of its x64 and arm64 folders, and any other folder
// at its own top as a Live script
static char * zip_names(const unsigned char * tail, size_t length, long size) {
    char * names = (char *)calloc(1, 4096);
    size_t end   = (length >= 22) ? (length - 22) : 0;
    size_t used  = 1;

    while ((end > 0) && (little(tail + end, 4) != 0x06054B50)) {
        end--;
    }

    if ((names == NULL) || (end == 0)) {
        free(names);
        return NULL;
    }
    int    count = (int)little(tail + end + 10, 2);
    long   at    = (long)little(tail + end + 16, 4) - (size - (long)length);

    names[0] = '|';

    for (int i = 0; i < count; i++) {
        if ((at < 0) || ((size_t)at + 46 > length) || (little(tail + at, 4) != 0x02014B50)) {
            free(names);
            return NULL;
        }
        size_t n     = little(tail + at + 28, 2);
        char   path[256];
        char * slash = NULL;

        if ((size_t)at + 46 + n > length) {
            free(names);
            return NULL;
        }
        snprintf(path, sizeof(path), "%.*s", (int)n, (const char *)tail + at + 46);
        slash = strchr(path, '/');

        if ((slash != NULL) && ((strncmp(path, "x64/", 4) == 0) || (strncmp(path, "arm64/", 6) == 0))) {
            char wanted[260];

            slash[1 + strcspn(slash + 1, "/")] = '\0';
            snprintf(wanted, sizeof(wanted), "|%s|", slash + 1);

            if ((slash[1] != '\0') && (strstr(names, wanted) == NULL) && (used + strlen(wanted) < 4096)) {
                strcpy(names + used, wanted + 1);
                used += strlen(wanted) - 1;
            }
        }

        if ((slash != NULL) && (strncmp(path, "x64/", 4) != 0) && (strncmp(path, "arm64/", 6) != 0)) {
            char wanted[300];

            *slash = '\0';
            snprintf(wanted, sizeof(wanted), "|%s" SYNTHLIB_LIVE_SCRIPT "|", path);

            if ((strstr(names, wanted) == NULL) && (used + strlen(wanted) < 4096)) {
                strcpy(names + used, wanted + 1);
                used += strlen(wanted) - 1;
            }
        }
        at += 46 + (long)n + (long)little(tail + at + 30, 2) + (long)little(tail + at + 32, 2);
    }

    return names;
}

static DWORD WINAPI fetch_thread(LPVOID arg) {
    tFetch * job    = (tFetch *)arg;
    size_t   length = 0;
    char *   text   = NULL;

    if (job->bytes > 0) {
        long   from = (job->bytes > TAIL_BYTES) ? (job->bytes - TAIL_BYTES) : 0;
        char * tail = synthlib_win_fetch(job->url, job->userAgent, from, job->bytes - 1, &length);

        text = (tail != NULL) ? zip_names((const unsigned char *)tail, length, job->bytes) : NULL;
        free(tail);
    } else {
        text = synthlib_win_fetch(job->url, job->userAgent, 0, 0, &length);
    }
    job->done((length < TEXT_MAX_BYTES) ? text : NULL);
    free(text);
    free(job);
    return 0;
}

static void start_fetch(const char * url, long bytes, const char * userAgent, void (*done)(const char * text)) {
    tFetch * job    = (tFetch *)calloc(1, sizeof(tFetch));
    HANDLE   thread = NULL;

    if (job != NULL) {
        snprintf(job->url, sizeof(job->url), "%s", url);
        snprintf(job->userAgent, sizeof(job->userAgent), "%s", userAgent);
        job->bytes = bytes;
        job->done  = done;
        thread     = CreateThread(NULL, 0, fetch_thread, job, 0, NULL);
    }

    if (thread == NULL) {
        free(job);
        done(NULL);
        return;
    }
    CloseHandle(thread);
}

void ci_fetch_text(const char * url, const char * userAgent, void (*done)(const char * text)) {
    start_fetch(url, 0, userAgent, done);
}

bool ci_fetch_contents(const char * url, long bytes, const char * userAgent, void (*done)(const char * text)) {
    if (bytes <= 0) {
        return false;
    }
    start_fetch(url, bytes, userAgent, done);
    return true;
}

// ---- What is installed ------------------------------------------------------------------------------------------

// A Live script's folder says it in a file
static void read_version_file(const wchar_t * folder, char * out, size_t len) {
    wchar_t path[WIDE_PATH];
    char    text[64] = "";
    FILE *  in;

    _snwprintf(path, WIDE_PATH, L"%ls\\version.txt", folder);
    path[WIDE_PATH - 1] = L'\0';
    in                  = _wfopen(path, L"rb");

    if (in != NULL) {
        text[fread(text, 1, sizeof(text) - 1, in)] = '\0';
        fclose(in);
        text[strcspn(text, "\r\n ")]               = '\0';
    }
    snprintf(out, len, "%s", text);
}

void ci_bundle_version(const char * path, char * out, size_t len) {
    static struct {
        wchar_t  path[WIDE_PATH];
        FILETIME written;
        DWORD    size;
        char     version[64];
    }                         known[MAX_BINARIES];
    static int                next;
    wchar_t                   wide[WIDE_PATH];
    WIN32_FILE_ATTRIBUTE_DATA about;
    const wchar_t *           leaf;

    snprintf(out, len, "%s", "");
    to_wide(path, wide, WIDE_PATH);
    leaf = wcsrchr(wide, L'\\');

    if (!GetFileAttributesExW(wide, GetFileExInfoStandard, &about) || (leaf == NULL)) {
        return;
    }

    if ((about.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (wcsrchr(leaf, L'.') == NULL)) {
        read_version_file(wide, out, len);
        return;
    }

    if (about.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {    // a .vst3 that is a folder: one of its DLLs
        static const wchar_t *const kMachines[2] = {L"x86_64-win", L"arm64-win"};
        wchar_t                     name[128];
        size_t                      n            = wcslen(wide);

        _snwprintf(name, 128, L"%ls", leaf + 1);

        for (int i = 0; i < 2; i++) {
            _snwprintf(wide + n, WIDE_PATH - n, L"\\Contents\\%ls\\%ls", kMachines[i], name);

            if (GetFileAttributesExW(wide, GetFileExInfoStandard, &about)) {
                break;
            }
        }
    }

    for (int i = 0; i < MAX_BINARIES; i++) {
        if ((wcscmp(known[i].path, wide) == 0) && (known[i].size == about.nFileSizeLow) && (CompareFileTime(&known[i].written, &about.ftLastWriteTime) == 0)) {
            snprintf(out, len, "%s", known[i].version);
            return;
        }
    }

    HANDLE       file = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    HANDLE       map  = (file != INVALID_HANDLE_VALUE) ? CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL) : NULL;
    const char * data = (map != NULL) ? (const char *)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0) : NULL;

    if (data != NULL) {
        ci_find_version(data, about.nFileSizeLow, out, len);
        wcscpy(known[next].path, wide);
        known[next].size    = about.nFileSizeLow;
        known[next].written = about.ftLastWriteTime;
        snprintf(known[next].version, sizeof(known[next].version), "%s", out);
        next                = (next + 1) % MAX_BINARIES;
        UnmapViewOfFile(data);
    }

    if (map != NULL) {
        CloseHandle(map);
    }

    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

bool ci_app_running(const char * path) {
    wchar_t         wanted[WIDE_PATH];
    HANDLE          all   = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry = {.dwSize = sizeof(entry)};
    bool            found = false;

    to_wide(path, wanted, WIDE_PATH);

    const wchar_t * leaf  = wcsrchr(wanted, L'\\');

    if (all == INVALID_HANDLE_VALUE) {
        return false;
    }

    for (BOOL more = Process32FirstW(all, &entry); more && !found && (leaf != NULL); more = Process32NextW(all, &entry)) {
        wchar_t running[WIDE_PATH];
        DWORD   count   = WIDE_PATH;
        HANDLE  process = (_wcsicmp(entry.szExeFile, leaf + 1) == 0) ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID) : NULL;

        if (process != NULL) {
            found = QueryFullProcessImageNameW(process, 0, running, &count) && (_wcsicmp(running, wanted) == 0);
            CloseHandle(process);
        }
    }

    CloseHandle(all);
    return found;
}

// ---- The rest ---------------------------------------------------------------------------------------------------

const char * ci_builtin_catalogue(void) {
    static char * text;
    HRSRC         found = FindResourceW(NULL, L"CATALOGUE", (LPCWSTR)RT_RCDATA);

    if ((text == NULL) && (found != NULL)) {
        DWORD size = SizeofResource(NULL, found);

        text = (char *)calloc(1, size + 1);

        if (text != NULL) {
            memcpy(text, LockResource(LoadResource(NULL, found)), size);
        }
    }
    return (text != NULL) ? text : "";
}

static void cache_folder(wchar_t * out) {
    const wchar_t * root = _wgetenv(L"SYNTHLIB_UPDATE_ROOT");    // a test's own
    const wchar_t * base = (root != NULL) ? root : _wgetenv(L"LOCALAPPDATA");

    _snwprintf(out, WIDE_PATH, L"%ls\\ChrisPurushaInstaller\\Downloads", (base != NULL) ? base : L".");
}

const char * ci_cache_folder(void) {
    static char folder[WIDE_PATH * 3];
    wchar_t     wide[WIDE_PATH];

    cache_folder(wide);

    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, folder, sizeof(folder), NULL, NULL) == 0) {
        return NULL;
    }
    return folder;
}

// Only what the installer keeps there: <digest>.zip
void ci_clear_cache(void) {
    wchar_t          folder[WIDE_PATH], path[WIDE_PATH];
    WIN32_FIND_DATAW entry;

    cache_folder(folder);
    _snwprintf(path, WIDE_PATH, L"%ls\\*.zip", folder);

    HANDLE           search = FindFirstFileW(path, &entry);

    if (search == INVALID_HANDLE_VALUE) {
        return;
    }

    do {
        _snwprintf(path, WIDE_PATH, L"%ls\\%ls", folder, entry.cFileName);
        DeleteFileW(path);
    } while (FindNextFileW(search, &entry));

    FindClose(search);
}

#endif // _WIN32
