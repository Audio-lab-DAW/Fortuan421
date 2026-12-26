// Fortuan Native: the Linux platform layer. One SDL3 window without a title bar, one OpenGL surface that Skia (Ganesh) draws
// into, frame clock = the buffer swap (display rate, no frames while the app core has nothing to draw; then the loop sleeps
// until an event comes). SDL carries what differs between desktops: mouse, touchpad, keyboard and input methods, clipboard,
// the desktop's own file dialogs, drag and drop, displays and their scale.
// It opens an X11 window (XWayland on a Wayland desktop) because plug-in windows can only live in one; FORTUAN_WAYLAND=1, or
// a computer without X11, gives a Wayland window, there without plug-in windows.
// Settings in $XDG_CONFIG_HOME/Fortuan Native.
//   fortuan --selftest <dir>          offscreen OpenGL check (CI; Mesa's software driver without a GPU)
//   fortuan --selftest-window <dir>   opens the window, runs 4 s, writes window.json
#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>
#include <spawn.h>
#include <sys/wait.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fn_version.h"
#include "bench/b1.h"
#include "core/app_core.h"
#include "core/shader_cache.h"
#include "core/ui/widgets.h"
#include "frame/relaunch.h"
#include "frame/update_install.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"
#include "include/gpu/GpuTypes.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/gl/GrGLAssembleInterface.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
#include "include/gpu/ganesh/gl/GrGLInterface.h"
#include "platform/fontmgr.h"
#include "platform/gpu_selftest.h"
#include "platform/input_devices.h"
#include "platform/linux/main_thread.h"
#include "platform/linux/settings_dir.h"
#include "platform/linux/x11.h"
#include "platform/window_place.h"
#ifdef FN_ENGINE
#include "song/engine.h"
#endif

extern char** environ;

namespace fs = std::filesystem;

