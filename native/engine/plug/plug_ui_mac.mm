// The plug-ins' own windows in alengine on the Mac (task NB, VST3 part 3): see plug_ui.h.
// alengine is a helper of the desktop app, so it runs as an accessory (no Dock icon, no menu bar). A plug-in window
// floats above other windows, so it stays in view when the user clicks back into AudioLab to play; it is brought to
// the front, with the keyboard, when it is opened. Closing it with its red button tells the engine (onClosed).
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include "plug_ui.h"
#include "plug_snap.h"
#include "../../host/plugin_api.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unistd.h>

namespace {
struct OpenWin {
    NSWindow* win = nil;
    id delegate = nil;
    std::shared_ptr<al::PluginInstance> p;
    std::function<void()> onClosed;
    bool panel = false;      // task NB N1 part 2: an in-app panel (borderless, non-activating), placed by the page's frame
    bool wantShow = false;   // panel: the page's frame is showing (it hides while the app is in the background or Settings is open)
    bool placed = false;     // panel: it has had a frame
    double handAt = 0;       // when a key or scroll in it was last told (plugUiHand)
    unsigned sizeNo = 0;        // counts the sizes it was given (sizeAgain waits until they rest)
    bool sizedHidden = false;   // it was given a size before it was on screen (sizeAgain)
    // task VPW (Ilja, 17 Dec 2026: "resize any VST ... actually resize the VST, not just the window"): the plug-in's view sits in
    // host (inside the window's content view); zoom scales it (host's bounds stay the view's own size, its frame is zoom times
    // that), so a plug-in that keeps its size, or allows only some sizes, still gets bigger or smaller as a whole
    NSView* host = nil;
    int vw = 0, vh = 0;      // the plug-in view's own size (points, unzoomed)
    double zoom = 1;
    std::string cuts;        // panel: what of the app lies over it (PlugFrame::cuts), at that height
    double cutH = 0;
};
std::map<std::string, OpenWin> gOpen;   // main thread only
std::atomic<bool> gLoop{false};
bool gBehind = false;   // task NB: Settings is open, the windows wait hidden (main thread only)
int gCascade = 0;
// task NB N1 part 1: the keys a plug-in window passes on to the page (main thread only)
std::function<void(const al::PlugKey&)> gKeySink;
std::set<int> gHeld;   // virtual key numbers sent down and not yet up
id gKeyMon = nil;
// task NB N1 part 2: the app (Electron) is in front and shown; a plug-in resized its own view
bool gAppShown = true;
std::function<void(const std::string&, int, int)> gSizeSink;

// task VSB (Ilja, 17 Dec 2026: "I just clicked inside of the VST and it became black"): a click that makes a panel key (task VPW,
// for views that do not take the first mouse) takes the key window away from the app's window, so the shell saw the app as not in
// front and hid every panel, leaving the page's black hole (and the keys going nowhere). While one of our panels has the keyboard
// the app is still in front: the panel is non-activating, so the app stays the active one. Another app taking over makes the panel
// let the keyboard go (windowDidResignKey), and the shell's 'app' line hides the panels as before.
bool gAppWant = true;   // the shell's last 'app' line
bool anyPanelKey() {
    for (auto& kv : gOpen) if (kv.second.panel && kv.second.win && [kv.second.win isKeyWindow]) return true;
    return false;
}
// A file dialog hangs on the app's window as a sheet, below the level of our panels: it opened behind the plug-in, unseen
// (Mac mini, 23 Dec 2026). While one is up the panels stand between the app's window and the dialog.
NSWindow* __weak gSheetOn = nil;
void panelFront(NSWindow* w) {
    NSWindow* on = gSheetOn;
    if (!on) { if (w.level != NSFloatingWindowLevel) w.level = NSFloatingWindowLevel; [w orderFrontRegardless]; return; }
    w.level = on.level;
    [w orderWindow:NSWindowAbove relativeTo:on.windowNumber];
}
// an in-app panel shows when the page's frame shows, the app is in front and Settings is not open
void panelShow(OpenWin& o) {
    if (!o.panel || !o.win) return;
    if (o.wantShow && o.placed && gAppShown && !gBehind) panelFront(o.win);
    else if (o.win.visible) [o.win orderOut:nil];
}

void releaseHeld() {
    if (!gKeySink) { gHeld.clear(); return; }
    std::set<int> h; h.swap(gHeld);
    for (int vk : h) { al::PlugKey k; k.down = false; k.vk = vk; gKeySink(k); }
}

void closeOne(const std::string& key) {
    auto it = gOpen.find(key);
    if (it == gOpen.end()) return;
    OpenWin w = it->second;
    gOpen.erase(it);
    if (w.win && [w.win isKeyWindow]) releaseHeld();
    if (w.p) w.p->closeEditor();
    if (w.win) { w.win.delegate = nil; [w.win orderOut:nil]; [w.win close]; }
}
// task VPW: the window shows the plug-in's view (vw x vh points) at o.zoom; a panel keeps its top-left corner (the page's hole)
void applySize(OpenWin& o, int vw, int vh) {
    if (!o.win || !o.host || vw < 1 || vh < 1) return;
    o.vw = vw; o.vh = vh;
    const double z = o.zoom > 0 ? o.zoom : 1;
    const CGFloat W = (CGFloat)std::lround(vw * z), H = (CGFloat)std::lround(vh * z);
    const NSRect f0 = o.win.frame;
    [o.win setContentSize:NSMakeSize(W, H)];
    if (o.panel || o.placed) [o.win setFrameTopLeftPoint:NSMakePoint(f0.origin.x, NSMaxY(f0))];
    [o.host setFrame:NSMakeRect(0, 0, W, H)];
    [o.host setBoundsSize:NSMakeSize(vw, vh)];   // zoom: the plug-in draws in its own points, shown zoom times as big
    [o.host setNeedsDisplay:YES];
}
}  // namespace

