// Fortuan Native: Settings > Shortcuts > Macro devices (frame/settings_decks.h). Nothing here moves by itself: the picture is drawn
// again when a device comes or goes, turns its page, or what stands on its keys changed.
#include "frame/settings_decks.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "arrange/mouse_tools.h"
#include "decks/draw.h"
#include "frame/keyboard_pic.h"
#include "frame/pick_list.h"
#include "frame/settings_look.h"
#include "frame/settings_mouse.h"
#include "include/core/SkImage.h"
#include "include/core/SkSurface.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
using decks::Decks;
using decks::Face;
using decks::Part;
using decks::Slot;
using Item = ui::MenuItem;

namespace {
constexpr const char* kUsual = "sd-mk2";
constexpr const char* kPad = "pad";
constexpr float kMostW = 660, kMostH = 380;

bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
SkPaint ring(SkColor col, float w) {
  SkPaint p = fillP(col);
  p.setStroke(true);
  p.setStrokeWidth(w);
  return p;
}

struct Shelf { const char* name; std::vector<const char*> ids; };
const std::vector<Shelf>& shelves() {  // what people put on such a device; everything else is behind "Every command"
  static const std::vector<Shelf> v = {
      {"Playing", {"transport.play", "transport.record", "transport.stop", "transport.loop", "transport.metronome", "transport.home", "transport.barBack", "transport.barForward", "transport.prevMark", "transport.nextMark", "transport.tapTempo"}},
      {"Editing", {"edit.undo", "edit.redo", "edit.copy", "edit.cut", "edit.paste", "edit.delete", "clip.duplicate", "clip.split", "clip.glue", "clip.gainUp", "clip.gainDown", "clip.semiUp", "clip.semiDown"}},
      {"Showing", {"view.mixer", "view.noteEditor", "view.devices", "view.browser", "view.automation", "view.zoomAll", "view.zoomSel", "view.follow", "view.focus", "view.fullScreen"}},
      {"Selected track", {"track.mute", "track.solo", "rec.arm", "track.selPrev", "track.selNext", "track.duplicate", "track.newAudio", "track.newInstrument"}},
      {"Song", {"project.save", "project.export"}}};
  return v;
}

class DeckPage;

// the device, with what is on it
class DeckView : public View {
 public:
  explicit DeckView(DeckPage& p) : fPage(p) { setMeasured(); }
  void hot(int c) { if (c != fHot) { fHot = c; invalidate(); } }
  void held(int c, bool on) { if (on) fHeld = c; else if (fHeld == c) fHeld = -1; invalidate(); }
  int at(SkPoint p) const;
  SkRect boxOf(int control) const;
  std::string describe() const override;
  bool sideButtons() const override { return true; }
  bool canFocus() const override { return true; }
  bool keyIsButton(Key k, uint32_t, SkPoint) const override;
  SkSize measure(float maxW, bool, float, bool) override { fFor = maxW; return {maxW, scale(maxW) * high() + 26}; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;

 private:
  float high() const;
  float scale(float w) const;
  SkPoint origin() const;
  DeckPage& fPage;
  float fFor = 0;
  int fHot = -1, fDown = -1, fHeld = -1;
  SkPoint fFrom{0, 0};
  bool fDrag = false;
  sk_sp<SkImage> fArt;  // the device alone, drawn once at this size
  std::string fArtKey;
};

// what can be dragged onto it: the tools, the usual commands, and what a dial turns
class DeckTray : public View {
 public:
  explicit DeckTray(DeckPage& p) : fPage(p) { setMeasured(); }
  std::string describe() const override { return "Things to drag"; }
  SkRect boxOf(const std::string& id) { place(bounds().width()); for (auto& c : fChips) if (c.id == id) return c.r; return SkRect::MakeEmpty(); }
  SkSize measure(float maxW, bool, float, bool) override { return {maxW, place(maxW)}; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered()) hot(-1); }

 private:
  struct Chip { std::string id; Face face; SkRect r; };
  float place(float w);
  int at(SkPoint p) { for (size_t i = 0; i < fChips.size(); ++i) if (fChips[i].r.contains(p.x(), p.y())) return (int)i; return -1; }
  void hot(int i) { if (i != fHot) { fHot = i; invalidate(); } }
  DeckPage& fPage;
  std::vector<Chip> fChips;
  float fDials = 0;  // where the words "For the dials" stand, 0 = nowhere
  int fHot = -1, fDown = -1;
  SkPoint fFrom{0, 0};
  bool fDrag = false;
};

class DeckPage : public View {
 public:
  explicit DeckPage(Prefs& p) : fP(p) {
    gap(12);
    fObs = p.observe([this](const std::string& id) { if (id == "deck.show" || id == "deck.on" || id == "deck.pad") again(); else if (starts(id, "deck.map.")) moved(); });
    if (Decks* d = decks::decksOf()) {
      d->onChanged = [this] { moved(); };
      d->capture = [this](const decks::Model& m, const decks::Event& e) { return pressed(m, e); };
    }
  }
  ~DeckPage() override {
    fP.unobserve(fObs);
    if (Decks* d = decks::decksOf()) d->onChanged = nullptr, d->capture = nullptr;
  }
  std::string describe() const override { return "Macro devices…: the page"; }
  void wake(double) override {
    if (std::exchange(fAgain, false)) build();
    else if (std::exchange(fMoved, false)) {
      if (seen() != fSeen) { build(); return; }
      if (const Decks::Device* d = here(); d && d->page != fSlotPage) toPage(d->page, false);
      if (fPic) fPic->invalidate();
    }
  }

