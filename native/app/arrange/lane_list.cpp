// Fortuan Native: the "Add automation" list. See lane_list.h.
#include "arrange/lane_list.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>
#include <sstream>

#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {

std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool has(const std::string& s, std::initializer_list<const char*> w) { for (const char* k : w) if (s.find(k) != std::string::npos) return true; return false; }
bool word(const std::string& s, const std::string& w) {  // w as a word of its own
  for (size_t i = s.find(w); i != std::string::npos; i = s.find(w, i + 1))
    if ((i == 0 || !std::isalnum((unsigned char)s[i - 1])) && (i + w.size() == s.size() || !std::isalnum((unsigned char)s[i + w.size()]))) return true;
  return false;
}
// a control's name that is the same on every track, for "you often automate this" and "automated on other tracks"
std::string generic(const song::Knob& k) {
  switch (k.kind) {
    case song::Knob::Vol: return "vol";
    case song::Knob::Pan: return k.key;  // pan, or a split pan's panl, panr
    case song::Knob::Send: return "send:" + k.key;
    case song::Knob::Inst: return "i:" + k.device + ":" + k.key;
    case song::Knob::Fx: return "f:" + k.device + ":" + k.key;
    case song::Knob::Own: return "own:" + k.key;
    case song::Knob::Stage: return "sp:" + k.key;
    case song::Knob::Mod: return "m:" + k.mod + ":" + (k.key.size() > 1 && k.key[1] == '@' ? k.key.substr(0, 1) : k.key);
    default: return "";
  }
}
std::string ago(double s) {
  if (s < 60) return "just now";
  return s < 3600 ? std::to_string((int)std::lround(s / 60)) + " min ago" : std::to_string((int)std::lround(s / 3600)) + " h ago";
}
constexpr struct { const char *key, *name; } kEnvs[] = {{"vol", "Volume"}, {"pan", "Pan"}, {"cut", "Filter cutoff"}, {"res", "Resonance"}};

}  // namespace

// ================================================================================================ what you often automate

void LaneHistory::read(const std::string& s) {
  fAll.clear();
  std::stringstream in(s);
  for (std::string e; std::getline(in, e, ';');) {
    const size_t q = e.rfind('=');
    if (q == std::string::npos || q == 0) continue;
    const int n = std::atoi(e.c_str() + q + 1);
    if (n > 0) fAll.push_back({e.substr(0, q), n});
  }
}
std::string LaneHistory::text() const {
  std::string s;
  for (const auto& [k, n] : fAll) s += k + "=" + std::to_string(n) + ";";
  return s;
}
int LaneHistory::count(const std::string& name) const {
  for (const auto& [k, n] : fAll) if (k == name) return n;
  return 0;
}
void LaneHistory::add(const std::string& raw) {
  std::string name = raw;
  std::replace(name.begin(), name.end(), ';', ',');
  int n = 1;
  for (size_t i = 0; i < fAll.size(); ++i) if (fAll[i].first == name) { n += fAll[i].second; fAll.erase(fAll.begin() + (long)i); break; }
  fAll.push_back({name, n});
  if (fAll.size() > 200) fAll.erase(fAll.begin());
}

// ================================================================================================ the choices

