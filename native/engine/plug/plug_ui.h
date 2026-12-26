// The plug-ins' own windows in alengine (task NB, VST3 part 3).
// On the Mac the engine's main thread runs the system's window loop (NSApplication, no Dock icon, no menu bar) and the
// command loop runs on a thread of its own. Everything a VST3 plug-in expects on its UI thread goes through plugUiSync:
// creating and starting an instance, its state in and out, its window, letting it go. Elsewhere (the Linux build of
// the core) there are no windows and plugUiSync simply runs the call.
// Set AL_ENGINE_NO_UI=1 to run without the window loop (as before 0.9).
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "plug_keys.h"
#include "plug_frame.h"

namespace al {
class PluginInstance;

int plugUiMain(const std::function<int()>& body);   // returns only where there is no window loop; otherwise ends the process with body's code
void plugUiSync(const std::function<void()>& f);    // runs f on the main thread and waits (directly when that is this thread, or no loop runs)
void plugUiPost(std::function<void()> f);           // runs f on the main thread later; returns at once
bool plugUiWindows();                               // true when windows can open (the Mac, with the loop running)
// ends x on the main thread, from whichever thread lets go of it last. Without a window loop it ends here and now: plugUiSync
// would first run what was posted, and when the program ends that belongs to objects that are gone already
template <class T> void plugUiDelete(T* x) { if (plugUiWindows()) plugUiSync([x] { delete x; }); else delete x; }
// task NUI13 (native app): the program's own main thread already runs the system's window loop (Fortuan Native links the
// engine in-process). Call once ON that main thread instead of plugUiMain: plug-in windows then open on it and plugUiSync
// hands calls to it. Nothing where there are no windows.
void plugUiAttach();
// the main thread waits for the engine (a song is being saved and needs its plug-ins' settings): runs the calls that wait in
// plugUiSync, for at most ms. Nothing else of the window loop runs meanwhile.
void plugUiPump(int ms);

// A click in a plug-in's own window, or a key or scroll (at most once a second); main thread, the window code calls it. The
// app reads the plug-in's settings a moment later, as many plug-ins do not report what was changed. The app opens windows by
// itself with their track, so an open window alone is no hand on the plug-in; this is. It goes out as {"ev":"editor","key":...,"hand":true} (vst3_nodes.cpp).
void plugUiHand(const std::string& key);

// These run on the main thread (call them through plugUiSync).
// Opens the instance's window, or brings it to the front when open. onClosed: the user closed it (main thread).
// inApp (task NB N1 part 2): a borderless non-activating panel, hidden until its first plugUiFrame; else the floating window.
bool plugUiOpen(const std::string& key, const std::string& title, std::shared_ptr<PluginInstance> p, std::function<void()> onClosed,
                int& width, int& height, std::string& err, bool inApp = false);
bool plugUiClose(const std::string& key);           // false when it was not open
void plugUiCloseAll();
std::vector<std::string> plugUiOpenKeys();
// task NB, nothing covers Settings (the user, 30 Nov 17:46): behind=true hides the open windows (they stay open), false
// shows them again where they were. A window opened while hidden waits hidden too. Returns how many it changed.
int plugUiBehind(bool behind);
// task NB N1 part 1: keys pressed while a plug-in window has the keyboard (not while the plug-in edits text) go to sink,
// on the main thread; every key sent down is sent up too (also when the window loses the keyboard or closes). Set it
// before plugUiMain. Command-W closes the plug-in window itself.
void plugUiKeySink(std::function<void(const PlugKey&)> sink);
// task NB N1 part 2: the plug-in in the app. plugUiFrame puts the window's top-left corner at the frame's (x, y) (a floating
// window becomes an in-app panel first) and shows or hides it (f.show); width and height: the plug-in's size. plugUiApp
// hides the in-app panels while the app is in the background, hidden or minimised, and shows them again after. The panels
// sit above the app's windows and never take the app's focus (clicking a knob keeps the QWERTY piano playing).
bool plugUiFrame(const std::string& key, const PlugFrame& f, int& width, int& height, std::string& err);
int plugUiApp(bool shown);
// task VF: the page's corner grip: asks the plug-in (when it allows resizing) for width x height in points (DIP on Windows);
// width and height come back as the size it took. False with err when it keeps its own size or is not open.
bool plugUiResize(const std::string& key, int& width, int& height, std::string& err);
bool plugUiCanResize(const std::string& key);
bool plugUiHasRoom(const std::string& key);         // a bigger window is the plug-in's own business (more room, or its own zoom)
// task VPW (Ilja, 17 Dec: a zoom % menu on the window's tab): shows the plug-in's view zoom times its own size (0.5 to 3);
// width and height come back as the window's size in points. plugUiZoomOf: the zoom now (1 when not open).
bool plugUiZoom(const std::string& key, double zoom, int& width, int& height, std::string& err);
double plugUiZoomOf(const std::string& key);
// a plug-in resized its own view (main thread): the page makes the hole that size. Set it before plugUiMain.
void plugUiSizeSink(std::function<void(const std::string& key, int width, int height)> sink);
#ifdef AL_ALSA
// Linux (plug_ui_x11.cpp): a panel is a child of the app's own X11 window, so its place (PlugFrame) is in that window's pixels.
// wake: any thread, makes the main thread call plugUiRun() soon. Before plugUiAttach. Without a window (Wayland alone): 0.
void plugUiHost(unsigned long window, std::function<double()> scale, std::function<void()> wake);
void plugUiRun();
#endif
}  // namespace al
