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
//   ciTest <command>...     list, products, self, install:<name>[.app], remove:<name>[.app], updateall, vst3:0|1, au:0|1

#import <Foundation/Foundation.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"

static void run_until_idle(void) {
    double       shown   = -1.0;

    do {
        ci_model_tick();
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];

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
    bool   app = (n > 4) && (strcmp(name + n - 4, ".app") == 0);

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
    const char * fake  = getenv("CI_FAKE");
    NSArray *    parts = [@(url) componentsSeparatedByString:@"/"];
    NSString *   text  = nil;

    if ((fake != NULL) && ([parts count] == 7)) {
        text = [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/%@.%@", fake, parts[4], parts[6]] encoding:NSUTF8StringEncoding error:nil];
    }

    if (text != nil) {
        done([text UTF8String]);
    } else {
        ci_fetch_text(url, userAgent, done);
    }
}

int main(int argc, char ** argv) {
    static const char *const kStates[] = {"-", "current", "update", "own build"};

    @autoreleasepool {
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

                    printf("  %-20s %s latest %-14s installed %-22s %-9s %d%d\n", r->item.name, r->item.app ? "app   " : "plugin", r->latest,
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
    }
    return 0;
}
