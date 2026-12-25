#include "devices/sketch_picker.h"

#include <algorithm>

#include "yoga/Yoga.h"

namespace fn::dev {

using namespace ui;

class SketchTile : public View {
 public:
  static constexpr float kW = 46, kH = 116, kCorner = 18;
  SketchTile(SketchPicker* p, const Sketch& s, bool on) : k(s), fP(p), fLine(s.stroked()), fFill(s.filled()), fOn(on) {
    width(kW).height(kH).shrink(0);
    say();
  }
  const Sketch& k;
  void setOn(bool on) { if (on != fOn) { fOn = on; invalidate(); } }
  std::string describe() const override { return k.name; }
  void hoverChanged() override { fCross = false; invalidate(); }

  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.ink, hovered() ? 0.09f : fOn ? 0.07f : 0.03f));
    c->drawRRect(SkRRect::MakeRectXY(b, 7, 7), p);
    if (fOn) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1.5f);
      p.setColor(x.th.accent);
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), 6.5f, 6.5f), p);
    }
    c->save();
    c->translate(b.centerX(), (kH - kSketchHigh) / 2);
    drawSketch(c, fLine, fFill, x.th.ink, hovered() || fOn ? 0.85f : 0.55f);
    c->restore();
    if (!hovered()) return;
    const SkRect r = corner();
    p.setStyle(SkPaint::kFill_Style);
    p.setColor(x.th.panel);
    c->drawCircle(r.centerX(), r.centerY(), 7.5f, p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.4f);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setColor(withAlpha(x.th.ink, fCross ? 1 : 0.6f));
    const float d = 2.8f, X = r.centerX(), Y = r.centerY();
    if (gone()) {  // a plus brings it back
      c->drawLine(X - 3.6f, Y, X + 3.6f, Y, p);
      c->drawLine(X, Y - 3.6f, X, Y + 3.6f, p);
    } else {
      c->drawLine(X - d, Y - d, X + d, Y + d, p);
      c->drawLine(X - d, Y + d, X + d, Y - d, p);
    }
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    const bool cross = corner().contains(p.x(), p.y());
    if (e.kind == PointerEvent::Move) {
      if (cross != fCross) { fCross = cross; invalidate(); }
      return false;
    }
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 1 || (e.button == 0 && cross)) { fP->hide(k, !gone()); return true; }
    if (e.button != 0) return false;
    fP->pick(k);
    return true;
  }

 private:
  bool gone() const { return hiddenSketches.count(k.id) > 0; }
  SkRect corner() const { return SkRect::MakeXYWH(bounds().width() - kCorner, 0, kCorner, kCorner); }
  void say() { tip = std::string(k.name) + "\n" + k.about + (gone() ? "\nThe plus brings it back" : "\nThe cross hides it: no track gets it any more"); }
  SketchPicker* fP;
  SkPath fLine, fFill;
  bool fOn, fCross = false;
};

SketchPicker::SketchPicker(const fm::Value& track, const Sketch* now) : fTrack(track), fNow(now) {
  outset = 14;
  width(kW).height(kH).padding(8).gap(6).alignItems(3);
  fSearch = add<TextField>("", "Search drawings: harp, moon, drums\xE2\x80\xA6", kW - 16);
  fSearch->tip = "A name, a group, or a sound it fits: bass, echo, voice";
  fSearch->onChange = [this](const std::string&) { fill(); };
  fSearch->onEnter = [this](const std::string&) { if (!fTiles.empty() && !fSearch->value().empty()) pick(fTiles[0]->k); };
  View* tabs = add<View>();
  tabs->row().wrap().gap(4);
  auto tab = [&](const char* name) {
    Button* b = tabs->add<Button>(name, [this, i = (int)fTabs.size()] { group(i); });
    b->glows = false;
    fTabs.push_back(b);
  };
  tab("Fits this track");
  tab("All");
  for (auto& [c, name] : sketchGroups()) tab(name);
  tab("Hidden");
  auto scroll = std::make_unique<ScrollView>();
  fScroll = scroll.get();
  fScroll->grow(1);
  YGNodeStyleSetFlexBasis(fScroll->node(), 0);
  fScroll->content()->row().wrap().gap(5);
  addChild(std::move(scroll));
  fNone = add<Label>("", 1, Label::Lab);
  View* foot = add<View>();
  foot->row().alignItems(1).gap(8).height(24);
  fName = foot->add<Label>("", 1, Label::Ink, 600);
  fAbout = foot->add<Label>("", 1, Label::Lab);
  fAbout->shrink(1);
  foot->add<View>()->grow(1);
  foot->add<Button>("Choose for me", [this] { if (onPick) onPick(""); })->tip = "The app picks one that fits the sound of the track and the song. It then stays";
  show(now);
  fill();
}

