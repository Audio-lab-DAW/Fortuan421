// Fortuan Native: the New project window and Song info, as in the web app (its #np and #pfInfo).
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>

#include <yoga/Yoga.h>

#include "clips/clips.h"
#include "core/ui/materials.h"
#include "core/safe_text.h"
#include "core/app_core.h"
#include "core/templates.h"
#include "core/ui/widgets.h"
#include "files/files.h"
#include "include/core/SkCanvas.h"
#include "core/ui/win_tab.h"
#include "include/core/SkRRect.h"

namespace fn {
using fm::Value;
using ui::Box;
using ui::Button;
using ui::Label;
using ui::NumberField;
using ui::TextField;
using ui::Toggle;
using ui::View;
namespace {

class Panel : public Box {
 public:
  Panel(float w, std::string name, std::function<void()> enter) : Box(Box::Panel2, 8, true), fName(std::move(name)), fEnter(std::move(enter)) {
    width(w).padding(14).gap(8);
    outset = 14;
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if (e.key == Key::Enter && !e.repeat) { auto f = fEnter; f(); return true; }
    return false;
  }
  std::string describe() const override { return fName; }

 private:
  std::string fName;
  std::function<void()> fEnter;
};

// a template to start from: name, one line about it, a blue edge while it is picked; double-click = create at once
class Card : public View {
 public:
  Card(const std::string& name, const std::string& about, std::function<void(int clicks)> pick) : fName(name), fPick(std::move(pick)) {
    padding(7, 10).gap(1);
    YGNodeStyleSetWidthPercent(node(), 49);
    add<Label>(name, 2, Label::Ink, 600)->lines(1);
    fAbout = add<Label>(about, 1, Label::Mut);
    fAbout->lines(2);
    fAbout->colorFn = [this](const ui::Theme& t) { return t.flat && on ? ui::withAlpha(t.onAccent, 0.85f) : t.mut; };
  }
  bool on = false;
  void setOn(bool o) { if (o != on) { on = o; invalidate(); fAbout->refresh(); } }
  std::function<void(SkPoint)> onMenu;
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    ui::Face f;
    f.on = on;
    f.hot = hovered();
    ui::Lit lit(this, c, x);
    if (f.on) lit.lamp(bounds(), x.th.onTop);
    lit.ready();
    lit.button(bounds(), f);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) { onMenu({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Down && e.button == 0) { fPick(e.clicks); return true; }
    return e.kind == PointerEvent::Up;
  }
  std::string describe() const override { return "card " + fName; }

 private:
  std::string fName;
  Label* fAbout;
  std::function<void(int)> fPick;
};

// the cover picture in Song info; a picture dropped on it is taken too
class Cover : public View {
 public:
  Cover() { width(132).height(132); add<Label>("No cover", 1, Label::Mut); alignItems(1).justify(1); }
  void set(sk_sp<SkImage> im) { fIm = std::move(im); children()[0]->setHidden((bool)fIm); invalidate(); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    if (!fIm) { ui::flatFace(c, x.th, bounds(), {}); return; }
    const float side = (float)std::min(fIm->width(), fIm->height());
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(bounds(), ui::cardCorner(8), ui::cardCorner(8)), true);
    c->drawImageRect(fIm, SkRect::MakeXYWH((fIm->width() - side) / 2, (fIm->height() - side) / 2, side, side), bounds(),
                     SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear), nullptr, SkCanvas::kStrict_SrcRectConstraint);
    c->restore();
  }
  std::string describe() const override { return "cover"; }

 private:
  sk_sp<SkImage> fIm;
};

View* field(View* to, const std::string& label, float w) {
  View* v = to->add<View>();
  v->gap(3).width(w);
  v->add<Label>(label, 1, Label::Mut)->lines(1);
  return v;
}
const char* const kColours[8] = {"Blue", "Green", "Yellow", "Red", "Orange", "Purple", "Light blue", "Pink"};  // the names of kPalette
const char* const kPalette[8] = {"#4c8dff", "#3ecf8e", "#f5c84c", "#ff6b6b", "#ff9a3c", "#b583ff", "#4cc9f0", "#ff7ac8"};
}  // namespace

