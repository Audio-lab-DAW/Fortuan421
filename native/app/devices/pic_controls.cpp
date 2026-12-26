#include "devices/pic_controls.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "core/ui/widgets.h"
#include "devices/choice_strip.h"
#include "devices/panel.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using ui::flatPage;
using ui::cornered;
using ui::flatCorner;
using ui::Ctx;
using ui::mix;
using ui::withAlpha;

namespace {
constexpr float kChipH = 26, kRowH = 24, kFoot = 16, kTwinW = 58;  // the twin button's corner stays free
constexpr int kRows = 4;

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
SkPaint lineOf(SkColor c, float w) {
  SkPaint p = fillOf(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  return p;
}

struct Anchor { std::string key; SkPoint p; };

// where on the picture (pictures.cpp) each control of an effect shows; empty = no places yet
std::vector<Anchor> anchorsOf(const DeviceDef& d, const DeviceState& s, SkSize size) {
  const SkRect b = SkRect::MakeSize(size).makeInset(10, 10);
  auto n = [&](const char* k) { const ParamDef* q = d.param(k); return q ? (float)q->toNorm(s.get(d, k)) : 0.5f; };
  auto v = [&](const char* k) { return (float)s.get(d, k); };
  auto at = [&](float x, float y) { return SkPoint{b.left() + b.width() * std::clamp(x, 0.f, 1.f), b.bottom() - b.height() * std::clamp(y, 0.f, 1.f)}; };
  auto hz = [&](const char* k) { return std::log(std::max(20.f, v(k)) / 20) / std::log(1000.f); };
  const std::string& t = d.type;
  if (t == "comp" || t == "deess") {
    const char *th = t == "comp" ? "threshold" : "thr";
    const float x = std::clamp((v(th) + 60) / 60, 0.f, 1.f), end = x + (1 - x) / std::max(1.f, v("ratio"));
    if (t == "comp") return {{"threshold", at(x, x)}, {"ratio", at(1, end)}, {"makeup", at(0.75f, 0.95f)}, {"attack", at(0.05f, 0.1f)}, {"release", at(0.95f, 0.1f)}};
    return {{"thr", at(x, x)}, {"ratio", at(1, end)}, {"freq", at(0.05f, 0.1f)}, {"range", at(0.95f, 0.1f)}};
  }
  if (t == "side") return {{"depth", at(0.5f, 0.9f - 0.8f * n("depth"))}, {"shape", at(0.5f + (0.15f + 0.7f * n("shape")) / 4, 0.55f)}, {"punch", at(0.05f, 0.9f)}};
  if (t == "trans") return {{"attack", at(0.1f, 0.2f)}, {"sustain", at(0.6f, 0.6f)}, {"speed", at(0.95f, 0.1f)}, {"out", at(1, 0.85f)}};
  if (t == "delay") {
    const float gap = 0.06f + n("time") * 0.22f, h = 0.92f * (0.35f + n("mix") * 0.6f);
    return {{"time", at(0.04f + gap, 0.1f)}, {"mix", at(0.04f + gap, h)}, {"feedback", at(0.04f + 2 * gap, h * (0.25f + n("feedback") * 0.72f))}, {"highcut", at(0.95f, 0)}, {"lowcut", at(0.5f, 0)}};
  }
  if (t == "reverb" || t == "conv") {
    const float x0 = 0.04f + n(t == "conv" ? "pdel" : "predelay") * 0.2f, dec = n("decay");
    return {{t == "conv" ? "pdel" : "predelay", at(x0, 0.1f)}, {"mix", at(x0 + 0.1f, 0.45f + 0.5f * n("mix"))}, {"decay", at(x0 + 0.2f + 0.45f * dec, 0.35f)}, {"damp", at(0.95f, 0.1f)}, {"lowcut", at(0.35f, 0)}};
  }
  if (t == "blur") return {{"size", at(0.2f, 0.65f)}, {"blur", at(0.75f, 0.65f)}, {"hold", at(0.2f, 0.25f)}, {"mix", at(0.8f, 0.2f)}};
  if (t == "filter") return {{"freq", at(hz("freq"), 0.45f)}, {"q", at(hz("freq"), 0.7f)}};
  if (t == "reson") return {{"depth", at(0.5f, 0.6f)}, {"sharp", at(0.7f, 0.35f)}, {"lo", at(0.05f, 0.1f)}, {"hi", at(0.95f, 0.1f)}};
  if (t == "drive") return {{"drive", at(0.7f, 0.85f)}, {"bias", at(0.5f, 0.45f)}, {"tone", at(0.95f, 0.1f)}, {"mix", at(0.05f, 0.1f)}};
  if (t == "pshift") return {{"pitch", at(0.5f, 0.45f + (n("pitch") - 0.5f) * 0.5f)}, {"fine", at(0.9f, 0.6f)}, {"formant", at(0.2f + 0.6f * n("formant"), 0.2f)}};
  if (t == "pcorr") return {{"amount", at(0.5f, 0.5f)}, {"speed", at(0.1f, 0.55f)}, {"tune", at(0.9f, 0.3f)}};
  if (t == "phaser" || t == "chorus") {
    const float c = 0.25f / (1 + 5 * n("rate")), dep = n("depth");
    std::vector<Anchor> a{{"depth", at(c, 0.5f + 0.42f * dep)}, {"rate", at(std::min(0.9f, 5 * c), 0.5f)}, {"fb", at(0.1f, 0.05f)}, {"mix", at(0.95f, 0.05f)}};
    return a;
  }
  if (t == "fshift") return {{"shift", at(0.4f, 0.75f)}, {"fb", at(0.1f, 0.05f)}, {"mix", at(0.95f, 0.05f)}};
  for (auto* k : {"saw", "square", "pad", "strings", "pluck", "keys", "sub", "bass", "reese"}) {
    if (t != k) continue;  // the wave on top, the envelope under it
    const float A = n("a"), D = n("d"), S = d.param("s") ? v("s") : 0.6f, R = n("r"), tot = A + D + 0.5f + R, e = 0.34f;
    std::vector<Anchor> a{{"cutoff", at(0.7f, 0.85f)}, {"res", at(0.3f, 0.6f)}, {"a", at(A / tot, e)}, {"d", at((A + D) / tot, S * e)}, {"s", at((A + D + 0.3f) / tot, S * e)}, {"r", at(0.95f, 0.02f)}};
    return a;
  }
  return {};
}

// the picture's own grab points, where it has them: chips stand beside them, not on them
template <class Pic>
void handlesOf(const Pic& pic, std::vector<Anchor>& keys, std::vector<SkPoint>& clear) {
  if constexpr (requires { pic.handles(); }) {
    for (const auto& h : pic.handles()) {
      if (h.reach > 40) continue;  // (a whole field)
      clear.push_back({h.x, h.y});
      for (const auto& k : h.keys) keys.push_back({k, {h.x, h.y}});
    }
  }
}

bool isNear(const SkRect& a, const SkRect& b, float m) {
  return a.left() < b.right() + m && b.left() < a.right() + m && a.top() < b.bottom() + m && b.top() < a.bottom() + m;
}
}  // namespace

PicControls::PicControls(DevicePanel* p) : fP(p) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
  YGNodeStyleSetWidthPercent(node(), 100);
  YGNodeStyleSetHeightPercent(node(), 100);
  fFade.jump(0);
}

