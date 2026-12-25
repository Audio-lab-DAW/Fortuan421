#include "frame/time_machine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <map>
#include <set>

#include "frame/panels.h"
#include "frame/store.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "../../model/json.h"  // the model's (frame/json.h is the settings' own)
#include "zip.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::frame {
using namespace ui;

namespace {
constexpr const char* kPacked = "TMZ1";  // a version's file: this, then the data deflated (older ones are plain text)

std::string hashOf(const std::string& d) {  // FNV-1a, 64 bits
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : d) h = (h ^ c) * 1099511628211ull;
  char b[20];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
  return b;
}
std::string nodeOf(double time, const std::string& hash) {
  char b[24];
  std::snprintf(b, sizeof b, "nv-%llx-", (unsigned long long)(time * 1000));
  return b + hash.substr(0, 8);
}
double unixTime() { return (double)std::time(nullptr); }

std::tm local(double t) {
  std::time_t tt = (std::time_t)t;
  std::tm v{};
#if defined(_WIN32)
  localtime_s(&v, &tt);
#else
  localtime_r(&tt, &v);
#endif
  return v;
}
std::string when(double t, const char* f) {
  std::tm v = local(t);
  char b[64];
  std::strftime(b, sizeof b, f, &v);
  return b;
}
}  // namespace

// ============================================================================================ the versions on disk

TimeMachine::TimeMachine(std::string dir, int keep) : fDir(std::move(dir)), fKeep(keep) {
  std::string t;
  if (!readFile(fDir + "/index.json", &t)) return;
  bool ok = false;
  Json j = Json::parse(t, &ok);
  if (!ok) return;
  bool old = false;
  for (auto& s : j.a) {
    Snapshot n;
    n.id = (int)s.getNum("id");
    n.time = s.getNum("time");
    n.label = s.get("label");
    n.bytes = s.getNum("bytes");
    n.away = s.getNum("away") != 0;
    if (!n.away && !std::filesystem::exists(file(n.id))) continue;
    if (s.find("song")) {
      n.song = s.get("song");
      n.name = s.get("name");
      n.kind = s.get("kind", "auto");
      n.parent = (int)s.getNum("parent");
      n.head = s.getNum("head") != 0;
      n.fav = s.getNum("fav") != 0;
      n.stars = (int)s.getNum("stars");
      n.tracks = (int)s.getNum("tracks", -1);
      n.clips = (int)s.getNum("clips");
      n.notes = (int)s.getNum("notes");
      n.bpm = s.getNum("bpm");
      n.hash = s.get("hash");
      n.node = s.get("node");
      n.earlier = s.getNum("earlier") != 0;
    } else {  // a list from before 22 Dec 2026: which song is on the first line of the data, the order is the tree
      std::string d;
      old = true;
      if (read(n.id, &d)) n.song = d.substr(0, std::min(d.find('\n'), d.size()));
      if (d.find('\n') == std::string::npos) n.song.clear();
      n.kind = n.label.rfind("Before", 0) == 0 ? "before" : n.label == "Saved by hand" ? "manual" : "auto";
      for (auto it = fSnaps.rbegin(); it != fSnaps.rend() && !n.parent; ++it)
        if (it->song == n.song) { n.parent = it->id; it->head = false; }
      n.head = true;
    }
    if (n.node.empty()) n.node = nodeOf(n.time, n.hash.empty() ? std::to_string(n.id) : n.hash);
    fSnaps.push_back(n);
    fNext = std::max(fNext, n.id + 1);
  }
  if (old) saveIndex();
}

void TimeMachine::saveIndex() {
  ++rev;
  Json a = Json::array();
  for (auto& s : fSnaps) {
    Json o = Json::object();
    o.set("id", s.id).set("time", s.time).set("label", s.label).set("bytes", s.bytes).set("song", s.song).set("name", s.name).set("kind", s.kind);
    if (s.parent) o.set("parent", s.parent);
    if (s.head) o.set("head", 1);
    if (s.fav) o.set("fav", 1);
    if (s.stars) o.set("stars", s.stars);
    if (s.tracks >= 0) o.set("tracks", s.tracks).set("clips", s.clips).set("notes", s.notes).set("bpm", s.bpm);
    if (!s.hash.empty()) o.set("hash", s.hash);
    o.set("node", s.node);
    if (s.away) o.set("away", 1);
    if (s.earlier) o.set("earlier", 1);
    a.push(std::move(o));
  }
  writeFileAtomic(fDir + "/index.json", a.dump());
}

Snapshot* TimeMachine::get(int id) {
  for (auto& s : fSnaps) if (s.id == id) return &s;
  return nullptr;
}
const Snapshot* TimeMachine::find(int id) const { return const_cast<TimeMachine*>(this)->get(id); }

std::vector<Snapshot> TimeMachine::listOf(const std::string& song) const {
  std::vector<Snapshot> o;
  for (auto& s : fSnaps) if (s.song == song) o.push_back(s);
  return o;
}

Snapshot TimeMachine::add(const std::string& label, const std::string& data, double now) {
  Snapshot s;
  s.label = label;
  s.kind = label.rfind("Before", 0) == 0 ? "before" : "auto";
  return add(s, data, now);
}

Snapshot TimeMachine::add(Snapshot s, const std::string& data, double now) {
  s.hash = songHash(data);
  Snapshot* head = nullptr;
  for (auto& q : fSnaps) if (q.head && q.song == s.song) head = &q;
  if (head && head->hash == s.hash) {  // nothing changed since: the version there is keeps its place
    if (s.kind == "manual") { head->kind = "manual"; if (!s.label.empty()) head->label = s.label; saveIndex(); }
    return *head;
  }
  s.id = fNext++;
  s.time = now;
  if (s.node.empty()) s.node = nodeOf(now, s.hash);
  s.parent = head ? head->id : 0;
  std::string z, out = data;
  if (fm::zip::deflateRaw(data, z, 1)) out = kPacked + z;
  if (!writeFileAtomic(file(s.id), out)) return {};
  s.bytes = (double)out.size();
  if (head) head->head = false;
  s.head = true;
  fSnaps.push_back(s);
  prune();
  return s;
}

