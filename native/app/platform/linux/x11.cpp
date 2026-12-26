#include "platform/linux/x11.h"

#include <GL/glx.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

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

}  // namespace fn::platform::x11