  // ---- what the picture asks
  const decks::Model& model() const { return *fModel; }
  bool padTypes() const { return fModel->talk == decks::Talk::Typing; }
  bool finding() const { return fFind; }
  int page() const { return fSlotPage; }
  std::string at(int control, bool press = false) const {
    if (!padTypes()) return decks::decksOf() ? layout().at(fSlotPage, control, press) : "";
    if (control >= (int)fKeys.size()) return "";
    if (const MouseTool* t = heldOn(fKeys[(size_t)control])) return std::string("tool:") + toolInfo(t->tool).id;
    const CommandDef* c = commandOn(fKeys[(size_t)control]);
    return c ? "cmd:" + c->id : "";
  }
  Face face(int control) const {
    Decks* d = decks::decksOf();
    if (!d) return {};
    return padTypes() ? d->actions().face(at(control)) : d->faceOf(*fModel, layout(), fSlotPage, control);
  }
  std::string words(int control) const {  // "Dial 2: Zoom in and out, pressed: See all"
    Decks* d = decks::decksOf();
    const decks::Control& c = fModel->controls[(size_t)control];
    if (!d) return c.name;
    const std::string a = d->actions().name(at(control)), b = c.part == Part::Dial && c.presses ? d->actions().name(at(control, true)) : "";
    if (c.part == Part::Dial || c.part == Part::Ring) return c.name + ". Turning it: " + (a.empty() ? "nothing yet" : a) + (b.empty() ? "" : ". Pressing it: " + b);
    return c.name + ": " + (a.empty() ? "nothing yet" : a);
  }

  // ---- what it tells
  void clicked(int control, SkRect r) { openMenu(*window(), itemsFor(control), {r.left(), r.bottom() + 2}, this); }
  void typed(Key k, uint32_t mods) {  // a key of a pad that types, over the picture
    const auto it = std::find(fKeys.begin(), fKeys.end(), std::pair(k, mods));
    if (fFind) {
      if (it == fKeys.end()) fKeys.push_back({k, mods});
      fTyping = decks::typingPad(std::max(1, (int)fKeys.size()));
      if (fPic) { fPic->relayout(); fPic->invalidate(); }
      tell();
      return;
    }
    if (it == fKeys.end()) { say(Registry::shortcutText(k, mods) + " is not one of its keys yet. “Find it again” asks for them all"); return; }
    const int c = (int)(it - fKeys.begin());
    fPic->hot(c);
    clicked(c, rectOf(c));
  }
  void say(const std::string& s) { fSay = s; tell(); }

