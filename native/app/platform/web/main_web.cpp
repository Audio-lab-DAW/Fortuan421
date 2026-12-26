// Fortuan Native (task NUI stage 3): the browser platform layer. The same app core, compiled to WebAssembly with
// Emscripten, draws with Skia (Ganesh on WebGL 2) into ONE canvas. Frame clock = requestAnimationFrame, stopped while the
// core has nothing to draw. Input: mouse, wheel / trackpad (Ctrl + wheel = pinch, which is how browsers report a
// trackpad pinch), keyboard, typed text, paste, file drop (names only), full screen. Fonts come bundled (/fonts).
// It is a preview to work on the UI without a native build (tools/native-app/web_preview.sh); no sound yet.
#include <emscripten.h>
#include <emscripten/html5.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
#include "include/gpu/ganesh/gl/GrGLInterface.h"
#include "include/gpu/ganesh/gl/GrGLMakeWebGLInterface.h"
#include "include/gpu/ganesh/gl/GrGLTypes.h"
#include "platform/fontmgr.h"

namespace {

constexpr const char* kCanvas = "#canvas";

uint32_t modsOf(bool shift, bool ctrl, bool alt, bool meta) {
  uint32_t m = 0;
  if (shift) m |= fn::kShift;
  if (ctrl) m |= fn::kCtrl;
  if (alt) m |= fn::kAlt;
  if (meta) m |= fn::kCmd;
  return m;
}

bool isMac() {
  return EM_ASM_INT({ return /Mac|iPhone|iPad/.test(navigator.platform) ? 1 : 0; }) != 0;
}

// the key's place on the keyboard (fn::KeyEvent::pos)
static uint8_t posOf(const EmscriptenKeyboardEvent* e) {
  static const char* const code[46] = {"Backquote", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "Digit6", "Digit7", "Digit8", "Digit9", "Digit0", "Minus", "Equal",
                                       "KeyQ", "KeyW", "KeyE", "KeyR", "KeyT", "KeyY", "KeyU", "KeyI", "KeyO", "KeyP", "BracketLeft", "BracketRight",
                                       "KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyH", "KeyJ", "KeyK", "KeyL", "Semicolon", "Quote",
                                       "KeyZ", "KeyX", "KeyC", "KeyV", "KeyB", "KeyN", "KeyM", "Comma", "Period", "Slash"};
  for (int i = 0; i < 46; ++i) if (std::string(e->code) == code[i]) return (uint8_t)(i + 1);
  return 0;
}
fn::Key keyOf(const EmscriptenKeyboardEvent* e) {
  const std::string c = e->code;
  if (c == "Escape") return fn::Key::Escape;
  if (c == "Enter" || c == "NumpadEnter") return fn::Key::Enter;
  if (c == "Tab") return fn::Key::Tab;
  if (c == "Backspace") return fn::Key::Backspace;
  if (c == "Delete") return fn::Key::Delete;
  if (c == "Space") return fn::Key::Space;
  if (c == "IntlBackslash") return fn::Key::Iso;
  if (c.size() == 3 && c[0] == 'F' && c >= "F13" && c <= "F24") return fn::Key(int(fn::Key::F13) + std::stoi(c.substr(1)) - 13);
  if (c == "ArrowLeft") return fn::Key::Left;
  if (c == "ArrowRight") return fn::Key::Right;
  if (c == "ArrowUp") return fn::Key::Up;
  if (c == "ArrowDown") return fn::Key::Down;
  if (c == "Home") return fn::Key::Home;
  if (c == "End") return fn::Key::End;
  if (c == "PageUp") return fn::Key::PageUp;
  if (c == "PageDown") return fn::Key::PageDown;
  if (c == "F1") return fn::Key::F1;
  if (c == "Slash" || c == "NumpadDivide") return fn::Key::Slash;
  if (c == "F6") return fn::Key::F6;
  if (c == "F11") return fn::Key::F11;
  if (c == "F9") return fn::Key::F9;
  if (c == "F10") return fn::Key::F10;
  if (c == "F12") return fn::Key::F12;
  if (c == "F2") return fn::Key::F2;
  if (c == "F3") return fn::Key::F3;
  if (c == "F4") return fn::Key::F4;
  if (c == "F5") return fn::Key::F5;
  if (c == "F7") return fn::Key::F7;
  if (c == "F8") return fn::Key::F8;
  if (c == "Insert") return fn::Key::Insert;
  if (c == "Semicolon") return fn::Key::Semicolon;
  if (c == "Quote") return fn::Key::Quote;
  if (c == "BracketLeft") return fn::Key::LeftBracket;
  if (c == "BracketRight") return fn::Key::RightBracket;
  if (c == "Backslash") return fn::Key::Backslash;
  if (c == "Period" || c == "NumpadDecimal") return fn::Key::Period;
  if (c == "Equal" || c == "NumpadAdd") return fn::Key::Plus;
  if (c == "Minus" || c == "NumpadSubtract") return fn::Key::Minus;
  if (c == "Comma") return fn::Key::Comma;
  if (c == "Backquote") return fn::Key::Grave;
  if (c.size() == 4 && c.rfind("Key", 0) == 0) return fn::letterKey(c[3]);
  if (c.size() == 6 && c.rfind("Digit", 0) == 0) return fn::letterKey(c[5]);
  return fn::Key::Unknown;
}

fn::Key padOf(const EmscriptenKeyboardEvent* e) {
  const std::string c = e->code;
  if (c.rfind("Numpad", 0) != 0) return fn::Key::Unknown;
  if (c.size() == 7 && c[6] >= '0' && c[6] <= '9') return fn::Key(int(fn::Key::Pad0) + (c[6] - '0'));
  if (c == "NumpadEnter") return fn::Key::PadEnter;
  if (c == "NumpadAdd") return fn::Key::PadPlus;
  if (c == "NumpadSubtract") return fn::Key::PadMinus;
  if (c == "NumpadMultiply") return fn::Key::PadStar;
  if (c == "NumpadDivide") return fn::Key::PadSlash;
  if (c == "NumpadDecimal") return fn::Key::PadPeriod;
  return fn::Key::Unknown;
}

class WebHost : public fn::Host {
 public:
  std::unique_ptr<fn::AppCore> core;
  sk_sp<SkFontMgr> fm = fn::makeSystemFontMgr();
  sk_sp<GrDirectContext> ctx;
  sk_sp<SkSurface> surface;
  EMSCRIPTEN_WEBGL_CONTEXT_HANDLE gl = 0;
  int widthPx = 0, heightPx = 0;
  float dpr = 1;
  bool looping = false;
  double lastFrame = -1;
  unsigned long long rendered = 0;  // every drawn frame (the HUD's count skips the first frame after an idle pause)
  std::function<void(std::vector<std::string>)> pendingOpen;
  bool mac = isMac();