bool PicControls::ready(const DevicePanel& p) {
  if (p.def().type == "eq") return true;
  std::vector<Anchor> a;
  std::vector<SkPoint> clear;
  if (p.picture()) handlesOf(*p.picture(), a, clear);
  if (a.empty()) a = anchorsOf(p.def(), p.state(), {196, 202});
  for (auto& k : a) if (p.dial(k.key) || p.slider(k.key)) return true;
  return false;
}

void PicControls::setMode(bool onPicture) {
  onPicture = onPicture && ready(*fP);
  if (fBuilt && onPicture == fOnPic) return;
  fOnPic = onPicture;
  fOpen = false;
  fFade.jump(0);
  fPage = 0;
  fMade.clear();
  build();
}

std::vector<std::string> PicControls::onPictureKeys() const {
  std::vector<std::string> out;
  if (!fOnPic) return out;
  auto add = [&](const std::string& k) { if ((fP->dial(k) || fP->slider(k)) && std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k); };
  if (fP->def().type == "eq") {
    for (auto* k : {"band.f", "band.g", "band.q"}) add(k);
    return out;
  }
  std::vector<Anchor> a;
  std::vector<SkPoint> clear;
  handlesOf(*fP->picture(), a, clear);
  if (a.empty()) a = anchorsOf(fP->def(), fP->state(), {196, 202});
  for (auto& k : a) { if (out.size() >= 8) break; add(k.key); }
  return out;
}

