// Fortuan Native (task NUI stage 8, part 2): the Mixer's tools. Cables dragged between strips, VCA faders, mix
// snapshots, the routing map and the headroom guard. Same song data as the page: S.vca [{id,n,db,mute}] + t.vca,
// S.snaps [{id,name,at,d:{tracks:{id:{vol,pan,mute,solo,sends,pre,fx:{fxid:{on,p}}}},master}}], S.hg {on,thr,tau,g}.
// The windows are modal panels (menus opened from them stay on top); nothing here owns a timer or loop.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "devices/track_pick.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathEffect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"
#include "pianoroll/tick_line.h"
#include "scene.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::ui {
using fm::Value;

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint strokeP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(true); return p; }
void txt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool centre = false) {
  SkFont f = x.text.ui();
  f.setSize(size);
  if (centre) px -= utf8::width(f, s) / 2;
  utf8::draw(c, s, px, py, f, fillP(col));
}
std::string idText(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { char b[32]; std::snprintf(b, sizeof b, "%.15g", v.num()); return b; }
  return "";
}
std::string rid() {
  static uint64_t n = 0x2545F4914F6CDD1Dull ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count();
  n ^= n << 13; n ^= n >> 7; n ^= n << 17;
  std::string o;
  uint64_t v = n;
  for (int i = 0; i < 8; ++i) { o += "0123456789abcdefghijklmnopqrstuvwxyz"[v % 36]; v /= 36; }
  return o;
}
double nowSec() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }

// a modal tool window: title row with a close button, then the content (refilled after each change)
struct ToolWin {
  View* root = nullptr;
  View* body = nullptr;
};
ToolWin makeWin(Window& w, const std::string& title, float width, std::function<void(View*)>* refill) {
  auto panel = std::make_unique<Box>(Box::Panel, 8, true);
  View* P = panel.get();
  P->padding(10).gap(6).width(width);
  View* head = P->add<View>();
  head->row().alignItems(1).gap(6);
  addWinTab(P, head, title);
  ToolWin t;
  t.body = P->add<View>();
  t.body->gap(5);
  t.root = w.openLayer(std::move(panel), {w.size().width() / 2 - width / 2, 80}, true, false);
  (void)refill;
  return t;
}
}  // namespace

// ============================================================================================ cables

MixerStrip* MixerPanel::stripAt(SkPoint win) const {
  auto inside = [&](MixerStrip* s) { return s && !s->hidden() && s->winRect().contains(win.x(), win.y()); };
  if (inside(fMaster)) return fMaster;
  SkRect area = fArea->winRect();
  if (!area.contains(win.x(), win.y())) return nullptr;
  for (MixerStrip* s : fStrips) if (inside(s)) return s;
  return nullptr;
}

int MixerPanel::trackUnder(SkPoint win) const {
  const MixerStrip* s = stripAt(win);
  return !s ? -2 : s->master() ? -1 : s->track();
}

void MixerPanel::cableDirty() {
  SkRect r = SkRect::MakeLTRB(std::min(fCableA.x(), fCableB.x()), std::min(fCableA.y(), fCableB.y()),
                              std::max(fCableA.x(), fCableB.x()), std::max(fCableA.y(), fCableB.y()));
  invalidate(r.makeOutset(40, 40));
}

void MixerPanel::cableMove(int from, SkPoint win) {
  if (from < 0 || from >= (int)fStrips.size()) return;
  MixerStrip* s = fStrips[from];
  SkRect me = winRect(), so = s->winRect();
  if (fCableOn) cableDirty();
  fCableOn = true;
  fCableA = {so.left() + s->outRect().centerX() - me.left(), so.top() + s->outRect().centerY() - me.top()};
  fCableB = {win.x() - me.left(), win.y() - me.top()};
  cableDirty();
}

void MixerPanel::dragCable(SkPoint from, SkPoint to, SkColor col) {
  const SkRect me = winRect();
  if (fCableOn) cableDirty();
  fCableOn = col != 0;
  fCableCol = col;
  fCableA = {from.x() - me.left(), from.y() - me.top()};
  fCableB = {to.x() - me.left(), to.y() - me.top()};
  if (fCableOn) cableDirty();
}