std::vector<LaneChoice> laneChoices(ArrangeScreen* s, int ti) {
  std::vector<LaneChoice> out;
  song::Song* S = s->song();
  if (!S || ti < 0 || ti >= (int)S->tracks.size()) return out;
  const song::Track& t = S->tracks[ti];
  const fm::Value T = S->value().get("tracks");
  std::set<std::string> open, other;
  for (const song::Lane& l : t.lanes) open.insert(l.key);
  for (const auto& [id, p] : S->pauto)
    if (!p.empty() && song::pidTrack(id) != t.id) if (const song::Knob k = song::findKnob(T, id)) other.insert(generic(k));
  LaneHistory hist;
  hist.read(s->laneHistory);
  auto score = [&](LaneChoice& c, const std::string& gen, song::Knob::Kind kind) {
    const std::string nm = lower(c.name);
    std::vector<std::string> why;
    if (c.points && !c.on) { c.score += 100 + std::min(20.0, c.points / 5.0); why.push_back(std::to_string(c.points) + (c.points == 1 ? " point" : " points") + ", lane hidden"); }
    if (const double a = c.pid.empty() ? -1 : s->knobMovedAgo(c.pid); a >= 0 && a < 1800) { c.score += 20 + 80 * (1 - a / 1800); why.push_back("You moved it " + ago(a)); }
    if (const int n = hist.count(gen)) { c.score += std::min(40, 12 * n); why.push_back("You often automate this"); }
    if (other.count(gen)) { c.score += 12; why.push_back("Automated on other tracks"); }
    if (c.pid.empty()) c.score += c.key == "vol" ? 6 : 3;
    else if (kind == song::Knob::Vol) c.score += 22;
    else if (kind == song::Knob::Pan) c.score += 14;
    else if (has(nm, {"cut", "filter", "freq", "tone"})) c.score += 18;
    else if (has(nm, {"res"}) || word(nm, "q")) c.score += 10;
    else if (kind == song::Knob::Send || has(nm, {"mix", "wet", "dry", "send", "amount", "depth"})) c.score += 10;
    else if (has(nm, {"drive", "gain", "decay", "time", "feedback"})) c.score += 6;
    if (why.empty() && c.score >= 10) why.push_back("Common choice");
    if (!why.empty()) c.why = why[0];
  };
  for (const song::Knob& k : song::knobsOf(T, ti)) {
    LaneChoice c;
    c.pid = k.pid;
    c.key = "p:" + k.pid;
    c.dev = k.device.empty() ? "Track" : k.device;
    c.name = k.label;
    c.on = open.count(c.key) > 0;
    if (auto it = S->pauto.find(k.pid); it != S->pauto.end()) c.points = (int)it->second.size();
    score(c, generic(k), k.kind);
    out.push_back(std::move(c));
  }
  for (const auto& e : kEnvs) {
    LaneChoice c;
    c.key = e.key;
    c.dev = "Clip envelopes";
    c.name = std::string(e.name) + " (clip envelope)";
    c.on = open.count(c.key) > 0;
    for (const song::Clip& k : t.clips) if (auto it = k.env.find(e.key); it != k.env.end()) c.points += (int)it->second.size();
    score(c, std::string("env:") + e.key, song::Knob::None);
    out.push_back(std::move(c));
  }
  return out;
}

std::vector<LaneRow> laneRows(const std::vector<LaneChoice>& all, const std::string& search) {
  std::vector<LaneRow> out;
  std::vector<std::string> words;
  { std::stringstream in(lower(search)); for (std::string w; in >> w;) words.push_back(w); }
  if (!words.empty()) {  // one list, the best match first
    std::vector<std::pair<double, int>> m;
    std::string q = lower(search);
    q.erase(0, q.find_first_not_of(' '));
    for (size_t i = 0; i < all.size(); ++i) {
      const std::string n = lower(all[i].name), hay = n + " " + lower(all[i].dev);
      if (!std::all_of(words.begin(), words.end(), [&](const std::string& w) { return hay.find(w) != std::string::npos; })) continue;
      m.push_back({all[i].score + (n.rfind(q, 0) == 0 ? 60 : (" " + n).find(" " + words[0]) != std::string::npos ? 30 : 0) - (all[i].on ? 40 : 0), (int)i});
    }
    std::stable_sort(m.begin(), m.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [s, i] : m) out.push_back({i, "", all[i].dev});
    return out;
  }
  std::vector<int> sug;
  for (size_t i = 0; i < all.size(); ++i) if (!all[i].on && all[i].score >= 12) sug.push_back((int)i);
  std::stable_sort(sug.begin(), sug.end(), [&](int a, int b) { return all[a].score > all[b].score; });
  if (sug.size() > 8) sug.resize(8);
  if (!sug.empty()) out.push_back({-1, "Suggested", ""});
  for (int i : sug) out.push_back({i, "", all[i].why});
  std::vector<std::string> devs;
  for (const LaneChoice& c : all) if (std::find(devs.begin(), devs.end(), c.dev) == devs.end()) devs.push_back(c.dev);
  for (const std::string& d : devs) {
    out.push_back({-1, d, ""});
    for (size_t i = 0; i < all.size(); ++i) if (all[i].dev == d) out.push_back({(int)i, "", ""});
  }
  return out;
}

// ================================================================================================ the panel