void SketchPicker::show(const Sketch* now) {
  fNow = now;
  for (SketchTile* t : fTiles) t->setOn(&t->k == now);
  fName->setText(now ? now->name : "No drawing yet");
  fAbout->setText(now ? now->about : "");
  relayout();
}

void SketchPicker::group(int i) {
  fGroup = std::clamp(i, 0, groups() - 1);
  if (!fSearch->value().empty()) fSearch->setValue("");
  fill();
}

void SketchPicker::setQuery(const std::string& words) {
  fSearch->setValue(words);
  fill();
}

void SketchPicker::fill() {
  const std::string words = fSearch->value();
  const int last = groups() - 1, on = words.empty() || fGroup == last ? fGroup : 1;  // words look through all of them
  for (int i = 0; i <= last; ++i) fTabs[(size_t)i]->setOn(i == on);
  std::vector<std::pair<const Sketch*, float>> L;
  float best = 0;
  for (auto& k : allSketches()) {
    if ((hiddenSketches.count(k.id) > 0) != (on == last)) continue;
    if (on > 1 && on < last && k.group != sketchGroups()[(size_t)on - 2].first) continue;
    if (!words.empty() && !sketchHas(k, words)) continue;
    const float m = on == 0 ? sketchFit(k, fTrack) : 1;
    best = std::max(best, m);
    L.push_back({&k, m});
  }
  if (on == 0) {
    if (best > 0) std::erase_if(L, [&](auto& s) { return s.second < best * 0.2f; });
    std::stable_sort(L.begin(), L.end(), [](auto& a, auto& b) { return a.second > b.second; });
  }
  fTiles.clear();
  fScroll->content()->clearChildren();
  for (auto& [k, m] : L) fTiles.push_back(fScroll->content()->add<SketchTile>(this, *k, k == fNow));
  fNone->setText(on == last && words.empty() ? "Nothing is hidden. The cross on a drawing hides it" : "No drawing has these words");
  fNone->setHidden(!L.empty());
  fScroll->scrollTo(0);
  relayout();
}

std::vector<std::string> SketchPicker::shown() const {
  std::vector<std::string> out;
  for (SketchTile* t : fTiles) if (!t->hidden()) out.push_back(t->k.id);
  return out;
}

View* SketchPicker::tile(const std::string& id) const {
  for (SketchTile* t : fTiles) if (id == t->k.id) return t;
  return nullptr;
}

void SketchPicker::pick(const Sketch& s) {
  if (hiddenSketches.count(s.id)) hide(s, false);  // chosen by hand: it is wanted again
  if (onPick) onPick(s.id);
}

void SketchPicker::hide(const Sketch& s, bool on) {
  if (on) hiddenSketches.insert(s.id); else hiddenSketches.erase(s.id);
  if (View* t = tile(s.id)) t->setHidden(true);  // (not taken out: its own click may still be running)
  relayout();
  if (onHide) onHide();
}

SketchPicker::~SketchPicker() {
  if (auto f = std::exchange(onGone, nullptr)) f();
}

void SketchPicker::close() {
  if (auto f = std::exchange(onGone, nullptr)) f();
  if (window()) window()->closeLayer(this);
}

void SketchPicker::paint(SkCanvas* c, const Ctx& x) {
  const float r = cornerRadius();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(withAlpha(SK_ColorBLACK, 0.16f));
  for (int i = 1; i <= 3; ++i) c->drawRRect(SkRRect::MakeRectXY(bounds().makeOutset(i * 2.f, i * 2.f).makeOffset(0, i * 1.5f), r + i * 2, r + i * 2), p);
  p.setColor(x.th.flat ? x.th.panel : mix(x.th.chrome, x.th.bg, 0.5f));
  c->drawRRect(SkRRect::MakeRectXY(bounds(), r, r), p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setColor(x.th.line);
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), r, r), p);
}

bool SketchPicker::key(const KeyEvent& e) {
  if (e.key == Key::Escape) { close(); return true; }
  return false;
}

}  // namespace fn::dev
