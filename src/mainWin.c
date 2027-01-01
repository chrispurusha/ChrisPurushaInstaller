/*
 * ChrisPurushaInstaller - the Windows application: its window, its menu and its help.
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

#include "ciDraw.h"
#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"
#include "synthlibGlobals.h"
#include "synthlibPanelView.h"
#include "synthlibUpdate.h"
#include "tooltip.h"

#define APP_NAME      "ChrisPurushaInstaller"
#define APP_WIDE      L"ChrisPurushaInstaller"
#define APP_REPO      CI_OWNER "/" APP_NAME
#define TICK_TIMER    (1u)
#define TICK_MS       (100u)

enum {
    eMenuCheck = 100,
    eMenuExit,
    eMenuHelp,
    eMenuTips,
    eMenuAbout,
};

static const char *const    kHelp  =
    "Each product has a line for its application and one for its plug-in, as far as it has them. Install puts the newest release on this PC, Update replaces an older one, and Remove moves it to the Recycle Bin.\n\n"
    "Reinstall downloads the release again and puts it in place of the copy that is there, if something has gone wrong with it.\n\n"
    "Applications go in your account's own Programs folder and in the Start menu. Plug-ins are VST3s and go in the VST3 folder every DAW looks in, so Windows asks for permission. Restart your DAW, or have it rescan its plug-ins, to see them.\n\n"
    "A script goes in Remote Scripts in Ableton Live's User Library. Restart Live and choose it as a Control Surface in its settings.\n\n"
    "Everything comes from Chris Purusha's own releases on GitHub, and is checked against the checksum published there before it is installed.\n\n"
    "\"Another build\" is a copy whose version is not a release's number. Update All leaves those alone.\n\n"
    "The installer looks for its own updates too: a button at the top says when there is one.";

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

static HWND                 gView;

static void tick(HWND hwnd) {
    ci_model_tick();
    SYNTHLIB_UPDATE_TICK(APP_NAME, APP_REPO);

    if (synthlib_quit_requested() && !ci_model_busy()) {   // Relaunch Now, after an update of its own
        DestroyWindow(hwnd);
    }
}

// What the frame and menu add to the drawing
static SIZE frame_extra(HWND hwnd) {
    RECT all, inside;

    GetWindowRect(hwnd, &all);
    GetClientRect(hwnd, &inside);
    return (SIZE){
        (all.right - all.left) - inside.right, (all.bottom - all.top) - inside.bottom
    };
}

// Dragging an edge keeps the drawing's shape
static void keep_shape(HWND hwnd, WPARAM edge, RECT * r) {
    SIZE extra = frame_extra(hwnd);
    LONG w     = r->right - r->left - extra.cx;
    LONG h     = r->bottom - r->top - extra.cy;

    if ((edge == WMSZ_TOP) || (edge == WMSZ_BOTTOM)) {
        w        = MulDiv(h, (int)CI_CANVAS_W, (int)CI_CANVAS_H);
        r->right = r->left + w + extra.cx;
        return;
    }
    h = MulDiv(w, (int)CI_CANVAS_H, (int)CI_CANVAS_W);

    if ((edge == WMSZ_TOPLEFT) || (edge == WMSZ_TOPRIGHT)) {
        r->top = r->bottom - h - extra.cy;
    } else {
        r->bottom = r->top + h + extra.cy;
    }
}

// The drawing as large as fits, in the middle: a maximised window is another shape
static void place_view(HWND hwnd) {
    RECT r;

    GetClientRect(hwnd, &r);

    int  w = min((int)r.right, MulDiv(r.bottom, (int)CI_CANVAS_W, (int)CI_CANVAS_H));
    int  h = MulDiv(w, (int)CI_CANVAS_H, (int)CI_CANVAS_W);

    if ((gView != NULL) && (w > 0)) {
        SetWindowPos(gView, NULL, (r.right - w) / 2, (r.bottom - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static void menu_chosen(HWND hwnd, int item) {
    switch (item) {
        case eMenuCheck:
            synthlib_update_check_now();
            break;

        case eMenuExit:
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            break;

        case eMenuHelp:
            synthlib_update_native_dialog("How It Works", kHelp, "OK", NULL, NULL, NULL);
            break;

        case eMenuTips:
            ci_draw_turn_tooltips();
            break;

        case eMenuAbout:
            synthlib_update_native_dialog(APP_NAME " " SYNTHLIB_VERSION_STRING,
                                          "Installs, updates and removes Chris Purusha's plug-ins and applications.\n\nFree software under the GNU General Public License, version 3 or later.",
                                          "OK", NULL, NULL, NULL);
            break;

        default:
            break;
    }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TIMER:
            tick(hwnd);
            return 0;

        case WM_SIZE:
            place_view(hwnd);
            return 0;

        case WM_SIZING:
            keep_shape(hwnd, wParam, (RECT *)lParam);
            return TRUE;

        case WM_GETMINMAXINFO:
        {
            UINT dpi = GetDpiForWindow(hwnd);

            ((MINMAXINFO *)lParam)->ptMinTrackSize = (POINT){
                MulDiv((int)(CI_CANVAS_W * 0.7), (int)dpi, 96), MulDiv((int)(CI_CANVAS_H * 0.7), (int)dpi, 96)
            };
            return 0;
        }

        case WM_DPICHANGED:
        {
            const RECT * r = (const RECT *)lParam;

            SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }

        case WM_MOUSEWHEEL:      // it goes to the window with the keyboard, which is this one
            return SendMessageW(gView, msg, wParam, lParam);

        case WM_INITMENUPOPUP:
            CheckMenuItem(GetMenu(hwnd), eMenuTips, MF_BYCOMMAND | (tooltip_on() ? MF_CHECKED : MF_UNCHECKED));
            return 0;

        case WM_COMMAND:
            menu_chosen(hwnd, LOWORD(wParam));
            return 0;

        case WM_CLOSE:           // notes ciModel §3 - never in the middle of a swap

            if (ci_model_busy()) {
                synthlib_update_native_dialog("Still working", "Something is being installed or removed. Quit when it has finished.", "OK", NULL, NULL, NULL);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TICK_TIMER);
            ci_clear_cache();
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static HMENU build_menu(void) {
    HMENU bar  = CreateMenu();
    HMENU file = CreatePopupMenu();
    HMENU help = CreatePopupMenu();

    AppendMenuW(file, MF_STRING, eMenuExit, L"E&xit");
    AppendMenuW(help, MF_STRING, eMenuHelp, L"&How It Works");
    AppendMenuW(help, MF_STRING, eMenuTips, L"&Tooltips (?)");
    AppendMenuW(help, MF_STRING, eMenuCheck, L"&Check for Updates to " APP_WIDE L"...");
    AppendMenuW(help, MF_SEPARATOR, 0, NULL);
    AppendMenuW(help, MF_STRING, eMenuAbout, L"&About " APP_WIDE);
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"&File");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"&Help");
    return bar;
}

static HWND open_window(HINSTANCE instance) {
    WNDCLASSEXW wc     = {
        .cbSize        = sizeof(wc),                          .lpfnWndProc   = window_proc, .hInstance = instance, .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW),
        .hIcon         = LoadIconW(instance,                  L"APP_ICON"),
        .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH), .lpszClassName = APP_WIDE
    };
    DWORD       style  = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    UINT        dpi    = GetDpiForSystem();
    RECT        work;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);

    // As drawn, or as large as the screen has room for
    int         h      = min(MulDiv((int)CI_CANVAS_H, (int)dpi, 96), (int)((work.bottom - work.top) * 85 / 100));
    RECT        r      = {0, 0, MulDiv(h, (int)CI_CANVAS_W, (int)CI_CANVAS_H), h};

    AdjustWindowRectExForDpi(&r, style, TRUE, 0, dpi);

    if (RegisterClassExW(&wc) == 0) {
        return NULL;
    }
    int         width  = r.right - r.left;
    int         height = r.bottom - r.top;

    return CreateWindowExW(0, APP_WIDE, APP_WIDE, style, work.left + ((work.right - work.left - width) / 2), work.top + ((work.bottom - work.top - height) / 2),
                           width, height, NULL, build_menu(), instance, NULL);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show) {
    HANDLE only = CreateMutexW(NULL, FALSE, L"Local\\" APP_WIDE);
    HWND   window;
    MSG    msg;

    (void)previous;
    (void)commandLine;

    if ((only != NULL) && (GetLastError() == ERROR_ALREADY_EXISTS)) {    // two would swap the same files
        window = FindWindowW(APP_WIDE, NULL);

        if (window != NULL) {
            ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
        }
        return 0;
    }
    prefs_init(APP_NAME);
    ci_clear_cache();
    synthlib_update_use_native_dialogs();
    window = open_window(instance);
    gView  = (window != NULL) ? (HWND)synthlib_panel_view_create(&gPanel, NULL, CI_CANVAS_W, CI_CANVAS_H) : NULL;

    if (gView == NULL) {
        MessageBoxW(NULL, L"The window could not be drawn: this needs OpenGL.", APP_WIDE, MB_OK | MB_ICONERROR);
        return 1;
    }
    SetWindowLongPtrW(gView, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
    SetParent(gView, window);
    place_view(window);
    ShowWindow(window, show);
    SetTimer(window, TICK_TIMER, TICK_MS, NULL);
    ci_model_start(false);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

#endif // _WIN32
