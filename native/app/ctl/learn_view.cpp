// Fortuan Native: MIDI learn on the screen (see learn_view.h).
#include "ctl/learn_view.h"

#include <memory>
#include <vector>

#include "core/ui/widgets.h"
#include "ctl/maps.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::ctl {

namespace {
constexpr const char* kName = "MIDI learn marks";

// A see-through layer over the window with one outline per linked knob and a stronger one on the chosen knob. The app under it
// scrolls and changes, so it looks 8 times a second where the knobs are, only while MIDI learn is on, and redraws what moved.
class Marks : public ui::View {
 public:
  explicit Marks(Maps& m) : fM(m) { outset = 10; onTop = true; }
  std::string describe() const override { return kName; }
  bool hitSelf(SkPoint) const override { return false; }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    fM.learnMode(false);
    return true;
  }
  void refresh() {
    if (!window()) return;
    const SkSize s = window()->size();
    if (s != fSize) { fSize = s; width(s.width()).height(s.height()); relayout(); }
    std::vector<Mark> next;
    if (window()->root()) collect(window()->root(), next);
    for (ui::View* l : window()->layers())
      if (l != this) collect(l, next);
    const SkRect me = winRect();  // the window keeps layers a little off its edges
    const float in = 1 / winScale();  // ... and makes one as large as itself fit there
    for (auto& m : next) m.r = SkRect::MakeXYWH((m.r.left() - me.left()) * in, (m.r.top() - me.top()) * in, m.r.width() * in, m.r.height() * in);
    if (next != fMarks) {
      for (auto& m : fMarks) invalidate(m.r.makeOutset(4, 4));
      fMarks = std::move(next);
      for (auto& m : fMarks) invalidate(m.r.makeOutset(4, 4));
    }
    wakeAt(now() + 0.125);
  }
  void wake(double) override { refresh(); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    for (auto& m : fMarks) {
      const SkRRect rr = SkRRect::MakeRectXY(m.r.makeOutset(1, 1), ui::ctlCorner(4), ui::ctlCorner(4));
      p.setStyle(SkPaint::kFill_Style);
      p.setColor(ui::withAlpha(x.th.accent, m.chosen ? 0.3f : 0.12f));
      c->drawRRect(rr, p);
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(m.chosen ? 2.f : 1.f);
      p.setColor(ui::withAlpha(x.th.accent, m.chosen ? 1.f : 0.75f));
      c->drawRRect(rr, p);
    }
  }

 private:
  struct Mark {
    SkRect r;
    bool chosen;
    bool operator==(const Mark& o) const { return r == o.r && chosen == o.chosen; }
  };
  void collect(ui::View* v, std::vector<Mark>& out) {
    if (v->hidden()) return;
    std::vector<ui::View::KnobSpot> spots;
    v->knobSpots(spots);
    if (!spots.empty()) {
      const SkRect at = v->winRect();
      const float k = v->winScale();
      for (auto& s : spots) {
        const bool chosen = s.pid == fM.picked();
        if (!chosen && !fM.of(s.pid)) continue;
        const SkRect r = SkRect::MakeXYWH(at.left() + s.r.left() * k, at.top() + s.r.top() * k, s.r.width() * k, s.r.height() * k);
        const ui::View* top = window()->viewAt({r.centerX(), r.centerY()});  // scrolled away or under another window: no mark
        while (top && top != v) top = top->parent();
        if (top) out.push_back({r, chosen});
      }
    }
    for (auto& k : v->children()) collect(k.get(), out);
  }
  Maps& fM;
  std::vector<Mark> fMarks;
  SkSize fSize{0, 0};
};
}  // namespace

std::string knobAt(ui::Window& w, SkPoint p) {
  for (ui::View* v = w.viewAt(p); v; v = v->parent()) {
    std::vector<ui::View::KnobSpot> spots;
    v->knobSpots(spots);
    const SkPoint l = v->toLocal(p);
    for (auto it = spots.rbegin(); it != spots.rend(); ++it)
      if (it->r.contains(l.x(), l.y())) return it->pid;
  }
  return {};
}

void syncLearnMarks(ui::Window& w, Maps& maps) {
  Marks* marks = nullptr;
  for (ui::View* l : w.layers())
    if (l->describe() == kName) marks = static_cast<Marks*>(l);
  if (!maps.learnOn()) {
    if (marks) w.closeLayer(marks);
    w.pressFilter = nullptr;
    return;
  }
  if (!marks) {
    marks = static_cast<Marks*>(w.openLayer(std::make_unique<Marks>(maps), {0, 0}, false, false));
    w.pressFilter = [&w, &maps](const PointerEvent& e, SkPoint p) {
      if (e.button != 0) return false;
      const std::string pid = knobAt(w, p);
      if (pid.empty()) return false;
      if (e.mods & kAlt) {
        const int n = maps.unmap(pid);
        if (maps.say) maps.say(n ? "Mapping removed" : "This control has no mapping.");
      } else {
        maps.pick(pid, e.mods & kShift ? 1 : -1);
      }
      return true;
    };
  }
  marks->refresh();
}

}  // namespace fn::ctl