  // ---- dragging
  void dragTo(const std::string& id, SkPoint win, int from) {
    fDragId = id;
    fDragFrom = from;
    fDragAt = toLocal(win);
    const int c = dropAt(win);
    fPic->hot(c);
    say(c >= 0 ? "Let go: " + fModel->controls[(size_t)c].name + " gets it" : from >= 0 ? "Let go here to take it away" : starts(id, "turn:") ? "Drop it on a dial" : "Drop it on a key");
    invalidate();
  }
  void drop(SkPoint win) {
    const std::string id = std::exchange(fDragId, "");
    if (id.empty()) return;
    invalidate();
    const int c = dropAt(win, id), from = fDragFrom;
    fPic->hot(-1);
    fSay.clear();
    if (from >= 0 && c != from) {  // two change places; let go beside everything it is gone
      const std::string was = c >= 0 ? at(c) : "";
      give(from, false, was);
    }
    if (c >= 0 && c != from) give(c, false, id);
    tell();
  }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    if (fDragId.empty() || !decks::decksOf()) return;
    const Face f = decks::decksOf()->actions().face(fDragId);
    const SkRect r = SkRect::MakeXYWH(std::round(fDragAt.x() + 8), std::round(fDragAt.y() - 12), 34 + textW(x, f.text, 11.5f), 24);
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(x.th.accentFill));
    if (f.icon) f.icon(c, SkRect::MakeXYWH(r.left() + 7, r.centerY() - 7, 14, 14), x.th.onAccent);
    textAt(c, x, f.text, r.left() + 26, r.centerY() + 4, 11.5f, x.th.onAccent);
  }
  void build();

 private:
  decks::Layout layout() const { return decks::decksOf()->layout(*fModel); }
  const Decks::Device* here() const {  // the connected one that is shown
    Decks* d = decks::decksOf();
    if (d) for (auto& k : d->devices()) if (k->model == fModel) return k.get();
    return nullptr;
  }
  std::string seen() const {
    std::string s;
    if (Decks* d = decks::decksOf()) for (auto& k : d->devices()) s += k->model->id + std::to_string((int)k->state) + ";";
    return s;
  }
  // the mouse tool that is held with this key: it comes before the key's command
  static const MouseTool* heldOn(const std::pair<Key, uint32_t>& k) {
    ArrangeScreen* A = k.second ? nullptr : mouseToolsOf();
    const int i = A ? A->holdAt(k.first) : -1;
    return i < 0 ? nullptr : &A->moreTools()[(size_t)i];
  }
  static const CommandDef* commandOn(const std::pair<Key, uint32_t>& k) {
    Registry* r = mouseKeysOf();
    if (!r) return nullptr;
    const CommandDef* c = r->keyed("arrange", k.first, k.second);
    return c ? c : r->keyed("", k.first, k.second);
  }
  SkRect rectOf(int control) const {
    SkRect r = fPic->boxOf(control);
    r.offset(fPic->winRect().left(), fPic->winRect().top());
    return r;
  }
  bool turns(int control) const { const Part p = fModel->controls[(size_t)control].part; return p == Part::Dial || p == Part::Ring; }

  void give(int control, bool press, const std::string& id) {
    Decks* d = decks::decksOf();
    if (!d) return;
    if (!padTypes()) {
      if (!press && turns(control) != starts(id, "turn:") && !id.empty()) return;
      d->put(*fModel, {fSlotPage, control, press}, id);
    } else if (Registry* r = mouseKeysOf(); r && r->ownKey && control < (int)fKeys.size()) {
      const CommandDef* was = commandOn(fKeys[(size_t)control]);
      if (id.empty() && heldOn(fKeys[(size_t)control])) {  // the tool goes, the key's own command is back
        std::vector<MouseTool> tools = mouseToolsOf()->moreTools();
        std::erase_if(tools, [&](const MouseTool& m) { return m.on == holdOf(fKeys[(size_t)control].first); });
        mouseToolsOf()->setMoreTools(std::move(tools));
      } else if (id.empty()) { if (was) say(r->ownKey(was->id, Key::Unknown, 0)); }
      else {
        std::string cmd = id.substr(id.find(':') + 1);
        if (starts(id, "tool:")) cmd = cmd == "marquee" ? "tool.range" : "tool." + cmd;
        say(r->ownKey(cmd, fKeys[(size_t)control].first, fKeys[(size_t)control].second));
      }
    }
    if (fPic) fPic->invalidate();
    tell();
  }

  // a key or a dial of the real one: its menu opens where it is in the picture
  bool pressed(const decks::Model& m, const decks::Event& e) {
    using E = decks::Event;
    if (&m != fModel || !fPic || !window()) return false;
    if (e.what == E::Swipe) return false;  // it goes to its next page, and the picture with it
    int c = e.control;
    if (c < 0) return true;
    if (e.what == E::Tap && (c = m.controls[(size_t)c].dial) < 0) return false;
    if (e.what == E::Up) { fPic->held(c, false); return true; }
    if (e.what == E::Down) fPic->held(c, true);
    if (e.what == E::Turn || e.what == E::Ring) {  // one menu for a whole turn
      if (fTurned == c && View::alive(fMenu)) return true;
      fTurned = c;
    } else fTurned = -1;
    fPic->hot(c);
    const SkRect r = rectOf(c);
    fMenu = openMenu(*window(), itemsFor(c), {r.left(), r.bottom() + 2}, this);
    return true;
  }

  // ---- the menus
  Item choice(const std::string& id, int control, bool press) {
    decks::Actions& a = decks::decksOf()->actions();
    const Face f = a.face(id);
    Item m;
    m.label = a.name(id);
    m.tip = a.what(id);
    if (f.icon) m.icon = [i = f.icon](SkCanvas* c, SkPoint p, SkColor col) { i(c, SkRect::MakeXYWH(p.x() - 7.5f, p.y() - 7.5f, 15, 15), col); };
    m.check = true;
    m.checked = at(control, press) == id || (padTypes() && starts(id, "tool:") && at(control) == "cmd:" + std::string(id == "tool:marquee" ? "tool.range" : "tool." + id.substr(5)));
    if (ArrangeScreen* A = mouseToolsOf())
      for (auto t : moreToolChoices()) if (id == std::string("tool:") + toolInfo(t).id) A->placeChips(m, t);
    m.run = [this, control, press, id] { give(control, press, id); };
    return m;
  }
  static bool anyOn(const std::vector<Item>& v) { return std::any_of(v.begin(), v.end(), [](const Item& m) { return m.checked || anyOn(m.kids); }); }
  static Item folder(const std::string& name, std::vector<Item> kids) {
    Item m;
    m.label = name;
    m.check = true;
    m.checked = anyOn(kids);
    m.kids = std::move(kids);
    return m;
  }
  std::vector<Item> keyItems(int control, bool press) {
    std::vector<Item> v, k;
    Registry* r = mouseKeysOf();
    for (auto t : moreToolChoices()) k.push_back(choice(std::string("tool:") + toolInfo(t).id, control, press));
    v.push_back(folder("Tools", std::move(k)));
    for (const Shelf& s : shelves()) {
      k.clear();
      for (const char* id : s.ids) if (r && r->find(id)) k.push_back(choice(std::string("cmd:") + id, control, press));
      v.push_back(folder(s.name, std::move(k)));
    }
    if (!padTypes()) {
      k.clear();
      for (auto& [what, name] : {std::pair("select", "Select"), std::pair("mute", "Mute"), std::pair("solo", "Solo"), std::pair("arm", "Arm")}) {
        std::vector<Item> rows;
        for (int i = 1; i <= 16; ++i) rows.push_back(choice(std::string("track:") + what + ":" + std::to_string(i), control, press));
        k.push_back(folder(name, std::move(rows)));
      }
      v.push_back(folder("One of the tracks", std::move(k)));
      k.clear();
      k.push_back(choice("page:+", control, press));
      k.push_back(choice("page:-", control, press));
      for (int i = 1; i <= layout().pages; ++i) k.push_back(choice("page:" + std::to_string(i), control, press));
      v.push_back(folder("Pages of keys", std::move(k)));
    }
    v.push_back({"Every command…", [this, control, press] { everything(control, press); }});
    return v;
  }
  std::vector<Item> itemsFor(int control) {
    const decks::Control& c = fModel->controls[(size_t)control];
    std::vector<Item> v;
    if (!decks::decksOf()) return v;
    decks::Actions& a = decks::decksOf()->actions();
    Item h;
    h.label = c.name;
    h.head = true;
    const std::string now = at(control);
    h.sub = now.empty() ? "Nothing on it yet" : (turns(control) ? "Turning it: " : "Now: ") + a.name(now);
    v.push_back(std::move(h));
    if (turns(control)) {
      std::string head;
      std::vector<Item> k;
      for (auto& t : decks::Actions::turns()) {
        if (t.head != head && !k.empty()) v.push_back(folder(head, std::exchange(k, {})));
        head = t.head;
        k.push_back(choice(t.id, control, false));
      }
      v.push_back(folder(head, std::move(k)));
      if (c.presses && c.part == Part::Dial) {
        v.push_back({"-", {}});
        std::vector<Item> p = keyItems(control, true);
        p.insert(p.begin(), choice("reset", control, true));
        p.push_back({"Nothing", [this, control] { give(control, true, ""); }});
        Item m = folder("Pressing it", std::move(p));
        m.value = at(control, true).empty() ? "" : a.face(at(control, true)).text;
        m.check = false;
        v.push_back(std::move(m));
      }
    } else for (Item& m : keyItems(control, false)) v.push_back(std::move(m));
    if (!now.empty()) {
      v.push_back({"-", {}});
      v.push_back({"Take it away", [this, control] { give(control, false, ""); }});
    }
    return v;
  }
  // the whole list, with a search
  void everything(int control, bool press) {
    Registry* r = mouseKeysOf();
    if (!r) return;
    std::vector<PickRow> v;
    std::vector<const CommandDef*> all;
    for (const CommandDef& c : r->all()) if (c.palette && !c.title.empty() && c.id != "deck.page") all.push_back(&c);
    std::stable_sort(all.begin(), all.end(), [](auto* a, auto* b) { return a->group < b->group; });
    for (const CommandDef* c : all) {
      const std::string id = "cmd:" + c->id;
      PickRow k;
      k.label = c->title;
      k.head = c->group;
      k.checked = at(control, press) == id;
      k.picture = [i = decks::decksOf()->actions().face(id).icon](SkCanvas* cv, const SkRect& at, const Ctx& x) {
        if (i) i(cv, SkRect::MakeXYWH(at.centerX() - 8, at.centerY() - 8, 16, 16), x.th.lab);
      };
      k.run = [this, control, press, id] { give(control, press, id); };
      v.push_back(std::move(k));
    }
    const SkRect at = rectOf(control);
    openPickList(*window(), fModel->controls[(size_t)control].name, "Search " + std::to_string(all.size()) + " commands", std::move(v), {at.left(), at.bottom() + 2}, this);
  }
  // every device, behind the "⋯": the connected one is found by itself
  void openModels(SkPoint at) {
    std::vector<PickRow> v;
    auto drawn = std::make_shared<std::map<const decks::Model*, sk_sp<SkImage>>>();
    auto choose = [this](const std::string& id) { return [this, id] { fFind = false; fP.set("deck.show", Json(id)); again(); }; };
    if (decks::decksOf() && !decks::decksOf()->devices().empty()) {
      PickRow own;
      own.label = "The one that is connected";
      own.checked = fP.text("deck.show").empty();
      own.run = choose("");
      v.push_back(std::move(own));
    }
    PickRow ask;
    ask.label = fKeys.empty() ? "Another pad: find it by pressing its keys…" : "My macro pad";
    ask.checked = padTypes();
    ask.run = [this] { if (readPad(fP.text("deck.pad")).empty()) find(true); else { fP.set("deck.show", Json(kPad)); again(); } };
    v.push_back(std::move(ask));
    for (const decks::Model& m : decks::models()) {
      PickRow k;
      k.label = m.name;
      k.sub = m.brand;
      k.head = m.brand;
      k.checked = fModel == &m;
      k.run = choose(m.id);
      k.picture = [drawn, m = &m](SkCanvas* c, const SkRect& r, const Ctx& x) {
        sk_sp<SkImage>& i = (*drawn)[m];
        const float px = std::max(1.f, c->getTotalMatrix().getScaleX());
        if (!i)
          if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(r.width() * px), (int)std::ceil(r.height() * px)))) {
            const float f = std::min((r.width() - 4) / m->w, (r.height() - 4) / m->h);
            s->getCanvas()->scale(px, px);
            s->getCanvas()->translate((r.width() - m->w * f) / 2, (r.height() - m->h * f) / 2);
            s->getCanvas()->scale(f, f);
            decks::drawBody(s->getCanvas(), *m, x.th.light);
            i = s->makeImageSnapshot();
          }
        if (i) c->drawImageRect(i, r, SkSamplingOptions(SkFilterMode::kLinear));
      };
      v.push_back(std::move(k));
    }
    openPickList(*window(), "Your macro device", "Search " + std::to_string(decks::models().size()) + " devices", std::move(v), at, this);
  }

  // ---- a pad that types keys: each one is pressed once
  void find(bool on) {
    fFind = on;
    if (on) fKeys.clear();
    again();
  }
  void found() {
    fFind = false;
    std::string s;
    for (auto& [k, m] : fKeys) s += (s.empty() ? "" : ";") + std::to_string((int)k) + "." + std::to_string(m);
    fP.set("deck.pad", Json(s));
    fP.set("deck.show", Json(s.empty() ? "" : kPad));
    again();
  }

  void toPage(int p, bool device) {
    fSlotPage = p;
    if (fPages) fPages->setValue(std::to_string(p));
    if (device && decks::decksOf()) decks::decksOf()->showPage(*fModel, p);
    if (fPic) fPic->invalidate();
    tell();
  }
  void morePages(int by) {
    Decks* d = decks::decksOf();
    decks::Layout l = layout();
    if (by > 0) {  // the new one keeps what turns the pages, or nobody gets away from it
      const int n = l.pages++;
      for (auto& [k, id] : std::map(l.on)) if (k.page == n - 1 && starts(id, "page:")) l.on[{n, k.control, k.press}] = id;
      fSlotPage = n;
    } else {
      std::map<Slot, std::string> to;
      for (auto& [k, id] : l.on) if (k.page != fSlotPage) to[{k.page - (k.page > fSlotPage), k.control, k.press}] = id;
      l.on = std::move(to);
      --l.pages;
      fSlotPage = std::max(0, fSlotPage - 1);
    }
    d->keep(*fModel, l);
    d->showPage(*fModel, fSlotPage);
    again();
  }

  int dropAt(SkPoint win, const std::string& id = {}) const {
    const int c = fPic ? fPic->at(fPic->toLocal(win)) : -1;
    const std::string& what = id.empty() ? fDragId : id;
    return c >= 0 && turns(c) == starts(what, "turn:") ? c : -1;
  }
  void tell() {
    if (!fLine) return;
    std::string s = fSay;
    if (fFind) {
      const size_t n = fKeys.size();
      s = !n ? "Keep the pointer over the picture and press every key of your pad once, in the order they lie: from the left to the right, row by row"
             : (n == 1 ? std::string("1 key") : std::to_string(n) + " keys") + " so far. Press the next one, or choose “That's all of them”";
    } else if (s.empty()) {
      const std::string what = std::any_of(fModel->controls.begin(), fModel->controls.end(), [](auto& c) { return c.part == Part::Dial; }) ? "Press a key or turn a dial" : "Press a key";
      s = here() && here()->link ? what + " of your device, or click it here, and choose what it does. Or drag something onto it from below"
          : padTypes()             ? "Press a key of your pad with the pointer over the picture, or click it here, and choose what it does"
                                 : "Click a key, and choose what it does. Or drag something onto it from below";
    }
    fLine->setText(s);
    fLine->setRole(fFind ? Label::Accent : Label::Lab);
  }
  void moved() {
    fMoved = true;
    if (window()) wakeAt(window()->now());
  }
  void again() {
    fAgain = true;
    if (window()) wakeAt(window()->now());
  }

  Prefs& fP;
  const decks::Model* fModel = nullptr;
  decks::Model fTyping;                            // the pad that types, as large as it is
  std::vector<std::pair<Key, uint32_t>> fKeys;     // what its keys send
  int fSlotPage = 0, fTurned = -1, fObs = 0;
  std::string fShown, fSeen, fSay, fDragId;
  int fDragFrom = -1;
  SkPoint fDragAt{0, 0};
  bool fFind = false, fAgain = false, fMoved = false;
  DeckView* fPic = nullptr;
  Label* fLine = nullptr;
  SegRow* fPages = nullptr;
  View* fMenu = nullptr;
};

