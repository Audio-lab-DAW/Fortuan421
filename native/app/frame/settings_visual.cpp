// Fortuan Native: a Settings page as cards of picture tiles (Ilja, 23 Dec 2026: "make all the other tabs look more visual,
// like the mixer tab"). The page is still built from the schema, row by row and in its order: a header starts a card, a
// switch with a picture (settings_pics.cpp) becomes a tile with a lamp, a choice whose every option has a picture becomes a
// row of tiles with the chosen one named beside its title, a button with a picture becomes a tile that opens its window.
// Everything else (sliders, numbers, texts, long lists, read-outs) stays the row it was, inside the same card. A right-click
// on a tile puts it back to its default; a dot marks a tile that differs. Search still lists plain rows.
#include <cstdlib>
#include <map>

#include "frame/settings.h"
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
  // every theme as a small picture of itself
  void themes(const SettingRow& r) {
    Prefs& p = fP;
    auto now = [&p] { return themeOf(p.text("look.theme")).name; };
    if (!fHead && fTitle.empty()) { fTitle = r.label; head(now); }
    else { head(); lookHead(fCard, r.label, now); }
    fTiles = nullptr;
    std::map<std::string, int> named;  // Blueprint and Patent drawing come light and dark under one name
    for (auto& id : Theme::ids()) ++named[themeOf(id).name];
    for (auto& id : Theme::ids()) {
      const std::string name = themeOf(id).name + (named[themeOf(id).name] > 1 ? (themeOf(id).light ? " light" : " dark") : "");
      LookTile* q = addChoice(tiles(), fB, r.id, id, "", name, name, 76);
      q->height(58);
      q->said = "Theme: " + themeOf(id).name;
      q->draw = [id](SkCanvas* c, const Ctx&, const SkRect& rr, bool) { drawThemePic(c, themeOf(id), rr); };
    }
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