std::string TimeMachine::songHash(const std::string& data) {  // without the first line: a moved file is the same song
  const size_t nl = data.find('\n');
  return hashOf(nl == std::string::npos ? data : data.substr(nl + 1));
}

void TimeMachine::takeIn(const std::string& song, std::vector<Snapshot> found, const std::vector<std::string>& parents, const std::string& now, const std::string& hash) {
  std::set<std::string> there;
  for (auto& s : found) there.insert(s.node);
  std::vector<int> lost;  // the file was replaced by one without them
  for (auto& s : fSnaps) if (s.song == song && s.away && !there.count(s.node)) lost.push_back(s.id);
  for (int id : lost) drop(id);
  std::map<std::string, int> ids;
  bool head = false;
  for (auto& s : fSnaps) if (s.song == song) { ids[s.node] = s.id; head |= s.head; }
  std::vector<std::pair<int, std::string>> fresh;
  for (size_t i = 0; i < found.size(); ++i) {
    Snapshot& s = found[i];
    if (!ids.emplace(s.node, fNext).second) continue;
    s.id = fNext++;
    s.song = song;
    s.away = true;
    s.head = false;
    s.parent = 0;
    fresh.push_back({s.id, i < parents.size() ? parents[i] : std::string()});
    fSnaps.push_back(std::move(s));
  }
  for (auto& [id, up] : fresh) {
    auto it = ids.find(up);
    if (!up.empty() && it != ids.end() && it->second != id) get(id)->parent = it->second;
  }
  for (auto& [id, up] : fresh) {  // a damaged list may go round in a circle
    int at = id;
    for (size_t n = 0; at && n <= fSnaps.size(); ++n) { const Snapshot* q = get(at); at = q ? q->parent : 0; }
    if (at) get(id)->parent = 0;
  }
  std::stable_sort(fSnaps.begin(), fSnaps.end(), [](const Snapshot& a, const Snapshot& b) { return a.time < b.time; });
  int at = 0;
  if (auto it = ids.find(now); !now.empty() && it != ids.end()) at = it->second;
  else if (!head) for (auto& s : fSnaps) if (s.song == song) at = s.id;
  if (at) for (auto& s : fSnaps) if (s.song == song) s.head = s.id == at;
  if (at && !now.empty() && ids.count(now)) get(at)->hash = hash;
  prune();
}

bool TimeMachine::store(int id, const std::string& data) {
  Snapshot* s = get(id);
  if (!s) return false;
  std::string z, out = data;
  if (fm::zip::deflateRaw(data, z, 1)) out = kPacked + z;
  if (!writeFileAtomic(file(id), out)) return false;
  s->away = false;
  s->bytes = (double)out.size();
  saveIndex();
  return true;
}

bool TimeMachine::read(int id, std::string* data) const {
  if (const Snapshot* s = find(id); s && s->away) return fetch && fetch(*s, data);
  std::string d;
  if (!readFile(file(id), &d)) return false;
  if (d.rfind(kPacked, 0) != 0) { *data = std::move(d); return true; }
  data->clear();
  return fm::zip::inflateRawAny(std::string_view(d).substr(4), (size_t)2 << 30, *data);
}

void TimeMachine::change(const Snapshot& s) {
  Snapshot* q = get(s.id);
  if (!q) return;
  q->label = s.label;
  q->kind = s.kind;
  q->fav = s.fav;
  q->stars = s.stars;
  saveIndex();
}

void TimeMachine::drop(int id) {
  auto it = std::find_if(fSnaps.begin(), fSnaps.end(), [&](const Snapshot& s) { return s.id == id; });
  if (it == fSnaps.end()) return;
  const int up = it->parent;
  const bool head = it->head;
  std::error_code ec;
  std::filesystem::remove(file(id), ec);
  fSnaps.erase(it);
  for (auto& s : fSnaps) if (s.parent == id) s.parent = up;
  if (head) if (Snapshot* p = get(up)) p->head = true;
}
void TimeMachine::remove(int id) { drop(id); saveIndex(); }

void TimeMachine::setHead(int id) {
  const Snapshot* t = get(id);
  if (!t) return;
  const std::string song = t->song;
  for (auto& s : fSnaps) if (s.song == song) s.head = s.id == id;
  saveIndex();
}

void TimeMachine::moveSong(const std::string& from, const std::string& to) {
  if (from == to) return;
  bool any = false;
  for (auto& s : fSnaps) if (s.song == to && s.head) for (auto& q : fSnaps) if (q.song == from && q.head) s.head = false;
  for (auto& s : fSnaps) if (s.song == from) { s.song = to; any = true; }
  if (any) saveIndex();
}

void TimeMachine::prune() {
  std::set<std::string> songs;
  for (auto& s : fSnaps) songs.insert(s.song);
  for (const std::string& song : songs) {
    for (;;) {
      std::vector<const Snapshot*> L;
      std::map<int, int> kids;
      for (auto& s : fSnaps) if (s.song == song) { L.push_back(&s); if (s.parent) ++kids[s.parent]; }
      if ((int)std::count_if(L.begin(), L.end(), [](const Snapshot* s) { return !s->earlier; }) <= fKeep) break;
      const double now = L.back()->time;
      int out = 0;
      for (int pass = 0; pass < 2 && !out; ++pass) {  // first the plain ones, then the safety copies
        double best = 1e300;
        for (size_t i = 0; i + 1 < L.size(); ++i) {
          const Snapshot& s = *L[i];
          if (s.head || s.earlier || s.kind == "manual" || s.fav || s.stars || kids[s.id] > 1 || (s.kind == "before") != (pass == 1)) continue;
          // the gap it would leave, against how long ago it is: small = nobody misses it
          const double gap = (L[i + 1]->time - (i ? L[i - 1]->time : s.time)) / std::max(60.0, now - s.time);
          if (gap < best) { best = gap; out = s.id; }
        }
      }
      if (!out) break;  // everything left is there for a reason
      drop(out);
    }
  }
  saveIndex();
}

