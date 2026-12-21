// Fortuan Native (task NUI stage 3): see app_core.h.
#include "core/app_core.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn {

AppCore::AppCore(Host& host, int shapes) : fHost(host), fText(host.fontMgr()), fScene(shapes) {}
AppCore::~AppCore() = default;

std::vector<Menu> AppCore::menus() {
  return {
      {"File", {{"Open…", Command::OpenFile, Key::O}}},
      {"Edit", {{"Copy", Command::Copy, Key::C}, {"Paste", Command::Paste, Key::V}}},
      {"View",
       {{"Show Performance HUD", Command::ToggleHud, Key::H, true},
        {"Pause Animation", Command::ToggleAnimation, Key::P},
        {""},
        {"More Shapes", Command::MoreShapes, Key::Plus},
        {"Fewer Shapes", Command::FewerShapes, Key::Minus},
        {""},
        {"Full Screen", Command::FullScreen, Key::F, true}}},
  };
}

bool AppCore::needsFrame(double now) const {
  if (fDirty || fAnimating) return true;
  for (const Ripple& r : fRipples)
    if (now - r.t0 < 0.6) return true;
  return false;
}

std::string AppCore::infoText() const {
  std::string s =
      "Type to test text input. Drop files on the window or use File > Open. Scroll pans, pinch (or Ctrl + wheel) "
      "zooms, click makes a ripple. Cmd/Ctrl+P pauses: then no frames are drawn until something changes.\n\nText: ";
  s += fTyped;
  if (!fComposing.empty()) s += "[" + fComposing + "]";
  s += "_";
  if (!fFiles.empty()) {
    s += "\nFiles: ";
    for (size_t i = 0; i < fFiles.size() && i < 4; ++i) s += (i ? ", " : "") + fFiles[i];
    if (fFiles.size() > 4) s += " …";
  }
  if (!fNote.empty()) s += "\n" + fNote;
  return s;
}

void AppCore::draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now) {
  if (fLastNow >= 0 && fAnimating) fAnimT += std::min(now - fLastNow, 0.1);  // a long stall does not jump the scene
  fLastNow = now;
  fDirty = false;
  fRipples.erase(std::remove_if(fRipples.begin(), fRipples.end(), [&](const Ripple& r) { return now - r.t0 >= 0.6; }),
                 fRipples.end());

  const float w = widthPx / scale, h = heightPx / scale;
  c->save();
  c->scale(scale, scale);
  fScene.draw(c, fText, w, h, fAnimT, fPanX, fPanY, fZoom);

  // ripples and pointer cross
  SkPaint rp;
  rp.setAntiAlias(true);
  rp.setStyle(SkPaint::kStroke_Style);
  rp.setStrokeWidth(2);
  for (const Ripple& r : fRipples) {
    float k = (float)((now - r.t0) / 0.6);
    rp.setColor(SkColorSetARGB((U8CPU)(255 * (1 - k)), 255, 255, 255));
    c->drawCircle(r.x, r.y, 6 + 40 * k, rp);
  }
  if (fPtrX >= 0) {
    SkPaint cp;
    cp.setColor(fPtrDown ? SkColorSetRGB(255, 210, 80) : SkColorSetARGB(150, 255, 255, 255));
    c->drawLine(fPtrX - 8, fPtrY, fPtrX + 8, fPtrY, cp);
    c->drawLine(fPtrX, fPtrY - 8, fPtrX, fPtrY + 8, cp);
  }

  // info panel (paragraph rebuilt only when its text or width changes)
  const float pw = std::min(520.f, w - 24);
  std::string key = infoText();
  if (!fInfo || key != fInfoKey || pw != fInfoW) {
    if (pw != fInfoW || !fTitle)
      fTitle = fText.paragraph("Fortuan Native  ·  stage 3 skeleton (Skia, one GPU surface)", 17, SK_ColorWHITE, pw - 24, true);
    fInfo = fText.paragraph(key, 13, SkColorSetRGB(225, 230, 238), pw - 24);
    fInfoKey = std::move(key);
    fInfoW = pw;
  }
  auto& title = fTitle;
  const float ph = 12 + title->getHeight() + 6 + fInfo->getHeight() + 12;
  SkPaint bg;
  bg.setAntiAlias(true);
  bg.setColor(SkColorSetARGB(215, 14, 16, 22));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(12, 12, pw, ph), 8, 8), bg);
  title->paint(c, 24, 24);
  fInfo->paint(c, 24, 24 + title->getHeight() + 6);

  if (fHud) {
    HudInfo hi{fHost.backendName(), fHost.displayHz(), fScene.count(), fAnimating, scale, widthPx, heightPx};
    drawHud(c, fText, fStats, hi, w);
  }
  c->restore();
}