void AppCore::openNewSong() {
  struct State {
    std::string key;
    int colour = 0;
    bool named = false;
    std::vector<std::pair<Card*, frame::Template>> cards;
    TextField* name = nullptr;
    NumberField *bpm = nullptr, *audio = nullptr, *inst = nullptr;
    Button* col = nullptr;
    Toggle* click = nullptr;
    Panel* box = nullptr;
  };
  auto st = std::make_shared<State>();
  auto create = [this, st] {
    tpl::NewSong n;
    n.key = st->key;
    n.name = st->name->value();
    n.bpm = std::round(st->bpm->value());
    n.audio = (int)std::lround(st->audio->value());
    n.inst = (int)std::lround(st->inst->value());
    n.colour = st->colour;
    if (fFrame->prefs.flag("midi.metronome") != st->click->on()) fFrame->cmds.run("transport.metronome");
    fUi.closeLayer(st->box);
    if (newSongFrom(n)) fUi.notify("New song opened in a new tab", 1);
  };
  auto box = std::make_unique<Panel>(620, "New project", create);
  Panel* b = st->box = box.get();
  ui::addFloatPill(b, "New project");
  b->add<Label>("Name", 1, Label::Mut);
  st->name = b->add<TextField>("Project " + std::to_string(tabCount() + 1), "Project name", 592);
  st->name->onEnter = [create](const std::string&) { create(); };

  auto pick = [st, create](const frame::Template& t, int clicks) {
    st->key = t.key;
    for (auto& [c, q] : st->cards) c->setOn(q.key == t.key);
    if (t.bpm > 0) st->bpm->setValue(t.bpm);
    if (t.key == "band" || t.key == "song") st->click->setOn(true);  // as in the web app
    bool own = true;  // a name you typed stays; the template's name replaces another template's
    for (auto& [c, q] : st->cards) if (q.name == st->name->value()) own = false;
    if (st->name->value().rfind("Project ", 0) == 0) own = false;
    if (!own && !t.key.empty()) st->name->setValue(t.name);
    st->audio->setEnabled(t.key.empty());
    st->inst->setEnabled(t.key.empty());
    if (clicks == 2) create();
  };
  auto grid = [b] { View* g = b->add<View>(); g->row().wrap().gap(6); return g; };
  auto card = [st, pick](View* to, frame::Template t) {
    Card* c = to->add<Card>(t.name, t.hint, [pick, t](int clicks) { pick(t, clicks); });
    st->cards.push_back({c, t});
    return c;
  };
  b->add<Label>("Start from", 1, Label::Mut);
  View* g = grid();
  card(g, {"", "Empty", "Just the tracks you ask for below.", 0})->on = true;
  for (auto& t : frame::builtinTemplates()) card(g, t);

  View* r = b->add<View>();
  r->row().gap(10);
  st->bpm = field(r, "Tempo", 110)->add<NumberField>(fArr->song() ? std::round(fArr->song()->bpm) : 120, 40, 240, "BPM", 0);
  st->bpm->step = 1;
  st->col = field(r, "First track", 110)->add<Button>("Blue", nullptr);
  st->col->onClick = [this, st] {
    std::vector<ui::MenuItem> m;
    for (int i = 0; i < 8; ++i) {
      ui::MenuItem it{kColours[i], [st, i] { st->colour = i; st->col->setText(kColours[i]); }};
      m.push_back(std::move(it));
    }
    const SkRect wr = st->col->winRect();
    ui::openMenu(fUi, std::move(m), {wr.left(), wr.bottom() + 2});
  };
  st->audio = field(r, "Audio tracks (Empty)", 140)->add<NumberField>(1, 0, 16, "", 0);
  st->inst = field(r, "Instrument tracks (Empty)", 160)->add<NumberField>(1, 0, 16, "", 0);
  st->audio->step = st->inst->step = 1;
  View* m = b->add<View>();
  m->row().alignItems(1).gap(8);
  st->click = m->add<Toggle>(fFrame->prefs.flag("midi.metronome"));
  m->add<Label>("Metronome on", 2, Label::Lab);

  View* h = b->add<View>();
  h->row().alignItems(1).gap(8);
  h->add<Label>("My templates", 1, Label::Mut);
  h->add<View>()->grow();
  h->add<Button>("＋ Save current project as a template", [this, b] { fUi.closeLayer(b); fFrame->cmds.run("project.saveTemplate"); });
  std::vector<frame::Template> own;
  if (fFrame->myTemplates) own = fFrame->myTemplates();
  if (own.empty()) {
    b->add<Label>("No templates yet. Set up tracks, instruments, effects and routing the way you like to start, then save them as a template.", 1, Label::Mut)->lines(2);
  } else {
    View* to = nullptr;
    if (own.size() > 4) {
      auto* sv = b->add<ui::ScrollView>();
      sv->height(104);
      to = sv->content()->add<View>();
      to->row().wrap().gap(6);
    } else to = grid();
    for (auto& t : own) {
      Card* c = card(to, t);
      c->onMenu = [this, b, t](SkPoint at) {
        ui::MenuItem del{"Delete template…", [this, b, t] { fUi.closeLayer(b); fFrame->removeTemplate(t.key); }};
        del.danger = true;
        ui::openMenu(fUi, {del}, at);
      };
    }
  }

  View* foot = b->add<View>();
  foot->row().alignItems(1).gap(8);
  foot->add<Label>("Opens in a new tab", 1, Label::Mut);
  foot->add<View>()->grow();
  foot->add<Button>("Cancel", [this, b] { fUi.closeLayer(b); });
  foot->add<Button>("Create", create)->setOn(true);
  fUi.openLayer(std::move(box), {0, 0}, true);
  st->name->focus();
}

