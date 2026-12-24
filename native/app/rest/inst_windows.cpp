// Fortuan Native: two windows of the instruments, as in the old web app. Zones of the Sampler: samples on their own keys and
// velocities, taking turns where they share a range. The wavetable editor of Wavetable and Ballistic: the song's own tables,
// imported from audio or copied, drawn by hand. Both stay on their track, follow undo, and draw only when something changed.
#include <algorithm>
#include <cmath>
#include <filesystem>

#include "arrange/arrange.h"
#include "devices/cast.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/inst_sound.h"
#include "devices/wave_table.h"
#include "edits.h"
#include "files/audio.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPaint.h"
#include "pianoroll/note_ops.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "song/engine.h"

namespace fn::rest {
namespace fs = std::filesystem;
using fm::Value;
namespace wave = dev::wave;

namespace {
SkPaint fillOf(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lineOf(SkColor c, float w) { SkPaint p = fillOf(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
SkColor faded(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::lround(255 * a)); }
std::string cutText(const std::string& s, size_t n) {
  size_t k = std::min(s.size(), n);
  while (k > 0 && k < s.size() && (s[k] & 0xC0) == 0x80) --k;  // not inside a UTF-8 character
  return s.substr(0, k);
}
std::string stemOf(const std::string& path) { const auto u = fs::u8path(path).stem().u8string(); return std::string(u.begin(), u.end()); }
std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// text that counts when Enter is pressed or the field is left
class Entry : public ui::TextField {
 public:
  Entry(const std::string& text, const std::string& name, float w) : TextField(text, name, w), fWas(text) { onEnter = [this](const std::string&) { take(); }; }
  std::function<void(const std::string&)> onDone;
  void focusChanged() override { TextField::focusChanged(); if (!focused()) take(); }
 private:
  void take() {
    if (value() == fWas) return;
    fWas = value();
    if (onDone) onDone(fWas);
  }
  std::string fWas;
};

// a sheet of one track's instrument: made anew at the next frame after a change, never inside a click
class TrackSheet : public Sheet {
 public:
  TrackSheet(AppCore& app, const std::string& title, float w, std::string track) : Sheet(title, w), fApp(app), fTrack(std::move(track)) { note->setHidden(true); }
  void later() { fFill = true; wakeAt(now()); }
  virtual void songChanged() = 0;
  int track() const { song::Song* S = songOf(fApp); return S ? S->trackIndex(fTrack) : -1; }
  Value inst() const { const int t = track(); return t < 0 ? Value() : songOf(fApp)->trackValue(t).get("inst"); }

 protected:
  virtual void fill() = 0;
  // the instrument plays a note for a moment (after: seconds to wait, while the engine takes a new sound)
  void hear(int pitch, double vel, double after = 0) {
    quiet();
    fNote = pitch;
    fVel = vel;
    fAt = -1;
    fWait = after;
    wakeAt(now());
  }
  void quiet() {
    if (fOn) if (auto* A = fApp.arrangement()) A->engine().note(fTrack, false, fNote, 0);
    fOn = false;
    fNote = -1;
  }
  void wake(double t) override {
    if (fFill) { fFill = false; fill(); relayout(); invalidate(); }
    if (fNote < 0) return;
    if (fAt < 0) fAt = t + fWait;  // counted from the first frame after the click
    if (t >= fAt && !fOn) {
      fOn = true;
      fApp.arrangement()->engine().note(fTrack, true, fNote, (float)fVel);
      fAt = t + 1.2;
    } else if (t >= fAt) {
      quiet();
      return;
    }
    wakeAt(fAt);
  }
  // what the dock still holds of a dial move goes first, or it would write over the edit
  song::Song* ready() { fApp.devicesDock()->flush(); return songOf(fApp); }
  AppCore& fApp;
  std::string fTrack;

 private:
  bool fFill = false, fOn = false;
  int fNote = -1;
  double fVel = .8, fAt = -1, fWait = 0;
};

// ================================================================================================= the Sampler's zones
struct Zone { std::string name, file, builtIn; int lo = 0, hi = 127, root = 60, vlo = 1, vhi = 127; };
std::vector<Zone> zonesOf(const Value& inst) {
  std::vector<Zone> o;
  const Value Z = inst.get("npz");
  auto n = [](const Value& v, int d) { return v.isNum() ? std::clamp((int)std::lround(v.num()), 0, 127) : d; };
  for (size_t i = 0; i < Z.size(); ++i) {
    const Value z = Z.at(i);
    o.push_back({std::string(z.get("name").str()), std::string(z.get("f").str()), std::string(z.get("b").str()), n(z.get("lo"), 0), n(z.get("hi"), 127),
                 n(z.get("root"), 60), std::max(1, n(z.get("vlo"), 1)), n(z.get("vhi"), 127)});
    if (o.back().name.empty()) o.back().name = "Zone " + std::to_string(i + 1);
  }
  return o;
}
Value zonesValue(const std::vector<Zone>& zs) {
  std::vector<Value> o;
  for (auto& z : zs) {
    fm::ObjBuilder b;
    if (!z.file.empty()) b.set(fm::key("f"), Value::str(z.file));
    if (!z.builtIn.empty()) b.set(fm::key("b"), Value::str(z.builtIn));
    b.set(fm::key("lo"), Value::num(z.lo));
    b.set(fm::key("hi"), Value::num(z.hi));
    b.set(fm::key("root"), Value::num(z.root));
    b.set(fm::key("vlo"), Value::num(z.vlo));
    b.set(fm::key("vhi"), Value::num(z.vhi));
    b.set(fm::key("name"), Value::str(z.name));
    o.push_back(b.build());
  }
  return fm::makeArr(std::move(o));
}
bool sameRange(const Zone& a, const Zone& b) { return a.lo == b.lo && a.hi == b.hi && a.vlo == b.vlo && a.vhi == b.vhi; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
// a note name at s[i] ("C#3"): its class and octave; returns how many characters, 0 = none
size_t noteAt(const std::string& s, size_t i, int& pc, int& oct) {
  static const int kPc[7] = {9, 11, 0, 2, 4, 5, 7};
  const size_t from = i;
  if (i >= s.size()) return 0;
  const char c = s[i] >= 'a' ? (char)(s[i] - 32) : s[i];
  if (c < 'A' || c > 'G') return 0;
  pc = kPc[c - 'A'];
  if (++i < s.size() && (s[i] == '#' || s[i] == 'b')) pc += s[i++] == '#' ? 1 : -1;
  const bool minus = i < s.size() && s[i] == '-';
  if (minus) ++i;
  if (i >= s.size() || !isDigit(s[i])) return 0;
  oct = (s[i] - '0') * (minus ? -1 : 1);
  return i + 1 - from;
}

class KeyMap : public View {  // keys across, velocity up
 public:
  KeyMap() { height(130); tip = "Keys across, velocity up. Click a zone to select it and hear it."; }
  std::vector<Zone> zones;
  int sel = -1;
  std::function<void(int pitch, int vel, int zone)> onPress;
  std::string describe() const override { return "zones on the keys"; }
  static constexpr int kLow = 24, kKeys = 85;
  float x(double p) const { return (float)((p - kLow) / kKeys) * bounds().width(); }
  float y(double v) const { return bounds().height() * (float)(1 - v / 127); }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    const int pitch = std::clamp(kLow + (int)std::floor(p.x() / std::max(1.f, bounds().width()) * kKeys), 0, 127);
    const int vel = std::clamp((int)std::lround((1 - p.y() / std::max(1.f, bounds().height())) * 127), 1, 127);
    int k = -1;
    for (int i = (int)zones.size() - 1; i >= 0 && k < 0; --i)
      if (pitch >= zones[i].lo && pitch <= zones[i].hi && vel >= zones[i].vlo && vel <= zones[i].vhi) k = i;
    if (onPress) onPress(pitch, vel, k);
    return true;
  }
  void paint(SkCanvas* c, const Ctx& t) override {
    const SkRect b = bounds();
    c->drawRRect(SkRRect::MakeRectXY(b, 8, 8), fillOf(t.th.panel));
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, 8, 8), true);
    for (int p = kLow; p <= kLow + kKeys - 1; p += 12) {
      c->drawRect(SkRect::MakeXYWH(std::round(x(p)), 0, 1, b.height()), fillOf(faded(t.th.ink, .14f)));
      drawText(c, t, pr::noteName(p), x(p) + 3, b.height() - 4, 10, faded(t.th.ink, .5f));
    }
    for (size_t i = 0; i < zones.size(); ++i) {
      const Zone& z = zones[i];
      int count = 0;
      bool first = true, on = false;
      for (size_t j = 0; j < zones.size(); ++j)
        if (sameRange(zones[j], z)) { ++count; on |= (int)j == sel; if (j < i) first = false; }
      if (!first) continue;
      const SkRect r = SkRect::MakeLTRB(x(z.lo), y(z.vhi), x(z.hi + 1), y(z.vlo - 1));
      c->drawRect(r, fillOf(faded(colour(z), on ? .55f : .32f)));
      c->drawRect(r.makeInset(.5f, .5f), lineOf(on ? 0xfff5c84c : faded(colour(z), .8f), on ? 2.f : 1.f));
      c->drawRect(SkRect::MakeXYWH(x(z.root + .5) - 1, r.bottom() - 6, 2, 6), fillOf(t.th.ink));
      if (count > 1) drawText(c, t, "\xC3\x97" + std::to_string(count), std::max(0.f, r.left()) + 4, r.top() + 12, 10, t.th.ink);
    }
    c->restore();
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), 8, 8), lineOf(faded(t.th.ink, .1f), 1));
  }
  static SkColor colour(const Zone& z) {
    const float hsv[3] = {(float)((z.root * 29) % 360), .55f, .9f};
    return SkHSVToColor(hsv);
  }
};