void MixerPanel::cableEnd(int from, SkPoint win, bool send) {
  if (fCableOn) cableDirty();
  fCableOn = false;
  song::Song* S = song();
  MixerStrip* to = stripAt(win);
  if (!S || !to || to->track() == from || from < 0) return;
  if (to->master()) { S->label("Output to Master"); S->setOut(from, "master"); ++cablesMade; commit(true); return; }
  const song::Track& T = S->tracks[to->track()];
  if (T.kind != "group" && T.kind != "return") {
    if (window()) window()->notify("A cable goes to a group, a return or the Master", 0);
    return;
  }
  if (send && T.kind == "return") {
    double lv = 0;
    for (auto& [k, v] : S->tracks[from].sends) if (k == T.id) lv = v;
    S->label("Send to " + T.name);
    S->setSend(from, T.id, lv > 0 ? lv : 0.5);
    if (lv <= 0 && opts.sendPre) { S->amendNext(); S->setSendPre(from, T.id, true); }
  } else {
    S->label("Output to " + T.name);
    S->setOut(from, T.id);
  }
  ++cablesMade;
  commit(true);
}

// where an effect dragged to `win` lands: its track (-1 = the Master), the slot, and the line that shows it (window points)
bool MixerPanel::dropAt(SkPoint win, int from, int slot, bool copy, int& track, int& at, SkRect& line) const {
  MixerStrip* s = stripAt(win);
  song::Song* S = song();
  if (!s || !S) return false;
  const SkRect w = s->winRect();
  const int n = (int)(s->master() ? S->masterFx : S->tracks[s->track()].fx).size();
  const SkRect a = s->fxRect(0);
  const float top = s->openSec() == kSecFx ? std::max(a.top(), s->moreRect().top()) : a.top();
  if (win.y() < w.top() + top - 24 || win.y() > w.top() + s->fxRect(std::max(n, wellRows())).bottom()) return false;
  track = s->track();
  at = std::clamp((int)std::floor((win.y() - w.top() - a.top()) / 17 + 0.5f), 0, n);
  if (s->openSec() == kSecFx) {  // an opened channel: its effects stand further apart
    at = 0;
    while (at < n && win.y() > w.top() + s->fxRect(at).centerY()) ++at;
  }
  if (track == from && !copy && (at == slot || at == slot + 1)) at = slot;  // back where it was
  SkRect r = s->fxRect(at);
  if (const SkRect box = s->openListRect(); !box.isEmpty()) r.offsetTo(r.left(), std::clamp(r.top(), box.top() + 1.5f, box.bottom()));  // the line stays in the opened box
  r.offset(w.left(), w.top());
  line = SkRect::MakeXYWH(r.left(), r.top() - 1.5f, r.width(), 2);
  return true;
}

void MixerPanel::fxDropDirty() {
  invalidate(SkRect::MakeLTRB(fDropLine.left() - 4, fDropLine.top() - 26, fDropLine.left() + 330, fDropLine.bottom() + 4));
}

void MixerPanel::fxDragMove(int from, int slot, SkPoint win, bool copy) {
  if (fDropOn) fxDropDirty();
  song::Song* S = song();
  int t = -1, at = 0;
  SkRect l;
  fDropOn = true;
  fDropOk = S && dropAt(win, from, slot, copy, t, at, l);
  if (!fDropOk) return;
  const SkRect me = winRect();
  fDropLine = l.makeOffset(-me.left(), -me.top());
  const auto& fx = from < 0 ? S->masterFx : S->tracks[from].fx;
  const FxInfo* fi = slot < (int)fx.size() ? fxInfo(fx[slot].type) : nullptr;
  fDropText = std::string(copy ? "Copy " : "Move ") + (fi ? fi->name : "device") + " to " + (t < 0 ? "Master" : S->tracks[t].name) + ", slot " + std::to_string(at + 1);
  fxDropDirty();
}

void MixerPanel::fxDragEnd(int from, int slot, SkPoint win, bool copy) {
  if (fDropOn) fxDropDirty();
  fDropOn = false;
  int t = -1, at = 0;
  SkRect l;
  song::Song* S = song();
  if (!S || !dropAt(win, from, slot, copy, t, at, l)) return;
  if (t == from && !copy && at == slot) return;
  S->moveFxTo(from, slot, t, at, copy);
  commit(true);
}