bool AppCore::newSongFrom(const tpl::NewSong& n) {
  const std::string name = n.name.empty() ? "Untitled" : utf8::cut(n.name, 60);
  if (n.key.rfind(tpl::kMine, 0) == 0) {
    if (!newSong(n.key)) return false;
    song::Song* s = fArr->song();
    if (n.bpm > 0 && std::fabs(n.bpm - s->bpm) > 1e-6) { s->setBpm(n.bpm); fArr->edited(true); }
    s->name = name;
  } else {
    Value v = tpl::builtin(n.key, n.bpm);
    if (n.key.empty()) v = tpl::empty(n.bpm, n.audio, n.inst, [&](int i) { return std::string(kPalette[(n.colour + i) % 8]); });
    auto s = std::make_unique<song::Song>();
    if (!s->openValue(v, name) || !openInNewTab(std::move(s))) return false;
  }
  noteTab();
  showTabs();
  noteSession();
  return true;
}

std::string AppCore::takeCover(const std::string& path) {
  std::string bytes, err;
  song::Song* s = fArr->song();
  if (!s || !frame::readFile(path, &bytes)) { fUi.notify("The picture could not be read", 2); return ""; }
  if (!files::prepCover(bytes, err)) { fUi.notify(err, 2); return ""; }
  return s->keepCover(std::move(bytes));
}

