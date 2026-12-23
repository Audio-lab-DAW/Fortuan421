// The Mac's part of plug_snap.h. The view draws itself once more into a bitmap (cacheDisplayInRect): this needs no
// screen-recording permission. A view drawn by Metal or OpenGL may come out empty; the app drops an empty picture.
#import <Cocoa/Cocoa.h>
#include "plug_snap.h"
#include <algorithm>
#include <cmath>

namespace al {
bool plugSnapView(void* view, int, int, const std::string& file, std::string& err) {
    @autoreleasepool {
        NSView* v = (__bridge NSView*)view;
        const NSRect b = v ? v.bounds : NSZeroRect;
        if (b.size.width < 16 || b.size.height < 16) { err = "the window has no size"; return false; }
        NSBitmapImageRep* full = [v bitmapImageRepForCachingDisplayInRect:b];
        if (!full) { err = "macOS gave no picture"; return false; }
        @try { [v cacheDisplayInRect:b toBitmapImageRep:full]; } @catch (NSException*) { err = "the plug-in did not draw"; return false; }
        const double k = std::min(1.0, 640.0 / std::max(b.size.width, b.size.height));
        const int W = std::max(1, (int)std::lround(b.size.width * k)), H = std::max(1, (int)std::lround(b.size.height * k));
        std::vector<unsigned char> px((size_t)W * H * 4, 0);
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate(px.data(), W, H, 8, (size_t)W * 4, cs, (CGBitmapInfo)kCGImageAlphaNoneSkipLast);
        CGColorSpaceRelease(cs);
        CGImageRef im = full.CGImage;
        if (!c || !im) { if (c) CGContextRelease(c); err = "macOS gave no picture"; return false; }
        CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
        CGContextDrawImage(c, CGRectMake(0, 0, W, H), im);
        CGContextRelease(c);
        for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
        if (!plugSnapWrite(file, W, H, px)) { err = "the picture could not be written"; return false; }
        return true;
    }
}

void plugShotStart() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
}

void plugShotRun(double seconds) {
    NSDate* end = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while (end.timeIntervalSinceNow > 0) @autoreleasepool {
        NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.02] inMode:NSDefaultRunLoopMode dequeue:YES];
        if (e) [NSApp sendEvent:e];
    }
}
}  // namespace al
