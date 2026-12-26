// Fortuan Native (task NUI stage 3): the Mac platform layer. Cocoa window, ONE CAMetalLayer per window that Skia (Ganesh,
// Metal) draws into, a display link per window (CADisplayLink on macOS 14+, follows ProMotion up to 120 Hz; CVDisplayLink
// before that), paused whenever the app core has nothing to draw. Input: mouse, trackpad scroll with phases and momentum,
// pinch, keyboard + text input (NSTextInputClient, so input methods work), native menu bar, full screen, high-DPI,
// clipboard, open dialog, file drag and drop. Settings in ~/Library/Application Support/Fortuan Native (never the
// Electron app's folder); bundle id com.fortuan.421.native, so both apps install side by side.
//   "Fortuan Native.app/Contents/MacOS/Fortuan Native" --selftest <dir>   offscreen Metal check (CI), no window
//   ... --selftest-window <dir>                                            opens the window, runs 4 s, writes fps
#import <ApplicationServices/ApplicationServices.h>
#import <Cocoa/Cocoa.h>
#import <ColorSync/ColorSync.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreVideo/CoreVideo.h>
#import <MediaAccessibility/MediaAccessibility.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <signal.h>
#include <spawn.h>
#include <crt_externs.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

#include "fn_version.h"
#include "fn_preview.h"
#include "core/app_core.h"
#include "core/safe_text.h"
#include "places/scan.h"
#include "core/sound_page.h"
#include "frame/relaunch.h"
#include "core/shader_cache.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"
#include "include/gpu/GpuTypes.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/mtl/GrMtlBackendContext.h"
#include "include/gpu/ganesh/mtl/GrMtlBackendSurface.h"
#include "include/gpu/ganesh/mtl/GrMtlDirectContext.h"
#include "include/gpu/ganesh/mtl/GrMtlTypes.h"
#include "platform/fontmgr.h"
#include "frame/update_install.h"
#include "bench/b1.h"
#include "platform/gpu_selftest.h"
#include "platform/input_devices.h"
#include "platform/window_place.h"

#ifdef FN_PREVIEW  // the live preview app (tools/native-app/preview_mac.sh): beside the installed Fortuan, never mixed with it
#define FN_APP_NAME "Fortuan Preview"
#else
#define FN_APP_NAME "Fortuan Native"
#endif

// The Mac's volume keys while Fortuan is in front and plays through Bluetooth (SoundPage::volumeKey says why). A tap on the
// system's own key events only (event type 14, never typing), on the main run loop; it needs the Accessibility permission.
// It exists only while it is wanted and the app is in front.
class VolumeKeys {
 public:
  std::function<bool(int dir, bool fine)> press;  // true = used
  void want(bool on) { fWant = on; update(); }
  void front(bool on) { fFront = on; update(); }
  ~VolumeKeys() { stop(); }

 private:
  static constexpr CGEventType kSystemDefined = (CGEventType)14;  // NX_SYSDEFINED
  void update() {
    if (!fWant || !fFront || !AXIsProcessTrusted()) { stop(); return; }
    if (fTap) return;
    fTap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, CGEventMaskBit(kSystemDefined), &VolumeKeys::seen, this);
    if (!fTap) return;
    fSource = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, fTap, 0);
    CFRunLoopAddSource(CFRunLoopGetMain(), fSource, kCFRunLoopCommonModes);
    CGEventTapEnable(fTap, true);
  }
  void stop() {
    if (!fTap) return;
    CGEventTapEnable(fTap, false);
    CFRunLoopRemoveSource(CFRunLoopGetMain(), fSource, kCFRunLoopCommonModes);
    CFMachPortInvalidate(fTap);
    CFRelease(fSource);
    CFRelease(fTap);
    fTap = nullptr;
    fSource = nullptr;
    fHeld = 0;
  }
  static CGEventRef seen(CGEventTapProxy, CGEventType type, CGEventRef e, void* self) {
    VolumeKeys& k = *static_cast<VolumeKeys*>(self);
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {  // the app was busy for a moment
      if (k.fTap) CGEventTapEnable(k.fTap, true);
      return e;
    }
    if (type != kSystemDefined) return e;
    @autoreleasepool {
      NSEvent* n = [NSEvent eventWithCGEvent:e];
      return n && n.type == NSEventTypeSystemDefined && n.subtype == 8 && k.used(n.data1, n.modifierFlags) ? nullptr : e;
    }
  }
  bool used(NSInteger data, NSEventModifierFlags mods) {
    const int key = (int)((data & 0xFFFF0000) >> 16), state = (int)((data & 0xFF00) >> 8);  // colour: none, a bit mask
    const int dir = key == 0 ? 1 : key == 1 ? -1 : 0;  // NX_KEYTYPE_SOUND_UP and _DOWN; mute stays the Mac's
    if (!dir) return false;
    if (state != 0xA) {  // let go: it goes where its press went
      const bool ours = fHeld == dir;
      if (ours) fHeld = 0;
      return ours;
    }
    const bool shift = mods & NSEventModifierFlagShift, option = mods & NSEventModifierFlagOption;
    if ((option && !shift) || muted() || !press || !press(dir, shift && option)) return false;  // Option alone opens the Mac's Sound settings
    fHeld = dir;
    return true;
  }
  static bool muted() {  // then the Mac should have the key: it brings the sound back
    AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0};
    AudioDeviceID dev = 0;
    UInt32 n = sizeof dev, on = 0;
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &n, &dev) != noErr) return false;
    a = {kAudioDevicePropertyMute, kAudioDevicePropertyScopeOutput, 0};
    n = sizeof on;
    return AudioObjectHasProperty(dev, &a) && AudioObjectGetPropertyData(dev, &a, 0, nullptr, &n, &on) == noErr && on;
  }
  CFMachPortRef fTap = nullptr;
  CFRunLoopSourceRef fSource = nullptr;
  bool fWant = false, fFront = false;
  int fHeld = 0;  // the key whose press was used
};

@class FNView;

