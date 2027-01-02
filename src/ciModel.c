/*
 * ChrisPurushaInstaller - what is installed, what is released, and the jobs between them.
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

// Notes: Docs/code-notes/ciModel.md

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"
#include "synthlibFolder.h"
#include "synthlibUpdate.h"

#ifndef CI_VERSION_STRING
#define CI_VERSION_STRING    "dev"
#endif

#define RAW                  "https://raw.githubusercontent.com/" CI_OWNER "/"
#define REPOS_URL            "https://api.github.com/users/" CI_OWNER "/repos?type=owner&per_page=100"
#define OWN_FILE             "installer.txt"
#define SELF                 "ChrisPurushaInstaller"
#define MAX_REPOS            (100)
#define REMEMBER_FOR         (10 * 60) // seconds, notes §1
#define MAX_JOBS             (64)
#define MAX_RELEASES         (30)

typedef struct {
    bool ok;             // it has a release that can be installed
    char tag[64];
    char version[64];
    char url[256];
    char sha256[65];
    long bytes;
    bool unknown;        // GitHub could not be asked, and never was: notes §2
    char holds[1024];    // "|TiAlike.vst3|G2Alike.exe|", "" when not known: notes §7
} tSourceRelease;

typedef struct {
    bool remove;
    bool again;          // what is installed already: fetched anew, notes §3
    int  source;
    char bundles[SYNTHLIB_INSTALL_MAX][64];
    int  count;
    char label[96];
} tJob;

typedef enum {
    eStepIdle = 0,
    eStepCatalogue,
    eStepScan,
    eStepScanRepo,
    eStepReleases,
    eStepContents,
    eStepOwnFile,
    eStepList,
    eStepSelf,
} tStep;

static const char *const kFormats[2] = {".vst3", ".component"};
static const char *const kPrefs[2]   = {"installVst3", "installAudioUnit"};

static tCiCatalogue      gCatalogue;
static tCiCatalogue      gWritten;          // the catalogue before any installer.txt
static tSourceRelease    gReleases[CI_MAX_SOURCES];
static tSourceRelease    gSelf;
static tCiRow            gRows[CI_MAX_ITEMS];
static int               gRowCount;
static tCiProduct        gProducts[CI_MAX_ITEMS];
static int               gProductCount;
static int               gMove[CI_MAX_ITEMS];  // rows whose files can be moved: notes §9
static int               gMoveCount;
static bool              gFormat[2]  = {true, true};
static bool              gPrefsRead;
static tStep             gStep;
static int               gSource;
static char              gRepos[MAX_REPOS][48];
static int               gRepoCount;
static int               gRepo;
static bool              gRemembered;       // this check uses the last one's answers
static int               gFailed;
static char              gFailure[192];
static tJob              gJobs[MAX_JOBS];
static int               gJobCount;
static bool              gJobRunning;
static char              gMessage[640];
static bool              gBad;
static char              gUserAgent[96];

// What came back, from any thread
static pthread_mutex_t   gLock       = PTHREAD_MUTEX_INITIALIZER;
static bool              gAnswered;
static char *            gText;
static tSynthLibRelease  gFound[MAX_RELEASES];
static int               gFoundCount;
static char              gError[192];
static bool              gJobDone;
static bool              gJobOk;
static char              gJobMessage[512];

static void say(bool bad, const char * text) {
    snprintf(gMessage, sizeof(gMessage), "%s", text);
    gBad = bad;
}

// ---- What is installed ------------------------------------------------------------------------------------------

static void bundle_name(const tCiItem * item, int format, char out[64]) {
    snprintf(out, 64, "%s%s", item->name, item->app ? CI_APP : item->script ? SYNTHLIB_LIVE_SCRIPT : kFormats[format]);
}

static bool in_formats(const tCiItem * item) {    // a plug-in, which comes in more than one
    return !item->app && !item->script;
}

static int source_index(const char * repo) {
    for (int i = 0; i < gCatalogue.sourceCount; i++) {
        if (strcmp(gCatalogue.sources[i].repo, repo) == 0) {
            return i;
        }
    }

    return -1;
}

// notes §2
static void look_at(tCiRow * row) {
    static char      paths[4][SYNTHLIB_INSTALL_PATH];
    tSynthLibVersion latest = {0}, oldest = {0};
    bool             any = false, own = false;

    (void)synthlib_version_parse(row->latest, &latest);
    row->installed[0] = '\0';

    for (int f = 0; f < (in_formats(&row->item) ? CI_FORMATS : 1); f++) {
        char name[64];
        int  copies = 0;

        bundle_name(&row->item, f, name);
        copies      = synthlib_update_installed(name, paths, 4);
        row->has[f] = (copies > 0);

        for (int i = 0; i < copies; i++) {
            char             text[64];
            tSynthLibVersion v = {0};

            ci_bundle_version(paths[i], text, sizeof(text));

            if (!synthlib_version_parse(text, &v)) {
                own = true;
                snprintf(row->installed, sizeof(row->installed), "%s", text);
            } else if (!own && (!any || (synthlib_version_compare(&v, &oldest) < 0))) {
                oldest = v;
                snprintf(row->installed, sizeof(row->installed), "%s", text);
            }
            any = true;
        }
    }

    if (!any) {
        row->state = eCiNotInstalled;
    } else if (own) {
        row->state = eCiOwnBuild;
    } else {
        row->state = (synthlib_version_compare(&oldest, &latest) < 0) ? eCiUpdate : eCiCurrent;
    }
}

// notes §7
static bool in_download(const tSourceRelease * release, const tCiItem * item) {
    char name[64], wanted[68];

    bundle_name(item, 0, name);
    snprintf(wanted, sizeof(wanted), "|%s|", name);
    return (release->holds[0] == '\0') || (strstr(release->holds, wanted) != NULL);
}

static void make_row(const tCiItem * item) {
    int      source = source_index(item->repo);

    if ((source < 0) || !in_download(&gReleases[source], item)) {
        return;
    }
    tCiRow * row    = &gRows[gRowCount];

    memset(row, 0, sizeof(*row));
    row->item = *item;
    snprintf(row->latest, sizeof(row->latest), "%s", gReleases[source].version);
    look_at(row);

    // notes §2 - nothing without a release, but what is installed is not lost from the list for want of an answer
    if (gReleases[source].ok || (gReleases[source].unknown && (row->state != eCiNotInstalled))) {
        gRowCount++;
    }
}

// notes §5 - "GenBridge Monitor" is GenBridge's application
static bool same_product(const tCiItem * app, const tCiItem * plugin) {
    size_t n = strlen(plugin->name);

    return app->app && !plugin->app && (strcmp(app->repo, plugin->repo) == 0) && (strncmp(app->name, plugin->name, n) == 0)
           && ((app->name[n] == '\0') || (app->name[n] == ' '));
}

static void place_row(int r) {
    const tCiItem * item = &gRows[r].item;

    for (int p = 0; p < gProductCount; p++) {
        tCiProduct * product = &gProducts[p];

        if (item->app && (product->app < 0) && same_product(item, &gRows[product->plugin].item)) {
            product->app = r;
            return;
        }

        if (!item->app && (product->plugin < 0) && same_product(&gRows[product->app].item, item)) {
            product->plugin = r;
            return;
        }
    }

    gProducts[gProductCount++] = (tCiProduct){
        item->app ? r : -1, item->app ? -1 : r
    };
}

static void make_rows(void) {
    gRowCount     = 0;
    gProductCount = 0;

    for (int i = 0; i < gCatalogue.itemCount; i++) {
        int before = gRowCount;

        make_row(&gCatalogue.items[i]);

        if (gRowCount > before) {
            place_row(before);
        }
    }
}

// ---- What is released - notes §1 --------------------------------------------------------------------------------

static void text_done(const char * text) {
    pthread_mutex_lock(&gLock);
    free(gText);
    gText     = (text != NULL) ? strdup(text) : NULL;
    gAnswered = true;
    pthread_mutex_unlock(&gLock);
}

static void releases_done(const tSynthLibRelease * releases, int count, const char * error) {
    pthread_mutex_lock(&gLock);
    gFoundCount = (count < MAX_RELEASES) ? count : MAX_RELEASES;

    if (gFoundCount > 0) {
        memcpy(gFound, releases, (size_t)gFoundCount * sizeof(gFound[0]));
    }
    snprintf(gError, sizeof(gError), "%s", (error != NULL) ? error : "");
    gAnswered   = true;
    pthread_mutex_unlock(&gLock);
}

static bool has_beta(const char * repo) {
    static char paths[4][SYNTHLIB_INSTALL_PATH];

    for (int i = 0; i < gCatalogue.itemCount; i++) {
        const tCiItem * item = &gCatalogue.items[i];

        for (int f = 0; (strcmp(item->repo, repo) == 0) && (f < (in_formats(item) ? CI_FORMATS : 1)); f++) {
            char             name[64], text[64];
            tSynthLibVersion v = {0};

            bundle_name(item, f, name);

            if (synthlib_update_installed(name, paths, 4) > 0) {
                ci_bundle_version(paths[0], text, sizeof(text));

                if (synthlib_version_parse(text, &v) && (v.beta > 0)) {
                    return true;
                }
            }
        }
    }

    return false;
}

// The newest that can be installed: a beta only when there is nothing finished, or a beta is what is installed
static void choose_release(tSourceRelease * out, const char * repo) {
    tSynthLibVersion best[2] = {{0}, {0}};
    int              at[2]   = {-1, -1};     // finished, beta
    int              chosen  = -1;

    for (int i = 0; i < gFoundCount; i++) {
        tSynthLibVersion v = {0};

        if (gFound[i].draft || (strlen(gFound[i].assetSha256) != 64) || !synthlib_version_parse(gFound[i].tag, &v)) {
            continue;
        }
        int              k = (v.beta > 0) ? 1 : 0;

        if ((at[k] < 0) || (synthlib_version_compare(&v, &best[k]) > 0)) {
            best[k] = v;
            at[k]   = i;
        }
    }

    chosen = at[0];

    if ((at[1] >= 0) && ((at[0] < 0) || ((synthlib_version_compare(&best[1], &best[0]) > 0) && has_beta(repo)))) {
        chosen = at[1];
    }
    memset(out, 0, sizeof(*out));

    if (chosen >= 0) {
        const char * tag = gFound[chosen].tag;

        out->ok    = true;
        snprintf(out->tag, sizeof(out->tag), "%s", tag);
        snprintf(out->version, sizeof(out->version), "%s", ((*tag == 'V') || (*tag == 'v')) ? (tag + 1) : tag);
        snprintf(out->url, sizeof(out->url), "%s", gFound[chosen].assetUrl);
        snprintf(out->sha256, sizeof(out->sha256), "%s", gFound[chosen].assetSha256);
        out->bytes = gFound[chosen].assetBytes;
    }
}

// What GitHub last said of a repository - notes §1
static void remember(const char * repo, const tSourceRelease * r) {
    char text[512];

    snprintf(text, sizeof(text), "%s|%s|%s", r->tag, r->url, r->sha256);
    cache_set_string(repo, r->ok ? text : "none");
}

static bool recall(const char * repo, tSourceRelease * r) {
    char text[512];

    snprintf(text, sizeof(text), "%s", cache_get_string(repo, ""));
    memset(r, 0, sizeof(*r));

    if (text[0] == '\0') {
        r->unknown = true;
        return false;
    }

    if (sscanf(text, "%63[^|]|%255[^|]|%64s", r->tag, r->url, r->sha256) == 3) {
        r->ok = true;
        snprintf(r->version, sizeof(r->version), "%s", ((r->tag[0] == 'V') || (r->tag[0] == 'v')) ? (r->tag + 1) : r->tag);
        snprintf(text, sizeof(text), "%s holds", repo);
        snprintf(r->holds, sizeof(r->holds), "%s", cache_get_string(text, ""));
    }
    return true;
}

// ---- Files in their older place - notes §9 ------------------------------------------------------------------------

static bool ready_to_move(const char * name) {    // every installed copy of it looks in the new place
    static char paths[4][SYNTHLIB_INSTALL_PATH];
    bool        any = false;

    for (int r = 0; r < gRowCount; r++) {
        const tCiItem * item = &gRows[r].item;

        for (int f = 0; (strcmp(item->name, name) == 0) && !item->script && (f < (in_formats(item) ? CI_FORMATS : 1)); f++) {
            char bundle[64];

            bundle_name(item, f, bundle);

            for (int n = synthlib_update_installed(bundle, paths, 4); n > 0; n--) {
                if (!synthlib_folder_known_by(paths[n - 1])) {
                    return false;
                }
                any = true;
            }
        }
    }

    return any;
}

static void find_moves(void) {
    gMoveCount = 0;

    for (int r = 0; r < gRowCount; r++) {
        const char * name = gRows[r].item.name;
        bool         had  = false;

        for (int i = 0; i < gMoveCount; i++) {
            had = had || (strcmp(gRows[gMove[i]].item.name, name) == 0);
        }

        if (!had && (synthlib_folder_state(name) == eFolderToMove) && ready_to_move(name)) {
            gMove[gMoveCount++] = r;
        }
    }
}

int ci_model_to_move(void) {
    return gMoveCount;
}

const char * ci_model_move_names(void) {
    static char text[640];

    text[0] = '\0';

    for (int i = 0; i < gMoveCount; i++) {
        size_t n = strlen(text);

        snprintf(text + n, sizeof(text) - n, "%s%s", (i == 0) ? "" : (i == gMoveCount - 1) ? " and " : ", ", gRows[gMove[i]].item.name);
    }

    return text;
}

static bool app_is_running(const char * name) {
    static char paths[4][SYNTHLIB_INSTALL_PATH];
    char        bundle[96];

    snprintf(bundle, sizeof(bundle), "%s" CI_APP, name);

    for (int n = synthlib_update_installed(bundle, paths, 4); n > 0; n--) {
        if (ci_app_running(paths[n - 1])) {
            return true;
        }
    }

    return false;
}

void ci_model_move(void) {
    char text[sizeof(gMessage)], why[256];
    char folder[1024];
    int  done = 0, failed = 0;

    text[0] = '\0';

    for (int i = 0; i < gMoveCount; i++) {
        const char * name = gRows[gMove[i]].item.name;

        if (app_is_running(name)) {
            snprintf(why, sizeof(why), "it is running. Quit it, then try again");
        } else if (synthlib_folder_move(name, why, sizeof(why))) {
            done++;
            continue;
        }

        if (failed++ == 0) {
            snprintf(text, sizeof(text), "%s stays where it was: %s.", name, why);
        }
    }

    if ((synthlib_folder_state(SELF) == eFolderToMove) && synthlib_folder_move(SELF, why, sizeof(why))) {
        prefs_init(SELF);                // its own, read from there now
    }

    if (failed == 0) {
        snprintf(text, sizeof(text), "Moved. The files of %d are in %s now.", done, synthlib_folder_shared(folder, sizeof(folder)));
    } else if ((done > 0) || (failed > 1)) {
        size_t n = strlen(text);

        snprintf(text + n, sizeof(text) - n, " %d moved, %d not.", done, failed);
    }
    say(failed > 0, text);
    find_moves();
}

static void finish_check(void) {
    char text[320];
    int  updates;

    if (!gRemembered && (gFailed == 0)) {
        snprintf(text, sizeof(text), "%ld", (long)time(NULL));
        cache_set_string("checked", text);
    }
    gStep   = eStepIdle;
    ci_catalogue_order_as(&gCatalogue, &gWritten);
    make_rows();
    find_moves();
    updates = ci_model_updates();

    if (gFailed > 0) {
        snprintf(text, sizeof(text), "%s could not be checked: %s", (gFailed >= gCatalogue.sourceCount) ? "GitHub" : "Some releases", gFailure);
        say(true, text);
    } else if (updates > 0) {
        snprintf(text, sizeof(text), "%d to update.", updates);
        say(false, text);
    } else {
        say(false, "Nothing to update.");
    }
}

static void answer_later(void) {
    pthread_mutex_lock(&gLock);
    gAnswered = true;
    pthread_mutex_unlock(&gLock);
}

static void ask_for_source(void) {
    char repo[128];
    bool self = (gSource >= gCatalogue.sourceCount);

    gStep = self ? eStepSelf : eStepReleases;

    if (gRemembered) {
        answer_later();
        return;
    }
    snprintf(repo, sizeof(repo), CI_OWNER "/%s", self ? SELF : gCatalogue.sources[gSource].repo);
    synthlib_update_fetch(repo, gUserAgent, releases_done);
}

static void fetch_repo_file(tStep step, const char * repo, const char * at, const char * file) {
    char url[256];

    gStep = step;
    snprintf(url, sizeof(url), RAW "%s/%s/%s", repo, at, file);
    ci_fetch_text(url, gUserAgent, text_done);
}

// notes §4 - every public repository is asked for an installer.txt
static void scan_repo(void) {
    if (gRepo < gRepoCount) {
        fetch_repo_file(eStepScanRepo, gRepos[gRepo], "HEAD", OWN_FILE);
    } else {
        gSource = 0;
        ask_for_source();
    }
}

static void take_repos(void) {
    char text[MAX_REPOS * 48] = "";

    gRepo      = 0;
    gRepoCount = (gText != NULL) ? ci_public_repos(gText, CI_OWNER, gRepos, MAX_REPOS) : 0;

    for (int i = 0; i < gRepoCount; i++) {
        size_t used = strlen(text);

        snprintf(text + used, sizeof(text) - used, "%s|", gRepos[i]);
    }

    if (gRepoCount > 0) {
        cache_set_string("repositories", text);
        return;
    }
    // Remembered, or GitHub would not say
    snprintf(text, sizeof(text), "%s", cache_get_string("repositories", ""));

    for (char * at = text, * bar; (gRepoCount < MAX_REPOS) && ((bar = strchr(at, '|')) != NULL); at = bar + 1) {
        *bar = '\0';
        snprintf(gRepos[gRepoCount++], sizeof(gRepos[0]), "%s", at);
    }
}

void ci_model_start(bool ask) {
    if ((gStep != eStepIdle) || ci_model_busy()) {
        return;
    }
    snprintf(gUserAgent, sizeof(gUserAgent), SELF "/%s", CI_VERSION_STRING);
    long age = (long)time(NULL) - atol(cache_get_string("checked", "0"));

    gRemembered = !ask && (age >= 0) && (age < REMEMBER_FOR);
    gFailed     = 0;
    gStep       = eStepCatalogue;
    say(false, "Checking GitHub for releases...");
    ci_fetch_text(RAW SELF "/main/Resources/catalogue.txt", gUserAgent, text_done);
}

static void step(void) {
    if (gStep == eStepCatalogue) {
        if (((gText == NULL) || !ci_catalogue_parse(&gCatalogue, gText)) && !ci_catalogue_parse(&gCatalogue, ci_builtin_catalogue())) {
            gStep = eStepIdle;
            say(true, "The list of products could not be read.");
            return;
        }
        gWritten = gCatalogue;
        memset(gReleases, 0, sizeof(gReleases));
        gStep    = eStepScan;

        if (gRemembered) {
            free(gText);
            gText = NULL;
            answer_later();
        } else {
            ci_fetch_text(REPOS_URL, gUserAgent, text_done);
        }
        return;
    }

    if (gStep == eStepScan) {
        take_repos();
        scan_repo();
        return;
    }

    if (gStep == eStepScanRepo) {
        if (gText != NULL) {
            (void)ci_catalogue_take_repo(&gCatalogue, gRepos[gRepo], gText);
        }
        gRepo++;
        scan_repo();
        return;
    }

    if (gStep == eStepSelf) {
        if (gRemembered || (gError[0] != '\0')) {
            (void)recall(SELF, &gSelf);
        } else {
            choose_release(&gSelf, SELF);
            remember(SELF, &gSelf);
        }
        finish_check();
        return;
    }
    tCiSource source = gCatalogue.sources[gSource];

    if (gStep == eStepReleases) {
        tSourceRelease * release = &gReleases[gSource];

        if (gRemembered) {
            (void)recall(source.repo, release);
        } else if (gError[0] != '\0') {
            gFailed++;
            snprintf(gFailure, sizeof(gFailure), "%s", gError);
            (void)recall(source.repo, release);
        } else {
            choose_release(release, source.repo);
            remember(source.repo, release);

            if (release->ok && ci_fetch_contents(release->url, release->bytes, gUserAgent, text_done)) {
                gStep = eStepContents;
                return;
            }
        }
    }

    if (gStep == eStepContents) {      // notes §7
        char key[64];

        snprintf(gReleases[gSource].holds, sizeof(gReleases[gSource].holds), "%s", (gText != NULL) ? gText : "");
        snprintf(key, sizeof(key), "%s holds", source.repo);
        cache_set_string(key, gReleases[gSource].holds);
    }

    if ((gStep == eStepReleases) || (gStep == eStepContents)) {
        tSourceRelease * release = &gReleases[gSource];

        if (release->ok && source.ownFile) {      // as it was at the release, so nothing newer is offered
            fetch_repo_file(eStepOwnFile, source.repo, release->tag, OWN_FILE);
            return;
        }
    }

    if (gStep == eStepOwnFile) {
        if ((gText == NULL) || !ci_catalogue_take_repo(&gCatalogue, source.repo, gText)) {
            ci_catalogue_restore_repo(&gCatalogue, &gWritten, source.repo);
        }
        source = gCatalogue.sources[gSource];
    }

    if (gStep != eStepList) {
        if (gReleases[gSource].ok && (source.listFile[0] != '\0')) {
            fetch_repo_file(eStepList, source.repo, gReleases[gSource].tag, source.listFile);
            return;
        }
    } else if (gText != NULL) {
        (void)ci_catalogue_take_list(&gCatalogue, &source, gText);
    }
    gSource++;
    ask_for_source();
}

// ---- Jobs - notes §3 --------------------------------------------------------------------------------------------

static void job_done(bool ok, bool relaunchable, const char * message) {
    (void)relaunchable;
    pthread_mutex_lock(&gLock);
    gJobOk   = ok;
    snprintf(gJobMessage, sizeof(gJobMessage), "%s", message);
    gJobDone = true;
    pthread_mutex_unlock(&gLock);
}

static bool job_holds(const tJob * job, const tCiRow * row) {
    for (int f = 0; f < CI_FORMATS; f++) {
        char name[64];

        bundle_name(&row->item, f, name);

        for (int i = 0; i < job->count; i++) {
            if (strcmp(job->bundles[i], name) == 0) {
                return true;
            }
        }
    }

    return false;
}

static void mark_busy(void) {
    for (int r = 0; r < gRowCount; r++) {
        gRows[r].busy = eCiIdle;

        for (int j = gJobCount - 1; j >= 0; j--) {
            if (job_holds(&gJobs[j], &gRows[r])) {
                gRows[r].busy = ((j == 0) && gJobRunning) ? eCiWorking : eCiWaiting;
            }
        }
    }
}

static void end_job(void) {
    gJobCount--;
    memmove(&gJobs[0], &gJobs[1], (size_t)gJobCount * sizeof(gJobs[0]));
    gJobRunning = false;
    mark_busy();
}

// An application cannot be swapped under itself
static bool stopped_by_running(const tJob * job) {
    static char paths[4][SYNTHLIB_INSTALL_PATH];

    for (int i = 0; i < job->count; i++) {
        int copies = synthlib_update_installed(job->bundles[i], paths, 4);

        for (int k = 0; k < copies; k++) {
            if (ci_app_running(paths[k])) {
                char text[256];

                snprintf(text, sizeof(text), "%s is running. Quit it, then try again.", job->bundles[i]);
                say(true, text);
                return true;
            }
        }
    }

    return false;
}

static void run_next_job(void) {
    static const char * names[SYNTHLIB_INSTALL_MAX];
    char                text[256];

    if (gJobRunning || (gJobCount == 0)) {
        return;
    }
    tJob *              job = &gJobs[0];

    if (stopped_by_running(job)) {
        end_job();
        return;
    }

    for (int i = 0; i < job->count; i++) {
        names[i] = job->bundles[i];
    }

    gJobRunning = true;
    snprintf(text, sizeof(text), "%s %s...", job->remove ? "Removing" : "Installing", job->label);
    say(false, text);
    mark_busy();

    if (job->remove) {
        synthlib_update_remove_bundles(names, job->count, job_done);
    } else {
        char             repo[128];

        if (job->again) {
            ci_clear_cache();
        }
        snprintf(repo, sizeof(repo), CI_OWNER "/%s", gCatalogue.sources[job->source].repo);

        tSynthLibInstall what = {
            .repo      = repo,       .assetUrl = gReleases[job->source].url, .sha256  = gReleases[job->source].sha256,
            .userAgent = gUserAgent, .keepIn   = ci_cache_folder(),          .bundles = names,                        .count= job->count
        };

        synthlib_update_install_bundles(&what, job_done);
    }
}

// One install job for each release, so that it is fetched and opened once
static tJob * job_for(int source, bool remove) {
    for (int i = gJobRunning ? 1 : 0; (i < gJobCount) && !remove; i++) {
        if ((gJobs[i].source == source) && !gJobs[i].remove) {
            return &gJobs[i];
        }
    }

    if (gJobCount >= MAX_JOBS) {
        return NULL;
    }
    tJob * job = &gJobs[gJobCount++];

    memset(job, 0, sizeof(*job));
    job->source = source;
    job->remove = remove;
    return job;
}

// notes §3
static bool wanted(const tCiRow * row, int format, bool remove) {
    if (remove) {
        return row->has[format];
    }
    return !in_formats(&row->item) || row->has[format] || ci_model_format(format);
}

static void add_to_job(int r, bool remove) {
    tCiRow * row    = &gRows[r];
    int      source = source_index(row->item.repo);
    bool     take[2];

    if ((source < 0) || (row->busy != eCiIdle) || (gStep != eStepIdle) || (!remove && !gReleases[source].ok)) {
        return;
    }
    take[0]     = wanted(row, 0, remove);
    take[1]     = (CI_FORMATS > 1) && in_formats(&row->item) && wanted(row, 1, remove);

    if (!take[0] && !take[1]) {
        say(true, "Switch on VST3 or Audio Unit first.");
        return;
    }
    tJob *   job    = job_for(source, remove);

    if (job == NULL) {
        return;
    }
    job->again |= !remove && (row->state == eCiCurrent);

    for (int f = 0; f < 2; f++) {
        if (take[f] && (job->count < SYNTHLIB_INSTALL_MAX)) {
            bundle_name(&row->item, f, job->bundles[job->count++]);
        }
    }

    if (job->label[0] == '\0') {
        snprintf(job->label, sizeof(job->label), "%s", row->item.name);
    } else if (strstr(job->label, " and others") == NULL) {
        strncat(job->label, " and others", sizeof(job->label) - strlen(job->label) - 1);
    }
    mark_busy();
}

void ci_model_install(int row) {
    add_to_job(row, false);
}

void ci_model_remove(int row) {
    add_to_job(row, true);
}

int ci_model_updates(void) {
    int n = 0;

    for (int i = 0; i < gRowCount; i++) {
        n += (gRows[i].state == eCiUpdate) ? 1 : 0;
    }

    return n;
}

void ci_model_update_all(void) {
    for (int i = 0; i < gRowCount; i++) {
        if (gRows[i].state == eCiUpdate) {
            add_to_job(i, false);
        }
    }
}

const char * ci_model_newer_self(void) {
    tSynthLibVersion latest = {0}, own = {0};

    if (!gSelf.ok || !synthlib_version_parse(gSelf.version, &latest) || !synthlib_version_parse(CI_VERSION_STRING, &own)) {
        return "";
    }

    if (synthlib_version_compare(&own, &latest) >= 0) {
        return "";
    }
    return gSelf.version;
}

// What "Install all" takes: not a script when there is no Live to put it in
static bool is_missing(const tCiRow * row) {
    char name[64];

    bundle_name(&row->item, 0, name);
    return (row->state == eCiNotInstalled) && (!row->item.script || synthlib_update_has_place(name));
}

int ci_model_missing(void) {
    int n = 0;

    for (int i = 0; i < gRowCount; i++) {
        n += is_missing(&gRows[i]) ? 1 : 0;
    }

    return n;
}

void ci_model_install_missing(void) {
    for (int i = 0; i < gRowCount; i++) {
        if (is_missing(&gRows[i])) {
            add_to_job(i, false);
        }
    }
}

// ---- The rest ---------------------------------------------------------------------------------------------------

void ci_model_tick(void) {
    bool answered, jobDone;

    pthread_mutex_lock(&gLock);
    answered  = gAnswered;
    jobDone   = gJobDone;
    gAnswered = false;
    gJobDone  = false;
    pthread_mutex_unlock(&gLock);

    if (answered) {      // the next request goes out from here, so nothing else writes what came back
        step();
    }

    if (jobDone) {
        if (gJobOk && !gJobs[0].remove) {                   // SynthLib's names every file
            const char * first = gJobs[0].bundles[0];
            const char * more  = strchr(gJobMessage, '\n'); // a step left to the user: SynthLib's synthlibUpdate.md §12
            char         text[sizeof(gMessage)];

            snprintf(text, sizeof(text), "Installed %s.%s%s", gJobs[0].label,
                     (strstr(first, CI_APP) != NULL) ? ""
                     : (strstr(first, SYNTHLIB_LIVE_SCRIPT) != NULL) ? " Restart Live. The first time, choose it as a Control Surface in Live's settings."
                     : " Restart your DAW, or rescan its plug-ins, to use what is new.",
                     (more != NULL) ? " See Help." : "");
            say(false, text);

            if (more != NULL) {
                synthlib_update_native_dialog("One more step", more + 1, "OK", NULL, NULL, NULL);
            }
        } else {
            say(!gJobOk, gJobMessage);
        }
        end_job();

        for (int i = 0; i < gRowCount; i++) {
            look_at(&gRows[i]);
        }

        find_moves();
    }
    run_next_job();
}

bool ci_model_checking(void) {
    return gStep != eStepIdle;
}

bool ci_model_busy(void) {
    return gJobCount > 0;
}

int ci_model_rows(void) {
    return gRowCount;
}

const tCiRow * ci_model_row(int row) {
    return &gRows[row];
}

int ci_model_products(void) {
    return gProductCount;
}

const tCiProduct * ci_model_product(int product) {
    return &gProducts[product];
}

bool ci_model_format(int format) {
    if (CI_FORMATS == 1) {
        return format == 0;
    }

    for (int f = 0; (f < CI_FORMATS) && !gPrefsRead; f++) {
        gFormat[f] = prefs_get_int(kPrefs[f], 1) != 0;
    }

    gPrefsRead = true;
    return gFormat[format];
}

void ci_model_set_format(int format, bool on) {
    (void)ci_model_format(format);
    gFormat[format] = on;
    prefs_set_int(kPrefs[format], on ? 1 : 0);
}

bool ci_model_missing_format(int row) {
    const tCiRow * r = &gRows[row];

    return in_formats(&r->item) && (r->latest[0] != '\0') && (r->state != eCiNotInstalled) && ((!r->has[0] && ci_model_format(0)) || (!r->has[1] && ci_model_format(1)));
}

const char * ci_model_message(bool * bad) {
    *bad = gBad;
    return gMessage;
}

double ci_model_progress(void) {
    return gJobRunning ? synthlib_update_progress() : -1.0;
}