void PicControls::build() {
  const auto pic = onPictureKeys();
  std::string made = fOnPic ? "p" : "h";
  for (auto& k : pic) made += "," + k;
  for (auto& [k, d] : fP->fDials) if (!fP->parted(d)) made += ";" + k;
  for (auto& [k, sl] : fP->fSliders) if (!fP->parted(sl)) made += ";" + k;
  if (fBuilt && made == fMade) return;
  fMade = made;
  fBuilt = true;
  fChips.clear();
  fHot = fHeld = -1;
  auto add = [&](const std::string& what, const std::string& label, bool docked) {
    Chip c;
    c.what = what;
    c.label = label;
    c.docked = docked;
    fChips.push_back(std::move(c));
  };
  auto name = [&](const std::string& k) {
    if (k.rfind("band.", 0) == 0) return eqBandParam(k).label;
    const ParamDef* q = fP->def().param(k);
    return q ? q->label : k;
  };
  for (auto& k : pic) add(k, name(k), false);
  if (fP->presetCount()) for (auto* k : {"prev", "preset", "next"}) add(k, "", false);
  if (fOnPic) add("more", "More", false);
  for (auto& [k, d] : fP->fDials)
    if (std::find(pic.begin(), pic.end(), k) == pic.end() && !fP->parted(d)) add(k, name(k), true);
  // a parameter the layout shows as a one-line slider, and a choice it shows side by side, are controls like the others
  for (auto& [k, sl] : fP->fSliders)
    if (std::find(pic.begin(), pic.end(), k) == pic.end() && !fP->parted(sl)) add(k, name(k), true);
  for (auto& [k, b] : fP->fChoices) if (!fP->parted(b)) add("c:" + k, fP->def().choice(k)->label, true);
  for (auto& [k, st] : fP->fStrips) if (!fP->parted(st)) add("c:" + k, fP->def().choice(k)->label, true);
  if (fP->fKeyBtn) add("key", "Sidechain", true);
  if (fP->fCorner) {
    if (fP->fCorner->mix()) add("omx", "Mix", true);
    add("og", "Gain", true);
  }
  add("page", "", true);
  for (auto& c : fChips) read(c);
  fLine = line();
  fSize = {-1, -1};
  invalidate();
}

void PicControls::read(Chip& c) {
  c.lit = false;
  c.at = -1;
  if (const ui::Dial* d = fP->dial(c.what)) {
    c.at = d->shown();
    c.value = d->format ? d->format(c.at) : "";
    c.lit = d->held();
  } else if (const ui::Slider* sl = fP->slider(c.what)) {
    c.at = sl->value();
    c.value = sl->format ? sl->format(c.at) : "";
    c.lit = fHeld >= 0 && fChips[(size_t)fHeld].what == c.what;
  } else if (const CornerValue* g = corner(c.what)) {
    c.at = g->value();
    c.value = g->def().format(g->real());
  } else if (c.what == "preset") {
    c.value = fP->presetText();
  } else if (c.what == "key") {
    const DeviceState& s = fP->state();
    c.value = s.keySrc.empty() ? "Off" : fP->fHost->sidechainName(s);
    c.lit = fP->keyed();
  } else if (c.what == "page") {
    c.value = std::to_string(fPage + 1) + " / " + std::to_string(fPages);
  } else if (c.what.rfind("c:", 0) == 0) {
    const std::string k = c.what.substr(2);
    const ChoiceDef* ch = fP->def().choice(k);
    const auto it = fP->state().s.find(k);
    const std::string v = it == fP->state().s.end() ? "" : it->second;
    if (ch->check) {
      c.lit = v == "1" || v == "true";
      c.value = c.lit ? "On" : "Off";
    } else if (fP->castChoice(k)) {
      c.value = fP->castName(k);
      if (c.value.empty()) c.value = "Table";
    } else {
      c.value = v;
      for (auto& [o, l] : ch->opts) if (o == v) c.value = l;
      if (const std::string says = fP->choiceSays(ch); !says.empty()) c.value = says;
    }
  }
}

CornerValue* PicControls::corner(const std::string& k) const { return !fP->fCorner ? nullptr : k == "og" ? fP->fCorner->gain() : k == "omx" ? fP->fCorner->mix() : nullptr; }

float PicControls::shape(Text& t, const std::string& s, SkColor col, float size, bool bold) {
  if (!t.p || t.s != s || t.col != col) {
    t.s = s;
    t.col = col;
    t.p = window()->text().paragraph(s, size, col, 2000, bold);
    t.w = t.p->getMaxIntrinsicWidth();
  }
  return t.w;
}

std::string PicControls::line() {
  if (fOnPic || !window()) return {};
  const float room = bounds().width() - 20 - (fP->wantsLive() ? 14 : 0);
  if (room < 40) return {};
  std::string out;
  float w = 0;
  int rows = 1, n = 0;
  for (auto& [k, d] : fP->fDials) {
    if (fP->parted(d)) continue;
    if (n++ >= 8) break;
    const ParamDef* q = k.rfind("band.", 0) == 0 ? &eqBandParam(k) : fP->def().param(k);
    if (!q) continue;
    const std::string one = q->label + " " + (d->format ? d->format(d->shown()) : "");
    Text t;
    const float iw = shape(t, one, SK_ColorWHITE, 9.5f) + 10;
    if (w > 0 && w + iw > room + 10) {
      if (++rows > 2) break;
      out += "\n";
      w = 0;
    } else if (w > 0) out += "    ";
    out += one;
    w += iw;
  }
  return out;
}