// task NB N1 part 1: a key the plug-in does not use ends at its window without the system's beep (the page plays it)
@interface ALPlugWindow : NSWindow
@end
@implementation ALPlugWindow
- (void)keyDown:(NSEvent*)e { (void)e; }
- (void)keyUp:(NSEvent*)e { (void)e; }
@end

// task NB N1 part 2: the plug-in inside the app. Borderless (the page draws the grab tab and the X), non-activating (a click
// on a knob leaves the app in front with the keyboard, so the QWERTY piano keeps playing), key only when the plug-in's view
// needs typing (a text field), above the app's windows while the app is in front, hidden with it otherwise.
@interface ALPlugPanel : NSPanel
@end
@implementation ALPlugPanel
// task VPW (Ilja, 17 Dec 2026: "with a lot of VSTs ... you cannot press anywhere inside"): the panel never becomes key by itself
// (becomesKeyOnlyIfNeeded), and AppKit gives a click in a window that is not key only to a view that accepts the first mouse;
// many plug-in views do not, so every click was swallowed. A click on such a view makes the panel key first (it stays
// non-activating: the app stays in front, and keys still reach the page through the key monitor).
- (void)sendEvent:(NSEvent*)e {
    const NSEventType t = e.type;
    const bool rolls = t == NSEventTypeKeyDown || t == NSEventTypeScrollWheel;   // many in a row: told once a second
    if (rolls || t == NSEventTypeLeftMouseDown || t == NSEventTypeRightMouseDown || t == NSEventTypeOtherMouseDown || t == NSEventTypeLeftMouseUp) {
        for (auto& kv : gOpen) {
            if (kv.second.win != self) continue;
            if (rolls && kv.second.handAt > 0 && e.timestamp - kv.second.handAt < 1) break;
            if (rolls) kv.second.handAt = e.timestamp;
            const std::string key = kv.first;
            al::plugUiHand(key);
            break;
        }
    }
    if (!self.isKeyWindow && (t == NSEventTypeLeftMouseDown || t == NSEventTypeRightMouseDown || t == NSEventTypeOtherMouseDown)) {
        NSView* cv = self.contentView;
        NSView* sup = cv.superview ? cv.superview : cv;   // hitTest takes a point in the view's superview
        NSView* hit = cv ? [cv hitTest:[sup convertPoint:e.locationInWindow fromView:nil]] : nil;
        if (!hit || ![hit acceptsFirstMouse:e]) [self makeKeyWindow];
    }
    [super sendEvent:e];
}
- (BOOL)canBecomeKeyWindow { return YES; }
- (BOOL)canBecomeMainWindow { return NO; }
- (void)keyDown:(NSEvent*)e { (void)e; }
- (void)keyUp:(NSEvent*)e { (void)e; }
@end

