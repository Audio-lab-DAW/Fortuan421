#define GL_SILENCE_DEPRECATION
#import <Cocoa/Cocoa.h>
#import <OpenGL/gl.h>
#import <QuartzCore/QuartzCore.h>
#import <Metal/Metal.h>
#include "../../native/engine/plug/plug_snap_mac.mm"
#include <fstream>
#include <chrono>
namespace al { bool plugSnapWrite(const std::string& f, int w, int h, const std::vector<unsigned char>& p) { std::ofstream(f, std::ios::binary).write((const char*)p.data(), p.size()); int hit = 0; for (size_t i = 0; i < p.size(); i += 4) hit += p[i] > 150 && p[i + 1] < 120; printf("   %d x %d, %.0f %% red\n", w, h, 400.0 * hit / p.size()); return true; } }
@interface G : NSOpenGLView @end
@implementation G - (void)drawRect:(NSRect)r { [self.openGLContext makeCurrentContext]; glClearColor(0, 0, 0.4, 1); glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_SCISSOR_TEST); glScissor(0, 0, self.bounds.size.width / 2, 4000); glClearColor(1, 0.1, 0.1, 1); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_SCISSOR_TEST); [self.openGLContext flushBuffer]; } @end
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
static int child(const std::string& mode) { @autoreleasepool {
  if (mode == "one") { setenv("LVL1", "1", 1); al::plugShotStart(); }
  else if (mode[0] == 'o') { [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; [NSApp finishLaunching]; }
  else al::plugShotStart();
  if (mode.back() == '+') { [NSApp activateIgnoringOtherApps:YES]; [NSRunningApplication.currentApplication activateWithOptions:3]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]; }
  if (mode == "new+") { NSAlert* q = [NSAlert new]; q.messageText = @"Sign in?"; printf("question answered: %ld\n", (long)[q runModal]);
    NSPanel* p = [[NSPanel alloc] initWithContentRect:NSMakeRect(500, 500, 200, 200) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; p.releasedWhenClosed = NO; p.floatingPanel = YES; [p makeKeyAndOrderFront:nil]; [p center]; }
  printf("may capture the screen: %d, macOS %s\n", CGPreflightScreenCaptureAccess(), NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String);
  for (int kind = 0; kind < 2; ++kind) for (double x : {100.0, -20000.0}) {
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(x, 100, 400, 300) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    w.releasedWhenClosed = NO;
    NSView* v;
    if (!kind) { NSOpenGLPixelFormatAttribute a[] = {NSOpenGLPFADoubleBuffer, 0}; v = [[G alloc] initWithFrame:NSMakeRect(0, 0, 400, 300) pixelFormat:[[NSOpenGLPixelFormat alloc] initWithAttributes:a]]; }
    else { v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300)]; CAMetalLayer* l = [CAMetalLayer layer]; l.device = MTLCreateSystemDefaultDevice(); l.drawableSize = CGSizeMake(400, 300); v.layer = l; v.wantsLayer = YES; }
    w.contentView = v; [w orderFrontRegardless]; if (getenv("LVL1")) al::gLevel(w, @selector(setLevel:), CGWindowLevelForKey(kCGDesktopWindowLevelKey) - 1); al::plugShotRun(0.5);
    if (kind) { CAMetalLayer* l = (CAMetalLayer*)v.layer; id<MTLCommandQueue> q = [l.device newCommandQueue];
      for (int i = 0; i < 3; ++i) { id<CAMetalDrawable> d = [l nextDrawable]; if (!d) { printf("no drawable\n"); break; } auto* p = [MTLRenderPassDescriptor renderPassDescriptor]; p.colorAttachments[0].texture = d.texture; p.colorAttachments[0].loadAction = MTLLoadActionClear; p.colorAttachments[0].clearColor = MTLClearColorMake(1, 0.1, 0.1, 1); id b = [q commandBuffer]; [[b renderCommandEncoderWithDescriptor:p] endEncoding]; [b presentDrawable:d]; [b commit]; al::plugShotRun(0.1); }
    }
    // one plain colour would be taken for empty: a label over it
    NSTextField* t = [NSTextField labelWithString:@"PLUG-IN"]; t.font = [NSFont boldSystemFontOfSize:70]; t.frame = NSMakeRect(20, 100, 370, 90); [v addSubview:t]; al::plugShotRun(1);
    al::PlugSnapSpot s; s.window = w.windowNumber; s.w = 400; s.h = 300; std::string e, e2;
    printf("%s at %.0f, level %ld, on a screen: %d, visible %d\n", kind ? "Metal" : "OpenGL", x, (long)w.level, w.screen != nil, w.visible);
    auto t0 = std::chrono::steady_clock::now(); bool a = al::plugSnapWindow(s, "/tmp/a", e);
    printf("  window server: %d %s, %.0f ms\n", a, e.c_str(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    bool b = al::plugSnapView((__bridge void*)v, 400, 300, "/tmp/b", e2); printf("  the view itself: %d %s\n", b, e2.c_str());
    [w orderOut:nil];
  }
} fflush(stdout); _exit(0); }
// a normal app in front, as Fortuan: who is in front while the helper runs?
int main(int c, char** v) { setvbuf(stdout, nullptr, _IONBF, 0); if (c > 1) return child(v[1]); @autoreleasepool {
  [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]; [NSApp finishLaunching];
  NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(300, 300, 400, 300) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
  w.releasedWhenClosed = NO; int bad = 0;
  for (const char* mode : {"old", "one", "new", "new+"}) {
    [NSApp activateIgnoringOtherApps:YES]; [w makeKeyAndOrderFront:nil]; al::plugShotRun(1.5);
    printf("=== %s: app active before: %d, key window: %d\n", mode, NSApp.active, w.keyWindow); fflush(stdout);
    pid_t pid = 0; const char* av[] = {v[0], mode, nullptr};
    posix_spawn(&pid, NSBundle.mainBundle.executablePath.UTF8String, nullptr, nullptr, const_cast<char**>(av), environ);
    int photo = 0, shots = 0, seen = 0, n = 0, front = 0, lost = 0, dock = 0, st = 0;
    while (waitpid(pid, &st, WNOHANG) != pid) { al::plugShotRun(0.03); ++n;
      if (n % 12 == 0) { system("screencapture -x /tmp/scr.png"); NSBitmapImageRep* b = [NSBitmapImageRep imageRepWithContentsOfFile:@"/tmp/scr.png"]; ++shots; int hit = 0;
        for (NSInteger y = 0; b && y < b.pixelsHigh; y += 8) for (NSInteger x = 0; x < b.pixelsWide; x += 8) { NSColor* q = [[b colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.sRGBColorSpace]; hit += q.redComponent > .85 && q.greenComponent < .3 && q.blueComponent < .3; }
        photo += hit > 50; if (shots == 1) printf("   screen photo %ld x %ld\n", (long)b.pixelsWide, (long)b.pixelsHigh);
        if (n == 12) for (NSDictionary* d in CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID))) if ([d[(id)kCGWindowLayer] longValue] < 0) printf("   layer %ld %s\n", [d[(id)kCGWindowLayer] longValue], [d[(id)kCGWindowOwnerName] UTF8String]); }
      front += NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier == pid; lost += !NSApp.active || !w.keyWindow;
      for (NSDictionary* d in CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID))) if ([d[(id)kCGWindowOwnerPID] intValue] == pid && [d[(id)kCGWindowLayer] longValue] >= 0) { CGRect b; CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)d[(id)kCGWindowBounds], &b); seen += b.origin.x > -5000; }
      NSRunningApplication* r = [NSRunningApplication runningApplicationWithProcessIdentifier:pid]; dock += r && r.activationPolicy == NSApplicationActivationPolicyRegular; }
    printf("=== %s: %d looks, helper in front %d, keyboard lost %d, Dock icon %d, windows seen %d, on %d of %d screen photos, exit %d\n", mode, n, front, lost, dock, seen, photo, shots, st); fflush(stdout);
    if (mode[0] == 'n' && (front || lost || dock || seen || photo || st)) bad = 1;
  }
  return bad; } }