// ============================================================================================ the page
void DeckPage::build() {
  if (!window()) return;
  Decks* D = decks::decksOf();
  fPic = nullptr;
  fLine = nullptr;
  fPages = nullptr;
  fSay.clear();
  clearChildren();
  if (!fFind) fKeys = readPad(fP.text("deck.pad"));
  fSeen = seen();

  // which one: the chosen picture, else the first connected, else a usual one to look at
  const std::string show = fP.text("deck.show");
  const Decks::Device* dev = nullptr;
  if (D) for (auto& k : D->devices()) if (!dev || k->model->id == show) dev = k.get();
  if (fFind || (show == kPad && !fKeys.empty())) {
    fTyping = decks::typingPad(std::max(1, (int)fKeys.size()));
    fModel = &fTyping;
    dev = nullptr;
  } else if (const decks::Model* m = decks::model(show)) {
    fModel = m;
    if (dev && dev->model != m) dev = nullptr;
  } else fModel = dev ? dev->model : decks::model(kUsual);
  if (fShown != fModel->id) fSlotPage = 0;
  fShown = fModel->id;
  if (dev) fSlotPage = dev->page;
  const int pages = D && !padTypes() ? layout().pages : 1;
  fSlotPage = std::clamp(fSlotPage, 0, pages - 1);

  Card* c = add<Card>();
  c->padding(12, 12).gap(8);
  View* h = c->add<View>();
  h->row().gap(8);
  YGNodeStyleSetAlignItems(h->node(), YGAlignCenter);
  h->add<Label>(padTypes() || dev ? "Your macro device" : "Macro devices", 2, Label::Ink, 600)->shrink(0);
  h->add<Label>(padTypes() ? "A pad that types keys" : fModel->full(), 2, Label::Lab)->shrink(1);
  std::string said, more;  // a word beside the name, and a sentence of its own under it
  bool good = false;
  if (fFind || padTypes()) said = "";
  else if (!fP.flag("deck.on")) said = "switched off", more = "Macro devices are switched off below";
  else if (!dev) {
    said = "not connected";
    if (!D || D->devices().empty()) more = "Plug one in and it shows here by itself. You can already set this one up";
  }
  else switch (dev->state) {
    case Decks::State::Open: said = "connected"; good = true; break;
    case Decks::State::Program: said = "in use", more = "The " + fModel->program + " app is using it. Quit that app, also in the menu bar, and Fortuan takes over by itself"; break;
    case Decks::State::NotAllowed: said = "not allowed yet", more = "Your Mac has to allow it once: System Settings › Privacy & Security › Input Monitoring › Fortuan"; break;
    default: said = "in use", more = "Another app is using it. Quit that app and Fortuan takes over by itself";
  }
  h->add<Label>(said, 1, dev && !good ? Label::Accent : Label::Mut)->grow(1);
  if (D && D->devices().size() > 1 && !fFind) {  // several at once
    std::vector<std::pair<std::string, std::string>> o;
    for (auto& k : D->devices()) if (std::none_of(o.begin(), o.end(), [&](auto& q) { return q.first == k->model->id; })) o.push_back({k->model->id, k->model->name});
    if (o.size() > 1) h->add<SegRow>(o, "Device", [this](const std::string& v) { fP.set("deck.show", Json(v)); })->setValue(fModel->id);
  }
  Button* b = h->add<Button>("⋯");
  b->quiet = true;
  b->tip = "Another device? Every one is in here";
  b->onClick = [this, b] { openModels({b->winRect().right() - 340, b->winRect().bottom() + 2}); };

  if (!more.empty()) c->add<Label>(more, 1, dev ? Label::Accent : Label::Mut)->lines(5);

  fPic = c->add<DeckView>(*this);
  fLine = c->add<Label>("", 2, Label::Lab);
  fLine->lines(3);
  if (fFind) {
    View* q = c->add<View>();
    q->row().gap(8);
    q->add<Button>("That's all of them", [this] { found(); });
    q->add<Button>("Start again", [this] { find(true); });
    q->add<Button>("Never mind", [this] { find(false); });
  } else if (padTypes()) {
    View* q = c->add<View>();
    q->row().gap(8);
    q->add<Button>("Find it again…", [this] { find(true); })->quiet = true;
  } else {
    View* q = c->add<View>();
    q->row().gap(8);
    YGNodeStyleSetAlignItems(q->node(), YGAlignCenter);
    q->add<Label>("Page", 1, Label::Mut)->shrink(0);
    std::vector<std::pair<std::string, std::string>> o;
    for (int i = 0; i < pages; ++i) o.push_back({std::to_string(i), std::to_string(i + 1)});
    fPages = q->add<SegRow>(o, "Page of keys", [this](const std::string& v) { toPage(std::atoi(v.c_str()), true); });
    fPages->setValue(std::to_string(fSlotPage));
    if (pages < decks::kPages) {
      Button* more = q->add<Button>("+", [this] { morePages(1); });
      more->quiet = true;
      more->tip = "Another page of keys";
    }
    if (pages > 1) {
      Button* less = q->add<Button>("Remove this page", [this] { morePages(-1); });
      less->quiet = true;
    }
    q->add<View>()->grow(1);
    if (D && D->changed(*fModel)) {
      Button* back = q->add<Button>("Back to the starter set", [this] { decks::decksOf()->starterAgain(*fModel); again(); });
      back->quiet = true;
      back->tip = "What was on it at the beginning. Your own choices for this device go";
    }
  }
  if (!fFind) c->add<DeckTray>(*this);

  c = add<Card>();
  c->padding(12, 12).gap(10);
  h = c->add<View>();
  h->row().gap(8);
  YGNodeStyleSetAlignItems(h->node(), YGAlignCenter);
  h->add<Toggle>(fP.flag("deck.on"), [this](bool on) { fP.set("deck.on", Json(on)); });
  h->add<Label>("Use macro devices in Fortuan", 2, Label::Lab)->grow(1);
  if (fModel->screens() || fModel->lights()) {
    h->add<Label>("Brightness", 2, Label::Lab)->shrink(0);
    Slider* s = h->add<Slider>(140);
    s->quiet = true;
    s->number = true;
    s->setValue((float)((fP.number("deck.bright") - 10) / 90));
    s->format = [](float v) { return std::to_string((int)std::lround(10 + v * 90)) + " %"; };
    s->onChange = [this](float v) { fP.set("deck.bright", Json(std::round(10 + v * 90))); };
  }
  c->add<Label>("A tool on a key: tap it to take the tool, hold it to have it only that long. Works with Stream Deck, Loupedeck, Razer Stream Controller, Mirabox, Ajazz, Logitech MX Creative Console, TourBox, Contour Shuttle, X-keys and PowerMate. Any other pad that types keys can be found by pressing them, behind the “⋯”.", 1, Label::Mut)->lines(4);
  tell();
  relayout();
}