namespace {

constexpr const char* kAppId = "com.fortuan.Fortuan";  // the desktop file's name: the desktop finds the icon with it

double nowSec() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
std::string utf8(const fs::path& p) { const auto s = p.u8string(); return {s.begin(), s.end()}; }
std::string envText(const char* n) { const char* v = std::getenv(n); return v ? v : ""; }

// ---- other threads hand their work to the main one; an SDL event wakes it
std::mutex gCallsM;
std::vector<std::function<void()>> gCalls;
std::atomic<bool> gWoken{false}, gEngineReady{false}, gPlugins{false};
void wake() {
  if (gWoken.exchange(true)) return;
  SDL_Event e{};
  e.type = SDL_EVENT_USER;
  if (!SDL_PushEvent(&e)) gWoken = false;
}

uint32_t modsOf(SDL_Keymod k) {
  uint32_t m = 0;
  if (k & SDL_KMOD_SHIFT) m |= fn::kShift;
  if (k & SDL_KMOD_CTRL) m |= fn::kCtrl;
  if (k & SDL_KMOD_ALT && !(k & SDL_KMOD_MODE)) m |= fn::kAlt;  // AltGr writes characters
  if (k & SDL_KMOD_GUI) m |= fn::kCmd;
  return m;
}
uint32_t mods() { return modsOf(SDL_GetModState()); }

uint8_t posOf(SDL_Scancode s) {  // fn::KeyEvent::pos
  static constexpr SDL_Scancode K[] = {SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8,
      SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y,
      SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D,
      SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_Z,
      SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH};
  for (size_t i = 0; i < std::size(K); ++i) if (K[i] == s) return (uint8_t)(i + 1);
  return 0;
}

fn::Key keyOf(const SDL_KeyboardEvent& e) {
  using fn::Key;
  if (e.scancode == SDL_SCANCODE_NONUSBACKSLASH) return Key::Iso;
  const SDL_Keycode k = e.key;
  if (k >= SDLK_F13 && k <= SDLK_F24) return Key(int(Key::F13) + int(k - SDLK_F13));
  if (!(e.mod & SDL_KMOD_NUM)) switch (k) {  // the keypad moves the cursor
    case SDLK_KP_0: return Key::Insert;
    case SDLK_KP_1: return Key::End;
    case SDLK_KP_2: return Key::Down;
    case SDLK_KP_3: return Key::PageDown;
    case SDLK_KP_4: return Key::Left;
    case SDLK_KP_6: return Key::Right;
    case SDLK_KP_7: return Key::Home;
    case SDLK_KP_8: return Key::Up;
    case SDLK_KP_9: return Key::PageUp;
    case SDLK_KP_PERIOD: case SDLK_KP_COMMA: return Key::Delete;
    default: break;
  }
  switch (k) {
    case SDLK_ESCAPE: return Key::Escape;
    case SDLK_RETURN: case SDLK_KP_ENTER: return Key::Enter;
    case SDLK_TAB: case SDLK_LEFT_TAB: return Key::Tab;
    case SDLK_BACKSPACE: return Key::Backspace;
    case SDLK_DELETE: return Key::Delete;
    case SDLK_SPACE: return Key::Space;
    case SDLK_LEFT: return Key::Left;
    case SDLK_RIGHT: return Key::Right;
    case SDLK_UP: return Key::Up;
    case SDLK_DOWN: return Key::Down;
    case SDLK_HOME: return Key::Home;
    case SDLK_END: return Key::End;
    case SDLK_PAGEUP: return Key::PageUp;
    case SDLK_PAGEDOWN: return Key::PageDown;
    case SDLK_INSERT: return Key::Insert;
    case SDLK_F1: return Key::F1;
    case SDLK_F2: return Key::F2;
    case SDLK_F3: return Key::F3;
    case SDLK_F4: return Key::F4;
    case SDLK_F5: return Key::F5;
    case SDLK_F6: return Key::F6;
    case SDLK_F7: return Key::F7;
    case SDLK_F8: return Key::F8;
    case SDLK_F9: return Key::F9;
    case SDLK_F10: return Key::F10;
    case SDLK_F11: return Key::F11;
    case SDLK_F12: return Key::F12;
    case SDLK_SEMICOLON: return Key::Semicolon;
    case SDLK_APOSTROPHE: return Key::Quote;
    case SDLK_LEFTBRACKET: return Key::LeftBracket;
    case SDLK_RIGHTBRACKET: return Key::RightBracket;
    case SDLK_BACKSLASH: return Key::Backslash;
    case SDLK_PERIOD: case SDLK_KP_PERIOD: case SDLK_KP_COMMA: return Key::Period;
    case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: return Key::Plus;
    case SDLK_MINUS: case SDLK_KP_MINUS: return Key::Minus;
    case SDLK_COMMA: return Key::Comma;
    case SDLK_GRAVE: return Key::Grave;
    case SDLK_SLASH: case SDLK_KP_DIVIDE: return Key::Slash;
    default: return k < 128 ? fn::letterKey((char)k) : Key::Unknown;
  }
}
fn::Key padOf(const SDL_KeyboardEvent& e) {
  using fn::Key;
  const bool num = e.mod & SDL_KMOD_NUM;
  switch (e.scancode) {
    case SDL_SCANCODE_KP_ENTER: return Key::PadEnter;
    case SDL_SCANCODE_KP_PLUS: return Key::PadPlus;
    case SDL_SCANCODE_KP_MINUS: return Key::PadMinus;
    case SDL_SCANCODE_KP_MULTIPLY: return Key::PadStar;
    case SDL_SCANCODE_KP_DIVIDE: return Key::PadSlash;
    case SDL_SCANCODE_KP_PERIOD: return num ? Key::PadPeriod : Key::Unknown;
    case SDL_SCANCODE_KP_0: return num ? Key::Pad0 : Key::Unknown;
    default:
      if (num && e.scancode >= SDL_SCANCODE_KP_1 && e.scancode <= SDL_SCANCODE_KP_9) return Key(int(Key::Pad1) + int(e.scancode - SDL_SCANCODE_KP_1));
      return Key::Unknown;
  }
}

std::string shortcutText(const fn::MenuItem& it) {
  if (!it.keyText.empty()) return it.keyText;
  std::string k;
  switch (it.key) {
    case fn::Key::Comma: k = ","; break;
    case fn::Key::Slash: k = "/"; break;
    case fn::Key::Unknown: return "";
    default: k = std::string(1, fn::keyChar(it.key) ? fn::keyChar(it.key) : '?');
  }
  return std::string("Ctrl+") + (it.altShortcut ? "Alt+" : "") + (it.shiftShortcut ? "Shift+" : "") + k;
}

// ONE OpenGL context and Skia context for the app.
struct Gpu {
  SDL_GLContext gl = nullptr;
  void* own = nullptr;  // the same as GLX knows it
  fn::ShaderCache shaders;  // ctx uses it: declared before it
  int warmed = 0;
  sk_sp<GrDirectContext> ctx;
  std::string name = "OpenGL", id;
  static void ask(int profile, int major, int minor) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
  }
  static SDL_Window* makeWindow(const char* title, int w, int h, SDL_WindowFlags flags) {
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    ask(SDL_GL_CONTEXT_PROFILE_CORE, 3, 2);
    return SDL_CreateWindow(title, w, h, flags | SDL_WINDOW_OPENGL);
  }
  bool make(SDL_Window* w) {
    if (!w) return false;
    gl = SDL_GL_CreateContext(w);
    if (!gl) { ask(SDL_GL_CONTEXT_PROFILE_ES, 3, 0); gl = SDL_GL_CreateContext(w); }  // small boards
    if (!gl) { ask(SDL_GL_CONTEXT_PROFILE_COMPATIBILITY, 2, 1); gl = SDL_GL_CreateContext(w); }
    if (!gl) return false;
    own = fn::platform::x11::glContext();
    SDL_GL_SetSwapInterval(1);
    sk_sp<const GrGLInterface> in = GrGLMakeAssembledInterface(nullptr, [](void*, const char n[]) {
      return std::string_view(n).starts_with("egl") ? nullptr : (GrGLFuncPtr)SDL_GL_GetProcAddress(n);  // GLX has an address for those too, a wrong one
    });
    if (!in) return false;
    auto text = [&](GrGLenum what) { const GrGLubyte* s = in->fFunctions.fGetString(what); return std::string(s ? (const char*)s : "?"); };
    const std::string card = text(0x1F01);  // GL_RENDERER, GL_VERSION
    id = card + " " + text(0x1F02);
    if (card.find("llvmpipe") != std::string::npos || card.find("softpipe") != std::string::npos) name = "OpenGL (software)";
    GrContextOptions opts;
    opts.fPersistentCache = &shaders;
    ctx = GrDirectContexts::MakeGL(in, opts);
    return ctx != nullptr;
  }
  void use(SDL_Window* w) {  // a plug-in may have drawn with its own context since
    if (fn::platform::x11::glContext() == own) return;
    SDL_GL_MakeCurrent(w, nullptr);  // SDL does nothing for the one it takes for the current one
    SDL_GL_MakeCurrent(w, gl);
  }
  // the shaders kept from earlier runs, before the first frame (task ONE)
  void openShaders(const std::string& settingsDir) {
    shaders.open(settingsDir, name + " " + id);
    warmed = shaders.warm(ctx.get(), 150);
  }
};
Gpu gGpu;

void onGpuDone(void* slot, const skgpu::GpuStats& s) {
  if (s.elapsedTime) *static_cast<double*>(slot) = s.elapsedTime / 1e6;
}

}  // namespace

void fn::platform::onMain(std::function<void()> f) {
  {
    std::lock_guard g(gCallsM);
    gCalls.push_back(std::move(f));
  }
  wake();
}

std::string fn::platform::settingsFolder() {
  std::string base = envText("XDG_CONFIG_HOME");
  if (base.empty() || base[0] != '/') base = envText("HOME") + "/.config";
  base += "/Fortuan Native";
  std::error_code ec;
  fs::create_directories(base, ec);
  return base;
}

// ---------------------------------------------------------------------------------------------------------------
class LinuxWindow : public fn::Host {
 public:
  SDL_Window* win = nullptr;
  std::unique_ptr<fn::AppCore> core;
  sk_sp<SkFontMgr> fm = fn::makeSystemFontMgr();
  sk_sp<SkSurface> surface;
  int width = 0, height = 0;
  double lastFrame = -1, frameStart = -1, gpuMs = -1;
  bool skipped = false, fullScreen = false, quitting = false;
  std::string selftestDir;
  double selftestStart = -1;

