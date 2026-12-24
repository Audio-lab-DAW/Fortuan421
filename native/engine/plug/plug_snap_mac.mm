// The Mac's part of plug_snap.h. plugSnapWindow asks the window server for a window of this very process (macOS 14.4): that
// needs no screen-recording permission and shows what OpenGL and Metal drew. Before that, or when it gives nothing, the view draws itself once more into a bitmap (cacheDisplayInRect): this needs no
// screen-recording permission. A view drawn by Metal or OpenGL may come out empty; the app drops an empty picture.
#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <objc/runtime.h>
#include "plug_snap.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>

namespace al {
namespace {
// the image at most 640 wide or high, as the app reads it; false when it is one colour (what was not drawn)
bool writeImage(CGImageRef im, double w, double h, const std::string& file, bool mayBePlain, std::string& err) {
    const double k = std::min(1.0, 640.0 / std::max(w, h));
    const int W = std::max(1, (int)std::lround(w * k)), H = std::max(1, (int)std::lround(h * k));
    std::vector<unsigned char> px((size_t)W * H * 4, 0);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(px.data(), W, H, 8, (size_t)W * 4, cs, (CGBitmapInfo)kCGImageAlphaNoneSkipLast);
    CGColorSpaceRelease(cs);
    if (!c || !im) { if (c) CGContextRelease(c); err = "macOS gave no picture"; return false; }
    CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
    CGContextDrawImage(c, CGRectMake(0, 0, W, H), im);
    CGContextRelease(c);
    double sum = 0, sq = 0;
    for (size_t i = 0; i < px.size(); i += 4) {
        const double l = 0.3 * px[i] + 0.59 * px[i + 1] + 0.11 * px[i + 2];
        sum += l; sq += l * l;
        px[i + 3] = 255;
    }
    const double n = (double)W * H, m = sum / n;
    if (!mayBePlain && std::sqrt(std::max(0.0, sq / n - m * m)) < 3.5) { err = "the picture is empty"; return false; }
    if (!plugSnapWrite(file, W, H, px)) { err = "the picture could not be written"; return false; }
    return true;
}

// what the answers bring: it lives on when they come after the wait has ended
struct Grab {
    std::mutex m;
    CGImageRef image = nullptr;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    ~Grab() { if (image) CGImageRelease(image); }
};

// the class answers this message with `block` from now on (one it doesn't know stays unknown)
void answer(Class c, SEL s, id block) {
    if (Method m = class_getInstanceMethod(c, s)) class_replaceMethod(c, s, imp_implementationWithBlock(block), method_getTypeEncoding(m));
}

// Under the desktop picture. macOS puts that one step below kCGDesktopWindowLevel, so one step is not enough (Mac mini,
// 24 Dec 2026: the windows showed beside Fortuan).
const NSInteger kUnder = CGWindowLevelForKey(kCGDesktopWindowLevelKey) - 10;
void (*gLevel)(id, SEL, NSInteger) = nullptr;                                 // NSWindow's own setLevel:
void under(NSWindow* w) {
    if (w.level != kUnder) gLevel(w, @selector(setLevel:), kUnder);
    w.ignoresMouseEvents = YES;
}
// this way of showing a window (it takes the sender, or nothing) puts it under the desktop picture first
void lieUnder(SEL s) {
    auto was = (void (*)(id, SEL, void*))method_getImplementation(class_getInstanceMethod(NSWindow.class, s));
    answer(NSWindow.class, s, ^(NSWindow* w, void* sender) { under(w); was(w, s, sender); });   // void*: with none it is anything
}
}  // namespace

bool plugSnapWindow(const PlugSnapSpot& s, const std::string& file, std::string& err) {
    if (@available(macOS 14.4, *)) @autoreleasepool {
        if (s.w < 16 || s.h < 16) { err = "the window has no size"; return false; }
        auto g = std::make_shared<Grab>();
        const PlugSnapSpot at = s;
        [SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:^(SCShareableContent* own, NSError*) {
            SCWindow* win = nil;
            for (SCWindow* w in own.windows) if (w.windowID == (CGWindowID)at.window) win = w;
            if (!win) { dispatch_semaphore_signal(g->done); return; }
            SCContentFilter* f = [[SCContentFilter alloc] initWithDesktopIndependentWindow:win];
            SCStreamConfiguration* c = [[SCStreamConfiguration alloc] init];
            c.sourceRect = CGRectMake(at.x, at.y, at.w, at.h);
            c.width = (size_t)std::lround(at.w * f.pointPixelScale);
            c.height = (size_t)std::lround(at.h * f.pointPixelScale);
            c.showsCursor = NO;
            c.ignoreShadowsSingleWindow = YES;
            c.ignoreGlobalClipSingleWindow = YES;   // also the part that is off the screen
            [SCScreenshotManager captureImageWithFilter:f configuration:c completionHandler:^(CGImageRef im, NSError*) {
                { std::lock_guard<std::mutex> l(g->m); if (im) g->image = CGImageRetain(im); }
                dispatch_semaphore_signal(g->done);
            }];
        }];
        if (dispatch_semaphore_wait(g->done, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC))) { err = "macOS did not answer"; return false; }
        std::lock_guard<std::mutex> l(g->m);
        return writeImage(g->image, s.w, s.h, file, false, err);
    }
    err = "only since macOS 14.4";
    return false;
}