class Dot : public View {
 public:
  explicit Dot(SkColor c) : fC(c) { width(10).height(10); shrink(0); }
  void paint(SkCanvas* c, const Ctx&) override { c->drawCircle(5, 5, 5, fillOf(fC)); }
 private:
  SkColor fC;
};
class ZoneRow : public View {
 public:
  bool on = false;
  std::function<void()> onSelect;
  std::string describe() const override { return "zone"; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0 || !onSelect) return false;
    onSelect();
    return true;
  }
  void paint(SkCanvas* c, const Ctx&) override { if (on) c->drawRRect(SkRRect::MakeRectXY(bounds(), 6, 6), fillOf(0x1af5c84c)); }
};

class ZonesSheet : public TrackSheet {
 public:
  ZonesSheet(AppCore& app, const std::string& track) : TrackSheet(app, "Sampler zones", 760, track) { body->gap(8); }
  std::string describe() const override { return "Sampler zones"; }
  void songChanged() override {
    const Value I = inst();
    if (I.get("preset").str() != "sampler") { quiet(); close(); return; }
    if (I.get("npz").sameNode(fSeen.get("npz")) && I.get("zrr").str() == fSeen.get("zrr").str()) return;
    later();
  }
  void start() { if (inst().get("npz").size()) fSel = 0; fill(); }