namespace {

double nowSec() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

uint32_t modsOf(NSEventModifierFlags f) {
  uint32_t m = 0;
  if (f & NSEventModifierFlagShift) m |= fn::kShift;
  if (f & NSEventModifierFlagControl) m |= fn::kCtrl;
  if (f & NSEventModifierFlagOption) m |= fn::kAlt;
  if (f & NSEventModifierFlagCommand) m |= fn::kCmd;
  return m;
}

// the key's place on the keyboard (fn::KeyEvent::pos)
static uint8_t posOf(NSEvent* e) {
  static const uint8_t code[46] = {50, 18, 19, 20, 21, 23, 22, 26, 28, 25, 29, 27, 24, 12, 13, 14, 15, 17, 16, 32, 34, 31, 35, 33, 30,
                                   0, 1, 2, 3, 5, 4, 38, 40, 37, 41, 39, 6, 7, 8, 9, 11, 45, 46, 43, 47, 44};
  for (int i = 0; i < 46; ++i) if (code[i] == e.keyCode) return (uint8_t)(i + 1);
  return 0;
}
fn::Key keyOf(NSEvent* e) {
  switch (e.keyCode) {  // Carbon virtual key codes (kVK_*)
    case 53: return fn::Key::Escape;
    case 36: case 76: return fn::Key::Enter;
    case 48: return fn::Key::Tab;
    case 51: return fn::Key::Backspace;
    case 117: return fn::Key::Delete;
    case 49: return fn::Key::Space;
    case 123: return fn::Key::Left;
    case 124: return fn::Key::Right;
    case 125: return fn::Key::Down;
    case 126: return fn::Key::Up;
    case 115: return fn::Key::Home;
    case 119: return fn::Key::End;
    case 116: return fn::Key::PageUp;
    case 121: return fn::Key::PageDown;
    case 122: return fn::Key::F1;
    case 97: return fn::Key::F6;
    case 103: return fn::Key::F11;
    case 101: return fn::Key::F9;
    case 109: return fn::Key::F10;
    case 111: return fn::Key::F12;
    case 120: return fn::Key::F2;
    case 99: return fn::Key::F3;
    case 118: return fn::Key::F4;
    case 96: return fn::Key::F5;
    case 98: return fn::Key::F7;
    case 100: return fn::Key::F8;
    case 114: return fn::Key::Insert;  // Help / Insert
    case 105: return fn::Key::F13;
    case 107: return fn::Key::F14;
    case 113: return fn::Key::F15;
    case 106: return fn::Key::F16;
    case 64: return fn::Key::F17;
    case 79: return fn::Key::F18;
    case 80: return fn::Key::F19;
    case 90: return fn::Key::F20;
    default: break;
  }
  NSString* s = e.charactersIgnoringModifiers.lowercaseString;
  // a dead key, or a character that is no key: what stands there on an American keyboard
  const fn::Key there = e.keyCode == 42 ? fn::Key::Backslash : fn::keyAtPos(posOf(e));
  if (s.length != 1) return there;
  const unichar ch = [s characterAtIndex:0];
  if (ch == '+' || ch == '=') return fn::Key::Plus;
  if (ch == '-') return fn::Key::Minus;
  if (ch == ',') return fn::Key::Comma;
  if (ch == '.') return fn::Key::Period;
  if (ch == '`') return fn::Key::Grave;
  if (ch == '/' || ch == '?') return fn::Key::Slash;
  if (ch == ';') return fn::Key::Semicolon;
  if (ch == '\'') return fn::Key::Quote;
  if (ch == '[') return fn::Key::LeftBracket;
  if (ch == ']') return fn::Key::RightBracket;
  if (ch == '\\') return fn::Key::Backslash;
  const fn::Key k = ch < 128 ? fn::letterKey((char)ch) : fn::Key::Unknown;
  return k != fn::Key::Unknown ? k : there;
}
fn::Key padOf(NSEvent* e) {  // the numeric keypad
  switch (e.keyCode) {
    case 82: return fn::Key::Pad0;
    case 83: return fn::Key::Pad1;
    case 84: return fn::Key::Pad2;
    case 85: return fn::Key::Pad3;
    case 86: return fn::Key::Pad4;
    case 87: return fn::Key::Pad5;
    case 88: return fn::Key::Pad6;
    case 89: return fn::Key::Pad7;
    case 91: return fn::Key::Pad8;
    case 92: return fn::Key::Pad9;
    case 76: return fn::Key::PadEnter;
    case 69: return fn::Key::PadPlus;
    case 78: return fn::Key::PadMinus;
    case 67: return fn::Key::PadStar;
    case 75: return fn::Key::PadSlash;
    case 65: return fn::Key::PadPeriod;
    default: return fn::Key::Unknown;
  }
}

// never nil: AppKit throws on a nil title, and broken UTF-8 would give one
NSString* nsText(const std::string& s) { return [NSString stringWithUTF8String:fn::utf8::fix(s).c_str()] ?: @""; }

NSString* keyEquivalent(fn::Key k) {
  if (k == fn::Key::Plus) return @"=";
  if (k == fn::Key::Comma) return @",";
  if (k == fn::Key::Slash) return @"/";
  if (k == fn::Key::Period) return @".";
  if (k == fn::Key::Semicolon) return @";";
  if (k == fn::Key::Quote) return @"'";
  if (k == fn::Key::LeftBracket) return @"[";
  if (k == fn::Key::RightBracket) return @"]";
  if (k == fn::Key::Backslash) return @"\\";
  const char c = fn::keyChar(k);
  if (!c) return @"";
  const char lower[2] = {(char)((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c), 0};
  return [NSString stringWithUTF8String:lower];
}

fn::Phase phaseOf(NSEventPhase p) {
  if (p & NSEventPhaseBegan) return fn::Phase::Begin;
  if (p & (NSEventPhaseEnded | NSEventPhaseCancelled)) return fn::Phase::End;
  if (p & NSEventPhaseChanged) return fn::Phase::Change;
  return fn::Phase::None;
}

// The Metal device and queue shared by every window of the app; ONE Skia context.
struct Gpu {
  id<MTLDevice> device = nil;
  id<MTLCommandQueue> queue = nil;
  fn::ShaderCache shaders;  // ctx uses it: declared before it
  int warmed = 0;
  sk_sp<GrDirectContext> ctx;
  bool make() {
    device = MTLCreateSystemDefaultDevice();
    if (!device) return false;
    queue = [device newCommandQueue];
    GrMtlBackendContext bc;
    bc.fDevice.retain((__bridge GrMTLHandle)device);
    bc.fQueue.retain((__bridge GrMTLHandle)queue);
    GrContextOptions opts;
    opts.fPersistentCache = &shaders;
    ctx = GrDirectContexts::MakeMetal(bc, opts);
    return ctx != nullptr;
  }
  // the shaders kept from earlier runs, before the first frame (task ONE)
  void openShaders(const std::string& settingsDir) {
    shaders.open(settingsDir, std::string(device.name.UTF8String) + " " + NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String);
    warmed = shaders.warm(ctx.get(), 150);
  }
};
Gpu gGpu;

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// One window: its host services, its core, its surface and its frame clock.
class MacWindow : public fn::Host {
 public:
  NSWindow* window = nil;
  FNView* view = nil;
  CAMetalLayer* layer = nil;
  std::unique_ptr<fn::AppCore> core;
  sk_sp<SkFontMgr> fm = fn::makeSystemFontMgr();
  double lastFrame = -1;
  double gpuMs = -1;  // newest GPU time Skia reported (arrives a frame or two later)
  // selftest-window
  std::string selftestDir;
  double selftestStart = -1;
  std::string topCheck;
  std::string checkTop();

  void requestFrame() override;
  NSCursor* cursor = NSCursor.arrowCursor;
  void setCursor(fn::Cursor c) override {
    switch (c) {
      case fn::Cursor::Point: cursor = NSCursor.pointingHandCursor; break;
      case fn::Cursor::Text: cursor = NSCursor.IBeamCursor; break;
      case fn::Cursor::SizeH: cursor = NSCursor.resizeLeftRightCursor; break;
      case fn::Cursor::SizeV: cursor = NSCursor.resizeUpDownCursor; break;
      case fn::Cursor::Grab: case fn::Cursor::Move: cursor = NSCursor.openHandCursor; break;  // the Mac has no "move" shape
      case fn::Cursor::Grabbing: cursor = NSCursor.closedHandCursor; break;
      case fn::Cursor::Cross: cursor = NSCursor.crosshairCursor; break;
      case fn::Cursor::Copy: cursor = NSCursor.dragCopyCursor; break;
      case fn::Cursor::No: cursor = NSCursor.operationNotAllowedCursor; break;
      case fn::Cursor::Pen: case fn::Cursor::Curve: case fn::Cursor::Scissors: case fn::Cursor::Stretch: cursor = picture(c); break;
      default: cursor = NSCursor.arrowCursor;
    }
    [cursor set];
    [((NSView*)view).window invalidateCursorRectsForView:(NSView*)view];
  }
  NSCursor* pictures[fn::kOwnCursors] = {};
  NSCursor* picture(fn::Cursor c) {  // our own shapes, drawn once at twice the size (sharp on Retina)
    const int i = fn::ownCursor(c);
    if (i < 0 || i >= fn::kOwnCursors) return NSCursor.arrowCursor;
    NSCursor* __strong& made = pictures[i];
    if (made) return made;
    std::vector<uint32_t> px;
    int side = 0;
    float hx = 0, hy = 0;
    if (!fn::cursorPicture(c, 2, px, side, hx, hy)) return NSCursor.crosshairCursor;
    NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:side pixelsHigh:side bitsPerSample:8 samplesPerPixel:4
                                                                       hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:side * 4 bitsPerPixel:32];
    memcpy(rep.bitmapData, px.data(), px.size() * 4);
    rep.size = NSMakeSize(24, 24);
    NSImage* img = [[NSImage alloc] initWithSize:NSMakeSize(24, 24)];
    [img addRepresentation:rep];
    made = [[NSCursor alloc] initWithImage:img hotSpot:NSMakePoint(hx, hy)];
    return made;
  }
  void wakeFromThread() override;
  void setClipboardText(const std::string& s) override {
    NSPasteboard* pb = NSPasteboard.generalPasteboard;
    [pb clearContents];
    [pb setString:nsText(s) forType:NSPasteboardTypeString];
  }
  bool openUrl(const std::string& url) override {
    if (url.rfind("https://", 0) != 0) return false;
    NSURL* u = [NSURL URLWithString:nsText(url)];
    return u && [NSWorkspace.sharedWorkspace openURL:u];
  }
  std::string clipboardText() override {
    NSString* s = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
    return s ? std::string(s.UTF8String) : std::string();
  }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override {
    NSOpenPanel* p = [NSOpenPanel openPanel];
    p.allowsMultipleSelection = YES;
    p.canChooseDirectories = NO;
    auto cb = std::make_shared<std::function<void(std::vector<std::string>)>>(std::move(done));
    [p beginSheetModalForWindow:window
              completionHandler:^(NSModalResponse r) {
                std::vector<std::string> out;
                if (r == NSModalResponseOK)
                  for (NSURL* u in p.URLs) out.push_back(u.path.UTF8String);
                (*cb)(out);
              }];
  }
  void openFolderDialog(std::function<void(std::string)> done) override {
    NSOpenPanel* p = [NSOpenPanel openPanel];
    p.allowsMultipleSelection = NO;
    p.canChooseDirectories = YES;
    p.canChooseFiles = NO;
    p.canCreateDirectories = NO;
    p.prompt = @"Choose";
    auto cb = std::make_shared<std::function<void(std::string)>>(std::move(done));
    [p beginSheetModalForWindow:window
              completionHandler:^(NSModalResponse r) {
                (*cb)(r == NSModalResponseOK && p.URL ? std::string(p.URL.path.UTF8String) : std::string());
              }];
  }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override {
    NSSavePanel* p = [NSSavePanel savePanel];
    NSString* s = nsText(suggested);
    if ([s containsString:@"/"]) {
      p.directoryURL = [NSURL fileURLWithPath:s.stringByDeletingLastPathComponent isDirectory:YES];
      p.nameFieldStringValue = s.lastPathComponent;
    } else {
      p.nameFieldStringValue = s;
    }
    p.canCreateDirectories = YES;
    auto cb = std::make_shared<std::function<void(std::string)>>(std::move(done));
    [p beginSheetModalForWindow:window
              completionHandler:^(NSModalResponse r) {
                (*cb)(r == NSModalResponseOK && p.URL ? std::string(p.URL.path.UTF8String) : std::string());
              }];
  }
  std::function<void()> rebuildMenu;
  void menusChanged() override { if (rebuildMenu) rebuildMenu(); }
  void toggleFullScreen() override { [window toggleFullScreen:nil]; }

  // ---- no title bar: the system's own close, minimize and zoom buttons stand in the song tabs' row
  bool full = false;     // in full screen, or on the way there: macOS keeps the buttons in the bar it slides in
  float topH = 27;       // that row's height
  float buttonStep = 0;  // from one button to the next, as macOS had them
  static constexpr float kButtonsX = 10;
  NSArray<NSButton*>* buttons() {
    NSButton *c = [window standardWindowButton:NSWindowCloseButton], *m = [window standardWindowButton:NSWindowMiniaturizeButton],
             *z = [window standardWindowButton:NSWindowZoomButton];
    return c && m && z ? @[ c, m, z ] : @[];
  }
  fn::WindowTop windowTop() override {
    fn::WindowTop t;
    NSArray<NSButton*>* b = buttons();
    if (full || !b.count) return t;
    if (buttonStep <= 0) buttonStep = std::max(18.0, std::fabs(b[1].frame.origin.x - b[0].frame.origin.x));
    t.left = kButtonsX + 2 * buttonStep + b[2].frame.size.width + 8;
    return t;
  }
  void windowTopHeight(float h) override { topH = h; placeButtons(); }
  // macOS puts them back at its own place when the window changes size or state: again after each of those
  void placeButtons() {
    NSArray<NSButton*>* b = buttons();
    if (full || !b.count || buttonStep <= 0) return;
    NSView* bar = b[0].superview.superview;  // as high as the row, so that the buttons in its middle can be pressed
    if (!bar || !bar.superview) return;
    const NSRect f = NSMakeRect(0, bar.superview.bounds.size.height - topH, bar.superview.bounds.size.width, topH);
    if (!NSEqualRects(bar.frame, f)) bar.frame = f;
    for (NSUInteger i = 0; i < 3; ++i) {
      const NSPoint p = NSMakePoint(kButtonsX + i * buttonStep, std::round((topH - b[i].frame.size.height) / 2));
      if (!NSEqualPoints(b[i].frame.origin, p)) [b[i] setFrameOrigin:p];
    }
  }
  void setFull(bool on) {
    if (full == on) return;
    full = on;
    window.titlebarAppearsTransparent = !on;  // the bar that slides in over the tabs there is an ordinary one
    window.titleVisibility = on ? NSWindowTitleVisible : NSWindowTitleHidden;
    if (core) core->windowTopChanged();
    placeButtons();
  }

  // ---- the window opens where it was left
  bool keepsPlace = false, fullLater = false, placeWaits = false;
  fn::WindowPlace place;
  std::vector<fn::Display> displays() {
    std::vector<fn::Display> out;
    auto box = [](NSRect r) { return fn::Box{r.origin.x, r.origin.y, r.size.width, r.size.height}; };
    for (NSScreen* s in NSScreen.screens) {
      const CGDirectDisplayID id = [s.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
      std::string name = std::to_string(id);
      if (CFUUIDRef u = CGDisplayCreateUUIDFromDisplayID(id)) {  // the number can change from start to start, this does not
        NSString* t = CFBridgingRelease(CFUUIDCreateString(nullptr, u));
        name = t.UTF8String;
        CFRelease(u);
      }
      out.push_back({name, box(s.frame), box(s.visibleFrame)});
    }
    return out;
  }
  void keepPlace() {  // now
    placeWaits = false;
    if (!keepsPlace) return;
    const std::vector<fn::Display> d = displays();
    if (d.empty()) return;
    if (!full && !(window.styleMask & NSWindowStyleMaskFullScreen)) {
      const NSRect r = window.frame;
      place.box = {r.origin.x, r.origin.y, r.size.width, r.size.height};
    }
    place.full = full || fullLater;
    fn::writePlace(settingsDir(), fn::placeText(place, d));
  }
  void placeMoved() {  // soon: a drag moves the window many times a second
    if (!keepsPlace || placeWaits) return;
    placeWaits = true;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 2), dispatch_get_main_queue(), ^{ if (placeWaits) keepPlace(); });
  }
  void minimize() override { [window miniaturize:nil]; }
  // at the next turn of the event loop: a save panel that has just been answered is still on the window
  void quit() override { [NSApp performSelector:@selector(terminate:) withObject:nil afterDelay:0]; }
  void toFront() override {
    if (window.miniaturized) [window deminiaturize:nil];
    [NSApp unhide:nil];
    [window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
  }
  NSRect imeRect = NSMakeRect(40, 200, 10, 20);  // view points (flipped), from the focused text field's caret
  void setTextInputRect(float x, float y, float w, float h) override { imeRect = NSMakeRect(x, y, w, h); }
  std::string ownSettings;  // the self-tests' own settings folder: they must never touch the user's settings or crash marks
  std::string libraryDir() override {
    const std::string home = fn::places::homeFolder();
    return !ownSettings.empty() || home.empty() ? fn::Host::libraryDir() : home + "/Music/Fortuan/User Library";
  }
  std::string settingsDir() override {
    if (!ownSettings.empty()) {
      [NSFileManager.defaultManager createDirectoryAtPath:@(ownSettings.c_str()) withIntermediateDirectories:YES attributes:nil error:nil];
      return ownSettings;
    }
    NSURL* base = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
                                                       inDomains:NSUserDomainMask]
                      .firstObject;
    NSURL* d = [base URLByAppendingPathComponent:@FN_APP_NAME isDirectory:YES];
    [NSFileManager.defaultManager createDirectoryAtURL:d withIntermediateDirectories:YES attributes:nil error:nil];
    return d.path.UTF8String;
  }
  bool installed = false;  // the app as the user opened it (not a self-test): updates may replace it
#ifdef FN_PREVIEW
  std::string appPath() override { return {}; }  // the preview follows main by itself, the updater never replaces it
#else
  std::string appPath() override { return installed ? std::string(NSBundle.mainBundle.bundlePath.UTF8String) : std::string(); }
#endif
  bool moveToTrash(const std::string& path) override {
    @autoreleasepool {
      NSURL* u = [NSURL fileURLWithPath:@(path.c_str())];
      return [[[NSFileManager alloc] init] trashItemAtURL:u resultingItemURL:nil error:nil];
    }
  }
  bool appRunning(const std::string& path) override {
    NSURL* u = [NSURL fileURLWithPath:@(path.c_str())].URLByResolvingSymlinksInPath;
    for (NSRunningApplication* a in NSWorkspace.sharedWorkspace.runningApplications)
      if ([a.bundleURL.URLByResolvingSymlinksInPath.path isEqualToString:u.path]) return true;
    return false;
  }
  bool programRuns(const std::string& name) override {
    NSString* n = @(name.c_str());
    for (NSRunningApplication* a in NSWorkspace.sharedWorkspace.runningApplications)
      if ([a.bundleURL.lastPathComponent.stringByDeletingPathExtension isEqualToString:n]) return true;
    return false;
  }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "Metal"; }
