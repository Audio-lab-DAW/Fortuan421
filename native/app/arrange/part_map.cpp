// Fortuan Native: mapping knobs to a macro of a part, to its XY pad or to the Fill (docs/native-ui/live-stage.md). While it is on
// every knob and fader that can be mapped has a thin outline, the ones on this macro a full one; a click puts a knob on the
// macro or takes it off again, and does not move it. The layer lets everything else through, so other tracks, the Mixer and
// the Browser can be opened meanwhile. It looks 8 times a second where the knobs are, only while mapping (as MIDI learn does).
#include <algorithm>
#include <memory>

#include "arrange/arrange.h"
#include "arrange/live_stage.h"
#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "ctl/learn_view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
constexpr const char* kName = "Macro mapping marks";
constexpr const char* kLearn = "MIDI learn marks";

View* layerNamed(Window& w, const char* name) {
  for (View* l : w.layers()) if (l->describe() == name) return l;
  return nullptr;
}

class MapMarks : public View {
 public:
  explicit MapMarks(ArrangeScreen* s) : fS(s) { outset = 10; onTop = true; }
  std::string describe() const override { return kName; }
  bool hitSelf(SkPoint) const override { return false; }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    if (e.down) fS->mapPartHand(-1, -1);
    return true;
  }
  void refresh() {
    if (!window()) return;
    if (layerNamed(*window(), kLearn)) { fS->mapPartHand(-1, -1); return; }  // MIDI learn was switched on: it takes the clicks
    const SkSize s = window()->size();
    if (s != fSize) { fSize = s; width(s.width()).height(s.height()); relayout(); }
    fOn.clear();
    if (fS->mapping() == ArrangeScreen::kMixKey) for (const auto& [id, v] : fS->song()->partMix(fS->song()->partById(fS->mappingPart())).snap) fOn.push_back(id);
    else if (fS->mapping() == ArrangeScreen::kFillKey) for (const song::FillTo& f : fS->song()->liveFill()) fOn.push_back(f.id);
    else for (const song::MacroTo& t : fS->partHand(fS->song()->partById(fS->mappingPart()), fS->mapping()).to) fOn.push_back(t.id);
    std::vector<Mark> next;
    if (window()->root()) collect(window()->root(), next);
    for (View* l : window()->layers()) if (l != this) collect(l, next);
    const SkRect me = winRect();  // the window keeps layers a little off its edges and makes one as large as itself fit there
    const float in = 1 / winScale();
    for (Mark& m : next) m.r = SkRect::MakeXYWH((m.r.left() - me.left()) * in, (m.r.top() - me.top()) * in, m.r.width() * in, m.r.height() * in);
    if (next != fMarks) {
      for (const Mark& m : fMarks) invalidate(m.r.makeOutset(4, 4));
      fMarks = std::move(next);
      for (const Mark& m : fMarks) invalidate(m.r.makeOutset(4, 4));
    }
    wakeAt(now() + 0.125);
  }
  void wake(double) override { refresh(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    for (const Mark& m : fMarks) {
      const SkRRect rr = SkRRect::MakeRectXY(m.r.makeOutset(1, 1), ctlCorner(4), ctlCorner(4));
      SkPaint p = fillP(withAlpha(x.th.accent, 0.22f));
      p.setAntiAlias(true);
      if (m.on) c->drawRRect(rr, p);
      SkPaint l = lineP(withAlpha(x.th.accent, m.on ? 1.f : 0.45f), m.on ? 2.f : 1.f);
      l.setAntiAlias(true);
      c->drawRRect(rr, l);
    }
  }

 private:
  struct Mark {
    SkRect r;
    bool on;
    bool operator==(const Mark& o) const { return r == o.r && on == o.on; }
  };
  void collect(View* v, std::vector<Mark>& out) {
    if (v->hidden()) return;
    std::vector<View::KnobSpot> spots;
    v->knobSpots(spots);
    if (!spots.empty()) {
      const SkRect at = v->winRect();
      const float k = v->winScale();
      for (const View::KnobSpot& s : spots) {
        if (s.pid == "ms" || ArrangeScreen::liveMacroOf(s.pid) >= 0) continue;
        const SkRect r = SkRect::MakeXYWH(at.left() + s.r.left() * k, at.top() + s.r.top() * k, s.r.width() * k, s.r.height() * k);
        const View* top = window()->viewAt({r.centerX(), r.centerY()});  // scrolled away or under another window: no mark
        while (top && top != v) top = top->parent();
        if (top) out.push_back({r, std::count(fOn.begin(), fOn.end(), s.pid) > 0});
      }
    }
    for (auto& k : v->children()) collect(k.get(), out);
  }
  ArrangeScreen* fS;
  std::vector<std::string> fOn;
  std::vector<Mark> fMarks;
  SkSize fSize{0, 0};
};
}  // namespace