  // SDL gives places in the window's own units (pixels on X11), the core wants points
  float density() const { const float d = win ? SDL_GetWindowPixelDensity(win) : 1; return d > 0 ? d : 1; }
  float scale() const { const float s = win ? SDL_GetWindowDisplayScale(win) : 1; return s > 0 ? s : 1; }
  float toPoints(float v) const { return v * density() / scale(); }
  float fromPoints(float v) const { return v * scale() / density(); }

  // ---- fn::Host ----
  void requestFrame() override {}  // only called on this thread, and the loop asks needsFrame() before it sleeps
  void wakeFromThread() override { gEngineReady = true; wake(); }
  std::vector<SDL_Cursor*> cursors = std::vector<SDL_Cursor*>(32);
  void setCursor(fn::Cursor c) override {
    SDL_Cursor*& k = cursors[(size_t)c];
    if (!k) k = makeCursor(c);
    if (k) SDL_SetCursor(k);
  }
  SDL_Cursor* makeCursor(fn::Cursor c) {
    std::vector<uint32_t> px;
    int side = 0;
    float hx = 0, hy = 0;
    if (fn::cursorPicture(c, scale(), px, side, hx, hy)) {
      for (uint32_t& p : px) {  // SDL multiplies by the alpha itself
        const uint32_t a = p >> 24;
        auto un = [&](int at) { return a ? std::min(255u, (((p >> at) & 255) * 255 + a / 2) / a) << at : 0; };
        p = a << 24 | un(16) | un(8) | un(0);
      }
      SDL_Surface* s = SDL_CreateSurfaceFrom(side, side, SDL_PIXELFORMAT_RGBA32, px.data(), side * 4);
      SDL_Cursor* k = s ? SDL_CreateColorCursor(s, (int)std::lround(hx * scale()), (int)std::lround(hy * scale())) : nullptr;
      SDL_DestroySurface(s);
      if (k) return k;
    }
    SDL_SystemCursor id = SDL_SYSTEM_CURSOR_DEFAULT;
    switch (c) {
      case fn::Cursor::Point: case fn::Cursor::Grab: case fn::Cursor::Grabbing: id = SDL_SYSTEM_CURSOR_POINTER; break;  // SDL has no open or closed hand
      case fn::Cursor::Text: id = SDL_SYSTEM_CURSOR_TEXT; break;
      case fn::Cursor::SizeH: id = SDL_SYSTEM_CURSOR_EW_RESIZE; break;
      case fn::Cursor::SizeV: id = SDL_SYSTEM_CURSOR_NS_RESIZE; break;
      case fn::Cursor::Move: id = SDL_SYSTEM_CURSOR_MOVE; break;
      case fn::Cursor::No: id = SDL_SYSTEM_CURSOR_NOT_ALLOWED; break;
      case fn::Cursor::Cross: case fn::Cursor::Copy: id = SDL_SYSTEM_CURSOR_CROSSHAIR; break;
      default: break;
    }
    return SDL_CreateSystemCursor(id);
  }
  void setClipboardText(const std::string& s) override { SDL_SetClipboardText(s.c_str()); }
  std::string clipboardText() override {
    char* t = SDL_GetClipboardText();
    std::string s = t ? t : "";
    SDL_free(t);
    return s;
  }
  bool openUrl(const std::string& url) override { return url.rfind("https://", 0) == 0 && SDL_OpenURL(url.c_str()); }