namespace {
NSWindow* makePanel(NSRect content) {
    ALPlugPanel* p = [[ALPlugPanel alloc] initWithContentRect:content styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                                      backing:NSBackingStoreBuffered defer:NO];
    p.releasedWhenClosed = NO;
    p.floatingPanel = YES;              // above the app's windows (hidden whenever the app is not in front, plugUiApp)
    p.becomesKeyOnlyIfNeeded = YES;     // key only for typing into the plug-in; a knob click leaves the keyboard with the app
    p.hidesOnDeactivate = NO;           // the engine is never the active app: the shell says when to hide
    p.acceptsMouseMovedEvents = YES;    // task VPW: hover in the plug-in (knob highlights, tooltips)
    p.hasShadow = NO;                   // the page's frame draws the edge
    p.backgroundColor = NSColor.blackColor;
    p.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorMoveToActiveSpace;
    return p;
}
}  // namespace

@interface ALPlugWinDelegate : NSObject <NSWindowDelegate> {
@public
    std::string key;
}
@end
@implementation ALPlugWinDelegate
- (BOOL)windowShouldClose:(NSWindow*)w {
    (void)w;
    auto it = gOpen.find(key);
    std::function<void()> cb = it != gOpen.end() ? it->second.onClosed : nullptr;
    closeOne(key);
    if (cb) cb();
    return NO;   // closeOne has already taken it off the screen
}
- (void)windowDidResize:(NSNotification*)n {   // task NB N1 part 2: the page's hole follows a plug-in that resized itself
    (void)n;
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.panel || !gSizeSink) return;
    NSSize s = it->second.win.contentView.frame.size;
    gSizeSink(key, (int)s.width, (int)s.height);
}
- (void)windowDidResignKey:(NSNotification*)n {
    (void)n; releaseHeld();
    // task VSB: the app was kept in front only for this panel's sake; once the keyboard has settled elsewhere, the shell's word counts
    if (gAppWant) return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(250 * NSEC_PER_MSEC)), dispatch_get_main_queue(), ^{
        if (gAppWant || anyPanelKey() || !gAppShown) return;
        gAppShown = false;
        for (auto& kv : gOpen) panelShow(kv.second);
    });
}
@end

namespace {
bool ourWindow(NSWindow* w) {
    if (!w) return false;
    for (auto& kv : gOpen) if (kv.second.win == w) return true;
    return false;
}
// the plug-in edits text (a name, a value typed in): its keys stay its own
bool pluginTypes(NSWindow* w) {
    NSResponder* r = w.firstResponder;
    if (!r) return false;
    if ([r isKindOfClass:[NSText class]]) return true;   // the field editor and every NSTextView
    if ([r isKindOfClass:[NSTextField class]]) return true;
    return false;
}
unsigned modsOf(NSEventModifierFlags f) {
    return ((f & NSEventModifierFlagShift) ? 1u : 0u) | ((f & NSEventModifierFlagControl) ? 2u : 0u) | ((f & NSEventModifierFlagOption) ? 4u : 0u) |
           ((f & NSEventModifierFlagCommand) ? 8u : 0u) | ((f & NSEventModifierFlagCapsLock) ? 16u : 0u);
}
NSEventModifierFlags flagOfModifierKey(int vk) {
    switch (vk) {
        case 0x38: case 0x3C: return NSEventModifierFlagShift;
        case 0x3B: case 0x3E: return NSEventModifierFlagControl;
        case 0x3A: case 0x3D: return NSEventModifierFlagOption;
        case 0x36: case 0x37: return NSEventModifierFlagCommand;
        case 0x39: return NSEventModifierFlagCapsLock;
        default: return 0;
    }
}
NSEvent* onKey(NSEvent* ev) {
    NSWindow* w = ev.window;
    if (!gKeySink || !ourWindow(w)) return ev;
    al::PlugKey k; k.vk = (int)ev.keyCode; k.mods = modsOf(ev.modifierFlags);
    if (ev.type == NSEventTypeFlagsChanged) {
        const NSEventModifierFlags f = flagOfModifierKey(k.vk);
        if (!f) return ev;
        k.down = (ev.modifierFlags & f) != 0;
        if (k.down) gHeld.insert(k.vk); else if (!gHeld.erase(k.vk)) return ev;
        gKeySink(k);
        return ev;
    }
    k.down = ev.type == NSEventTypeKeyDown;
    if (k.down) {
        if ((k.mods & 8u) && k.vk == 0x0D && !(k.mods & 7u)) {   // Command-W: close this plug-in window
            if ([w.delegate respondsToSelector:@selector(windowShouldClose:)]) [(id<NSWindowDelegate>)w.delegate windowShouldClose:w];   // a borderless panel has no close button for performClose
            return nil;
        }
        if (pluginTypes(w)) return ev;
        k.rep = [ev isARepeat];
        NSString* c = ev.charactersIgnoringModifiers;   // Shift and the keyboard layout applied, Command, Control and Option not
        if (c) k.chars = c.UTF8String ?: "";
        gHeld.insert(k.vk);
    } else if (!gHeld.erase(k.vk)) return ev;
    gKeySink(k);
    return ev;   // the plug-in sees it too (its own shortcuts); one it does not use ends quietly at ALPlugWindow
}
}  // namespace