void MixerPanel::paintCable(SkCanvas* c, const Ctx& x) {
  if (fDropOn && fDropOk) {
    c->drawRect(fDropLine, fillP(x.th.warn));
    SkFont f = x.text.ui();
    f.setSize(11);
    const float w = utf8::width(f, fDropText) + 14, lx = std::clamp(fDropLine.left(), 2.f, std::max(2.f, bounds().width() - w - 2));
    const SkRect r = SkRect::MakeXYWH(lx, fDropLine.top() - 23, w, 18);
    c->drawRRect(SkRRect::MakeRectXY(r, strip::corner(4, strip::kCtlR), strip::corner(4, strip::kCtlR)), fillP(x.th.panel2));
    c->drawRRect(SkRRect::MakeRectXY(r, strip::corner(4, strip::kCtlR), strip::corner(4, strip::kCtlR)), strokeP(withAlpha(x.th.warn, 0.8f)));
    txt(c, x, fDropText, r.left() + 7, r.top() + 13, 11, x.th.ink);
  }
  if (!fCableOn) return;
  SkPath p;
  p.moveTo(fCableA);
  float sag = std::min(80.f, std::fabs(fCableB.x() - fCableA.x()) * 0.3f + 20);
  p.cubicTo(fCableA.x(), fCableA.y() + sag, fCableB.x(), fCableB.y() + sag, fCableB.x(), fCableB.y());
  const SkColor col = fCableCol ? fCableCol : x.th.accent;
  SkPaint s = strokeP(withAlpha(col, 0.9f), 3);
  s.setStrokeCap(SkPaint::kRound_Cap);
  c->drawPath(p, s);
  c->drawCircle(fCableB.x(), fCableB.y(), 4, fillP(col));
}

// ============================================================================================ headroom guard

bool MixerPanel::guardOn() const {
  song::Song* S = song();
  return S && fm::scene::truthy(S->value().get("hg").get("on"));
}

void MixerPanel::setGuard(bool on) {
  song::Song* S = song();
  if (!S) return;
  Value h = S->value().get("hg");
  fm::ObjBuilder b;
  b.set(fm::key("on"), Value::boolean(on));
  b.set(fm::key("thr"), h.get("thr").isNum() ? h.get("thr") : Value::num(-1));
  b.set(fm::key("tau"), h.get("tau").isNum() ? h.get("tau") : Value::num(1));
  b.set(fm::key("g"), Value::num(0));
  fGuardG = fGuardSaved = 0;
  S->label(on ? "Headroom guard on" : "Headroom guard off");
  S->setSongKey("hg", b.build());
  if (fGuardBtn) fGuardBtn->setOn(on);
  if (window()) window()->notify(std::string("Headroom guard ") + (on ? "on" : "off"), 0);
  commit(true);
}

void MixerPanel::resetGuard() {
  song::Song* S = song();
  if (!S || !guardOn()) return;
  fGuardG = fGuardSaved = 0;
  S->label("Headroom guard reset");
  S->setSongKey("hg", fm::objWith(S->value().get("hg"), fm::key("g"), Value::num(0)));
  commit(true);
}

void MixerPanel::masterLive() {
  song::Song* S = song();
  if (!S) return;
  double db = S->masterDb + (guardOn() ? fGuardG : 0);
  live("@master", "gain", S->masterDb <= -60 ? 0 : song::masterGainAt(db));
}

void MixerPanel::guardStep(const song::Meter& m) {
  if (!guardOn()) return;
  song::Song* S = song();
  double thr = S->value().get("hg").get("thr").isNum() ? S->value().get("hg").get("thr").num() : -1;
  double tau = std::max(0.05, S->value().get("hg").get("tau").isNum() ? S->value().get("hg").get("tau").num() : 1.0);
  float pk = std::max(m.l, m.r);
  double pdb = pk > 1e-6f ? 20 * std::log10(pk) : -120;
  if (pdb > thr && fGuardG > -24) {  // slowly: about 1.5 dB a second at tau 1, faster the further over
    fGuardG = (float)std::max(-24.0, fGuardG - (0.05 + 0.05 * (pdb - thr)) / tau);
    masterLive();
    if (fMaster) fMaster->invalidate(fMaster->toolRect(MixerStrip::GuardReset));  // its read-out on the Master
  }
}

void MixerPanel::guardStopped() {
  song::Song* S = song();
  if (!S || !guardOn() || std::fabs(fGuardG - fGuardSaved) < 0.05f) return;
  fGuardSaved = fGuardG;
  S->label("Headroom guard");
  S->amendNext();  // the guard's own moves never make undo steps of their own
  S->setSongKey("hg", fm::objWith(S->value().get("hg"), fm::key("g"), Value::num(std::round(fGuardG * 10) / 10)));
}

