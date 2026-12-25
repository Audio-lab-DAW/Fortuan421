// Fortuan Native: Settings > Plug-ins (see settings_page.h).
#include "plugins/settings_page.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>

#include "core/ui/live_sign.h"
#include "core/ui/materials.h"
#include "devices/catalog.h"
#include "frame/settings_look.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer_look.h"
#include "plugins/pic_keeper.h"
#include "plugins/preset_keeper.h"
#include "plugins/plugins.h"
#include "yoga/Yoga.h"

namespace fn::plug {
using namespace ui;
namespace {

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}

// a folder as people write it: the home folder is ~
std::string shortPath(std::string p) {
  const char* h = std::getenv("HOME");
  if (h && *h && p.compare(0, std::string(h).size(), h) == 0) p = "~" + p.substr(std::string(h).size());
  return p;
}

// a format: how many plug-ins there are of it, and a lamp. A click takes it out of the browser or brings it back
class FormatTile : public View {
 public:
  FormatTile(frame::Prefs& p, std::string format, int n) : fP(p), fF(std::move(format)), fN(n) {
    width(112).height(58);
    tip = std::string(on() ? "Click to leave out " : "Click to use ") + formatName(fF) + " plug-ins";
  }
  bool on() const { return fP.flag("plugins." + fF); }
  bool canFocus() const override { return true; }
  std::string describe() const override { return std::string(formatName(fF)) + " plug-ins"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const bool lit = on();
    const SkRRect r = SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), ui::ctlCorner(x.th.radius), ui::ctlCorner(x.th.radius));
    c->drawRRect(r, fillOf(lit ? mix(x.th.accent, x.th.panel2, 0.16f) : x.th.panel2));
    SkPaint s = fillOf(withAlpha(lit ? x.th.accent : x.th.ink, focused() ? 0.9f : hovered() ? 0.6f : lit ? 0.45f : 0.12f));
    s.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(r, s);
    lookText(c, x, std::to_string(fN), 12, 28, 20, lit ? x.th.ink : x.th.mut, 70, false, true);
    lookText(c, x, formatName(fF), 12, 46, 11.5f, lit ? x.th.lab : x.th.mut, 70);
    c->drawCircle(bounds().right() - 13, 14, 3.5f, fillOf(lit ? x.th.ok : withAlpha(x.th.ink, 0.2f)));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) return true;
    if (e.kind == PointerEvent::Up && e.button == 0) { if (bounds().contains(p.x(), p.y())) turn(); return true; }
    return false;
  }
  bool key(const KeyEvent& e) override {
    if (!e.down || (e.key != Key::Space && e.key != Key::Enter)) return false;
    turn();
    return true;
  }

 private:
  void turn() { fP.set("plugins." + fF, frame::Json(!on())); }
  frame::Prefs& fP;
  std::string fF;
  int fN;
};

class Progress : public View {  // moves only when a plug-in was looked at
 public:
  Progress() { height(4); }
  void set(float v) { if (v != fV) { fV = v; invalidate(); } }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fV < 0) return;
    const SkRect b = bounds();
    c->drawRRect(SkRRect::MakeRectXY(b, ui::markCorner(2), ui::markCorner(2)), fillOf(withAlpha(x.th.ink, 0.12f)));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeWH(std::max(4.f, b.width() * std::min(1.f, fV)), b.height()), ui::markCorner(2), ui::markCorner(2)), fillOf(x.th.accent));
  }

 private:
  float fV = -1;
};

class Page : public View {
 public:
  Page(frame::Prefs& p, const std::function<View*(View*, const frame::SettingRow&)>& addRow) : fP(p), fH(PluginHost::current()) {
    gap(12);
    fFound = add<View>();
    fFound->gap(12);
    // rows as on every other page: picture, name, control, and what they do at the foot of the window
    frame::addStripSection(this, "plugins", "How they are shown and found",
                           {"plugins.scanAtStart", "plugins.windowsFollow", "plugins.everyFormat", "audio.araClips", "plugins.onlineLogos", "plugins.presets", "plugins.tidyPresets", "plugins.list"}, p, addRow);
    build();
    if (fH) fH->watch(this, [this] { sync(); if (!fH->scanning()) again(); });
    fObs = p.observe([this](const std::string& id) { if (id.compare(0, 8, "plugins.") == 0) again(); });
  }
  ~Page() override {
    fP.unobserve(fObs);
    if (fH && fH == PluginHost::current()) fH->unwatch(this);
  }
  std::string describe() const override { return "Plug-ins page"; }
  void wake(double) override {
    if (!fAgain) return;
    fAgain = false;
    build();
    relayout();
  }