namespace al {

int plugUiMain(const std::function<int()>& body) {
    const char* no = getenv("AL_ENGINE_NO_UI");
    if (no && *no && *no != '0') return body();
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        // task RN (5 Dec 2026): the plug-in host belongs to "Fortuan 4:2:1 Alpha": its name and the Fortuan icon (bin/fortuan-icon.png,
        // next to this executable) wherever macOS shows it (Force Quit, a plug-in window's switcher); still no Dock icon (accessory).
        @try {
            [[NSProcessInfo processInfo] setProcessName:@"Fortuan 4:2:1 Alpha Plug-in Host"];
            NSString* exe = [[NSBundle mainBundle] executablePath];
            NSString* png = exe ? [[exe stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"fortuan-icon.png"] : nil;
            NSImage* icon = png ? [[NSImage alloc] initWithContentsOfFile:png] : nil;
            if (icon) [NSApp setApplicationIconImage:icon];
        } @catch (NSException* e) { /* the name and the icon are a nicety */ }
        gLoop = true;
        gKeyMon = [NSEvent addLocalMonitorForEventsMatchingMask:(NSEventMaskKeyDown | NSEventMaskKeyUp | NSEventMaskFlagsChanged)
                                                       handler:^NSEvent*(NSEvent* ev) { return onKey(ev); }];
        std::function<int()> b = body;
        std::thread([b] {
            const int rc = b();
            fflush(stdout); fflush(stderr);
            _exit(rc);   // the command loop has shut everything down; the window loop never returns by itself
        }).detach();
        [NSApp run];
    }
    return 0;
}

// calls for the main thread wait in a list of their own, so a main thread that waits for the engine (plugUiPump) can run
// them without running the window loop
namespace {
struct UiCall { const std::function<void()>* f; bool done = false; };
std::mutex gCallM;
std::condition_variable gCallC;   // a call came, or one is done
std::deque<UiCall*> gCalls;
void runCalls() {
    for (;;) {
        UiCall* c;
        { std::lock_guard<std::mutex> g(gCallM); if (gCalls.empty()) return; c = gCalls.front(); gCalls.pop_front(); }
        (*c->f)();
        { std::lock_guard<std::mutex> g(gCallM); c->done = true; }
        gCallC.notify_all();
    }
}
}  // namespace

void plugUiSync(const std::function<void()>& f) {
    if (!gLoop.load() || [NSThread isMainThread]) { f(); return; }
    UiCall c{&f};
    { std::lock_guard<std::mutex> g(gCallM); gCalls.push_back(&c); }
    gCallC.notify_all();
    dispatch_async(dispatch_get_main_queue(), ^{ runCalls(); });
    std::unique_lock<std::mutex> l(gCallM);
    gCallC.wait(l, [&] { return c.done; });
}

void plugUiPump(int ms) {
    if (![NSThread isMainThread]) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); return; }
    { std::unique_lock<std::mutex> l(gCallM); gCallC.wait_for(l, std::chrono::milliseconds(ms), [] { return !gCalls.empty(); }); }
    @autoreleasepool { runCalls(); }
}