// ============================================================================================ the picture
std::string DeckView::describe() const { return "Macro device: " + fPage.model().full(); }
bool DeckView::keyIsButton(Key k, uint32_t, SkPoint) const { return fPage.padTypes() && k != Key::Escape && k != Key::Unknown; }
float DeckView::high() const { return fPage.model().h; }
float DeckView::scale(float w) const {
  const decks::Model& m = fPage.model();
  return std::min({std::min(w - 24, kMostW) / m.w, kMostH / m.h, 1.f});
}
SkPoint DeckView::origin() const { return {std::round((bounds().width() - fPage.model().w * scale(bounds().width())) / 2), 8}; }
SkRect DeckView::boxOf(int c) const {
  const float k = scale(bounds().width());
  const SkRect r = fPage.model().controls[(size_t)c].r;
  const SkPoint o = origin();
  return SkRect::MakeLTRB(o.x() + r.left() * k, o.y() + r.top() * k, o.x() + r.right() * k, o.y() + r.bottom() * k);
}
int DeckView::at(SkPoint p) const {
  const decks::Model& m = fPage.model();
  int best = -1;
  float least = 1e12f;
  for (int i = 0; i < (int)m.controls.size(); ++i) {  // the smallest one there: a wheel lies on its ring
    const decks::Control& c = m.controls[(size_t)i];
    const SkRect r = boxOf(i);
    if (!r.contains(p.x(), p.y()) || (c.round && SkPoint::Distance(p, {r.centerX(), r.centerY()}) > r.width() / 2)) continue;
    if (const float a = r.width() * r.height(); a < least) least = a, best = c.acts() ? i : c.dial;
  }
  return best >= 0 ? best : -1;
}
void DeckView::hoverChanged() {
  if (hovered()) { if (window()->focused() && window()->focused()->typing()) window()->focus(this); }
  else if (fDown < 0) hot(-1);
}
bool DeckView::pointer(const PointerEvent& e, SkPoint p) {
  const SkPoint win{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Move) {
    if (fDown >= 0) {
      if (!fDrag && SkPoint::Distance(p, fFrom) > 4 && !fPage.at(fDown).empty()) fDrag = true;
      if (fDrag) fPage.dragTo(fPage.at(fDown), win, fDown);
      return true;
    }
    const int c = fPage.finding() ? -1 : at(p);
    if (c != fHot) {
      hot(c);
      cursor = c >= 0 ? Cursor::Point : Cursor::None;
      fPage.say(c >= 0 ? fPage.words(c) : "");
    }
    return false;
  }
  if (e.kind == PointerEvent::Up) {
    const int c = std::exchange(fDown, -1);
    if (std::exchange(fDrag, false)) fPage.drop(win);
    else if (c >= 0) {
      SkRect r = boxOf(c);
      r.offset(winRect().left(), winRect().top());
      fPage.clicked(c, r);
    }
    return true;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button >= kKeyButton) { fPage.typed((Key)(e.button - kKeyButton), e.mods); return true; }
  if (fPage.finding()) return true;
  const int c = at(p);
  if (e.button == 0) fDown = c, fFrom = p;
  else if (e.button == 1 && c >= 0) {
    SkRect r = boxOf(c);
    r.offset(winRect().left(), winRect().top());
    fPage.clicked(c, r);
  }
  return c >= 0;
}