std::string ArrangeScreen::knobTitle(const std::string& pid) const {
  if (!fSong) return {};
  const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
  if (!k) return {};
  return (k.ti < (int)fSong->tracks.size() ? fSong->tracks[(size_t)k.ti].name : std::string("Master")) + ", " + k.name();
}

void ArrangeScreen::mapPartHand(int part, int m) {
  const std::string id = fSong && part >= 0 && part < (int)fSong->sections.size() ? fSong->sections[(size_t)part].id : "";
  const bool off = m < 0 || !window() || (m != kFillKey && id.empty()) || (fMapping.m == m && (m == kFillKey || fMapping.part == id));
  Window* w = window();
  if (off) {
    fMapping.m = -1;
    fMapping.part.clear();
    if (w) {
      if (View* q = layerNamed(*w, "Mapping")) { fSong->endGesture(); w->closeLayer(q); }
      if (View* l = layerNamed(*w, kName)) { w->closeLayer(l); if (!layerNamed(*w, kLearn)) w->pressFilter = nullptr; }
    }
    if (stageWin) stageWin->hands();
    if (onHands) onHands();
    return;
  }
  if (View* l = layerNamed(*w, kLearn)) { KeyEvent e; e.key = Key::Escape; e.down = true; l->key(e); }
  fMapping.m = m;
  fMapping.part = id;
  if (!layerNamed(*w, "Mapping")) w->openLayer(std::make_unique<MapSheet>(this), {std::max(10.f, w->size().width() - 350), 70}, false, false);
  static_cast<MapSheet*>(layerNamed(*w, "Mapping"))->sync();
  if (!layerNamed(*w, kName)) {
    w->openLayer(std::make_unique<MapMarks>(this), {0, 0}, false, false);
    w->pressFilter = [this, w](const PointerEvent& e, SkPoint p) {
      if (e.button != 0 || fMapping.m < 0) return false;
      const std::string pid = ctl::knobAt(*w, p);
      if (pid.empty() || liveMacroOf(pid) >= 0) return false;
      mapKnob(pid);
      return true;
    };
  }
  static_cast<MapMarks*>(layerNamed(*w, kName))->refresh();
  if (stageWin) stageWin->hands();
  if (onHands) onHands();
}

bool ArrangeScreen::mapKnob(const std::string& pid, bool only) {
  if (!fSong || fMapping.m < 0) return false;
  if (pid == "ms") { if (!only && window()) window()->notify("The Master's level stays yours. An effect on the Master can go on a macro", 0); return false; }
  const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
  if (!k) return false;
  double now = k.base();
  bool had = false;
  if (fMapping.m == kMixKey) {
    const int part = fSong->partById(fMapping.part);
    if (only && fSong->partMix(part).snap.count(pid)) return false;
    storePartKnob(part, pid);
  } else if (fMapping.m == kFillKey) {
    std::vector<song::FillTo> F = fSong->liveFill();
    for (size_t i = 0; i < F.size() && !had; ++i) if (F[i].id == pid) { had = true; if (!only) F.erase(F.begin() + (long)i); }
    if (had && only) return false;
    if (!had) F.push_back({pid, now <= 0.5 ? 1.0 : 0.0});  // from where it stands to the end that is further away
    editFill(F, had ? "Take a knob off the Fill" : "Put a knob on the Fill");
  } else {
    const int part = fSong->partById(fMapping.part);
    song::PartMacro x = partHand(part, fMapping.m);
    for (size_t i = 0; i < x.to.size() && !had; ++i) if (x.to[i].id == pid) { had = true; if (!only) x.to.erase(x.to.begin() + (long)i); }
    if (had && only) return false;
    if (double v; liveKnob(pid, v)) now = v;
    if (!had) song::linkMacro(x, pid, now);
    editPartHand(part, fMapping.m, x, had ? "Take a knob off a macro" : "Put a knob on a macro");
  }
  if (View* l = window() ? layerNamed(*window(), "Mapping") : nullptr) static_cast<MapSheet*>(l)->sync();
  if (View* l = window() ? layerNamed(*window(), kName) : nullptr) static_cast<MapMarks*>(l)->refresh();
  return true;
}

}  // namespace fn::ui
