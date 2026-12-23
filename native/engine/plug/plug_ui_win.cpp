// The plug-ins' own windows in alengine on Windows (task NB N3 W4 part 2): see plug_ui.h. The Mac's plug_ui_mac.mm is the
// model: the main thread runs the window loop, the command loop runs on a thread of its own, and every call a VST3 plug-in
// expects on its UI thread goes through plugUiSync (a SendMessage to a hidden message-only window).
//  - The floating window: a small captioned window above other windows (topmost), close and minimise buttons, placed in the
//    middle of the screen with the pointer, each next one a little lower and to the right.
//  - The in-app panel (task NB N1 part 2): a borderless tool window that never takes the focus (WS_EX_NOACTIVATE, clicks on
//    a knob leave the app in front with the keyboard), hidden until the page's first frame.
//  - Places: the shell turns the page's frame into the screen's physical pixels (Electron's screen.dipToScreenPoint) and
//    the engine is per-monitor DPI aware, so (x, y) is used as it comes. Sizes go back to the shell in DIPs (the plug-in's
//    pixels divided by the window's scale), as Electron measures and as the Mac's points are.
//  - Keys: while one of these windows has the keyboard, keys go to the page as on the Mac (scan codes to the Mac's key
//    numbers, plug_keys.h); Control-W closes the plug-in window; keys typed into a text field stay with the plug-in.
// Set AL_ENGINE_NO_UI=1 to run without the window loop.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <process.h>
#include "plug_ui.h"
#include "plug_snap.h"
#include "../../host/plugin_api.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <set>
#include <thread>

