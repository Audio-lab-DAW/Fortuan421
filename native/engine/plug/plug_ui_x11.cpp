// The plug-ins' own windows on Linux: see plug_ui.h; plug_ui_win.cpp is the model.
//  - VST3 and CLAP plug-ins on Linux draw into an X11 window. The app's window is one too (under Wayland through XWayland), and
//    an in-app panel is a child of it: it moves with the app, is cut off at its edges and never lies over another program.
//  - The floating window is an ordinary one the desktop puts a title bar on.
//  - What of the app lies over a panel (PlugFrame::cuts) is cut out of its shape.
//  - A click goes to the plug-in and leaves the keyboard with the app (clicking a knob keeps the QWERTY piano playing); a plug-in
//    with a text field takes the keyboard itself.
// The app's main thread is the plug-ins' thread: calls for it wait in a queue, and wake() makes the app's loop run them. The
// windows' own events and the plug-ins' descriptors and timers come through the run loop (host/run_loop.h).
// Set AL_ENGINE_NO_UI=1 to run without the windows.
#include "plug_ui.h"
#include "plug_snap.h"
#include "../../host/plugin_api.h"
#include "../../host/run_loop.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <poll.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

namespace {
struct OpenWin {
    Window win = 0;
    std::shared_ptr<al::PluginInstance> p;
    std::function<void()> onClosed;
    bool panel = false, wantShow = false, placed = false, mapped = false;
    int x = 0, y = 0, cw = 0, ch = 0;   // the plug-in's view in pixels
    double zoom = 1;                    // the user's, on top of the screen's scale
    std::string cuts;
};
std::map<std::string, OpenWin> gOpen;   // main thread only
Display* gDpy = nullptr;
Window gHost = 0;
std::function<double()> gScale;
Atom gProtocols = 0, gDelete = 0, gXembed = 0;
bool gBehind = false, gAppShown = true;
int gCascade = 0;
std::function<void(const std::string&, int, int)> gSizeSink;

struct Call { std::function<void()> f; bool* done = nullptr; };   // done: somebody waits for it
std::mutex gM;
std::condition_variable gCv;
std::deque<Call> gCalls;
std::function<void()> gWake;
std::atomic<bool> gLoop{false};
std::thread::id gMain;

double scale() { const double s = gScale ? gScale() : 1; return s > 0 ? s : 1; }
int toDip(int px) { return (int)std::lround(px / scale()); }
const std::string* keyOf(Window w) {
    for (auto& kv : gOpen) if (kv.second.win == w) return &kv.first;
    return nullptr;
}
void run(bool waitedOnly) {   // main thread
    for (;;) {
        Call c;
        {
            std::lock_guard<std::mutex> g(gM);
            auto it = std::find_if(gCalls.begin(), gCalls.end(), [&](const Call& x) { return !waitedOnly || x.done; });
            if (it == gCalls.end()) return;
            c = std::move(*it); gCalls.erase(it);
        }
        c.f();
        if (c.done) { std::lock_guard<std::mutex> g(gM); *c.done = true; gCv.notify_all(); }
    }
}
void push(Call c) {
    std::function<void()> w;
    { std::lock_guard<std::mutex> g(gM); gCalls.push_back(std::move(c)); w = gWake; gCv.notify_all(); }
    if (w) w();
}

void show(OpenWin& o, bool on) {
    if (on == o.mapped) return;
    o.mapped = on;
    if (on) o.panel ? (void)XMapRaised(gDpy, o.win) : (void)XMapWindow(gDpy, o.win);
    else XUnmapWindow(gDpy, o.win);
    XFlush(gDpy);
}
void panelShow(OpenWin& o) { if (o.panel) show(o, o.wantShow && o.placed && gAppShown && !gBehind); }

void fixedSize(OpenWin& o) {   // a floating window is as big as its plug-in
    XSizeHints* h = XAllocSizeHints(); if (!h) return;
    h->flags = PMinSize | PMaxSize; h->min_width = h->max_width = o.cw; h->min_height = h->max_height = o.ch;
    XSetWMNormalHints(gDpy, o.win, h); XFree(h);
}
void cutPanel(OpenWin& o) {
    const std::vector<al::PlugCut> cs = al::plugCuts(o.cuts);
    if (cs.empty()) { XShapeCombineMask(gDpy, o.win, ShapeBounding, 0, 0, None, ShapeSet); return; }
    XRectangle all{0, 0, 16384, 16384};   // (it may get bigger under an open menu)
    XShapeCombineRectangles(gDpy, o.win, ShapeBounding, 0, 0, &all, 1, ShapeSet, Unsorted);
    const double k = scale();
    std::vector<XRectangle> away;
    for (const al::PlugCut& c : cs) {
        const int r = (int)std::lround(al::kPlugCutRound * k), y0 = (int)std::floor(c.y * k), y1 = (int)std::ceil((c.y + c.h) * k), x0 = (int)std::floor(c.x * k), x1 = (int)std::ceil((c.x + c.w) * k);
        auto add = [&](int x, int y, int w, int h) { if (w > 0 && h > 0) away.push_back({(short)std::clamp(x, -16000, 16000), (short)std::clamp(y, -16000, 16000), (unsigned short)w, (unsigned short)h}); };
        const int n = c.round ? std::min(r, (y1 - y0) / 2) : 0;
        for (int i = 0; i < n; i++) {   // the round corners, a line of pixels at a time
            const int in = r - (int)std::lround(std::sqrt((double)r * r - (double)(r - i) * (r - i)));
            add(x0 + in, y0 + i, x1 - x0 - 2 * in, 1); add(x0 + in, y1 - 1 - i, x1 - x0 - 2 * in, 1);
        }
        add(x0, y0 + n, x1 - x0, y1 - y0 - 2 * n);
    }
    XShapeCombineRectangles(gDpy, o.win, ShapeBounding, 0, 0, away.data(), (int)away.size(), ShapeSubtract, Unsorted);
}
void resized(const std::string& key, int w, int h) {   // the top-left corner stays
    auto it = gOpen.find(key);
    if (it == gOpen.end() || w <= 0 || h <= 0) return;
    OpenWin& o = it->second;
    if (o.cw == w && o.ch == h) return;
    o.cw = w; o.ch = h;
    if (!o.panel) fixedSize(o);
    XResizeWindow(gDpy, o.win, (unsigned)w, (unsigned)h); XFlush(gDpy);
    if (o.panel && gSizeSink) gSizeSink(key, toDip(w), toDip(h));
}
void closeOne(const std::string& key) {
    auto it = gOpen.find(key);
    if (it == gOpen.end()) return;
    OpenWin w = it->second;
    gOpen.erase(it);
    if (w.p) w.p->closeEditor();
    XDestroyWindow(gDpy, w.win); XFlush(gDpy);
}
void events() {
    while (XPending(gDpy)) {
        XEvent e; XNextEvent(gDpy, &e);
        const std::string* k = keyOf(e.xany.window);
        if (e.type == ButtonPress) {   // seen before the plug-in sees it (the grab below), then handed on
            XAllowEvents(gDpy, ReplayPointer, e.xbutton.time); XFlush(gDpy);
            if (k) { const std::string key = *k; al::plugUiHand(key); }
        } else if (e.type == ClientMessage && k && e.xclient.message_type == gProtocols && (Atom)e.xclient.data.l[0] == gDelete) {
            const std::string key = *k; const std::function<void()> cb = gOpen[key].onClosed;
            closeOne(key);
            if (cb) cb();
        }
    }
}
void embed(Window win) {   // the plug-in's window in ours: shown, and told that it is part of another one
    Window root = 0, parent = 0, *kids = nullptr; unsigned n = 0;
    XSync(gDpy, False);
    if (!XQueryTree(gDpy, win, &root, &parent, &kids, &n)) return;
    for (unsigned i = 0; i < n; i++) {
        XEvent e{}; e.xclient.type = ClientMessage; e.xclient.window = kids[i]; e.xclient.message_type = gXembed; e.xclient.format = 32;
        e.xclient.data.l[0] = CurrentTime; e.xclient.data.l[1] = 0 /* EMBEDDED_NOTIFY */; e.xclient.data.l[3] = (long)win;
        XSendEvent(gDpy, kids[i], False, NoEventMask, &e); XMapWindow(gDpy, kids[i]);
    }
    if (kids) XFree(kids);
}
bool begin() {
    const char* no = getenv("AL_ENGINE_NO_UI");
    if (no && *no && *no != '0') return false;
    gMain = std::this_thread::get_id();
    if (!gDpy && (gDpy = XOpenDisplay(nullptr))) {
        // a plug-in's mistake is answered with an error message; without a handler that ends the program
        XSetErrorHandler([](Display*, XErrorEvent*) { return 0; });
        gProtocols = XInternAtom(gDpy, "WM_PROTOCOLS", False); gDelete = XInternAtom(gDpy, "WM_DELETE_WINDOW", False); gXembed = XInternAtom(gDpy, "_XEMBED", False);
        al::RunLoop::addFd(ConnectionNumber(gDpy), POLLIN, [](short) { events(); });
    }
    return true;
}
}  // namespace

