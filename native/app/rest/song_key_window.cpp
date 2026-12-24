// Fortuan Native: the Song key window (number 36 of the shortcuts list, 24 Dec 2026). One big number, -12 to +12: drag it and
// every note of the ticked tracks moves with it, the chord lane and the song's key too, and what follows the song's key: the
// note editor, the keyboard piano and Chord Match. Drums, casts, slices and audio stay unless they are ticked.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>

#include "arrange/arrange.h"
#include "ctl/hub.h"
#include "include/core/SkCanvas.h"
#include "keyboard/key_piano.h"
#include "midiwin/chordmatch.h"
#include "midiwin/midiwin.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/tick_line.h"
#include "rest/rest_util.h"
#include "song/song_key.h"

namespace fn::rest {
using fm::Value;
using ui::Label;

namespace {
int pc(int p) { return ((p % 12) + 12) % 12; }
std::string str(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
std::string steps(int n) { return std::to_string(std::abs(n)) + (std::abs(n) == 1 ? " half step" : " half steps"); }
std::string pitchClass(int p) { std::string s = pr::noteName(60 + pc(p)); while (!s.empty() && (s.back() == '-' || (s.back() >= '0' && s.back() <= '9'))) s.pop_back(); return s; }

// The number itself: drag it up, down or sideways, the arrow keys, a double-click for 0
class BigNumber : public ui::View {
 public:
  BigNumber() { height(92).grow(); tip = "Drag up or right: higher · Double-click: back to 0"; }
  int value = 0;
  std::function<void(int, bool)> move;  // the value, and whether the hand is still on it
  std::function<void()> let;            // it let go
  Cursor cursorAt(SkPoint, uint32_t) const override { return Cursor::SizeV; }
  std::string hintAt(SkPoint) const override { return "Drag up or right: the song higher · Down or left: lower · Double-click: back to 0 · Arrow keys: a half step"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(ui::wellBody(x.th.display));
    c->drawRoundRect(bounds(), ui::ctlCorner(8), ui::ctlCorner(8), p);
    const std::string s = value > 0 ? "+" + std::to_string(value) : value < 0 ? "\xE2\x88\x92" + std::to_string(-value) : "0";
    const SkFont f = x.text.inter(600, 54);
    drawText(c, x, s, bounds().centerX() - f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8) / 2, 66, 54, value ? x.th.accent : x.th.ink);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Down) {
      if (e.clicks >= 2) { if (move) move(0, false); return true; }
      fDrag = true; fAt = p; fFrom = value;
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag) {
      if (move) move(fFrom + (int)std::lround(((p.x() - fAt.x()) + (fAt.y() - p.y())) / 14), true);
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; if (let) let(); return true; }
    return false;
  }
  bool key(const KeyEvent& e) override {
    const int d = e.key == Key::Up || e.key == Key::Right ? 1 : e.key == Key::Down || e.key == Key::Left ? -1 : 0;
    if (!e.down || !d || e.mods) return false;
    if (move) move(value + d, false);
    return true;
  }
  bool canFocus() const override { return true; }
  bool dragging() const { return fDrag; }
  std::string describe() const override { return "song key number"; }

 private:
  bool fDrag = false;
  SkPoint fAt{};
  int fFrom = 0;
};

// What follows the song's key without being in the song: it hears of every move, also of Undo and Redo
struct Follow {
  long song = -1;
  int moved = 0, root = 0, owed = 0;  // owed: half steps Chord Match gets when the hand lets go
  int from = 0;                       // the key before them
  bool hold = false;
};

class KeySheet : public Sheet {
 public:
  KeySheet(AppCore& app, std::shared_ptr<Follow> f) : Sheet("Song key", 380), fApp(app), fFollow(std::move(f)) {
    fSong = songOf(app)->plugsOpened();
    fBase = song::keyMoved(songOf(app)->value());
    View* r = body->add<View>();
    r->row().alignItems(1).gap(8);
    fLess = r->add<ui::Button>("\xE2\x88\x92", [this] { set(fNumber->value - 1, false); });
    fNumber = r->add<BigNumber>();
    fMore = r->add<ui::Button>("+", [this] { set(fNumber->value + 1, false); });
    fLess->tip = "A half step down";
    fMore->tip = "A half step up";
    fNumber->move = [this](int v, bool live) { set(v, live); };
    fNumber->let = [this] { fAsked = kNoAsk; settle(); };
    fKey = body->add<Label>("", 2, Label::Ink, 600);
    fKey->center().oneLine();
    body->add<Label>("These tracks move. The chord lane and the song's key go along.", 1, Label::Mut)->lines(2);
    fScroll = body->add<ui::ScrollView>();
    fScroll->content()->gap(0);
    changed();
    build();
  }
  ~KeySheet() override { if (fLive) fFollow->hold = false; }
  std::string describe() const override { return "Song key"; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) settle();  // in the middle of a drag: what was moved so far is the step
    return Sheet::key(e);
  }