void plugUiPost(std::function<void()> f) {
    dispatch_async(dispatch_get_main_queue(), ^{ @autoreleasepool { f(); } });
}

bool plugUiWindows() { return gLoop.load(); }

// task NUI13: Fortuan Native runs [NSApp run] itself; its main thread is the plug-ins' UI thread (no key monitor: the
// app's own key handling stays as it is; no activation policy change: the app keeps its Dock icon)
void plugUiAttach() {
    if (gLoop.load() || ![NSThread isMainThread]) return;
    const char* no = getenv("AL_ENGINE_NO_UI");
    if (no && *no && *no != '0') return;
    gLoop = true;
    NSNotificationCenter* nc = NSNotificationCenter.defaultCenter;
    [nc addObserverForName:NSWindowWillBeginSheetNotification object:nil queue:nil usingBlock:^(NSNotification* n) {
        NSWindow* w = n.object;
        for (auto& kv : gOpen) if (kv.second.win == w) return;   // a plug-in's own dialog
        gSheetOn = w;
        for (auto& kv : gOpen) if (kv.second.panel && kv.second.win.visible) panelFront(kv.second.win);
    }];
    [nc addObserverForName:NSWindowDidEndSheetNotification object:nil queue:nil usingBlock:^(NSNotification* n) {
        if (n.object != gSheetOn) return;
        gSheetOn = nil;
        for (auto& kv : gOpen) panelShow(kv.second);
    }];
}

bool plugUiOpen(const std::string& key, const std::string& title, std::shared_ptr<PluginInstance> p, std::function<void()> onClosed,
                int& w, int& h, std::string& err, bool inApp) {
    if (!gLoop.load()) { err = "the engine runs without windows (AL_ENGINE_NO_UI)"; return false; }
    if (!p) { err = "no such plug-in"; return false; }
    auto it = gOpen.find(key);
    if (it != gOpen.end() && it->second.panel) {   // task NB N1 part 2: an in-app panel comes to the front where its frame is
        panelShow(it->second);
        NSSize s = it->second.win.contentView.frame.size; w = (int)s.width; h = (int)s.height;
        return true;
    }
    if (it != gOpen.end()) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
        [it->second.win makeKeyAndOrderFront:nil];
        NSSize s = it->second.win.contentView.frame.size; w = (int)s.width; h = (int)s.height;
        return true;
    }
    NSRect fr = NSMakeRect(0, 0, 600, 400);
    NSWindow* win = inApp ? makePanel(fr) : [[ALPlugWindow alloc] initWithContentRect:fr styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                  backing:NSBackingStoreBuffered defer:NO];
    win.releasedWhenClosed = NO;
    win.title = [NSString stringWithUTF8String:title.c_str()] ?: @"Plug-in";
    if (!inApp) {
        win.level = NSFloatingWindowLevel;
        win.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorMoveToActiveSpace;
    }
    NSView* content = [[NSView alloc] initWithFrame:fr];   // task VPW: the plug-in's parent sits inside, so it can be zoomed
    NSView* host = [[NSView alloc] initWithFrame:fr];
    host.autoresizesSubviews = NO;   // a zoom makes the host bigger, not the plug-in's view in it
    [content addSubview:host];
    win.contentView = content;
    w = 0; h = 0;
    // the plug-in resized its view: the window it is in now (a floating window may have become a panel) takes that size;
    // a panel keeps its top-left corner where the page's hole is
    const std::string k0 = key;
    const bool ok = p->openEditor((__bridge void*)host, w, h, [k0](int nw, int nh) {
        if (nw <= 0 || nh <= 0) return;
        auto i = gOpen.find(k0);
        if (i == gOpen.end() || !i->second.win) return;
        applySize(i->second, nw, nh);   // task VPW: at the zoom the user set
    }, err);
    if (!ok) { [win close]; if (err.empty()) err = "the plug-in did not open its window"; return false; }
    if (w > 0 && h > 0) { [win setContentSize:NSMakeSize(w, h)]; [host setFrame:NSMakeRect(0, 0, w, h)]; }
    if (inApp) {   // task NB N1 part 2: hidden until the page sends where its hole is
        ALPlugWinDelegate* d = [ALPlugWinDelegate new];
        d->key = key;
        win.delegate = d;
        OpenWin o; o.win = win; o.delegate = d; o.p = p; o.onClosed = std::move(onClosed); o.panel = true;
        o.host = host; o.vw = w > 0 ? w : 600; o.vh = h > 0 ? h : 400;
        gOpen[key] = o;
        return true;
    }
    // centred on the screen with the pointer, each next one a little lower and to the right
    NSScreen* scr = NSScreen.mainScreen;
    for (NSScreen* s in NSScreen.screens) if (NSMouseInRect(NSEvent.mouseLocation, s.frame, NO)) { scr = s; break; }
    NSRect vis = scr.visibleFrame, pf = win.frame;
    const CGFloat off = (CGFloat)(24 * (gCascade++ % 8));
    CGFloat x = NSMidX(vis) - pf.size.width / 2 + off, y = NSMidY(vis) - pf.size.height / 2 - off;
    if (x + pf.size.width > NSMaxX(vis)) x = NSMaxX(vis) - pf.size.width;
    if (x < NSMinX(vis)) x = NSMinX(vis);
    if (y < NSMinY(vis)) y = NSMinY(vis);
    if (y + pf.size.height > NSMaxY(vis)) y = NSMaxY(vis) - pf.size.height;
    [win setFrameOrigin:NSMakePoint(x, y)];
    ALPlugWinDelegate* d = [ALPlugWinDelegate new];
    d->key = key;
    win.delegate = d;
    OpenWin o; o.win = win; o.delegate = d; o.p = p; o.onClosed = std::move(onClosed);
    o.host = host; o.vw = w > 0 ? w : 600; o.vh = h > 0 ? h : 400;
    gOpen[key] = o;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    if (!gBehind) [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
    if (!gBehind) [win makeKeyAndOrderFront:nil];
    return true;
}