void AppCore::openSongInfo() {
  song::Song* s = fArr->song();
  if (!s || s->empty()) return;
  const Value I = s->value().get("info");
  auto text = [&](const char* k) { Value v = I.get(k); return v.isStr() ? std::string(v.str()) : std::string(); };
  std::string tags;
  Value T = I.get("tags");
  for (size_t i = 0; i < T.size(); ++i) if (T.at(i).isStr()) tags += (tags.empty() ? "" : ", ") + std::string(T.at(i).str());
  struct F { const char* k; TextField* f; };
  auto fs = std::make_shared<std::vector<F>>();
  auto self = std::make_shared<Panel*>(nullptr);
  auto cover = std::make_shared<std::string>(text("coverId"));
  auto done = [this, fs, self, cover] {
    song::Song* s = fArr->song();
    if (s) {
      Value I = s->value().get("info");
      if (!I.isObj()) I = fm::emptyObj();
      const Value was = I;
      for (auto& [k, f] : *fs) {
        const std::string t = f->value();
        if (std::string(k) != "tags") { I = fm::objWith(I, fm::key(k), Value::str(t)); continue; }
        std::vector<Value> v;
        std::string one;
        for (char c : t + ",") {
          if (c != ',') { if (!one.empty() || c != ' ') one += c; continue; }
          while (!one.empty() && one.back() == ' ') one.pop_back();
          if (!one.empty() && v.size() < 24) v.push_back(Value::str(one));
          one.clear();
        }
        I = fm::objWith(I, fm::key(k), fm::makeArr(std::move(v)));
      }
      I = cover->empty() ? fm::objWithout(I, fm::key("coverId")) : fm::objWith(I, fm::key("coverId"), Value::str(*cover));
      if (fm::json::toText(I) != fm::json::toText(was)) { s->setSongKey("info", I); fArr->edited(false); }
    }
    fUi.closeLayer(*self);
  };
  auto box = std::make_unique<Panel>(460, "Song info", done);
  Panel* b = *self = box.get();
  ui::addFloatPill(b, "Song info");
  View* top = b->add<View>();
  top->row().gap(14);
  View* left = top->add<View>();
  left->gap(6).width(132);
  Cover* pic = left->add<Cover>();
  Button* choose = left->add<Button>("Choose a picture…", nullptr);
  Button* drop = left->add<Button>("Remove", nullptr);
  auto show = [this, cover, pic, drop] {
    song::Song* s = fArr->song();
    const std::string bytes = s ? s->cover(*cover) : "";
    pic->set(bytes.empty() ? nullptr : files::decodePicture(bytes));
    drop->setHidden(cover->empty());
  };
  show();
  std::weak_ptr<std::string> open = cover;  // the window may be closed before the file dialog answers
  choose->onClick = [this, open, show, b] {
    fHost.openFileDialog([this, open, show, b](std::vector<std::string> paths) {
      auto id = open.lock();
      const auto layers = fUi.layers();
      if (!id || paths.empty() || std::find(layers.begin(), layers.end(), (View*)b) == layers.end()) return;
      const std::string next = takeCover(paths[0]);
      if (next.empty()) return;
      *id = next;
      show();
    });
  };
  drop->onClick = [cover, show] { cover->clear(); show(); };
  View* right = top->add<View>();
  right->gap(8).width(286);
  auto row = [&](const char* k, const char* label, const std::string& v, const std::string& hint) {
    const std::string key = k;
    const bool wide = key == "tags" || key == "notes";
    View* to = wide ? (View*)b : right;
    to->add<Label>(label, 1, Label::Mut);
    TextField* f = to->add<TextField>(v, hint, wide ? 432 : 286);
    f->onEnter = [done](const std::string&) { done(); };
    fs->push_back({k, f});
  };
  row("title", "Title", text("title"), s->name);
  row("artist", "Artist", text("artist"), "Who made it");
  row("album", "Album", text("album"), "Album name");
  row("key", "Key", text("key"), "for example F# minor");
  row("tags", "Tags", tags, "techno, demo, v2 (commas between them)");
  row("notes", "Notes", text("notes"), "Anything to remember");
  double end = 0;
  for (auto& t : s->tracks) for (auto& c : t.clips) end = std::max(end, c.start + c.len);
  const int sec = (int)std::lround(s->tempo.secOf(end));
  char line[160];
  std::snprintf(line, sizeof line, "%d:%02d long · %d BPM · %d tracks%s", sec / 60, sec % 60, (int)std::lround(s->bpm), (int)s->tracks.size(),
                s->path.empty() ? " · not saved to a file yet" : "");
  b->add<Label>(line, 1, Label::Mut);
  b->add<Label>("The picture in Finder and Explorer updates when you save.", 1, Label::Mut);
  View* foot = b->add<View>();
  foot->row().gap(8).justify(2);
  foot->add<Button>("Cancel", [this, b] { fUi.closeLayer(b); });
  foot->add<Button>("Done", done)->setOn(true);
  fUi.openLayer(std::move(box), {0, 0}, true);
  fs->front().f->focus();
}

}  // namespace fn