namespace al {

void plugUiHost(unsigned long window, std::function<double()> s, std::function<void()> wake) {
    gHost = window; gScale = std::move(s);
    std::lock_guard<std::mutex> g(gM); gWake = std::move(wake);
}
void plugUiRun() { run(false); }
void plugUiAttach() { if (!gLoop.load() && begin()) gLoop = true; }

int plugUiMain(const std::function<int()>& body) { return body(); }

void plugUiSync(const std::function<void()>& f) {
    if (!gLoop.load() || std::this_thread::get_id() == gMain) { f(); return; }
    bool done = false;
    push({f, &done});
    std::unique_lock<std::mutex> l(gM); gCv.wait(l, [&] { return done; });
}
void plugUiPost(std::function<void()> f) { if (gLoop.load()) push({std::move(f), nullptr}); }
bool plugUiWindows() { return gLoop.load(); }
void plugUiPump(int ms) {
    {
        std::unique_lock<std::mutex> l(gM);
        gCv.wait_for(l, std::chrono::milliseconds(ms), [] { return std::any_of(gCalls.begin(), gCalls.end(), [](const Call& c) { return c.done != nullptr; }); });
    }
    run(true);
}

bool plugUiOpen(const std::string& key, const std::string& title, std::shared_ptr<PluginInstance> p, std::function<void()> onClosed,
                int& w, int& h, std::string& err, bool inApp) {
    if (!gLoop.load()) { err = "the engine runs without windows (AL_ENGINE_NO_UI)"; return false; }
    if (!gDpy || (inApp && !gHost)) { err = "Plug-in windows need X11 (XWayland) on this computer"; return false; }
    if (!p) { err = "no such plug-in"; return false; }
    if (auto it = gOpen.find(key); it != gOpen.end()) {
        OpenWin& o = it->second;
        if (o.panel) panelShow(o); else { show(o, true); XRaiseWindow(gDpy, o.win); XFlush(gDpy); }
        w = toDip(o.cw); h = toDip(o.ch);
        return true;
    }
    XSetWindowAttributes a{}; a.background_pixel = BlackPixel(gDpy, DefaultScreen(gDpy)); a.event_mask = StructureNotifyMask;
    const Window win = XCreateWindow(gDpy, inApp ? gHost : DefaultRootWindow(gDpy), 0, 0, 600, 400, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel | CWEventMask, &a);
    const std::string t = title.empty() ? "Plug-in" : title;
    XChangeProperty(gDpy, win, XInternAtom(gDpy, "_NET_WM_NAME", False), XInternAtom(gDpy, "UTF8_STRING", False), 8, PropModeReplace, (const unsigned char*)t.data(), (int)t.size());
    XSetWMProtocols(gDpy, win, &gDelete, 1);
    if (gHost && !inApp) XSetTransientForHint(gDpy, win, gHost);
    XGrabButton(gDpy, AnyButton, AnyModifier, win, False, ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);
    XSync(gDpy, False);   // the plug-in has a connection of its own: the window must be there
    OpenWin o; o.win = win; o.p = p; o.onClosed = std::move(onClosed); o.panel = inApp;
    gOpen[key] = o;   // before the plug-in attaches: its first resize finds the window
    int pw = 0, ph = 0;
    const bool ok = p->openEditor((void*)win, pw, ph, [key](int nw, int nh) { resized(key, nw, nh); }, err);
    if (!ok) { gOpen.erase(key); XDestroyWindow(gDpy, win); XFlush(gDpy); if (err.empty()) err = "the plug-in did not open its window"; return false; }
    if (const double s = scale(); s > 1.001) p->scaleEditor(s, pw, ph);   // a sharp screen: as big as on any other
    resized(key, pw > 0 ? pw : 600, ph > 0 ? ph : 400);
    embed(win);
    OpenWin& n = gOpen[key];
    w = toDip(n.cw); h = toDip(n.ch);
    if (inApp) return true;   // hidden until the page sends where its hole is
    Window child; int ox = 0, oy = 0; XWindowAttributes at{};
    const Window over = gHost ? gHost : DefaultRootWindow(gDpy);   // over the middle of the app, each next one a little lower and to the right
    if (XGetWindowAttributes(gDpy, over, &at)) XTranslateCoordinates(gDpy, over, DefaultRootWindow(gDpy), 0, 0, &ox, &oy, &child);
    const int off = (int)(24 * scale()) * (gCascade++ % 8);
    XMoveWindow(gDpy, win, std::max(0, ox + (at.width - n.cw) / 2 + off), std::max(0, oy + (at.height - n.ch) / 2 + off));
    if (!gBehind) show(n, true);
    return true;
}

int plugUiBehind(bool behind) {
    gBehind = behind; int n = 0;
    for (auto& kv : gOpen) {
        OpenWin& o = kv.second; const bool was = o.mapped;
        if (o.panel) panelShow(o); else show(o, !behind);
        n += was != o.mapped;
    }
    return n;
}
int plugUiApp(bool shown) {
    // a panel is part of the app's window: it goes and comes with it
    gAppShown = true; (void)shown; return 0;
}
void plugUiKeySink(std::function<void(const PlugKey&)>) {}   // the keyboard stays with the app
void plugUiSizeSink(std::function<void(const std::string&, int, int)> sink) { plugUiSync([&] { gSizeSink = std::move(sink); }); }

bool plugUiFrame(const std::string& key, const PlugFrame& f, int& w, int& h, std::string& err) {
    if (!plugFrameOk(f, err)) return false;
    auto it = gOpen.find(key);
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    if (!o.panel) {   // a floating window becomes an in-app panel (the plug-in's view stays in it, still open)
        if (!gHost) { err = "Plug-in windows need X11 (XWayland) on this computer"; return false; }
        show(o, false); XSync(gDpy, False);
        XReparentWindow(gDpy, o.win, gHost, 0, 0);
        o.panel = true; o.placed = false;
    }
    const int x = (int)std::lround(f.x), y = (int)std::lround(f.y);
    if (!o.placed || x != o.x || y != o.y) XMoveWindow(gDpy, o.win, o.x = x, o.y = y);
    o.placed = true; o.wantShow = f.show;
    if (o.cuts != f.cuts) { o.cuts = f.cuts; cutPanel(o); }
    panelShow(o); XFlush(gDpy);
    w = toDip(o.cw); h = toDip(o.ch);
    return true;
}

bool plugUiCanResize(const std::string& key) { auto it = gOpen.find(key); return it != gOpen.end() && it->second.p && it->second.p->editorCanResize(); }
bool plugUiHasRoom(const std::string& key) { return plugUiCanResize(key); }
bool plugUiResize(const std::string& key, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    if (!it->second.p || !it->second.p->editorCanResize()) { err = "this plug-in keeps its own size"; return false; }
    int nw = (int)std::lround(w * scale()), nh = (int)std::lround(h * scale());
    if (!it->second.p->resizeEditor(nw, nh)) { err = "the plug-in did not take that size"; return false; }
    resized(key, nw, nh);
    w = toDip(nw); h = toDip(nh);
    return true;
}
bool plugUiZoom(const std::string& key, double zoom, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.p) { err = "this plug-in's window is not open"; return false; }
    const double z = std::clamp(zoom, 0.5, 3.0);
    int nw = it->second.cw, nh = it->second.ch;
    if (!it->second.p->scaleEditor(z * scale(), nw, nh)) { err = "it draws at one size only"; return false; }
    it = gOpen.find(key);   // (the plug-in ran its own code)
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    it->second.zoom = z;
    resized(key, nw, nh);
    w = toDip(nw); h = toDip(nh);
    return true;
}
double plugUiZoomOf(const std::string& key) { auto it = gOpen.find(key); return it != gOpen.end() ? it->second.zoom : 1; }

