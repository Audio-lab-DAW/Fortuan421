// Fortuan Native: a Settings page as cards of picture tiles (Ilja, 23 Dec 2026: "make all the other tabs look more visual,
// like the mixer tab"). The page is still built from the schema, row by row and in its order: a header starts a card, a
// switch with a picture (settings_pics.cpp) becomes a tile with a lamp, a choice whose every option has a picture becomes a
// row of tiles with the chosen one named beside its title, a button with a picture becomes a tile that opens its window.
// Everything else (sliders, numbers, texts, long lists, read-outs) stays the row it was, inside the same card. A right-click
// on a tile puts it back to its default; a dot marks a tile that differs. Search still lists plain rows.
#include <cstdlib>
#include <map>
#include <memory>
#include <utility>

#include "frame/settings.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "frame/settings_look.h"
#include "mixer/mixer_look.h"

namespace fn::frame {
using namespace ui;
namespace {

const Theme& themeOf(const std::string& id) {
  static std::map<std::string, Theme> m;
  auto it = m.find(id);
  if (it == m.end()) it = m.emplace(id, Theme::load(id)).first;
  return it->second;
}

std::vector<std::pair<std::string, std::string>> optionsOf(const SettingRow& r) {
  std::vector<std::pair<std::string, std::string>> o;
  for (auto& s : r.options) {
    const size_t bar = s.find('|');
    o.push_back({s.substr(0, bar), bar == std::string::npos ? s : s.substr(bar + 1)});
  }
  return o;
}

// a choice shows as tiles when its list is the schema's own (not the running app's) and every option has a picture
bool tiled(const SettingRow& r) {
  if (r.kind != SettingRow::Choice || settingChoices().count(r.id) || r.options.size() < 2 || r.options.size() > 8) return false;
  for (auto& o : optionsOf(r)) if (!hasSettingPic(r.id + "=" + o.first)) return false;
  return true;
}
// a button shows as a tile when it has a picture and says nothing that changes while the window is open
bool toolTile(const SettingRow& r) {
  return r.kind == SettingRow::Action && hasSettingPic(r.id) && !settingLive().count(r.id) && !settingNotes().count(r.id);
}

// the theme as one drop-down (Ilja, 23 Dec 2026: tiles for every theme took too much room). The closed menu shows the
// theme in use as a picture of itself; the open list has a picture beside every name, and the app wears a theme while
// the pointer or the arrow keys are on it.
class ThemeDrop : public View {
 public:
  explicit ThemeDrop(Prefs& p) : fP(p) {
    width(250).height(40);
    cursor = Cursor::Point;
  }
  std::string describe() const override { return "Theme: " + themeOf(fP.text("look.theme")).name; }
  bool canFocus() const override { return true; }
  std::string hintAt(SkPoint) const override { return "Theme: click to choose. Each one shows on the app while the pointer is on it"; }
  static std::string nameOf(const std::string& id) {
    int same = 0;  // Blueprint and Patent drawing come light and dark under one name
    for (auto& o : Theme::ids()) same += themeOf(o).name == themeOf(id).name;
    return themeOf(id).name + (same > 1 ? (themeOf(id).light ? " light" : " dark") : "");
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    auto ink = [](SkColor col) { SkPaint q; q.setAntiAlias(true); q.setColor(col); return q; };
    SkPaint line = ink(withAlpha(t.ink, hovered() || focused() ? 0.3f : 0.14f));
    line.setStyle(SkPaint::kStroke_Style);
    const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 6, 6);
    c->drawRRect(rr, ink(mix(t.ink, t.panel2, hovered() ? 0.12f : 0.05f)));
    c->drawRRect(rr, line);
    const std::string id = fP.text("look.theme");
    drawThemePic(c, themeOf(id), SkRect::MakeXYWH(b.left() + 6, b.top(), 52, b.height()));
    lookText(c, x, nameOf(id), b.left() + 66, b.centerY() + 4.5f, 12.5f, t.ink, b.width() - 96, false, true);
    SkPaint v = ink(t.lab);  // the arrow that says it opens
    v.setStyle(SkPaint::kStroke_Style);
    v.setStrokeWidth(1.6f);
    v.setStrokeCap(SkPaint::kRound_Cap);
    v.setStrokeJoin(SkPaint::kRound_Join);
    const float cx = b.right() - 16, cy = b.centerY();
    SkPathBuilder a;
    a.moveTo(cx - 4.5f, cy - 2).lineTo(cx, cy + 2.5f).lineTo(cx + 4.5f, cy - 2);
    c->drawPath(a.detach(), v);
    if (!fP.isDefault("look.theme")) c->drawCircle(b.left() + 5, b.top() + 5, 1.8f, ink(t.unit));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) { fDown = true; return true; }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y())) {
      if (e.button == 1) {
        ui::MenuItem m;
        m.label = "Put back to the default";
        m.disabled = fP.isDefault("look.theme");
        m.run = [&q = fP] { q.reset("look.theme"); };
        const SkRect r = winRect();
        openMenu(*window(), {m}, {r.left() + p.x(), r.top() + p.y()});
      } else open();
      return true;
    }
    return e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space && e.key != Key::Down) return false;
    open();
    return true;
  }
  void hoverChanged() override { invalidate(); }

 private:
  void open() {
    // the theme in use when the list opened comes back when the pointer leaves a row; a click makes the row's theme that one
    auto keep = std::make_shared<std::string>(fP.text("look.theme"));
    Prefs* q = &fP;
    std::vector<ui::MenuItem> items;
    bool others = false;
    for (auto& id : Theme::ids()) {
      const bool daw = id.rfind("studio-", 0) == 0;
      if (items.empty() || (daw && !others)) {
        ui::MenuItem h;
        h.head = true;
        h.label = daw ? "Looks of other DAWs" : "Fortuan";
        items.push_back(h);
        others = daw;
      }
      ui::MenuItem m;
      m.label = nameOf(id);
      m.check = true;
      m.checked = id == *keep;
      m.icon = [id](SkCanvas* c, SkPoint at, SkColor) {
        c->save();
        c->translate(at.x(), at.y());
        c->scale(0.5f, 0.5f);
        drawThemePic(c, themeOf(id), SkRect::MakeXYWH(-24, -14, 48, 28));
        c->restore();
      };
      auto wear = [q](const std::string& v) { if (q->text("look.theme") != v) q->set("look.theme", Json(v)); };
      m.hover = [keep, id, wear](bool on) { wear(on ? id : *keep); };
      m.preview = [id, wear] { wear(id); };
      m.run = [keep, id, wear] { *keep = id; wear(id); };
      items.push_back(std::move(m));
    }
    const SkRect r = winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  }
  Prefs& fP;
  bool fDown = false;
};

