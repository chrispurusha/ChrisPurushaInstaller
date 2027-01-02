/*
 * ChrisPurushaInstaller - an offline drive of the model, under a test folder.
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

// ./do-test runs it with SYNTHLIB_UPDATE_ROOT set, so nothing outside that folder is touched. Docs/code-notes/ciTest.md
//
//   ciTest <command>...     list, products, self, install:<name>[<.app or .exe>], remove:<name>[<.app or .exe>], updateall, moves, move, vst3:0|1, au:0|1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"

static void run_until_idle(void) {
    double       shown   = -1.0;

    do {
        ci_model_tick();
        usleep(20000);

        if (ci_model_progress() > shown) {
            shown = ci_model_progress();
        }
    } while (ci_model_checking() || ci_model_busy());

    bool         bad     = false;
    const char * message = ci_model_message(&bad);

    printf("%s %s (progress seen to %.2f)\n", bad ? "BAD" : "OK ", message, shown);
}

static int find(const char * name) {
    size_t n   = strlen(name);
    bool   app = (n > 4) && (strcmp(name + n - 4, CI_APP) == 0);

    for (int i = 0; i < ci_model_rows(); i++) {
        const tCiItem * item = &ci_model_row(i)->item;

        if ((item->app == app) && (strlen(item->name) == (app ? n - 4 : n)) && (strncmp(item->name, name, strlen(item->name)) == 0)) {
            return i;
        }
    }

    printf("no such item: %s\n", name);
    exit(1);
}

// A file CI_FAKE/<repository>.<file> stands for that file in that repository; anything else is really fetched
void ci_test_fetch_text(const char * url, const char * userAgent, void (*done)(const char * text)) {
    const char * fake = getenv("CI_FAKE");
    char         repo[64], file[64], path[1024], text[8192];
    FILE *       in   = NULL;

    if ((fake != NULL) && (sscanf(url, "https://raw.githubusercontent.com/%*[^/]/%63[^/]/%*[^/]/%63[^/]", repo, file) == 2)) {
        snprintf(path, sizeof(path), "%s/%s.%s", fake, repo, file);
        in = fopen(path, "rb");
    }

    if (in == NULL) {
        ci_fetch_text(url, userAgent, done);
        return;
    }
    text[fread(text, 1, sizeof(text) - 1, in)] = '\0';
    fclose(in);
    done(text);
}

int main(int argc, char ** argv) {
    static const char *const kStates[] = {"-", "current", "update", "own build"};

    if (getenv("SYNTHLIB_UPDATE_ROOT") == NULL) {
        printf("SYNTHLIB_UPDATE_ROOT is not set\n");
        return 2;
    }
    prefs_init("ChrisPurushaInstallerTest");
    ci_model_start(getenv("CI_ASK") != NULL);
    run_until_idle();

    for (int a = 1; a < argc; a++) {
        const char * arg = argv[a];

        if (strcmp(arg, "list") == 0) {
            for (int i = 0; i < ci_model_rows(); i++) {
                const tCiRow * r = ci_model_row(i);

                printf("  %-20s %s latest %-14s installed %-22s %-9s %d%d\n", r->item.name, r->item.app ? "app   " : r->item.script ? "script" : "plugin", r->latest,
                       r->installed, kStates[r->state], r->has[0], r->has[1]);
            }

            continue;
        }

        if (strcmp(arg, "self") == 0) {
            printf("  installer: %s\n", ci_model_newer_self());
            continue;
        }

        if (strcmp(arg, "products") == 0) {
            for (int i = 0; i < ci_model_products(); i++) {
                const tCiProduct * p = ci_model_product(i);

                printf("  app: %-20s plug-in: %s\n", (p->app >= 0) ? ci_model_row(p->app)->item.name : "-",
                       (p->plugin >= 0) ? ci_model_row(p->plugin)->item.name : "-");
            }

            continue;
        }

        if (strcmp(arg, "moves") == 0) {
            printf("  %d to move: %s\n", ci_model_to_move(), ci_model_move_names());
            continue;
        }

        if (strcmp(arg, "move") == 0) {
            bool bad = false;

            ci_model_move();
            printf("  %s\n", ci_model_message(&bad));
            continue;
        }

        if (strncmp(arg, "vst3:", 5) == 0) {
            ci_model_set_format(0, arg[5] == '1');
            continue;
        }

        if (strncmp(arg, "au:", 3) == 0) {
            ci_model_set_format(1, arg[3] == '1');
            continue;
        }

        if (strncmp(arg, "install:", 8) == 0) {
            ci_model_install(find(arg + 8));
        } else if (strncmp(arg, "remove:", 7) == 0) {
            ci_model_remove(find(arg + 7));
        } else if (strcmp(arg, "updateall") == 0) {
            ci_model_update_all();
        } else {
            printf("unknown: %s\n", arg);
            return 2;
        }
        printf("%s: ", arg);
        run_until_idle();
    }

    return 0;
}
