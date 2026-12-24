// Draws the application's icon, AppIcon-1024.png: a plug being lowered into a rack slot.
//
//   clang -fobjc-arc icon/make_icon.m -framework Cocoa -o /tmp/make_icon && /tmp/make_icon icon/AppIcon-1024.png

#import <Cocoa/Cocoa.h>

static NSColor * grey(double v) {
    return [NSColor colorWithSRGBRed:v green:v blue:(v * 1.05) alpha:1.0];
}

static void shaded(NSRect r, double radius, NSColor * top, NSColor * bottom) {
    [[[NSGradient alloc] initWithStartingColor:bottom endingColor:top]
     drawInBezierPath:[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] angle:90.0];
}

int main(int argc, char ** argv) {
    @autoreleasepool {
        NSBitmapImageRep * rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:1024 pixelsHigh:1024 bitsPerSample:8
                                                                    samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                     colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        NSColor *          lit = [NSColor colorWithSRGBRed:0.42 green:0.85 blue:0.55 alpha:1.0];

        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
        shaded(NSMakeRect(72, 72, 880, 880), 196, grey(0.34), grey(0.12));

        // The rack: three slots, the middle one open
        for (int i = 0; i < 3; i++) {
            NSRect slot = NSMakeRect(172 + (i * 236), 176, 208, 300);

            shaded(slot, 28, grey(0.05), grey(0.10));

            if (i != 1) {
                shaded(NSInsetRect(slot, 16, 16), 18, grey(0.46), grey(0.30));
                [lit setFill];
                [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(NSMidX(slot) - 20, 396, 40, 40)] fill];
                [grey(0.18) setFill];
                [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(NSMidX(slot) - 48, 236, 96, 96)] fill];
            }
        }

        // What goes in it, and the way it goes
        NSBezierPath * arrow = [NSBezierPath bezierPath];

        [arrow moveToPoint:NSMakePoint(512, 330)];
        [arrow lineToPoint:NSMakePoint(664, 520)];
        [arrow lineToPoint:NSMakePoint(576, 520)];
        [arrow lineToPoint:NSMakePoint(576, 836)];
        [arrow lineToPoint:NSMakePoint(448, 836)];
        [arrow lineToPoint:NSMakePoint(448, 520)];
        [arrow lineToPoint:NSMakePoint(360, 520)];
        [arrow closePath];
        [arrow setLineJoinStyle:NSLineJoinStyleRound];
        [arrow setLineWidth:36];
        [lit set];
        [arrow stroke];
        [arrow fill];

        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@((argc > 1) ? argv[1] : "AppIcon-1024.png") atomically:YES];
    }
    return 0;
}