class VisualPage : public View {
 public:
  VisualPage(const SettingTab& t, Prefs& p, const std::function<void(View*, const SettingRow&)>& addRow, std::function<void(const std::string&)> run)
      : fP(p), fRun(std::move(run)) {
    gap(12);
    fB.get = [&p](const std::string& id) {
      const Json v = p.get(id);
      if (v.type == Json::Bool) return std::string(v.boolean() ? "1" : "0");
      return v.type == Json::Str ? v.str() : v.dump();
    };
    fB.set = [&p](const std::string& id, const std::string& v) {
      const Json was = p.get(id);
      p.set(id, was.type == Json::Bool ? Json(v == "1") : was.type == Json::Str ? Json(v) : Json(std::atof(v.c_str())));
    };
    fB.changed = [&p](const std::string& id) { return !p.isDefault(id); };
    fB.menu = [this](const std::string& id, SkPoint at) {
      ui::MenuItem m;
      m.label = "Put back to the default";
      m.disabled = fP.isDefault(id);
      m.run = [&p = fP, id] { p.reset(id); };
      openMenu(*window(), {m}, at);
    };
    if (t.id == "layout") {
      newCard("Arrange the window");
      head([&p] { return layoutPresetName(p); });
      addLayoutPreview(fCard, p);
      fCard = nullptr;
    }
    // card by card: its switches first, side by side, then the rest in the schema's order
    std::vector<const SettingRow*> sect;
    auto flush = [&] {
      for (const SettingRow* r : sect)
        if (r->kind == SettingRow::Toggle && hasSettingPic(r->id)) {
          if (!fCard) newCard("");
          head();
          dress(addSwitch(tiles(), fB, r->id, "", settingPicName(r->id), tipOf(*r, ""), 90), r->id, r->label);
        }
      fTiles = nullptr;
      for (const SettingRow* r : sect) {
        if (r->kind == SettingRow::Toggle && hasSettingPic(r->id)) continue;
        if (!fCard) newCard("");
        place(*r, addRow);
      }
      sect.clear();
    };
    for (auto& r : t.rows) {
      if (t.id == "layout" && (r.id == "layout.order" || r.id == "layout.headersRight")) continue;  // the picture and the presets are these two
      if (r.kind == SettingRow::Header) { flush(); newCard(r.label); continue; }
      sect.push_back(&r);
    }
    flush();
    if (fCard && fCard->children().empty()) fCard->setHidden(true);
    fObs = p.observe([this](const std::string&) { invalidate(); });
  }
  ~VisualPage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Settings page in pictures"; }