void DeckView::paint(SkCanvas* c, const Ctx& x) {
  const decks::Model& m = fPage.model();
  const float k = scale(bounds().width()), px = std::max(1.f, c->getTotalMatrix().getScaleX()), out = 20;
  const SkPoint o = origin();
  const std::string key = m.id + std::to_string(m.controls.size()) + "/" + std::to_string((int)std::lround(k * px * 1000)) + (x.th.light ? "l" : "d");
  const SkRect all = SkRect::MakeXYWH(o.x() - out, o.y() - out, m.w * k + 2 * out, m.h * k + 2 * out);
  if (key != fArtKey) {
    fArtKey = key;
    if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(all.width() * px), (int)std::ceil(all.height() * px)))) {
      s->getCanvas()->scale(px, px);
      s->getCanvas()->translate(out, out);
      s->getCanvas()->scale(k, k);
      decks::drawBody(s->getCanvas(), m, x.th.light);
      fArt = s->makeImageSnapshot();
    }
  }
  if (fArt) c->drawImageRect(fArt, all, SkSamplingOptions(SkFilterMode::kLinear));
  SkAutoCanvasRestore back(c, true);
  c->translate(o.x(), o.y());
  c->scale(k, k);
  const bool finding = fPage.finding();
  for (int i = 0; i < (int)m.controls.size(); ++i) {
    const decks::Control& q = m.controls[(size_t)i];
    Face f = finding ? Face{} : fPage.face(i);
    if (finding && i + 1 < (int)m.controls.size() + 1) f.text.clear();
    decks::drawControl(c, x, m, i, f, i == fHeld);
    if (i != fHot) continue;
    const float r = q.round ? q.r.width() / 2 : std::min(10.f, std::min(q.r.width(), q.r.height()) * 0.16f);
    c->drawRRect(SkRRect::MakeRectXY(q.r.makeOutset(2 / k, 2 / k), r + 2 / k, r + 2 / k), ring(x.th.accent, 2 / k));
  }
}

