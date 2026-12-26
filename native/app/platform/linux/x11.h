// Fortuan Native on Linux: the few questions to X11 that SDL has no answer for. Xlib's header gives plain words (None, Bool,
// Always) a meaning of their own, so only x11.cpp includes it.
#pragma once

namespace fn::platform::x11 {
void initThreads();  // first of all: plug-ins use X11 on threads of their own
// the keyboard is with this window, or with a window that belongs to it (a plug-in's own); display = SDL's Display*
bool hasKeys(void* display, unsigned long window);
// the OpenGL context in use on this thread, whoever made it: SDL only knows its own, and plug-ins draw with theirs here too
void* glContext();
}  // namespace fn::platform::x11
