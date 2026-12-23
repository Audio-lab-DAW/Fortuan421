// Fortuan Native (task NUI stage 10): the compact Quantize window (the page's Quantize tab of #feelP, quantize-window.md):
// Grid (Snap or a note value) and its kind (straight, triplet, dotted, 5-let, 7-let), Strength, Swing, what moves
// (starts / ends / lengths), Keep the feel (non-quantize range, looser off-beats, keep feel, strums together), a live
// read-out, and Back to played / Undo preview / Quantize. Every change previews: the canvas shows dashed boxes where
// each note lands. A non-modal layer that stays open while you edit notes.
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
class QuantizeWindow : public Box {
 public:
  explicit QuantizeWindow(PianoRoll* r) : Box(Box::Panel, 6, true), fR(r) {
    width(430);
    padding(10).gap(6);
    View* top = add<View>();
    top->row().alignItems(1).gap(6);
    top->add<Label>("Quantize", 3, Label::Ink, 700);
    top->add<View>()->grow();
    top->add<Button>("×", [this] { closeMe(); })->tip = "Close (the preview is undone)";
    // stage 10b: what the starts go to (the page's "Quantize to": Grid, Groove, Track)
    View* to = add<View>();
    to->row().gap(3).alignItems(1);
    to->add<Label>("To", 1, Label::Lab)->width(64);
    fSrc[0] = to->add<Button>("Grid", [this] { fR->q.src = 0; changed(); });
    fSrc[1] = to->add<Button>("Groove", [this] {
      std::vector<MenuItem> items;
      for (size_t i = 0; i < pr::grooves().size(); ++i) {
        MenuItem m; m.label = std::string(pr::grooves()[i].name) + "  · " + pr::grooves()[i].kind; m.check = true;
        m.checked = fR->q.src == 1 && fR->q.gv == (int)i;
        m.run = [this, i] { fR->q.src = 1; fR->q.gv = (int)i; changed(); };
        items.push_back(m);
      }
      SkRect r = fSrc[1]->winRect();
      openMenu(*window(), items, {r.left(), r.bottom() + 2});
    });
    fSrc[1]->tip = "Starts go to a groove of the pool (swing, MPC, feel), lined up with the song's bars";
    fSrc[2] = to->add<Button>("Track", [this] {
      std::vector<MenuItem> items;
      for (auto& [id, name] : fR->hitTracks()) {
        MenuItem m; m.label = name; m.check = true; m.checked = fR->q.src == 2 && fR->q.tk == id;
        m.run = [this, id = id] { fR->q.src = 2; fR->q.tk = id; changed(); };
        items.push_back(m);
      }
      if (items.empty()) { MenuItem m; m.label = "No other track with notes"; m.disabled = true; items.push_back(m); }
      SkRect r = fSrc[2]->winRect();
      openMenu(*window(), items, {r.left(), r.bottom() + 2});
    });
    fSrc[2]->tip = "Starts go to the hits of another track's notes (a start with no hit within half a grid step uses the grid)";
    // grid
    View* g = add<View>();
    g->row().gap(3).alignItems(1);
    g->add<Label>("Grid", 1, Label::Lab)->width(64);
    for (int v : {0, 4, 8, 16, 32, 64}) {
      Button* b = g->add<Button>(v ? "1/" + std::to_string(v) : "Snap", [this, v] { fR->q.g = v; changed(); });
      b->tip = v ? "" : "Follows the piano roll's Snap";
      fGrid.push_back({v, b});
    }
    View* m = add<View>();
    m->row().gap(3).alignItems(1);
    m->add<Label>("Kind", 1, Label::Lab)->width(64);
    for (auto [k, l] : std::vector<std::pair<char, const char*>>{{'s', "Straight"}, {'t', "Triplet"}, {'d', "Dotted"}, {'5', "5-let"}, {'7', "7-let"}}) {
      Button* b = m->add<Button>(l, [this, k = k] { fR->q.mod = k; if (!fR->q.g) fR->q.g = 16; changed(); });
      fMod.push_back({k, b});
    }
    fStr = slider("Strength", 0, 100, &fR->q.str, "100% puts notes exactly on the grid; less keeps some of the feel");
    fSw = slider("Swing", 50, 75, &fR->q.sw, "50% is straight; 67% a triplet shuffle");
    View* w = add<View>();
    w->row().gap(10).alignItems(1);
    w->add<Label>("Move", 1, Label::Lab)->width(64);
    toggle(w, "Starts", &fR->q.st);
    toggle(w, "Ends", &fR->q.en);
    toggle(w, "Lengths", &fR->q.ln);
    add<Label>("Keep the feel", 1, Label::Mut, 600);
    slider("Non-quantize", 0, 90, &fR->q.rg, "Notes this close to the grid stay where they are");
    slider("Off-beats", 0, 100, &fR->q.ob, "Notes between the beats get less strength");
    slider("Keep feel", 0, 100, &fR->q.kf, "Keeps your overall early / late (your pocket), takes out the wobble");
    View* c = add<View>();
    c->row().gap(10).alignItems(1);
    toggle(c, "Keep strums and chords together", &fR->q.ch);
    fInfo = add<Label>("", 1, Label::Mut);
    fInfo->lines(3);
    View* bt = add<View>();
    bt->row().gap(6).justify(2);
    fPlayed = bt->add<Button>("Back to played", [this] { fR->backToPlayed(); changed(); });
    fPlayed->tip = "Puts the notes back where they were played before they were quantized";
    bt->add<Button>("Undo preview", [this] { fR->ghost.clear(); fR->canvas()->invalidate(); });
    bt->add<Button>("Quantize", [this] { fR->quantize(); changed(); })->setOn(true);
    refresh();
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Enter) { fR->quantize(); changed(); return true; }
    return false;
  }

 private:
  struct SliderRow { Slider* s; Label* v; int lo, hi; int* val; };
  SliderRow* slider(const char* name, int lo, int hi, int* val, const char* tip) {
    View* row = add<View>();
    row->row().gap(6).alignItems(1);
    // the slider of the universal controls with its name and number inside (as wide as the three parts were)
    Slider* s = row->add<Slider>(240 + 84 + 40 + 12);
    s->setLook(Slider::Text, name);
    s->tip = tip;
    fSliders.push_back(std::make_unique<SliderRow>(SliderRow{s, nullptr, lo, hi, val}));
    SliderRow* r = fSliders.back().get();
    s->onChange = [this, r](float f) { *r->val = (int)std::lround(r->lo + f * (r->hi - r->lo)); changed(); };
    return r;
  }
  void toggle(View* row, const char* name, bool* val) {
    Button* b = row->add<Button>(name);
    b->onClick = [this, b, val] {
      *val = !*val;
      if (!fR->q.st && !fR->q.en && !fR->q.ln) fR->q.st = true;  // something must move
      changed();
    };
    fToggles.push_back({b, val});
  }
  void changed() {
    refresh();
    fR->quantize(true);
  }
  void refresh() {
    for (int i = 0; i < 3; ++i) fSrc[i]->setOn(fR->q.src == i);
    if (fR->q.src == 1 && fR->q.gv >= 0 && fR->q.gv < (int)pr::grooves().size()) fSrc[1]->setText(std::string("Groove: ") + pr::grooves()[fR->q.gv].name);
    else fSrc[1]->setText("Groove");
    for (auto& [v, b] : fGrid) b->setOn(fR->q.g == v);
    for (auto& [k, b] : fMod) { b->setOn(fR->q.g && fR->q.mod == k); }
    for (auto& r : fSliders) {
      r->s->setValue(float(*r->val - r->lo) / float(r->hi - r->lo));
      r->s->setRead(std::to_string(*r->val) + " %");
    }
    for (auto& [b, v] : fToggles) b->setOn(*v);
    std::vector<int> which = fR->selected();
    song::Song* S = fR->screen()->song();
    pr::QStat st = pr::quantizeStat(fR->notes, which, fR->q, fR->snapStep(), S ? S->tempo.bpmAt(fR->clipStart) : 120);
    size_t n = which.empty() ? fR->notes.size() : which.size();
    char t[300];
    std::snprintf(t, sizeof t, "Applies to %s%zu note%s · %d off the %s grid, furthest %.0f ms · played %.0f ms %s on average, scatter %.0f ms%s",
                  which.empty() ? "all " : "", n, n == 1 ? "" : "s", st.off, (fR->q.src == 1 ? std::string("groove's") : fR->q.src == 2 ? std::string("track's") : pr::gridName(fR->q, fR->snapStep())).c_str(), st.furthestMs,
                  std::fabs(st.avgMs), st.avgMs > 0 ? "late" : "early", st.scatterMs, fR->quantizeStrums && fR->q.ch ? " · strums kept together" : "");
    fInfo->setText(n ? t : "No notes in this clip yet.");
    fPlayed->setEnabled(st.remembered > 0);
  }
  void closeMe() {
    PianoRoll* r = fR;
    if (window()) window()->closeLayer(this);
    r->quantizeWindowClosed();
    r->canvas()->invalidate();
  }
  PianoRoll* fR;
  std::vector<std::pair<int, Button*>> fGrid;
  std::vector<std::pair<char, Button*>> fMod;
  std::vector<std::unique_ptr<SliderRow>> fSliders;
  std::vector<std::pair<Button*, bool*>> fToggles;
  SliderRow *fStr = nullptr, *fSw = nullptr;
  Label* fInfo = nullptr;
  Button* fPlayed = nullptr;
  Button* fSrc[3] = {};
};
}  // namespace

View* openQuantizeWindow(PianoRoll* r, SkPoint at) {
  Window* w = r->window();
  if (!w) return nullptr;
  return w->openLayer(std::make_unique<QuantizeWindow>(r), at, false, false);
}

}  // namespace fn::ui
