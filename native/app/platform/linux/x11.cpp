#include "platform/linux/x11.h"

#include <GL/glx.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XInput2.h>

namespace fn::platform::x11 {

void initThreads() { XInitThreads(); }

bool hasKeys(void* display, unsigned long window) {
  auto* d = static_cast<Display*>(display);
  if (!d || !window) return false;
  Window at = 0, root = 0;
  int revert = 0;
  XGetInputFocus(d, &at, &revert);
  for (int i = 0; i < 16 && at > PointerRoot && at != root; ++i) {
    Window of = 0, up = 0, *kids = nullptr;
    unsigned n = 0;
    if (at == window || (XGetTransientForHint(d, at, &of) && of == window)) return true;
    if (!XQueryTree(d, at, &root, &up, &kids, &n)) return false;
    if (kids) XFree(kids);
    at = up;
  }
  return false;
}

void* glContext() { return glXGetCurrentContext(); }

void ownKeys(void* display, unsigned long window) {
  XGrabKey(static_cast<Display*>(display), AnyKey, AnyModifier, window, False, GrabModeAsync, GrabModeAsync);
}

void plugTyping(void* event, unsigned long window) {
  static bool typing = false;  // the keyboard is inside a plug-in
  auto* e = static_cast<XEvent*>(event);
  Display* d = e->xany.display;
  if (e->type == GenericEvent) {  // the mouse comes this way; its data is there already
    if (typing && e->xcookie.evtype == XI_ButtonPress && e->xcookie.data && static_cast<const XIDeviceEvent*>(e->xcookie.data)->event == window)
      XSetInputFocus(d, window, RevertToParent, CurrentTime);  // a click in the app ends the typing in the plug-in
    return;
  }
  if ((e->type != FocusIn && e->type != FocusOut) || e->xany.window != window || e->xfocus.mode == NotifyGrab || e->xfocus.mode == NotifyUngrab) return;
  const bool now = e->type == FocusOut && e->xfocus.detail == NotifyInferior;
  if (now == typing) return;
  typing = now;
  if (typing) XUngrabKey(d, AnyKey, AnyModifier, window);
  else ownKeys(d, window);
}

}  // namespace fn::platform::x11