// ============================================================================================ the picture of a version

namespace {
SkColor hex(std::string_view s, SkColor fb) {
  if (s.size() != 7 || s[0] != '#') return fb;
  unsigned v = 0;
  if (std::sscanf(std::string(s.substr(1)).c_str(), "%x", &v) != 1) return fb;
  return 0xff000000 | v;
}
}  // namespace

bool sketchSong(const std::string& data, SongSketch& o) {
  const size_t nl = data.find('\n');
  fm::Value v;
  std::string err;
  if (nl == std::string::npos || !fm::json::read(std::string_view(data).substr(nl + 1), v, err) || !v.isObj()) return false;
  auto num = [](const fm::Value& x, double d = 0) { return x.isNum() ? x.num() : d; };
  o = {};
  o.bpm = num(v.get("bpm"), 120);
  fm::Value T = v.get("tracks"), P = v.get("sections");
  for (size_t i = 0; i < T.size(); ++i) {
    fm::Value t = T.at(i), C = t.get("clips");
    SongSketch::Track k{std::string(t.get("name").str()), hex(t.get("color").str(), 0xff888888), {}};
    for (size_t c = 0; c < C.size(); ++c) {
      fm::Value q = C.at(c), m = q.get("mute");
      SongSketch::Clip cl{num(q.get("start")), num(q.get("len"), 4), m.isBool() && m.boolean()};
      o.end = std::max(o.end, cl.start + cl.len);
      o.notes += (int)q.get("notes").size();
      ++o.clips;
      k.clips.push_back(cl);
    }
    o.tracks.push_back(std::move(k));
  }
  for (size_t i = 0; i < P.size(); ++i)
    o.parts.push_back({num(P.at(i).get("start")), num(P.at(i).get("len"), 4), hex(P.at(i).get("color").str(), 0xff4cc9f0)});
  return true;
}

// ============================================================================================ the window

namespace {
constexpr float kStep = 64, kPadX = 60, kLane = 46, kTop = 52;  // the web app's timeline measures
constexpr SkColor kLanes[] = {0xff3ecf8e, 0xffb583ff, 0xfff5c84c, 0xff4cc9f0, 0xffff7ac8, 0xffff9a3c, 0xff6fa8ff, 0xffff6b6b};
constexpr SkColor kNow = 0xff6fe6ae, kNamed = 0xfff5c84c, kSafe = 0xffff9a3c, kPicked = 0xff4cc9f0, kHeart = 0xffff5a8a;

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); p.setStrokeCap(SkPaint::kRound_Cap); return p; }
void put(SkCanvas* c, const std::string& s, float x, float y, const SkFont& f, SkColor col, int align = 0) {
  if (align) x -= utf8::width(f, s) * (align == 1 ? 0.5f : 1.f);
  utf8::draw(c, s, x, y, f, fill(col));
}
// at most n characters (not bytes)
std::string cut(const std::string& s, size_t n) {
  size_t i = 0, k = 0;
  while (i < s.size() && k < n) { ++i; while (i < s.size() && ((unsigned char)s[i] & 0xc0) == 0x80) ++i; ++k; }
  return i < s.size() ? s.substr(0, i) + "…" : s;
}

enum class Filter { All, Hearts, Stars };
bool shown(const Snapshot& s, Filter f) { return f == Filter::All || (f == Filter::Hearts ? s.fav : s.stars >= 3); }

// time runs left to right, evenly spaced; the line that leads to where the song is now is the main lane, every fork gets
// a lane of its own below
struct Tree {
  std::vector<Snapshot> all;    // oldest first
  std::map<int, int> at, lane;  // id -> place in `all`, lane
  std::map<int, int> kids;
  int lanes = 1;
  void build(std::vector<Snapshot> l) {
    all = std::move(l);
    std::stable_sort(all.begin(), all.end(), [](const Snapshot& a, const Snapshot& b) { return a.time != b.time ? a.time < b.time : a.id < b.id; });
    at.clear(); lane.clear(); kids.clear();
    lanes = 1;
    for (size_t i = 0; i < all.size(); ++i) at[all[i].id] = (int)i;
    for (auto& s : all) { if (!at.count(s.parent)) s.parent = 0; if (s.parent) ++kids[s.parent]; }
    std::set<int> main, taken;
    int q = all.empty() ? 0 : all.back().id;
    for (auto& s : all) if (s.head) q = s.id;
    while (q && main.insert(q).second) q = all[at[q]].parent;
    for (auto& s : all) {
      const int p = s.parent;
      int l;
      if (main.count(s.id)) l = 0;
      else if (p && !taken.count(p) && !main.count(p)) l = lane[p];
      else l = lanes++;
      if (p && (main.count(s.id) || l == lane[p])) taken.insert(p);
      lane[s.id] = l;
    }
  }
  const Snapshot* find(int id) const { auto it = at.find(id); return it == at.end() ? nullptr : &all[it->second]; }
};

class TmWindow;

class Timeline : public View {
 public:
  explicit Timeline(TmWindow* w) : fT(w) { height(230); clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint) override { pan(-(std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy)); return true; }
  void pan(float dx) { fX = std::clamp(fX - dx, 0.f, std::max(0.f, wide() - bounds().width())); invalidate(); }
  void show(int i, bool centre);  // the version at place i comes into view
  SkPoint dot(int id) const;      // where a version is, local
  std::string describe() const override { return "timeline"; }

 private:
  float wide() const;
  int hit(SkPoint p) const;
  TmWindow* fT;
  float fX = 0, fDownX = 0, fDownPan = 0;
  bool fDown = false, fMoved = false;
};