namespace {
const UINT kSyncMsg = WM_APP + 0x421;
const UINT kPostMsg = WM_APP + 0x422;
const wchar_t* kFloatClass = L"FortuanPlugWindow";
const wchar_t* kPanelClass = L"FortuanPlugPanel";
const wchar_t* kSyncClass = L"FortuanPlugSync";

struct OpenWin {
    HWND win = nullptr;
    std::shared_ptr<al::PluginInstance> p;
    std::function<void()> onClosed;
    bool panel = false, wantShow = false, placed = false;
    bool hand = false;    // a click went into it since it opened (said once: plugUiHand)
    int cw = 0, ch = 0;   // the plug-in's view in pixels (the client area)
    double zoom = 1;      // the user's, on top of the screen's scale
    std::string cuts;     // what of the app lies over the panel (PlugFrame::cuts)
};
std::map<std::string, OpenWin> gOpen;   // main thread only
std::atomic<bool> gLoop{false};
DWORD gMainTid = 0;
HWND gSync = nullptr;
bool gBehind = false, gAppShown = true;
int gCascade = 0;
std::function<void(const al::PlugKey&)> gKeySink;
std::function<void(const std::string&, int, int)> gSizeSink;
std::set<int> gHeld;   // Mac key numbers sent down and not yet up

std::wstring wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n > 0 ? n : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string utf8(const wchar_t* w, int n) {
    if (n <= 0) return "";
    int m = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
    std::string s(m > 0 ? m : 0, '\0');
    if (m > 0) WideCharToMultiByte(CP_UTF8, 0, w, n, &s[0], m, nullptr, nullptr);
    return s;
}

// GetDpiForWindow and the DPI awareness call are Windows 10 1607 and later: looked up, 96 (100 %) without them
UINT dpiOf(HWND h) {
    typedef UINT(WINAPI * Fn)(HWND);
    static Fn fn = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    UINT d = fn && h ? fn(h) : 96;
    return d ? d : 96;
}
int toDip(int px, HWND h) { const int d = (int)dpiOf(h); return (int)(((long long)px * 96 + d / 2) / d); }

OpenWin* findWin(HWND h) {
    for (auto& kv : gOpen) if (kv.second.win == h) return &kv.second;
    return nullptr;
}
const std::string* keyOf(HWND h) {
    for (auto& kv : gOpen) if (kv.second.win == h) return &kv.first;
    return nullptr;
}

void releaseHeld() {
    if (!gKeySink) { gHeld.clear(); return; }
    std::set<int> h; h.swap(gHeld);
    for (int vk : h) { al::PlugKey k; k.down = false; k.vk = vk; gKeySink(k); }
}

void panelShow(OpenWin& o) {
    if (!o.panel || !o.win) return;
    if (o.wantShow && o.placed && gAppShown && !gBehind) {
        if (!IsWindowVisible(o.win)) ShowWindow(o.win, SW_SHOWNOACTIVATE);
        SetWindowPos(o.win, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else if (IsWindowVisible(o.win)) ShowWindow(o.win, SW_HIDE);
}

void closeOne(const std::string& key) {
    auto it = gOpen.find(key);
    if (it == gOpen.end()) return;
    OpenWin w = it->second;
    gOpen.erase(it);
    if (w.win && GetForegroundWindow() == w.win) releaseHeld();
    if (w.p) w.p->closeEditor();
    if (w.win) DestroyWindow(w.win);
}

// the window's outer size for a client area of cw x ch (its own style)
void setClient(HWND h, int cw, int ch, bool keepTopLeft) {
    RECT r{0, 0, cw, ch};
    AdjustWindowRectEx(&r, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE));
    (void)keepTopLeft;   // SetWindowPos sizes from the top-left corner, which stays
    SetWindowPos(h, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
}

LRESULT CALLBACK plugProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_CLOSE: {   // the close button or Alt-F4: tell the engine, then close
            const std::string* k = keyOf(h);
            if (!k) break;
            const std::string key = *k;
            std::function<void()> cb = gOpen[key].onClosed;
            closeOne(key);
            if (cb) cb();
            return 0;
        }
        case WM_MOUSEACTIVATE: {   // every click into a window that is not the active one, also on the plug-in's own child windows
            OpenWin* o = findWin(h);
            if (o && !o->hand) {
                o->hand = true;
                if (const std::string* k = keyOf(h)) { const std::string key = *k; al::plugUiHand(key); }
            }
            if (o && o->panel) return MA_NOACTIVATE;   // a click on a knob keeps the app in front with the keyboard
            break;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) releaseHeld();
            break;
        case WM_SIZE: {   // the plug-in resized its view (or the user, for a floating window): the page's hole follows
            OpenWin* o = findWin(h);
            const std::string* k = keyOf(h);
            if (o && k && wp != SIZE_MINIMIZED) {
                o->cw = LOWORD(lp); o->ch = HIWORD(lp);
                if (o->panel && gSizeSink && o->cw > 0 && o->ch > 0) gSizeSink(*k, toDip(o->cw, h), toDip(o->ch, h));
            }
            break;
        }
        case WM_DPICHANGED: {   // a floating window moved to a screen with another scale: take the system's suggestion
            const RECT* r = (const RECT*)lp;
            if (r) SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND: {   // black behind the plug-in while it draws (as the Mac's panel)
            RECT r; GetClientRect(h, &r);
            FillRect((HDC)wp, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
            return 1;
        }
        default: break;
    }
    return DefWindowProcW(h, m, wp, lp);
}

LRESULT CALLBACK syncProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == kSyncMsg) {
        auto* f = (const std::function<void()>*)lp;
        if (f) (*f)();
        return 0;
    }
    if (m == kPostMsg) {
        std::unique_ptr<std::function<void()>> f((std::function<void()>*)lp);
        if (f && *f) (*f)();
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

void registerClasses() {
    HINSTANCE hi = GetModuleHandleW(nullptr);
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c); c.lpfnWndProc = plugProc; c.hInstance = hi; c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512) /* IDC_ARROW */);
    c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); c.style = CS_DBLCLKS;
    c.lpszClassName = kFloatClass; RegisterClassExW(&c);
    c.lpszClassName = kPanelClass; RegisterClassExW(&c);
    WNDCLASSEXW s{};
    s.cbSize = sizeof(s); s.lpfnWndProc = syncProc; s.hInstance = hi; s.lpszClassName = kSyncClass;
    RegisterClassExW(&s);
}