  void changed() {  // the song changed: also by Undo, or by a new track
    song::Song* S = songOf(fApp);
    if (!S || S->plugsOpened() != fSong) { fGone = true; wakeAt(now()); return; }
    const Value R = S->value(), T = R.get("tracks");
    const int v = song::keyMoved(R) - fBase;
    std::string sig;
    std::vector<std::string> order;
    for (size_t i = 0; i < T.size(); ++i) {
      const Value t = T.at(i);
      if (!song::keyTrack(t)) continue;
      const std::string id = str(t.get("id"));
      const song::KeyStay st = song::keyStay(t);
      const int at = song::keyMoved(t);
      const auto [it, fresh] = fRows.try_emplace(id);
      Row& q = it->second;
      if (fresh) { q.base = at; q.on = st.why.empty() && !v; }  // a track that came while the song is moved is at home where it is
      else if (v && st.offer) q.on = at != q.base;
      if (!st.offer) q.on = false;
      q.name = str(t.get("name"));
      q.why = st.why;
      q.offer = st.offer;
      q.audio = str(t.get("kind")) == "audio";
      order.push_back(id);
      sig += id + "\n" + q.name + "\n" + q.why + "\n";
    }
    fOrder = order;
    if (fNumber->value != v) { fNumber->value = v; fNumber->invalidate(); }
    if (sig != fSig) { fSig = sig; wakeAt(now()); }
    show();
  }
  void set(int v, bool live) {
    song::Song* S = songOf(fApp);
    if (!S || (live && v == fAsked)) return;  // the pointer moved within the same half step
    fAsked = live ? v : kNoAsk;
    const song::KeyRoom room = song::keyRoom(*S, ticked());
    const int is = fNumber->value, lo = std::max(-12, is + room.lo), hi = std::min(12, is + room.hi), to = std::clamp(v, std::min(lo, is), std::max(hi, is));
    std::string why;
    if (v > to && hi < 12) why = "No higher: \"" + room.high + "\" has no room above.";
    if (v < to && lo > -12) why = "No lower: \"" + room.low + "\" has no room below.";
    fWhy = why;
    if (to != is) {
      fFollow->hold = true;
      fLive = true;
      S->moveKey(targets(to), fBase + to, true);
      // the notes are heard at once; an audio clip is worked out anew, so that waits for the end of the drag
      bool audio = false;
      for (auto& [id, q] : fRows) audio |= q.on && q.audio;
      if (audio && live) { fNumber->value = to; fNumber->invalidate(); fApp.arrangement()->liveEdited(); }
      else fApp.arrangement()->edited(true);
    }
    show();
    if (!live) settle();
  }

 private:
  struct Row { int base = 0; bool on = false, offer = true, audio = false; std::string name, why; ui::TickLine* line = nullptr; };