namespace {
constexpr float kW = 270, kListH = 330;

class LanePanel;
class LaneRowsView : public View {
 public:
  explicit LaneRowsView(LanePanel* p) : fP(p) { width(kW - 12).height(kListH); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;

 private:
  int rowAt(float y) const;
  LanePanel* fP;
};

class LanePanel : public Box {
 public:
  LanePanel(ArrangeScreen* s, int track) : Box(Box::Panel2, 8, true), fS(s), fTrack(s->song()->tracks[track].id), fName(s->song()->tracks[track].name) {
    width(kW).padding(6).gap(6);
    outset = 10;
    all = laneChoices(s, track);
    View* head = add<Label>("Add automation \xC2\xB7 " + fName, 2, Label::Lab, 600);
    YGNodeStyleSetMargin(head->node(), YGEdgeLeft, 4);
    field = add<TextField>("", "Search " + std::to_string(all.size()) + " controls of this track", kW - 12);
    field->onChange = [this](const std::string& q) { sel = 0; y0 = 0; fill(q); };
    list = add<LaneRowsView>(this);
    YGNodeStyleSetFlexShrink(list->node(), 0);
    View* foot = add<Label>("Shift-click adds more than one.", 1, Label::Mut);
    YGNodeStyleSetMargin(foot->node(), YGEdgeLeft, 4);
    fill("");
  }
  std::string describe() const override { return "Add automation"; }
  // the panel gets the keys before the search field, so the arrows walk the list
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Up || e.key == Key::Down) {
      if (!pickable.empty()) { sel = (sel + (e.key == Key::Down ? 1 : (int)pickable.size() - 1)) % (int)pickable.size(); show(); }
      return true;
    }
    if (e.key == Key::Enter) { if (sel < (int)pickable.size()) pick(rows[pickable[sel]].choice, e.mods & kShift); return true; }
    if (e.key == Key::Escape) {
      if (field->value().empty()) window()->closeLayer(this);
      else { field->setValue(""); sel = 0; y0 = 0; fill(""); }
      return true;
    }
    return false;
  }
  void pick(int i, bool keep) {
    song::Song* S = fS->song();
    const int ti = S ? S->trackIndex(fTrack) : -1;
    if (ti < 0 || i < 0) { window()->closeLayer(this); return; }
    LaneChoice& c = all[i];
    ArrangeScreen* s = fS;
    const bool on = !c.on;
    c.on = on;
    if (on) {
      const song::Knob k = c.pid.empty() ? song::Knob() : song::findKnob(S->shown().get("tracks"), c.pid);
      LaneHistory h;
      h.read(s->laneHistory);
      h.add(c.pid.empty() ? "env:" + c.key : generic(k));
      s->laneHistory = h.text();
      if (s->onLaneHistory) s->onLaneHistory(s->laneHistory);
    }
    const std::string key = c.key;
    if (keep) { fill(field->value()); list->invalidate(); }
    else window()->closeLayer(this);  // this is gone now
    if (S->showLane(ti, key, on)) s->edited(false);
  }
  void fill(const std::string& q) {
    rows = laneRows(all, q);
    pickable.clear();
    height = 0;
    top.clear();
    for (size_t i = 0; i < rows.size(); ++i) {
      if (rows[i].choice >= 0) pickable.push_back((int)i);
      top.push_back(height);
      height += rowH(i);
    }
    sel = std::clamp(sel, 0, std::max(0, (int)pickable.size() - 1));
    y0 = std::clamp(y0, 0.f, std::max(0.f, height - kListH));
    if (list) list->invalidate();
  }
  float rowH(size_t i) const { return rows[i].choice < 0 ? 22 : rows[i].sub.empty() ? 22 : 32; }
  void show() {  // the marked row comes into view
    const int r = pickable[sel];
    y0 = std::clamp(y0, std::max(0.f, top[r] + rowH(r) - kListH), sel == 0 ? 0 : top[r]);
    list->invalidate();
  }
  std::vector<LaneChoice> all;
  std::vector<LaneRow> rows;
  std::vector<int> pickable;   // the rows that are choices
  std::vector<float> top;
  float height = 0, y0 = 0;
  int sel = 0;
  TextField* field = nullptr;
  LaneRowsView* list = nullptr;
  ArrangeScreen* screen() const { return fS; }
  SkColor colour() const { const int ti = fS->song()->trackIndex(fTrack); return ti < 0 ? 0xffffe08a : mix(fS->song()->tracks[ti].color, 0xffffffff, 0.35f); }