class Picture : public View {  // the song at the chosen moment
 public:
  explicit Picture(TmWindow* w) : fT(w) { grow().shrink(1); }
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "song picture"; }
 private:
  TmWindow* fT;
};

class DragBar : public View {  // the title row moves the window
 public:
  explicit DragBar(TmWindow* w) : fT(w) {}
  bool pointer(const PointerEvent& e, SkPoint) override;
  float cornerRadius() const override { return ui::winCorner(12); }  // the window's: its tab stands in this row
 private:
  TmWindow* fT;
  SkPoint fFrom{0, 0}, fAt{0, 0};
  bool fOn = false;
};
class Corner : public View {  // the bottom right corner sizes it
 public:
  explicit Corner(TmWindow* w) : fT(w) { width(16).height(14); tip = "Drag: size of the window"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    for (float d : {4.f, 8.f, 12.f}) c->drawLine(bounds().right() - d, bounds().bottom() - 2, bounds().right() - 2, bounds().bottom() - d, line(x.th.mut, 1));
  }
  bool pointer(const PointerEvent& e, SkPoint) override;
 private:
  TmWindow* fT;
  SkPoint fFrom{0, 0};
  SkSize fSize{0, 0};
  bool fOn = false;
};
class Chip : public View {  // "Now", "Named", "Fork"
 public:
  Chip(std::string t, SkColor c) : fText(std::move(t)), fC(c) { height(17).width(10 + 6.4f * fText.size()); }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(5), ui::ctlCorner(5)), fill(withAlpha(fC, 0.2f)));
    put(c, fText, bounds().centerX(), bounds().centerY() + 3.8f, x.text.inter(600, 10.5f), fC, 1);
  }
  std::string describe() const override { return fText; }
 private:
  std::string fText;
  SkColor fC;
};
class Mark : public View {  // the heart and the five stars
 public:
  Mark(const char* on, const char* off, bool lit, SkColor c, std::function<void()> f, std::string t) : fOn(on), fOff(off), fLit(lit), fC(c), fRun(std::move(f)) {
    width(26).height(26);
    tip = std::move(t);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkFont f = x.text.inter(400, 17);
    put(c, fLit ? fOn : fOff, bounds().centerX(), bounds().centerY() + 6, f, fLit ? fC : hovered() ? x.th.ink : x.th.mut, 1);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0) fRun();
    return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
  }
  std::string describe() const override { return tip; }
 private:
  const char *fOn, *fOff;
  bool fLit;
  SkColor fC;
  std::function<void()> fRun;
};

class TmWindow : public Box {
 public:
  TmWindow(TimeMachine& tm, TimeMachineHooks h) : Box(Box::Panel, ui::kWindowCorner, true), fTm(tm), fH(std::move(h)) {
    outset = 16;
    DragBar* head = add<DragBar>(this);
    head->row().alignItems(1).gap(10).padding(10, 14);
    auto* q = head->add<Button>("?");
    q->tip = "It saves itself: a dot appears a few seconds after you stop editing. Drag the timeline, use the slider or the "
             "arrow keys, and the picture shows that moment. Go back and carry on: a fork grows from there, nothing is lost. "
             "Enter goes back, 1 to 5 gives stars, H the heart.";
    head->add<Label>(fH.name, 2, Label::Mut);
    head->add<View>()->grow();
    fState = head->add<Label>("", 1, Label::Mut);
    head->add<Button>("Snapshot now", [this] { snap(); })->tip = "Save a named version right now";
    addWinTab(head, head, "Time Machine", [this] { close(); }, [this] {
      std::vector<ui::MenuItem> m{{"Snapshot now", [this] { snap(); }}, {"-"}};
      for (auto [n, k] : {std::pair<const char*, Filter>{"All versions", Filter::All}, {"Favourites", Filter::Hearts}, {"3 stars and more", Filter::Stars}}) {
        ui::MenuItem i{n, [this, k = k] { setFilter(k); }};
        i.check = true;
        i.checked = filter == k;
        m.push_back(std::move(i));
      }
      return m;
    });
    fLine = add<Timeline>(this);
    View* s = add<View>();
    s->row().alignItems(1).gap(10).padding(8, 14);
    s->add<Button>("◀", [this] { step(-1); })->tip = "Older version (←)";
    fSlider = s->add<Slider>(200.f);
    fSlider->grow().shrink(1);
    fSlider->tip = "Slide through the versions";
    fSlider->onChange = [this](float v) {
      if (order.empty()) return;
      pick(order[std::clamp((int)std::lround(v * (order.size() - 1)), 0, (int)order.size() - 1)], false);
    };
    s->add<Button>("▶", [this] { step(1); })->tip = "Newer version (→)";
    fWhen = s->add<Label>("", 1, Label::Lab, 600);
    fWhen->width(110);
    View* f = s->add<View>();
    f->row().gap(2);
    for (auto [n, k] : {std::pair<const char*, Filter>{"All", Filter::All}, {"♥ Favourites", Filter::Hearts}, {"★ 3+", Filter::Stars}}) {
      Filter kk = k;
      fFilters.push_back(f->add<Button>(n, [this, kk] { setFilter(kk); }));
    }
    View* b = add<View>();
    b->row().grow().shrink(1).alignItems(3);
    View* left = b->add<View>();
    left->grow().shrink(1).padding(12, 14).gap(6);
    fPic = left->add<Picture>(this);
    fPicText = left->add<Label>("", 1, Label::Mut);
    fInfo = b->add<ScrollView>();
    fInfo->width(290);
    fInfo->content()->padding(12, 14).gap(8);
    View* foot = add<View>();
    foot->row().justify(2);
    foot->add<Corner>(this);
  }

