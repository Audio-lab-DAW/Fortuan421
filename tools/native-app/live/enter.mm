// Update check on a Mac: loaded into the published app (DYLD_INSERT_LIBRARIES), it presses Return inside that app only,
// every 4 s from second 15 on. No system permission is needed and no other app gets a key.
#import <Cocoa/Cocoa.h>
// a machine nobody sits at: with the display asleep or locked the app's frame clock stands still, so its own tick runs from a timer
static NSView* ticker(NSView* v) {
  if ([v respondsToSelector:@selector(tick)]) return v;
  for (NSView* k in v.subviews) if (NSView* f = ticker(k)) return f;
  return nil;
}
static void state() {
  NSDictionary* d = CFBridgingRelease(CGSessionCopyCurrentDictionary());
  for (NSWindow* w in NSApp.windows)
    fprintf(stderr, "window %s visible %d on screen %d main %d; app active %d; display asleep %d; locked %s; tick view %d\n", w.title.UTF8String, w.visible,
            (int)((w.occlusionState & NSWindowOcclusionStateVisible) != 0), w.mainWindow, NSApp.active, CGDisplayIsAsleep(CGMainDisplayID()),
            [[d[@"CGSSessionScreenIsLocked"] description] UTF8String] ?: "no", ticker(w.contentView) != nil);
}
// Help > Check for Updates, as a click on the menu does it
static bool menu(NSMenu* m) {
  [m update];
  for (NSInteger i = 0; i < m.numberOfItems; ++i) {
    NSMenuItem* it = [m itemAtIndex:i];
    if (it.submenu ? menu(it.submenu) : [it.title hasPrefix:@"Check for Updates"]) {
      if (!it.submenu) { fprintf(stderr, "menu: %s\n", it.title.UTF8String); [m performActionForItemAtIndex:i]; }
      return true;
    }
  }
  return false;
}
static void press(NSWindow* w, NSEventType t) {
  [NSApp sendEvent:[NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
                                windowNumber:w.windowNumber context:nil characters:@"\r" charactersIgnoringModifiers:@"\r" isARepeat:NO keyCode:36]];
}
__attribute__((constructor)) static void start() {
  unsetenv("DYLD_INSERT_LIBRARIES");  // what the app starts (ditto, codesign, the new version) runs without this
  if (NSProcessInfo.processInfo.arguments.count > 1) return;  // the swap and the trial start
  if (![NSProcessInfo.processInfo.arguments[0] hasSuffix:@"/Fortuan Native"]) return;
  NSString* support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
  const char* home = getenv("CFFIXED_USER_HOME");
  if (!home || ![support hasPrefix:@(home)]) { fprintf(stderr, "would use the real settings (%s): stopped\n", support.UTF8String); _exit(9); }
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
    state();
    NSWindow* w = NSApp.windows.firstObject;
    NSView* t = ticker(w.contentView);
    if (t && !(w.occlusionState & NSWindowOcclusionStateVisible))
      [NSTimer scheduledTimerWithTimeInterval:0.1 repeats:YES block:^(NSTimer*) { [t performSelector:@selector(tick)]; }];
  });
  if (!getenv("FN_LIVE_PRESS")) return;
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
    if ((getenv("FN_LIVE_MENU") && *getenv("FN_LIVE_MENU"))) fprintf(stderr, "menu found: %d\n", menu(NSApp.mainMenu));
    [NSTimer scheduledTimerWithTimeInterval:4 repeats:YES block:^(NSTimer*) {
      for (NSWindow* w in NSApp.windows) if (w.visible && w.contentView) {
        fprintf(stderr, "return\n");
        press(w, NSEventTypeKeyDown);
        press(w, NSEventTypeKeyUp);
        break;
      }
    }];
  });
}