const DWORD kFloatStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
const DWORD kFloatEx = WS_EX_TOPMOST;
const DWORD kPanelStyle = WS_POPUP | WS_CLIPCHILDREN;
const DWORD kPanelEx = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;

// ---- keys ----
bool ourRoot(HWND h, HWND& root) {
    root = h ? GetAncestor(h, GA_ROOT) : nullptr;
    return root && findWin(root);
}
bool pluginTypes(HWND focus) {   // a text field of the plug-in's own (Win32 edit controls): its keys stay its own
    wchar_t cls[64] = {0};
    if (!focus || !GetClassNameW(focus, cls, 63)) return false;
    return _wcsicmp(cls, L"Edit") == 0 || _wcsnicmp(cls, L"RichEdit", 8) == 0 || _wcsicmp(cls, L"RICHEDIT50W") == 0;
}
unsigned modsNow() {
    auto dn = [](int vk) { return (GetKeyState(vk) & 0x8000) != 0; };
    return (dn(VK_SHIFT) ? 1u : 0u) | (dn(VK_CONTROL) ? 2u : 0u) | (dn(VK_MENU) ? 4u : 0u) | ((dn(VK_LWIN) || dn(VK_RWIN)) ? 8u : 0u) |
           ((GetKeyState(VK_CAPITAL) & 1) ? 16u : 0u);
}
bool isModifierVk(int mac) { return mac == 0x38 || mac == 0x3C || mac == 0x3B || mac == 0x3E || mac == 0x3A || mac == 0x3D || mac == 0x37 || mac == 0x36 || mac == 0x39; }
// the typed text with Shift and the layout, without Control, Alt and the Windows key (as the Mac's charactersIgnoringModifiers)
std::string typed(UINT vk, UINT scan) {
    BYTE ks[256];
    if (!GetKeyboardState(ks)) return "";
    ks[VK_CONTROL] = ks[VK_LCONTROL] = ks[VK_RCONTROL] = 0;
    ks[VK_MENU] = ks[VK_LMENU] = ks[VK_RMENU] = 0;
    ks[VK_LWIN] = ks[VK_RWIN] = 0;
    wchar_t buf[8];
    const int n = ToUnicode(vk, scan, ks, buf, 8, 4 /* leave dead-key state alone (Windows 10 1607+) */);
    return n > 0 ? utf8(buf, n) : "";
}
// true: the message is used up (Control-W closed the window)
bool onKey(const MSG& msg) {
    if (msg.message != WM_KEYDOWN && msg.message != WM_KEYUP && msg.message != WM_SYSKEYDOWN && msg.message != WM_SYSKEYUP) return false;
    HWND root;
    if (!gKeySink || !ourRoot(msg.hwnd, root)) return false;
    const int scan = (int)((msg.lParam >> 16) & 0xFF);
    const bool ext = ((msg.lParam >> 24) & 1) != 0;
    const int mac = al::plugKeyFromWinScan(scan, ext);
    if (mac < 0) return false;
    al::PlugKey k; k.vk = mac; k.mods = modsNow();
    k.down = msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN;
    if (k.down) {
        if (mac == 0x0D && (k.mods & 2u) && !(k.mods & 13u)) {   // Control-W: close this plug-in window
            PostMessageW(root, WM_CLOSE, 0, 0);
            return true;
        }
        if (!isModifierVk(mac) && pluginTypes(msg.hwnd)) return false;
        k.rep = ((msg.lParam >> 30) & 1) != 0;
        if (!isModifierVk(mac)) k.chars = typed((UINT)msg.wParam, (UINT)scan);
        gHeld.insert(mac);
    } else if (!gHeld.erase(mac)) return false;
    gKeySink(k);
    return false;   // the plug-in sees it too (its own shortcuts)
}

void dpiAware() {
    typedef BOOL(WINAPI * Fn)(HANDLE);
    Fn fn = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (fn) fn((HANDLE)(LONG_PTR)-4 /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */);
}
}  // namespace