SkRect PicControls::lineRect() const {
  const float h = fLine.find('\n') == std::string::npos ? 17 : 29;
  return SkRect::MakeLTRB(6, bounds().height() - h - 5, bounds().width() - (fP->wantsLive() ? 20 : 6), bounds().height() - 5);
}

void PicControls::place() {
  if (!window() || bounds().width() < 40) return;
  const SkSize size{bounds().width(), bounds().height()};
  if (size != fSize) { fSize = size; fLine = line(); fPillAt = {0, -1}; }  // (it stays where it is while a value moves)
  const float W = size.width(), H = size.height(), right = W - (fP->wantsLive() ? 20 : 6);
  std::vector<SkRect> used{SkRect::MakeLTRB(W - kTwinW, 0, W, 34)};
  // the picture's own grab points stay free where there is room
  std::vector<Anchor> a;
  std::vector<SkPoint> clear;
  if (fP->def().type == "eq") {
    const SkRect in = eqmap::inner(bounds());
    const auto& B = fP->state().bands;
    for (auto& q : B) clear.push_back({eqmap::x(in, q.f), eqmap::y(in, q.g, EqGraph::half(fP->state()))});
    if (fP->band() >= 0 && fP->band() < (int)B.size()) for (auto* k : {"band.f", "band.g", "band.q"}) a.push_back({k, clear[fP->band()]});
  } else {
    handlesOf(*fP->picture(), a, clear);
    if (a.empty()) a = anchorsOf(fP->def(), fP->state(), size);
  }
  auto covers = [&](const SkRect& r) {
    int n = 0;
    for (SkPoint o : clear) n += isNear(r, SkRect::MakeXYWH(o.x() - 7, o.y() - 7, 14, 14), 1);
    return n;
  };
  const SkColor ink = SK_ColorWHITE;
  // the preset pill, top left; "More" beside it
  const float more = fOnPic ? 44 : 0, pill = std::min(fP->def().type == "eq" ? 46.f : 150.f, W - kTwinW - 8 - 34 - more);  // (the EQ writes its band beside it)
  const float bar = (fP->presetCount() ? 32 + pill : 0) + more;
  float x = 6, y = 6;
  if (int least = fPillAt.y() < 0 ? covers(SkRect::MakeXYWH(x, y, bar, 22)) : 0) {  // the first place that covers none, else the fewest
    for (float ty : {6.f, H - 28})
      for (float tx = 6; tx + bar <= (ty < 34 ? W - kTwinW : right); tx += 8)
        if (const int n = covers(SkRect::MakeXYWH(tx, ty, bar, 22)); n < least && (ty < 34 || fOnPic)) { least = n; x = tx; y = ty; }
  }
  if (fPillAt.y() >= 0) { x = fPillAt.x(); y = fPillAt.y(); }
  fPillAt = {x, y};
  int docked = 0;
  for (auto& c : fChips) {
    const float w = c.what == "prev" || c.what == "next" ? 16 : c.what == "preset" ? pill : c.what == "more" ? 40 : 0;
    if (w > 0) {
      if (c.what == "more") x += 4;
      c.r = SkRect::MakeXYWH(x, y, w, 22);
      x += w;
      used.push_back(c.r);
    }
    docked += c.docked && c.what != "page";
  }
  // the dock (Hover reveal) or the drawer (More), at the bottom
  const float dw = right - 6;
  const int cols = std::max(2, (int)((dw - 8) / 92)), rows = (docked + cols - 1) / cols, per = kRows * cols;
  fPages = std::max(1, (docked + per - 1) / per);
  fPage = std::min(fPage, fPages - 1);
  const float dh = std::min(rows, kRows) * kRowH + 8 + (fPages > 1 ? kFoot : 0);
  fDock = docked ? SkRect::MakeXYWH(6, H - 6 - dh, dw, dh) : SkRect::MakeEmpty();
  int i = 0;
  for (auto& c : fChips) {
    if (!c.docked) continue;
    if (c.what == "page") {
      c.r = fPages > 1 ? SkRect::MakeXYWH(fDock.left() + 4, fDock.bottom() - 4 - kFoot, dw - 8, kFoot) : SkRect::MakeEmpty();
      read(c);
      continue;
    }
    const int k = i++ - fPage * per;
    c.r = k < 0 || k >= per ? SkRect::MakeEmpty()
                            : SkRect::MakeXYWH(fDock.left() + 4 + (k % cols) * (dw - 8) / cols, fDock.top() + 4 + (k / cols) * kRowH, (dw - 8) / cols, kRowH);
  }
  if (!fOnPic) return;
  // the chips beside what they change: right, left, above or below it, then a step further out, whichever is clear
  for (auto& c : fChips) {
    if (c.docked) continue;
    const auto k = std::find_if(a.begin(), a.end(), [&](const Anchor& q) { return q.key == c.what; });
    if (k == a.end()) continue;
    if (fHeld >= 0 && &fChips[fHeld] == &c) { used.push_back(c.r); continue; }  // the one in the hand stays
    const float w = std::clamp(30 + std::ceil(std::max(shape(c.tl, c.label, withAlpha(ink, 0.6f), 8.5f), shape(c.tv, c.value, ink, 9.5f, true)) / 6) * 6, 44.f, 86.f), h = kChipH, g = 9;
    const SkPoint q = k->p;
    std::vector<SkPoint> tries{{q.x() + g, q.y() - h / 2}, {q.x() - g - w, q.y() - h / 2}, {q.x() - w / 2, q.y() - g - h}, {q.x() - w / 2, q.y() + g}};
    for (float dy : {-h - 4, h + 4, -2 * h - 8, 2 * h + 8, -3 * h - 12, 3 * h + 12})
      for (float dx : {g, -g - w}) tries.push_back({q.x() + dx, q.y() - h / 2 + dy});
    SkRect best = SkRect::MakeEmpty();
    float least = 1e9f;
    for (SkPoint t : tries) {
      const SkRect r = SkRect::MakeXYWH(std::round(std::clamp(t.x(), 4.f, std::max(4.f, right + 2 - w))), std::round(std::clamp(t.y(), 4.f, H - h - 4)), w, h);
      float bad = 0;
      for (SkPoint o : clear) if (isNear(r, SkRect::MakeXYWH(o.x() - 7, o.y() - 7, 14, 14), 1)) bad += 10;
      for (auto& u : used) if (isNear(r, u, 2)) bad += 20;
      if (bad < least) { least = bad; best = r; }
      if (bad == 0) break;
    }
    if (least >= 10)  // grab points close together (Black Hole, Rosetta): over no other control and no grab point, the closest such place in the whole picture
      for (float y = 4; y <= H - h - 4; y += 6)
        for (float x = 4; x <= right + 2 - w; x += 6) {
          const SkRect r = SkRect::MakeXYWH(x, y, w, h);
          if (std::any_of(used.begin(), used.end(), [&](const SkRect& u) { return isNear(r, u, 2); })) continue;
          float bad = SkPoint::Distance(q, {std::clamp(q.x(), r.left(), r.right()), std::clamp(q.y(), r.top(), r.bottom())}) * .02f;
          for (SkPoint o : clear) if (isNear(r, SkRect::MakeXYWH(o.x() - 7, o.y() - 7, 14, 14), 1)) bad += 3;
          if (bad < least) { least = bad; best = r; }
        }
    c.r = best;
    used.push_back(best);
  }
}

