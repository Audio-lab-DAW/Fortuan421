// Fortuan Native: the Drum kit's 16 pads (see drum_pads.h).
#include "devices/drum_pads.h"
#include "core/ui/flat.h"

#include "include/core/SkPathBuilder.h"
#include "devices/heard.h"

#include <algorithm>
#include <cmath>

#include "core/note_name.h"
#include "core/text.h"
#include "core/ui/theme.h"
#include "devices/song_link.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev::pads {
using ui::flatPage;
using ui::cornered;
using fm::Value;
using ui::withAlpha;

namespace {
const Type kTypes[] = {
    {"kick", "Kick", 0xffff6b6b}, {"snare", "Snare", 0xffff9a3c}, {"clap", "Clap", 0xfff5c84c}, {"rim", "Rim", 0xfff5c84c},
    {"chat", "Closed hat", 0xff3ecf8e}, {"ohat", "Open hat", 0xff3ecf8e}, {"shaker", "Shaker", 0xff3ecf8e}, {"tom", "Tom", 0xffb583ff},
    {"kd", "Kick designer", 0xffff4d6d}, {"perc", "Conga", 0xffff7ac8}, {"cowbell", "Cowbell", 0xffff7ac8}, {"crash", "Crash", 0xff4cc9f0},
    {"ride", "Ride", 0xff4cc9f0}, {"smp", "Slice", 0xff8aa0ff}, {"off", "Empty", 0xff555a66}};
const char* const kNums[] = {"tune", "dec", "tone", "lvl", "pan"};
const double kDefs[] = {0, 1, .5, .8, 0};

Value set(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

// the page's defaultPads()
const Value& defaults() {
  static const Value L = [] {
    struct P { const char *type, *name; double tune, dec, tone, lvl; };
    const P ps[16] = {{"kick", "Kick", 0, 1, .5, .8}, {"rim", "Rim", 0, 1, .5, .8}, {"snare", "Snare", 0, 1, .5, .8}, {"clap", "Clap", 0, 1, .5, .8},
                      {"snare", "Snare 2", 2, 1, .8, .8}, {"tom", "Low tom", -5, 1, .5, .8}, {"chat", "Closed hat", 0, 1, .5, .8}, {"tom", "Mid tom", 0, 1, .5, .8},
                      {"chat", "Pedal hat", 0, .55, .35, .8}, {"tom", "High tom", 5, 1, .5, .8}, {"ohat", "Open hat", 0, 1, .5, .8}, {"perc", "Conga", 0, 1, .5, .8},
                      {"shaker", "Shaker", 0, 1, .5, .8}, {"crash", "Crash", 0, 1, .5, .6}, {"cowbell", "Cowbell", 0, 1, .5, .8}, {"ride", "Ride", 0, 1, .5, .6}};
    std::vector<Value> out;
    for (auto& p : ps) {
      fm::ObjBuilder b;
      b.set(fm::key("type"), Value::str(p.type));
      b.set(fm::key("name"), Value::str(p.name));
      b.set(fm::key("tune"), Value::num(p.tune));
      b.set(fm::key("dec"), Value::num(p.dec));
      b.set(fm::key("tone"), Value::num(p.tone));
      b.set(fm::key("lvl"), Value::num(p.lvl));
      b.set(fm::key("pan"), Value::num(0));
      b.set(fm::key("mute"), Value::boolean(false));
      if (std::string(p.type) == "kick") b.set(fm::key("kp"), Value::str("house"));
      out.push_back(b.build());
    }
    return fm::makeArr(std::move(out));
  }();
  return L;
}

void put(DeviceState& s, int pad, Value p) {
  const Value L = list(s);
  std::vector<Value> xs;
  for (int i = 0; i < 16; ++i) xs.push_back(i == pad ? p : L.at(i));
  s.nest["pads"] = fm::makeArr(std::move(xs));
}

// a new Kick designer pad (the page's kickParams('psyzap')): what a new Kick designer starts with
Value freshKick() {
  const DeviceDef* d = Catalog::get().inst("kick");
  return d && d->start.isObj() ? d->start : fm::ObjBuilder().build();
}

SkRect cell(SkSize z, int pad) {  // the first pad is at the bottom left
  const float gap = 5, w = (z.width() - gap * 5) / 4, h = (z.height() - gap * 5) / 4;
  return SkRect::MakeXYWH(gap + (pad % 4) * (w + gap), gap + (3 - pad / 4) * (h + gap), w, h);
}
SkRect muteBox(const SkRect& c) { return SkRect::MakeXYWH(c.right() - 20, c.bottom() - 19, 16, 15); }
SkRect swapBox(const SkRect& c) { return SkRect::MakeXYWH(c.right() - 50, c.bottom() - 19, 28, 15); }  // left of the M: an arrow, the two waves, an arrow
}  // namespace

const Type& typeOf(const std::string& id) {
  for (auto& t : kTypes) if (id == t.id) return t;
  return kTypes[std::size(kTypes) - 1];
}

std::string noteName(int pad) { return fn::noteName(36 + pad); }

Value list(const DeviceState& s) {
  auto it = s.nest.find("pads");
  return it != s.nest.end() && it->second.isArr() && it->second.size() == 16 ? it->second : defaults();
}
int selected(const DeviceState& s) {
  auto it = s.v.find("psel");
  return it == s.v.end() ? 0 : std::clamp((int)it->second, 0, 15);
}
Value at(const DeviceState& s, int pad) { return list(s).at((size_t)pad); }
std::string name(const DeviceState& s, int pad) {
  const Value p = at(s, pad);
  return p.get("name").isStr() ? std::string(p.get("name").str()) : typeOf(std::string(p.get("type").str())).name;
}
bool muted(const DeviceState& s, int pad) { const Value m = at(s, pad).get("mute"); return m.isBool() && m.boolean(); }

void load(DeviceState& s) {
  const Value p = at(s, selected(s));
  for (size_t i = 0; i < std::size(kNums); ++i) s.v[std::string("pad:") + kNums[i]] = p.get(kNums[i]).isNum() ? p.get(kNums[i]).num() : kDefs[i];
  s.s["pad:type"] = std::string(p.get("type").str());
  s.s["pad:chk"] = p.get("chk").isStr() ? std::string(p.get("chk").str()) : "auto";
  s.s["pad:kp"] = p.get("kp").isStr() ? std::string(p.get("kp").str()) : "house";
}

void store(DeviceState& s) {
  const int pad = selected(s);
  const Value was = at(s, pad);
  Value p = was;
  for (const char* k : kNums)
    if (auto it = s.v.find(std::string("pad:") + k); it != s.v.end() && !(p.get(k).isNum() && p.get(k).num() == it->second)) p = set(p, k, Value::num(it->second));
  if (auto it = s.s.find("pad:type"); it != s.s.end() && p.get("type").str() != it->second) p = set(p, "type", Value::str(it->second));
  if (auto it = s.s.find("pad:kp"); it != s.s.end() && p.get("type").str() == "kick" && p.get("kp").str() != it->second) p = set(p, "kp", Value::str(it->second));
  if (auto it = s.s.find("pad:chk"); it != s.s.end() && (p.get("chk").isStr() ? p.get("chk").str() : "auto") != it->second)
    p = it->second == "auto" ? fm::objWithout(p, fm::key("chk")) : set(p, "chk", Value::str(it->second));
  if (!p.sameNode(was)) put(s, pad, p);
}

void select(DeviceState& s, int pad) {
  store(s);
  s.v["psel"] = pad;
  load(s);
}

void setMuted(DeviceState& s, int pad, bool on) {
  store(s);
  put(s, pad, set(at(s, pad), "mute", Value::boolean(on)));
}

void rename(DeviceState& s, const std::string& n) {
  store(s);
  put(s, selected(s), set(at(s, selected(s)), "name", Value::str(n)));
}

void typed(DeviceState& s) {
  const int i = selected(s);
  // a pad that still has the name of a sound takes the new sound's name; a name of its own stays
  const std::string n = name(s, i);
  bool given = false;
  for (auto& t : kTypes) given = given || n == t.name;
  for (const char* k : {"Snare 2", "Low tom", "Mid tom", "High tom", "Pedal hat"}) given = given || n == k;
  store(s);
  Value p = at(s, i);
  const std::string t = std::string(p.get("type").str());
  if (given) p = set(p, "name", Value::str(t == "kd" ? "Kick" : typeOf(t).name));
  if (t == "kick" && !p.get("kp").isStr()) p = set(p, "kp", Value::str("house"));
  if (t == "kd" && !p.get("k").isObj()) p = set(p, "k", freshKick());
  put(s, i, p);
  load(s);
}

void reset(DeviceState& s) {
  s.nest["pads"] = defaults();
  load(s);
}

void stackKick(DeviceState& s) {
  select(s, 0);
  Value p = set(set(set(at(s, 0), "type", Value::str("kd")), "name", Value::str("Kick")), "mute", Value::boolean(false));
  put(s, 0, set(p, "k", freshKick()));
  load(s);
}

int kickPad(const DeviceState& s) {
  if (s.type != "drums") return -1;
  const Value L = list(s);
  const int sel = selected(s);
  if (L.at(sel).get("type").str() == "kd") return sel;
  for (int i = 0; i < 16; ++i) if (L.at(i).get("type").str() == "kd") return i;
  return -1;
}

DeviceState kickOf(const DeviceState& kit) {
  const int pad = kickPad(kit);
  Value k = at(kit, pad).get("k");
  fm::ObjBuilder t;
  t.set(fm::key("inst"), fm::objWith(k.isObj() ? k : freshKick(), fm::key("preset"), Value::str("kick")));
  DeviceState s = devicesOfTrack(t.build()).at(0);
  s.id = "kd";
  s.pad = pad;
  s.on = !muted(kit, pad);  // its power button is the pad's mute
  return s;
}

Value withKick(const Value& inst, const DeviceState& kick) {
  DeviceState s;
  s.type = "drums";
  if (inst.get("pads").isArr()) s.nest["pads"] = inst.get("pads");
  const Value p = at(s, kick.pad);
  put(s, kick.pad, set(set(p, "mute", Value::boolean(!kick.on)), "k", fm::objWithout(instValue(p.get("k"), kick), fm::key("preset"))));
  return fm::objWith(inst, fm::key("pads"), s.nest["pads"]);
}

int hitPart(SkSize z, SkPoint p, int& part) {
  part = 0;
  for (int i = 0; i < 16; ++i) {
    const SkRect r = cell(z, i);
    if (!r.contains(p.x(), p.y())) continue;
    if (muteBox(r).makeOutset(2, 2).contains(p.x(), p.y())) part = 1;
    else if (const SkRect w = swapBox(r).makeOutset(1, 2); w.contains(p.x(), p.y())) part = p.x() < w.left() + 10 ? 3 : 2;
    return i;
  }
  return -1;
}

int hit(SkSize z, SkPoint p, bool& mute) {
  int part = 0;
  const int i = hitPart(z, p, part);
  mute = part == 1;
  return i;
}

// two waves, one over the other: "about the same"
void drawSimilar(SkCanvas* c, SkRect r, SkColor ink, float width) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(width);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setColor(ink);
  const float w = r.width(), a = r.height() * 0.2f;
  for (float y : {r.centerY() - r.height() * 0.2f, r.centerY() + r.height() * 0.2f}) {
    SkPathBuilder b;
    b.moveTo(r.left(), y + a * 0.4f);
    b.cubicTo(r.left() + w * 0.25f, y - a * 1.6f, r.left() + w * 0.4f, y - a * 1.6f, r.centerX(), y);
    b.cubicTo(r.left() + w * 0.6f, y + a * 1.6f, r.left() + w * 0.75f, y + a * 1.6f, r.right(), y - a * 0.4f);
    c->drawPath(b.detach(), p);
  }
}