  // ---- fn::Host ----
  void setCursor(fn::Cursor c) override {
    static const char* const css[] = {"default", "default", "pointer", "text", "ew-resize", "ns-resize", "grab", "grabbing", "crosshair", "copy", "move", "not-allowed", "crosshair", "crosshair", "crosshair", "ew-resize"};
    static_assert(sizeof css / sizeof *css == fn::kCursors, "one name for every pointer shape");
    EM_ASM({ document.getElementById('canvas').style.cursor = UTF8ToString($0); }, css[(int)c]);
  }
  void requestFrame() override {
    if (looping) return;
    looping = true;
    emscripten_request_animation_frame_loop(&WebHost::tick, this);
  }
  void setClipboardText(const std::string& s) override {
    EM_ASM({ if (navigator.clipboard) navigator.clipboard.writeText(UTF8ToString($0)).catch(() => {}); }, s.c_str());
  }
  // Browsers only hand out the clipboard in a paste event: Cmd/Ctrl+V goes through that event (fn_web_paste) instead.
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override {
    pendingOpen = std::move(done);
    EM_ASM({
      const i = document.createElement('input');
      i.type = 'file';
      i.multiple = true;
      i.onchange = () => { Module.ccall('fn_web_opened', null, ['string'], [Array.from(i.files).map(f => f.name).join('\n')]); };
      i.click();
    });
  }
  void toggleFullScreen() override {
    EM_ASM({
      if (document.fullscreenElement) document.exitFullscreen();
      else document.documentElement.requestFullscreen().catch(() => {});
    });
  }
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return "/settings"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "WebGL 2"; }
  int systemDark() override { return EM_ASM_INT({ return matchMedia("(prefers-color-scheme: dark)").matches ? 1 : 0; }); }
  // Chromium tells which character each key writes; others say nothing
  fn::KeyboardInfo keyboard() override {
    fn::KeyboardInfo k;
    char* t = (char*)EM_ASM_PTR({
      if (navigator.keyboard && navigator.keyboard.getLayoutMap && !window.fnKeyMap) {
        window.fnKeyMap = "";
        navigator.keyboard.getLayoutMap().then(m => { window.fnKeyMap = UTF8ToString($0).split(" ").map(c => m.get(c) || "").join("\n"); }).catch(() => {});
      }
      return stringToNewUTF8(window.fnKeyMap || "");
    }, "Backquote Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal KeyQ KeyW KeyE KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft BracketRight KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon Quote KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma Period Slash Backslash IntlBackslash");
    int i = 1;
    for (const char* p = t; *p && i < 49; ++p) { if (*p == '\n') ++i; else k.label[i] += *p; }
    free(t);
    return k;
  }
  double displayHz() override { return 0; }