  // the desktop's own dialogs (its portal, or zenity); the answer may come on another thread
  struct Asked { std::function<void(std::vector<std::string>)> done; LinuxWindow* w; };
  static void answered(void* u, const char* const* files, int) {
    std::vector<std::string> out;
    const bool failed = !files;
    const std::string why = failed ? SDL_GetError() : "";
    for (; files && *files; ++files) out.push_back(*files);
    fn::platform::onMain([a = std::shared_ptr<Asked>((Asked*)u), out, failed, why] {
      if (!a->w->core) return;
      if (failed) a->w->core->ui().notify("No file dialog on this computer. Install xdg-desktop-portal or zenity (" + why + ")", 3);
      a->done(out);
    });
  }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override {
    static constexpr SDL_DialogFileFilter kinds[] = {{"All files", "*"}, {"Fortuan songs", "421"}};
    SDL_ShowOpenFileDialog(answered, new Asked{std::move(done), this}, win, kinds, 2, nullptr, true);
  }
  void openFolderDialog(std::function<void(std::string)> done) override {
    SDL_ShowOpenFolderDialog(answered, new Asked{[done = std::move(done)](std::vector<std::string> v) { done(v.empty() ? "" : v[0]); }, this}, win, nullptr, false);
  }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override {
    std::string at = suggested;
    if (at.find('/') == std::string::npos)
      if (const char* d = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS)) at = d + at;
    SDL_ShowSaveFileDialog(answered, new Asked{[done = std::move(done)](std::vector<std::string> v) { done(v.empty() ? "" : v[0]); }, this}, win, nullptr, 0, at.c_str());
  }

  void toggleFullScreen() override {
    if (!fullScreen) keepPlace();
    if (!SDL_SetWindowFullscreen(win, !fullScreen)) return;
    fullScreen = !fullScreen;
    fullChanged();
  }
  void fullChanged() {
    core->windowButton(fn::WindowPart::None, false);
    core->windowTopChanged();
    keepPlace();
  }

  // ---- no title bar and no menu bar row: the window's buttons and the menu button stand in the song tabs' row
  bool maximized() const { return win && (SDL_GetWindowFlags(win) & SDL_WINDOW_MAXIMIZED); }
  fn::WindowTop windowTop() override {
    fn::WindowTop t;
    t.left = 34;
    t.menu = true;  // in full screen too: there is no other way to the menu there
    t.buttons = !fullScreen;
    t.maximized = maximized();
    return t;
  }
  float topH = 27;
  void windowTopHeight(float h) override { topH = h; }
  void popMenuBar(float x, float y) override {
    fn::platform::onMain([this, x, y] { if (core) openMenuAt(x, y); });  // after the click that asked for it
  }
  void openMenuAt(float x, float y) {
    std::vector<fn::ui::MenuItem> bar;
    for (const fn::Menu& m : core->menusNow()) {
      fn::ui::MenuItem top;
      top.label = m.title;
      top.kids = rows(m.items);
      if (m.title == "Window") top.kids.insert(top.kids.begin(), {row("Minimize", fn::Command::Minimize), {"-"}});
      if (m.title == "File") { top.kids.push_back({"-"}); top.kids.push_back(row("Exit", fn::Command::Quit, "Alt+F4")); }
      if (m.title == "Help") { top.kids.push_back({"-"}); top.kids.push_back(row("About Fortuan", fn::Command::About)); }
      bar.push_back(std::move(top));
    }
    const float z = core->ui().zoom();
    fn::ui::openMenu(core->ui(), std::move(bar), SkPoint::Make(x / z, y / z));
  }
  fn::ui::MenuItem row(const std::string& label, fn::Command c, const std::string& key = "") {
    fn::ui::MenuItem r;
    r.label = label;
    r.shortcut = key;
    r.run = [this, c] { core->command(c); };
    return r;
  }
  std::vector<fn::ui::MenuItem> rows(const std::vector<fn::MenuItem>& items) {
    std::vector<fn::ui::MenuItem> out;
    for (const fn::MenuItem& it : items) {
      if (it.title.empty()) { out.push_back({"-"}); continue; }
      fn::ui::MenuItem r = row(it.title, it.cmd, shortcutText(it));
      if (!it.sub.empty()) { r.run = nullptr; r.shortcut.clear(); r.kids = rows(it.sub); }
      else {
        r.disabled = !core->menuEnabled(it.cmd);
        r.check = r.checked = core->menuChecked(it.cmd);
      }
      out.push_back(std::move(r));
    }
    return out;
  }
  static SDL_HitTestResult hitTest(SDL_Window*, const SDL_Point* p, void* u) {  // the window's edges, and the empty places of its top row that move it
    auto& w = *(LinuxWindow*)u;
    if (!w.core || w.fullScreen) return SDL_HITTEST_NORMAL;
    if (!w.maximized()) {
      int ww = 0, wh = 0;
      SDL_GetWindowSize(w.win, &ww, &wh);
      const int g = std::max(3, (int)std::lround(w.fromPoints(4))), c = 3 * g;
      const bool l = p->x < g, r = p->x >= ww - g, t = p->y < g, b = p->y >= wh - g;
      if (l || r || t || b) {
        const bool L = p->x < c, R = p->x >= ww - c, T = p->y < c, B = p->y >= wh - c;
        if (T && L) return SDL_HITTEST_RESIZE_TOPLEFT;
        if (T && R) return SDL_HITTEST_RESIZE_TOPRIGHT;
        if (B && L) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        if (B && R) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        return t ? SDL_HITTEST_RESIZE_TOP : b ? SDL_HITTEST_RESIZE_BOTTOM : l ? SDL_HITTEST_RESIZE_LEFT : SDL_HITTEST_RESIZE_RIGHT;
      }
    }
    return w.core->windowPart(w.toPoints((float)p->x), w.toPoints((float)p->y)) == fn::WindowPart::Drag ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
  }
  double dragAt = -1;  // the last press on an empty place of the top row
  void topPressed(const SDL_WindowEvent& e) {  // the desktop moves the window now
    float x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    x = toPoints(x);
    y = toPoints(y);
    if (core->windowPart(x, y) != fn::WindowPart::Drag) return;  // an edge
    // the press closes an open menu or ends typing
    core->pointer({fn::PointerEvent::Down, x, y, 0, 1, mods()});
    core->pointer({fn::PointerEvent::Up, x, y, 0, 1, mods()});
    const double t = (double)e.timestamp / 1e9;
    if (dragAt >= 0 && t - dragAt < 0.4) { dragAt = -1; swapMaximized(); }
    else dragAt = t;
  }
  void swapMaximized() { maximized() ? SDL_RestoreWindow(win) : SDL_MaximizeWindow(win); }
  fn::WindowPart hot = fn::WindowPart::None, pressed = fn::WindowPart::None;  // the window's own button under the pointer, and the held one
  static bool isButton(fn::WindowPart p) { return p == fn::WindowPart::Minimize || p == fn::WindowPart::Maximize || p == fn::WindowPart::Close; }
  // true = the pointer is the window buttons' business
  bool topMove(float x, float y, bool held) {
    fn::WindowPart p = held && pressed == fn::WindowPart::None ? fn::WindowPart::None : core->windowPart(x, y);
    if (!isButton(p)) p = fn::WindowPart::None;
    if (p != fn::WindowPart::None && hot == fn::WindowPart::None && pressed == fn::WindowPart::None) core->pointer({fn::PointerEvent::Leave});
    hot = p;
    const bool down = pressed != fn::WindowPart::None;
    core->windowButton(down && pressed != p ? fn::WindowPart::None : p, down);
    return down || p != fn::WindowPart::None;
  }
  void topRelease(float x, float y) {
    const fn::WindowPart was = pressed;
    pressed = fn::WindowPart::None;
    topMove(x, y, false);
    if (hot != was) return;
    if (was == fn::WindowPart::Close) quit();
    else if (was == fn::WindowPart::Minimize) minimize();
    else swapMaximized();
  }

  // ---- the window opens where it was left
  bool keepsPlace = false;
  fn::WindowPlace place;
  static std::vector<fn::Display> displays() {
    std::vector<fn::Display> out;
    int n = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&n);
    const SDL_DisplayID first = SDL_GetPrimaryDisplay();
    auto box = [](const SDL_Rect& r) { return fn::Box{(double)r.x, (double)r.y, (double)r.w, (double)r.h}; };
    for (int i = 0; i < n; ++i) {
      SDL_Rect all, open;
      if (!SDL_GetDisplayBounds(ids[i], &all)) continue;
      if (!SDL_GetDisplayUsableBounds(ids[i], &open)) open = all;
      const char* name = SDL_GetDisplayName(ids[i]);
      fn::Display d{name ? name : std::to_string(i), box(all), box(open)};
      if (ids[i] == first) out.insert(out.begin(), std::move(d));
      else out.push_back(std::move(d));
    }
    SDL_free(ids);
    return out;
  }
  void keepPlace() {
    if (!keepsPlace || !win || (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED)) return;
    const std::vector<fn::Display> d = displays();
    if (d.empty()) return;
    if (!fullScreen) {
      place.max = maximized();
      int x = 0, y = 0, w = 0, h = 0;
      if (!place.max && SDL_GetWindowPosition(win, &x, &y) && SDL_GetWindowSize(win, &w, &h)) place.box = {(double)x, (double)y, (double)w, (double)h};
    }
    place.full = fullScreen;
    fn::writePlace(settingsDir(), fn::placeText(place, d));
  }
  void minimize() override { SDL_MinimizeWindow(win); }
  void toFront() override {
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) SDL_RestoreWindow(win);
    SDL_RaiseWindow(win);
  }
  void quit() override { fn::platform::onMain([this] { if (core && core->closeAsked()) quitting = true; }); }
  std::string ownSettings;  // the self-tests' own settings folder: they must never touch the user's settings or crash marks
  std::string libraryDir() override {
    const char* d = ownSettings.empty() ? SDL_GetUserFolder(SDL_FOLDER_MUSIC) : nullptr;
    return d ? std::string(d) + "Fortuan/User Library" : fn::Host::libraryDir();
  }
  std::string settingsDir() override {
    if (ownSettings.empty()) return fn::platform::settingsFolder();
    std::error_code ec;
    fs::create_directories(fs::u8path(ownSettings), ec);
    return ownSettings;
  }
  bool moveToTrash(const std::string& path) override {  // freedesktop.org's trash in the home folder; gio for other disks
    std::error_code ec;
    const fs::path from = fs::absolute(fs::u8path(path), ec);
    if (ec || !fs::exists(fs::symlink_status(from, ec))) return false;
    std::string data = envText("XDG_DATA_HOME");
    if (data.empty()) data = envText("HOME") + "/.local/share";
    const fs::path bin = fs::u8path(data) / "Trash";
    if (envText("FLATPAK_ID").empty() && envText("SNAP").empty()) {  // (inside those the folder is not the user's trash)
      fs::create_directories(bin / "files", ec);
      fs::create_directories(bin / "info", ec);
      for (int i = 1; i < 1000; ++i) {
        const std::string name = utf8(from.stem()) + (i > 1 ? " " + std::to_string(i) : "") + utf8(from.extension());
        const fs::path info = bin / "info" / fs::u8path(name + ".trashinfo");
        FILE* f = std::fopen(info.c_str(), "wx");  // the name is ours when this file is new
        if (!f) { if (errno == EEXIST) continue; break; }
        std::string url;
        for (const unsigned char c : utf8(from)) {
          char b[4];
          if (std::isalnum(c) || std::string("/-_.~").find((char)c) != std::string::npos) url += (char)c;
          else { std::snprintf(b, sizeof b, "%%%02X", c); url += b; }
        }
        char when[32];
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
        localtime_r(&t, &tm);
        std::strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", &tm);
        std::fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", url.c_str(), when);
        std::fclose(f);
        std::error_code moved;
        if (!fs::exists(fs::symlink_status(bin / "files" / fs::u8path(name), ec))) fs::rename(from, bin / "files" / fs::u8path(name), moved);
        else moved = std::make_error_code(std::errc::file_exists);
        if (!moved) return true;
        fs::remove(info, ec);
        if (moved != std::errc::file_exists) break;
      }
    }
    std::string file = from.string();
    char gio[] = "gio", trash[] = "trash", end[] = "--";
    char* argv[] = {gio, trash, end, file.data(), nullptr};
    pid_t child = 0;
    int status = 1;
    return posix_spawnp(&child, "gio", nullptr, nullptr, argv, environ) == 0 && waitpid(child, &status, 0) == child && status == 0;
  }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return gGpu.name; }
  std::vector<fn::MouseDevice> mice() override { return fn::platform::connectedMice(); }
  fn::KeyboardInfo keyboard() override { return fn::platform::connectedKeyboard(); }
  int systemDark() override {
    const SDL_SystemTheme t = SDL_GetSystemTheme();
    return t == SDL_SYSTEM_THEME_DARK ? 1 : t == SDL_SYSTEM_THEME_LIGHT ? 0 : -1;
  }
  std::vector<double> later;  // when timeUp() is due, soonest first
  void callLater(double seconds) override {
    const double t = nowSec() + std::clamp(seconds, 0.01, 86400.0);
    later.insert(std::upper_bound(later.begin(), later.end(), t), t);
  }
  void keepAwake(bool on) override { on ? SDL_DisableScreenSaver() : SDL_EnableScreenSaver(); }
  double displayHz() override {
    const SDL_DisplayMode* m = win ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win)) : nullptr;
    return m && m->refresh_rate > 1 ? m->refresh_rate : 60;
  }
  // a plug-in's panel is a window inside this one: its place is counted in this window's pixels
  bool screenPoint(float x, float y, double& sx, double& sy) override {
    if (!win) return false;
    sx = std::lround(x * scale());
    sy = std::lround(y * scale());
    return true;
  }
  void setTextInputRect(float x, float y, float w, float h) override {
    if (!win) return;
    const SDL_Rect r{(int)fromPoints(x), (int)fromPoints(y), std::max(1, (int)fromPoints(w)), std::max(1, (int)fromPoints(h))};
    SDL_SetTextInputArea(win, &r, 0);
  }

  // ---- drawing ----
  bool fit() {  // the surface over the window's back buffer
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(win, &w, &h);
    w = std::max(1, w);
    h = std::max(1, h);
    if (surface && w == width && h == height) return true;
    const bool had = surface != nullptr;
    surface.reset();
    width = w;
    height = h;
    GrGLFramebufferInfo fb;
    fb.fFBOID = 0;
    fb.fFormat = 0x8058;  // GL_RGBA8
    SkSurfaceProps props(0, kUnknown_SkPixelGeometry);
    surface = SkSurfaces::WrapBackendRenderTarget(gGpu.ctx.get(), GrBackendRenderTargets::MakeGL(w, h, 0, 8, fb), kBottomLeft_GrSurfaceOrigin,
                                                  kRGBA_8888_SkColorType, SkColorSpace::MakeSRGB(), &props);
    if (had && core) core->resized();
    return surface != nullptr;
  }

  // the window check (--selftest-window): 2 s with every frame presented, then 2 s as in use, where unchanged frames are skipped
  void selftestStep(double now) {
    if (selftestDir.empty()) return;
    if (selftestStart < 0) selftestStart = now;
    if (now - selftestStart < 2) core->ui().presentNext();
    if (now - selftestStart <= 4) return;
    const auto& st = core->stats();
    std::ofstream(selftestDir + "/window.json")
        << "{\"fps\":" << (st.avgInterval() > 0 ? 1000 / st.avgInterval() : 0) << ",\"ui_ms\":" << st.avgCpu()
        << ",\"gpu_ms\":" << st.avgGpu() << ",\"display_hz\":" << displayHz() << ",\"frames\":" << st.drawn()
        << ",\"skipped\":" << core->ui().stats().framesSkipped << ",\"driver\":\"" << SDL_GetCurrentVideoDriver() << "\",\"gpu\":\"" << gGpu.name << "\"}\n";
    quitting = true;
  }

  void render() {
    if (!core) return;
    gGpu.use(win);
    if (!fit()) return;
    const double now = nowSec();
    const auto t0 = std::chrono::steady_clock::now();
    frameStart = now;
    if (!core->prepare(width, height, scale(), now)) {  // task SPB: nothing on the screen changed: no copy, no swap
      lastFrame = now;
      selftestStep(now);
      skipped = true;
      return;
    }
    skipped = false;
    core->draw(surface->getCanvas(), width, height, scale(), now);
    GrFlushInfo fi;
    if (gGpu.name == "OpenGL" && (int)gGpu.ctx->supportedGpuStats() & (int)skgpu::GpuStatsFlags::kElapsedTime) {
      fi.fGpuStatsFlags = skgpu::GpuStatsFlags::kElapsedTime;
      fi.fFinishedWithStatsProc = onGpuDone;
      fi.fFinishedContext = &gpuMs;
    }
    gGpu.ctx->flush(surface.get(), SkSurfaces::BackendSurfaceAccess::kPresent, fi);
    gGpu.ctx->submit();
    const double cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    SDL_GL_SwapWindow(win);  // waits for the display
    gGpu.ctx->checkAsyncWorkCompletion();
    const double interval = lastFrame > 0 ? (now - lastFrame) * 1000 : 0;
    lastFrame = now;
    core->frameDone({cpu, gpuMs, interval > 0 && interval < 250 ? interval : -1});  // a lone frame after a rest: no interval
    selftestStep(now);
  }

  // ---- input ----
  bool altAlone = false;  // Alt went down and nothing else happened since: letting go opens the menu
  std::vector<std::string> dropped;
  void mouse(const SDL_MouseButtonEvent& e) {
    const float x = toPoints(e.x), y = toPoints(e.y);
    altAlone = false;
    if (e.button == SDL_BUTTON_LEFT) {
      if (e.down && topMove(x, y, false)) { pressed = hot; topMove(x, y, true); return; }
      if (!e.down && pressed != fn::WindowPart::None) { topRelease(x, y); return; }
    }
    const int b = e.button == SDL_BUTTON_LEFT ? 0 : e.button == SDL_BUTTON_RIGHT ? 1 : e.button == SDL_BUTTON_MIDDLE ? 2 : e.button - 1;
    fn::PointerEvent p{e.down ? fn::PointerEvent::Down : fn::PointerEvent::Up, x, y, b, std::max(1, (int)e.clicks), mods()};
    if (e.down) {
      const SDL_MouseButtonFlags f = SDL_GetMouseState(nullptr, nullptr);
      p.held = 1 << b;
      for (const auto& [mask, at] : {std::pair{SDL_BUTTON_LMASK, 0}, {SDL_BUTTON_RMASK, 1}, {SDL_BUTTON_MMASK, 2}, {SDL_BUTTON_X1MASK, 3}, {SDL_BUTTON_X2MASK, 4}})
        if (f & mask) p.held |= 1 << at;
    }
    core->pointer(p);
  }
  void moved(const SDL_MouseMotionEvent& e) {
    const float x = toPoints(e.x), y = toPoints(e.y);
    if (topMove(x, y, e.state != 0)) return;
    const int b = e.state & SDL_BUTTON_RMASK ? 1 : e.state & SDL_BUTTON_MMASK ? 2 : e.state & SDL_BUTTON_X1MASK ? 3 : e.state & SDL_BUTTON_X2MASK ? 4 : 0;
    core->pointer({fn::PointerEvent::Move, x, y, b, 0, mods()});
  }
  void wheel(const SDL_MouseWheelEvent& e) {
    altAlone = false;
    fn::ScrollEvent s;
    s.x = toPoints(e.mouse_x);
    s.y = toPoints(e.mouse_y);
    s.precise = e.x != std::round(e.x) || e.y != std::round(e.y);  // touchpads send small steps
    s.dx = -e.x * 48;  // one notch = three 16-point lines
    s.dy = e.y * 48;
    s.mods = mods();
    core->scroll(s);
  }
  void pinch(const SDL_PinchFingerEvent& e) {
    float x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    const fn::Phase p = e.type == SDL_EVENT_PINCH_BEGIN ? fn::Phase::Begin : e.type == SDL_EVENT_PINCH_END ? fn::Phase::End : fn::Phase::Change;
    core->pinch({toPoints(x), toPoints(y), p == fn::Phase::Change && e.scale > 0 ? e.scale : 1.f, p, mods()});
  }
  void key(const SDL_KeyboardEvent& e) {
    const uint32_t m = modsOf(e.mod);
    const bool alt = e.scancode == SDL_SCANCODE_LALT;
    core->modifiers(m);
    core->capsLock(e.mod & SDL_KMOD_CAPS);
    if (e.down && !e.repeat) altAlone = alt && m == fn::kAlt;
    if (e.down && e.key == SDLK_F4 && m == fn::kAlt) { quit(); return; }  // where the desktop leaves it to the app
    core->key({e.down, e.repeat, keyOf(e), m, posOf(e.scancode), padOf(e)});
    if (!e.down && alt && altAlone) {
      altAlone = false;
      popMenuBar(0, topH);
    }
  }
  // the keyboard went to a plug-in's own window: the app is still the one in front
  bool plugInHasKeys() const {
    const SDL_PropertiesID p = SDL_GetWindowProperties(win);
    return fn::platform::x11::hasKeys(SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr),
                                      (unsigned long)SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
  }

  void handle(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_USER: called(); break;
      case SDL_EVENT_QUIT:  // the end of the session, or a signal: nothing can be asked
        keepPlace();
        core->endNow();
        quitting = true;
        break;
      case SDL_EVENT_WINDOW_CLOSE_REQUESTED: quit(); break;
      case SDL_EVENT_WINDOW_EXPOSED: core->ui().presentNext(); break;
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        setSmallest();
        surface.reset();
        core->resized();
        core->windowMoved();
        break;
      case SDL_EVENT_WINDOW_MAXIMIZED: case SDL_EVENT_WINDOW_RESTORED:
        core->appShown(true);
        core->windowTopChanged();
        placeChanged();
        break;
      case SDL_EVENT_WINDOW_MINIMIZED: case SDL_EVENT_WINDOW_HIDDEN: core->appShown(false); break;
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: {  // also when the desktop did it
        const bool f = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
        if (f != fullScreen) { fullScreen = f; fullChanged(); }
        break;
      }
      case SDL_EVENT_WINDOW_MOVED: core->windowMoved(); placeChanged(); break;
      case SDL_EVENT_WINDOW_RESIZED: placeChanged(); break;
      case SDL_EVENT_WINDOW_HIT_TEST: topPressed(e.window); break;
      case SDL_EVENT_WINDOW_FOCUS_GAINED: core->appShown(true); core->capsLock(SDL_GetModState() & SDL_KMOD_CAPS); break;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        altAlone = false;
        core->modifiers(0);
        core->keysLost();
        if (!plugInHasKeys()) core->appShown(false);
        break;
      case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if (SDL_GetMouseState(nullptr, nullptr)) break;  // a drag goes on outside
        hot = fn::WindowPart::None;
        core->windowButton(hot, false);
        core->pointer({fn::PointerEvent::Leave});
        break;
      case SDL_EVENT_SYSTEM_THEME_CHANGED: core->systemLookChanged(); break;
      case SDL_EVENT_MOUSE_MOTION: moved(e.motion); break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: mouse(e.button); break;
      case SDL_EVENT_MOUSE_WHEEL: wheel(e.wheel); break;
      case SDL_EVENT_PINCH_BEGIN: case SDL_EVENT_PINCH_UPDATE: case SDL_EVENT_PINCH_END: pinch(e.pinch); break;
      case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: key(e.key); break;
      case SDL_EVENT_TEXT_INPUT:
        if (!(mods() & (fn::kCtrl | fn::kAlt | fn::kCmd)) && (unsigned char)e.text.text[0] >= 0x20) core->text({e.text.text, false});
        break;
      case SDL_EVENT_TEXT_EDITING: core->text({e.edit.text ? e.edit.text : "", true}); break;
      case SDL_EVENT_DROP_BEGIN: dropped.clear(); break;
      case SDL_EVENT_DROP_FILE: if (e.drop.data) dropped.push_back(e.drop.data); break;
      case SDL_EVENT_DROP_COMPLETE:
        if (!dropped.empty()) core->filesDropped(std::exchange(dropped, {}), toPoints(e.drop.x), toPoints(e.drop.y));
        break;
      default: break;
    }
  }
  double placeAt = -1;  // the place is written once the window rests
  void placeChanged() { if (keepsPlace) { if (placeAt < 0) callLater(0.6); placeAt = nowSec() + 0.5; } }
  void setSmallest() { SDL_SetWindowMinimumSize(win, (int)fromPoints(640), (int)fromPoints(400)); }
  void called() {
    gWoken = false;  // before the work: what comes now sends a new event
    if (gEngineReady.exchange(false)) core->engineReady();
#if defined(FN_ENGINE) && defined(AL_ALSA)
    if (gPlugins.exchange(false)) fn::song::runPluginWindows();
#endif
    std::vector<std::function<void()>> calls;
    {
      std::lock_guard g(gCallsM);
      calls.swap(gCalls);
    }
    for (auto& f : calls) f();
  }
  void timers() {
    const double now = nowSec();
    if (placeAt >= 0) {
      if (now >= placeAt) { placeAt = -1; keepPlace(); }
      else if (later.empty()) callLater(placeAt - now);
    }
    while (!later.empty() && later.front() <= nowSec()) {
      later.erase(later.begin());
      core->timeUp();
    }
  }
  // an event, or this long (< 0 = until one comes)
  void rest(double seconds) {
    if (!later.empty()) {
      const double t = std::max(0.0, later.front() - nowSec());
      seconds = seconds < 0 ? t : std::min(seconds, t);
    }
    SDL_Event e;
    if (seconds < 0 ? SDL_WaitEvent(&e) : SDL_WaitEventTimeout(&e, (Sint32)std::ceil(seconds * 1000))) handle(e);
  }

  // The frame clock: the swap waits for the display, only while the core has something to draw; otherwise the loop sleeps
  // until an event arrives. No timers, no busy loop.
  void run() {
    while (!quitting) {
      for (SDL_Event e; !quitting && SDL_PollEvent(&e);) handle(e);
      if (quitting) break;
      timers();
      const double now = nowSec();
      if (!core->needsFrame(now) && selftestDir.empty()) {
        lastFrame = -1;
        skipped = false;
        rest(-1);
        continue;
      }
      if (!core->frameDue(now)) { rest(0.003); continue; }  // Settings > Performance > Frame limit
      // nothing was swapped last time, or the driver does not wait for the display: one refresh, then again
      const double left = frameStart + (skipped ? 1.0 : 0.7) / displayHz() - now;
      if (left > 0.001) { rest(left); continue; }
      render();
    }
  }
};

