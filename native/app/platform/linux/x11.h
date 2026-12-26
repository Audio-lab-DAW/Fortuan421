// Fortuan Native on Linux: the few questions to X11 that SDL has no answer for. Xlib's header gives plain words (None, Bool,
// Always) a meaning of their own, so only x11.cpp includes it.
#pragma once

namespace fn::platform::x11 {
void initThreads();  // first of all: plug-ins use X11 on threads of their own
// the keyboard is with this window, or with a window that belongs to it (a plug-in's own); display = SDL's Display*
bool hasKeys(void* display, unsigned long window);
// the OpenGL context in use on this thread, whoever made it: SDL only knows its own, and plug-ins draw with theirs here too
void* glContext();
// X11 gives every key to the window under the pointer, so Space or the keyboard piano would go to a plug-in's panel that the
// pointer only rests on. ownKeys: they go to the app's window. plugTyping, called with each of SDL's events (XEvent*) before
// SDL reads it, leaves them to a plug-in while its text field has the keyboard.
void ownKeys(void* display, unsigned long window);
void plugTyping(void* event, unsigned long window);
}  // namespace fn::platform::x11
