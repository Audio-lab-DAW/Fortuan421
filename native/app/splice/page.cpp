// Fortuan Native: the Browser's Splice tab (see page.h).
#include "splice/page.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "core/ui/face_button.h"
#include "core/ui/live_sign.h"
#include "core/ui/menu_icons.h"
#include "devices/browser_list.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "yoga/Yoga.h"

namespace fn::splice {
using namespace fn::ui;

namespace {
constexpr float kRow = dev::kBrowseRow;
constexpr double kPause = 0.7;  // s after the last letter
constexpr SkColor kSoundCol = 0xff46a758;  // colour: a sound is green in every tab of the Browser and in every theme
const std::string kDot = " \xC2\xB7 ";

std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
float words(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, int weight = 400, int align = 0) {
  if (s.empty() || w < 6) return 0;
  TextStyle st;
  st.size = size;
  st.color = col;
  st.weight = weight;
  st.maxLines = 1;
  st.align = align;
  auto p = x.text.layout(s, st, w);
  p->paint(c, px, cy - p->getHeight() / 2);
  return p->getLongestLine();
}
std::string number(double v, const char* unit) {
  char s[32];
  std::snprintf(s, sizeof s, std::fabs(v - std::round(v)) < 0.05 ? "%.0f%s" : "%.1f%s", v, unit);
  return v > 0 ? s : "";
}
std::string count(int n) {  // 7694 -> "7,694"
  std::string s = std::to_string(n);
  for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
  return s;
}
std::string plain(const std::string& name) {  // without its ending
  const size_t dot = name.find_last_of('.');
  return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}
}  // namespace

// ------------------------------------------------------------------------------------------------- the list
class SoundList : public View {
 public:
  SoundList(const Client& c) : fC(c) { height(kRow); }
  std::function<void(int row, bool click)> onSelect;  // click: heard when it is here
  std::function<void(int row)> onUse, onWeb;
  std::function<void(int row, SkPoint at)> onMenu;
  std::function<void()> onMore;
  std::function<void(const Sound&, int phase, SkPoint win)> onDrag;
  std::function<void(SkRect)> onReveal;

  // tail: the line under the sounds; more: a click on it brings the next ones
  void set(std::vector<Sound> s, const std::string& tail, bool more, bool keep) {
    const std::string was = keep && fSel >= 0 && fSel < (int)fS.size() ? fS[(size_t)fSel].uuid + fS[(size_t)fSel].path : "";
    fS = std::move(s);
    fSel = -1;
    if (!was.empty()) for (int i = 0; i < (int)fS.size(); ++i) if (fS[(size_t)i].uuid + fS[(size_t)i].path == was) { fSel = i; break; }
    fHot = -1;
    fHere.clear();
    for (auto& q : fS) fHere.push_back(!fC.pathOf(q).empty());
    setTail(tail, more);
  }
  void setTail(const std::string& tail, bool more) {
    fTail = tail;
    fMore = more;
    height(std::max(kRow, (fS.size() + (fTail.empty() ? 0 : 1)) * kRow));
    invalidate();
    relayout();
  }
  void owned() {  // a sound came in
    for (size_t i = 0; i < fS.size(); ++i) fHere[i] = !fC.pathOf(fS[i]).empty();
    invalidate();
  }
  const std::vector<Sound>& sounds() const { return fS; }
  const std::string& tail() const { return fTail; }
  bool here(int r) const { return fHere[(size_t)r]; }
  int selected() const { return fSel; }
  SkRect rowBox(int r) const { return SkRect::MakeXYWH(0, r * kRow, bounds().width(), kRow); }

  // the sound that is heard shows a turning cassette in place of its picture
  void hearIt(const std::string& path, const std::function<void()>& play) {
    if (fHeard.begin(path, play)) animate();
    invalidate();
  }
  HeardSound& heard() { return fHeard; }
  bool tick(double now) override {
    const auto did = fHeard.tick(now);
    if (did == ui::HeardSound::Draw) invalidate(fSignBox);
    if (did == ui::HeardSound::End) invalidate();
    return did != ui::HeardSound::End;
  }
  void stilled() override { fHeard.stop(); }