 private:
  // one undo step; f changes the list (false: nothing happened)
  bool edit(const char* label, const std::function<bool(std::vector<Zone>&)>& f) {
    song::Song* S = ready();
    std::vector<Zone> zs = zonesOf(inst());
    if (!S || !f(zs)) return false;
    fSel = std::clamp(fSel, -1, (int)zs.size() - 1);
    S->editTrack(track(), label, [&](Value& t) {
      t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("npz"), zonesValue(zs)));
      return true;
    });
    ensureZoneFiles(*S);
    fApp.arrangement()->edited(true);
    later();
    return true;
  }
  void addFiles(std::vector<std::string> paths) {
    song::Song* S = ready();
    if (!S || track() < 0 || paths.empty()) return;
    std::sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) { return byNumber(a, b); });
    std::vector<Zone> add;
    int noName = 0;
    for (auto& p : paths) {
      files::Pcm pcm;
      std::string err;
      if (!files::readAudio(p, pcm, err)) continue;
      Zone z;
      z.file = S->addAudio(pcm.L, pcm.R, pcm.sr, err);
      if (z.file.empty()) continue;
      const std::string stem = stemOf(p);
      z.name = cutText(stem, 28);
      const int root = zoneRootFromName(stem);
      if (root < 0) ++noName;
      z.root = root < 0 ? 60 : root;
      add.push_back(z);
    }
    if (add.empty()) { fMsg = "Could not read those files. Try WAV or MP3."; later(); return; }
    fMsg = std::to_string(add.size()) + (add.size() > 1 ? " samples added" : " sample added") +
           (noName ? "; " + std::to_string(noName) + " without a note name in the file name got the root " + pr::noteName(60) + " (they take turns as round robin)" : "") + ".";
    edit("Add samples", [&](std::vector<Zone>& zs) {
      zs.insert(zs.end(), add.begin(), add.end());
      spread(zs);
      fSel = (int)zs.size() - 1;
      return true;
    });
  }
  static bool byNumber(const std::string& a, const std::string& b) {  // "Kick 2" before "Kick 10"
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
      if (isDigit(a[i]) && isDigit(b[j])) {
        const size_t i0 = i, j0 = j;
        while (i < a.size() && isDigit(a[i])) ++i;
        while (j < b.size() && isDigit(b[j])) ++j;
        const double x = std::atof(a.substr(i0, i - i0).c_str()), y = std::atof(b.substr(j0, j - j0).c_str());
        if (x != y) return x < y;
        continue;
      }
      if (a[i] != b[j]) return a[i] < b[j];
      ++i, ++j;
    }
    return a.size() - i < b.size() - j;
  }
  static void spread(std::vector<Zone>& zs) {  // each root's keys end halfway to the next root
    std::vector<int> R;
    for (auto& z : zs) R.push_back(z.root);
    std::sort(R.begin(), R.end());
    R.erase(std::unique(R.begin(), R.end()), R.end());
    for (auto& z : zs) {
      const size_t i = std::find(R.begin(), R.end(), z.root) - R.begin();
      z.lo = i == 0 ? 0 : (R[i - 1] + z.root) / 2 + 1;
      z.hi = i + 1 == R.size() ? 127 : (z.root + R[i + 1]) / 2;
    }
  }
  void select(int i) { if (i != fSel) { fSel = i; later(); } }
  void set(int i, int what, const std::string& text) {
    edit("Edit a zone", [&](std::vector<Zone>& zs) {
      if (i >= (int)zs.size()) return false;
      Zone& z = zs[i];
      const std::string t = trimmed(text);
      if (what == 0) { if (!t.empty()) z.name = cutText(t, 28); return true; }
      int* f = what == 1 ? &z.lo : what == 2 ? &z.hi : what == 3 ? &z.root : what == 4 ? &z.vlo : &z.vhi;
      if (what <= 3) { const int n = noteFromText(t); if (n >= 0) *f = n; }
      else if (const int v = std::atoi(t.c_str())) *f = std::clamp(v, 1, 127);
      if (z.lo > z.hi) std::swap(z.lo, z.hi);
      if (z.vlo > z.vhi) std::swap(z.vlo, z.vhi);
      return true;
    });
    later();  // a text that says nothing goes back to what it was
  }
  void addCurrent() {
    const Value I = inst();
    std::string id(I.get("buf").str());
    const dev::DeviceDef* d = dev::Catalog::get().inst("sampler");
    if (id.empty()) id = "@choir";
    if (id == "@load") { fApp.ui().notify("This Sampler has no sample yet.", 0); return; }
    Zone z;
    z.name = "Sample";
    (id[0] == '@' ? z.builtIn : z.file) = id;
    if (const auto* ch = d ? d->choice("buf") : nullptr) for (auto& [v, l] : ch->opts) if (v == id) z.name = l;
    if (id[0] != '@' && fApp.devicesDock()->samples) for (auto& [v, l] : fApp.devicesDock()->samples()) if (v == id) z.name = cutText(l, 28);
    fMsg.clear();
    edit("Add the current sample", [&](std::vector<Zone>& zs) { zs.push_back(z); fSel = (int)zs.size() - 1; spread(zs); return true; });
  }
  void fill() override {
    const float at = fScroll ? fScroll->offset() : 0;
    fScroll = nullptr;
    body->clearChildren();
    fSeen = inst();
    const std::vector<Zone> zs = zonesOf(fSeen);
    fSel = std::clamp(fSel, -1, (int)zs.size() - 1);
    auto* map = body->add<KeyMap>();
    map->zones = zs;
    map->sel = fSel;
    map->onPress = [this](int p, int v, int k) { if (k >= 0) select(k); hear(p, v / 127.); };
    if (!fMsg.empty()) body->add<ui::Label>(fMsg, 1, ui::Label::Mut)->lines(2);
    if (zs.empty())
      body->add<ui::Label>("No zones yet. Add samples: each plays on its own keys and velocities, and the same range twice takes turns (round robin). "
                           "Note names follow the piano roll (" + pr::noteName(60) + " is the note 60).", 1, ui::Label::Mut)->lines(3);
    else rows(zs, at);
    View* foot = body->add<View>();
    foot->row().alignItems(1).gap(8);
    auto btn = [&](const char* t, const char* tip, std::function<void()> f) { auto* b = foot->add<ui::Button>(t, std::move(f)); b->tip = tip; b->shrink(0); return b; };
    btn("Add samples\xE2\x80\xA6", "Add samples. A note name in the file name (C#3, or a MIDI number) sets the root", [this] {
      fApp.host().openFileDialog([id = fTrack](std::vector<std::string> p) {  // the dialog can outlive the window
        auto* s = static_cast<ZonesSheet*>(findSheet("zones"));
        if (s && s->fTrack == id) s->addFiles(std::move(p));
      });
    });
    btn("Add current sample", "Add the sample this Sampler plays now", [this] { addCurrent(); });
    btn("Spread keys", "Cut the key ranges halfway between the roots", [this] { edit("Spread keys", [](std::vector<Zone>& z) { spread(z); return !z.empty(); }); });
    btn("Clear", "Remove all zones (the Sampler plays its one sample again)", [this] {
      fMsg.clear();
      edit("Clear the zones", [](std::vector<Zone>& z) { const bool any = !z.empty(); z.clear(); return any; });
    });
    foot->add<View>()->grow();
    const bool rnd = fSeen.get("zrr").str() == "rand";
    foot->add<ui::Label>("Same range", 1, ui::Label::Mut);
    auto* rr = btn(rnd ? "random" : "takes turns", "Zones with the same note and velocity range take turns", nullptr);
    rr->onClick = [this, rr, rnd] {
      std::vector<ui::MenuItem> m;
      for (int i = 0; i < 2; ++i) {
        ui::MenuItem q{i ? "random" : "takes turns", [this, i] { turns(i); }};
        q.check = true;
        q.checked = rnd == (i == 1);
        m.push_back(q);
      }
      const SkRect r = rr->winRect();
      openMenu(*window(), std::move(m), {r.left(), r.bottom() + 2});
    };
  }
  void turns(bool random) {
    song::Song* S = ready();
    if (!S || track() < 0) return;
    S->editTrack(track(), "Round robin", [&](Value& t) { t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("zrr"), Value::str(random ? "rand" : "cycle"))); return true; });
    fApp.arrangement()->edited(true);
    later();
  }
  void rows(const std::vector<Zone>& zs, float at) {
    static const float kW[5] = {52, 52, 52, 44, 44};
    View* head = body->add<View>();
    head->row().alignItems(1).gap(6).padding(0, 6);
    head->add<View>()->width(10);
    head->add<ui::Label>("Name", 1, ui::Label::Mut)->grow();
    const char* const H[5] = {"Low", "High", "Root", "Vel lo", "Vel hi"};
    for (int k = 0; k < 5; ++k) { auto* l = head->add<ui::Label>(H[k], 1, ui::Label::Mut); l->width(kW[k]); l->shrink(0); }
    head->add<View>()->width(kButtons);
    fScroll = body->add<ui::ScrollView>();
    fScroll->height(std::min(330.f, zs.size() * 30.f));
    View* in = fScroll->content();
    for (int i = 0; i < (int)zs.size(); ++i) {
      const Zone& z = zs[i];
      ZoneRow* r = in->add<ZoneRow>();
      r->row().alignItems(1).gap(6).padding(0, 6).height(30);
      r->on = i == fSel;
      r->onSelect = [this, i] { select(i); };
      r->add<Dot>(KeyMap::colour(z));
      auto field = [&](const std::string& t, const char* name, float w, int what) {
        auto* f = r->add<Entry>(t, name, w);
        f->onDone = [this, i, what](const std::string& s) { set(i, what, s); };
        return f;
      };
      field(z.name, "Name", 120, 0)->grow();
      field(pr::noteName(z.lo), "Lowest note", kW[0], 1)->shrink(0);
      field(pr::noteName(z.hi), "Highest note", kW[1], 2)->shrink(0);
      field(pr::noteName(z.root), "Root note", kW[2], 3)->shrink(0);
      field(std::to_string(z.vlo), "Lowest velocity", kW[3], 4)->shrink(0);
      field(std::to_string(z.vhi), "Highest velocity", kW[4], 5)->shrink(0);
      View* bs = r->add<View>();
      bs->row().gap(3).width(kButtons).shrink(0);
      auto btn = [&](const char* t, const char* tip, std::function<void()> f) { bs->add<ui::Button>(t, std::move(f))->tip = tip; };
      btn("\xE2\x96\xB6", "Hear it at its root", [this, i] {
        const auto now = zonesOf(inst());
        if (i < (int)now.size()) hear(now[i].root, std::clamp(100, now[i].vlo, now[i].vhi) / 127.);
      });
      if (!i) bs->add<View>()->width(31);  // so that the crosses stand in one column
      if (i) btn("=\xE2\x86\x91", "Same range as the zone above: they take turns (round robin)", [this, i] {
        edit("Same range as above", [i](std::vector<Zone>& q) {
          if (i >= (int)q.size()) return false;
          q[i].lo = q[i - 1].lo; q[i].hi = q[i - 1].hi; q[i].vlo = q[i - 1].vlo; q[i].vhi = q[i - 1].vhi;
          return true;
        });
      });
      btn("\xE2\x9C\x95", "Remove this zone", [this, i] {
        edit("Remove a zone", [i](std::vector<Zone>& q) { if (i >= (int)q.size()) return false; q.erase(q.begin() + i); return true; });
      });
    }
    if (at > 0) fScroll->scrollTo(at);
  }
  static constexpr float kButtons = 104;
  int fSel = -1;
  std::string fMsg;
  Value fSeen;
  ui::ScrollView* fScroll = nullptr;
};