std::vector<PicControls::Spot> PicControls::spots() {
  if (fSize.width() != bounds().width() || fSize.height() != bounds().height()) place();
  std::vector<Spot> out;
  const bool top = fOnPic || fOpen;
  for (auto& c : fChips)
    if (!c.r.isEmpty() && (c.docked ? fOpen : top)) out.push_back({c.what, c.r});
  return out;
}

int PicControls::hit(SkPoint p) const {
  if (fOpen && fDock.contains(p.x(), p.y())) {
    for (int i = 0; i < (int)fChips.size(); ++i) if (fChips[i].docked && fChips[i].r.contains(p.x(), p.y())) return i;
    return -1;
  }
  if (fOnPic || fOpen)
    for (int i = (int)fChips.size(); i-- > 0;) if (!fChips[i].docked && fChips[i].r.contains(p.x(), p.y())) return i;
  return -1;
}

bool PicControls::hitSelf(SkPoint p) const { return (fOpen && fDock.contains(p.x(), p.y())) || hit(p) >= 0; }

Cursor PicControls::cursorAt(SkPoint p, uint32_t) const {
  const int i = fHeld >= 0 ? fHeld : hit(p);
  return i >= 0 && fChips[i].at >= 0 ? Cursor::SizeV : Cursor::None;
}

void PicControls::hoverChanged() {
  if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); }
}

void PicControls::show(bool on) {
  if (on == fOpen) return;
  fOpen = on;
  fTurn = true;
  animate();
  invalidate();
}

bool PicControls::tick(double now) {
  if (fTurn) {
    fTurn = false;
    fFade.start(fFade.to == (fOpen ? 1.f : 0.f) ? 1 - fFade.to : fFade.at(now), fOpen ? 1 : 0, now, 0.15);
  }
  invalidate();
  return fFade.running(now);
}

void PicControls::setInside(bool in) {
  if (in == fInside) return;
  fInside = in;
  fCloseAt = -1;
  if (in) {
    fLeft = false;
    if (!fOnPic) show(true);
  } else if (fOpen) {
    fLeft = true;
    wakeAt(now());
  }
}

