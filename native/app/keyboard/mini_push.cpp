#include "keyboard/mini_push.h"
#include "core/live_parts.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/flat_clip.h"
#include "ctl/grid.h"
#include "ctl/push1.h"
#include "ctl/push_view.h"
#include "pianoroll/note_ops.h"

namespace fn::ui {
namespace {
constexpr float kFoot = 32, kSide = 26, kPad = 5, kGap = 3, kHead = 18;
constexpr const char* kKeys[12] = {"C", "D♭", "D", "E♭", "E", "F", "G♭", "G", "A♭", "A", "B♭", "B"};
constexpr uint32_t kGreenRgb = 0x34d17c;
SkColor grey(SkColor c) { return flatLook() ? pageC(c) : c; }  // the flat look takes the theme's greys
SkColor solid(uint32_t rgb) { return 0xff000000 | rgb; }
SkColor pad(uint32_t rgb) { return mix(solid(rgb), 0xff000000, 0.88f); }  // full white pads would outshine the app
float lum(uint32_t c) { return ((c >> 16) & 255) * .3f + ((c >> 8) & 255) * .59f + (c & 255) * .11f; }
void triangle(SkCanvas* c, float x, float y, float s, SkColor col) {
  SkPath p;
  p.moveTo(x, y - s).lineTo(x + s * 1.6f, y).lineTo(x, y + s).close();
  c->drawPath(p, fillP(col));
}
}  // namespace

MiniPush::MiniPush(ArrangeScreen* a, ctl::Hub& hub) : fA(a), fHub(hub) {
  fPanel = add<Button>("Panel", [this] { if (onPanel) onPanel(); });
  fPanel->tip = "The whole Push with its screen and buttons";
  fStop = add<Button>("Stop all", [this] { fA->launcher().stopAll(fA->beatNow()); });
  fStop->tip = "Stop every launched clip";
  fBack = add<Button>("Back to arrangement", [this] { fA->launcher().backAll(fA->beatNow()); });
  fBack->tip = "Every track plays its song clips again";
  row().alignItems(1).gap(6);
  YGNodeStyleSetJustifyContent(node(), YGJustifyFlexEnd);
  YGNodeStyleSetAlignItems(node(), YGAlignFlexEnd);
  fHub.pushPaint[this] = [this] { sync(); };
  fHub.appPaint[this] = [this] { sync(); };
}
MiniPush::~MiniPush() {
  fHub.pushPaint.erase(this);
  fHub.appPaint.erase(this);
}

std::string MiniPush::shortName(ctl::Hub& hub) {
  if (hub.push()) return "Push";
  const ctl::Grid* g = hub.grid();
  return !g ? "" : g->launchpad() ? "Launchpad" : "APC";
}

void MiniPush::setLook(bool bare) {
  fBare = bare;
  sync();
  invalidate();
}

void MiniPush::setOut(float buttons, float alpha) {
  const bool was = fOut > 0;
  fOut = buttons;
  fSee = alpha;
  for (Button* b : {fPanel, fStop, fBack}) b->alpha = buttons;
  if (was != (fOut > 0)) sync();
  invalidate();
}

std::string MiniPush::sceneId(int s) const {
  const song::Song* S = fA->song();
  if (!S || s < 0) return "";
  const auto o = S->ses.order();
  return s < (int)o.size() ? S->ses.scenes[o[s]].id : "";
}

void MiniPush::sync() {
  if (hidden() || (parent() && parent()->hidden())) return;  // it reads everything again when it is shown
  ctl::Push1* p = fHub.push();
  ctl::Grid* g = p ? nullptr : fHub.grid();
  if (!p && !g) return;
  ctl::Model& M = fHub.model();
  const bool lists = p && ((p->listKind() >= 0 && p->listKind() != 2) || p->setsOpen());  // the pads show a list for now
  const bool clips = p ? p->mode() == ctl::Push1::Mode::Session && !lists : g->mode() == ctl::Grid::Mode::Session;
  const ctl::CLive live = clips ? M.live() : ctl::CLive();
  const bool ses = clips && !live.can;  // Live shows its pads as they are lit: tracks against the parts of the song
  if (ses != fSession) { fSession = ses; fDown = {}; fClips.clear(); invalidate(); }
  fPanel->setHidden(fBare || fOut <= 0 || !p);
  fStop->setHidden(fBare || fOut <= 0 || !ses);
  fBack->setHidden(fBare || fOut <= 0 || !ses);

  std::string line;
  if (ses) {
    const auto ts = M.tracks();
    fTracks = (int)ts.size();
    fScenes = M.scenes();
    fT0 = p ? p->firstTrack() : g->firstTrack();
    fS0 = p ? p->firstScene() : g->firstScene();
    fRows = p ? 8 : g->rows();
    std::string all = std::to_string(fT0) + "," + std::to_string(fS0) + "," + std::to_string(fTracks) + "," + std::to_string(fScenes) + "," + std::to_string(M.selectedTrack());
    const song::Song* S = fA->song();
    for (int x = 0; x < 8 && S; ++x) {
      const int t = track(x);
      if (t < 0) break;
      all += "|" + ts[t].name + std::to_string(ts[t].rgb);
      for (int r = 0; r < fRows; ++r) {
        const int s = scene(r);
        if (s < 0) break;
        const song::SlotClip* k = S->ses.slot(ts[t].id, sceneId(s));
        all += k ? "/" + k->name + char('0' + (int)M.slot(t, s)) : "/";
      }
    }
    if (all != fClips) { fClips.swap(all); invalidate(); }
    line = (p ? "" : std::string(g->name()) + " · ") + "Session";
  } else {
    const auto texts = p ? p->padTexts() : std::array<std::string, 64>{};
    const std::set<int> held = p ? p->heldNotes() : g->heldNotes();
    const bool notes = p && p->mode() == ctl::Push1::Mode::Note && !lists;
    for (int r = 0; r < 8; ++r)
      for (int x = 0; x < 9; ++x) {
        const int i = (7 - r) * 8 + x;
        Look k;
        if (x == 8 && p) k.rgb = ctl::pushButtonColor(ctl::p1::RateHi - r, p->button(ctl::p1::RateHi - r)) & 0xffffff;
        else if (p) k.rgb = p->padColor(i);
        else if (const uint8_t v = g->lightAt(x, r); v && v != 255) k.rgb = ctl::p1::rgbOf(v);
        if (x < 8 && p) {
          k.text = texts[i];
          if (notes) if (const int n = p->padPitch(x, 7 - r); n >= 0 && held.count(n)) k.text = pr::noteName(n);
        }
        if (k == fLook[r][x]) continue;
        fLook[r][x] = k;
        invalidate(cell(x, r).makeOutset(1, 1));
      }
    std::string what = live.can ? "Live" + (live.part >= 0 ? " · " + live.parts[(size_t)live.part].name : "") : "Note · " + std::string(kKeys[((M.keyRoot() % 12) + 12) % 12]) + " " + M.scaleName();
    if (live.can) {
    } else if (p) {
      if (lists) what = p->setsOpen() ? "Chord sets" : "Browse";
      else if (p->mode() == ctl::Push1::Mode::Drum) what = "Drums";
      else if (p->mode() == ctl::Push1::Mode::Mixer) what = "Mixer";
      else if (p->mode() == ctl::Push1::Mode::Chord) what = "Chord Match";
    } else if (g->mode() == ctl::Grid::Mode::Drums) what = "Drums";
    line = (p ? "" : std::string(g->name()) + " · ") + what;
    std::string on;
    for (int n : held) on += (on.empty() ? "" : " ") + pr::noteName(n);
    if (!on.empty()) line += "\n" + on;
  }
  if (line != fLine) { fLine.swap(line); invalidate(SkRect::MakeLTRB(0, area().bottom(), bounds().width(), bounds().height())); }
}

SkRect MiniPush::area() const { return SkRect::MakeWH(bounds().width(), bounds().height() - (fBare ? 0 : kFoot)); }

SkRect MiniPush::cell(int x, int r) const {
  const SkRect a = area().makeInset(kPad, kPad);
  // few clips get big fields, as many as the pads have get the pads' size
  const int C = fSession ? std::clamp(fTracks - fT0, 2, 8) : 8, R = fSession ? std::clamp(fScenes - fS0, 2, std::max(2, fRows)) : 8;
  const float top = a.top() + (fSession ? kHead : 0), w = (a.width() - kSide - (C - 1) * kGap) / C, h = (a.bottom() - top - (R - 1) * kGap) / R;
  if (x == 8) return SkRect::MakeXYWH(a.right() - kSide + kGap, top + r * (h + kGap), kSide - kGap, h);
  return SkRect::MakeXYWH(a.left() + x * (w + kGap), top + r * (h + kGap), w, h);
}

MiniPush::Cell MiniPush::cellAt(SkPoint p) const {
  for (int r = 0; r < 8; ++r)
    for (int x = 0; x < 9; ++x) {
      if (fSession && (scene(r) < 0 || (x < 8 && track(x) < 0))) continue;
      if (cell(x, r).contains(p.x(), p.y())) return {x, r};
    }
  return {};
}

void MiniPush::paint(SkCanvas* c, const Ctx& x) {
  if (fSee < 1) c->saveLayerAlphaf(nullptr, fSee);
  c->drawRoundRect(area(), cardCorner(6), cardCorner(6), fillP(grey(0xff08090b)));
  if (fSession) paintSession(c, x); else paintPads(c, x);
  if (!fBare) {
    float right = bounds().width();
    for (Button* b : {fPanel, fStop, fBack}) if (!b->hidden()) right = std::min(right, b->frame().left());
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, area().bottom(), right - 6, bounds().height()));
    const size_t nl = fLine.find('\n');
    const std::string a = fLine.substr(0, nl), b = nl == std::string::npos ? "" : fLine.substr(nl + 1);
    const float y = bounds().height() - 9;
    textAt(c, x, a, 2, y, 11, x.th.mut);
    if (!b.empty()) textAt(c, x, b, 12 + textW(x, a, 11), y, 11, x.th.flat ? x.th.accent : 0xffffd678, false, true);
    c->restore();
  }
  if (fSee < 1) c->restore();
}