  // ---- surface ----
  bool makeContext() {
    EmscriptenWebGLContextAttributes a;
    emscripten_webgl_init_context_attributes(&a);
    a.majorVersion = 2;
    a.minorVersion = 0;
    a.alpha = false;
    a.depth = false;
    a.stencil = true;
    a.antialias = false;
    a.premultipliedAlpha = true;
    a.preserveDrawingBuffer = false;
    a.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    gl = emscripten_webgl_create_context(kCanvas, &a);
    if (gl <= 0) return false;
    emscripten_webgl_make_context_current(gl);
    ctx = GrDirectContexts::MakeGL(GrGLInterfaces::MakeWebGL());
    return ctx != nullptr;
  }
  void resize() {
    double cssW = 0, cssH = 0;
    emscripten_get_element_css_size(kCanvas, &cssW, &cssH);
    dpr = (float)emscripten_get_device_pixel_ratio();
    const int w = std::max(1, (int)std::lround(cssW * dpr)), h = std::max(1, (int)std::lround(cssH * dpr));
    if (w == widthPx && h == heightPx && surface) return;
    widthPx = w;
    heightPx = h;
    emscripten_set_canvas_element_size(kCanvas, w, h);
    GrGLFramebufferInfo fb;
    fb.fFBOID = 0;
    fb.fFormat = 0x8058;  // GL_RGBA8
    GrBackendRenderTarget rt = GrBackendRenderTargets::MakeGL(w, h, 0, 8, fb);
    SkSurfaceProps props(0, kUnknown_SkPixelGeometry);
    surface = SkSurfaces::WrapBackendRenderTarget(ctx.get(), rt, kBottomLeft_GrSurfaceOrigin, kRGBA_8888_SkColorType,
                                                  nullptr, &props);
    if (core) core->resized();
  }

  static EM_BOOL tick(double timeMs, void* me) {
    auto* h = static_cast<WebHost*>(me);
    const double now = timeMs / 1000.0;
    if (!h->core->needsFrame(now)) {  // nothing changed: stop the loop, draw nothing
      h->looping = false;
      h->lastFrame = -1;
      return EM_FALSE;
    }
    h->render(now);
    return EM_TRUE;
  }
  void render(double now) {
    resize();
    if (!surface) return;
    const double t0 = emscripten_get_now();
    core->draw(surface->getCanvas(), widthPx, heightPx, dpr, now);
    ctx->flushAndSubmit();
    ++rendered;
    const double cpu = emscripten_get_now() - t0;
    const double interval = lastFrame > 0 ? (now - lastFrame) * 1000 : 0;
    lastFrame = now;
    core->frameDone({cpu, -1, interval > 0 && interval < 250 ? interval : -1});  // a lone frame after a rest: no interval
  }