bool plugSnapView(void* view, int, int, const std::string& file, std::string& err) {
    @autoreleasepool {
        NSView* v = (__bridge NSView*)view;
        const NSRect b = v ? v.bounds : NSZeroRect;
        if (b.size.width < 16 || b.size.height < 16) { err = "the window has no size"; return false; }
        NSBitmapImageRep* full = [v bitmapImageRepForCachingDisplayInRect:b];
        if (!full) { err = "macOS gave no picture"; return false; }
        @try { [v cacheDisplayInRect:b toBitmapImageRep:full]; } @catch (NSException*) { err = "the plug-in did not draw"; return false; }
        return writeImage(full.CGImage, b.size.width, b.size.height, file, true, err);   // (the app drops an empty one)
    }
}

void plugShotStart() {
    // The helper runs from the app's own bundle, so macOS would start it as a second Fortuan: with a Dock icon and in front
    // of the one the user works in. It must be a background program before it first speaks to the window server.
    NSDictionary* plist = NSBundle.mainBundle.infoDictionary;
    if ([plist isKindOfClass:NSMutableDictionary.class]) ((NSMutableDictionary*)plist)[@"LSBackgroundOnly"] = @"1";
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    // ... and stays one, also when the plug-in asks to come to the front as it opens
    answer(NSApplication.class, @selector(setActivationPolicy:), ^BOOL(id, NSInteger) { return NO; });
    answer(NSApplication.class, @selector(activateIgnoringOtherApps:), ^(id, BOOL) {});
    answer(NSApplication.class, NSSelectorFromString(@"activate"), ^(id) {});
    answer(NSRunningApplication.class, @selector(activateWithOptions:), ^BOOL(id, NSUInteger) { return NO; });
    // No window of it is ever seen, also none that the plug-in opens itself (a welcome, a sign-in): all lie under the desktop
    // picture. There they are on a screen, unlike beside it, where many plug-ins do not draw at all.
    lieUnder(@selector(orderFront:));
    lieUnder(@selector(makeKeyAndOrderFront:));
    lieUnder(@selector(orderFrontRegardless));
    Method order = class_getInstanceMethod(NSWindow.class, @selector(orderWindow:relativeTo:));
    auto order0 = (void (*)(id, SEL, NSInteger, NSInteger))method_getImplementation(order);
    answer(NSWindow.class, @selector(orderWindow:relativeTo:), ^(NSWindow* w, NSInteger place, NSInteger other) {
        if (place != NSWindowOut) under(w);
        order0(w, @selector(orderWindow:relativeTo:), place, other);
    });
    gLevel = (void (*)(id, SEL, NSInteger))method_getImplementation(class_getInstanceMethod(NSWindow.class, @selector(setLevel:)));
    answer(NSWindow.class, @selector(setLevel:), ^(NSWindow* w, NSInteger) { gLevel(w, @selector(setLevel:), kUnder); });
    answer(NSWindow.class, @selector(occlusionState), ^NSUInteger(id) { return NSWindowOcclusionStateVisible; });   // so that it draws
    // a question that would wait for an answer is taken back at once: nobody sees it
    answer(NSApplication.class, @selector(runModalForWindow:), ^NSInteger(id, NSWindow*) { return NSModalResponseAbort; });
    static id busy = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"plug-in picture"];
    (void)busy;   // no nap for a program without a window to see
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