 private:
  // after this click or answer: what is clicked now is about to go
  void again() { fAgain = true; wakeAt(now()); }
  View* card(const std::string& title, View* to = nullptr) {
    auto* c = (to ? to : this)->add<frame::Card>();
    c->padding(9, 10).gap(7);
    lookHead(c, title, {}, true);
    return c;
  }
  View* line(View* to, const std::string& text, const std::string& right, const std::string& tip) {
    View* r = to->add<View>();
    r->row().alignItems(1).gap(8);
    YGNodeStyleSetMinHeight(r->node(), 24);
    r->tip = tip;
    r->add<Label>(text, 2, Label::Ink)->oneLine().grow(1).shrink(1);
    if (!right.empty()) r->add<Label>(right, 1, Label::Mut)->oneLine();
    return r;
  }
  void look(const std::string& path = "") {
    fH->look([w = window()](const std::string& err) { if (!err.empty() && w) w->notify("Plug-ins: " + err, 2); }, path);
  }

  void build() {
    fFound->clearChildren();
    fHead = fSub = nullptr;
    fBar = nullptr;
    fLook = fAll = nullptr;
    static const ScanList none;
    const ScanList& L = fH ? fH->list() : none;

    auto* top = fFound->add<frame::Card>();
    top->padding(11, 12).gap(9);
    View* r = top->add<View>();
    r->row().alignItems(1).gap(8);
    fRadar = r->add<ui::SignView>(ui::Sign::Radar, 28);
    fRadar->setHidden(true);
    View* words = r->add<View>();
    words->grow(1).shrink(1).gap(2);
    fHead = words->add<Label>("", 3, Label::Ink, 600);
    fSub = words->add<Label>("", 1, Label::Mut);
    fSub->lines(2);
    fLook = r->add<Button>("Look for new plug-ins", [this] { if (fH) look(); });
    fLook->tip = "Opens only plug-ins that are new or were updated. Fortuan also does this by itself after each start";
    fAll = r->add<Button>("Check all again", [this] {
      if (fH) fH->scan([w = window()](const std::string& err) { if (!err.empty() && w) w->notify("Plug-ins: " + err, 2); });
    });
    fAll->tip = "Opens every plug-in once more, also the ones that did not load";
    fBar = top->add<Progress>();
    View* tiles = top->add<View>();
    tiles->row().wrap().gap(8);
    for (auto& f : formatsHere())
      tiles->add<FormatTile>(fP, f, (int)std::count_if(L.plugins.begin(), L.plugins.end(), [&](const Found& p) { return formatOf(p.path) == f; }));

    addPicturesCard(fFound);
    if (fP.flag("plugins.presets")) addPresetsCard(fFound);
    if (!L.bad.empty()) failed(L);
    folders(L);
    sync();
  }

  void failed(const ScanList& L) {
    View* c = card("Did not load (" + std::to_string(L.bad.size()) + ")", fFound);
    int intel = 0;
    for (auto& b : L.bad) {
      if (b.kind == Failed::Intel) { ++intel; continue; }
      View* r = line(c, nameOf(b.path), failKindName(b.kind), shortPath(b.path) + (b.why.empty() ? "" : "\n" + b.why));
      r->add<Button>("Try again", [this, p = b.path] { if (fH) look(p); })->tip = "Opens this plug-in once more";
    }
    if (!intel) return;
    View* r = line(c, std::to_string(intel) + (intel == 1 ? " is made for Intel Macs only" : " are made for Intel Macs only"), "",
                   "They need an update from their maker to work on Apple Silicon");
    r->add<Button>(fIntel ? "Hide" : "Show", [this] { fIntel = !fIntel; again(); });
    if (!fIntel) return;
    for (auto& b : L.bad) if (b.kind == Failed::Intel) line(c, nameOf(b.path), "Intel only", shortPath(b.path));
  }