// a button beside the pads: round, square in the flat look
static void sideKey(SkCanvas* c, const SkRect& b, float r, SkColor col) {
  const float q = ctlCorner(r);
  c->drawRoundRect(SkRect::MakeLTRB(b.centerX() - r, b.centerY() - r, b.centerX() + r, b.centerY() + r), q, q, fillP(col));
}

void MiniPush::paintPads(SkCanvas* c, const Ctx& x) {
  const float q = markCorner(3);
  for (int r = 0; r < 8; ++r)
    for (int k = 0; k < 9; ++k) {
      const SkRect b = cell(k, r);
      const Look& l = fLook[r][k];
      if (k == 8) { sideKey(c, b, std::min(7.f, b.height() * 0.32f), l.rgb ? solid(l.rgb) : grey(0xff1c1d21)); continue; }
      c->drawRoundRect(b, q, q, fillP(l.rgb ? pad(l.rgb) : grey(0xff1f2025)));
      if (l.text.empty()) continue;
      const float fs = std::clamp(b.height() * 0.36f, 8.f, 13.f), w = textW(x, l.text, fs);
      c->save();
      c->clipRect(b);
      textAt(c, x, l.text, std::max(b.left() + 2, b.centerX() - w / 2), b.centerY() + fs * 0.36f, fs, lum(l.rgb) > 120 ? 0xff101216 : grey(0xffeceef4), false, true);
      c->restore();
    }
}