int plugUiBehind(bool behind) {
    gBehind = behind; int n = 0;
    for (auto& kv : gOpen) {
        NSWindow* w = kv.second.win; if (!w) continue;
        if (kv.second.panel) { const bool was = w.visible; panelShow(kv.second); n += was != (bool)w.visible; continue; }
        if (behind) { if (w.visible) { [w orderOut:nil]; n++; } }
        else if (!w.visible && !w.miniaturized) { [w orderFrontRegardless]; n++; }
    }
    return n;
}

void plugUiKeySink(std::function<void(const PlugKey&)> sink) {
    plugUiSync([&] { gKeySink = std::move(sink); });
}

void plugUiSizeSink(std::function<void(const std::string&, int, int)> sink) {
    plugUiSync([&] { gSizeSink = std::move(sink); });
}

// The panel is see-through where the app shows something over it. Clicks go to the app meanwhile: one beside an open menu
// closes it, one on the plug-in brings its window back to the front.
static void cutPanel(OpenWin& o, const std::string& cuts) {
    NSView* v = o.win.contentView;
    const double H = v.bounds.size.height;
    if (o.cuts == cuts && (cuts.empty() || o.cutH == H)) return;
    o.cuts = cuts; o.cutH = H;
    const std::vector<PlugCut> cs = plugCutsApart(plugCuts(cuts));
    const bool any = !cs.empty();
    o.win.ignoresMouseEvents = any;
    o.win.opaque = !any;
    o.win.backgroundColor = any ? NSColor.clearColor : NSColor.blackColor;
    if (!any) { v.layer.mask = nil; return; }
    v.wantsLayer = YES;
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathAddRect(p, nullptr, CGRectMake(0, 0, 16384, 16384));   // (it may get bigger under an open menu)
    for (const PlugCut& c : cs) {
        const CGRect r = CGRectMake(c.x, H - c.y - c.h, c.w, c.h);
        const double k = c.round ? std::min({kPlugCutRound, c.w / 2, c.h / 2}) : 0;
        CGPathAddRoundedRect(p, nullptr, r, k, k);
    }
    CAShapeLayer* m = [CAShapeLayer layer];
    m.fillRule = kCAFillRuleEvenOdd;
    m.path = p;
    CGPathRelease(p);
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    v.layer.mask = m;
    [CATransaction commit];
}

