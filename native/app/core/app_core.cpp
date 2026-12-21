// Fortuan Native (task NUI stage 3/4): see app_core.h.
#include "core/app_core.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"

namespace fn {

AppCore::AppCore(Host& host, int shapes) : fHost(host), fText(host.fontMgr()), fUi(host, fText) {
  fG = ui::buildGallery(fUi, shapes);
  fUi.setRoot(std::move(fG.root));
  fG.themeBtn->onClick = [this] { ui::openThemeMenu(fUi, fG); };
}
AppCore::~AppCore() = default;

std::vector<Menu> AppCore::menus() {
  return {
      {"File", {{"Open…", Command::OpenFile, Key::O}}},
      {"Edit",
       {{"Cut", Command::Cut, Key::X}, {"Copy", Command::Copy, Key::C}, {"Paste", Command::Paste, Key::V},
        {"Select All", Command::SelectAll, Key::A}}},
      {"View",
       {{"Show Performance HUD", Command::ToggleHud, Key::H, true},
        {"Pause Animation", Command::ToggleAnimation, Key::P},
        {""},
        {"Widget Gallery", Command::ShowGallery, Key::Num1},
        {"Shapes Test", Command::ShowShapes, Key::Num2},
        {"Next Theme", Command::NextTheme, Key::T, true},
        {""},
        {"Bigger Interface", Command::ZoomIn, Key::Plus},
        {"Smaller Interface", Command::ZoomOut, Key::Minus},
        {"Actual Size", Command::ZoomReset, Key::Num0},
        {""},
        {"More Shapes", Command::MoreShapes, Key::Plus, true},
        {"Fewer Shapes", Command::FewerShapes, Key::Minus, true},
        {""},
        {"Full Screen", Command::FullScreen, Key::F, true}}},
  };
}

bool AppCore::needsFrame(double now) const { return fUi.needsFrame(now); }

void AppCore::draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now, bool full) {
  fUi.draw(c, widthPx, heightPx, scale, now, full);
  if (fHud) {
    const ui::DrawStats& d = fUi.stats();
    HudInfo hi{fHost.backendName(), fHost.displayHz(), shapeCount(), animating(), scale, widthPx, heightPx};
    hi.dirtyShare = d.dirtyShare;
    hi.dirtyRects = d.dirtyRects;
    hi.views = d.viewsPainted;
    hi.shapesShown = fG.shapes->shown();
    c->save();
    c->scale(scale, scale);
    drawHud(c, fText, fStats, hi, widthPx / scale, heightPx / scale);
    c->restore();
  }
}

void AppCore::pointer(const PointerEvent& e) { fUi.pointer(e); }
void AppCore::scroll(const ScrollEvent& e) { fUi.scroll(e); }

void AppCore::pinch(const PinchEvent& e) {
  // trackpad pinch: the same path as Ctrl + wheel, to whatever is under the pointer (the shape test zooms)
  ScrollEvent s;
  s.x = e.x;
  s.y = e.y;
  s.dy = -std::log(std::max(0.01f, e.scale)) / 0.01f;
  s.mods = kCtrl;
  s.precise = true;
  fUi.scroll(s);
}

void AppCore::key(const KeyEvent& e) {
  if (fUi.key(e)) return;
  if (!e.down || !(e.mods & kPrimary)) {
    if (e.down && e.key == Key::F11) command(Command::FullScreen);
    return;
  }
  // menu shortcuts also work without a menu bar (headless tests, full screen on Windows, the browser build)
  for (const Menu& m : menus())
    for (const MenuItem& it : m.items)
      if (it.key == e.key && it.cmd != Command::None && it.shiftShortcut == bool(e.mods & kShift)) {
        command(it.cmd);
        return;
      }
  if (e.key == Key::Q) command(Command::Quit);
}

void AppCore::text(const TextEvent& e) { fUi.text(e); }

void AppCore::filesDropped(const std::vector<std::string>& paths, float x, float y) {
  fFiles = paths;
  std::string s = "Dropped " + std::to_string(paths.size()) + " file(s): ";
  for (size_t i = 0; i < paths.size() && i < 3; ++i) s += (i ? ", " : "") + paths[i];
  fG.files->setText(s);
  fUi.notify(s, 1);
}

void AppCore::command(Command c) {
  auto edit = [this](Key k) { fUi.key({true, false, k, kPrimary}); };  // the focused field does the edit
  switch (c) {
    case Command::OpenFile:
      fHost.openFileDialog([this](std::vector<std::string> p) {
        if (p.empty()) return;
        fFiles = std::move(p);
        fG.files->setText("Opened " + std::to_string(fFiles.size()) + " file(s): " + fFiles[0]);
      });
      break;
    case Command::Cut: edit(Key::X); break;
    case Command::Copy: edit(Key::C); break;
    case Command::Paste: edit(Key::V); break;
    case Command::SelectAll: edit(Key::A); break;
    case Command::ToggleHud: fHud = !fHud; fUi.invalidateAll(); break;
    case Command::ToggleAnimation:
      fG.shapes->playing = !fG.shapes->playing;
      fG.shapes->start();
      break;
    case Command::ShowGallery: fG.tabs->select(0); break;
    case Command::ShowShapes: fG.tabs->select(3); fG.shapes->start(); break;
    case Command::NextTheme: {
      auto ids = ui::Theme::ids();
      auto it = std::find(ids.begin(), ids.end(), fUi.theme().id);
      fUi.setTheme(ids[it == ids.end() ? 0 : (it - ids.begin() + 1) % ids.size()]);
      fG.themeBtn->setText("Theme: " + fUi.theme().name);
      break;
    }
    case Command::ZoomIn: case Command::ZoomOut: case Command::ZoomReset: {
      float z = c == Command::ZoomReset ? 1 : fUi.zoom() + (c == Command::ZoomIn ? 0.1f : -0.1f);
      fUi.setZoom(std::round(z * 20) / 20);
      fG.size->setValue((fUi.zoom() - 0.75f) / 0.75f);
      break;
    }
    case Command::MoreShapes: fG.shapes->scene().setCount(std::min(shapeCount() + 1000, 50000)); fG.shapes->invalidate(); break;
    case Command::FewerShapes: fG.shapes->scene().setCount(std::max(shapeCount() - 1000, 0)); fG.shapes->invalidate(); break;
    case Command::FullScreen: fHost.toggleFullScreen(); break;
    case Command::Minimize: fHost.minimize(); break;
    case Command::Quit: fHost.quit(); break;
    default: break;
  }
}

}  // namespace fn