void drawChevron(SkCanvas* c, SkPoint at, int dir, SkColor ink, float width) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(width);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(ink);
  SkPathBuilder b;
  b.moveTo(at.x() - 1.3f * dir, at.y() - 2.8f).lineTo(at.x() + 1.3f * dir, at.y()).lineTo(at.x() - 1.3f * dir, at.y() + 2.8f);
  c->drawPath(b.detach(), p);
}

void paint(SkCanvas* c, SkSize z, const PicArgs& a, int hover) {
  const Value L = list(a.s);
  const int sel = selected(a.s);
  SkPaint f;
  f.setAntiAlias(true);
  for (int i = 0; i < 16; ++i) {
    const Value p = L.at(i);
    const std::string type = i == sel && a.s.s.count("pad:type") ? a.s.s.at("pad:type") : std::string(p.get("type").str());
    const SkColor col = typeOf(type).color;
    const bool off = type == "off", mu = p.get("mute").isBool() && p.get("mute").boolean();
    const SkRect r = cell(z, i);
    const SkRRect rr = cornered(r, 5);
    f.setStyle(SkPaint::kFill_Style);
    f.setColor(i == hover ? flatPage(0xff34363f) : off ? flatPage(0xff17181d) : flatPage(0xff272931));
    c->drawRRect(rr, f);
    c->save();  // the sound's colour at the left edge
    c->clipRRect(rr, true);
    f.setColor(withAlpha(col, mu || off ? .3f : 1.f));
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), 3, r.height()), f);
    if (i == sel) { f.setColor(withAlpha(col, .16f)); c->drawRect(r, f); }
    c->restore();
    if (i == sel) {
      f.setStyle(SkPaint::kStroke_Style);
      f.setStrokeWidth(1.5f);
      f.setColor(col);
      c->drawRRect(rr.makeOffset(0, 0), f);
      f.setStyle(SkPaint::kFill_Style);
    }
    if (!a.text) continue;
    const float dim = mu || off ? .4f : 1.f;
    const std::string n = p.get("name").isStr() ? std::string(p.get("name").str()) : typeOf(type).name;
    a.text->paragraph(n, 11, withAlpha(flatPage(0xfff2f3f7), dim), r.width() - 12)->paint(c, r.left() + 9, r.top() + 5);
    a.text->paragraph(noteName(i), 9.5f, withAlpha(flatPage(0xff9aa0ae), dim), 40)->paint(c, r.left() + 9, r.bottom() - 18);
    if (mu || i == hover) {
      const SkRect m = muteBox(r);
      f.setColor(mu ? 0xffff9a3c : flatPage(0xff454854));
      c->drawRRect(cornered(m, 3), f);
      a.text->paragraph("M", 9.5f, mu ? flatPage(0xff1a1206) : flatPage(0xffd5d8e0), 16)->paint(c, m.left() + 4, m.top() + 1);
    }
    // similar sounds: the swap box shows under the pointer; a locked pad shows a small lock in its place all the time
    const bool locked = p.get("lock").isBool() && p.get("lock").boolean();
    if (!off && (locked || i == hover)) {
      const SkRect w = swapBox(r);
      if (i == hover) {
        f.setColor(flatPage(0xff454854));
        c->drawRRect(cornered(w, 3), f);
        for (const int s : {-1, 1}) drawChevron(c, {w.centerX() + s * 10.f, w.centerY()}, s, flatPage(0xffd5d8e0), 1.1f);
      }
      if (locked) {
        const SkColor ink = withAlpha(flatPage(0xffd5d8e0), i == hover ? 1.f : .55f);
        SkPaint l;
        l.setAntiAlias(true);
        l.setColor(ink);
        c->drawRRect(cornered(SkRect::MakeXYWH(w.centerX() - 3.5f, w.centerY() - 0.5f, 7, 5.5f), 1), l);
        l.setStyle(SkPaint::kStroke_Style);
        l.setStrokeWidth(1.2f);
        SkPathBuilder sh;
        sh.addArc(SkRect::MakeXYWH(w.centerX() - 2.2f, w.centerY() - 4.6f, 4.4f, 6), 180, 180);
        c->drawPath(sh.detach(), l);
      } else drawSimilar(c, w.makeInset(9.5f, 3.5f), flatPage(0xffd5d8e0), 1.3f);
    }
  }
}

void light(SkCanvas* c, SkSize z, const PicArgs& a) {
  const Value L = list(a.s);
  float on[16] = {0};
  for (const auto& n : a.heard->notes)
    if (const int i = n.pitch - 36; i >= 0 && i < 16) on[i] = std::max(on[i], a.heard->flash(n, .3) * (.4f + .6f * n.vel));
  SkPaint f;
  f.setAntiAlias(true);
  for (int i = 0; i < 16; ++i) {
    if (on[i] <= .01f) continue;
    const Value p = L.at(i);
    if (p.get("mute").isBool() && p.get("mute").boolean()) continue;
    const SkRRect rr = cornered(cell(z, i), 5);
    const SkColor col = typeOf(std::string(p.get("type").str())).color;
    f.setStyle(SkPaint::kFill_Style);
    f.setColor(withAlpha(col, .55f * on[i]));
    c->drawRRect(rr, f);
    f.setStyle(SkPaint::kStroke_Style);
    f.setStrokeWidth(1.5f);
    f.setColor(withAlpha(SK_ColorWHITE, .8f * on[i]));
    c->drawRRect(rr, f);
  }
}

}  // namespace fn::dev::pads