#ifdef FN_PREVIEW
  std::string buildLabel() override { return FN_PREVIEW_LABEL; }  // the live preview's commit; the installed app has none
#endif
  std::vector<fn::MouseDevice> mice() override { return fn::platform::connectedMice(); }
  fn::KeyboardInfo keyboard() override { return fn::platform::connectedKeyboard(); }
  int systemDark() override {
    NSAppearanceName n = [NSApp.effectiveAppearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
    return [n isEqualToString:NSAppearanceNameDarkAqua] ? 1 : 0;
  }
  int reduceMotion() override { return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion ? 1 : 0; }
  int dimFlashing() override {
    if (@available(macOS 13.3, *)) return MADimFlashingLightsEnabled() ? 1 : 0;
    return -1;
  }
  void callLater(double seconds) override {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (core) core->timeUp(); });
  }
  id awake = nil;
  void keepAwake(bool on) override {
    if (on == (awake != nil)) return;
    if (on) awake = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated | NSActivityLatencyCritical | NSActivityIdleDisplaySleepDisabled
                                                                reason:@"The song plays or records"];
    else { [NSProcessInfo.processInfo endActivity:awake]; awake = nil; }
  }
  VolumeKeys keys;
  void volumeKeys(bool on) override {
    if (!selftestDir.empty()) return;
    if (!keys.press) keys.press = [this](int dir, bool fine) { return core && core->sound() && core->sound()->volumeKey(dir, fine); };
    keys.front(NSApp.active);
    keys.want(on);
  }
  bool volumeKeysAllowed() override { return AXIsProcessTrusted(); }
  void askVolumeKeys() override {
    if (selftestDir.empty()) AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt : @YES});
  }
  double displayHz() override {
    NSScreen* s = window.screen ?: NSScreen.mainScreen;
    if (@available(macOS 12.0, *)) return (double)s.maximumFramesPerSecond;
    return 60;
  }

  bool screenPoint(float x, float y, double& sx, double& sy) override {  // task NUI13: where a plug-in panel goes
    if (!window || !view) return false;
    NSView* v = (NSView*)view;  // FNView is only forward-declared here
    NSPoint w = [v convertPoint:NSMakePoint(x, y) toView:nil];  // the view is flipped: (x, y) is top-left based
    NSPoint p = [window convertPointToScreen:w];
    NSScreen* primary = NSScreen.screens.firstObject;
    if (!primary) return false;
    sx = p.x;
    sy = primary.frame.size.height - p.y;  // the engine turns it back (plugFrameTopMac)
    return true;
  }

  void render(double displayTime);
  void selftestStep(double now);
  void updateDrawableSize();
  bool halfRes = false;      // Settings > Performance > Half resolution, read once at start
  CGFloat renderScale = 1;   // pixels per point of the drawable
};

