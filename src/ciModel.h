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

#ifndef __CI_MODEL_H__
#define __CI_MODEL_H__

#include <stdbool.h>

#include "ciCatalogue.h"

typedef enum {
    eCiNotInstalled = 0,
    eCiCurrent,
    eCiUpdate,
    eCiOwnBuild,         // installed, but not a release: notes §2
} tCiState;

typedef enum {
    eCiIdle = 0,
    eCiWaiting,
    eCiWorking,
} tCiBusy;

typedef struct {
    tCiItem  item;
    char     latest[64];        // the release's version, "1.1.1"; "" when there is none to be had
    char     installed[64];     // "" when it is not installed, or says nothing
    tCiState state;
    bool     has[2];            // app: [0]; plug-in: VST3, Audio Unit
    tCiBusy  busy;
} tCiRow;

// What the window shows on one line: rows, or -1. notes §5
typedef struct {
    int app;
    int plugin;
} tCiProduct;

// All on the main thread
void ci_model_start(bool ask);               // reads the catalogue and GitHub; ask: even if it did so minutes ago
void ci_model_tick(void);                    // often: takes in what came back
bool ci_model_checking(void);
int ci_model_rows(void);                     // what has a release
const tCiRow * ci_model_row(int row);
int ci_model_products(void);
const tCiProduct * ci_model_product(int product);
bool ci_model_format(int format);            // 0 VST3, 1 Audio Unit (never on Windows): installed when a plug-in is
void ci_model_set_format(int format, bool on);

bool ci_model_missing_format(int row);       // a plug-in installed without a format that is switched on
void ci_model_install(int row);              // downloads and installs, whatever is there already: notes §3
void ci_model_remove(int row);
int ci_model_updates(void);
void ci_model_update_all(void);
const char * ci_model_newer_self(void);     // this application's newer release, or "": notes §6
int ci_model_missing(void);
void ci_model_install_missing(void);

// The older place of settings and sounds, left for the shared one: notes §9
int ci_model_to_move(void);                  // how many products' files
const char * ci_model_move_names(void);      // "TiAlike, Z1Alike and G2Alike"
void ci_model_move(void);

bool ci_model_busy(void);
const char * ci_model_message(bool * bad);   // the last thing to say
double ci_model_progress(void);              // 0-1 of a download, below 0 when there is none

#endif // __CI_MODEL_H__