// ============================================================================================ what can be dragged
float DeckTray::place(float w) {
  fChips.clear();
  fDials = 0;
  Decks* d = decks::decksOf();
  if (!d) return 0;
  const TextKit* kit = window() ? &window()->text() : nullptr;
  const float h = 26, gap = 5;
  float x = 0, y = 0;
  auto put = [&](const std::string& id) {
    Face f = d->actions().face(id);
    if (f.text.empty()) return;
    if (id == "cmd:transport.play") f.text = "Play";
    if (starts(id, "turn:dev")) f.text = "Knob " + id.substr(8);  // here not the name of what it turns just now
    float tw = 6.2f * (float)f.text.size();
    if (kit) { SkFont t = kit->ui(); t.setSize(11.5f); tw = utf8::width(t, f.text); }
    const float cw = std::ceil(30 + tw);
    if (x > 0 && x + cw > w) { x = 0; y += h + gap; }
    fChips.push_back({id, std::move(f), SkRect::MakeXYWH(x, y, cw, h)});
    x += cw + gap;
  };
  const auto& cs = fPage.model().controls;
  if (std::any_of(cs.begin(), cs.end(), [](auto& c) { return c.part == Part::Key || c.part == Part::Button; })) {
    for (auto t : moreToolChoices()) put(std::string("tool:") + toolInfo(t).id);
    for (const char* id : {"transport.play", "transport.record", "transport.loop", "transport.metronome", "edit.undo", "edit.redo", "clip.duplicate", "clip.split", "edit.delete", "view.mixer", "view.noteEditor", "view.zoomAll", "track.mute", "track.solo"}) put(std::string("cmd:") + id);
    if (!fPage.padTypes()) put("page:+");
    y += h + 10;
    x = 0;
  }
  if (std::any_of(cs.begin(), cs.end(), [](auto& c) { return c.part == Part::Dial; })) {
    fDials = y + 11;
    y += 18;
    for (const char* id : {"position", "bars", "zoom", "scroll", "tempo", "vol", "pan", "send1", "master", "track", "dev1", "dev2", "dev3", "dev4", "undo", "clipgain", "grid"}) put(std::string("turn:") + id);
    y += h;
  } else y -= 10;
  return std::max(0.f, y);
}
bool DeckTray::pointer(const PointerEvent& e, SkPoint p) {
  const SkPoint win{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Move) {
    if (fDown >= 0) {
      if (SkPoint::Distance(p, fFrom) > 4) fDrag = true;
      if (fDrag) fPage.dragTo(fChips[(size_t)fDown].id, win, -1);
      return true;
    }
    const int i = at(p);
    hot(i);
    cursor = i >= 0 ? Cursor::Grab : Cursor::None;
    tip.clear();
    if (i >= 0) {
      const std::string& id = fChips[(size_t)i].id;
      tip = decks::decksOf()->actions().name(id) + (starts(id, "turn:") ? ". Drag it onto a dial" : ". Drag it onto a key");
    }
    return false;
  }
  if (e.kind == PointerEvent::Up) {
    fDown = -1;
    if (std::exchange(fDrag, false)) fPage.drop(win);
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  fDown = at(p);
  fFrom = p;
  return fDown >= 0;
}
void DeckTray::paint(SkCanvas* c, const Ctx& x) {
  place(bounds().width());
  const Theme& th = x.th;
  if (fDials) textAt(c, x, "For the dials", 1, fDials, 11, th.mut);
  for (size_t i = 0; i < fChips.size(); ++i) {
    const SkRect& r = fChips[i].r;
    const bool hot = (int)i == fHot;
    const SkRRect f = SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5));
    c->drawRRect(f, fillP(withAlpha(th.ink, hot ? 0.13f : 0.07f)));
    if (hot) c->drawRRect(f, ring(withAlpha(th.ink, 0.3f), 1));
    if (fChips[i].face.icon) fChips[i].face.icon(c, SkRect::MakeXYWH(r.left() + 6, r.centerY() - 7, 14, 14), th.ink);
    textAt(c, x, fChips[i].face.text, r.left() + 24, r.centerY() + 4, 11.5f, th.ink);
  }
}
}  // namespace