 private:
  ArrangeScreen* fS;
  std::string fTrack, fName;
};

int LaneRowsView::rowAt(float y) const {
  const auto& t = fP->top;
  const auto it = std::upper_bound(t.begin(), t.end(), y + fP->y0);
  if (it == t.begin() || y + fP->y0 >= fP->height) return -1;
  return int(it - t.begin()) - 1;
}
bool LaneRowsView::pointer(const PointerEvent& e, SkPoint p) {
  const int r = rowAt(p.y());
  const auto it = std::find(fP->pickable.begin(), fP->pickable.end(), r);
  if (e.kind == PointerEvent::Move) {
    if (it != fP->pickable.end() && fP->sel != int(it - fP->pickable.begin())) { fP->sel = int(it - fP->pickable.begin()); invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Up && it != fP->pickable.end() && bounds().contains(p.x(), p.y())) fP->pick(fP->rows[r].choice, e.mods & (kShift | kPrimary));
  return true;
}
bool LaneRowsView::scroll(const ScrollEvent& e, SkPoint) {
  const float y = std::clamp(fP->y0 - e.dy, 0.f, std::max(0.f, fP->height - kListH));
  if (y != fP->y0) { fP->y0 = y; invalidate(); }
  return true;
}
void LaneRowsView::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // `clips` is for children: the last row must not run into the line under the list
  const Theme& t = x.th;
  const float w = bounds().width();
  if (fP->pickable.empty()) { textAt(c, x, "No control on this track matches. Try another word.", 6, 18, 10.5f, t.mut); return; }
  const SkColor col = fP->colour();
  const int marked = fP->pickable[fP->sel];
  for (size_t i = 0; i < fP->rows.size(); ++i) {
    const float y = fP->top[i] - fP->y0, h = fP->rowH(i);
    if (y + h < 0) continue;
    if (y > bounds().height()) break;
    const LaneRow& r = fP->rows[i];
    if (r.choice < 0) { textAt(c, x, r.head, 6, y + 15, 10, t.mut, false, true); continue; }
    const LaneChoice& q = fP->all[r.choice];
    const bool m = (int)i == marked;
    if (m) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(0, y, w - 6, h), ctlCorner(4), ctlCorner(4)), fillP(t.accentFill));
    c->drawCircle(10, y + 11, 3.5f, fillP(q.on || q.points ? col : withAlpha(t.ink, 0.28f)));
    c->save();
    c->clipRect(SkRect::MakeXYWH(20, y, w - 56, h));
    textAt(c, x, q.name, 20, y + 15, 11.5f, m ? t.onAccent : t.ink);
    if (!r.sub.empty()) textAt(c, x, r.sub, 20, y + 27, 9.5f, m ? withAlpha(t.onAccent, 0.8f) : t.mut);
    c->restore();
    if (q.on) {  // open: a click hides it
      SkPath p;
      p.moveTo(w - 23, y + 11);
      p.lineTo(w - 20, y + 14);
      p.lineTo(w - 14, y + 7);
      SkPaint s = lineP(m ? t.onAccent : t.accent, 1.6f);
      s.setAntiAlias(true);
      c->drawPath(p, s);
    } else if (q.points && r.sub.empty()) {
      const std::string n = std::to_string(q.points);
      textAt(c, x, n, w - 14 - textW(x, n, 10), y + 15, 10, m ? t.onAccent : t.mut);
    }
  }
  if (fP->height > kListH) {  // where the list stands
    const float bh = std::max(24.f, kListH * kListH / fP->height), by = (kListH - bh) * fP->y0 / (fP->height - kListH);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(w - 4, by, 3, bh), markCorner(1.5f), markCorner(1.5f)), fillP(withAlpha(t.ink, 0.25f)));
  }
}
}  // namespace

View* openLaneList(ArrangeScreen* s, int track, SkPoint at) {
  if (!s->song() || !s->window() || track < 0 || track >= (int)s->song()->tracks.size()) return nullptr;
  s->selectTrack(track);
  s->window()->closeLayersAbove(nullptr);
  auto v = std::make_unique<LanePanel>(s, track);
  LanePanel* p = v.get();
  s->window()->openLayer(std::move(v), {std::max(4.f, at.x() - kW), at.y()});
  p->field->focus();
  return p;
}

}  // namespace fn::ui