  void folders(const ScanList& L) {
    View* c = card("Folders", fFound);
    std::vector<std::string> all = L.folders, more = fH ? fH->more() : std::vector<std::string>();
    for (auto& m : more) if (std::find(all.begin(), all.end(), m) == all.end()) all.push_back(m);
    std::vector<std::string> seen;
    for (auto& f : all) {
      if (std::find(seen.begin(), seen.end(), f) != seen.end()) continue;
      seen.push_back(f);
      const bool own = std::find(more.begin(), more.end(), f) != more.end();
      const long n = std::count_if(L.plugins.begin(), L.plugins.end(), [&](const Found& p) {
        return p.path.size() > f.size() && p.path.compare(0, f.size(), f) == 0 && (p.path[f.size()] == '/' || p.path[f.size()] == '\\');
      });
      View* r = line(c, shortPath(f), n ? std::to_string(n) + (n == 1 ? " plug-in" : " plug-ins") : "empty", f);
      if (own)
        r->add<Button>("Remove", [this, f] {
          std::vector<std::string> v = fH->more();
          v.erase(std::remove(v.begin(), v.end(), f), v.end());
          if (fH->onMore) fH->onMore(v);
        })->tip = "Fortuan no longer looks in this folder. Nothing is deleted";
    }
    if (std::any_of(L.plugins.begin(), L.plugins.end(), [](const Found& p) { return formatOf(p.path) == "au"; }))
      line(c, "Audio Units", "listed by macOS", "The system knows where they are");
    if (all.empty()) c->add<Label>("The usual plug-in folders of this computer", 1, Label::Mut);
    if (fH && fH->pickFolder)
      c->add<Button>("Add a folder\xE2\x80\xA6", [this] {
        fH->pickFolder([h = fH](const std::string& d) {
          if (d.empty() || h != PluginHost::current()) return;
          std::vector<std::string> v = h->more();
          if (std::find(v.begin(), v.end(), d) == v.end()) v.push_back(d);
          if (h->onMore) h->onMore(v);
        });
      })->alignSelf(0);
  }

  static std::string nameOf(const std::string& path) {
    const size_t i = path.find_last_of("/\\");
    std::string b = i == std::string::npos ? path : path.substr(i + 1);
    const size_t dot = b.rfind('.');
    return dot == std::string::npos || dot == 0 ? b : b.substr(0, dot);
  }

  void sync() {  // the words, the bar and the buttons
    if (!fHead) return;
    const bool busy = fH && fH->scanning(), safe = fH && fH->safeMode();
    std::string head, sub;
    if (busy) {
      const auto& g = fH->progress();
      head = "Looking for plug-ins";
      sub = g.all ? std::to_string(g.done) + " of " + std::to_string(g.all) + "  \xC2\xB7  " + g.name : "Reading the folders";
      fBar->set(g.all ? (float)g.done / g.all : 0);
      fRadar->work(ui::Sign::Radar);
    } else {
      fBar->set(-1);
      fRadar->rest();
      const size_t in = dev::Catalog::plugins(true), fx = dev::Catalog::plugins(false);
      if (safe) { head = "Plug-ins are off"; sub = "Safe mode: they are back at the next normal start"; }
      else if (!fH || (!fH->list().when && fH->list().empty())) { head = "Not looked yet"; sub = "Press \"Look for new plug-ins\""; }
      else {
        head = in + fx == 1 ? "1 plug-in is ready" : std::to_string(in + fx) + " plug-ins are ready";
        sub = std::to_string(in) + (in == 1 ? " instrument, " : " instruments, ") + std::to_string(fx) + (fx == 1 ? " effect" : " effects");
        if (const std::time_t t = (std::time_t)fH->list().when) {
          char b[40];
          if (const std::tm* m = std::localtime(&t); m && std::strftime(b, sizeof b, "%d %b, %H:%M", m)) sub += std::string("  \xC2\xB7  last look ") + b;
        }
      }
    }
    fHead->setText(head);
    fSub->setText(sub);
    fLook->setEnabled(fH && !busy && !safe);
    fAll->setEnabled(fH && !busy && !safe);
  }

  frame::Prefs& fP;
  PluginHost* fH;
  View* fFound = nullptr;
  Label *fHead = nullptr, *fSub = nullptr;
  Progress* fBar = nullptr;
  ui::SignView* fRadar = nullptr;
  Button *fLook = nullptr, *fAll = nullptr;
  bool fIntel = false, fAgain = false;
  int fObs = 0;
};

}  // namespace

void addPluginsPage(View* page, frame::Prefs& p, const std::function<View*(View*, const frame::SettingRow&)>& addRow) { page->add<Page>(p, addRow); }

}  // namespace fn::plug