std::vector<std::pair<Key, uint32_t>> readPad(const std::string& text) {
  std::vector<std::pair<Key, uint32_t>> v;
  std::stringstream in(text);
  for (std::string t; std::getline(in, t, ';') && v.size() < 48;) {
    const size_t dot = t.find('.');
    if (dot == std::string::npos) continue;
    v.push_back({(Key)std::atoi(t.c_str()), (uint32_t)std::atoi(t.c_str() + dot + 1)});
  }
  return v;
}
SkRect deckControlRect(View* v, int control) {
  if (!v || !starts(v->describe(), "Macro device: ")) return SkRect::MakeEmpty();
  SkRect r = static_cast<DeckView*>(v)->boxOf(control);
  r.offset(v->winRect().left(), v->winRect().top());
  return r;
}
SkRect deckChipRect(View* v, const std::string& id) {
  if (!v || v->describe() != "Things to drag") return SkRect::MakeEmpty();
  SkRect r = static_cast<DeckTray*>(v)->boxOf(id);
  r.offset(v->winRect().left(), v->winRect().top());
  return r;
}

std::function<void()> addDeckPage(View* page, Prefs& p) {
  DeckPage* m = page->add<DeckPage>(p);
  return [m] { if (View::alive(m)) m->build(); };
}

View* openDeckSettings(Window& w, Prefs& p, std::function<void(const std::string&)> run) {
  const auto& sch = settingsSchema();
  const auto subs = settingSubPages("keys");
  for (size_t i = 0; i < sch.size(); ++i) {
    if (sch[i].id != "keys") continue;
    for (size_t k = 0; k < subs.size(); ++k) if (subs[k] == "Macro devices") p.run["settings.page." + std::to_string(i)] = (int)k;
  }
  return openSettings(w, p, std::move(run), "keys");
}

}  // namespace fn::frame