  void start(SkSize win) {
    SkRect r = SkRect::MakeEmpty();
    Json p = fH.place ? fH.place() : Json();
    if (p.a.size() == 4) r = SkRect::MakeXYWH((float)p.a[0].num(), (float)p.a[1].num(), (float)p.a[2].num(), (float)p.a[3].num());
    fSize = r.isEmpty() ? SkSize{std::min(1100.f, win.width() * 0.96f), std::min(700.f, win.height() * 0.92f)} : SkSize{r.width(), r.height()};
    fSize = {std::clamp(fSize.width(), 560.f, std::max(560.f, win.width() * 0.98f)), std::clamp(fSize.height(), 380.f, std::max(380.f, win.height() * 0.96f))};
    at = r.isEmpty() ? SkPoint{(win.width() - fSize.width()) / 2, (win.height() - fSize.height()) / 2}
                     : SkPoint{std::clamp(r.left(), 0.f, std::max(0.f, win.width() - 120)), std::clamp(r.top(), 0.f, std::max(0.f, win.height() - 60))};
    width(fSize.width()).height(fSize.height());
  }
  void opened() {
    focus();
    reload();
    wakeAt(now() + 1);
  }
  void move(SkPoint p, bool done) {
    SkSize w = window()->size();
    at = {std::clamp(p.x(), 0.f, std::max(0.f, w.width() - fSize.width())), std::clamp(p.y(), 0.f, std::max(0.f, w.height() - fSize.height()))};
    window()->placeLayer(this, at);
    if (done) keepPlace();
  }
  void size(SkSize s, bool done) {
    SkSize w = window()->size();
    fSize = {std::clamp(s.width(), 560.f, std::max(560.f, w.width() - at.x())), std::clamp(s.height(), 380.f, std::max(380.f, w.height() - at.y()))};
    width(fSize.width()).height(fSize.height());
    relayout();
    if (done) keepPlace();
  }
  SkSize sizeNow() const { return fSize; }
  SkPoint at{0, 0};