  std::set<std::string> ticked() const { std::set<std::string> o; for (auto& id : fOrder) if (fRows.at(id).on) o.insert(id); return o; }
  std::map<std::string, int> targets(int v) const { std::map<std::string, int> o; for (auto& id : fOrder) if (const Row& q = fRows.at(id); q.offer) o[id] = q.base + (q.on ? v : 0); return o; }
  // the end of a move: one undo step
  void settle() {
    song::Song* S = songOf(fApp);
    if (!S || !fLive) return;
    fLive = false;
    const int v = fNumber->value;
    const std::set<std::string> on = ticked();
    if (v) S->moveKey(targets(v), fBase + v, true, &on);
    S->endGesture();
    fFollow->hold = false;
    fApp.arrangement()->edited(true);
  }
  void pick(const std::string& id) {
    song::Song* S = songOf(fApp);
    Row& q = fRows[id];
    if (!S || !q.offer) return;
    const int v = fNumber->value, d = q.on ? -v : v;
    if (d) {
      const song::KeyRoom room = song::keyRoom(*S, {id});
      if (d < room.lo || d > room.hi) { fWhy = "\"" + q.name + "\" has no room for " + steps(d) + (d > 0 ? " up." : " down."); show(); return; }
    }
    fWhy.clear();
    q.on = !q.on;
    if (d) {
      const std::set<std::string> on = ticked();
      S->moveKey(targets(v), fBase + v, false, &on);
      fApp.arrangement()->edited(true);
    }
    show();
  }
  void show() {
    song::Song* S = songOf(fApp);
    if (!S) return;
    const int v = fNumber->value;
    const ui::PianoRoll* P = fApp.arrangement()->pianoRoll();
    const Value k = S->value().get("prKey");
    const int root = k.isObj() ? (int)k.get("root").num() : P->root;
    std::string scale;
    if (P->scale > 0 && P->scale < (int)pr::scales().size()) scale = pr::scales()[(size_t)P->scale].name;
    const std::string is = pitchClass(root) + " " + scale, was = pitchClass(root - v) + " " + scale;
    fKey->setText(scale.empty() ? (v ? "Every note " + steps(v) + (v > 0 ? " higher" : " lower") : "Drag the number") : v ? was + " to " + is : is);
    for (auto& id : fOrder) if (Row& q = fRows.at(id); q.line) q.line->setOn(q.on);
    note->setText(fWhy);
  }
  void build() {
    ui::View* c = fScroll->content();
    c->clearChildren();
    for (auto& [id, q] : fRows) q.line = nullptr;
    for (auto& id : fOrder) {
      Row& q = fRows.at(id);
      ui::View* r = c->add<ui::View>();
      r->row().alignItems(1).gap(8).height(24).shrink(0);
      q.line = r->add<ui::TickLine>(q.name, [this, id] { pick(id); });
      q.line->grow().shrink(1);
      q.line->setOn(q.on);
      q.line->setEnabled(q.offer);
      if (!q.why.empty()) r->add<Label>(q.offer ? q.why + ", stays unless ticked" : q.why, 1, Label::Mut)->oneLine().shrink(0);
    }
    fScroll->height(std::min(264.f, 24.f * (float)fOrder.size()));
    relayout();
  }
  void wake(double t) override {
    Sheet::wake(t);
    if (fGone) { close(); return; }
    if (fBuilt != fSig) { fBuilt = fSig; build(); }
  }

  AppCore& fApp;
  std::shared_ptr<Follow> fFollow;
  long fSong = 0;
  static constexpr int kNoAsk = 1 << 20;
  int fBase = 0, fAsked = kNoAsk;  // fAsked: where the drag wanted to go last
  std::map<std::string, Row> fRows;
  std::vector<std::string> fOrder;
  std::string fSig, fBuilt, fWhy;
  bool fLive = false, fGone = false;
  BigNumber* fNumber;
  ui::Button *fLess, *fMore;
  Label* fKey;
  ui::ScrollView* fScroll;
};

void follow(AppCore& app, Follow& f) {
  song::Song* S = songOf(app);
  if (!S) return;
  const Value R = S->value();
  const int moved = song::keyMoved(R);
  ui::PianoRoll* P = app.arrangement()->pianoRoll();
  if (f.song != S->plugsOpened()) { f = {}; f.song = S->plugsOpened(); f.moved = moved; f.root = P->root; return; }
  const int d = moved - f.moved, was = pc(f.root);
  f.moved = moved;
  if (d) {
    if (!R.get("prKey").isObj()) P->setKey(pc(P->root + d), P->scaleKey());  // (a song with a key of its own has told it already)
    if (ui::KeyPiano* K = app.keyPiano(); K && K->cfg.lock && pc(K->cfg.root) == was) {
      K->releaseAll();
      K->cfg.root = pc(was + d);
      K->refresh();
      if (K->onSettings) K->onSettings();
    }
    if (!f.owed) f.from = was;
    f.owed += d;
  }
  f.root = P->root;
  if (f.hold || !f.owed) return;
  midiwin::Hub& h = midiwin::hub();
  const bool used = !h.cm.recent.empty() || !h.cm.current().builtin;  // a set nobody played stays the built-in one
  if (used && pc(midiwin::keyOf(h.cm.current()).r) == f.from) {
    h.cm.step(f.owed);
    h.saveCmb();
    h.cmbChanged();
    h.repaintPush();
  }
  f.owed = 0;
}
}  // namespace

void installSongKey(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  auto f = std::make_shared<Follow>();
  C("song.key", "Move the whole song to another key…", "Edit", "song key transpose pitch semitones half steps up down all tracks chords", [ap, f] {
    if (!songOf(*ap)) { needSong(*ap); return; }
    openSheet(*ap, "song-key", std::make_unique<KeySheet>(*ap, f));
  });
  auto before = app.arrangement()->onSongChanged;
  app.arrangement()->onSongChanged = [ap, f, before] {
    if (before) before();
    follow(*ap, *f);
    if (auto* s = static_cast<KeySheet*>(findSheet("song-key"))) s->changed();
  };
}

}  // namespace fn::rest
