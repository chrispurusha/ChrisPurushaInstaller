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
// Notes: Docs/code-notes/ciPlatformLinux.md

#if defined (__linux__)

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#include "ciPlatform.h"
#include "synthlibUpdate.h"
#include "synthlibUpdateLinux.h"

#define TEXT_MAX_BYTES    (1024 * 1024)
#define HEAD_BYTES        (16L * 1024)
#define TAR_BLOCK         (512)
#define MAX_BINARIES      (64)
#define PATH_BYTES        (1024)

// ---- Fetching ---------------------------------------------------------------------------------------------------

typedef struct {
    char url[256];
    char userAgent[96];
    long bytes;              // above 0: the names in an archive of this size
    void (*done)(const char * text);
} tFetch;

// notes §1 - from the start of an archive, "|name|name|" of its Contents.txt, which is the first thing in it
static char * archive_names(const char * head, size_t length) {
    const char * argv[] = {"gzip", "-dc", NULL};
    char *       tar    = (char *)calloc(1, 64 * 1024);
    char *       names  = (char *)calloc(1, 4096);
    const char * text   = NULL;
    size_t       used   = 1;

    if ((tar == NULL) || (names == NULL)) {
        free(tar);
        free(names);
        return NULL;
    }
    (void)synthlib_linux_run(argv, head, length, tar, 64 * 1024);    // it ends in an error: this is not all of it

    for (int i = 0; (i < 6) && (text == NULL); i++) {                // past any header of its own
        const char * entry = tar + (i * TAR_BLOCK);
        size_t       n     = strnlen(entry, 100);

        text = ((entry[156] == '0') && (n > 13) && (strcmp(entry + n - 13, "/Contents.txt") == 0)) ? (entry + TAR_BLOCK) : NULL;
    }

    if (text == NULL) {
        free(tar);
        free(names);
        return NULL;
    }
    names[0] = '|';

    while (*text > ' ') {
        size_t n   = strcspn(text, "\n");
        bool   app = (n < 5) || (strncmp(text + n - 5, ".vst3", 5) != 0);

        if (used + n + 8 < 4096) {
            used += (size_t)snprintf(names + used, 4096 - used, "%.*s%s|", (int)n, text, app ? CI_APP : "");
        }
        text += n + ((text[n] == '\n') ? 1 : 0);
    }
    free(tar);
    return names;
}

static void * fetch_thread(void * arg) {
    tFetch * job    = (tFetch *)arg;
    size_t   length = 0;
    char *   text   = NULL;

    if (job->bytes > 0) {
        long   last = (job->bytes > HEAD_BYTES) ? HEAD_BYTES : job->bytes;
        char * head = synthlib_linux_fetch(job->url, job->userAgent, 0, last - 1, &length);

        text = (head != NULL) ? archive_names(head, length) : NULL;
        free(head);
    } else {
        text = synthlib_linux_fetch(job->url, job->userAgent, 0, 0, &length);
    }
    job->done((length < TEXT_MAX_BYTES) ? text : NULL);
    free(text);
    free(job);
    return NULL;
}

