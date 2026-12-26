// Settings > Look > Theme, at its foot: "Glass windows" (Ilja, 25 Dec 2026). Folded until it is wanted. Three big ticks on
// top (Everything glass, A reasonable amount, All off), a short warning about speed, then one big tick for each group of
// windows, which unfolds to a tick for every single one. The list is ui::glassGroups(); all of it is off as standard.
#include <string>
#include <vector>

#include "core/ui/glass_windows.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "frame/settings_look.h"
#include "frame/settings_theme.h"
#include "frame/store.h"
#include "pianoroll/tick_line.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace fn::ui;

namespace {
std::string keyOf(const GlassWindow& w) { return std::string("glass.") + w.id; }

class GlassSection : public View {
 public:
  explicit GlassSection(Prefs& p) : fP(p) {
    gap(6);
    fill();
    fObs = p.observe([this](const std::string& id) { if (id.rfind("glass.", 0) == 0 && !fMany) sync(); });
  }
  ~GlassSection() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Glass windows"; }
  bool tick(double) override {
    if (std::exchange(fStale, false)) fill();
    return false;
  }

 private:
  struct GroupLine { const GlassGroup* g; TickLine* tick; Label* count; };
  struct OneLine { const GlassWindow* w; TickLine* tick; };

  int onIn(const GlassGroup& g) const {
    int n = 0;
    for (const GlassWindow& w : g.windows) n += fP.flag(keyOf(w));
    return n;
  }
  template <class F> void all(F want) {  // several at once, the ticks follow when all are set
    fMany = true;
    for (const GlassGroup& g : glassGroups()) for (const GlassWindow& w : g.windows)
      if (const bool on = want(g, w); on != fP.flag(keyOf(w))) fP.set(keyOf(w), Json(on));
    fMany = false;
    sync();
  }
  template <class F> bool are(F want) const {
    for (const GlassGroup& g : glassGroups()) for (const GlassWindow& w : g.windows) if (want(w) != fP.flag(keyOf(w))) return false;
    return true;
  }
  void unfold(const std::string& key) {
    int& o = fP.run[key];
    o = !o;
    fStale = true;  // on the next frame: the button that was pressed is one of what is made again
    animate();
  }
  void foldButton(View* to, const std::string& key, const std::string& what) {
    const bool open = fP.run[key];
    Button* b = to->add<Button>(open ? "Hide" : "Show", [this, key] { unfold(key); });
    b->padding(3, 9);
    b->shrink(0);
    b->quiet = true;
    b->tip = (open ? "Fold " : "Unfold ") + what;
  }
  void fill() {
    clearChildren();
    fGroups.clear();
    fOnes.clear();
    fAll = fSome = fNone = nullptr;
    View* head = add<View>();
    head->row().alignItems(1).gap(10);
    head->add<Label>("Glass windows", 2, Label::Ink, 600)->oneLine();
    fSum = head->add<Label>("", 1, Label::Mut);
    fSum->oneLine();
    foldButton(head, "settings.glass", "the list of windows");
    if (fP.run["settings.glass"]) {
      View* big = add<View>();
      big->row().wrap().gap(18);
      fAll = big->add<TickLine>("Everything glass", [this] { all([](auto&, auto&) { return true; }); }, true);
      fSome = big->add<TickLine>("A reasonable amount", [this] { all([](auto&, const GlassWindow& w) { return w.some; }); }, true);
      fNone = big->add<TickLine>("All off", [this] { all([](auto&, auto&) { return false; }); }, true);
      fAll->tip = "The song shows softly through every window, the tracks, the devices and the transport bar. The Browser opens over the tracks";
      fSome->tip = "Only the windows you often have open over the song";
      fNone->tip = "The standard: every window is solid. The note editor keeps glass in its frame";
      add<Label>("Glass costs speed. With many glass windows open at once, Fortuan can run less smoothly, most of all on older computers.", 1, Label::Unit);
      for (const GlassGroup& g : glassGroups()) {
        const std::string key = std::string("settings.glass.") + g.name;
        View* line = add<View>();
        line->row().alignItems(1).gap(10);
        TickLine* t = line->add<TickLine>(g.name, [this, &g] {
          const bool on = onIn(g) < (int)g.windows.size();
          all([&](const GlassGroup& of, const GlassWindow& w) { return &of == &g ? on : fP.flag(keyOf(w)); });
        }, true);
        t->width(250);
        Label* n = line->add<Label>("", 1, Label::Mut);
        n->oneLine();
        n->width(62);
        foldButton(line, key, g.name);
        fGroups.push_back({&g, t, n});
        if (!fP.run[key]) continue;
        View* in = add<View>();
        in->row().wrap();
        YGNodeStyleSetPadding(in->node(), YGEdgeLeft, 22);
        YGNodeStyleSetPadding(in->node(), YGEdgeBottom, 6);
        for (const GlassWindow& w : g.windows) {
          TickLine* one = in->add<TickLine>(w.name, [this, &w] { fP.set(keyOf(w), Json(!fP.flag(keyOf(w)))); });
          one->width(206);
          fOnes.push_back({&w, one});
        }
      }
    }
    sync();
    relayout();
  }
  void sync() {
    int n = 0;
    for (const GlassGroup& g : glassGroups()) n += onIn(g);
    fSum->setText(n ? std::to_string(n) + " on" : "All off");
    if (fAll) {
      fAll->setOn(are([](auto&) { return true; }));
      fSome->setOn(are([](const GlassWindow& w) { return w.some; }));
      fNone->setOn(!n);
    }
    for (GroupLine& l : fGroups) {
      const int k = onIn(*l.g);
      l.tick->setOn(k == (int)l.g->windows.size());
      l.count->setText(std::to_string(k) + " of " + std::to_string(l.g->windows.size()));
    }
    for (OneLine& l : fOnes) l.tick->setOn(fP.flag(keyOf(*l.w)));
    invalidate();
  }

  Prefs& fP;
  int fObs = 0;
  bool fStale = false, fMany = false;
  Label* fSum = nullptr;
  TickLine *fAll = nullptr, *fSome = nullptr, *fNone = nullptr;
  std::vector<GroupLine> fGroups;
  std::vector<OneLine> fOnes;
};
}  // namespace

void addGlassSection(View* page, Prefs& p) { page->add<GlassSection>(p); }

}  // namespace fn::frame