// ---------------------------------------------------------------------------------------------------------------
@interface FNView : NSView <NSTextInputClient>
@property(nonatomic) MacWindow* host;
@end

static CVReturn cvTick(CVDisplayLinkRef, const CVTimeStamp*, const CVTimeStamp*, CVOptionFlags, CVOptionFlags*, void*);

@implementation FNView {
  NSTrackingArea* _track;
  NSMutableAttributedString* _marked;
  CVDisplayLinkRef _cvLink;      // macOS 12-13
  id _caLink;                    // CADisplayLink, macOS 14+
  BOOL _cvTickQueued;
}

- (instancetype)initWithFrame:(NSRect)r {
  if ((self = [super initWithFrame:r])) {
    self.wantsLayer = YES;
    self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawDuringViewResize;
    _marked = [[NSMutableAttributedString alloc] init];
    [self registerForDraggedTypes:@[ NSPasteboardTypeFileURL ]];
  }
  return self;
}
- (CALayer*)makeBackingLayer {
  CAMetalLayer* l = [CAMetalLayer layer];
  l.device = gGpu.device;
  l.pixelFormat = MTLPixelFormatBGRA8Unorm;
  l.framebufferOnly = YES;
  l.opaque = YES;
  l.displaySyncEnabled = YES;
  l.maximumDrawableCount = 3;
  CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  l.colorspace = cs;
  CGColorSpaceRelease(cs);
  return l;
}
- (BOOL)wantsUpdateLayer { return YES; }
- (void)updateLayer { if (_host) _host->render(-1); }  // resize and first show draw at once
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }

// ---- frame clock ----
- (void)startClock {
  if (@available(macOS 14.0, *)) {
    if (!_caLink) {
      CADisplayLink* l = [self displayLinkWithTarget:self selector:@selector(caTick:)];
      [l addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
      _caLink = l;
      [self clockOfScreen];
    }
    ((CADisplayLink*)_caLink).paused = NO;
    return;
  }
  if (!_cvLink) {
    CVDisplayLinkCreateWithActiveCGDisplays(&_cvLink);
    CVDisplayLinkSetOutputCallback(_cvLink, &cvTick, (__bridge void*)self);
  }
  if (!CVDisplayLinkIsRunning(_cvLink)) CVDisplayLinkStart(_cvLink);
}
- (void)clockOfScreen {  // the link asks for the rate of the screen the window is on now: 60 on one, 240 on the next
  if (@available(macOS 14.0, *)) {
    if (!_caLink) return;
    const float hz = _host ? std::max(1.f, (float)_host->displayHz()) : 120.f;
    ((CADisplayLink*)_caLink).preferredFrameRateRange = CAFrameRateRangeMake(std::min(60.f, hz), hz, hz);
  }
}
- (void)stopClock {
  if (@available(macOS 14.0, *)) {
    if (_caLink) ((CADisplayLink*)_caLink).paused = YES;
    return;
  }
  if (_cvLink && CVDisplayLinkIsRunning(_cvLink)) CVDisplayLinkStop(_cvLink);
}
- (void)caTick:(id)link API_AVAILABLE(macos(14.0)) { [self tick]; }
static CVReturn cvTick(CVDisplayLinkRef, const CVTimeStamp*, const CVTimeStamp*, CVOptionFlags, CVOptionFlags*, void* me) {
  FNView* v = (__bridge FNView*)me;
  @synchronized(v) {
    if (v->_cvTickQueued) return kCVReturnSuccess;  // coalesce: never queue more than one tick
    v->_cvTickQueued = YES;
  }
  dispatch_async(dispatch_get_main_queue(), ^{
    @synchronized(v) { v->_cvTickQueued = NO; }
    [v tick];
  });
  return kCVReturnSuccess;
}
- (void)tick {
  if (!_host || !_host->core) return;
  double now = nowSec();
  if (!_host->core->needsFrame(now) && _host->selftestDir.empty()) {  // nothing changed: stop the clock, draw nothing
    [self stopClock];
    _host->lastFrame = -1;
    return;
  }
  if (!_host->core->frameDue(now)) return;  // Settings > Performance > Frame limit
  _host->render(now);
}
- (void)viewDidMoveToWindow {
  [super viewDidMoveToWindow];
  if (_caLink) {  // the display link follows the screen the window is on
    [(CADisplayLink*)_caLink invalidate];
    _caLink = nil;
  }
  if (self.window && _host) {
    _host->updateDrawableSize();
    [self startClock];
  }
}
- (void)viewDidChangeBackingProperties {
  [super viewDidChangeBackingProperties];
  if (_host) _host->updateDrawableSize();
}
- (void)viewDidChangeEffectiveAppearance {  // the Mac went light or dark
  [super viewDidChangeEffectiveAppearance];
  if (_host && _host->core) _host->core->systemLookChanged();
}
- (void)setFrameSize:(NSSize)s {
  [super setFrameSize:s];
  if (_host) {
    _host->updateDrawableSize();
    if (_host->core) _host->core->resized();
  }
}
- (void)viewWillStartLiveResize { _host->layer.presentsWithTransaction = YES; }  // no wobble while dragging the edge
- (void)viewDidEndLiveResize { _host->layer.presentsWithTransaction = NO; }

// ---- mouse ----
- (void)updateTrackingAreas {
  if (_track) [self removeTrackingArea:_track];
  _track = [[NSTrackingArea alloc]
      initWithRect:NSZeroRect
           options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
             owner:self
          userInfo:nil];
  [self addTrackingArea:_track];
  [super updateTrackingAreas];
}
- (void)ptr:(NSEvent*)e kind:(fn::PointerEvent::Kind)k button:(int)b {
  NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  fn::PointerEvent pe;
  pe.kind = k;
  pe.x = p.x;
  pe.y = p.y;
  pe.button = b;
  pe.clicks = (k == fn::PointerEvent::Down || k == fn::PointerEvent::Up) ? (int)e.clickCount : 0;
  pe.mods = modsOf(e.modifierFlags);
  if (k == fn::PointerEvent::Down) pe.held = (int)NSEvent.pressedMouseButtons;
  _host->core->pointer(pe);
}
// only the empty places of the song tabs' row move the window, never a tab or a button there (that is asked in mouseDown)
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)mouseDown:(NSEvent*)e {
  const NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  const bool drag = _host->core->windowPart(p.x, p.y) == fn::WindowPart::Drag;
  if (drag && e.clickCount == 2) {  // what System Settings says for a double-click on a title bar
    NSString* what = [NSUserDefaults.standardUserDefaults stringForKey:@"AppleActionOnDoubleClick"];
    if ([what isEqualToString:@"Minimize"]) [self.window performMiniaturize:nil];
    else if (![what isEqualToString:@"None"]) [self.window performZoom:nil];
    return;
  }
  [self ptr:e kind:fn::PointerEvent::Down button:0];
  if (!drag) return;
  [self ptr:e kind:fn::PointerEvent::Up button:0];  // the press closed an open menu or ended typing; the rest is the system's
  [self.window performWindowDragWithEvent:e];
}
- (void)mouseUp:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Up button:0]; }
- (void)mouseDragged:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Move button:0]; }
- (void)mouseMoved:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Move button:0]; }
- (void)mouseExited:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Leave button:0]; }
- (void)rightMouseDown:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Down button:1]; }
- (void)rightMouseUp:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Up button:1]; }
- (void)rightMouseDragged:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Move button:1]; }
// 2 = middle, 3 and up = the side buttons
static int buttonOf(NSEvent* e) { return (int)std::clamp<NSInteger>(e.buttonNumber, 2, 15); }
- (void)otherMouseDown:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Down button:buttonOf(e)]; }
- (void)otherMouseUp:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Up button:buttonOf(e)]; }
- (void)otherMouseDragged:(NSEvent*)e { [self ptr:e kind:fn::PointerEvent::Move button:buttonOf(e)]; }
- (void)scrollWheel:(NSEvent*)e {
  NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  fn::ScrollEvent se;
  se.x = p.x;
  se.y = p.y;
  se.precise = e.hasPreciseScrollingDeltas;
  const float k = se.precise ? 1.f : 16.f;  // wheel notches arrive in lines
  se.dx = e.scrollingDeltaX * k;
  se.dy = e.scrollingDeltaY * k;
  se.momentum = e.momentumPhase != NSEventPhaseNone;
  se.phase = phaseOf(se.momentum ? e.momentumPhase : e.phase);
  se.mods = modsOf(e.modifierFlags);
  _host->core->scroll(se);
}
- (void)magnifyWithEvent:(NSEvent*)e {
  NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  _host->core->pinch({(float)p.x, (float)p.y, (float)(1.0 + e.magnification), phaseOf(e.phase), modsOf(e.modifierFlags)});
}