  // ---- input ----
  static EM_BOOL mouse(int type, const EmscriptenMouseEvent* e, void* me) {
    auto* h = static_cast<WebHost*>(me);
    fn::PointerEvent p;
    p.kind = type == EMSCRIPTEN_EVENT_MOUSEDOWN ? fn::PointerEvent::Down
           : type == EMSCRIPTEN_EVENT_MOUSEUP   ? fn::PointerEvent::Up
           : type == EMSCRIPTEN_EVENT_MOUSELEAVE ? fn::PointerEvent::Leave
                                                 : fn::PointerEvent::Move;
    p.x = (float)e->targetX;
    p.y = (float)e->targetY;
    p.button = e->button == 2 ? 1 : e->button == 1 ? 2 : e->button;  // 3 and up: the side buttons
    p.clicks = 1;
    p.mods = modsOf(e->shiftKey, e->ctrlKey, e->altKey, e->metaKey);
    if (p.kind == fn::PointerEvent::Down) p.held = e->buttons;  // the same bits: left, right, middle, back, forward
    h->core->pointer(p);
    return type == EMSCRIPTEN_EVENT_MOUSEDOWN ? EM_TRUE : EM_FALSE;
  }
  static EM_BOOL wheel(int, const EmscriptenWheelEvent* e, void* me) {
    auto* h = static_cast<WebHost*>(me);
    fn::ScrollEvent s;
    s.x = (float)e->mouse.targetX;
    s.y = (float)e->mouse.targetY;
    const float k = e->deltaMode == DOM_DELTA_PIXEL ? 1.f : e->deltaMode == DOM_DELTA_LINE ? 16.f : 400.f;
    s.precise = e->deltaMode == DOM_DELTA_PIXEL;
    s.dx = -(float)e->deltaX * k;  // DOM: positive = scroll right/down, i.e. content moves left/up
    s.dy = -(float)e->deltaY * k;
    s.mods = modsOf(e->mouse.shiftKey, e->mouse.ctrlKey, e->mouse.altKey, e->mouse.metaKey);
    h->core->scroll(s);
    return EM_TRUE;  // never scroll or zoom the page itself
  }
  // the page or its tab lost the keyboard: no key-up comes from here on
  static EM_BOOL blur(int, const EmscriptenFocusEvent*, void* me) {
    static_cast<WebHost*>(me)->core->keysLost();
    return EM_FALSE;
  }
  static EM_BOOL hidden(int, const EmscriptenVisibilityChangeEvent* e, void* me) {
    if (e->hidden) static_cast<WebHost*>(me)->core->keysLost();
    return EM_FALSE;
  }
  static EM_BOOL key(int type, const EmscriptenKeyboardEvent* e, void* me) {
    auto* h = static_cast<WebHost*>(me);
    const bool down = type == EMSCRIPTEN_EVENT_KEYDOWN;
    // Cmd on a Mac, Ctrl elsewhere, is the app's shortcut key (the core's kPrimary is Ctrl in the WASM build)
    const bool primary = h->mac ? e->metaKey : e->ctrlKey;
    uint32_t mods = modsOf(e->shiftKey, false, e->altKey, false) | (primary ? fn::kCtrl : 0);
    const fn::Key k = keyOf(e);
    // let the browser fire its clipboard events for paste
    if (primary && k == fn::Key::V) return EM_FALSE;
    h->core->modifiers(mods);
    h->core->key({down, (bool)e->repeat, k, mods, posOf(e), padOf(e)});
    // typed text: one printable character, no shortcut key held
    if (down && !primary && !e->ctrlKey && !e->metaKey) {
      const std::string s = e->key;
      const unsigned char c0 = s.empty() ? 0 : (unsigned char)s[0];
      const bool oneChar = !s.empty() && (c0 < 0x80 ? s.size() == 1 : (c0 >= 0xC0 && s.size() <= 4));
      if (oneChar && c0 >= 0x20) h->core->text({s, false});
    }
    return EM_TRUE;
  }
};

