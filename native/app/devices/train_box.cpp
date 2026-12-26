// Fortuan Native: the Train page of Cortex (train_box.h).
#include "devices/train_box.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using ui::flatPage;

using ui::Button;
using ui::cornered;
using ui::Label;
using ui::View;

namespace {
constexpr float kLeft = 224, kRight = 236;
SkRect menuAt(const View* v) { return v->winRect(); }
}  // namespace

class TrainBox::Bar : public View {
 public:
  Bar() { height(6).alignSelf(3); }
  void set(float v) {
    if (std::fabs(v - fV) < .002f) return;
    fV = v;
    invalidate();
  }
  float value() const { return fV; }
  void paint(SkCanvas* c, const ui::Ctx&) override {
    const SkRect r = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(flatPage(0xff0a0b0e));
    c->drawRRect(cornered(r, 3), p);
    if (fV <= 0) return;
    p.setColor(0xffff7ab6);  // Cortex's colour
    c->drawRRect(cornered(SkRect::MakeWH(std::max(6.f, r.width() * fV), r.height()), 3), p);
  }
  std::string describe() const override { return "training progress"; }

 private:
  float fV = 0;
};

TrainBox::TrainBox(Host h) : fHost(std::move(h)) {
  row().gap(12).alignItems(0);
  View* left = add<View>();
  left->gap(4).width(kLeft).shrink(0);
  left->add<Label>("Recordings of one sound", 1, Label::Mut, 600);
  fList = left->add<ui::ScrollView>();
  fList->height(98).alignSelf(3);
  fAdd = left->add<Button>("Add recordings\xE2\x80\xA6", [this] { addMenu(); })->drop();
  fAdd->tip = "Choose audio files or recordings of this song. You can also drop files here. One instrument or voice, one note at a time, 5 to 15 minutes in all";

  View* right = add<View>();
  right->gap(5).width(kRight).shrink(0);
  right->add<Label>("New model", 1, Label::Mut, 600);
  View* top = right->add<View>();
  top->row().gap(4).alignItems(1);
  fName = top->add<ui::TextField>("", "Model name", 152);
  fName->onChange = [this](const std::string& t) { ask(TrainAsk::Name, t); };
  fMinutes = top->add<Button>("10 min", [this] {
    std::vector<ui::MenuItem> items;
    const TrainLive* v = fHost.live ? fHost.live() : nullptr;
    for (int m : trainMinutes()) {
      ui::MenuItem i{std::to_string(m) + " minutes", [this, m] { ask(TrainAsk::Minutes, std::to_string(m)); }};
      i.check = true;
      i.checked = v && v->minutes == m;
      items.push_back(std::move(i));
    }
    const SkRect r = menuAt(fMinutes);
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  })->drop();
  fMinutes->tip = "How long it trains. Longer sounds closer to the recordings. The time the song plays does not count";
  fMinutes->shrink(0);
  fLike = right->add<Button>("Most like: A voice", [this] {
    std::vector<ui::MenuItem> items;
    const TrainLive* v = fHost.live ? fHost.live() : nullptr;
    for (auto& [id, text] : trainLikes()) {
      ui::MenuItem i{text, [this, id = id] { ask(TrainAsk::Like, id); }};
      i.check = true;
      i.checked = v && v->like == id;
      items.push_back(std::move(i));
    }
    const SkRect r = menuAt(fLike);
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  })->drop();
  fLike->tip = "The starter sound closest to your recordings: the training starts from it";
  View* buttons = right->add<View>();
  buttons->row().gap(4);
  fGo = buttons->add<Button>("Train", [this] {
    const TrainLive* v = fHost.live ? fHost.live() : nullptr;
    ask(v && v->busy ? TrainAsk::Stop : TrainAsk::Start);
  });
  fHear = buttons->add<Button>("Listen now", [this] { ask(TrainAsk::Hear); });
  fHear->tip = "Play the newest version on this Cortex while it goes on training";
  fBar = right->add<Bar>();
  fLine = right->add<Label>("", 0, Label::Mut);
  fLine->lines(3).height(42).alignSelf(3);
  fill();
  sync();
}

float TrainBox::part() const { return fBar->value(); }

void TrainBox::addMenu() {
  std::vector<std::pair<std::string, std::string>> own;
  if (fHost.song) own = fHost.song();
  if (own.empty() || !window()) { ask(TrainAsk::AddFiles); return; }
  std::vector<ui::MenuItem> items;
  items.push_back({"Choose files\xE2\x80\xA6", [this] { ask(TrainAsk::AddFiles); }});
  ui::MenuItem head{"Recordings of this song"};
  head.head = true;
  items.push_back(std::move(head));
  for (auto& [id, text] : own) items.push_back({text, [this, id = id] { ask(TrainAsk::AddSong, id); }});
  const SkRect r = menuAt(fAdd);
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

// the list of recordings anew; never inside a click on one of its own buttons (sync() leaves it to the next frame)
void TrainBox::fill() {
  const TrainLive* v = fHost.live ? fHost.live() : nullptr;
  static const TrainLive none;
  if (!v) v = &none;
  View* c = fList->content();
  c->clearChildren();
  c->gap(2);
  fRows = (int)v->takes.size();
  for (size_t i = 0; i < v->takes.size(); ++i) {
    View* r = c->add<View>();
    r->row().gap(4).alignItems(1).height(26);
    auto* n = r->add<Label>(v->takes[i].name, 1, Label::Ink);
    n->oneLine();
    n->grow(1).shrink(1).minWidth(0);
    r->tip = v->takes[i].tip;
    if (v->busy) continue;
    auto* x = r->add<Button>("\xE2\x9C\x95", [this, i] { ask(TrainAsk::Remove, std::to_string(i)); });
    x->tip = "Leave this recording out";
    x->shrink(0);
  }
  if (v->takes.empty()) {
    auto* l = c->add<Label>("One instrument or one voice, one note at a time, 5 to 15 minutes in all. Drop audio files here or add them below.", 1, Label::Dis);
    l->width(kLeft - 12);
  }
  relayout();
}

void TrainBox::wake(double) { fill(); }

void TrainBox::sync() {
  const TrainLive* v = fHost.live ? fHost.live() : nullptr;
  static const TrainLive none;
  if (!v) v = &none;
  std::string takes = v->busy ? "b" : "i";
  for (auto& t : v->takes) takes += "|" + t.tip + "/" + t.name;
  if (takes != fTakes) {
    fTakes = std::move(takes);
    if (window()) wakeAt(now());
    else fill();
  }
  if (fName->value() != v->name) fName->setValue(v->name);
  auto text = [](Button* b, const std::string& t) { if (b->label()->text() != t) b->setText(t); };
  text(fMinutes, std::to_string(v->minutes) + " min");
  for (auto& [id, t] : trainLikes()) if (id == v->like) text(fLike, "Most like: " + t);
  text(fGo, v->busy ? "Stop" : "Train");
  fGo->tip = v->busy ? "End the training now. The model it has made so far is kept" : "Make the model. It trains in the background and pauses while the song plays";
  fGo->setOn(v->busy);
  fGo->setEnabled(!v->ending);
  fHear->setEnabled(v->canHear);
  for (View* w : {(View*)fAdd, (View*)fMinutes, (View*)fLike, (View*)fName}) w->setEnabled(!v->busy);
  fBar->set(v->busy ? std::clamp(v->part, 0.f, 1.f) : 0);
  if (fLine->text() != v->line) fLine->setText(v->line);
  if (v->bad) fLine->setColor(0xffff7a70);
  else fLine->setRole(Label::Mut);
}

}  // namespace fn::dev