void PicControls::wake(double now) {
  if (!fLeft || fInside) return;
  if (fCloseAt < 0) { fCloseAt = now + 0.25; wakeAt(fCloseAt); return; }
  if (now < fCloseAt) { wakeAt(fCloseAt); return; }
  // one of its own menus is open under the mouse: it stays
  const View *h = window()->hovered(), *mine = this;
  while (h && h->parent()) h = h->parent();
  while (mine->parent()) mine = mine->parent();
  if (fHeld >= 0 || (h && h != mine)) { fCloseAt = now + 0.3; wakeAt(fCloseAt); return; }
  fLeft = false;
  show(false);
}

void PicControls::changed() {
  if (hidden() || !fBuilt) return;
  build();
  if (fSize.width() < 0) return;  // placed when it is painted
  bool moved = false;
  for (auto& c : fChips) {
    const std::string v = c.value;
    const float at = c.at;
    const bool lit = c.lit;
    read(c);
    if (v == c.value && at == c.at && lit == c.lit) continue;
    if (!c.docked) moved = true;
    if (c.docked ? fOpen : fOnPic || fOpen) invalidate(c.r.makeOutset(3, 3));
  }
  if (fOnPic) {  // the places follow what they change; a band dragged in the picture has no chip that changed first
    if (moved || fP->def().type == "eq") { place(); invalidate(); }
    return;
  }
  std::string l = line();
  if (l != fLine) {
    const SkRect was = lineRect();
    fLine = std::move(l);
    SkRect r = lineRect();
    r.join(was);
    if (!fOpen) invalidate(r);
  }
}

void PicControls::run(Chip& c, SkPoint win) {
  if (c.what == "prev") return fP->stepPreset(-1);
  if (c.what == "next") return fP->stepPreset(1);
  if (c.what == "more") return show(!fOpen);
  if (c.what == "preset") return fP->openPresets(SkRect::MakeXYWH(win.x(), win.y(), 1, 1));
  if (c.what == "key") { fP->sidechainMenu(&win); return; }
  if (c.what.rfind("c:", 0) != 0) return;
  const ChoiceDef* ch = fP->def().choice(c.what.substr(2));
  DevicePanel* p = fP;
  auto set = [p, ch](const std::string& v) {
    p->fS.s[ch->k] = v;
    p->sync();
    p->emit("c:" + ch->k);
  };
  if (ch->check) { set(c.lit ? "0" : "1"); return; }
  if (p->castChoice(ch->k)) { p->castMenu(ch, win); return; }
  if (p->ownList(ch->k)) { p->choiceMenu(ch, win); return; }
  std::vector<ui::MenuItem> items;
  for (auto& [v, l] : ch->opts) {
    ui::MenuItem m{l, [set, v = v] { set(v); }};
    m.check = true;
    m.checked = p->fS.s[ch->k] == v;
    items.push_back(std::move(m));
  }
  openMenu(*window(), std::move(items), win);
}

bool PicControls::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move && fHeld < 0) {
    const int i = hit(p);
    if (i != fHot) {
      for (int k : {i, fHot}) if (k >= 0) invalidate(fChips[k].r.makeOutset(3, 3));
      fHot = i;
    }
    return hitSelf(p);
  }
  if (e.kind == PointerEvent::Down) {
    const int i = hit(p);
    if (i < 0) return hitSelf(p) && e.button == 0;  // between the controls: nothing under it moves
    ui::Dial* d = fP->dial(fChips[i].what);
    ui::Slider* sl = d ? nullptr : fP->slider(fChips[i].what);
    if (e.button == 1) {
      if (d && d->onMenu) { d->onMenu({e.x, e.y}); return true; }
      if (sl && sl->onMenu) { sl->onMenu({e.x, e.y}); return true; }
      if (i >= 0 && corner(fChips[i].what) && fP->fHost && fP->fHost->openCorner) { const SkRect w = winRect(); fP->fHost->openCorner(*fP, fChips[i].r.makeOffset(w.left(), w.top())); return true; }
      return false;
    }
    fHeld = i;
    if (d) d->pointer(e, p);
    else if (sl) {  // a slider's chip is turned like a dial's: up and down
      if (sl->onPress) sl->onPress();
      if (e.clicks >= 2) sl->setValue(sl->defaultValue, true);
      fHeldFrom = p.y();
      fHeldV = sl->value();
    } else if (CornerValue* g = corner(fChips[i].what)) {
      if (e.clicks >= 2) g->setValue(g->defaultValue, true);
      fHeldFrom = p.y();
      fHeldV = g->value();
    }
    if (View::alive(this)) changed();
    return true;
  }
  if (fHeld < 0) return false;
  const std::string what = fChips[fHeld].what;
  ui::Dial* d = fP->dial(what);
  ui::Slider* sl = d ? nullptr : fP->slider(what);
  if (e.kind == PointerEvent::Move) {
    if (d) d->pointer(e, p);
    else if (sl) sl->setValue(std::clamp(fHeldV + (fHeldFrom - p.y()) / 150 * ((e.mods & kShift) ? 0.1f : 1.f), 0.f, 1.f), true);
    else if (CornerValue* g = corner(what)) {
      const float want = fHeldV + (fHeldFrom - p.y()) / 150 * ((e.mods & kShift) ? 0.1f : 1.f);
      g->setValue(std::clamp(what == "og" && std::fabs(want - 0.5f) < 0.006f ? 0.5f : want, 0.f, 1.f), true);
    }
    if (View::alive(this)) changed();
    return true;
  }
  if (e.kind != PointerEvent::Up) return true;
  const int i = fHeld;
  fHeld = -1;
  if (d) d->pointer(e, p);
  else if (sl) { if (sl->onLetGo) sl->onLetGo(); if (sl->onDone) sl->onDone(); }
  else if (!corner(what) && fChips[i].r.contains(p.x(), p.y())) {
    if (what == "page") {
      fPage = (fPage + (p.x() < fChips[i].r.centerX() ? fPages - 1 : 1)) % fPages;
      place();
      invalidate();
    } else {
      const SkRect w = winRect();
      run(fChips[i], {w.left() + fChips[i].r.left(), w.top() + fChips[i].r.bottom() + 2});
    }
  }
  if (View::alive(this)) { changed(); if (fOnPic) { place(); invalidate(); } }
  return true;
}