static void failed(const std::string& dir, const char* what) {
  std::fprintf(stderr, "Fortuan: %s (%s)\n", what, SDL_GetError());
  if (!dir.empty()) std::ofstream(dir + "/window.json") << "{\"error\":\"" << what << "\"}\n";  // CI: never block on a dialog
  else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fortuan", (std::string(what) + "\n" + SDL_GetError()).c_str(), nullptr);
}

int main(int argc, char** argv) {
  {  // task IAU: a new version says its version, and swaps the files once the old app is closed
    int code = 0;
    if (fn::frame::updateChild(argc, argv, code)) return code;
#ifdef FN_ENGINE
    // task NUI13: the VST3 scan loads each plug-in bundle in a child process that is this same program
    if (fn::song::pluginScannerChild(argc, argv, code)) return code;
#endif
  }
  std::string selftest, selftestWindow, bench;
  std::vector<std::string> files;
  bool benchTrace = false, benchQuit = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const bool more = i + 1 < argc;
    if (a == "--bench-trace") benchTrace = true;  // task NBM: --bench light|normal|heavy|all [--bench-quit]
    else if (a == "--bench-quit") benchQuit = true;
    else if (a == "--selftest" && more) selftest = argv[++i];
    else if (a == "--selftest-window" && more) selftestWindow = argv[++i];
    else if (a == "--bench" && more) bench = argv[++i];
    else if (a == "--version") { std::printf("Fortuan %s\n", FN_DAW_VERSION); return 0; }
    else if (std::error_code ec; a[0] != '-' && fs::is_regular_file(fs::u8path(a), ec)) files.push_back(utf8(fs::absolute(fs::u8path(a))));  // opened with the app
  }

  fn::platform::x11::initThreads();
  SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");  // keepAwake() decides
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");  // the click that brings the window to the front counts
  if (envText("SDL_VIDEO_DRIVER").empty()) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, envText("FORTUAN_WAYLAND") == "1" ? "wayland,x11" : "x11,wayland");
  SDL_SetAppMetadata("Fortuan", FN_DAW_VERSION, kAppId);
  if (!SDL_Init(SDL_INIT_VIDEO)) { failed(selftestWindow, "no display"); return 1; }

  if (!selftest.empty()) {
    LinuxWindow host;
    host.ownSettings = selftest + "/settings";
    SDL_Window* w = Gpu::makeWindow("Fortuan", 64, 64, SDL_WINDOW_HIDDEN);
    const bool haveGpu = gGpu.make(w);
    if (haveGpu) gGpu.openShaders(host.settingsDir());
    const int r = fn::runGpuSelftest(haveGpu ? gGpu.ctx.get() : nullptr, host, selftest);
    static Gpu again;  // the same once more with the shaders of the first run, as at the next start
    if (r || !haveGpu || !again.make(w)) return r;
    again.openShaders(host.settingsDir());
    std::printf("shader cache: %zu made, %d read back, %d built before the first frame\n", gGpu.shaders.size(), again.shaders.loaded(), again.warmed);
    if (!again.shaders.loaded()) return 1;
    return fn::runGpuSelftest(again.ctx.get(), host, selftest + "/again");
  }

  static LinuxWindow w;
  w.selftestDir = selftestWindow;
  if (!selftestWindow.empty()) w.ownSettings = selftestWindow + "/settings";
  const std::string title = std::string("Fortuan ") + FN_DAW_VERSION + (sizeof(FN_BUILD_NUMBER) > 1 ? std::string(" (build ") + FN_BUILD_NUMBER + ")" : "");
  float s = 1;  // the window's units for a point, before there is a window
  if (std::string(SDL_GetCurrentVideoDriver()) == "x11") s = std::max(1.f, SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()));
  w.win = Gpu::makeWindow(title.c_str(), (int)(1280 * s), (int)(800 * s), SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_BORDERLESS | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!w.win || !gGpu.make(w.win)) { failed(selftestWindow, w.win ? "Fortuan needs OpenGL" : "no window"); return 1; }
  if (const SDL_PropertiesID p = SDL_GetWindowProperties(w.win); void* d = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)) {
    static const unsigned long xwin = (unsigned long)SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    fn::platform::x11::ownKeys(d, xwin);
    SDL_SetX11EventHook([](void*, XEvent* e) { fn::platform::x11::plugTyping(e, xwin); return true; }, nullptr);
  }