// ---- keyboard and text input ----
- (void)keyDown:(NSEvent*)e {
  _host->core->capsLock((e.modifierFlags & NSEventModifierFlagCapsLock) != 0);
  if (!self.hasMarkedText) _host->core->key({true, (bool)e.isARepeat, keyOf(e), modsOf(e.modifierFlags), posOf(e), padOf(e)});
  if (!(e.modifierFlags & NSEventModifierFlagCommand)) [self interpretKeyEvents:@[ e ]];
}
- (void)flagsChanged:(NSEvent*)e {
  _host->core->modifiers(modsOf(e.modifierFlags));
  _host->core->capsLock((e.modifierFlags & NSEventModifierFlagCapsLock) != 0);
}
- (void)resetCursorRects { [self addCursorRect:self.bounds cursor:_host->cursor]; }  // AppKit sets it again after a menu or a window switch
- (void)keyUp:(NSEvent*)e { _host->core->key({false, false, keyOf(e), modsOf(e.modifierFlags), posOf(e), padOf(e)}); }
- (void)doCommandBySelector:(SEL)s { /* arrows, delete etc. already went to the core as keys */ }
- (void)insertText:(id)s replacementRange:(NSRange)r {
  NSString* str = [s isKindOfClass:NSAttributedString.class] ? [s string] : s;
  [_marked setAttributedString:[[NSAttributedString alloc] init]];
  _host->core->text({str.UTF8String, false});
}
- (void)setMarkedText:(id)s selectedRange:(NSRange)sel replacementRange:(NSRange)r {
  NSAttributedString* a = [s isKindOfClass:NSAttributedString.class] ? s : [[NSAttributedString alloc] initWithString:s];
  [_marked setAttributedString:a];
  _host->core->text({a.string.UTF8String, true});
}
- (void)unmarkText {
  [_marked setAttributedString:[[NSAttributedString alloc] init]];
  _host->core->text({"", true});
}
- (NSRange)selectedRange { return NSMakeRange(NSNotFound, 0); }
- (NSRange)markedRange { return _marked.length ? NSMakeRange(0, _marked.length) : NSMakeRange(NSNotFound, 0); }
- (BOOL)hasMarkedText { return _marked.length > 0; }
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)r actualRange:(NSRangePointer)a { return nil; }
- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText { return @[]; }
- (NSRect)firstRectForCharacterRange:(NSRange)r actualRange:(NSRangePointer)a {
  // the candidate window opens at the focused text field's caret (Host::setTextInputRect)
  NSRect local = _host ? _host->imeRect : NSMakeRect(40, 200, 10, 20);
  return [self.window convertRectToScreen:[self convertRect:local toView:nil]];
}
- (NSUInteger)characterIndexForPoint:(NSPoint)p { return NSNotFound; }