bool PicControls::scroll(const ScrollEvent& e, SkPoint p) {
  const int i = hit(p);
  if (i < 0) return hitSelf(p);
  const std::string what = fChips[i].what;
  if (ui::Dial* d = fP->dial(what)) d->scroll(e, p);
  else if (ui::Slider* sl = fP->slider(what)) sl->setValue(std::clamp(sl->value() + (e.precise ? e.dy * 0.002f : (e.dy > 0 ? 0.02f : -0.02f)), 0.f, 1.f), true);  // as a dial
  else if (CornerValue* g = corner(what)) return g->scroll(e, p);
  else if (what == "page" || what == "preset") {
    fAcc += e.dy;
    const float step = e.precise ? 30.f : 1.f;
    if (std::fabs(fAcc) < step) return true;
    const int by = fAcc > 0 ? -1 : 1;
    fAcc = 0;
    if (what == "preset") fP->stepPreset(by);
    else { fPage = std::clamp(fPage + by, 0, fPages - 1); place(); invalidate(); }
  } else return false;
  if (View::alive(this)) changed();
  return true;
}

void PicControls::paintChip(SkCanvas* c, const Ctx& x, Chip& k, bool hot) {
  if (k.r.isEmpty()) return;
  const SkColor ink = SK_ColorWHITE, mut = withAlpha(ink, 0.6f);
  const SkRect r = k.r;
  auto say = [&](Text& t, float left, float top, float room) {
    if (!t.p || room < 4) return;
    c->save();
    c->clipRect(SkRect::MakeXYWH(left, top - 1, room, t.p->getHeight() + 2));
    t.p->paint(c, left, top);
    c->restore();
  };
  if (k.what == "prev" || k.what == "next" || k.what == "preset" || k.what == "more" || k.what == "page") {
    if (hot || (k.what == "more" && fOpen)) c->drawRRect(cornered(r.makeInset(1, 1), 4), fillOf(withAlpha(ink, 0.12f)));
    if (k.what == "prev" || k.what == "next") {
      const float s = k.what == "prev" ? -1 : 1, cx = r.centerX(), cy = r.centerY();
      c->drawLine(cx - s * 2, cy - 3.5f, cx + s * 2, cy, lineOf(mut, 1.4f));
      c->drawLine(cx + s * 2, cy, cx - s * 2, cy + 3.5f, lineOf(mut, 1.4f));
      return;
    }
    const float w = shape(k.tv, k.what == "more" ? k.label : k.what == "page" ? "\xE2\x80\xB9   " + k.value + "   \xE2\x80\xBA" : k.value, ink, k.what == "page" ? 9.5f : 10.5f);
    say(k.tv, r.left() + std::max(3.f, (r.width() - w) / 2), r.centerY() - k.tv.p->getHeight() / 2, r.width() - 4);
    return;
  }
  if (!k.docked) {
    const float round = x.th.flat ? flatCorner(5) : r.height() / 2;
    c->drawRRect(SkRRect::MakeRectXY(r, round, round), fillOf(x.th.flat ? withAlpha(x.th.panel, 0.92f) : flatPage(0xd8121318)));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), round, round), lineOf(withAlpha(hot ? fP->def().color : ink, hot ? 0.8f : 0.16f), 1));
  } else if (hot) {
    c->drawRRect(cornered(r.makeInset(1, 1), 5), fillOf(withAlpha(ink, 0.08f)));
  }
  float left = r.left() + 6;
  if (k.at >= 0) {  // a small dial, as the big one shows it
    const ui::Dial* d = fP->dial(k.what);
    const SkPoint m{r.left() + 13, r.centerY()};
    const float R = 7.5f;
    const SkRect o = SkRect::MakeLTRB(m.x() - R, m.y() - R, m.x() + R, m.y() + R);
    c->drawArc(o, 135, 270, false, lineOf(withAlpha(ink, 0.18f), 2));
    const ui::Slider* sl = d ? nullptr : fP->slider(k.what);
    const bool two = k.what == "og" || (d && d->bipolar) || (sl && sl->bipolar);
    const float a0 = two ? 270 : 135, a1 = 135 + 270 * k.at, an = a1 * 3.14159265f / 180;
    if (std::fabs(a1 - a0) > 1) c->drawArc(o, std::min(a0, a1), std::fabs(a1 - a0), false, lineOf(fP->def().color, 2));
    c->drawLine(m.x() + std::cos(an) * 1.5f, m.y() + std::sin(an) * 1.5f, m.x() + std::cos(an) * 4.5f, m.y() + std::sin(an) * 4.5f, lineOf(ink, 1.4f));
    if (d && d->look().mod) {
      const auto& l = d->look();
      const float lo = std::clamp(k.at + l.lo, 0.f, 1.f), hi = std::clamp(k.at + l.hi, 0.f, 1.f);
      c->drawArc(o.makeOutset(2.4f, 2.4f), 135 + 270 * lo, std::max(4.f, 270 * (hi - lo)), false, lineOf(l.color ? l.color : x.th.accent, 1.3f));
    }
    if (d && d->look().lane) c->drawCircle(m.x() + 7, m.y() - 7, 2, d->look().on ? fillOf(0xffff6b5e) : lineOf(mut, 1));
    left = r.left() + 25;
  } else if (k.lit) {
    c->drawRRect(cornered(SkRect::MakeXYWH(r.left() + 1, r.top() + 4, 2.5f, r.height() - 8), 1), fillOf(fP->def().color));
  }
  shape(k.tl, k.label, mut, 8.5f);
  shape(k.tv, k.value, ink, 9.5f, true);
  say(k.tl, left, r.centerY() - k.tl.p->getHeight() + 0.5f, r.right() - left - 3);
  say(k.tv, left, r.centerY() - 1.f, r.right() - left - 3);
}