 private:
  void place(const SettingRow& r, const std::function<void(View*, const SettingRow&)>& addRow) {
    Prefs& p = fP;
    if (r.id == "look.theme") { themes(r); return; }
    if (toolTile(r)) {
      head();
      LookTile* q = tiles()->add<LookTile>("", settingPicName(r.id), 90);
      q->click = [this, id = r.id] { if (fRun) fRun(id); };
      q->tip = tipOf(r, "");
      dress(q, r.id, r.label);
    } else if (tiled(r)) {
      const auto opts = optionsOf(r);
      auto now = [&p, id = r.id, opts] {
        const std::string v = p.text(id);
        for (auto& o : opts) if (o.first == v) { const std::string n = settingPicName(id + "=" + o.first); return n.empty() ? o.second : n; }
        return std::string();
      };
      if (!fHead && (fTitle.empty() || fTitle == r.label)) { fTitle = r.label; head(now); }  // the card is this choice
      else { head(); lookHead(fCard, r.label, now); }
      fTiles = nullptr;
      const float w = opts.size() <= 6 ? 90 : opts.size() == 7 ? 76 : 66;
      bool names = false;  // a row of numbers needs no names under them
      for (auto& o : opts) names |= !settingPicName(r.id + "=" + o.first).empty();
      for (auto& o : opts) {
        const std::string key = r.id + "=" + o.first, name = settingPicName(key);
        LookTile* q = addChoice(tiles(), fB, r.id, o.first, "", name, tipOf(r, o.second), w);
        dress(q, key, r.label + ": " + o.second);
        if (name.empty()) q->named = false;
        if (!names) q->height(42);
      }
      fTiles = nullptr;
    } else {
      head();
      fTiles = nullptr;
      addRow(fCard, r);
    }
  }
  void newCard(const std::string& title) {
    if (fCard && fCard->children().empty()) fCard->setHidden(true);  // a header with nothing under it
    fCard = add<Card>();
    fCard->padding(9, 10).gap(7);
    fTitle = title;
    fHead = false;
    fTiles = nullptr;
  }
  // the card's title, once, before its first thing; `now` = what is chosen, in the accent colour beside it
  void head(std::function<std::string()> now = {}) {
    if (fHead) return;
    fHead = true;
    if (!fTitle.empty()) lookHead(fCard, fTitle, std::move(now));
  }
  View* tiles() {
    if (!fTiles) fTiles = tileRow(fCard);
    return fTiles;
  }
  static std::string tipOf(const SettingRow& r, const std::string& option) {
    std::string s = option.empty() ? r.label : r.label + ": " + option;
    if (!r.hint.empty()) s += ". " + r.hint;
    if (r.restart) s += ". From the next start";
    return s;
  }
  static void dress(LookTile* q, const std::string& key, const std::string& said) {
    q->height(56);
    q->said = said;
    q->draw = [key](SkCanvas* c, const Ctx& x, const SkRect& r, bool lit) { drawSettingPic(c, x, key, r, lit); };
  }
  // the theme: one drop-down that shows the theme in use as a picture of itself
  void themes(const SettingRow& r) {
    Prefs& p = fP;
    if (!fHead && fTitle.empty()) { fTitle = r.label; head(); }
    else { head(); lookHead(fCard, r.label, nullptr); }
    fTiles = nullptr;
    fCard->add<ThemeDrop>(p);
    fTiles = nullptr;
  }

  Prefs& fP;
  std::function<void(const std::string&)> fRun;
  MixBind fB;
  Card* fCard = nullptr;
  View* fTiles = nullptr;
  std::string fTitle;
  bool fHead = false;
  int fObs = 0;
};

}  // namespace

void addVisualPage(View* page, const SettingTab& t, Prefs& p, const std::function<void(View*, const SettingRow&)>& addRow,
                   std::function<void(const std::string&)> run) {
  page->add<VisualPage>(t, p, addRow, std::move(run));
}

}  // namespace fn::frame
