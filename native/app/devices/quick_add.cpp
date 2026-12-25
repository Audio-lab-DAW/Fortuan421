#include "devices/quick_add.h"

#include <algorithm>

#include "yoga/Yoga.h"

namespace fn::dev {

using namespace ui;

namespace {
// the arrows walk through the list while the words are typed
class QuickField : public TextField {
 public:
  QuickField(const std::string& hint, QuickAdd* q) : TextField("", hint, QuickAdd::kW - 16), fQ(q) {}
  bool key(const KeyEvent& e) override {
    if (composing().empty() && (e.key == Key::Up || e.key == Key::Down)) { fQ->step(e.key == Key::Up ? -1 : 1); return true; }
    return TextField::key(e);
  }

 private:
  QuickAdd* fQ;
};
}  // namespace

QuickAdd::QuickAdd(const std::string& hint, Find find, std::function<uint64_t()> picsVersion) : fFind(std::move(find)) {
  outset = 14;
  width(kW).height(kH).padding(8).gap(6).alignItems(3);
  fPics.version = std::move(picsVersion);
  fSearch = add<QuickField>(hint, this);
  fSearch->tip = "Its name, its kind, or what it does. A preset's name finds the preset";
  fSearch->onChange = [this](const std::string&) { fill(); };
  fSearch->onEnter = [this](const std::string&) { use(-1); };
  auto scroll = std::make_unique<ScrollView>();
  fScroll = scroll.get();
  fScroll->grow(1);
  YGNodeStyleSetFlexBasis(fScroll->node(), 0);
  fList = fScroll->content()->add<BrowseList>(&fPics);
  fList->help = "Click to add it";
  fList->onClick = [this](int i, int) { use(i); };
  addChild(std::move(scroll));
  fNone = add<Label>("Nothing has these words. Try another, or the whole Browser", 1, Label::Lab);
  fNone->setHidden(true);
  View* foot = add<View>();
  foot->row().alignItems(1).gap(6).height(22);
  Button* whole = foot->add<Button>("Open the whole Browser", [this] {
    auto go = std::move(onWhole);
    const std::string words = fSearch->value();
    close();
    if (go) go(words);
  });
  whole->tip = "Pictures, presets, plug-ins and favourites. What you choose there goes to the same place";
  foot->add<View>()->grow(1);
  foot->add<Label>("Enter adds it", 1, Label::Lab)->oneLine();
  fill();
}

QuickAdd::~QuickAdd() { gone(); }

void QuickAdd::gone() {
  if (auto f = std::exchange(onGone, nullptr)) f();
}

void QuickAdd::close() {
  gone();
  if (window()) window()->closeLayer(this);
}

void QuickAdd::paint(SkCanvas* c, const Ctx& x) {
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

void QuickAdd::fill() {
  fList->set(fFind(fSearch->value()));
  const bool some = fList->count() > 0;
  fList->select(some ? 0 : -1);
  fNone->setHidden(some);
  fScroll->scrollTo(0);
  relayout();
}

void QuickAdd::setQuery(const std::string& words) {
  fSearch->setValue(words);
  fill();
}

void QuickAdd::step(int d) {
  const int n = (int)fList->count();
  if (!n) return;
  const int i = std::clamp(fList->selected() + d, 0, n - 1);
  fList->select(i);
  const SkRect r = fList->row(i);
  const float top = fList->frame().top() + r.top(), h = fScroll->bounds().height();
  if (i == 0) fScroll->scrollTo(0);
  else if (top < fScroll->offset()) fScroll->scrollTo(top);
  else if (top + r.height() > fScroll->offset() + h) fScroll->scrollTo(top + r.height() - h);
}

void QuickAdd::use(int row) {
  const BrowseItem* it = fList->at(row < 0 ? fList->selected() : row);
  if (!it || !it->def) return;
  const DeviceDef& d = *it->def;
  const std::string preset = it->kind == BrowseItem::Preset ? it->preset : "";
  // it is added first: the place it goes to is only held while the window is open
  if (auto pick = std::exchange(onPick, nullptr)) pick(d, preset);
  close();
}

bool QuickAdd::key(const KeyEvent& e) {
  if (e.key == Key::Escape) { close(); return true; }
  if (e.key == Key::Up || e.key == Key::Down) { step(e.key == Key::Up ? -1 : 1); return true; }
  if (e.key == Key::Enter) { use(-1); return true; }
  return false;
}

}  // namespace fn::dev