WebHost* gHost = nullptr;

}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE void fn_web_paste(const char* utf8) {
  if (gHost && gHost->core) gHost->core->text({utf8 ? utf8 : "", false});
}
EMSCRIPTEN_KEEPALIVE void fn_web_drop(const char* namesNl, float x, float y) {
  if (!gHost || !gHost->core) return;
  std::vector<std::string> v;
  std::string s = namesNl ? namesNl : "", cur;
  for (char ch : s) {
    if (ch == '\n') { if (!cur.empty()) v.push_back(cur); cur.clear(); } else cur += ch;
  }
  if (!cur.empty()) v.push_back(cur);
  gHost->core->filesDropped(v, x, y);
}
EMSCRIPTEN_KEEPALIVE void fn_web_opened(const char* namesNl) {
  if (!gHost || !gHost->pendingOpen) return;
  std::vector<std::string> v;
  std::string s = namesNl ? namesNl : "", cur;
  for (char ch : s) {
    if (ch == '\n') { if (!cur.empty()) v.push_back(cur); cur.clear(); } else cur += ch;
  }
  if (!cur.empty()) v.push_back(cur);
  auto cb = std::move(gHost->pendingOpen);
  gHost->pendingOpen = nullptr;
  cb(v);
}
EMSCRIPTEN_KEEPALIVE void fn_web_resized() {
  if (gHost) gHost->requestFrame();
}
// For the headless browser check (tools/native-app/web_check.py): JSON with the HUD numbers.
EMSCRIPTEN_KEEPALIVE const char* fn_web_stats() {
  static std::string s;
  if (!gHost || !gHost->core) return "{}";
  const auto& st = gHost->core->stats();
  char b[256];
  std::snprintf(b, sizeof b,
                "{\"frames\":%llu,\"fps\":%.2f,\"ui_ms\":%.3f,\"typed\":%zu,\"files\":%zu,\"animating\":%s,\"looping\":%s}",
                gHost->rendered, st.avgInterval() > 0 ? 1000 / st.avgInterval() : 0.0, st.avgCpu(),
                gHost->core->typed().size(), gHost->core->files().size(), gHost->core->animating() ? "true" : "false",
                gHost->looping ? "true" : "false");
  s = b;
  return s.c_str();
}
}

int main() {
  static WebHost host;
  gHost = &host;
  if (!host.makeContext()) {
    EM_ASM({ document.body.insertAdjacentHTML('beforeend', '<p style="color:#ccc;font:14px sans-serif;position:fixed;top:40%;width:100%;text-align:center">This browser has no WebGL 2.</p>'); });
    return 1;
  }
  host.core = std::make_unique<fn::AppCore>(host);  // the browser build is the toolkit check (web_check.py; fn_testscreens)
  host.resize();
  emscripten_set_mousedown_callback(kCanvas, &host, true, &WebHost::mouse);
  emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, &host, true, &WebHost::mouse);
  emscripten_set_mousemove_callback(kCanvas, &host, true, &WebHost::mouse);
  emscripten_set_mouseleave_callback(kCanvas, &host, true, &WebHost::mouse);
  emscripten_set_wheel_callback(kCanvas, &host, false, &WebHost::wheel);
  emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, &host, true, &WebHost::key);
  emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, &host, true, &WebHost::key);
  emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, &host, true, &WebHost::blur);
  emscripten_set_visibilitychange_callback(&host, true, &WebHost::hidden);
  EM_ASM({
    const c = document.getElementById('canvas');
    window.addEventListener('resize', () => Module._fn_web_resized());
    document.addEventListener('paste', (e) => {
      const t = (e.clipboardData && e.clipboardData.getData('text')) || '';
      Module.ccall('fn_web_paste', null, ['string'], [t]);
      e.preventDefault();
    });
    c.addEventListener('contextmenu', (e) => e.preventDefault());
    c.addEventListener('dragover', (e) => e.preventDefault());
    c.addEventListener('drop', (e) => {
      e.preventDefault();
      const r = c.getBoundingClientRect();
      const names = Array.from(e.dataTransfer.files).map(f => f.name).join('\n');
      Module.ccall('fn_web_drop', null, ['string', 'number', 'number'], [names, e.clientX - r.left, e.clientY - r.top]);
    });
  });
  host.requestFrame();
  return 0;
}