  // ---- the versions
  void reload() {
    fRev = fTm.rev;
    tree.build(fTm.listOf(fH.song));
    if (!tree.find(sel)) { sel = tree.all.empty() ? 0 : tree.all.back().id; for (auto& s : tree.all) if (s.head) sel = s.id; }
    refresh(true);
  }
  void pick(int id, bool centre) {
    if (id == sel) return;
    sel = id;
    fNaming = fRemoving = false;
    if (fH.moved) fH.moved();
    refresh(centre);
  }
  void step(int d) {
    if (order.empty()) return;
    auto it = std::find(order.begin(), order.end(), sel);
    int i = it == order.end() ? (int)order.size() - 1 : (int)(it - order.begin());
    pick(order[std::clamp(i + d, 0, (int)order.size() - 1)], false);
  }
  void setFilter(Filter f) {
    filter = f;
    int last = 0;
    bool in = false;
    for (auto& s : tree.all) if (shown(s, f)) { last = s.id; in |= s.id == sel; }
    if (last && !in) sel = last;
    refresh(true);
  }
  void snap() {
    if (fH.snapNow) fH.snapNow();
    sel = 0;
    reload();
  }
  void back(int id) {
    const Snapshot* s = tree.find(id);
    if (!s || s->head) return;
    std::string d;
    Snapshot q = *s;
    if (!fTm.read(id, &d)) { window()->notify("This version could not be read", 3); return; }
    if (fH.restore) fH.restore(q, d);
    sel = id;
    reload();
  }
  void close() { if (window()) window()->closeLayer(this); }

  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) {
      if (fNaming || fRemoving) { fNaming = fRemoving = false; later(); } else close();
      return true;
    }
    if (fNaming) return false;  // typing the name
    if (e.mods & (kPrimary | kAlt)) return false;
    if (e.key == Key::Left || e.key == Key::Right) { step(e.key == Key::Left ? -1 : 1); return true; }
    if (e.key == Key::Enter) { fDo = [this] { back(sel); }; wakeAt(now()); return true; }
    if (e.key >= Key::Num1 && e.key <= Key::Num5) { stars((int)e.key - (int)Key::Num1 + 1); return true; }
    if (e.key == Key::H || e.key == Key::F) { heart(); return true; }
    return false;
  }
  bool canFocus() const override { return true; }
  std::string describe() const override { return "Time Machine"; }

  void wake(double t) override {
    if (fDo) { auto f = std::move(fDo); fDo = nullptr; f(); }
    if (!window()) return;
    if (fLater) { fLater = false; info(); }
    if (fPicDue > 0 && t >= fPicDue - 1e-6) { fPicDue = 0; picture(); }
    if (fRev != fTm.rev) { if (fH.moved) fH.moved(); reload(); }
    state();
    wakeAt(now() + 1);  // a new version or a waiting change shows within a second
  }

  Tree tree;
  std::vector<int> order;  // the versions the filter shows, oldest first
  int sel = 0;
  Filter filter = Filter::All;
  SongSketch sketch;
  bool sketchOk = false;

 private:
  void keepPlace() {
    Json p = Json::array();
    for (float v : {at.x(), at.y(), fSize.width(), fSize.height()}) p.push((double)v);
    if (fH.setPlace) fH.setPlace(p);
  }
  void refresh(bool centre) {
    order.clear();
    for (auto& s : tree.all) if (shown(s, filter)) order.push_back(s.id);
    if (order.empty()) for (auto& s : tree.all) order.push_back(s.id);
    auto it = std::find(order.begin(), order.end(), sel);
    const float f = order.size() > 1 && it != order.end() ? float(it - order.begin()) / (order.size() - 1) : 1.f;
    if (std::fabs(fSlider->value() - f) > 1e-4f) fSlider->setValue(f);
    for (size_t i = 0; i < fFilters.size(); ++i) fFilters[i]->setOn((int)i == (int)filter);
    const Snapshot* s = tree.find(sel);
    fWhen->setText(s ? when(s->time, "%a %H:%M:%S") : "");
    if (s) fLine->show(tree.at[sel], centre);
    fLine->invalidate();
    state();
    later();
    fPicDue = now() + 0.09;  // while the slider runs only the last version is read
    wakeAt(fPicDue);
  }
  void later() { fLater = true; wakeAt(now()); }  // the details have the buttons that ask for this: built after they return
  void state() {
    const bool p = fH.pending && fH.pending();
    fState->setText(p ? "● Changes waiting to be saved" : tree.all.empty() ? "● Starting" : "● Everything is saved");
    fState->setRole(p ? Label::Accent : Label::Lab);
  }
  void picture() {
    std::string d;
    const Snapshot* s = tree.find(sel);
    sketchOk = s && fTm.read(s->id, &d) && sketchSong(d, sketch);
    if (!s) fPicText->setText("Pick a moment on the timeline.");
    else if (!sketchOk) fPicText->setText("This version could not be read");
    else
      fPicText->setText(std::to_string(sketch.tracks.size()) + " tracks · " + std::to_string((int)std::lround(sketch.bpm)) + " BPM · " +
                        std::to_string((int)std::lround(sketch.end / 4)) + " bars" + (s->head ? " · this is now" : ""));
    fPic->invalidate();
  }
  void heart() { if (const Snapshot* s = tree.find(sel)) { Snapshot q = *s; q.fav = !q.fav; fTm.change(q); reload(); } }
  void stars(int n) { if (const Snapshot* s = tree.find(sel)) { Snapshot q = *s; q.stars = q.stars == n ? 0 : n; fTm.change(q); reload(); } }

  void info() {
    View* c = fInfo->content();
    c->clearChildren();
    const Snapshot* sp = tree.find(sel);
    if (!sp) {
      c->add<Label>("No versions yet. The first one is saved a moment after you change the song.", 2, Label::Mut)->lines(4);
      relayout();
      return;
    }
    const Snapshot s = *sp;
    const int kids = tree.kids[s.id];
    int tips = 0;
    for (auto& q : tree.all) if (!tree.kids.count(q.id)) ++tips;
    View* chips = c->add<View>();
    chips->row().gap(5);
    if (s.head) chips->add<Chip>("Now", kNow);
    else if (s.kind == "manual") chips->add<Chip>("Named", kNamed);
    else if (s.kind == "before") chips->add<Chip>("Safety copy", kSafe);
    if (kids > 1) chips->add<Chip>("Fork", 0xffc9a8ff);
    const std::string title = !s.label.empty() ? s.label : s.kind == "open" ? "Song opened" : s.kind == "before" ? "Before going back" : s.kind == "save" ? "Saved" : "Automatic save";
    c->add<Label>(title, 3, Label::Ink, 600)->lines(2);
    c->add<Label>(when(s.time, "%d %b %Y, %H:%M:%S") + " · " + agoText(unixTime() - s.time), 1, Label::Mut)->lines(2);
    View* rate = c->add<View>();
    rate->row().alignItems(1);
    auto act = [this](std::function<void()> f) { return [this, f] { fDo = f; wakeAt(now()); }; };
    rate->add<Mark>("♥", "♡", s.fav, kHeart, act([this] { heart(); }), s.fav ? "Remove from favourites" : "Add to favourites");
    for (int k = 1; k <= 5; ++k)
      rate->add<Mark>("★", "☆", s.stars >= k, kNamed, act([this, k] { stars(k); }),
                      std::to_string(k) + (k > 1 ? " stars" : " star") + (s.stars == k ? " (click again to clear)" : ""));
    auto fact = [&](const std::string& k, const std::string& v) {
      View* r = c->add<View>();
      r->row().gap(10);
      r->add<Label>(k, 2, Label::Mut)->width(76);
      r->add<Label>(v, 2, Label::Lab)->lines(2).grow().shrink(1);
    };
    if (s.tracks >= 0) {
      fact("Contains", std::to_string(s.tracks) + " tracks, " + std::to_string(s.clips) + " clips" + (s.notes ? ", " + std::to_string(s.notes) + " notes" : ""));
      fact("Tempo", std::to_string((int)std::lround(s.bpm)) + " BPM");
    }
    fact("Size", s.away ? "In the song file" : s.bytes > 1024 ? std::to_string((int)std::lround(s.bytes / 1024)) + " KB" : std::to_string((int)s.bytes) + " B");
    if (kids > 1) fact("Branches", std::to_string(kids) + " continue from here");
    if (tips > 1) fact("Branch ends", std::to_string(tips) + " in this song");
    if (s.head) c->add<Label>("This is the version you are working on.", 1, Label::Mut)->lines(2);
    else c->add<Button>("Go back to this moment", act([this] { back(sel); }))->setOn(true);
    c->add<Button>("Open as a separate project", act([this, s] {
      std::string d;
      if (!fTm.read(s.id, &d)) { window()->notify("This version could not be read", 3); return; }
      if (fH.copy) { auto f = fH.copy; close(); f(s, d); }
    }));
    if (fNaming) {
      TextField* t = c->add<TextField>(s.kind == "manual" ? s.label : "", "Name of this version", 250);
      auto done = [this, s](const std::string& n) {
        Snapshot q = s;
        q.label = utf8::cut(n, 80);
        q.kind = n.empty() ? "auto" : "manual";
        fNaming = false;
        fDo = [this, q] { fTm.change(q); focus(); reload(); };
        wakeAt(now());
      };
      t->onEnter = done;
      c->add<Button>("Keep the name", [done, t] { done(t->value()); });
      t->focus();
    } else c->add<Button>(s.kind == "manual" && !s.label.empty() ? "Rename…" : "Name this version…", act([this] { fNaming = true; later(); }));
    if (!s.head) {
      if (fRemoving) {
        c->add<Label>("It is taken out of the timeline. Versions after it stay and connect to the one before it.", 1, Label::Mut)->lines(3);
        View* r = c->add<View>();
        r->row().gap(6);
        r->add<Button>("Keep it", act([this] { fRemoving = false; later(); }));
        r->add<Button>("Remove", act([this, s] { fRemoving = false; fTm.remove(s.id); sel = s.parent; reload(); }))->setOn(true);
      } else c->add<Button>("Remove this version", act([this] { fRemoving = true; later(); }));
      c->add<Label>("Going back saves the present first. Change something afterwards and a new fork grows from this point.", 1, Label::Mut)->lines(4);
    }
    relayout();
  }

  TimeMachine& fTm;
  TimeMachineHooks fH;
  Timeline* fLine;
  Slider* fSlider;
  Picture* fPic;
  Label *fState, *fWhen, *fPicText;
  ScrollView* fInfo;
  std::vector<Button*> fFilters;
  SkSize fSize{0, 0};
  uint64_t fRev = 0;
  double fPicDue = 0;
  bool fLater = false, fNaming = false, fRemoving = false;
  std::function<void()> fDo;
};