void AppCore::pointer(const PointerEvent& e) {
  if (e.kind == PointerEvent::Leave) {
    fPtrX = fPtrY = -1;
  } else {
    fPtrX = e.x;
    fPtrY = e.y;
  }
  if (e.kind == PointerEvent::Down) {
    fPtrDown = true;
    fRipples.push_back({e.x, e.y, fLastNow < 0 ? 0 : fLastNow});
  } else if (e.kind == PointerEvent::Up) {
    fPtrDown = false;
  }
  dirty();
}

void AppCore::scroll(const ScrollEvent& e) {
  if (e.mods & kCtrl) {  // Ctrl + wheel = zoom (Windows precision touchpads send their pinch this way)
    pinch({e.x, e.y, std::exp(-e.dy * 0.01f), Phase::Change});
    return;
  }
  fPanX += e.dx;
  fPanY += e.dy;
  dirty();
}

void AppCore::pinch(const PinchEvent& e) {
  float nz = std::clamp(fZoom * e.scale, 0.25f, 8.f);
  float k = nz / fZoom;
  fPanX = e.x - (e.x - fPanX) * k;  // zoom around the pointer
  fPanY = e.y - (e.y - fPanY) * k;
  fZoom = nz;
  dirty();
}

static void popUtf8(std::string& s) {
  while (!s.empty()) {
    unsigned char ch = (unsigned char)s.back();
    s.pop_back();
    if ((ch & 0xC0) != 0x80) break;
  }
}

void AppCore::key(const KeyEvent& e) {
  if (!e.down) return;
  if (e.mods & kPrimary) {  // shortcuts also work without a menu bar (headless tests, full screen on Windows)
    for (const Menu& m : menus())
      for (const MenuItem& it : m.items)
        if (it.key == e.key && it.cmd != Command::None && it.shiftShortcut == bool(e.mods & kShift)) {
          command(it.cmd);
          return;
        }
    if (e.key == Key::Q) command(Command::Quit);
    return;
  }
  switch (e.key) {
    case Key::Backspace: popUtf8(fTyped); dirty(); break;
    case Key::Escape: fTyped.clear(); fComposing.clear(); dirty(); break;
    case Key::F11: command(Command::FullScreen); break;
    default: break;
  }
}

void AppCore::text(const TextEvent& e) {
  if (e.composing) {
    fComposing = e.utf8;
  } else {
    fComposing.clear();
    for (char ch : e.utf8)
      if ((unsigned char)ch >= 0x20 || ch == '\t') fTyped += ch;
    if (fTyped.size() > 400) fTyped.erase(0, fTyped.size() - 400);
  }
  dirty();
}

void AppCore::filesDropped(const std::vector<std::string>& paths, float x, float y) {
  fFiles = paths;
  fNote = "Dropped " + std::to_string(paths.size()) + " file(s)";
  if (x >= 0) fRipples.push_back({x, y, fLastNow < 0 ? 0 : fLastNow});
  dirty();
}

void AppCore::command(Command c) {
  switch (c) {
    case Command::OpenFile:
      fHost.openFileDialog([this](std::vector<std::string> p) {
        if (p.empty()) return;
        fFiles = std::move(p);
        fNote = "Opened " + std::to_string(fFiles.size()) + " file(s)";
        dirty();
      });
      break;
    case Command::Copy:
      fHost.setClipboardText(fTyped);
      fNote = "Copied " + std::to_string(fTyped.size()) + " bytes";
      break;
    case Command::Paste: {
      std::string s = fHost.clipboardText();
      text({s, false});
      fNote = "Pasted " + std::to_string(s.size()) + " bytes";
      break;
    }
    case Command::ToggleHud: fHud = !fHud; break;
    case Command::ToggleAnimation: fAnimating = !fAnimating; break;
    case Command::MoreShapes: fScene.setCount(std::min(fScene.count() + 1000, 50000)); break;
    case Command::FewerShapes: fScene.setCount(std::max(fScene.count() - 1000, 0)); break;
    case Command::FullScreen: fHost.toggleFullScreen(); break;
    case Command::Minimize: fHost.minimize(); break;
    case Command::Quit: fHost.quit(); break;
    default: break;
  }
  dirty();
}

}  // namespace fn