// task NB N1 part 2: a floating window moves into an in-app panel (the plug-in's view goes with it, still open)
static void toPanel(OpenWin& o) {
    NSWindow* old = o.win;
    NSView* host = old.contentView;
    const NSSize s = host.frame.size;
    NSWindow* p = makePanel(NSMakeRect(0, 0, s.width, s.height));
    p.title = old.title;
    if (old.isKeyWindow) releaseHeld();
    old.delegate = nil;
    [old orderOut:nil];
    old.contentView = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, s.width, s.height)];
    p.contentView = host;
    p.delegate = o.delegate;
    [old close];
    o.win = p; o.panel = true; o.placed = false; o.wantShow = false;
}

// Melodyne, given a size before its panel was on screen, came out black but for a strip in a corner; the first pull at the window's
// corner cured it (Ilja's Mac mini, 23 Dec 2026). So a plug-in that was sized out of sight gets its size once more when it is seen: one
// point less, then the size itself, because the same size twice changes nothing. Not when it was given another size meanwhile.
// The same after a pull at the corner, once it rests: Melodyne at a scale of 50 % kept its picture at a size from the middle of the
// pull, with black strips, until its window was opened again (Mac mini, 24 Dec 2026).
static void sizeAgain(const std::string& k0) {
    const std::string key = k0;   // a copy: the blocks below run later
    auto it = gOpen.find(key);
    if (it == gOpen.end()) return;
    NSWindow* __weak was = it->second.win;
    const int w = it->second.vw, h = it->second.vh;
    const unsigned no = it->second.sizeNo;
    for (int step = 0; step < 2; ++step)
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)((200 + 60 * step) * NSEC_PER_MSEC)), dispatch_get_main_queue(), ^{
            auto i = gOpen.find(key);
            if (i == gOpen.end() || !was || i->second.win != was || i->second.sizeNo != no) return;
            // (one that keeps its proportions may have answered the first step with a few points less both ways)
            if (std::abs(i->second.vw - w) > 4 * step || std::abs(i->second.vh - h) > 4 * step) return;
            OpenWin& o = i->second;
            if (!o.p || !o.host || !o.p->editorCanResize()) return;
            int nw = w, nh = step ? h : h - 1;
            if (!o.p->resizeEditor(nw, nh)) return;
            for (NSView* v in o.host.subviews) { [v setFrame:NSMakeRect(0, 0, nw, nh)]; [v setNeedsDisplay:YES]; }
            if (step && (nw != o.vw || nh != o.vh)) applySize(o, nw, nh);
        });
}

bool plugUiFrame(const std::string& key, const PlugFrame& f, int& w, int& h, std::string& err) {
    if (!plugFrameOk(f, err)) return false;
    auto it = gOpen.find(key);
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    if (!o.panel) toPanel(o);
    NSScreen* prim = NSScreen.screens.firstObject;   // the screen with the menu bar: the origin of both coordinate systems
    const double H = prim ? prim.frame.size.height : 0;
    [o.win setFrameTopLeftPoint:NSMakePoint(f.x, plugFrameTopMac(f.y, H))];
    o.placed = true; o.wantShow = f.show;
    cutPanel(o, f.cuts);
    panelShow(o);
    if (o.sizedHidden && o.win.visible) { o.sizedHidden = false; sizeAgain(key); }
    NSSize s = o.win.contentView.frame.size; w = (int)s.width; h = (int)s.height;
    return true;
}