#ifdef FN_ENGINE
  std::error_code ec;
  const std::string exe = utf8(fs::read_symlink("/proc/self/exe", ec));
  if (selftestWindow.empty()) fn::song::useThalamus(ec ? argv[0] : exe.c_str());  // 421Thalamus linked in-process (not in the GPU checks)
#ifdef AL_ALSA
  fn::song::pluginWindowHost((unsigned long)SDL_GetNumberProperty(SDL_GetWindowProperties(w.win), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0), [] { return (double)w.scale(); }, [] { gPlugins = true; wake(); });
#endif
#endif
  const bool installed = selftestWindow.empty() && bench.empty();
  w.setSmallest();
  if (const auto d = LinuxWindow::displays(); installed && !d.empty()) {  // the self-tests and benchmarks measure a window of a known size
    w.keepsPlace = true;
    w.place = fn::placeFrom(fn::readPlace(w.settingsDir()), d, 640 * s, 400 * s);
    const fn::Box& b = w.place.box;
    SDL_SetWindowSize(w.win, (int)b.w, (int)b.h);
    SDL_SetWindowPosition(w.win, (int)b.x, (int)b.y);
  }
  gGpu.openShaders(w.settingsDir());  // before AppCore: its crash guard sets the mark this looks for
  w.core = std::make_unique<fn::AppCore>(w);  // the window check (--selftest-window) measures the app as it opens
  if (envText("FLATPAK_ID").empty()) w.core->frame().relaunch = fn::frame::relaunchApp;  // a Flatpak's programs all end with the app
  if (!bench.empty()) w.core->bench().start(bench, benchTrace, benchQuit);
  SDL_SetWindowHitTest(w.win, LinuxWindow::hitTest, &w);
  const bool wantFull = installed && (w.place.full || w.core->frame().prefs.flag("general.fullScreen"));  // before showing: that writes the place
  if (w.place.max) SDL_MaximizeWindow(w.win);
  SDL_ShowWindow(w.win);
  if (wantFull) w.toggleFullScreen();
  SDL_StartTextInput(w.win);
  if (!files.empty()) w.core->frame().openFirst = files[0];

  w.run();

  w.keepPlace();
  w.core->frame().shutdown();
  w.core.reset();  // while everything it uses still exists, not in the order exit() picks
  gGpu.use(w.win);
  w.surface.reset();
  gGpu.ctx->flushAndSubmit(GrSyncCpu::kYes);
  gGpu.ctx.reset();
  SDL_DestroyWindow(w.win);
  SDL_Quit();
  std::fflush(nullptr);
  _exit(0);  // without the plug-ins' unload code, which may run after their own statics are gone (as on the Mac)
}