// ---- file drag and drop ----
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)s { return NSDragOperationCopy; }
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)s { return NSDragOperationCopy; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)s {
  NSArray<NSURL*>* urls = [s.draggingPasteboard readObjectsForClasses:@[ NSURL.class ]
                                                              options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
  std::vector<std::string> paths;
  for (NSURL* u in urls) paths.push_back(u.path.UTF8String);
  NSPoint p = [self convertPoint:s.draggingLocation fromView:nil];
  _host->core->filesDropped(paths, p.x, p.y);
  return paths.size() > 0;
}
@end

// ---------------------------------------------------------------------------------------------------------------
void MacWindow::requestFrame() { [view startClock]; }
void MacWindow::wakeFromThread() {
  dispatch_async(dispatch_get_main_queue(), ^{
    if (core) core->engineReady();
  });
}

void MacWindow::updateDrawableSize() {
  if (!layer || !window) return;
  CGFloat s = window.backingScaleFactor;
  if (halfRes && s >= 2) s /= 2;
  renderScale = s;
  NSSize sz = view.bounds.size;
  layer.contentsScale = s;
  layer.drawableSize = CGSizeMake(std::max(1.0, sz.width * s), std::max(1.0, sz.height * s));
  requestFrame();
}

namespace {
struct GpuDone {
  MacWindow* w;
};
void onGpuDone(void* c, const skgpu::GpuStats& s) {
  auto* d = static_cast<GpuDone*>(c);
  if (s.elapsedTime) d->w->gpuMs = s.elapsedTime / 1e6;
  delete d;
}
}  // namespace

// the window check: who gets a press in the tabs' row (the system's buttons, or our view), and a picture of the window
std::string MacWindow::checkTop() {
  NSView* all = view.superview;
  auto who = [&](float x, float y) -> std::string {
    const NSPoint p = [view convertPoint:NSMakePoint(x, y) toView:nil];
    NSView* v = [all hitTest:all.superview ? [all.superview convertPoint:p fromView:nil] : p];
    for (NSButton* b in buttons()) if (v == b || [v isDescendantOf:b]) return "button";
    return v == view ? "view" : v ? std::string(NSStringFromClass(v.class).UTF8String) : "none";
  };
  std::string out = "{\"height\":" + std::to_string(topH) + ",\"room\":" + std::to_string(windowTop().left) + ",\"buttons\":[";
  int n = 0;
  for (NSButton* b in buttons()) {
    const NSRect r = [view convertRect:b.bounds fromView:b];
    out += (n++ ? "," : "") + std::string("{\"x\":") + std::to_string(NSMidX(r)) + ",\"y\":" + std::to_string(NSMidY(r)) + ",\"hit\":\"" + who(NSMidX(r), NSMidY(r)) + "\"}";
  }
  const float mid = topH / 2, tab = windowTop().left + 40;
  int drags = 0;
  for (float x = 0; x < view.bounds.size.width; x += 4) drags += core->windowPart(x, mid) == fn::WindowPart::Drag;
  out += "],\"tab\":\"" + who(tab, mid) + "\",\"tabMoves\":" + (core->windowPart(tab, mid) == fn::WindowPart::Drag ? "true" : "false") +
         ",\"freeMoves\":" + std::to_string(drags * 4) + "}";
  NSTask* t = [[NSTask alloc] init];
  t.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/screencapture"];
  t.arguments = @[ @"-x", @"-o", [NSString stringWithFormat:@"-l%ld", (long)window.windowNumber], nsText(selftestDir + "/window.png") ];
  [t launchAndReturnError:nil];
  return out;
}

// the window check (--selftest-window): 2 s with every frame presented, then 2 s as in use, where unchanged frames are skipped
void MacWindow::selftestStep(double now) {
  if (selftestDir.empty()) return;
  core->askToSave = false;
  if (selftestStart < 0) selftestStart = now;
  if (now - selftestStart < 2) core->ui().presentNext();
  if (now - selftestStart > 3 && topCheck.empty()) topCheck = checkTop();
  if (now - selftestStart <= 4) return;
  int own = 0;  // every pointer shape, twice: the first time draws our own ones, the second takes the kept ones
  for (int round = 0; round < 2; ++round)
    for (int c = 0; c < fn::kCursors; ++c) {
      setCursor((fn::Cursor)c);
      if (round && fn::ownCursor((fn::Cursor)c) >= 0 && cursor == pictures[fn::ownCursor((fn::Cursor)c)]) ++own;
    }
  const auto& st = core->stats();
  std::ofstream(selftestDir + "/window.json")
      << "{\"fps\":" << (st.avgInterval() > 0 ? 1000 / st.avgInterval() : 0) << ",\"ui_ms\":" << st.avgCpu()
      << ",\"gpu_ms\":" << st.avgGpu() << ",\"display_hz\":" << displayHz() << ",\"frames\":" << st.drawn()
      << ",\"skipped\":" << core->ui().stats().framesSkipped << ",\"ownCursors\":" << own << ",\"top\":" << topCheck << "}\n";
  [NSApp terminate:nil];
}

void MacWindow::render(double now) {
  if (!core || !gGpu.ctx) return;
  if (now < 0) {  // the system asks for the picture (first show, resize): always present
    now = nowSec();
    core->ui().presentNext();
  }
  auto t0 = std::chrono::steady_clock::now();
  double waitMs = -1;  // the wait for the display's next picture (benchmark B1: is a long frame ours or the display's?)
  @autoreleasepool {
    // task SPB: nothing on the screen changed: no drawable, no copy, no present; the layer keeps showing the last frame
    const CGSize ds = layer.drawableSize;
    if (!core->prepare((int)ds.width, (int)ds.height, (float)renderScale, now)) {
      lastFrame = now;
      selftestStep(now);
      return;
    }
    const auto w0 = std::chrono::steady_clock::now();
    id<CAMetalDrawable> d = [layer nextDrawable];
    waitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count();
    if (!d) return;
    const int w = (int)layer.drawableSize.width, h = (int)layer.drawableSize.height;
    GrMtlTextureInfo ti;
    ti.fTexture.retain((__bridge GrMTLHandle)d.texture);
    GrBackendRenderTarget rt = GrBackendRenderTargets::MakeMtl(w, h, ti);
    SkSurfaceProps props(0, kUnknown_SkPixelGeometry);
    auto surf = SkSurfaces::WrapBackendRenderTarget(gGpu.ctx.get(), rt, kTopLeft_GrSurfaceOrigin,
                                                    kBGRA_8888_SkColorType, SkColorSpace::MakeSRGB(), &props);
    if (!surf) return;
    core->draw(surf->getCanvas(), w, h, (float)renderScale, now);
    GrFlushInfo fi;
    fi.fGpuStatsFlags = skgpu::GpuStatsFlags::kElapsedTime;
    fi.fFinishedWithStatsProc = onGpuDone;
    fi.fFinishedContext = new GpuDone{this};
    gGpu.ctx->flush(surf.get(), SkSurfaces::BackendSurfaceAccess::kPresent, fi);
    // GPU time without Skia's stats (Ganesh Metal does not report them): an empty marker command buffer goes in right
    // before Skia's (flush encodes, submit commits), so marker end -> present end = this frame's GPU work.
    id<MTLCommandBuffer> mark = [gGpu.queue commandBuffer];
    [mark commit];
    gGpu.ctx->submit();
    id<MTLCommandBuffer> cb = [gGpu.queue commandBuffer];
    MacWindow* me = this;
    [cb addCompletedHandler:^(id<MTLCommandBuffer> done) {
      double ms = (done.GPUEndTime - mark.GPUEndTime) * 1000.0;
      if (ms >= 0 && ms < 1000) dispatch_async(dispatch_get_main_queue(), ^{ me->gpuMs = ms; });
    }];
    if (layer.presentsWithTransaction) {
      [cb commit];
      [cb waitUntilScheduled];
      [d present];
    } else {
      [cb presentDrawable:d];
      [cb commit];
    }
  }
  double cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  double interval = lastFrame > 0 ? (now - lastFrame) * 1000 : 0;
  lastFrame = now;
  core->frameDone({cpu, gpuMs, interval > 0 && interval < 250 ? interval : -1, waitMs});  // a lone frame after a rest: no interval

  selftestStep(now);
}

// ---------------------------------------------------------------------------------------------------------------
@interface FNAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property(nonatomic) MacWindow* main;
@end

// what an Edit item does in macOS' own open or save window
static SEL editInSheet(fn::Command c) {
  switch (c) {
    case fn::Command::Undo: return @selector(undo:);
    case fn::Command::Redo: return @selector(redo:);
    case fn::Command::Cut: return @selector(cut:);
    case fn::Command::Copy: return @selector(copy:);
    case fn::Command::Paste: return @selector(paste:);
    case fn::Command::SelectAll: return @selector(selectAll:);
    default: return nil;
  }
}

@implementation FNAppDelegate
// While such a window is open, the menus and their keys belong to its name field, not to the song behind it
// (hands-on test of 1.844: Cmd+A in the save window selected every clip).
- (BOOL)sheetOpen { return _main && _main->window.attachedSheet != nil; }
- (void)menuCommand:(NSMenuItem*)item {
  if ([self sheetOpen]) {
    if (SEL s = editInSheet((fn::Command)item.tag)) [NSApp sendAction:s to:nil from:item];
    return;
  }
  // Cmd+E from the keyboard goes the way of a key: while it is held, the arrows chop (ease/holds.cpp)
  NSEvent* e = NSApp.currentEvent;
  if (_main && _main->core && item.tag == (NSInteger)fn::Command::SplitAtPlayhead && e.type == NSEventTypeKeyDown) {
    _main->core->key({true, (bool)e.isARepeat, keyOf(e), modsOf(e.modifierFlags), posOf(e), padOf(e)});
    return;
  }
  if (_main && _main->core) _main->core->command((fn::Command)item.tag, e.type == NSEventTypeKeyDown);  // a key can mean something else (Cmd+T with a marquee)
}
- (BOOL)validateMenuItem:(NSMenuItem*)item {
  if (_main && _main->core && item.action == @selector(menuCommand:)) {
    if ([self sheetOpen]) return editInSheet((fn::Command)item.tag) != nil;
    item.state = _main->core->menuChecked((fn::Command)item.tag) ? NSControlStateValueOn : NSControlStateValueOff;
    if (item.tag == (NSInteger)fn::Command::ToggleHud) item.state = _main->core->hudVisible() ? NSControlStateValueOn : NSControlStateValueOff;
    if (item.tag == (NSInteger)fn::Command::ToggleAnimation) item.state = _main->core->animating() ? NSControlStateValueOff : NSControlStateValueOn;
    return _main->core->menuEnabled((fn::Command)item.tag);
  }
  return YES;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)a { return YES; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)a {
  // log out, restart and shut down say so in the event that asks the app to end: nothing may hold them up
  const OSType why = [[NSAppleEventManager.sharedAppleEventManager.currentAppleEvent attributeDescriptorForKeyword:kAEQuitReason] typeCodeValue];
  const bool system = why != 0 && why != kAEQuitAll;
  return !_main || !_main->core || _main->core->closeAsked(system) ? NSTerminateNow : NSTerminateCancel;
}
- (BOOL)windowShouldClose:(NSWindow*)w { return !_main || !_main->core || _main->core->closeAsked(); }
// settings, session, crash guard; then the app's core goes while everything it uses still exists. Left to exit(), it went
// after lists its views need, and every quit crashed. _exit: nothing is left that has to run, plug-ins' leftovers included.
- (void)applicationWillTerminate:(NSNotification*)n {
  if (!_main || !_main->core) return;
  _main->keepPlace();
  _main->core->frame().shutdown();
  _main->core.reset();
  [NSUserDefaults.standardUserDefaults synchronize];  // the window's place
  _exit(0);
}
- (void)windowDidChangeScreen:(NSNotification*)n {
  if (!_main) return;
  _main->updateDrawableSize();
  [_main->view clockOfScreen];
}
- (void)applicationDidChangeScreenParameters:(NSNotification*)n { if (_main) [_main->view clockOfScreen]; }  // another rate chosen in System Settings
// task NUI13: plug-in panels follow the window and hide while the app is in the background
- (void)windowDidMove:(NSNotification*)n { if (_main && _main->core) { _main->core->windowMoved(); _main->placeMoved(); } }
- (void)windowDidResize:(NSNotification*)n {
  if (!_main || !_main->core) return;
  _main->core->windowMoved();
  _main->placeButtons();
  _main->placeMoved();
}
- (void)windowDidBecomeKey:(NSNotification*)n {
  if (!_main) return;
  _main->placeButtons();
  if (_main->core) _main->core->modifiers(modsOf(NSEvent.modifierFlags));  // the ones that are held now
}
- (void)windowDidResignKey:(NSNotification*)n {
  if (!_main) return;
  _main->placeButtons();
  if (_main->core) _main->core->keysLost();  // no key-up comes from here on (another window, another app, Cmd+Tab)
}
- (void)windowWillEnterFullScreen:(NSNotification*)n { if (_main) { if (_main->placeWaits) _main->keepPlace(); _main->setFull(true); } }
- (void)windowDidEnterFullScreen:(NSNotification*)n { if (_main) { _main->fullLater = false; _main->keepPlace(); } }
- (void)windowDidFailToEnterFullScreen:(NSWindow*)w { if (_main) _main->setFull(false); }
- (void)windowWillExitFullScreen:(NSNotification*)n { if (_main) _main->setFull(false); }
- (void)windowDidFailToExitFullScreen:(NSWindow*)w { if (_main) _main->setFull(true); }
- (void)windowDidExitFullScreen:(NSNotification*)n { if (_main) { _main->placeButtons(); _main->keepPlace(); } }
- (void)windowDidMiniaturize:(NSNotification*)n { if (_main && _main->core) _main->core->appShown(false); }
- (void)windowDidDeminiaturize:(NSNotification*)n { if (_main && _main->core) _main->core->appShown(true); }
- (void)applicationDidResignActive:(NSNotification*)n {
  if (!_main || !_main->core) return;
  _main->keys.front(false);
  _main->core->keysLost();
  _main->core->appShown(false);
}
- (void)applicationDidBecomeActive:(NSNotification*)n {
  if (!_main || !_main->core) return;
  _main->core->appShown(true);
  _main->keys.front(true);  // the permission may have come meanwhile
  if (_main->fullLater && !_main->full) _main->toggleFullScreen();  // the preview came back behind another app
  _main->core->capsLock((NSEvent.modifierFlags & NSEventModifierFlagCapsLock) != 0);  // it may have changed in another app
}
@end

static NSMenuItem* menuItem(FNAppDelegate* del, const fn::MenuItem& it) {
  NSMenuItem* mi = [[NSMenuItem alloc] initWithTitle:nsText(it.title) action:@selector(menuCommand:) keyEquivalent:keyEquivalent(it.key)];
  mi.keyEquivalentModifierMask = NSEventModifierFlagCommand | (it.shiftShortcut ? NSEventModifierFlagShift : 0) |
                                 (it.altShortcut ? NSEventModifierFlagOption : 0);
  mi.tag = (NSInteger)it.cmd;
  mi.target = del;
  return mi;
}

// the items of one menu or submenu; `skip` = a command that stands somewhere else on the Mac (Settings: the app's menu)
static void fillMenu(FNAppDelegate* del, NSMenu* into, const std::vector<fn::MenuItem>& items, fn::Command skip = fn::Command::None) {
  for (const fn::MenuItem& it : items) {
    if (it.title.empty()) {
      [into addItem:NSMenuItem.separatorItem];
      continue;
    }
    if (it.cmd == skip && skip != fn::Command::None) continue;
    if (!it.sub.empty()) {
      NSMenuItem* mi = [[NSMenuItem alloc] initWithTitle:nsText(it.title) action:nil keyEquivalent:@""];
      NSMenu* sub = [[NSMenu alloc] initWithTitle:nsText(it.title)];
      fillMenu(del, sub, it.sub);
      mi.submenu = sub;
      [into addItem:mi];
      continue;
    }
    [into addItem:menuItem(del, it)];
  }
  // a separator at the end, left by an item that moved away
  while (into.numberOfItems && [into itemAtIndex:into.numberOfItems - 1].isSeparatorItem) [into removeItemAtIndex:into.numberOfItems - 1];
}

static NSMenu* buildMenuBar(FNAppDelegate* del, const std::vector<fn::Menu>& menus) {
  NSMenu* bar = [[NSMenu alloc] init];
  // the app menu
  NSMenuItem* appItem = [[NSMenuItem alloc] init];
  NSMenu* app = [[NSMenu alloc] initWithTitle:@FN_APP_NAME];
  // our own About page (the axolotl card), not the system's small panel
  NSMenuItem* about = [app addItemWithTitle:@"About Fortuan" action:@selector(menuCommand:) keyEquivalent:@""];
  about.tag = (NSInteger)fn::Command::About;
  about.target = del;
  [app addItem:NSMenuItem.separatorItem];
  // Settings… is here, where every Mac app has it (the core's list has it at the end of File)
  for (const fn::Menu& m : menus)
    for (const fn::MenuItem& it : m.items)
      if (it.cmd == fn::Command::Settings) {
        [app addItem:menuItem(del, it)];
        [app addItem:NSMenuItem.separatorItem];
      }
  // Cmd+H heals a cut in Pro Tools and glues in FL Studio: with those shortcuts on, Hide has no key (Settings > General)
  // (the first menu bar is made before the window is there: no main yet)
  auto free = [&](uint32_t mods) { return del.main && del.main->core && del.main->core->keyUsed(fn::Key::H, mods) ? @"" : @"h"; };
  [app addItemWithTitle:@"Hide " FN_APP_NAME action:@selector(hide:) keyEquivalent:free(fn::kCmd)];
  NSMenuItem* others = [app addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:free(fn::kCmd | fn::kAlt)];
  others.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
  [app addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];
  [app addItem:NSMenuItem.separatorItem];
  [app addItemWithTitle:@"Quit " FN_APP_NAME action:@selector(terminate:) keyEquivalent:@"q"];
  appItem.submenu = app;
  [bar addItem:appItem];
  // the core's menus, the same on every platform
  for (const fn::Menu& m : menus) {
    NSMenuItem* top = [[NSMenuItem alloc] init];
    NSMenu* sub = [[NSMenu alloc] initWithTitle:nsText(m.title)];
    if (m.title == "Window") {  // the system's own two first; it adds the open windows below by itself
      [sub addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@""];  // Cmd+M is MIDI learn, as in Ableton Live
      [sub addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
      [sub addItem:NSMenuItem.separatorItem];
      NSApp.windowsMenu = sub;
    }
    fillMenu(del, sub, m.items, fn::Command::Settings);
    if (m.title == "Help") NSApp.helpMenu = sub;  // the system puts its search field on top
    top.submenu = sub;
    [bar addItem:top];
  }
  return bar;
}

#ifdef FN_PREVIEW
// Fortuan Preview follows main only while it is open: it starts the script, which ends by itself once the app is closed
static void startFollower() {
  if (sizeof(FN_PREVIEW_SCRIPT) <= 1) return;
  posix_spawnattr_t at;
  posix_spawnattr_init(&at);
  sigset_t def;
  sigemptyset(&def);
  sigaddset(&def, SIGTERM);
  posix_spawnattr_setsigdefault(&at, &def);
  posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT);
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  for (int fd = 0; fd < 3; ++fd) posix_spawn_file_actions_addopen(&fa, fd, "/dev/null", O_RDWR, 0);
  std::string sh = "/bin/bash", script = FN_PREVIEW_SCRIPT, mode = "follow", me = std::to_string(getpid());
  char* args[] = {sh.data(), script.data(), mode.data(), me.data(), nullptr};
  pid_t pid = 0;
  posix_spawn(&pid, sh.c_str(), &fa, &at, args, *_NSGetEnviron());
  posix_spawn_file_actions_destroy(&fa);
  posix_spawnattr_destroy(&at);
}
// Ilja, 23 Dec 2026: a new version never closes the preview under the user's hands: not within two minutes of the last touch
// in one of its windows (a plug-in's too), also when playing or recording has just ended.
static NSTimeInterval gTouched = -1e9;
static void noteTouches() {
  [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskAny handler:^NSEvent*(NSEvent* e) {
    switch (e.type) {
      case NSEventTypeLeftMouseDown: case NSEventTypeRightMouseDown: case NSEventTypeOtherMouseDown:
      case NSEventTypeLeftMouseUp: case NSEventTypeLeftMouseDragged: case NSEventTypeMouseMoved:
      case NSEventTypeKeyDown: case NSEventTypeScrollWheel: case NSEventTypeMagnify:
        gTouched = NSProcessInfo.processInfo.systemUptime; break;
      default: break;
    }
    return e;
  }];
}
static void endWhenIdle(MacWindow& mw) {
  auto& busy = mw.core->frame().updateBusy;
  const bool playing = busy && busy();
  if (playing || NSProcessInfo.processInfo.systemUptime - gTouched < 120) {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ endWhenIdle(mw); });
    return;
  }
  mw.keepPlace();
  mw.core->endNow();
  std::ofstream(mw.settingsDir() + "/restart-ok") << "1";  // the follower opens the new version only then, not after a Quit
  _exit(0);
}
#endif