void PicControls::paint(SkCanvas* c, const Ctx& x) {
  if (!fBuilt) return;
  if (fSize.width() != bounds().width() || fSize.height() != bounds().height()) place();
  const float a = fTurn ? (fOpen ? 0 : 1) : fFade.at(now());
  if (!fOnPic && a < 1 && !fLine.empty()) {
    const SkRect r = lineRect();
    c->drawRRect(cornered(r, 4), fillOf(withAlpha(SK_ColorBLACK, 0.5f * (1 - a))));
    shape(fLineText, fLine, withAlpha(SK_ColorWHITE, 0.78f), 9.5f);
    if (a == 0) fLineText.p->paint(c, r.left() + 4, r.top() + 2);
  }
  auto pill = [&] {
    SkRect r = SkRect::MakeEmpty();
    for (auto& k : fChips) if (!k.docked && (k.what == "prev" || k.what == "preset" || k.what == "next")) r.join(k.r);
    for (auto& k : fChips) if (k.what == "more") c->drawRRect(cornered(k.r, 5), fillOf(x.th.flat ? withAlpha(x.th.panel, 0.92f) : flatPage(0xe0121318)));
    if (!r.isEmpty()) c->drawRRect(cornered(r, 5), fillOf(x.th.flat ? withAlpha(x.th.panel, 0.92f) : flatPage(0xe0121318)));
  };
  auto chips = [&](bool docked) {
    for (int i = 0; i < (int)fChips.size(); ++i) if (fChips[i].docked == docked) paintChip(c, x, fChips[i], i == fHot || i == fHeld);
  };
  if (fOnPic) { pill(); chips(false); }
  if (a <= 0) return;
  if (a < 1) c->saveLayerAlphaf(nullptr, a);
  if (!fOnPic) { pill(); chips(false); }
  if (!fDock.isEmpty()) {
    c->drawRRect(cornered(fDock, 7), fillOf(x.th.flat ? x.th.panel : flatPage(0xfa14161c)));
    c->drawRRect(cornered(fDock.makeInset(0.5f, 0.5f), 7), lineOf(x.th.flat ? x.th.line : withAlpha(SK_ColorWHITE, 0.12f), 1));
    chips(true);
  }
  if (a < 1) c->restore();
}

}  // namespace fn::dev