namespace al {

int plugUiMain(const std::function<int()>& body) {
    const char* no = getenv("AL_ENGINE_NO_UI");
    if (no && *no && *no != '0') return body();
    dpiAware();
    OleInitialize(nullptr);   // plug-ins' drag and drop and clipboard expect OLE on their UI thread
    registerClasses();
    gSync = CreateWindowExW(0, kSyncClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!gSync) return body();
    gMainTid = GetCurrentThreadId();
    gLoop = true;
    std::function<int()> b = body;
    std::thread([b] {
        const int rc = b();
        fflush(stdout); fflush(stderr);
        _exit(rc);   // the command loop has shut everything down; the window loop never returns by itself
    }).detach();
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (onKey(msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

void plugUiSync(const std::function<void()>& f) {
    if (!gLoop.load() || GetCurrentThreadId() == gMainTid) { f(); return; }
    SendMessageW(gSync, kSyncMsg, 0, (LPARAM)&f);   // waits until the main thread has run it
}

void plugUiPost(std::function<void()> f) {
    if (!gLoop.load()) return;
    auto* p = new std::function<void()>(std::move(f));
    if (!PostMessageW(gSync, kPostMsg, 0, (LPARAM)p)) delete p;
}

bool plugUiWindows() { return gLoop.load(); }

void plugUiPump(int ms) {
    MSG m;
    PeekMessageW(&m, gSync, kSyncMsg, kSyncMsg, PM_NOREMOVE);   // runs what other threads sent to this thread's windows, takes nothing out
    MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)ms, QS_SENDMESSAGE);
    PeekMessageW(&m, gSync, kSyncMsg, kSyncMsg, PM_NOREMOVE);
}

// task NUI13: Fortuan Native's main thread runs its own message loop; plug-in windows open on it and plugUiSync sends
// to a message-only window made on it (handled whenever that loop pumps). Call on the app's main thread.
void plugUiAttach() {
    if (gLoop.load()) return;
    const char* no = getenv("AL_ENGINE_NO_UI");
    if (no && *no && *no != '0') return;
    OleInitialize(nullptr);   // S_FALSE when the app did it already
    registerClasses();
    gSync = CreateWindowExW(0, kSyncClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!gSync) return;
    gMainTid = GetCurrentThreadId();
    gLoop = true;
}

bool plugUiOpen(const std::string& key, const std::string& title, std::shared_ptr<PluginInstance> p, std::function<void()> onClosed,
                int& w, int& h, std::string& err, bool inApp) {
    if (!gLoop.load()) { err = "the engine runs without windows (AL_ENGINE_NO_UI)"; return false; }
    if (!p) { err = "no such plug-in"; return false; }
    auto it = gOpen.find(key);
    if (it != gOpen.end()) {
        OpenWin& o = it->second;
        if (o.panel) panelShow(o);
        else { if (IsIconic(o.win)) ShowWindow(o.win, SW_RESTORE); SetForegroundWindow(o.win); }
        w = toDip(o.cw, o.win); h = toDip(o.ch, o.win);
        return true;
    }
    std::wstring t = wide(title.empty() ? std::string("Plug-in") : title);
    HWND win = CreateWindowExW(inApp ? kPanelEx : kFloatEx, inApp ? kPanelClass : kFloatClass, t.c_str(), inApp ? kPanelStyle : kFloatStyle,
                               CW_USEDEFAULT, CW_USEDEFAULT, 600, 400, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!win) { err = "Windows did not make the plug-in's window"; return false; }
    OpenWin o; o.win = win; o.p = p; o.onClosed = std::move(onClosed); o.panel = inApp;
    gOpen[key] = o;   // before the plug-in attaches: its first resize finds the window
    int pw = 0, ph = 0;
    const std::string k0 = key;
    const bool ok = p->openEditor((void*)win, pw, ph, [k0](int nw, int nh) {
        if (nw <= 0 || nh <= 0) return;
        auto i = gOpen.find(k0);
        if (i == gOpen.end() || !i->second.win) return;
        setClient(i->second.win, nw, nh, true);   // the top-left corner stays (a panel's stays on the page's hole)
    }, err);
    if (!ok) { gOpen.erase(key); DestroyWindow(win); if (err.empty()) err = "the plug-in did not open its window"; return false; }
    if (const double s = dpiOf(win) / 96.0; s > 1.001) p->scaleEditor(s, pw, ph);   // a sharp screen: as big as on any other
    if (pw > 0 && ph > 0) setClient(win, pw, ph, true);
    RECT cr; GetClientRect(win, &cr);
    gOpen[key].cw = cr.right; gOpen[key].ch = cr.bottom;
    w = toDip(cr.right, win); h = toDip(cr.bottom, win);
    if (inApp) return true;   // hidden until the page sends where its hole is
    // in the middle of the screen with the pointer, each next one a little lower and to the right
    POINT pt; GetCursorPos(&pt);
    MONITORINFO mi{}; mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mi);
    const RECT vis = mi.rcWork;
    RECT wr; GetWindowRect(win, &wr);
    const int ww = wr.right - wr.left, wh = wr.bottom - wr.top, off = (int)(24 * dpiOf(win) / 96) * (gCascade++ % 8);
    int x = (vis.left + vis.right) / 2 - ww / 2 + off, y = (vis.top + vis.bottom) / 2 - wh / 2 + off;
    if (x + ww > vis.right) x = vis.right - ww;
    if (x < vis.left) x = vis.left;
    if (y + wh > vis.bottom) y = vis.bottom - wh;
    if (y < vis.top) y = vis.top;
    SetWindowPos(win, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE);
    if (!gBehind) { ShowWindow(win, SW_SHOW); SetForegroundWindow(win); }
    return true;
}

int plugUiBehind(bool behind) {
    gBehind = behind; int n = 0;
    for (auto& kv : gOpen) {
        HWND w = kv.second.win; if (!w) continue;
        const bool was = IsWindowVisible(w) != 0;
        if (kv.second.panel) { panelShow(kv.second); n += was != (IsWindowVisible(w) != 0); continue; }
        if (behind) { if (was) { ShowWindow(w, SW_HIDE); n++; } }
        else if (!was && !IsIconic(w)) { ShowWindow(w, SW_SHOWNOACTIVATE); n++; }
    }
    return n;
}

void plugUiKeySink(std::function<void(const PlugKey&)> sink) {
    plugUiSync([&] { gKeySink = std::move(sink); });
}

void plugUiSizeSink(std::function<void(const std::string&, int, int)> sink) {
    plugUiSync([&] { gSizeSink = std::move(sink); });
}

// a floating window becomes an in-app panel (the plug-in's view stays in it, still open): new style, same window
static void toPanel(OpenWin& o) {
    if (GetForegroundWindow() == o.win) releaseHeld();
    ShowWindow(o.win, SW_HIDE);
    SetWindowLongPtrW(o.win, GWL_STYLE, (LONG_PTR)kPanelStyle);
    SetWindowLongPtrW(o.win, GWL_EXSTYLE, (LONG_PTR)kPanelEx);
    SetWindowPos(o.win, HWND_TOPMOST, 0, 0, o.cw, o.ch, SWP_NOMOVE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    o.panel = true; o.placed = false; o.wantShow = false;
}

// the panel is left out where the app shows something over it (a menu, a window)
static void cutPanel(OpenWin& o, const std::string& cuts) {
    if (o.cuts == cuts) return;
    o.cuts = cuts;
    const std::vector<PlugCut> cs = plugCuts(cuts);
    if (cs.empty()) { SetWindowRgn(o.win, nullptr, TRUE); return; }
    const double k = dpiOf(o.win) / 96.0;
    const int r = (int)std::lround(2 * kPlugCutRound * k);
    HRGN all = CreateRectRgn(0, 0, 16384, 16384);   // (it may get bigger under an open menu)
    for (const PlugCut& c : cs) {
        HRGN one = CreateRoundRectRgn((int)std::floor(c.x * k), (int)std::floor(c.y * k), (int)std::ceil((c.x + c.w) * k) + 1, (int)std::ceil((c.y + c.h) * k) + 1, r, r);
        CombineRgn(all, all, one, RGN_DIFF);
        DeleteObject(one);
    }
    if (!SetWindowRgn(o.win, all, TRUE)) DeleteObject(all);   // (else the window owns it)
}

bool plugUiFrame(const std::string& key, const PlugFrame& f, int& w, int& h, std::string& err) {
    if (!plugFrameOk(f, err)) return false;
    auto it = gOpen.find(key);
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    if (!o.panel) toPanel(o);
    SetWindowPos(o.win, HWND_TOPMOST, (int)std::lround(f.x), (int)std::lround(f.y), 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    o.placed = true; o.wantShow = f.show;
    cutPanel(o, f.cuts);
    panelShow(o);
    w = toDip(o.cw, o.win); h = toDip(o.ch, o.win);
    return true;
}

// task VF: the page's corner grip (DIP) resizes a plug-in that allows it (its view in pixels); the top-left corner stays
bool plugUiResize(const std::string& key, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    if (!o.p || !o.p->editorCanResize()) { err = "this plug-in keeps its own size"; return false; }
    const int dpi = (int)dpiOf(o.win);
    int nw = (int)((long long)w * dpi / 96), nh = (int)((long long)h * dpi / 96);
    if (!o.p->resizeEditor(nw, nh)) { err = "the plug-in did not take that size"; return false; }
    setClient(o.win, nw, nh, true);
    RECT cr; GetClientRect(o.win, &cr);
    o.cw = cr.right; o.ch = cr.bottom;
    w = toDip(o.cw, o.win); h = toDip(o.ch, o.win);
    return true;
}

bool plugUiCanResize(const std::string& key) {
    auto it = gOpen.find(key);
    return it != gOpen.end() && it->second.p && it->second.p->editorCanResize();
}

bool plugUiHasRoom(const std::string& key) { return plugUiCanResize(key); }

// The plug-in draws itself bigger (VST3 setContentScaleFactor, CLAP set_scale): the screen's scale times the zoom.
bool plugUiZoom(const std::string& key, double zoom, int& w, int& h, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !it->second.p) { err = "this plug-in's window is not open"; return false; }
    const double z = zoom < 0.5 ? 0.5 : zoom > 3 ? 3 : zoom;
    HWND win = it->second.win;
    int nw = it->second.cw, nh = it->second.ch;
    if (!it->second.p->scaleEditor(z * dpiOf(win) / 96.0, nw, nh)) { err = "it draws at one size only"; return false; }
    it = gOpen.find(key);   // (the plug-in ran its own code)
    if (it == gOpen.end()) { err = "this plug-in's window is not open"; return false; }
    OpenWin& o = it->second;
    o.zoom = z;
    if (nw > 0 && nh > 0) setClient(win, nw, nh, true);
    RECT cr; GetClientRect(win, &cr);
    o.cw = cr.right; o.ch = cr.bottom;
    w = toDip(o.cw, win); h = toDip(o.ch, win);
    return true;
}
double plugUiZoomOf(const std::string& key) {
    auto it = gOpen.find(key);
    return it != gOpen.end() ? it->second.zoom : 1;
}

bool plugUiSnapSpot(const std::string& key, PlugSnapSpot&, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !IsWindowVisible(it->second.win)) { err = "this plug-in's window is not in view"; return false; }
    if (!it->second.cuts.empty()) { err = kPlugCovered; return false; }
    return true;   // no window server to ask: plugUiSnap
}

bool plugUiSnap(const std::string& key, const std::string& file, std::string& err) {
    auto it = gOpen.find(key);
    if (it == gOpen.end() || !it->second.win || !IsWindowVisible(it->second.win)) { err = "this plug-in's window is not in view"; return false; }
    if (!it->second.cuts.empty()) { err = kPlugCovered; return false; }
    return plugSnapView((void*)it->second.win, it->second.cw, it->second.ch, file, err);
}

int plugUiApp(bool shown) {
    gAppShown = shown; int n = 0;
    for (auto& kv : gOpen) {
        if (!kv.second.panel || !kv.second.win) continue;
        const bool was = IsWindowVisible(kv.second.win) != 0;
        panelShow(kv.second);
        n += was != (IsWindowVisible(kv.second.win) != 0);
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