// ============================================================================================ VCA faders

namespace {
class VcaRow : public View {
 public:
  VcaRow(MixerPanel* P, std::string id, std::function<void()> refill) : fP(P), fId(std::move(id)), fRefill(std::move(refill)) {
    gap(4).padding(6);
    song::Song* S = P->song();
    const song::Song::Vca* v = nullptr;
    for (auto& x : S->vcas) if (x.id == fId) v = &x;
    if (!v) return;
    View* h = add<View>();
    h->row().alignItems(1).gap(6);
    h->add<Label>(v->name, 2, Label::Ink, 600)->width(120);
    fDb = h->add<Label>(dbStr(v->db), 1, Label::Lab);
    fDb->width(64);
    h->add<View>()->grow();
    Button* mu = h->add<Button>("Mute", [this] { toggleMute(); });
    mu->setOn(v->mute);
    mu->tip = "Mute everything on this VCA";
    h->add<Button>("Delete", [this] { del(); })->tip = "Delete this VCA; the tracks keep their own faders";
    fSl = add<Slider>(380);
    fSl->setValue((float)((v->db + 60) / 66));
    fSl->defaultValue = 60.f / 66;
    fSl->tip = "Level of the whole VCA (double-click: 0 dB)";
    fSl->onChange = [this](float p) { setDb(std::round((p * 66 - 60) * 10) / 10); };
    View* m = add<View>();
    m->row().wrap().gap(4).alignItems(1);
    for (size_t i = 0; i < S->tracks.size(); ++i)
      if (S->tracks[i].vca == fId) {
        int ti = (int)i;
        m->add<Button>(S->tracks[i].name + " ×", [this, ti] {
          fP->song()->label("VCA member"); fP->song()->setTrackVca(ti, ""); fP->commit(true); fRefill(); })->tip = "Take it off this VCA";
      }
    Button* add = m->add<Button>("Add track…");
    add->onClick = [this, add] {
      song::Song* S = fP->song();
      std::vector<MenuItem> items;
      for (size_t i = 0; i < S->tracks.size(); ++i) {
        const song::Track& t = S->tracks[i];
        if (t.kind == "return" || t.vca == fId) continue;
        MenuItem it;
        it.label = t.name + (t.vca.empty() ? "" : " (moves from another VCA)");
        int ti = (int)i;
        it.run = [this, ti] { fP->song()->label("VCA member"); fP->song()->setTrackVca(ti, fId); fP->commit(true); fRefill(); };
        items.push_back(it);
      }
      SkRect r = add->winRect();
      openMenu(*window(), items, {r.left(), r.bottom() + 2});
    };
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRRect(SkRRect::MakeRectXY(bounds(), strip::corner(7, strip::kBoxR), strip::corner(7, strip::kBoxR)), strokeP(withAlpha(x.th.line, 0.9f)));
  }
  static std::string dbStr(double db) { char b[24]; if (db <= -60) return "-inf dB"; std::snprintf(b, sizeof b, "%+.1f dB", db); return b; }

 private:
  Value list() const { return fP->song()->value().get("vca"); }
  Value with(const std::function<Value(Value)>& f) const {
    Value L = list();
    std::vector<Value> xs;
    for (size_t i = 0; i < L.size(); ++i) xs.push_back(idText(L.at(i).get("id")) == fId ? f(L.at(i)) : L.at(i));
    return fm::makeArr(std::move(xs));
  }
  void setDb(double db) {
    song::Song* S = fP->song();
    double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (t - fLast < 0.8) S->amendNext();  // one drag = one undo step
    fLast = t;
    S->label("VCA level");
    S->setVcas(with([&](Value v) { return fm::objWith(v, fm::key("db"), Value::num(db)); }));
    fDb->setText(dbStr(db));
    // live: every member's fader times the new VCA level, no new scene
    for (const song::Track& tr : S->tracks)
      if (tr.vca == fId && fP->audible(S->trackIndex(tr.id))) fP->live(tr.id, "vol", tr.vol * S->vcaGain(tr));
    fP->commit(false);
  }
  void toggleMute() {
    song::Song* S = fP->song();
    S->label("VCA mute");
    S->setVcas(with([&](Value v) { return fm::objWith(v, fm::key("mute"), Value::boolean(!fm::scene::truthy(v.get("mute")))); }));
    fP->commit(true);
    fRefill();
  }
  void del() {
    song::Song* S = fP->song();
    Value L = list();
    std::vector<Value> xs;
    for (size_t i = 0; i < L.size(); ++i) if (idText(L.at(i).get("id")) != fId) xs.push_back(L.at(i));
    S->label("Delete VCA");
    S->setVcas(fm::makeArr(std::move(xs)));
    fP->commit(true);
    fRefill();
  }
  MixerPanel* fP;
  std::string fId;
  std::function<void()> fRefill;
  Label* fDb = nullptr;
  Slider* fSl = nullptr;
  double fLast = -9;
};
}  // namespace