// ================================================================================================= the wavetable editor
class TablesSheet : public TrackSheet {
 public:
  TablesSheet(AppCore& app, const std::string& track, const std::string& name) : TrackSheet(app, "Wavetable editor \xC2\xB7 " + name, 660, track) { body->gap(8); }
  std::string describe() const override { return "Wavetable editor"; }
  void songChanged() override {
    if (!ours()) { quiet(); close(); return; }
    if (wtu().sameNode(fSeen) && inst().sameNode(fSeenInst)) return;
    if (!wtu().sameNode(fSeen)) load();  // undo, or another song
    later();
  }
  void start() {
    const long long on = wave::playing(inst());
    const auto L = wave::readAll(wtu());
    for (size_t i = 0; i < L.size(); ++i) if (L[i].number == on) fIndex = (int)i;
    load();
    fill();
  }

 private:
  // one frame of the table: the wave to draw on (0), or how strong each of the first 64 harmonics is (1)
  class Draw : public View {
   public:
    Draw(TablesSheet* s, int kind) : fS(s), fKind(kind) {
      height(kind ? 120 : 190);
      tip = kind ? "Drag to set the strength of each harmonic (the first 64 are shown)" : "Drag to draw the wave of this frame";
    }
    std::string describe() const override { return fKind ? "harmonics" : "wave"; }
    bool dragsLayer(SkPoint) const override { return false; }
    bool pointer(const PointerEvent& e, SkPoint p) override {
      if (e.kind == PointerEvent::Down && e.button == 0) { fDown = true; fS->fLast = -1; fS->fHeldTop = fS->top(); }
      if (!fDown) return false;
      const float u = p.x() / std::max(1.f, bounds().width()), v = std::clamp(p.y() / std::max(1.f, bounds().height()), 0.f, 1.f);
      if (e.kind == PointerEvent::Down || e.kind == PointerEvent::Move) fKind ? fS->pullBar(u, v) : fS->drawWave(u, (1 - 2 * v) * (bounds().height() / 2) / (bounds().height() / 2 - 8));
      if (e.kind == PointerEvent::Up) { fDown = false; fS->drawn(fKind); }
      return true;
    }
    void paint(SkCanvas* c, const Ctx& x) override {
      const SkRect b = bounds();
      const float w = b.width(), h = b.height();
      c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), fillOf(x.th.panel));
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), 6, 6), lineOf(faded(x.th.ink, .1f), 1));
      const wave::Frame* f = fS->frame();
      if (!f) return;
      if (!fKind) {
        c->drawLine(0, h / 2, w, h / 2, lineOf(faded(x.th.ink, .25f), 1));
        const float top = fDown ? fS->fHeldTop : fS->top();
        SkPathBuilder p;
        for (int k = 0; k <= kPts; ++k) {
          const float X = w * k / kPts, Y = h / 2 - std::clamp(fS->fCycle[k % kPts] / top, -1.04f, 1.04f) * (h / 2 - 8);
          k ? p.lineTo(X, Y) : p.moveTo(X, Y);
        }
        c->drawPath(p.detach(), lineOf(x.th.accent, 1.6f));
        return;
      }
      const float bw = w / 64;
      const double most = std::max(fS->strongest(), .35);
      for (int n = 1; n < 64; ++n) {
        const float H = (float)(std::hypot(f->a[n], f->b[n]) / most) * (h - 6);
        c->drawRect(SkRect::MakeXYWH((n - 1) * bw + 1, h - H, bw - 2, H), fillOf(x.th.accent));
      }
    }
   private:
    TablesSheet* fS;
    int fKind;
    bool fDown = false;
  };
  static constexpr int kPts = 512;

  bool ours() const { const auto p = std::string(inst().get("preset").str()); return p == "wtab" || p == "venom"; }
  bool venom() const { return inst().get("preset").str() == "venom"; }
  Value wtu() const { song::Song* S = songOf(fApp); return S ? S->value().get("wtu") : Value(); }
  wave::Frame* frame() { return fTable.frames.empty() ? nullptr : &fTable.frames[std::clamp(fFrame, 0, (int)fTable.frames.size() - 1)]; }
  float top() const { float m = 1e-9f; for (float v : fCycle) m = std::max(m, std::fabs(v)); return m; }
  double strongest() { double m = 1e-9; if (auto* f = frame()) for (int n = 1; n < 64; ++n) m = std::max(m, std::hypot(f->a[n], f->b[n])); return m; }

  void load() {  // the working copy of the picked table
    fSeen = wtu();
    fIndex = std::clamp(fIndex, 0, std::max(0, (int)fSeen.size() - 1));
    fTable = fSeen.size() ? wave::read(fSeen.at(fIndex)) : wave::Table();
    fFrame = std::clamp(fFrame, 0, std::max(0, (int)fTable.frames.size() - 1));
    look();
  }
  void look() { if (auto* f = frame()) fCycle = wave::synth(*f, kPts); else fCycle.assign(kPts, 0); }

  void drawWave(float u, float y) {
    const int k = std::clamp((int)std::lround(u * kPts), 0, kPts - 1);
    const float v = y * fHeldTop;
    if (fLast < 0) fCycle[k] = v;
    else for (int q = std::min(fLast, k); q <= std::max(fLast, k); ++q)
      fCycle[q] = k == fLast ? v : fLastV + (v - fLastV) * (float)(q - fLast) / (float)(k - fLast);
    fLast = k;
    fLastV = v;
    fWave->invalidate();
  }
  void pullBar(float u, float v) {
    wave::Frame* f = frame();
    if (!f) return;
    const int n = std::clamp((int)std::floor(u * 64) + 1, 1, 63);
    const double A = (1 - v) * std::max(strongest(), .35), ph = std::atan2(f->b[n], f->a[n]);
    f->a[n] = std::round(A * std::cos(ph) * 1e5) / 1e5;
    f->b[n] = std::round(A * std::sin(ph) * 1e5) / 1e5;
    look();
    fHeldTop = top();
    fBars->invalidate();
    fWave->invalidate();
  }
  void drawn(int kind) {
    if (!frame()) return;
    if (!kind) *frame() = wave::analyse(fCycle);
    commit(kind ? "Set a harmonic" : "Draw a wave");
    hear(60, .8, .25);
  }

  void store(Value all, const char* label, const std::function<Value(const Value&)>& f) {
    song::Song* S = ready();
    if (!S) return;
    S->setTables(std::move(all), label, f);
    fSeen = wtu();
    fApp.arrangement()->edited(true);
    fApp.devicesDock()->tablesChanged();
    later();
  }
  Value with(int i, const Value& v) const {  // the list with table i changed (null: without it; past the end: added)
    std::vector<Value> o;
    const Value W = wtu();
    for (int k = 0; k < (int)W.size(); ++k) if (k != i) o.push_back(W.at(k)); else if (v.isObj()) o.push_back(v);
    if (i >= (int)W.size()) o.push_back(v);
    return fm::makeArr(std::move(o));
  }
  void commit(const char* label) {  // the working copy goes into the song under a new number; who played the old one plays it
    const long long was = fTable.number;
    fTable.number = wave::newNumber(wtu());
    look();
    store(with(fIndex, wave::write(fTable)), label, [was, now = fTable.number](const Value& I) { return wave::repoint(I, was, now); });
  }
  void add(wave::Table t, const char* label) {
    fIndex = (int)wtu().size();
    fFrame = 0;
    fTable = std::move(t);
    look();
    store(with(fIndex, wave::write(fTable)), label, nullptr);
  }
  void edit(const char* label, const std::function<bool(std::vector<wave::Frame>&)>& f) { if (frame() && f(fTable.frames)) commit(label); }
  void use(int osc) {
    if (!frame()) return;
    fApp.devicesDock()->flush();
    song::Song* S = songOf(fApp);
    if (!S || track() < 0) return;
    S->editTrack(track(), "Use a wavetable", [&](Value& t) { t = fm::objWith(t, fm::key("inst"), wave::play(t.get("inst"), fTable.number, osc)); return true; });
    fApp.arrangement()->edited(true);
    later();
    hear(60, .8, .25);
  }
  void import(const std::string& path) {
    files::Pcm p;
    std::string err;
    if (!files::readAudio(path, p, err) || p.L.empty()) { fApp.ui().notify("Could not read that file as audio", 3); return; }
    p.L.resize(std::min<size_t>(p.L.size(), (size_t)(p.sr * 60)));
    for (size_t i = 0; i < p.L.size() && i < p.R.size(); ++i) p.L[i] = (p.L[i] + p.R[i]) * .5f;
    wave::Table t = wave::make(stemOf(path), wave::slice(p.L));
    t.number = wave::newNumber(wtu());
    const std::string said = "Imported " + t.name + " \xC2\xB7 " + std::to_string(t.frames.size()) + (t.frames.size() > 1 ? " frames" : " frame");
    add(std::move(t), "Import a wavetable");
    fApp.ui().notify(said, 1);
  }

  void fill() override {
    body->clearChildren();
    fWave = fBars = nullptr;
    fSeenInst = inst();
    const bool have = frame(), ven = venom();
    View* row = nullptr;
    auto line = [&] { row = body->add<View>(); row->row().wrap().alignItems(1).gap(6); };
    auto btn = [&](const std::string& t, const char* tip, std::function<void()> f, bool on = true) {
      auto* b = row->add<ui::Button>(t, std::move(f));
      b->tip = tip;
      b->shrink(0);
      b->setEnabled(on);
      return b;
    };
    line();
    auto* pick = btn(have ? fTable.name + " \xE2\x96\xBE" : "No tables yet", "Your tables saved in this project", nullptr, have);
    pick->onClick = [this, pick] {
      std::vector<ui::MenuItem> m;
      const Value W = wtu();
      for (int i = 0; i < (int)W.size(); ++i) {
        ui::MenuItem q{std::string(W.at(i).get("name").str()), [this, i] { fIndex = i; fFrame = 0; load(); later(); }};
        q.check = true;
        q.checked = i == fIndex;
        m.push_back(q);
      }
      const SkRect r = pick->winRect();
      openMenu(*window(), std::move(m), {r.left(), r.bottom() + 2});
    };
    btn("Import audio\xE2\x80\xA6", "Import an audio file: a file of single cycles (256, 512, 1024 or 2048 samples each) becomes one frame per cycle; any other sound is cut into 16 snapshots along its length", [this] {
      fApp.host().openFileDialog([id = fTrack](std::vector<std::string> p) {  // the dialog can outlive the window
        auto* s = static_cast<TablesSheet*>(findSheet("tables"));
        if (s && s->fTrack == id && !p.empty()) s->import(p[0]);
      });
    });
    btn("Copy current table", "Make an editable copy of the table this device plays now", [this] { add(wave::copyOf(inst(), wtu()), "Copy a wavetable"); });
    btn(ven ? "Use on A" : "Use on this device", ven ? "Use this table on oscillator A" : "Play this table on this device", [this] { use(0); }, have);
    if (ven) btn("Use on B", "Use this table on oscillator B", [this] { use(1); }, have);
    btn("Delete", "Delete this table from the project", [this] {
      const long long gone = fTable.number;
      const int i = fIndex;
      store(with(i, Value()), "Delete a wavetable", [gone](const Value& I) { return wave::repoint(I, gone, 0); });
      fIndex = fFrame = 0;
      load();
    }, have);
    if (!have) {
      body->add<ui::Label>("Import an audio file or copy the current table to start. A table is saved in the project.", 1, ui::Label::Mut)->lines(2);
      return;
    }
    line();
    auto* name = row->add<Entry>(fTable.name, "Name of the table", 150);
    name->onDone = [this](const std::string& s) {
      const std::string t = cutText(trimmed(s), 28);
      fTable.name = t.empty() ? "My table" : t;
      store(with(fIndex, wave::write(fTable)), "Rename a wavetable", nullptr);
    };
    const int n = (int)fTable.frames.size();
    row->add<ui::Label>("Frame", 1, ui::Label::Mut);
    auto* s = row->add<ui::Slider>(110);
    s->setValue(n > 1 ? fFrame / (n - 1.f) : 0);
    s->tip = "Frame to edit (" + std::to_string(n) + " frames)";
    auto text = [this] { return std::to_string(fFrame + 1) + "/" + std::to_string(fTable.frames.size()); };
    s->format = [text](float) { return text(); };
    auto* count = row->add<ui::Label>(text(), 1, ui::Label::Ink, 600);
    count->width(34);
    s->onChange = [this, count, text, n](float v) {
      const int f = (int)std::lround(v * (n - 1));
      if (f == fFrame) return;
      fFrame = f;
      count->setText(text());
      look();
      fWave->invalidate();
      fBars->invalidate();
    };
    line();
    btn("Add frame", "Add a copy of this frame after it (16 frames at most)", [this] {
      edit("Add a frame", [this](auto& F) { if ((int)F.size() >= wave::kFrames) return false; const wave::Frame f = F[fFrame]; F.insert(F.begin() + fFrame + 1, f); ++fFrame; return true; });
    }, n < wave::kFrames);
    btn("Remove frame", "Remove this frame", [this] {
      edit("Remove a frame", [this](auto& F) { if (F.size() < 2) return false; F.erase(F.begin() + fFrame); fFrame = std::min(fFrame, (int)F.size() - 1); return true; });
    }, n > 1);
    btn("Smooth", "Soften the top harmonics of this frame", [this] { edit("Smooth a frame", [this](auto& F) { wave::smooth(F[fFrame]); return true; }); });
    btn("Normalize", "Scale this frame to the same strength as the others", [this] { edit("Normalize a frame", [this](auto& F) { wave::normalize(F[fFrame]); return true; }); });
    btn("Flip", "Turn the wave upside down", [this] { edit("Flip a frame", [this](auto& F) { wave::flip(F[fFrame]); return true; }); });
    btn("Reverse frames", "Play the frames in the opposite order", [this] {
      edit("Reverse the frames", [this](auto& F) { std::reverse(F.begin(), F.end()); fFrame = (int)F.size() - 1 - fFrame; return true; });
    });
    fWave = body->add<Draw>(this, 0);
    fBars = body->add<Draw>(this, 1);
    const Value I = inst();
    const bool plays = wave::playing(I) == fTable.number || (ven && wave::playing(I, 1) == fTable.number);
    body->add<ui::Label>(plays ? "This table is playing on the device." : "Play it on the device with the button above.", 1, ui::Label::Mut);
  }

  wave::Table fTable;
  int fIndex = 0, fFrame = 0, fLast = -1;
  float fLastV = 0, fHeldTop = 1;
  wave::Cycle fCycle = wave::Cycle(kPts, 0.f);
  Value fSeen, fSeenInst;
  Draw *fWave = nullptr, *fBars = nullptr;
};