  void select(int r, bool click) {
    if (r < 0 || r >= (int)fS.size()) return;
    fSel = r;
    invalidate();
    if (onReveal) onReveal(rowBox(r));
    if (onSelect) onSelect(r, click);
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect clip = SkRect::MakeEmpty();
    c->getLocalClipBounds(&clip);
    const float W = bounds().width();
    const int r0 = std::max(0, (int)std::floor(clip.top() / kRow)), r1 = std::min((int)fS.size() - (fTail.empty() ? 1 : 0), (int)std::floor(clip.bottom() / kRow));
    // from the right: here or one credit, length, key, tempo; the name takes what it needs of the rest, tags and pack what is left
    const bool wide = W > 620, tiny = W < 420;
    const float xWeb = W - 26, xBadge = xWeb - (tiny ? 52 : 118), xSecs = xBadge - 56, xKey = xSecs - 76, xBpm = xKey - 72, xFit = xBpm - 104;
    for (int r = r0; r <= r1; ++r) {
      const SkRect b = SkRect::MakeXYWH(0, r * kRow, W, kRow);
      const float cy = b.centerY();
      if (r == (int)fS.size()) {
        if (fMore) dev::drawBrowseRow(c, x.th, b, false, r == fHot);
        words(c, x, fTail, 31, cy, W - 40, fMore ? x.th.fs2 : x.th.fs1, fMore ? x.th.ink : x.th.mut);
        continue;
      }
      const Sound& s = fS[(size_t)r];
      const bool sel = r == fSel, hot = r == fHot, have = fHere[(size_t)r];
      dev::drawBrowseRow(c, x.th, b, sel, hot);
      const SkColor ink = dev::browseInk(x.th, sel, x.th.ink), quiet = dev::browseQuiet(x.th, sel, x.th.mut);
      const bool lit = sel && x.th.flat;
      if (have && fHeard.any() && fHeard.on(fC.pathOf(s))) {
        fSignBox = SkRect::MakeXYWH(7, cy - 7, ui::signWidth(ui::Sign::Cassette, 14), 14);
        ui::drawSign(c, ui::Sign::Cassette, {fSignBox.left(), fSignBox.top()}, 14, ink, fHeard.turned());
      } else drawGlyph(c, glyphNamed(s.type == "loop" ? "loop" : "wave"), {16, cy}, lit ? ink : have ? mix(kSoundCol, x.th.ink, 0.8f) : withAlpha(x.th.ink, 0.45f), 15);
      const float right = wide ? (s.fits.empty() ? xBpm : xFit) : xBadge, tx = 31;
      const float w = words(c, x, plain(s.name), tx, cy, right - tx - 10, x.th.fs2, ink, sel ? 600 : 400);
      if (wide) {
        const std::string more = s.pack + (s.pack.empty() || s.tags.empty() ? "" : kDot) + s.tags;
        if (const float px = std::max(tx + w + 14, tx + (right - tx) * 0.42f); right - px > 60) words(c, x, more, px, cy, right - px - 12, x.th.fs1, quiet);
        if (!s.fits.empty()) words(c, x, s.fits, xFit, cy, 96, x.th.fs1, lit ? ink : x.th.accent);
        words(c, x, number(s.bpm, " BPM"), xBpm, cy, 66, x.th.fs1, quiet);
        words(c, x, s.key, xKey, cy, 70, x.th.fs1, quiet);
        words(c, x, number(s.secs, " s"), xSecs, cy, 50, x.th.fs1, quiet);
      }
      words(c, x, have ? (tiny ? "Here" : "On this computer") : "1 credit", xBadge, cy, xWeb - xBadge - 6, x.th.fs1, lit ? quiet : have ? mix(kSoundCol, x.th.ink, 0.7f) : x.th.mut);
      if (!s.link.empty()) drawGlyph(c, glyphNamed("phones"), {xWeb + 9, cy}, withAlpha(ink, hot && fHotWeb ? 1.f : 0.5f), 14);
    }
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (const int phase = fGrab.step(e)) { if (fHeldOn && onDrag) onDrag(fHeld, phase, {e.x, e.y}); return true; }
    int r = p.y() < 0 || p.x() < 0 || p.x() > bounds().width() ? -1 : (int)(p.y() / kRow);
    const int n = (int)fS.size();
    if (r > n || (r == n && !fMore)) r = -1;
    const bool web = r >= 0 && r < n && !fS[(size_t)r].link.empty() && p.x() > bounds().width() - 28;
    if (e.kind == PointerEvent::Move) {
      if (r != fHot || web != fHotWeb) {
        fHot = r;
        fHotWeb = web;
        tip = web ? "Hear it on splice.com" : r >= 0 && r < n ? fS[(size_t)r].name + (fS[(size_t)r].pack.empty() ? "" : kDot + fS[(size_t)r].pack) : "";
        cursor = r >= 0 ? Cursor::Point : Cursor::None;
        invalidate();
      }
      return false;
    }
    if (e.kind != PointerEvent::Down || r < 0) return false;
    if (r == n) { if (e.button == 0 && onMore) onMore(); return true; }
    if (e.button == 1) {
      select(r, false);
      const SkRect w = winRect();
      if (onMenu) onMenu(r, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
      return true;
    }
    if (e.button != 0) return false;
    fHeldOn = !web;
    if (web) { select(r, false); if (onWeb && e.clicks == 1) onWeb(r); return true; }
    fHeld = fS[(size_t)r];
    if (e.clicks == 1) fGrab.down(e);
    select(r, e.clicks == 1);
    if (e.clicks == 2 && onUse) onUse(r);
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; fHotWeb = false; invalidate(); } }
  std::string helpAt(SkPoint p, SkRect* area) const override {
    const int r = p.y() < 0 ? -1 : (int)(p.y() / kRow);
    if (r < 0 || r >= (int)fS.size()) return "";
    if (area) *area = rowBox(r);
    return here(r) ? "Click to hear it. Drag it onto a track, or double-click to add it to the selected track at the playhead"
                   : "Drag it onto a track: Fortuan gets it from Splice for one credit and places it there. The headphones at the right open it on splice.com, where you can hear it first";
  }
  std::string describe() const override { return "splice sounds"; }