// task VF: the page's corner grip resizes a plug-in that allows it; the panel's top-left corner stays on the page's hole
bool plugUiResize(const std::string& key, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    if (!o.p || !o.host) { err = "this plug-in's window is not open"; return false; }
    // task VPW: a plug-in that resizes is asked for the size itself (onSize, within its checkSizeConstraint), at the zoom the
    // tab's menu set: more of it shows, and it keeps what it takes (HALion: the width). One that keeps its own size is zoomed by
    // the grip instead, as a whole, the same both ways (0.5 to 3). The zoom menu (plugUiZoom) sets the zoom for both kinds.
    const double z0 = o.zoom > 0 ? o.zoom : 1;
    int vw = o.vw > 0 ? o.vw : w, vh = o.vh > 0 ? o.vh : h;
    if (o.p->editorCanResize()) {
        int nw = std::max(1, (int)std::lround(w / z0)), nh = std::max(1, (int)std::lround(h / z0));
        if (!o.p->resizeEditor(nw, nh)) { err = "the plug-in did not take that size"; return false; }
        for (NSView* v in o.host.subviews) [v setFrame:NSMakeRect(0, 0, nw, nh)];
        applySize(o, nw, nh);
        ++o.sizeNo;
        if (!o.win.visible) o.sizedHidden = true; else sizeAgain(key);
        NSSize sz = o.win.contentView.frame.size; w = (int)sz.width; h = (int)sz.height;
        return true;
    }
    if (vw < 1 || vh < 1) { err = "the plug-in has no size"; return false; }
    // the side the grip moved more decides the zoom (a sideways drag zooms as much as a downward one)
    const double zw = (double)w / vw, zh = (double)h / vh;
    double z = std::fabs(zw - z0) >= std::fabs(zh - z0) ? zw : zh;
    if (std::fabs(z - 1) < 0.03) z = 1;   // a pixel or two off: no zoom (sharp)
    o.zoom = std::max(0.5, std::min(3.0, z));
    applySize(o, vw, vh);
    NSSize sz = o.win.contentView.frame.size; w = (int)sz.width; h = (int)sz.height;
    return true;
}

// task VPW: the zoom menu on the window's tab: the plug-in's own size times zoom, its top-left corner stays
bool plugUiZoom(const std::string& key, double zoom, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !it->second.host) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    o.zoom = std::max(0.5, std::min(3.0, zoom));
    applySize(o, o.vw, o.vh);
    NSSize sz = o.win.contentView.frame.size; w = (int)sz.width; h = (int)sz.height;
    return true;
}
double plugUiZoomOf(const std::string& key) {
    auto it = gOpen.find(key);
    return it != gOpen.end() && it->second.zoom > 0 ? it->second.zoom : 1;
}

bool plugUiSnapSpot(const std::string& key, PlugSnapSpot& s, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !it->second.host || !it->second.win.visible) { err = "this plug-in's window is not in view"; return false; }
    if (!it->second.cuts.empty()) { err = kPlugCovered; return false; }
    if (@available(macOS 14.4, *)) {
        NSView* h = it->second.host;
        const NSRect r = [h convertRect:h.bounds toView:nil];
        s.window = (unsigned long)it->second.win.windowNumber;
        s.x = r.origin.x; s.y = it->second.win.frame.size.height - NSMaxY(r); s.w = r.size.width; s.h = r.size.height;
    }
    return true;
}

bool plugUiSnap(const std::string& key, const std::string& file, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !it->second.host || !it->second.win.visible) { err = "this plug-in's window is not in view"; return false; }
    if (!it->second.cuts.empty()) { err = kPlugCovered; return false; }
    return plugSnapView((__bridge void*)it->second.host, it->second.vw, it->second.vh, file, err);
}

// task VPW: every open plug-in can be made bigger or smaller (its own resize, or the zoom)
bool plugUiCanResize(const std::string& key) {
    auto it = gOpen.find(key);
    return it != gOpen.end() && it->second.p && it->second.host;
}
bool plugUiHasRoom(const std::string& key) {
    auto it = gOpen.find(key);
    return it != gOpen.end() && it->second.p && it->second.p->editorCanResize();
}

int plugUiApp(bool shown) {
    gAppWant = shown;
    gAppShown = shown || anyPanelKey();   // task VSB: a click into a panel is not the app going to the background
    int n = 0;
    for (auto& kv : gOpen) {
        if (!kv.second.panel || !kv.second.win) continue;
        const bool was = kv.second.win.visible; panelShow(kv.second); n += was != (bool)kv.second.win.visible;
    }
    return n;
}

bool plugUiClose(const std::string& key) {
    if (!gOpen.count(key)) return false;
    closeOne(key);
    return true;
}

void plugUiCloseAll() {
    std::vector<std::string> keys = plugUiOpenKeys();
    for (auto& k : keys) closeOne(k);
}

std::vector<std::string> plugUiOpenKeys() {
    std::vector<std::string> k;
    for (auto& kv : gOpen) k.push_back(kv.first);
    return k;
}

}  // namespace al