void MiniPush::paintSession(SkCanvas* c, const Ctx& x) {
  const float q = markCorner(3);
  const song::Song* S = fA->song();
  ctl::Model& M = fHub.model();
  if (!S) return;
  if (!fScenes || !fTracks) {
    const std::string t = liveParts ? "No clips yet: add scenes in the Clips view" : "No clips yet";
    textAt(c, x, t, area().centerX() - textW(x, t, 12) / 2, area().centerY() + 4, 12, x.th.flat ? x.th.lab : 0xff9aa0ae);
    return;
  }
  const auto ts = M.tracks();
  for (int k = 0; k < 8; ++k) {  // the tracks
    const int t = track(k);
    if (t < 0 || t >= (int)ts.size()) break;
    const SkRect b = cell(k, 0);
    c->drawRect(SkRect::MakeXYWH(b.left(), kPad, b.width(), 2), fillP(x.th.trackCol(solid(ts[t].rgb))));
    c->save();
    c->clipRect(SkRect::MakeLTRB(b.left(), 0, b.right(), b.top()));
    textAt(c, x, ts[t].name, b.left() + 2, b.top() - 4, 10, t == M.selectedTrack() ? 0xffffffff : grey(0xffa9aebb), false, true);
    c->restore();
  }
  for (int r = 0; r < fRows; ++r) {
    const int s = scene(r);
    if (s < 0) break;
    const std::string sid = sceneId(s);
    bool playing = false, queued = false;
    for (int k = 0; k < 8; ++k) {
      const int t = track(k);
      if (t < 0 || t >= (int)ts.size()) break;
      const SkRect b = cell(k, r);
      const song::SlotClip* clip = S->ses.slot(ts[t].id, sid);
      if (!clip) { c->drawRoundRect(b, q, q, fillP(x.th.flat ? x.th.panel : 0xff17181c)); continue; }
      const ctl::Slot st = M.slot(t, s);
      const bool pl = st == ctl::Slot::Playing || st == ctl::Slot::Recording, qu = st == ctl::Slot::Queued;
      playing |= pl;
      queued |= qu;
      const uint32_t rgb = M.slotColor(t, s) ? M.slotColor(t, s) : ts[t].rgb;
      const bool hand = fDrag && fDown.x == k && fDown.r == r;
      SkColor ink = !hand && lum(rgb) * (pl ? 1.f : 0.72f) > 125 ? 0xff101216 : 0xffffffff;
      if (x.th.flat) ink = flatClip(c, x.th, b, *clip, solid(rgb), hand, pl);
      else c->drawRoundRect(b, 3, 3, fillP(withAlpha(solid(rgb), hand ? 0.4f : pl ? 1.f : 0.72f)));
      if (pl || qu || hand) c->drawRoundRect(b.makeInset(1, 1), q, q, lineP(hand || qu ? 0xffffffff : solid(kGreenRgb), 2));
      const float fs = std::clamp(b.height() * 0.3f, 8.f, 11.f);
      c->save();
      c->clipRect(b.makeInset(3, 0));
      float at = b.left() + 5;
      const float y = b.top() + std::min(b.height() * 0.5f + fs * 0.36f, fs + 5);
      if (pl) { triangle(c, at, y - fs * 0.36f, fs * 0.4f, ink); at += fs * 0.64f + 4; }
      textAt(c, x, clip->name.empty() ? "Clip" : clip->name, at, y, fs, ink, false, true);
      c->restore();
    }
    const SkRect b = cell(8, r);  // the whole scene
    const float R = std::min({9.f, b.width() / 2, b.height() * 0.45f});
    sideKey(c, b, R, playing ? solid(kGreenRgb) : queued ? 0xffffffff : x.th.flat ? x.th.strip : 0xff24262c);
    triangle(c, b.centerX() - R * 0.3f, b.centerY(), R * 0.45f, playing || queued ? 0xff0b0c10 : grey(0xffa9aebb));
  }
}

