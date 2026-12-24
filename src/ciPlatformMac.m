/*
 * ChrisPurushaInstaller - what the Mac does for it.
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

#include "ciPlatform.h"

#define TEXT_TIMEOUT_SECONDS    (20.0)
#define TEXT_MAX_BYTES          (1024 * 1024)

void ci_fetch_text(const char * url, const char * userAgent, void (*done)(const char * text)) {
    NSMutableURLRequest * request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:@(url)]
                                     cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                     timeoutInterval:TEXT_TIMEOUT_SECONDS];

    [request setValue:@(userAgent) forHTTPHeaderField:@"User-Agent"];
    [[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData * data, NSURLResponse * response, NSError * error) {
          NSInteger status = [response isKindOfClass:[NSHTTPURLResponse class]] ? [(NSHTTPURLResponse *)response statusCode] : 0;
          NSString * text = nil;

          if ((error == nil) && (status == 200) && ([data length] < TEXT_MAX_BYTES)) {
              text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
          }
          done([text UTF8String]);
      }] resume];
}

// A disk image cannot be read in part, and holds all that installer.txt names
bool ci_fetch_contents(const char * url, long bytes, const char * userAgent, void (*done)(const char * text)) {
    (void)url;
    (void)bytes;
    (void)userAgent;
    (void)done;
    return false;
}

int ci_public_repos(const char * json, const char * owner, char names[][48], int max) {
    id  list  = [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:json length:strlen(json)] options:0 error:nil];
    int count = 0;

    for (id repo in [list isKindOfClass : [NSArray class]] ? list : @[]) {
        if (![repo isKindOfClass:[NSDictionary class]] || ![repo[@"owner"] isKindOfClass:[NSDictionary class]]) {
            continue;
        }
        id name = repo[@"name"];

        if (  [name isKindOfClass:[NSString class]] && ([name length] < 48) && (count < max) && [repo[@"owner"][@"login"] isEqual:@(owner)]
           && [repo[@"private"] isEqual:@NO] && [repo[@"fork"] isEqual:@NO] && [repo[@"archived"] isEqual:@NO]) {
            snprintf(names[count++], 48, "%s", [name UTF8String]);
        }
    }

    return count;
}

// Read from the file: NSBundle would go on giving the version it saw first
void ci_bundle_version(const char * path, char * out, size_t len) {
    NSDictionary * info = [NSDictionary dictionaryWithContentsOfFile:[@(path) stringByAppendingPathComponent:@"Contents/Info.plist"]];
    id             text = info[@"CFBundleShortVersionString"];

    if (info == nil) {      // a Live script's folder
        text = [NSString stringWithContentsOfFile:[@(path) stringByAppendingPathComponent:@"version.txt"] encoding:NSUTF8StringEncoding error:nil];
        text = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    }
    snprintf(out, len, "%s", [text isKindOfClass:[NSString class]] ? [text UTF8String] : "");
}

bool ci_app_running(const char * path) {
    NSString * wanted = [@(path) stringByResolvingSymlinksInPath];

    if (![[wanted pathExtension] isEqualToString:@"app"]) {
        return false;
    }

    for (NSRunningApplication * app in [[NSWorkspace sharedWorkspace] runningApplications]) {
        if ([[[[app bundleURL] path] stringByResolvingSymlinksInPath] isEqualToString:wanted]) {
            return true;
        }
    }

    return false;
}

const char * ci_builtin_catalogue(void) {
    static NSString * text;

    if (text == nil) {
        NSString * path = [[NSBundle mainBundle] pathForResource:@"catalogue" ofType:@"txt"];

        text = (path != nil) ? [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil] : nil;
    }
    return (text != nil) ? [text UTF8String] : "";
}

static NSString * cache_folder(void) {
    NSString * caches = [NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES) firstObject];

    return [caches stringByAppendingPathComponent:@"com.chrispurusha.installer/Downloads"];
}

const char * ci_cache_folder(void) {
    static NSString * folder;

    folder = cache_folder();
    return [folder fileSystemRepresentation];
}

void ci_clear_cache(void) {
    [[NSFileManager defaultManager] removeItemAtPath:cache_folder() error:nil];
}
