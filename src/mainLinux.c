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

#include <X11/Xlib.h>
#include <X11/Xresource.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>

#include "ciDraw.h"
#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"
#include "synthlibGlobals.h"
#include "synthlibPanelView.h"
#include "synthlibUpdate.h"
#include "synthlibViewX11.h"

#define APP_NAME     "ChrisPurushaInstaller"
#define APP_REPO     CI_OWNER "/" APP_NAME
#define FRAME_MS     (33)
#define ICON_SIDE    (64)

static const char *const kHelp =
    "Each product has a line for its application and one for its plug-in, as far as it has them. Install puts the newest release on this computer, Update replaces an older one, and Remove moves it to the Trash.\n\n"
    "Reinstall downloads the release again and puts it in place of the copy that is there, if something has gone wrong with it.\n\n"
    "Plug-ins are VST3s and go in .vst3 in your home folder. Applications go in .local/opt there, and in the applications menu. Restart your DAW, or have it rescan its plug-ins, to see them.\n\n"
    "G2Alike needs one more step for its USB connection: copy the .rules file in .local/opt/G2Alike to /etc/udev/rules.d as the administrator. Its Read Me First.txt, in the same folder, has the command.\n\n"
    "Everything comes from Chris Purusha's own releases on GitHub, and is checked against the checksum published there before it is installed.\n\n"
    "\"Another build\" is a copy whose version is not a release's number. Update All leaves those alone.\n\n"
    APP_NAME " " SYNTHLIB_VERSION_STRING ". Free software under the GNU General Public License, version 3 or later.";

static const tSynthLibPanel gPanel = {
    .canvasWidth  = CI_CANVAS_W,
    .init         = ci_draw_init,
    .frame        = ci_draw_frame,
    .press        = ci_draw_press,
    .release      = ci_draw_release,
    .pointer      = ci_draw_pointer,
    .scroll       = ci_draw_scroll,
    .keepsPointer = ci_draw_keeps_pointer,
    .dragTo       = ci_draw_drag_to,
    .key          = ci_draw_key,
};

__asm__ (".section .rodata\n"
         ".balign 4\n"
         "ci_icon_pixels:\n"
         ".incbin \"" CI_ICON_FILE "\"\n"
         ".previous\n");

extern const unsigned       ci_icon_pixels[ICON_SIDE * ICON_SIDE] __attribute__((visibility("hidden"))); // ARGB

static Display *            gDisplay;
static Window               gWindow;
static Window               gHolder;     // the view's own: a window as wide as the view may be, in the middle of the other
static tSynthLibViewX11 *   gView;

void ci_show_help(void) {
    synthlib_update_native_dialog("How It Works", kHelp, "OK", NULL, NULL, NULL);
}

static long now_ms(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec * 1000L) + (t.tv_nsec / 1000000L);
}

// What the desktop scales everything by, for a dense screen
static double desktop_scale(void) {
    const char * text  = XResourceManagerString(gDisplay);
    double       dpi   = 96.0;
    char *       kind  = NULL;
    XrmValue     value = {0};

    XrmInitialize();

    XrmDatabase  all   = (text != NULL) ? XrmGetStringDatabase(text) : NULL;

    if ((all != NULL) && XrmGetResource(all, "Xft.dpi", "Xft.Dpi", &kind, &value) && (value.addr != NULL)) {
        dpi = atof(value.addr);
    }

    if (all != NULL) {
        XrmDestroyDatabase(all);
    }
    return ((dpi >= 96.0) && (dpi <= 384.0)) ? (dpi / 96.0) : 1.0;
}

// The drawing as large as fits, in the middle: a maximised window is another shape
static void place_view(int width, int height) {
    int w = (int)(height * (CI_CANVAS_W / CI_CANVAS_H));

    w = (w < width) ? w : width;

    int h = (int)(w * (CI_CANVAS_H / CI_CANVAS_W));

    if ((w > 0) && (h > 0)) {
        XMoveResizeWindow(gDisplay, gHolder, (width - w) / 2, (height - h) / 2, (unsigned)w, (unsigned)h);
        XSync(gDisplay, False);

        if (gView != NULL) {
            gView->resize(gView->self, w, h);
        }
    }
}

static void name_window(Atom deleteWindow, double scale) {
    static long icon[2 + (ICON_SIDE * ICON_SIDE)] = {ICON_SIDE, ICON_SIDE};    // longs, whatever their size: X's rule
    XSizeHints  size                              = {.flags = PMinSize | PAspect};
    XClassHint  class                             = {.res_name = (char *)APP_NAME, .res_class = (char *)APP_NAME};

    size.min_width    = (int)(CI_CANVAS_W * scale * 0.7);
    size.min_height   = (int)(CI_CANVAS_H * scale * 0.7);
    size.min_aspect.x = (int)CI_CANVAS_W;
    size.min_aspect.y = (int)CI_CANVAS_H;
    size.max_aspect   = size.min_aspect;
    XStoreName(gDisplay, gWindow, APP_NAME);
    XSetWMNormalHints(gDisplay, gWindow, &size);
    XSetClassHint(gDisplay, gWindow, &class);
    XSetWMProtocols(gDisplay, gWindow, &deleteWindow, 1);

    for (int i = 0; i < ICON_SIDE * ICON_SIDE; i++) {
        icon[2 + i] = (long)ci_icon_pixels[i];
    }

    XChangeProperty(gDisplay, gWindow, XInternAtom(gDisplay, "_NET_WM_ICON", False), XA_CARDINAL, 32, PropModeReplace,
                    (const unsigned char *)icon, 2 + (ICON_SIDE * ICON_SIDE));
}