float Timeline::wide() const { return kPadX * 2 + 40 + kStep * std::max(0, (int)fT->tree.all.size() - 1); }
SkPoint Timeline::dot(int id) const {
  auto i = fT->tree.at.find(id), l = fT->tree.lane.find(id);
  if (i == fT->tree.at.end()) return {-1, -1};
  return {kPadX + i->second * kStep - fX, kTop + l->second * kLane};
}
void Timeline::show(int i, bool centre) {
  const float x = kPadX + i * kStep, w = bounds().width() > 1 ? bounds().width() : fT->sizeNow().width();
  if (centre) fX = x - w * 0.6f;
  else if (x - fX < 60 || x - fX > w - 60) fX = x - w / 2;
  fX = std::clamp(fX, 0.f, std::max(0.f, wide() - w));
}
int Timeline::hit(SkPoint p) const {
  for (auto& s : fT->tree.all) {
    SkPoint d = dot(s.id);
    if (std::hypot(d.x() - p.x(), d.y() - p.y()) <= 20) return s.id;
  }
  return 0;
}
bool Timeline::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0 && e.kind != PointerEvent::Move) return false;
  if (e.kind == PointerEvent::Down) { fDown = true; fMoved = false; fDownX = p.x(); fDownPan = fX; return true; }
  if (e.kind == PointerEvent::Move && fDown) {
    if (std::fabs(p.x() - fDownX) > 3) fMoved = true;
    if (fMoved) { fX = fDownPan; pan(p.x() - fDownX); }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    const int id = fMoved ? 0 : hit(p);
    if (id) { fT->pick(id, false); if (e.clicks >= 2) fT->back(id); }
    return true;
  }
  return false;
}

void Timeline::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const Tree& T = fT->tree;
  c->drawRect(b, fill(ui::wellBody(0xff12141b)));
  c->drawLine(0, b.bottom() - 0.5f, b.right(), b.bottom() - 0.5f, line(ui::cardEdge(0x14ffffff), 1));
  if (T.all.empty()) {
    put(c, "No versions yet. The first one is saved a moment after you change the song.", b.centerX(), b.centerY(), x.text.inter(400, 12), x.th.mut, 1);
    return;
  }
  const int n = (int)T.all.size();
  const int i0 = std::max(0, (int)((fX - kPadX) / kStep) - 1), i1 = std::min(n - 1, (int)((fX + b.width() - kPadX) / kStep) + 1);
  // days and hours along the top
  const std::string today = when(unixTime(), "%Y%j");
  std::string day = i0 ? when(T.all[i0 - 1].time, "%Y%j") : "", hour = i0 ? when(T.all[i0 - 1].time, "%Y%j%H") : "";
  for (int i = i0; i <= i1; ++i) {
    const double t = T.all[i].time;
    const std::string d = when(t, "%Y%j"), h = when(t, "%Y%j%H");
    const float lx = kPadX + i * kStep - fX - kStep / 2;
    if (d != day) {
      SkPaint p = line(0x1effffff, 1);
      const SkScalar iv[] = {3, 5};
      p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
      c->drawLine(lx, 8, lx, b.bottom(), p);
      put(c, d == today ? "Today" : when(t, "%a %d %b"), lx + 6, 18, x.text.inter(x.th.flat ? 600 : 700, 11), x.th.flat ? x.th.ink : 0xff9fe6ff);
    } else if (h != hour) c->drawLine(lx, 24, lx, b.bottom(), line(0x0dffffff, 1));
    day = d;
    hour = h;
  }
  // lines from each version to the one it grew from
  for (auto& s : T.all) {
    if (!s.parent) continue;
    const SkPoint a = dot(s.parent), z = dot(s.id);
    if (std::max(a.x(), z.x()) < -10 || std::min(a.x(), z.x()) > b.right() + 10) continue;
    SkPaint p = line(withAlpha(kLanes[T.lane.at(s.id) % 8], 0.85f), 3);
    if (a.y() == z.y()) c->drawLine(a.x(), a.y(), z.x(), z.y(), p);
    else {
      SkPathBuilder q;
      q.moveTo(a);
      q.cubicTo({a.x() + kStep * 0.7f, a.y()}, {z.x() - kStep * 0.8f, z.y()}, z);
      c->drawPath(q.detach(), p);
    }
  }
  if (const Snapshot* s = T.find(fT->sel)) {  // the needle
    const float sx = dot(s->id).x();
    c->drawLine(sx, 8, sx, b.bottom(), line(withAlpha(ui::accentInk(kPicked), 0.45f), 2));
    SkPathBuilder q;
    q.moveTo(sx - 7, 0); q.lineTo(sx + 7, 0); q.lineTo(sx, 9); q.close();
    c->drawPath(q.detach(), fill(ui::accentInk(kPicked)));
  }
  const SkFont small = x.text.inter(700, 9), mono = x.text.inter(400, 10);
  for (int i = i0; i <= i1; ++i) {
    const Snapshot& s = T.all[i];
    const SkPoint p = dot(s.id);
    const bool sel = s.id == fT->sel, fork = T.kids.count(s.id) && T.kids.at(s.id) > 1;
    const float a = shown(s, fT->filter) ? 1.f : 0.25f;
    const SkColor col = withAlpha(s.kind == "manual" ? kNamed : s.kind == "before" ? kSafe : kLanes[T.lane.at(s.id) % 8], a);
    if (s.head) c->drawCircle(p, 12, line(withAlpha(kLanes[0], a), 2.5f));
    if (sel) c->drawCircle(p, s.head ? 16 : 12, line(ui::accentInk(kPicked), 2));
    if (s.kind == "manual") {
      SkPathBuilder q;
      for (int k = 0; k < 10; ++k) {
        const float r = k % 2 ? 3.6f : 8.5f, w = (float)(k * M_PI / 5 - M_PI / 2);
        const SkPoint v{p.x() + r * std::cos(w), p.y() + r * std::sin(w)};
        if (k) q.lineTo(v); else q.moveTo(v);
      }
      q.close();
      c->drawPath(q.detach(), fill(col));
    } else {
      c->drawCircle(p, fork ? 8 : 7, fill(ui::wellBody(0xff111219)));
      c->drawCircle(p, fork ? 6 : 5, fill(col));
    }
    if (s.fav) put(c, "♥", p.x() + 14, p.y() - 8, x.text.inter(400, 11), withAlpha(kHeart, a), 1);
    put(c, when(s.time, "%H:%M"), p.x(), p.y() + 24, mono, sel ? 0xffe6f6ff : withAlpha(x.th.mut, a), 1);
    if (s.stars) { std::string st; for (int k = 0; k < s.stars; ++k) st += "★"; put(c, st, p.x(), p.y() + 34, x.text.inter(400, 8), withAlpha(kNamed, a), 1); }
    if (s.head) put(c, "Now", p.x(), p.y() - 19, small, kNow, 1);
    else if (!s.label.empty() && s.kind != "save" && s.label.rfind("Snapshot ", 0) != 0) put(c, cut(s.label, 12), p.x(), p.y() - 16, x.text.inter(500, 9.5f), withAlpha(kNamed, a), 1);
  }
  // the lanes' names stay at the left edge
  for (int l = 0; l < T.lanes; ++l) {
    const float y = kTop + l * kLane;
    if (y > b.bottom()) break;
    const std::string nm = l ? "Fork " + std::to_string(l) : "Main";
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(4, y - 8, 12 + utf8::width(small, nm), 15), ui::ctlCorner(4), ui::ctlCorner(4)), fill(ui::wellBody(0xd012141b)));
    put(c, nm, 8, y + 3.5f, small, withAlpha(l ? kLanes[l % 8] : kNow, 0.8f));
  }
}