static void start_fetch(const char * url, long bytes, const char * userAgent, void (*done)(const char * text)) {
    tFetch *  job = (tFetch *)calloc(1, sizeof(tFetch));
    pthread_t thread;

    if (job != NULL) {
        snprintf(job->url, sizeof(job->url), "%s", url);
        snprintf(job->userAgent, sizeof(job->userAgent), "%s", userAgent);
        job->bytes = bytes;
        job->done  = done;
    }

    if ((job == NULL) || (pthread_create(&thread, NULL, fetch_thread, job) != 0)) {
        free(job);
        done(NULL);
        return;
    }
    pthread_detach(thread);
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

void ci_bundle_version(const char * path, char * out, size_t len) {
    static struct {
        char            path[PATH_BYTES];
        struct timespec written;
        off_t           size;
        char            version[64];
    }              known[MAX_BINARIES];
    static int     next;
    char           file[PATH_BYTES];
    struct stat    about;
    struct utsname machine;
    const char *   leaf = strrchr(path, '/');

    out[0] = '\0';
    snprintf(file, sizeof(file), "%s", path);

    if ((leaf == NULL) || (stat(path, &about) != 0) || (uname(&machine) != 0)) {
        return;
    }

    if (S_ISDIR(about.st_mode)) {    // a .vst3: this machine's library, or whichever it has
        const char *const kMachines[3] = {machine.machine, "x86_64", "aarch64"};
        const char *      dot          = strrchr(leaf, '.');

        for (int i = 0; i < 3; i++) {
            snprintf(file, sizeof(file), "%s/Contents/%s-linux/%.*s.so", path, kMachines[i],
                     (int)((dot != NULL) ? (dot - leaf - 1) : 0), leaf + 1);

            if (stat(file, &about) == 0) {
                break;
            }
        }
    }

    for (int i = 0; i < MAX_BINARIES; i++) {
        if (  (strcmp(known[i].path, file) == 0) && (known[i].size == about.st_size)
           && (memcmp(&known[i].written, &about.st_mtim, sizeof(about.st_mtim)) == 0)) {
            snprintf(out, len, "%s", known[i].version);
            return;
        }
    }

    int    fd   = open(file, O_RDONLY | O_CLOEXEC);

    if (fd < 0) {
        return;
    }
    void * data = S_ISREG(about.st_mode) && (about.st_size > 0) ? mmap(NULL, (size_t)about.st_size, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;

    if (data != MAP_FAILED) {
        ci_find_version((const char *)data, (size_t)about.st_size, out, len);
        snprintf(known[next].path, sizeof(known[next].path), "%s", file);
        known[next].size    = about.st_size;
        known[next].written = about.st_mtim;
        snprintf(known[next].version, sizeof(known[next].version), "%s", out);
        next                = (next + 1) % MAX_BINARIES;
        munmap(data, (size_t)about.st_size);
    }
    close(fd);
}

bool ci_app_running(const char * path) {
    DIR *           all   = opendir("/proc");
    struct dirent * entry;
    bool            found = false;
    char            wanted[PATH_MAX];

    if (realpath(path, wanted) == NULL) {
        snprintf(wanted, sizeof(wanted), "%s", path);
    }

    while ((all != NULL) && !found && ((entry = readdir(all)) != NULL)) {
        char    link[300], running[PATH_MAX];

        if ((entry->d_name[0] < '1') || (entry->d_name[0] > '9')) {
            continue;
        }
        snprintf(link, sizeof(link), "/proc/%s/exe", entry->d_name);

        ssize_t n = readlink(link, running, sizeof(running) - 1);

        running[(n > 0) ? n : 0] = '\0';
        found                    = (strcmp(running, wanted) == 0);
    }

    if (all != NULL) {
        closedir(all);
    }
    return found;
}

// ---- The rest ---------------------------------------------------------------------------------------------------

__asm__ (".section .rodata\n"
         "ci_catalogue_text:\n"
         ".incbin \"" CI_CATALOGUE_FILE "\"\n"
         ".byte 0\n"
         ".previous\n");

extern const char ci_catalogue_text[] __attribute__((visibility("hidden")));

const char * ci_builtin_catalogue(void) {
    return ci_catalogue_text;
}

const char * ci_cache_folder(void) {
    static char  folder[PATH_BYTES];
    const char * root  = getenv("SYNTHLIB_UPDATE_ROOT");    // a test's own
    const char * cache = getenv("XDG_CACHE_HOME");
    const char * home  = getenv("HOME");

    if ((root == NULL) && (cache != NULL) && (cache[0] == '/')) {
        snprintf(folder, sizeof(folder), "%s/ChrisPurushaInstaller/Downloads", cache);
    } else {
        snprintf(folder, sizeof(folder), "%s/.cache/ChrisPurushaInstaller/Downloads", (root != NULL) ? root : (home != NULL) ? home : ".");
    }
    return folder;
}

// Only what the installer keeps there: <digest>.tar.gz
void ci_clear_cache(void) {
    const char *    folder = ci_cache_folder();
    DIR *           dir    = opendir(folder);
    struct dirent * entry;

    while ((dir != NULL) && ((entry = readdir(dir)) != NULL)) {
        if ((strlen(entry->d_name) == 71) && (strcmp(entry->d_name + 64, ".tar.gz") == 0)) {
            char path[PATH_BYTES + 256];

            snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name);
            (void)unlink(path);
        }
    }

    if (dir != NULL) {
        closedir(dir);
    }
}

#endif // __linux__