template <class S> void show(AppCore& app, const char* id, std::unique_ptr<S> s) {
  S* p = s.get();
  openSheet(app, id, std::move(s));
  p->start();
  p->focus();
}
}  // namespace

int noteFromText(const std::string& s) {
  if (s.empty()) return -1;
  if (std::all_of(s.begin(), s.end(), isDigit)) return std::clamp(std::atoi(s.c_str()), 0, 127);
  int pc = 0, oct = 0;
  return noteAt(s, 0, pc, oct) == s.size() ? std::clamp(pc + 12 * oct, 0, 127) : -1;  // the piano roll's own numbering
}

int zoneRootFromName(const std::string& s) {
  for (size_t i = 0; i < s.size(); ++i) {  // a note name, C4 = 60 as usual in sample packs
    int pc = 0, oct = 0;
    if (i && isAlpha(s[i - 1])) continue;
    const size_t n = noteAt(s, i, pc, oct);
    if (!n || (i + n < s.size() && (isDigit(s[i + n]) || isAlpha(s[i + n])))) continue;
    const int p = pc + 12 * (oct + 1);
    if (p >= 0 && p <= 127) return p;
    break;
  }
  for (size_t i = 0; i < s.size(); ++i) {  // else a MIDI number
    if (!isDigit(s[i]) || (i && isDigit(s[i - 1]))) continue;
    size_t e = i;
    while (e < s.size() && isDigit(s[e])) ++e;
    if (e - i < 2 || e - i > 3) continue;
    const int p = std::atoi(s.substr(i, e - i).c_str());
    return p >= 12 && p <= 120 ? p : -1;
  }
  return -1;
}