View* MixerPanel::openVca() {
  if (!window() || !song()) return nullptr;
  ToolWin w = makeWin(*window(), "VCA faders", 440, nullptr);
  View* body = w.body;
  auto refill = std::make_shared<std::function<void()>>();
  *refill = [this, body, refill] {
    body->clearChildren();
    View* r = body->add<View>();
    r->row().gap(6).alignItems(1);
    TextField* name = r->add<TextField>("", "Name of the VCA", 240);
    r->add<Button>("New VCA", [this, name, refill] {
      song::Song* S = song();
      Value L = S->value().get("vca");
      std::vector<Value> xs;
      for (size_t i = 0; i < L.size(); ++i) xs.push_back(L.at(i));
      fm::ObjBuilder b;
      b.set(fm::key("id"), Value::str(rid()));
      b.set(fm::key("n"), Value::str(name->value().empty() ? "VCA " + std::to_string(xs.size() + 1) : name->value()));
      b.set(fm::key("db"), Value::num(0));
      b.set(fm::key("mute"), Value::boolean(false));
      xs.push_back(b.build());
      S->label("New VCA");
      S->setVcas(fm::makeArr(std::move(xs)));
      commit(false);
      (*refill)();
    });
    if (song()->vcas.empty())
      body->add<Label>("No VCAs yet. A VCA moves several tracks together without moving their own faders.", 1, Label::Lab)->width(400);
    for (auto& v : song()->vcas) body->add<VcaRow>(this, v.id, [refill] { (*refill)(); });
    body->relayout();
  };
  (*refill)();
  lastLayer = w.root;
  return w.root;
}

// ============================================================================================ snapshots

namespace {
struct SnapOpts { bool lv = true, pn = true, ms = true, sd = true, fx = true; };
SnapOpts gSnap;

}  // namespace

Value mixCapture(song::Song* S, bool settings) {
  fm::ObjBuilder tr;
  Value T = S->value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    fm::ObjBuilder r;
    r.set(fm::key("vol"), t.get("vol").isNum() ? t.get("vol") : Value::num(0.8));
    r.set(fm::key("pan"), t.get("pan").isNum() ? t.get("pan") : Value::num(0));
    if (t.get("split").isObj()) r.set(fm::key("split"), t.get("split"));
    r.set(fm::key("mute"), Value::boolean(fm::scene::truthy(t.get("mute"))));
    r.set(fm::key("solo"), Value::boolean(fm::scene::truthy(t.get("solo"))));
    r.set(fm::key("sends"), t.get("sends").isObj() ? t.get("sends") : fm::emptyObj());
    r.set(fm::key("pre"), t.get("sendPre").isObj() ? t.get("sendPre") : fm::emptyObj());
    fm::ObjBuilder fx;
    Value F = t.get("fx");
    for (size_t j = 0; j < F.size(); ++j) {
      Value f = F.at(j);
      fm::ObjBuilder q;
      Value on = f.get("on");
      q.set(fm::key("on"), Value::boolean(!(on.isBool() && !on.boolean())));
      if (settings) q.set(fm::key("p"), f.get("p").isObj() ? f.get("p") : fm::emptyObj());
      std::string fid = idText(f.get("id"));
      if (!fid.empty()) fx.set(fm::key(fid), q.build());
    }
    r.set(fm::key("fx"), fx.build());
    std::string id = idText(t.get("id"));
    if (!id.empty()) tr.set(fm::key(id), r.build());
  }
  fm::ObjBuilder d;
  d.set(fm::key("tracks"), tr.build());
  d.set(fm::key("master"), Value::num(S->masterDb));
  return d.build();
}

