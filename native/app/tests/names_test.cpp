// Fortuan Native: a song whose names are all special characters, over every window and menu.
//   fortuan_native_names_test --out DIR [--song FILE]   (exit 0 = no text was cut in the middle of a character)
// 1.821 ended on the Mac when it opened a song with a long track name with a "·" in it: the name was cut one byte at a
// time and Skia's Mac fonts abort on half a character. Linux draws on, so core/safe_text.h counts such texts instead.
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/hdr_layout.h"
#include "core/app_core.h"
#include "core/safe_text.h"
#include "core/ui/view.h"
#include "include/core/SkSurface.h"
#include "pf421.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
// the name with characters of 2, 3 and 4 bytes behind it, moved on by 0 to 3 bytes so that a cut falls everywhere in them
std::string special(const std::string& name, int i) {
  std::string s = std::string((size_t)(i % 4), 'x') + name + " (bounced) ";
  for (int k = 0; k < 6; ++k) s += "\u00b7\u00e9\u2026\u266b\U0001F3B9";
  return s;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "names-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();

  // ---- the helpers
  check(utf8::valid("Riff 169 \u00b7 \u2026 \U0001F3B9") && !utf8::valid("Riff \xC2") && !utf8::valid("\xB7") && !utf8::valid("\xE2\x80") && !utf8::valid("\xED\xA0\x80") &&
            !utf8::valid("\xC0\x80") && !utf8::valid("\xF0\x9F\x8E"), "whole and broken UTF-8 are told apart");
  check(utf8::valid(utf8::fix("a\xC2 b\xE2\x80 c\xFF")) && utf8::fix("a \u00b7") == "a \u00b7", "broken text is repaired, whole text stays as it is");
  {
    const std::string s = special("Riff", 1);
    bool ok = true;
    for (size_t n = 0; n <= s.size() + 2; ++n) ok &= utf8::valid(utf8::cut(s, n)) && utf8::cut(s, n).size() <= n && s.rfind(utf8::cut(s, n), 0) == 0;
    std::string t = s;
    int left = 0;
    while (!t.empty()) { utf8::pop(t); ok &= utf8::valid(t); ++left; }
    utf8::pop(t);
    check(ok && left == 1 + 4 + 11 + 30, "a name cut at any length, or one character at a time, keeps its characters whole");
  }
  {
    TextKit text(makeSystemFontMgr());
    auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(200, 40));
    utf8::draw(s->getCanvas(), "Riff \xC2...", 4, 20, text.ui(), SkPaint());
    check(utf8::width(text.ui(), "Riff \xC2...") > 0 && text.paragraph("Riff \xC2...", 12, 0xffffffff, 200) && utf8::broken() == 3, "broken text that is drawn all the same is repaired and counted");
    utf8::broken() = 0;
  }

  // ---- the song with special names
  fm::pf::Song file;
  std::string js, err;
  if (!fm::pf::open(song, file, err)) { check(false, "the song can be read: " + err); return 1; }
  fm::json::write(js, file.song);
  int names = 0;
  for (size_t at = 0; (at = js.find("\"name\":\"", at)) != std::string::npos;) {
    at += 8;
    const size_t end = js.find('"', at);
    const std::string n = special(js.substr(at, end - at), names++);
    js.replace(at, end - at, n);
    at += n.size();
  }
  song = out + "/Names.421";
  fm::Value named;
  fm::pf::SaveInfo info;
  fm::pf::PieceCache pieces;
  info.name = "Names";
  info.noHistory = true;
  if (!fm::json::read(js, named, err) || !fm::pf::save(song, named, file.view, nullptr, info, pieces, err)) { check(false, "the song with special names is written: " + err); return 1; }

  TestHost host;
  host.dir = out + "/state";
  std::unique_ptr<AppCore> app;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1440, 900));
  double now = 0;
  auto look = [&](int w = 1440, int h = 900) { app->draw(surf->getCanvas(), w, h, 1, now += 0.02); };
  auto fresh = [&] {
    app.reset();
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 0, false);
    look();
    const bool ok = app->openSong(song);
    for (int i = 0; i < 4; ++i) look();
    return ok;
  };
  std::string bad;
  auto broken = [&](const std::string& where) {
    if (const int n = utf8::broken().exchange(0)) { bad += " " + where; std::printf("     %s: %d broken texts\n", where.c_str(), n); }
  };
  check(fresh() && names > 10 && app->arrangement()->song()->tracks.size() > 3 && app->arrangement()->song()->tracks[0].name.find("\u266b") != std::string::npos,
        "a song with " + std::to_string(names) + " special names opens");
  broken("opening");

  // ---- the track headers: every layout, every height of a row and interface size
  {
    ui::ArrangeScreen* A = app->arrangement();
    for (const char* layout : {"std", "min", "mix", "all"}) {
      A->hdrChange(ui::HdrLayout::preset(layout), false);
      for (float zoom : {0.5f, 0.8f, 1.f, 1.3f, 2.f}) {
        app->ui().setZoom(zoom);
        for (int w : {760, 1100, 1440}) look(w);
      }
      app->ui().setZoom(1);
      broken(std::string("headers-") + layout);
    }
    for (size_t t = 0; t < A->song()->tracks.size(); ++t) { A->selectTrack((int)t); look(); }
    broken("selected-track");
  }

  // ---- every command: its window, its menu and the menus in it
  int run = 0;
  check(fresh(), "it opens again");
  std::vector<std::string> ids;
  for (auto& c : app->frame().cmds.all()) ids.push_back(c.id);
  for (auto& id : ids) {
    if (id == "app.quit" || id == "file.quit" || id.find("bench") != std::string::npos) continue;
    app->frame().cmds.run(id);
    ++run;
    for (int w : {1440, 900}) { look(w); look(w); }
    if (!app->ui().layers().empty()) {
      std::vector<SkPoint> rows;
      for (auto& k : app->ui().layers().back()->children()) rows.push_back({k->winRect().centerX(), k->winRect().centerY()});
      for (auto& p : rows) { PointerEvent e; e.kind = PointerEvent::Move; e.x = p.x(); e.y = p.y(); app->pointer(e); look(); }
    }
    broken(id);
    for (int i = 0; i < 8 && !app->ui().layers().empty(); ++i) { for (ui::View* l : app->ui().layers()) app->ui().closeLayer(l); app->ui().freeClosedLayers(); look(); }
    if (!app->arrangement()->song() || (int)app->arrangement()->song()->tracks.size() < 4 || run % 40 == 0) fresh();
  }
  check(run > 200, std::to_string(run) + " commands");
  check(bad.empty(), "no text is cut in the middle of a character" + (bad.empty() ? "" : ":" + bad));
  app.reset();
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