void openZones(AppCore& app, const std::string& track) {
  song::Song* S = songOf(app);
  const int t = S ? S->trackIndex(track) : -1;
  if (t < 0 || S->trackValue(t).get("inst").get("preset").str() != "sampler") { app.ui().notify("Select a Sampler track first, then open Zones.", 0); return; }
  show(app, "zones", std::make_unique<ZonesSheet>(app, track));
}

void openTables(AppCore& app, const std::string& track) {
  song::Song* S = songOf(app);
  const int t = S ? S->trackIndex(track) : -1;
  const std::string type = t < 0 ? "" : std::string(S->trackValue(t).get("inst").get("preset").str());
  if (type != "wtab" && type != "venom") return;
  show(app, "tables", std::make_unique<TablesSheet>(app, track, std::string(S->trackValue(t).get("name").str())));
}

void installInstWindows(AppCore& app) {
  AppCore* ap = &app;
  dev::DevicesDock* D = app.devicesDock();
  D->zones = [ap](const std::string& t) { openZones(*ap, t); };
  D->tablesEditor = [ap](const std::string& t) { openTables(*ap, t); };
  D->tables = [ap] {
    std::vector<std::pair<std::string, std::string>> o;
    song::Song* S = songOf(*ap);
    const Value W = S ? S->value().get("wtu") : Value();
    for (size_t i = 0; i < W.size(); ++i) o.push_back({std::to_string((long long)W.at(i).get("k").num()), std::string(W.at(i).get("name").str())});
    return o;
  };
  dev::sound::setOwnTables([ap](long long n, dev::sound::Parts& P) {
    song::Song* S = songOf(*ap);
    const Value W = S ? S->value().get("wtu") : Value();
    for (size_t i = 0; i < W.size(); ++i) {
      if ((long long)W.at(i).get("k").num() != n) continue;
      for (auto& f : wave::read(W.at(i)).frames) { P.a.push_back(f.a); P.b.push_back(f.b); }
      return true;
    }
    return false;
  });
  dev::sound::setOwnCasts([ap](long long n, dev::sound::CastShape& out) {
    song::Song* S = songOf(*ap);
    return S && dev::cast::shape(S->value().get("casts"), n, out);
  });
  auto before = app.arrangement()->onSongChanged;
  app.arrangement()->onSongChanged = [before] {
    if (before) before();
    for (const char* id : {"zones", "tables"}) if (auto* s = static_cast<TrackSheet*>(findSheet(id))) s->songChanged();
  };
}

}  // namespace fn::rest