void MiniPush::press(Cell c, bool down) {
  if (ctl::Push1* p = fHub.push()) {
    if (c.x == 8) p->mirrorButton(ctl::p1::RateHi - c.r, down);
    else p->mirrorPad((7 - c.r) * 8 + c.x, down);
  } else if (ctl::Grid* g = fHub.grid()) {
    g->click(c.x, c.r, down);
  }
}

bool MiniPush::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0 || fDown.x >= 0) return true;  // nothing under the window gets the press
    fDown = cellAt(p);
    fAt = p;
    fDrag = false;
    if (fDown.x >= 0 && !fSession) press(fDown, true);
    return true;
  }
  if (fDown.x < 0) return false;
  const int t = fDown.x < 8 ? track(fDown.x) : -1, s = scene(fDown.r);
  const SkPoint w = {winRect().left() + p.x(), winRect().top() + p.y()};
  ctl::Model& M = fHub.model();
  const bool clip = fSession && t >= 0 && s >= 0 && M.slot(t, s) != ctl::Slot::Empty;
  if (e.kind == PointerEvent::Move) {
    if (!clip) return true;
    if (!fDrag && std::hypot(p.x() - fAt.x(), p.y() - fAt.y()) > 5) { fDrag = true; invalidate(); }
    if (fDrag) fA->carrySlot(t, sceneId(s), w);
    return true;
  }
  if (e.kind != PointerEvent::Up) return true;
  const Cell c = fDown;
  const bool drag = fDrag;
  fDown = {};
  fDrag = false;
  if (!fSession) { press(c, false); return true; }
  if (drag) {
    invalidate();
    if (!fA->dropSlot(w) && !bounds().contains(p.x(), p.y()) && fA->mode() == ArrangeScreen::Mode::Clips && window())
      window()->notify("Open the arrangement to drop a clip into the song.", 0);
    return true;
  }
  if (s < 0) return true;
  if (c.x == 8) M.launchScene(s);
  else if (t >= 0) {
    if (t != M.selectedTrack()) M.selectTrack(t);
    if (clip) M.launch(t, s); else M.stopTrack(t);
  }
  fHub.appChangedSoon();
  return true;
}

}  // namespace fn::ui