bool plugUiSnapSpot(const std::string& key, PlugSnapSpot&, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.mapped) { err = "this plug-in's window is not in view"; return false; }
    if (!it->second.cuts.empty()) { err = kPlugCovered; return false; }
    return true;
}
bool plugUiSnap(const std::string& key, const std::string& file, std::string& err) {
    PlugSnapSpot s; if (!plugUiSnapSpot(key, s, err)) return false;
    const OpenWin& o = gOpen[key]; return plugSnapView((void*)o.win, o.cw, o.ch, file, err);
}
bool plugUiClose(const std::string& key) { if (!gOpen.count(key)) return false; closeOne(key); return true; }
std::vector<std::string> plugUiOpenKeys() { std::vector<std::string> k; for (auto& kv : gOpen) k.push_back(kv.first); return k; }
void plugUiCloseAll() { for (auto& k : plugUiOpenKeys()) closeOne(k); }

// ---- plug_snap.h: what the window shows now, at most 640 wide
bool plugSnapView(void* view, int w0, int h0, const std::string& file, std::string& err) {
    err = "the window gave no picture";
    if (!gDpy || w0 < 16 || h0 < 16) return false;
    XSync(gDpy, False);
    XImage* im = XGetImage(gDpy, (Window)view, 0, 0, (unsigned)w0, (unsigned)h0, AllPlanes, ZPixmap);
    if (!im) return false;
    const int big = std::max(w0, h0), W = big > 640 ? std::max(1, w0 * 640 / big) : w0, H = big > 640 ? std::max(1, h0 * 640 / big) : h0;
    std::vector<unsigned char> px((size_t)W * H * 4, 255);
    const unsigned long mask[3] = {im->red_mask, im->green_mask, im->blue_mask};
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {   // the mean of the pixels that fall together
        const int x0 = x * w0 / W, x1 = std::max(x0 + 1, (x + 1) * w0 / W), y0 = y * h0 / H, y1 = std::max(y0 + 1, (y + 1) * h0 / H);
        double sum[3] = {};
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const unsigned long v = XGetPixel(im, i, j); for (int c = 0; c < 3; c++) if (mask[c]) sum[c] += (double)(v & mask[c]) / (double)mask[c]; }
        for (int c = 0; c < 3; c++) px[((size_t)y * W + x) * 4 + (size_t)c] = (unsigned char)std::lround(255 * sum[c] / ((x1 - x0) * (y1 - y0)));
    }
    XDestroyImage(im);
    if (!plugSnapWrite(file, W, H, px)) return false;
    err.clear(); return true;
}
void plugShotStart() {}
void plugShotRun(double seconds) {   // a child of its own: this thread is the main one, nobody else calls plugUiRun
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < end) {
        { std::unique_lock<std::mutex> l(gM); gCv.wait_for(l, std::chrono::milliseconds(20), [] { return !gCalls.empty(); }); }
        run(false);
    }
}
}  // namespace al