 private:
  const Client& fC;
  std::vector<Sound> fS;
  std::vector<char> fHere;
  std::string fTail;
  bool fMore = false, fHotWeb = false, fHeldOn = false;
  int fSel = -1, fHot = -1;
  HeardSound fHeard;
  SkRect fSignBox = SkRect::MakeEmpty();  // where its cassette stands
  dev::Grab fGrab;
  Sound fHeld;
};

// ------------------------------------------------------------------------------------------------- the page
void SplicePage::setSlim(bool on) { dev::slimBar(fBar, fSearch, 260, 26, on); }

SplicePage::SplicePage(Client& c, PageHost host) : fC(c), fHost(std::move(host)) {
  gap(6).alignItems(3);
  clips = true;
  View* bar = fBar = add<View>();
  bar->row().alignItems(1).gap(8).height(26);
  View* where = bar->add<ChoiceBox>(2);
  fBShop = where->add<FaceButton>(FaceButton::Choice, "find", "On Splice", [this] { show(Shop); });
  fBShop->tip = "Search all of Splice";
  fBHere = where->add<FaceButton>(FaceButton::Choice, "wave", "On this computer", [this] { show(Here); });
  fBHere->tip = "The Splice sounds you already have. They need no sign-in";
  fSearch = bar->add<TextField>("", "Search Splice", 260);
  fSearch->grow(1).shrink(1);
  YGNodeStyleSetMinWidth(fSearch->node(), 110);
  fSearch->tip = "Describe the sound you look for, in English: \"warm analog pad\", \"punchy techno kick\"";
  fSearch->onChange = [this](const std::string&) {
    if (fWhere == Here) { refill(); return; }
    fDue = now() + kPause;
    wakeAt(fDue);
  };
  fSearch->onEnter = [this](const std::string&) { searchNow(); };
  View* kind = bar->add<ChoiceBox>(2);
  auto pick = [this](const char* k) { return [this, k] { fKind = k; light(); save(); searchNow(); }; };
  fBAny = kind->add<FaceButton>(FaceButton::Choice, "", "All", pick(""));
  fBLoop = kind->add<FaceButton>(FaceButton::Choice, "", "Loops", pick("loop"));
  fBShot = kind->add<FaceButton>(FaceButton::Choice, "", "One-shots", pick("oneshot"));
  fBTempo = bar->add<FaceButton>(FaceButton::Tick, "clock", "At song tempo", [this] { fBTempo->setOn(!fBTempo->on()); searchNow(); });
  fBTempo->tip = "Only loops that are at most 3 BPM away from your song's tempo";
  fBListen = bar->add<FaceButton>(FaceButton::Tick, "speaker", "Listen on click", [this] {
    if (fHost.setListen) fHost.setListen(!(fHost.listen && fHost.listen()));
    if (fHost.hush && !(fHost.listen && fHost.listen())) fHost.hush();
    light();
  });
  fBListen->tip = "One click plays a sound that is on this computer, also while your song plays";
  fBMenu = bar->add<FaceButton>(FaceButton::Drop, "", "Options", [this] { options(); });

  fGate = add<View>();
  fGate->grow(1).gap(12).padding(26, 20).alignItems(1);
  Label* t = fGate->add<Label>("Search all of Splice and drag sounds onto your tracks", 3, Label::Ink, 600);
  t->lines(1);
  fGateText = fGate->add<Label>("", 2, Label::Lab);
  fGateText->center().lines(4);
  fBSign = fGate->add<FaceButton>(FaceButton::Main, "", "Sign in to Splice", [this] {
    if (fC.signingIn()) { fC.cancelSignIn(); return; }
    fErr.clear();
    fC.signIn([this](const std::string& err) {
      fErr = err == "stopped" ? "" : err;
      save();
      light();
      if (err.empty()) { if (window()) window()->notify("You are signed in to Splice", 1); searchNow(); }
    });
    light();
  });

  for (View* v : {fBar}) YGNodeStyleSetMargin(v->node(), YGEdgeHorizontal, dev::kPagePad);
  fPart = add<dev::BrowsePart>();
  fPart->grow(1);
  YGNodeStyleSetFlexBasis(fPart->node(), 0);
  fPartHead = fPart->add<dev::PartHead>([this] { fShut = !fShut; light(); });
  fScroll = fPart->add<ScrollView>();
  fScroll->grow(1);
  YGNodeStyleSetFlexBasis(fScroll->node(), 0);
  fList = fScroll->content()->add<SoundList>(fC);
  fList->heard().sounding = fHost.sounding;
  fList->onSelect = [this](int r, bool click) {
    if (fList->here(r)) { if (click && fHost.listen && fHost.listen()) hear(fC.pathOf(fList->sounds()[(size_t)r])); }
    else if (fHost.hush) fHost.hush();
    picked();
  };
  fList->onUse = [this](int r) { use(r); };
  fList->onWeb = [this](int r) { web(fList->sounds()[(size_t)r]); };
  fList->onMenu = [this](int r, SkPoint at) { menu(r, at); };
  fList->onMore = [this] { more(); };
  fList->onReveal = [this](SkRect r) {
    const float top = fScroll->offset(), h = fScroll->bounds().height();
    if (r.top() < top) fScroll->scrollTo(r.top());
    else if (r.bottom() > top + h) fScroll->scrollTo(r.bottom() - h);
  };
  fList->onDrag = [this](const Sound& s, int phase, SkPoint win) {
    if (!fHost.drag) return;
    places::Drag d;
    d.path = fC.pathOf(s);
    d.name = plain(s.name);
    d.color = kSoundCol;
    if (d.path.empty()) {
      d.name += kDot + "1 credit";
      d.fetch = [this, s](SkPoint at, std::function<void(const std::string&)> got) { buy(s, at, std::move(got)); };
    }
    fHost.drag(d, phase, win);
  };
  fStatus = add<Label>("", 1, Label::Lab);
  fStatus->lines(1);
  YGNodeStyleSetMargin(fStatus->node(), YGEdgeHorizontal, dev::kPagePad);
  light();
}

SplicePage::~SplicePage() {
  if (fHost.hush) fHost.hush();
}

void SplicePage::load() {
  bool ok = false;
  const frame::Json j = frame::Json::parse(fHost.state ? fHost.state() : std::string(), &ok);
  if (!ok) return;
  fFolder = j.get("folder");
  fKind = j.get("kind");
  fAskFirst = j.get("ask") != "no";
  fWhere = j.get("where") == "here" ? Here : Shop;
  fC.setKnown(j.get("signed") == "yes");
}

void SplicePage::save() {
  if (fFirst || !fHost.saveState) return;
  frame::Json j = frame::Json::object();
  j.set("folder", frame::Json(fFolder));
  j.set("kind", frame::Json(fKind));
  j.set("ask", frame::Json(std::string(fAskFirst ? "yes" : "no")));
  j.set("where", frame::Json(std::string(fWhere == Here ? "here" : "shop")));
  j.set("signed", frame::Json(std::string(fC.signedIn() ? "yes" : "no")));
  fHost.saveState(j.dump());
}

void SplicePage::shown() {
  if (fFirst) {
    load();
    fFirst = false;
    if (!fFolder.empty()) fC.setFolder(fFolder);
  }
  fC.scan([this] {  // the Splice app may have brought new ones
    fScanned = true;
    if (fWhere == Here) refill();
    else fList->owned();
  });
  show(fWhere);
}

void SplicePage::show(Where w) {
  const bool moved = w != fWhere;
  fWhere = w;
  fDue = 0;
  if (fHost.hush && moved) fHost.hush();
  fSearch->setPlaceholder(w == Shop ? "Search Splice" : "Search your Splice sounds");
  light();
  if (w == Here) refill();
  else if (moved && !fSearch->value().empty() && fHead.empty()) searchNow();
  else took({}, true);  // as it was
  if (moved) { fScroll->scrollTo(0); save(); }
}

// what is lit, and what is to be seen at all
void SplicePage::light() {
  const bool gate = fWhere == Shop && !fC.signedIn();
  fBShop->setOn(fWhere == Shop);
  fBHere->setOn(fWhere == Here);
  fBAny->setOn(fKind.empty());
  fBLoop->setOn(fKind == "loop");
  fBShot->setOn(fKind == "oneshot");
  fBListen->setOn(fHost.listen && fHost.listen());
  fSearch->setHidden(gate);
  fBAny->parent()->setHidden(gate);
  fBTempo->setHidden(gate);
  fGate->setHidden(!gate);
  fPart->setHidden(gate);
  fScroll->setHidden(fShut);
  heading();
  fStatus->setHidden(gate);
  fBSign->setHidden(!fC.available());
  fBSign->setText(fC.signingIn() ? "Cancel" : "Sign in to Splice");
  fGateText->setText(!fC.available() ? "This version of Fortuan cannot reach Splice. The sounds you already have are under On this computer."
                     : fC.signingIn() ? "Sign in on the page that opened in your web browser, then come back here."
                     : (fErr.empty() ? std::string() : fErr + ".\n") + "You sign in on splice.com in your web browser. Fortuan never sees your password.\n"
                       "Searching is free. A sound you don't have yet costs one credit and needs a Splice plan.");
  relayout();
}

void SplicePage::refill() {
  std::vector<std::string> want;
  std::istringstream in(lower(fSearch->value()));
  for (std::string w; in >> w;) want.push_back(w);
  const double song = fBTempo->on() && fHost.songBpm ? fHost.songBpm() : 0;
  std::vector<Sound> v;
  for (auto& s : fC.local()) {
    if (!fKind.empty() && s.type != fKind) continue;
    if (song > 0 && std::fabs(s.bpm - song) > 3) continue;
    const std::string in1 = lower(s.name + " " + s.pack + " " + s.tags + " " + s.key);
    if (std::all_of(want.begin(), want.end(), [&](const std::string& w) { return in1.find(w) != std::string::npos; })) v.push_back(s);
  }
  const bool none = fC.local().empty();
  std::string tail;
  if (v.empty()) tail = !fScanned ? "Reading\xE2\x80\xA6" : none ? "No Splice sounds found on this computer. Under Options you can choose the folder the Splice app saves to" : "Nothing like that among your Splice sounds";
  fList->set(std::move(v), tail, false, true);
  heading();
  picked();
}

void SplicePage::heading() { fPartHead->set(fWhere == Here ? "On this computer" : fHead.empty() ? "Splice" : fHead, fList->sounds().empty() ? -1 : (int)fList->sounds().size(), !fShut); }

void SplicePage::wake(double t) {
  if (fDue > 0 && t >= fDue - 0.01) searchNow();
}

void SplicePage::setQuery(const std::string& q) {
  fSearch->setValue(q);
  searchNow();
}

void SplicePage::searchNow() {
  fDue = 0;
  if (fWhere == Here) { refill(); return; }
  if (!fC.signedIn()) return;
  fHead.clear();
  fFound.clear();
  fPage = fTotal = 0;
  fMore = false;
  fErr.clear();
  if (fSearch->value().find_first_not_of(' ') == std::string::npos) { ++fNo; fSearching = false; took({}, true); return; }
  ask(1);
}

void SplicePage::ask(int page) {
  Query q;
  q.text = fSearch->value();
  q.type = fKind;
  q.page = page;
  const double song = fBTempo->on() && fHost.songBpm ? fHost.songBpm() : 0;
  if (song > 0) {
    q.bpmMin = std::max(1, (int)std::ceil(song - 3));
    q.bpmMax = (int)std::floor(song + 3);
    if (q.type.empty()) q.type = "loop";
  }
  fSearching = true;
  took({}, true);
  const int no = ++fNo;
  fC.search(q, [this, no, page](Found f) { if (no == fNo) { fSearching = false; fPage = page; took(std::move(f), page > 1); } });
}

// an answer; more = under what is there already. An empty one that is not an answer (ok false, no words) only draws the list again
void SplicePage::took(Found f, bool more) {
  if (f.signIn) { fErr = f.err; save(); light(); return; }
  if (f.ok || !f.err.empty()) {
    fErr = f.err;
    if (f.ok) {
      if (!more) fFound.clear();
      for (auto& s : f.sounds)
        if (std::none_of(fFound.begin(), fFound.end(), [&](const Sound& o) { return o.uuid == s.uuid; })) fFound.push_back(std::move(s));
      fMore = f.more;
      if (f.total) fTotal = f.total;
    }
    if (!more) fScroll->scrollTo(0);
  }
  if (fWhere != Shop) return;
  const std::string tail = fSearching ? (fFound.empty() ? "Searching Splice\xE2\x80\xA6" : "Getting more\xE2\x80\xA6")
                           : !fErr.empty() ? fErr + ". Click to try again"
                           : fMore ? "Show more" + (fTotal > (int)fFound.size() ? " (" + count(fTotal) + " found)" : std::string())
                           : !fFound.empty() ? ""
                           : fHead.empty() && fSearch->value().empty() ? "Describe the sound you look for: \xE2\x80\x9Cwarm analog pad\xE2\x80\x9D, \xE2\x80\x9Cpunchy techno kick\xE2\x80\x9D" : "Splice found nothing for this";
  fList->set(fFound, tail, !fSearching && (fMore || !fErr.empty()), true);
  heading();
  picked();
}

void SplicePage::more() {
  if (fSearching) return;
  fErr.clear();
  if (!fHead.empty()) { fHead.clear(); searchNow(); return; }
  ask(fPage + 1);
}

void SplicePage::one(const Sound& s, bool goes) {
  if (!fC.signedIn()) return;
  if (fWhere != Shop) { fWhere = Shop; light(); }
  fHead = (goes ? "Goes with " : "Sounds like ") + plain(s.name);
  fFound.clear();
  fErr.clear();
  fMore = false;
  fTotal = 0;
  fDue = 0;
  fSearching = true;
  took({}, true);
  const int no = ++fNo;
  auto got = [this, no](Found f) { if (no == fNo) { fSearching = false; took(std::move(f), false); } };
  goes ? fC.goesWith(s.uuid, got) : fC.similar(s.uuid, got);
}

void SplicePage::web(const Sound& s) {
  if (!s.link.empty() && !(fHost.openUrl && fHost.openUrl(s.link)) && window()) window()->notify("The page could not be opened: " + s.link, 2);
}

// a double-click or Enter. It never buys
void SplicePage::hear(const std::string& path) {
  if (fHost.hear) fList->hearIt(path, [&] { fHost.hear(path); });
}

void SplicePage::use(int row) {
  if (row < 0 || row >= (int)fList->sounds().size()) return;
  const Sound& s = fList->sounds()[(size_t)row];
  if (const std::string p = fC.pathOf(s); !p.empty()) { if (fHost.addAudio) fHost.addAudio(p); return; }
  if (window()) window()->notify("Drag it onto a track to get it from Splice (1 credit)", 0);
}

void SplicePage::buy(const Sound& s, SkPoint at, std::function<void(const std::string&)> got) {
  if (!fAskFirst || !window()) { fetch(s, std::move(got)); return; }
  openAsk(*window(), SkRect::MakeXYWH(at.x() - 1, at.y() - 1, 2, 2), "Get this sound from Splice?",
          plain(s.name) + " costs one credit. It is free when you got it on Splice before.", {"Cancel", "Always get, don't ask", "Get it"},
          [this, s, got = std::move(got)](int b) {
            if (b != 1 && b != 2) return;
            if (b == 1) { fAskFirst = false; save(); }
            fetch(s, got);
          }, window()->theme().accentFill);
}

void SplicePage::fetch(const Sound& s, std::function<void(const std::string&)> got) {
  fBusy = "Getting " + plain(s.name) + " from Splice\xE2\x80\xA6";
  picked();
  fC.get(s, [this, s, got = std::move(got)](const std::string& path, const std::string& err) {
    fBusy.clear();
    if (path.empty()) { picked(); if (window()) window()->notify(plain(s.name) + " did not come in. " + err, 3); light(); return; }
    if (fWhere == Here) refill();
    else { fList->owned(); picked(); }
    if (got) got(path);
  });
}

void SplicePage::menu(int row, SkPoint at) {
  if (!window()) return;
  const Sound s = fList->sounds()[(size_t)row];
  const std::string path = fC.pathOf(s);
  std::vector<ui::MenuItem> m;
  if (!path.empty()) {
    m.push_back({"Listen", [this, path] { hear(path); }});
    m.push_back({"Add it to the selected track", [this, path] { if (fHost.addAudio) fHost.addAudio(path); }});
  } else {
    m.push_back({"Get it (1 credit)", [this, s, at] { buy(s, at, {}); }});
  }
  if (!s.link.empty()) m.push_back({path.empty() ? "Hear it on splice.com" : "Show it on splice.com", [this, s] { web(s); }});
  if (!s.uuid.empty() && fC.signedIn()) {
    m.push_back({"-"});
    m.push_back({"Sounds like this", [this, s] { one(s, false); }});
    m.push_back({"Goes with this", [this, s] { one(s, true); }});
  }
  openMenu(*window(), std::move(m), at);
}

void SplicePage::options() {
  if (!window()) return;
  std::vector<ui::MenuItem> m;
  ui::MenuItem askIt{"Ask before using a credit", [this] { fAskFirst = !fAskFirst; save(); }};
  askIt.check = true;
  askIt.checked = fAskFirst;
  m.push_back(askIt);
  m.push_back({"-"});
  m.push_back({"Choose your Splice folder\xE2\x80\xA6", [this] {
    if (fHost.pickFolder) fHost.pickFolder([this](const std::string& d) {
      if (d.empty()) return;
      fFolder = d;
      fC.setFolder(d);
      save();
      shown();
    });
  }});
  m.back().tip = "The folder the Splice app saves to. Now: " + (fC.folder().empty() ? std::string("none") : fC.folder());
  m.push_back({"Look for new sounds", [this] { shown(); }});
  if (fC.signedIn()) {
    m.push_back({"-"});
    m.push_back({"Sign out of Splice", [this] { fC.signOut(); fErr.clear(); fFound.clear(); fHead.clear(); ++fNo; fSearching = false; save(); show(fWhere); }});
  }
  const SkRect r = fBMenu->winRect();
  openMenu(*window(), std::move(m), {r.left(), r.bottom() + 2});
}

void SplicePage::picked() {
  const int r = fList->selected();
  std::string t;
  if (!fBusy.empty()) t = fBusy;
  else if (r >= 0) t = fList->sounds()[(size_t)r].name + kDot + (fList->here(r) ? "Drag it onto a track, or double-click to add it at the playhead." : "Drag it onto a track to get it for one credit. The headphones let you hear it on splice.com first.");
  else if (fWhere == Shop && !fHead.empty()) t = fHead;
  else if (fWhere == Here) t = count((int)fList->sounds().size()) + (fList->sounds().size() == 1 ? " sound" : " sounds") + " from Splice. Drag one onto a track.";
  else t = "Drag a sound onto a track. Right-click it for sounds like it.";
  fStatus->setText(t);
}

bool SplicePage::key(const KeyEvent& e) {
  if (!e.down || fScroll->hidden()) return false;
  const int r = fList->selected();
  if (e.key == Key::Down) { fList->select(std::min(r + 1, (int)fList->sounds().size() - 1), true); return true; }
  if (e.key == Key::Up) { fList->select(std::max(r - 1, 0), true); return true; }
  if (e.key == Key::Enter) { use(r); return true; }
  if (e.key == Key::Escape && fHost.hush) fHost.hush();
  return false;
}

const std::vector<Sound>& SplicePage::sounds() const { return fList->sounds(); }
std::string SplicePage::note() const { return fList->tail(); }
int SplicePage::rowOf(const std::string& name) const {
  for (int i = 0; i < (int)fList->sounds().size(); ++i) if (fList->sounds()[(size_t)i].name == name) return i;
  return -1;
}
SkRect SplicePage::rowRect(int row) const {
  const SkRect w = fList->winRect(), b = fList->rowBox(row);
  const float k = fList->winScale();
  return SkRect::MakeXYWH(w.left() + b.left() * k, w.top() + b.top() * k, b.width() * k, b.height() * k);
}

}  // namespace fn::splice