int main(int argc, const char* argv[]) {
  {  // task IAU: the new version is this same program: it says its version, and swaps the files once the old app is closed
    int code = 0;
    if (fn::frame::updateChild(argc, argv, code)) return code;
  }
  #ifdef FN_ENGINE
  {  // task NUI13: the VST3 scan loads each plug-in bundle in a child process that is this same program
    int code = 0;
    if (fn::song::pluginScannerChild(argc, const_cast<char**>(argv), code)) return code;
  }
  #endif
  @autoreleasepool {
    std::string selftest, selftestWindow, bench;
    bool benchTrace = false, benchQuit = false, behind = false;
    for (int i = 1; i < argc; ++i) {
      std::string a = argv[i];
      if (a == "--bench-trace") benchTrace = true;  // task NBM: --bench light|normal|heavy|all [--bench-trace] [--bench-quit]
      if (a == "--bench-quit") benchQuit = true;
      if (a == "--behind") behind = true;  // the preview comes back without taking the keyboard from another app
      if (i + 1 >= argc) continue;
      if (a == "--selftest") selftest = argv[i + 1];
      if (a == "--selftest-window") selftestWindow = argv[i + 1];
      if (a == "--bench") bench = argv[i + 1];
    }
    const bool haveGpu = gGpu.make();
    if (!selftest.empty()) {  // CI: offscreen Metal, no window
      MacWindow host;
      host.ownSettings = selftest + "/settings";
      if (haveGpu) gGpu.openShaders(host.settingsDir());
      const int r = fn::runGpuSelftest(haveGpu ? gGpu.ctx.get() : nullptr, host, selftest);
      static Gpu again;  // the same once more with the shaders of the first run, as at the next start
      if (r || !haveGpu || !again.make()) return r;
      again.openShaders(host.settingsDir());
      std::printf("shader cache: %zu made, %d read back, %d built before the first frame\n", gGpu.shaders.size(), again.shaders.loaded(), again.warmed);
      if (!again.shaders.loaded()) return 1;
      return fn::runGpuSelftest(again.ctx.get(), host, selftest + "/again");
    }
    if (!haveGpu) {
      NSAlert* a = [[NSAlert alloc] init];
      a.messageText = @FN_APP_NAME " needs Metal, which this Mac does not offer.";
      [a runModal];
      return 1;
    }

    [NSApplication sharedApplication];
    NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
    FNAppDelegate* del = [[FNAppDelegate alloc] init];
    NSApp.delegate = del;
    NSApp.mainMenu = buildMenuBar(del, fn::AppCore::menus());

    static MacWindow mw;  // lives as long as the app
    mw.selftestDir = selftestWindow;
    if (!selftestWindow.empty()) mw.ownSettings = selftestWindow + "/settings";
    NSRect frame = NSMakeRect(0, 0, 1280, 800);
    mw.window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                            NSWindowStyleMaskResizable | NSWindowStyleMaskFullSizeContentView
                    backing:NSBackingStoreBuffered
                      defer:NO];
#ifdef FN_PREVIEW
    mw.window.title = @FN_APP_NAME " " FN_DAW_VERSION " " FN_PREVIEW_LABEL;
#else
    mw.window.title = sizeof(FN_BUILD_NUMBER) > 1 ? @"Fortuan Native " FN_DAW_VERSION @" (build " FN_BUILD_NUMBER @")"
                                                  : @"Fortuan Native " FN_DAW_VERSION;
#endif
    mw.window.titlebarAppearsTransparent = YES;
    mw.window.titleVisibility = NSWindowTitleHidden;  // the song's name stands on its tab; Mission Control still shows this one
    mw.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    mw.window.minSize = NSMakeSize(640, 400);
    mw.window.delegate = del;
    mw.window.releasedWhenClosed = NO;
    [mw.window center];
    mw.view = [[FNView alloc] initWithFrame:frame];
    mw.view.host = &mw;
    mw.window.contentView = mw.view;
    mw.layer = (CAMetalLayer*)mw.view.layer;
    #ifdef FN_ENGINE
    if (mw.selftestDir.empty()) fn::song::useThalamus(argv[0]);  // stage 6: 421Thalamus linked in-process (not in the GPU checks)
    #endif
    mw.installed = selftestWindow.empty() && bench.empty() && [NSBundle.mainBundle.bundlePath hasSuffix:@".app"];
    if (mw.installed && !mw.displays().empty()) {  // not in the self-tests and benchmarks, which measure a window of a known size
      mw.keepsPlace = true;
      mw.place = fn::placeFrom(fn::readPlace(mw.settingsDir()), mw.displays(), mw.window.minSize.width, mw.window.minSize.height);
      const fn::Box& b = mw.place.box;
      [mw.window setFrame:NSMakeRect(b.x, b.y, b.w, b.h) display:NO];
    }
    gGpu.openShaders(mw.settingsDir());  // before AppCore: its crash guard sets the mark this looks for
    mw.core = std::make_unique<fn::AppCore>(mw);  // the window check (--selftest-window) measures the app as it opens
    mw.core->frame().relaunch = fn::frame::relaunchApp;
    mw.settingsDir();  // make the folder
    if (!bench.empty()) mw.core->bench().start(bench, benchTrace, benchQuit);
    del.main = &mw;
    mw.rebuildMenu = [del] { NSApp.mainMenu = buildMenuBar(del, del.main->core->menusNow()); };
    mw.menusChanged();  // own keys
    // Reduce motion or Dim flashing lights switched in the Mac's settings while the app runs
    void (^looks)(NSNotification*) = ^(NSNotification*) { if (mw.core) mw.core->systemLookChanged(); };
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification
                                                                object:nil queue:NSOperationQueue.mainQueue usingBlock:looks];
    if (@available(macOS 13.3, *))
      [NSNotificationCenter.defaultCenter addObserverForName:(__bridge NSString*)kMADimFlashingLightsChangedNotification
                                                      object:nil queue:NSOperationQueue.mainQueue usingBlock:looks];
    [mw.window makeFirstResponder:mw.view];
    if (behind) [mw.window orderFront:nil];
    else [mw.window makeKeyAndOrderFront:nil];
    mw.halfRes = mw.core->frame().prefs.flag("performance.halfRes");
    mw.updateDrawableSize();
    if (!behind) [NSApp activateIgnoringOtherApps:YES];
    // macOS keeps the release of a key to itself while Command is held: a held Cmd+E (chop) has to end there too
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyUp handler:^NSEvent*(NSEvent* e) {
      if ((e.modifierFlags & NSEventModifierFlagCommand) && e.window == mw.window) [mw.view keyUp:e];
      return e;
    }];
