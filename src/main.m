/*
 * ChrisPurushaInstaller - the application.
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

#import <Cocoa/Cocoa.h>

#include "ciDraw.h"
#include "ciModel.h"
#include "ciPlatform.h"
#include "prefs.h"
#include "synthlibGlobals.h"
#include "synthlibPanelView.h"
#include "synthlibUpdate.h"
#include "tooltip.h"

#define APP_NAME    "ChrisPurushaInstaller"
#define APP_REPO    CI_OWNER "/" APP_NAME

static const char *const kHelp =
    "Each product has a line for its application and one for its plug-in, as far as it has them. Install puts the newest release on this Mac, Update replaces an older one, and Remove moves it to the Trash.\n\n"
    "Reinstall downloads the release again and puts it in place of the copy that is there, if something has gone wrong with it.\n\n"
    "Plug-ins are installed as VST3, Audio Unit or both: choose at the top. Restart your DAW, or have it rescan its plug-ins, to see them.\n\n"
    "A script goes in Remote Scripts in Ableton Live's User Library. Restart Live and choose it as a Control Surface in its settings.\n\n"
    "Everything comes from Chris Purusha's own releases on GitHub, and is checked against the checksum published there before it is installed.\n\n"
    "\"Another build\" is a copy whose version is not a release's number. Update All leaves those alone.\n\n"
    "The installer looks for its own updates too: a button at the top says when there is one.\n\n"
    "macOS asks for your password only when a folder needs it.";

static const tSynthLibPanel   gPanel = {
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

@interface CiAppDelegate : NSObject<NSApplicationDelegate, NSMenuItemValidation>
@property (strong) NSWindow * window;
@property (strong) NSTimer *  ticker;
@end

@implementation CiAppDelegate

- (void)checkForUpdates:(id)sender {
    (void)sender;
    synthlib_update_check_now();
}

- (void)turnTooltips:(id)sender {
    (void)sender;
    ci_draw_turn_tooltips();
}

- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if (item.action == @selector(turnTooltips:)) {
        item.state = tooltip_on() ? NSControlStateValueOn : NSControlStateValueOff;
    }
    return YES;
}

- (void)showHelp:(id)sender {
    (void)sender;
    synthlib_update_native_dialog(APP_NAME, kHelp, "OK", NULL, NULL, NULL);
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    ci_clear_cache();
    synthlib_update_use_native_dialogs();

    self.window                    = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, CI_CANVAS_W, CI_CANVAS_H)
                                      styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                 | NSWindowStyleMaskResizable)
                                      backing:NSBackingStoreBuffered
                                      defer:NO];
    self.window.title              = @APP_NAME;
    self.window.contentAspectRatio = NSMakeSize(CI_CANVAS_W, CI_CANVAS_H);
    self.window.contentMinSize     = NSMakeSize(CI_CANVAS_W * 0.7, CI_CANVAS_H * 0.7);
    self.window.contentView        = (__bridge_transfer NSView *)synthlib_panel_view_create(&gPanel, NULL, CI_CANVAS_W, CI_CANVAS_H);
    [self.window center];
    [self.window setFrameAutosaveName:@"InstallerWindow"];
    [self.window makeKeyAndOrderFront:nil];

    self.ticker                    = [NSTimer scheduledTimerWithTimeInterval:0.1 repeats:YES block:^(NSTimer * timer) {
                                          (void)timer;
                                          ci_model_tick();
                                          SYNTHLIB_UPDATE_TICK(APP_NAME, APP_REPO);

                                          if (synthlib_quit_requested()) {   // Relaunch Now, after an update of its own
                                              [NSApp terminate:nil];
                                          }
                                      }];
    ci_model_start(false);
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

// notes ciModel §3 - never in the middle of a swap
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    (void)sender;

    if (ci_model_busy()) {
        synthlib_update_native_dialog("Still working", "Something is being installed or removed. Quit when it has finished.", "OK", NULL, NULL, NULL);
        return NSTerminateCancel;
    }
    return NSTerminateNow;
}

- (void)applicationWillTerminate:(NSNotification *)notification {
    (void)notification;
    ci_clear_cache();
}

@end

static NSMenu * add_menu(NSMenu * bar, NSString * title) {
    NSMenuItem * item = [[NSMenuItem alloc] init];
    NSMenu *     menu = [[NSMenu alloc] initWithTitle:title];

    item.submenu = menu;
    [bar addItem:item];
    return menu;
}

static void build_menu(void) {
    NSMenu * bar    = [[NSMenu alloc] init];
    NSMenu * app    = add_menu(bar, @"");
    NSMenu * window = nil;
    NSMenu * help   = nil;

    [app addItemWithTitle:@"About " APP_NAME action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItemWithTitle:@"Check for Updates to " APP_NAME "..." action:@selector(checkForUpdates:) keyEquivalent:@""];
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:@"Hide " APP_NAME action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Quit " APP_NAME action:@selector(terminate:) keyEquivalent:@"q"];
    window         = add_menu(bar, @"Window");
    [window addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [window addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    help           = add_menu(bar, @"Help");
    [help addItemWithTitle:@"How It Works" action:@selector(showHelp:) keyEquivalent:@"?"];
    [help addItemWithTitle:@"Tooltips (?)" action:@selector(turnTooltips:) keyEquivalent:@""];
    NSApp.mainMenu = bar;
}

int main(void) {
    @autoreleasepool {
        CiAppDelegate * delegate = [[CiAppDelegate alloc] init];
        NSString *      bundleId = [[NSBundle mainBundle] bundleIdentifier];

        for (NSRunningApplication * other in [NSRunningApplication runningApplicationsWithBundleIdentifier : bundleId]) {
            if (other.processIdentifier != [[NSProcessInfo processInfo] processIdentifier]) {    // two would swap the same files
                [other activateWithOptions:0];
                return 0;
            }
        }

        prefs_init(APP_NAME);
        [[NSApplication sharedApplication] setActivationPolicy:NSApplicationActivationPolicyRegular];
        build_menu();
        NSApp.delegate = delegate;
        [NSApp run];
    }
    return 0;
}
