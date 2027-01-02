/*
 * ChrisPurushaInstaller - the window.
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

// Notes: Docs/code-notes/ciDraw.md

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ciDraw.h"
#include "ciModel.h"
#include "ciPlatform.h"

#include "inputState.h"
#include "prefs.h"
#include "synthlibDefs.h"
#include "synthlibFolder.h"
#include "synthlibSimpleWindow.h"
#include "synthlibUpdate.h"
#include "tooltip.h"
#include "utilsGraphics.h"

#define MARGIN         (20.0)
#define LIST_TOP       (112.0)
#define LIST_BOTTOM    (CI_CANVAS_H - 48.0)
#define LIST_W         (CI_CANVAS_W - (2.0 * MARGIN) - 16.0)
#define ROW_H          (54.0)
#define PART_X         (MARGIN + 446.0)
#define VERSION_X      (MARGIN + 500.0)
#define VERSION_W      (150.0)
#define BUTTON_W       (70.0)

typedef enum {
    eHitCheck = 0,
    eHitUpdateAll,
    eHitSelf,
    eHitVst3,
    eHitAudioUnit,
    eHitMissing,
    eHitInstall,
    eHitRemove,
    eHitHelp,
    eHitTips,
    eHitMove,
} tHitKind;

static tSimpleWindow gWindow;          // notes §1
static bool          gFontReady;
static tCoord        gMouse;
static int           gAsked = -1;      // the row a question is about

static void mouse_coord(tCoord * coord) {
    if (coord != NULL) {
        *coord = gMouse;
    }
}

void ci_draw_init(void) {
    render_backend_init();
    simple_window_init(&gWindow, &(tSimpleList){.x = MARGIN, .w = LIST_W, .top = LIST_TOP, .bottom = LIST_BOTTOM}, 1);
    gFontReady = simple_window_set_up(mouse_coord);
    tooltip_turn(prefs_get_int("tooltips", 1) != 0);
}

void ci_draw_turn_tooltips(void) {
    tooltip_turn(!tooltip_on());
    prefs_set_int("tooltips", tooltip_on() ? 1 : 0);
}

bool ci_draw_key(void * user, int glfwKey, unsigned int codepoint, bool isRepeat) {
    (void)user;
    (void)glfwKey;

    if (isRepeat || cmd_modifier_held() || ctrl_modifier_held() || !tooltip_key(codepoint)) {
        return false;
    }
    prefs_set_int("tooltips", tooltip_on() ? 1 : 0);
    return true;
}

// ---- Tooltips: notes §3 -----------------------------------------------------------------------------------------

static double seconds_now(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec * 1e-9);
}

// Of something in the list: only the part of it that shows
static void list_tip(tRectangle area, const char * text) {
    double top    = fmax(area.coord.y, LIST_TOP);
    double bottom = fmin(area.coord.y + area.size.h, LIST_BOTTOM);

    if (bottom > top) {
        tooltip_at((tRectangle){{area.coord.x, top}, {area.size.w, bottom - top}}, text);
    }
}

static const char * version_help(const tCiRow * row) {
    if (row->busy != eCiIdle) {
        return "Waiting, or working\nIt is being downloaded, checked and put in place, or removed. One at a time: the rest wait their turn.";
    }

    switch (row->state) {
        case eCiNotInstalled:
            return "Newest release\nThe version that Install would fetch. It is not on this computer yet.";

        case eCiUpdate:
            return "Update to be had\nThe version installed here, and the newer one that Update would put in its place.";

        case eCiOwnBuild:
            return "Another build\nThe copy here is not a numbered release, so it may be newer or older. Update All leaves it alone.";

        default:
            return "Installed\nThe version here, which is the newest there is, and for a plug-in the formats it is in.";
    }
}

static const char * install_help(const tCiRow * row, int index) {
    if (row->state == eCiNotInstalled) {
        return "Install\nDownloads the newest release, checks it, and puts it where it belongs.";
    }

    if (row->state == eCiUpdate) {
        return "Update\nPuts the newest release in place of the older copy. Its settings and your own presets stay.";
    }

    if (row->state == eCiOwnBuild) {
        return "Replace\nPuts the newest release in place of this copy, which is not a numbered one. It asks first.";
    }

    if (ci_model_missing_format(index)) {
        return "Add\nInstalls the format that is chosen at the top but is not here yet.";
    }
    return "Reinstall\nDownloads this release again and puts it in place of the copy here, if something has gone wrong with it.";
}

static const char * hit_help(const tSimpleHit * hit) {
    switch ((tHitKind)hit->kind) {
        case eHitCheck:     return "Check Again\nLooks at the releases on GitHub now, to see whether there is anything newer.";

        case eHitUpdateAll: return "Update all\nUpdates everything that has a newer release. A copy marked Another build is left alone.";

        case eHitSelf:      return "Update Installer\nThere is a newer version of this installer. It asks before it changes anything.";

        case eHitVst3:      return "VST3\nWhether plug-ins are installed in this format, which most DAWs can use. Green is on.";

        case eHitAudioUnit: return "Audio Unit\nWhether plug-ins are installed in this format, which Logic and GarageBand need. Green is on.";

        case eHitMissing:   return "Install all\nInstalls everything in the list that is not here yet.";

        case eHitInstall:   return install_help(ci_model_row(hit->row), hit->row);

        case eHitRemove:    return "Remove\nMoves it to " CI_BIN ". Its settings and your own presets stay where they are. It asks first.";

        case eHitHelp:      return "Help\nSays how it all works, at more length.";

        case eHitMove:      return "Move files\nSettings, presets and sounds are in their older, hidden place. This moves them to one shared folder that is easy to find. It asks first.";

        case eHitTips:      return "Tooltips\nWhether these words appear when the pointer rests on something. The ? key turns them on and off too.";
    }
    return NULL;
}

// What can be pressed, over the read-outs, which said theirs as they were drawn
static void draw_tip(void) {
    const tSimpleHit * hit  = simple_window_hit(&gWindow, gMouse.x, gMouse.y);
    const char *       help = (hit != NULL) ? hit_help(hit) : NULL;

    if ((help != NULL) && (hit->list >= 0)) {
        list_tip(hit->where, help);
    } else if (help != NULL) {
        tooltip_at(hit->where, help);
    }
    tooltip_draw(CI_CANVAS_W, CI_CANVAS_H, 0.0);
}

// ---- Drawing ----------------------------------------------------------------------------------------------------

static void draw_version(const tCiRow * row, double y) {
    char line[160];

    if (row->busy != eCiIdle) {
        simple_text(VERSION_X, y, 12.0, VERSION_W, gSimpleAmber, (row->busy == eCiWorking) ? "Working..." : "Waiting");
        return;
    }

    switch (row->state) {
        case eCiNotInstalled:
            simple_text(VERSION_X, y, 12.0, VERSION_W, gSimpleSoft, row->latest);
            break;

        case eCiUpdate:
            snprintf(line, sizeof(line), "%s, new: %s", row->installed, row->latest);
            simple_text(VERSION_X, y, 12.0, VERSION_W, gSimpleAmber, line);
            break;

        case eCiOwnBuild:
            simple_text(VERSION_X, y, 12.0, VERSION_W, gSimpleSoft, "Another build");
            break;

        default:
            snprintf(line, sizeof(line), "%s%s", row->installed, (row->item.app || row->item.script || (CI_FORMATS == 1)) ? "" : (row->has[0] && row->has[1]) ? "  VST3 + AU" : row->has[0] ? "  VST3" : "  AU");
            simple_text(VERSION_X, y, 12.0, VERSION_W, gSimpleGreen, line);
            break;
    }
}

// The application's or the plug-in's line of a product's row - notes §2
static void draw_part(int index, const char * label, double y) {
    const tCiRow * row     = ci_model_row(index);
    double         right   = MARGIN + LIST_W - 10.0;
    const char *   install = "Reinstall";
    tRgb           colour  = gSimpleButtonGrey;

    simple_text(PART_X, y + 2.0, 12.0, VERSION_X - PART_X - 6.0, gSimpleWhite, label);
    draw_version(row, y + 2.0);
    list_tip((tRectangle){{VERSION_X, y}, {VERSION_W, 18.0}}, version_help(row));

    if ((row->busy != eCiIdle) || ci_model_checking()) {
        return;
    }

    if (row->state != eCiNotInstalled) {
        simple_button(&gWindow, eHitRemove, index, right - BUTTON_W, y, BUTTON_W - 6.0, gSimpleButtonRed, "Remove");
    }

    if (row->latest[0] == '\0') {
        return;
    }

    if (row->state == eCiNotInstalled) {
        install = "Install";
        colour  = gSimpleButtonGreen;
    } else if (row->state == eCiUpdate) {
        install = "Update";
        colour  = gSimpleButtonAmber;
    } else if (row->state == eCiOwnBuild) {
        install = "Replace";
    } else if (ci_model_missing_format(index)) {
        install = row->has[0] ? "Add AU" : "Add VST3";
        colour  = gSimpleButtonGreen;
    }
    simple_button(&gWindow, eHitInstall, index, right - (2.0 * BUTTON_W), y, BUTTON_W - 6.0, colour, install);
}

static void draw_product(const tCiProduct * product, double y) {
    const tCiItem * app  = (product->app >= 0) ? &ci_model_row(product->app)->item : NULL;
    const tCiItem * item = (product->plugin >= 0) ? &ci_model_row(product->plugin)->item : app;
    size_t          n    = strlen(item->name);
    double          at   = y + ((product->app >= 0) && (product->plugin >= 0) ? 5.0 : 16.0);

    render_panel_shaded(mainArea, (tRectangle){{MARGIN, y}, {LIST_W, ROW_H - 4.0}}, gSimpleRow);
    simple_text(MARGIN + 12.0, y + 9.0, 15.0, 400.0, gSimpleWhite, item->name);
    simple_text(MARGIN + 12.0, y + 29.0, 11.0, 426.0, gSimpleSoft, item->what);

    if (app != NULL) {
        draw_part(product->app, (app->name[n] == ' ') ? &app->name[n + 1] : "App", at);
        at += 22.0;
    }

    if (product->plugin >= 0) {
        draw_part(product->plugin, item->script ? "Script" : "Plug-in", at);
    }
}

static void draw_list(void) {
    double first = simple_list_begin(&gWindow, 0);
    double y     = first;

    for (int i = 0; i < ci_model_products(); i++) {
        if (simple_list_shows(&gWindow, y, ROW_H)) {
            draw_product(ci_model_product(i), y);
        }
        y += ROW_H;
    }

    simple_list_end(&gWindow, y - first);
}

static void draw_formats(void) {
    simple_text(MARGIN, 74.0, 12.0, 120.0, gSimpleSoft, "Install plug-ins as");
    simple_button(&gWindow, eHitVst3, 0, 138.0, 71.0, 60.0, ci_model_format(0) ? gSimpleButtonGreen : gSimpleButtonGrey, "VST3");
    simple_button(&gWindow, eHitAudioUnit, 0, 208.0, 71.0, 80.0, ci_model_format(1) ? gSimpleButtonGreen : gSimpleButtonGrey, "Audio Unit");
}

static void draw_header(void) {
    char label[64];
    int  updates = ci_model_updates();
    int  missing = ci_model_missing();
    bool idle    = !ci_model_checking() && !ci_model_busy();

    simple_text(MARGIN, 18.0, 22.0, 500.0, gSimpleWhite, "Chris Purusha's plug-ins and applications");

    if (idle && (ci_model_newer_self()[0] != '\0')) {
        snprintf(label, sizeof(label), "Update Installer to %s", ci_model_newer_self());
        simple_button(&gWindow, eHitSelf, 0, CI_CANVAS_W - MARGIN - 200.0, 22.0, 190.0, gSimpleButtonAmber, label);
    }

    if (CI_FORMATS > 1) {
        draw_formats();
    }
#if defined (CI_HELP)
    simple_button(&gWindow, eHitHelp, 0, MARGIN, 71.0, 60.0, gSimpleButtonGrey, "Help");
    simple_button(&gWindow, eHitTips, 0, MARGIN + 70.0, 71.0, 100.0, gSimpleButtonGrey, tooltip_on() ? "Tooltips: On" : "Tooltips: Off");
#endif

    if (idle) {
        simple_button(&gWindow, eHitCheck, 0, CI_CANVAS_W - MARGIN - 110.0, 71.0, 100.0, gSimpleButtonGrey, "Check Again");
    }

    if (idle && (updates > 0)) {
        snprintf(label, sizeof(label), "Update all %d", updates);
        simple_button(&gWindow, eHitUpdateAll, 0, CI_CANVAS_W - MARGIN - 230.0, 71.0, 110.0, gSimpleButtonAmber, label);
    }

    if (idle && (missing > 1)) {
        snprintf(label, sizeof(label), "Install all %d", missing);
        simple_button(&gWindow, eHitMissing, 0, CI_CANVAS_W - MARGIN - 350.0, 71.0, 110.0, gSimpleButtonGrey, label);
    }

    if (idle && (ci_model_to_move() > 0)) {
        snprintf(label, sizeof(label), "Move files of %d", ci_model_to_move());
        simple_button(&gWindow, eHitMove, 0, CI_CANVAS_W - MARGIN - 490.0, 71.0, 130.0, gSimpleButtonAmber, label);
    }
}

static void move_answered(int choice) {
    if (choice == 0) {
        ci_model_move();
    }
}

static void ask_to_move(void) {
    char message[1400], folder[1024];

    snprintf(message, sizeof(message), "Settings, presets and sounds are kept in one folder that is easy to find now:\n\n%s\n\n"
             "Close your DAW first, and these applications. This moves the files of %s there. Nothing is lost or overwritten, and nothing stays in the old place.",
             synthlib_folder_shared(folder, sizeof(folder)), ci_model_move_names());
    synthlib_update_native_dialog("Move your files?", message, "Move", "Not Now", NULL, move_answered);
}

static void draw_footer(void) {
    bool         bad      = false;
    const char * message  = ci_model_message(&bad);
    double       progress = ci_model_progress();
    double       y        = LIST_BOTTOM + 16.0;
    double       room     = CI_CANVAS_W - (2.0 * MARGIN);

    if (progress >= 0.0) {
        tRectangle bar = {{CI_CANVAS_W - MARGIN - 200.0, y + 1.0}, {200.0, 12.0}};

        set_rgb_colour((tRgb){0.16, 0.16, 0.18});
        render_rectangle(mainArea, bar);
        set_rgb_colour(gSimpleGreen);
        render_rectangle(mainArea, (tRectangle){bar.coord, {bar.size.w * fmin(progress, 1.0), bar.size.h}});
        room -= 220.0;
    }
    simple_text(MARGIN, y, 12.0, room, bad ? gSimpleAmber : gSimpleWhite, message);
}

void ci_draw_frame(void * user, int pixelWidth, int pixelHeight) {
    (void)user;

    if (!simple_window_begin(&gWindow, pixelWidth, pixelHeight, CI_CANVAS_W)) {
        return;
    }

    if (gFontReady) {
        tooltip_begin((gMouse.x >= 0.0) && (gMouse.x < CI_CANVAS_W) && (gMouse.y >= 0.0) && (gMouse.y < CI_CANVAS_H), gMouse, seconds_now());
        draw_header();
        draw_list();
        draw_footer();
        draw_tip();
    }
    simple_window_end();
}

// ---- The pointer ------------------------------------------------------------------------------------------------

static void remove_answered(int choice) {
    if ((choice == 0) && (gAsked >= 0) && (gAsked < ci_model_rows())) {
        ci_model_remove(gAsked);
    }
    gAsked = -1;
}

static void replace_answered(int choice) {
    if ((choice == 0) && (gAsked >= 0) && (gAsked < ci_model_rows())) {
        ci_model_install(gAsked);
    }
    gAsked = -1;
}

static void press_row(tHitKind kind, int index) {
    const tCiRow * row = ci_model_row(index);
    char           title[128], message[400];

    if ((kind == eHitInstall) && (row->state != eCiOwnBuild)) {
        ci_model_install(index);
        return;
    }

    if (gAsked >= 0) {
        return;
    }
    gAsked = index;

    if (kind == eHitRemove) {
        snprintf(title, sizeof(title), "Remove %s?", row->item.name);
        snprintf(message, sizeof(message), "%s moves to " CI_BIN ". Its settings and your own presets stay where they are.",
                 row->item.app ? "The application" : row->item.script ? "The script" : "The plug-in");
        synthlib_update_native_dialog(title, message, "Remove", "Cancel", NULL, remove_answered);
    } else {
        snprintf(title, sizeof(title), "Replace %s?", row->item.name);
        snprintf(message, sizeof(message), "The copy installed here is not a numbered release, so it may be newer or older than %s. "
                 "Replacing it installs %s.", row->latest, row->latest);
        synthlib_update_native_dialog(title, message, "Replace", "Cancel", NULL, replace_answered);
    }
}

static void press_hit(const tSimpleHit * hit) {
    switch ((tHitKind)hit->kind) {
        case eHitCheck:
            ci_model_start(true);
            break;

        case eHitUpdateAll:
            ci_model_update_all();
            break;

        case eHitVst3:
        case eHitAudioUnit:
        {
            int format = (hit->kind == eHitVst3) ? 0 : 1;

            ci_model_set_format(format, !ci_model_format(format));
            break;
        }

        case eHitSelf:
            synthlib_update_check_now();
            break;

        case eHitMissing:
            ci_model_install_missing();
            break;

        case eHitMove:
            ask_to_move();
            break;

        case eHitHelp:
#if defined (CI_HELP)
            ci_show_help();
#endif
            break;

        case eHitTips:
            ci_draw_turn_tooltips();
            break;

        default:
            press_row((tHitKind)hit->kind, hit->row);
            break;
    }
}

bool ci_draw_press(void * user, double x, double y) {
    (void)user;
    tooltip_pressed(true);      // gone until the pointer moves off; a release is only told of after a drag
    tooltip_pressed(false);

    if (simple_window_press_bar(&gWindow, x, y)) {
        return true;
    }
    const tSimpleHit * hit = simple_window_hit(&gWindow, x, y);

    if (hit != NULL) {
        tSimpleHit pressed = *hit;

        press_hit(&pressed);
    }
    return false;
}

bool ci_draw_keeps_pointer(void * user) {
    (void)user;
    return gWindow.dragging >= 0;
}

void ci_draw_drag_to(void * user, double x, double y) {
    (void)user;
    (void)x;
    simple_window_drag_bar(&gWindow, y);
}

void ci_draw_release(void * user, double x, double y) {
    (void)user;
    (void)x;
    (void)y;
    gWindow.dragging = -1;
}

void ci_draw_pointer(double x, double y) {
    gMouse = (tCoord){
        x, y
    };
}

void ci_draw_scroll(void * user, double x, double y, double dy) {
    (void)user;
    simple_window_scroll(&gWindow, x, y, dy * CI_WHEEL);
}