namespace {
Value capture(song::Song* S) { return mixCapture(S); }

std::string ago(double at) {
  double s = std::max(0.0, nowSec() - at / 1000);
  char b[32];
  if (s < 60) return "just now";
  if (s < 3600) std::snprintf(b, sizeof b, "%d min ago", (int)std::lround(s / 60));
  else if (s < 86400) std::snprintf(b, sizeof b, "%d h ago", (int)std::lround(s / 3600));
  else std::snprintf(b, sizeof b, "%d d ago", (int)std::lround(s / 86400));
  return b;
}
}  // namespace

View* MixerPanel::openSnapshots() {
  if (!window() || !song()) return nullptr;
  ToolWin w = makeWin(*window(), "Mix snapshots", 460, nullptr);
  View* body = w.body;
  auto refill = std::make_shared<std::function<void()>>();
  auto snaps = [this] { return song()->value().get("snaps"); };
  auto setSnaps = [this](std::vector<Value> xs, const std::string& label) {
    song()->label(label);
    song()->setSongKey("snaps", fm::makeArr(std::move(xs)));
    commit(false);
  };
  *refill = [this, body, refill, snaps, setSnaps] {
    body->clearChildren();
    View* r = body->add<View>();
    r->row().gap(6).alignItems(1);
    TextField* name = r->add<TextField>("", "Name of the snapshot", 260);
    r->add<Button>("Save", [this, name, refill, snaps, setSnaps] {
      Value L = snaps();
      std::vector<Value> xs;
      for (size_t i = 0; i < L.size(); ++i) xs.push_back(L.at(i));
      fm::ObjBuilder b;
      b.set(fm::key("id"), Value::str(rid()));
      b.set(fm::key("name"), Value::str(name->value().empty() ? "Snapshot " + std::to_string(xs.size() + 1) : name->value()));
      b.set(fm::key("at"), Value::num(std::round(nowSec() * 1000)));
      b.set(fm::key("d"), capture(song()));
      xs.push_back(b.build());
      setSnaps(std::move(xs), "Save snapshot");
      (*refill)();
    })->tip = "Keep the mixer as it is now";
    // what a recall brings back
    View* ticks = body->add<View>();
    ticks->row().wrap().gap(14);
    auto tick = [&](const char* label, bool* v, const char* tip) {
      TickLine* b = ticks->add<TickLine>(label);
      b->setOn(*v);
      b->tip = tip;
      b->onClick = [b, v] { *v = !*v; b->setOn(*v); };
    };
    tick("Levels", &gSnap.lv, "Fader of each track and the master");
    tick("Pan", &gSnap.pn, "Pan of each track");
    tick("Mute and solo", &gSnap.ms, "Mute and solo buttons");
    tick("Sends", &gSnap.sd, "Send amounts and before or after the fader");
    tick("Inserts", &gSnap.fx, "Every insert: its switch and all its settings");
    Value L = snaps();
    if (!L.size()) body->add<Label>("No snapshots yet. Save one, change the mix, and flip back.", 1, Label::Lab)->width(420);
    for (size_t i = 0; i < L.size(); ++i) {
      Value x = L.at(i);
      std::string id = idText(x.get("id"));
      View* row = body->add<View>();
      row->row().gap(6).alignItems(1);
      row->add<Label>(std::string(x.get("name").str()), 2, Label::Ink, 600)->width(150);
      row->add<Label>(ago(x.get("at").isNum() ? x.get("at").num() : 0), 1, Label::Lab)->width(70);
      row->add<View>()->grow();
      row->add<Button>("Recall", [this, x] {
        Value d = x.get("d");
        song()->label("Recall snapshot");
        song()->recallMix(d.get("tracks"), d.get("master"), gSnap.lv, gSnap.pn, gSnap.ms, gSnap.sd, gSnap.fx);
        commit(true);
        valuesChanged();
      })->tip = "Bring this snapshot back (one undo step)";
      row->add<Button>("Update", [this, id, snaps, setSnaps, refill] {
        Value L = snaps();
        std::vector<Value> xs;
        for (size_t k = 0; k < L.size(); ++k) {
          Value v = L.at(k);
          if (idText(v.get("id")) == id) { v = fm::objWith(v, fm::key("d"), capture(song())); v = fm::objWith(v, fm::key("at"), Value::num(std::round(nowSec() * 1000))); }
          xs.push_back(v);
        }
        setSnaps(std::move(xs), "Update snapshot");
        (*refill)();
      })->tip = "Replace it with the mixer as it is now";
      row->add<Button>("Delete", [this, id, snaps, setSnaps, refill] {
        Value L = snaps();
        std::vector<Value> xs;
        for (size_t k = 0; k < L.size(); ++k) if (idText(L.at(k).get("id")) != id) xs.push_back(L.at(k));
        setSnaps(std::move(xs), "Delete snapshot");
        (*refill)();
      });
    }
    body->relayout();
  };
  (*refill)();
  lastLayer = w.root;
  return w.root;
}