#ifdef FN_PREVIEW
    if (selftestWindow.empty()) { noteTouches(); startFollower(); }
#endif
    // Ilja, 23 Dec 2026: full screen (the Mac's own one with its own desktop) only when the app was left in it, or always with
    // the setting. Once the app has finished launching: before that macOS can ignore it. When the preview comes back behind
    // another app it waits until the user goes to it: full screen would switch the desktop under their hands.
    const bool wantFull = mw.installed && (mw.place.full || mw.core->frame().prefs.flag("general.fullScreen"));
    mw.fullLater = wantFull && behind;
    if (wantFull && !behind)
      [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidFinishLaunchingNotification object:nil
                                                       queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) {
        dispatch_async(dispatch_get_main_queue(), ^{
          if (mw.core && !(mw.window.styleMask & NSWindowStyleMaskFullScreen)) mw.toggleFullScreen();
        });
      }];
    // asked to end from outside (kill, a script): keep the unsaved changes and end cleanly, it is not a crash
    signal(SIGTERM, SIG_IGN);
    static dispatch_source_t term = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(term, ^{
#ifdef FN_PREVIEW  // a new version waits while the song plays or records
      static bool waiting = false;
      if (waiting) return;
      waiting = true;
      mw.keepPlace();
      endWhenIdle(mw);
#else
      mw.keepPlace();
      mw.core->endNow();
      _exit(0);
#endif
    });
    dispatch_resume(term);
    [NSApp run];
  }
  return 0;
}