static bool open_window(Atom deleteWindow) {
    int    screen = DefaultScreen(gDisplay);
    double scale  = desktop_scale();
    double most   = DisplayHeight(gDisplay, screen) * 0.85;

    if ((CI_CANVAS_H * scale) > most) {
        scale = most / CI_CANVAS_H;
    }
    int    w      = (int)(CI_CANVAS_W * scale);
    int    h      = (int)(CI_CANVAS_H * scale);

    gWindow = XCreateSimpleWindow(gDisplay, RootWindow(gDisplay, screen), 0, 0, (unsigned)w, (unsigned)h, 0, 0, BlackPixel(gDisplay, screen));
    gHolder = XCreateSimpleWindow(gDisplay, gWindow, 0, 0, (unsigned)w, (unsigned)h, 0, 0, BlackPixel(gDisplay, screen));
    name_window(deleteWindow, scale);
    XSelectInput(gDisplay, gWindow, StructureNotifyMask);
    XMapWindow(gDisplay, gHolder);
    XSync(gDisplay, False);    // the view has a connection of its own, and must find them there
    gView   = (tSynthLibViewX11 *)synthlib_panel_view_create(&gPanel, NULL, w, h);

    if (gView == NULL) {
        return false;
    }
    gView->attach(gView->self, gHolder);
    XMapWindow(gDisplay, gWindow);
    XFlush(gDisplay);
    return true;
}

// Two would swap the same files
static bool only_one(void) {
    char         path[600];
    const char * folder = getenv("XDG_RUNTIME_DIR");

    snprintf(path, sizeof(path), "%s/" APP_NAME "-%u.lock", (folder != NULL) ? folder : "/tmp", (unsigned)getuid());

    int          fd     = open(path, O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);

    return (fd < 0) || (flock(fd, LOCK_EX | LOCK_NB) == 0);
}

static void quit_asked(bool * quit) {
    if (ci_model_busy()) {     // notes ciModel §3 - never in the middle of a swap
        synthlib_update_native_dialog("Still working", "Something is being installed or removed. Quit when it has finished.", "OK", NULL, NULL, NULL);
    } else {
        *quit = true;
    }
}

int main(void) {
    bool quit         = false;
    long next         = 0;

    if (!only_one()) {
        fputs(APP_NAME " is open already.\n", stderr);
        return 0;
    }
    gDisplay = XOpenDisplay(NULL);

    if (gDisplay == NULL) {
        fputs("No X display: this needs X11, or a Wayland desktop with XWayland.\n", stderr);
        return 1;
    }
    prefs_init(APP_NAME);
    ci_clear_cache();
    synthlib_update_use_native_dialogs();

    Atom deleteWindow = XInternAtom(gDisplay, "WM_DELETE_WINDOW", False);

    if (!open_window(deleteWindow)) {
        fputs("The window could not be drawn: this needs OpenGL.\n", stderr);
        return 1;
    }
    ci_model_start(false);

    while (!quit) {
        struct pollfd both[2] = {{ConnectionNumber(gDisplay), POLLIN, 0}, {gView->fd, POLLIN, 0}};
        long          wait    = next - now_ms();

        if (XPending(gDisplay) == 0) {
            (void)poll(both, 2, (wait > 0) ? (int)wait : 0);
        }

        while (XPending(gDisplay) > 0) {
            XEvent event;

            XNextEvent(gDisplay, &event);

            if ((event.type == ConfigureNotify) && (event.xconfigure.window == gWindow)) {
                while (XCheckTypedWindowEvent(gDisplay, gWindow, ConfigureNotify, &event)) {      // only the last of a drag's
                }
                place_view(event.xconfigure.width, event.xconfigure.height);
            } else if ((event.type == ClientMessage) && ((Atom)event.xclient.data.l[0] == deleteWindow)) {
                quit_asked(&quit);
            }
        }

        if (now_ms() < next) {
            gView->dispatch(gView->self);
            continue;
        }
        next = now_ms() + FRAME_MS;
        ci_model_tick();
        SYNTHLIB_UPDATE_TICK(APP_NAME, APP_REPO);
        gView->tick(gView->self);

        if (synthlib_quit_requested() && !ci_model_busy()) {     // Relaunch Now, after an update of its own
            quit = true;
        }
    }
    gView->destroy(gView->self);
    XDestroyWindow(gDisplay, gWindow);
    XCloseDisplay(gDisplay);
    ci_clear_cache();
    return 0;
}

#endif // __linux__