// ============================================================================================ routing map

namespace {
// tracks on the left, groups and returns in the middle, the Master on the right; a line per output, dashed per send.
// Drag a track's box onto a group, a return or the Master to re-route it.
class RoutingMap : public View {
 public:
  explicit RoutingMap(MixerPanel* P) : fP(P) { width(720).height(470); }
  std::string describe() const override { return "Routing map, " + std::to_string(links) + (links == 1 ? " sidechain" : " sidechains"); }
  struct Box { int track; SkRect r; };
  void place() {
    fBoxes.clear();
    song::Song* S = fP->song();
    std::vector<int> left, mid;
    for (size_t i = 0; i < S->tracks.size(); ++i) (S->tracks[i].bus ? mid : left).push_back((int)i);
    auto col = [&](const std::vector<int>& v, float x, float w) {
      float h = std::min(22.f, (bounds().height() - 10) / std::max<size_t>(1, v.size()));
      for (size_t k = 0; k < v.size(); ++k) fBoxes.push_back({v[k], SkRect::MakeXYWH(x, 5 + k * h, w, h - 3)});
    };
    col(left, 6, 190);
    col(mid, 300, 170);
    fBoxes.push_back({-1, SkRect::MakeXYWH(600, bounds().height() / 2 - 20, 110, 40)});
  }
  const Box* boxOf(int t) const { for (auto& b : fBoxes) if (b.track == t) return &b; return nullptr; }
  int destOf(int t) const {  // the scene's dest(): explicit output, else its group, else the Master
    song::Song* S = fP->song();
    const song::Track& k = S->tracks[t];
    if (!k.out.empty() && k.out != "master") { int i = S->trackIndex(k.out); if (i >= 0 && i != t) return i; }
    if (k.out == "master") return -1;
    if (!k.grp.empty()) { int i = S->trackIndex(k.grp); if (i >= 0) return i; }
    return -1;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    if (fBoxes.empty() || fW != bounds().width()) { fW = bounds().width(); place(); }
    song::Song* S = fP->song();
    c->drawRRect(SkRRect::MakeRectXY(bounds(), strip::corner(6, strip::kBoxR), strip::corner(6, strip::kBoxR)), fillP(mix(th.display, deep(th), 0.5f)));
    // lines first
    for (auto& b : fBoxes) {
      if (b.track < 0) continue;
      const Box* d = boxOf(destOf(b.track));
      if (!d) continue;
      SkPath p;
      SkPoint a{b.r.right(), b.r.centerY()}, z{d->r.left(), d->r.centerY()};
      p.moveTo(a);
      p.cubicTo(a.x() + 50, a.y(), z.x() - 50, z.y(), z.x(), z.y());
      c->drawPath(p, strokeP(withAlpha(strip::shownCol(S->tracks[b.track].color), 0.75f), 1.4f));
      for (auto& [rid, lv] : S->tracks[b.track].sends) {
        if (!(lv > 0)) continue;
        const Box* r = boxOf(S->trackIndex(rid));
        if (!r) continue;
        SkPath q;
        SkPoint z2{r->r.left(), r->r.centerY()};
        q.moveTo(a);
        q.cubicTo(a.x() + 50, a.y(), z2.x() - 50, z2.y(), z2.x(), z2.y());
        SkPaint dp = strokeP(withAlpha(th.accent, 0.35f + 0.5f * (float)lv), 1.2f);
        const SkScalar iv[] = {4, 3};
        dp.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
        c->drawPath(q, dp);
      }
    }
    // sidechains: a dotted amber line from the track a device listens to, its dot at the listening track
    const Value tracks = S->value().get("tracks");
    links = 0;
    for (auto& b : fBoxes) {
      if (b.track < 0) continue;
      for (auto& src : dev::sidechainsOf(tracks.at((size_t)b.track))) {
        const int from = S->trackIndex(src);  // a track that is gone has no line (-1 would be the Master's box)
        const Box* f = from < 0 ? nullptr : boxOf(from);
        if (!f) continue;
        const bool same = f->r.left() == b.r.left(), back = f->r.left() > b.r.left();  // back: from a group to a track on its left
        const SkPoint a{back ? f->r.left() : f->r.right(), f->r.centerY() + 4};
        const SkPoint z{same ? b.r.right() : f->r.left() < b.r.left() ? b.r.left() : b.r.right(), b.r.centerY() + 4};
        const float bend = same ? std::min(90.f, 24 + std::fabs(a.y() - z.y()) * 0.3f) : 50;
        SkPath q;
        q.moveTo(a);
        q.cubicTo(a.x() + (back ? -bend : bend), a.y(), z.x() + (z.x() == b.r.left() ? -bend : bend), z.y(), z.x(), z.y());
        SkPaint dp = strokeP(kKeyCol, 1.4f);
        const SkScalar iv[] = {1.5f, 3.5f};
        dp.setStrokeCap(SkPaint::kRound_Cap);
        dp.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
        c->drawPath(q, dp);
        c->drawCircle(z.x(), z.y(), 3, fillP(kKeyCol));
        ++links;
      }
    }
    for (auto& b : fBoxes) {
      SkColor col = b.track < 0 ? th.accent : strip::shownCol(S->tracks[b.track].color);
      bool hot = fDragFrom >= 0 && b.r.contains(fAt.x(), fAt.y());
      c->drawRRect(SkRRect::MakeRectXY(b.r, strip::corner(4, strip::kCtlR), strip::corner(4, strip::kCtlR)), fillP(hot ? mix(col, th.panel, 0.45f) : mix(th.panel2, deep(th), 0.8f)));
      c->drawRect(SkRect::MakeLTRB(b.r.left(), b.r.top(), b.r.left() + 3, b.r.bottom()), fillP(col));
      std::string n = b.track < 0 ? "Master" : S->tracks[b.track].name;
      if (b.track >= 0 && S->tracks[b.track].kind == "return") n += "  (return)";
      txt(c, x, n, b.r.left() + 8, b.r.centerY() + 4, std::min(11.f, b.r.height() * 0.6f), th.ink);
    }
    if (fDragFrom >= 0) {
      const Box* f = boxOf(fDragFrom);
      if (f) c->drawLine(f->r.right(), f->r.centerY(), fAt.x(), fAt.y(), strokeP(th.accent, 2));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      fDragFrom = -2;
      for (auto& b : fBoxes) if (b.track >= 0 && !fP->song()->tracks[b.track].bus && b.r.contains(p.x(), p.y())) fDragFrom = b.track;
      if (fDragFrom < 0) for (auto& b : fBoxes) if (b.track >= 0 && b.r.contains(p.x(), p.y())) fDragFrom = b.track;
      fAt = p;
      if (fDragFrom < -1) fDragFrom = -1;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDragFrom >= 0) { fAt = p; invalidate(); return true; }
    if (e.kind == PointerEvent::Up && fDragFrom >= 0) {
      int from = fDragFrom;
      fDragFrom = -1;
      for (auto& b : fBoxes) {
        if (!b.r.contains(p.x(), p.y()) || b.track == from) continue;
        song::Song* S = fP->song();
        if (b.track < 0) { S->label("Output to Master"); S->setOut(from, "master"); }
        else if (S->tracks[b.track].bus) { S->label("Output to " + S->tracks[b.track].name); S->setOut(from, S->tracks[b.track].id); }
        else break;
        ++moves;
        fP->commit(true);
        break;
      }
      invalidate();
      return true;
    }
    return true;
  }
  int moves = 0, links = 0;
  static constexpr SkColor kKeyCol = 0xfff5b84c;
  std::vector<Box> fBoxes;

 private:
  MixerPanel* fP;
  int fDragFrom = -1;
  SkPoint fAt{0, 0};
  float fW = 0;
};
}  // namespace

View* MixerPanel::openRouting() {
  if (!window() || !song()) return nullptr;
  ToolWin w = makeWin(*window(), "Routing map", 740, nullptr);
  w.body->add<Label>("Lines: where each track goes. Dashed: sends. Dotted amber: sidechains, the dot is the track that listens. Drag a track onto a group, a return or the Master to re-route it.", 1, Label::Lab)->width(720);
  w.body->add<RoutingMap>(this);
  lastLayer = w.root;
  return w.root;
}

}  // namespace fn::ui