void Picture::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  c->drawRRect(SkRRect::MakeRectXY(b, ui::cardCorner(8), ui::cardCorner(8)), fill(ui::wellBody(0xff0c0d12)));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::cardCorner(8), ui::cardCorner(8)), line(ui::cardEdge(0x14ffffff), 1));
  if (!fT->sketchOk) return;
  const SongSketch& S = fT->sketch;
  const int n = std::min(24, (int)S.tracks.size());
  const float pad = 8, names = std::min(110.f, b.width() * 0.22f), rh = std::clamp((b.height() - pad * 2) / std::max(1, n), 6.f, 26.f);
  const float bx = pad + names, bw = b.width() - bx - pad;
  c->save();
  c->clipRect(b);
  for (double q = 0; q <= S.end; q += 16) c->drawRect(SkRect::MakeXYWH(bx + (float)(q / S.end) * bw, pad, 1, n * rh), fill(0x0dffffff));
  for (auto& s : S.parts)
    c->drawRect(SkRect::MakeXYWH(bx + (float)(s.start / S.end) * bw, pad - 4, std::max(1.f, (float)(s.len / S.end) * bw), 3), fill(withAlpha(s.color, 0.5f)));
  const SkFont f = x.text.inter(400, std::min(11.f, rh - 3));
  for (int i = 0; i < n; ++i) {
    const auto& t = S.tracks[i];
    const float y = pad + i * rh;
    c->drawRect(SkRect::MakeXYWH(pad, y + 1, 3, rh - 2), fill(t.color));
    if (rh >= 11) put(c, cut(t.name, 15), pad + 8, y + rh / 2 + 4, f, x.th.lab);
    for (auto& k : t.clips)
      c->drawRect(SkRect::MakeXYWH(bx + (float)(k.start / S.end) * bw, y + 1.5f, std::max(1.5f, (float)(k.len / S.end) * bw - 0.5f), rh - 3), fill(withAlpha(t.color, k.mute ? 0.25f : 0.75f)));
  }
  c->restore();
}

bool DragBar::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down && e.button == 0) { fOn = true; fFrom = {e.x, e.y}; fAt = fT->at; return true; }
  if (!fOn) return false;
  fT->move({fAt.x() + e.x - fFrom.x(), fAt.y() + e.y - fFrom.y()}, e.kind == PointerEvent::Up);
  if (e.kind == PointerEvent::Up) fOn = false;
  return true;
}
bool Corner::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down && e.button == 0) { fOn = true; fFrom = {e.x, e.y}; fSize = fT->sizeNow(); return true; }
  if (!fOn) return false;
  fT->size({fSize.width() + e.x - fFrom.x(), fSize.height() + e.y - fFrom.y()}, e.kind == PointerEvent::Up);
  if (e.kind == PointerEvent::Up) fOn = false;
  return true;
}
}  // namespace

View* openTimeMachine(Window& w, TimeMachine& tm, TimeMachineHooks hooks) {
  for (View* l : w.layers())
    if (l->describe() == "Time Machine") { if (w.bringBack(l)) return l; w.closeLayer(l); return nullptr; }  // its button again closes it
  auto box = std::make_unique<TmWindow>(tm, std::move(hooks));
  TmWindow* b = box.get();
  b->start(w.size());
  w.openLayer(std::move(box), b->at, false, false);
  b->opened();
  return b;
}

}  // namespace fn::frame
