#include "devices/mouth_kit.h"

#include "devices/inst_pics_kit.h"
#include "value.h"

namespace fn::dev::mouth {
using namespace pic;
using fm::Value;

const int kNotes[kPads] = {36, 38, 42, 46, 39, 37, 45};

namespace {
struct Pad { const char *type, *name; SkColor color; };
const Pad kPad[kPads] = {{"kick", "Kick", 0xffff6b6b}, {"snare", "Snare", 0xffff9a3c}, {"chat", "Closed hat", 0xff3ecf8e}, {"ohat", "Open hat", 0xff3ecf8e},
                         {"clap", "Clap", 0xfff5c84c}, {"rim", "Rim", 0xfff5c84c}, {"tom", "Tom", 0xffb583ff}};
struct Dial { const char* k; double def; };
const Dial kDials[] = {{"tune", 0}, {"dec", 1}, {"lvl", .8}};

Value padAt(const DeviceState& s, int i) {
  auto it = s.nest.find("vp");
  if (it != s.nest.end() && it->second.isArr() && it->second.at(i).isObj()) return it->second.at(i);
  fm::ObjBuilder b;  // a song without the list: the kit as it sounds
  b.set(fm::key("type"), Value::str(kPad[i].type));
  b.set(fm::key("name"), Value::str(kPad[i].name));
  for (auto& d : kDials) b.set(fm::key(d.k), Value::num(i == 3 && d.def == .8 ? .7 : d.def));
  return b.build();
}
SkRect padRect(SkSize z, int i) {
  const float x0 = 12, y0 = 28, gw = (z.width() - 36) / 4, gh = (z.height() - y0 - 6) / 2, s = std::min(gw - 10, gh - 18);
  const int row = i / 4, col = i % 4;
  return SkRect::MakeXYWH(x0 + (row ? gw / 2 : 0) + col * gw + (gw - s) / 2, y0 + row * gh + 2, s, s);
}
}  // namespace

const char* name(int pad) {
  static const char* const N[kPads] = {"kick", "snare", "closed hat", "open hat", "clap", "rim", "tom"};
  return N[std::clamp(pad, 0, kPads - 1)];
}

int selected(const DeviceState& s) {
  auto it = s.v.find("vsel");
  return it == s.v.end() ? 0 : std::clamp((int)it->second, 0, kPads - 1);
}

void load(DeviceState& s) {
  const Value p = padAt(s, selected(s));
  for (auto& d : kDials) s.v[d.k] = p.get(d.k).isNum() ? p.get(d.k).num() : d.def;
}

void store(DeviceState& s) {
  const int sel = selected(s);
  std::vector<Value> xs;
  for (int i = 0; i < kPads; ++i) xs.push_back(padAt(s, i));
  bool moved = false;
  for (auto& d : kDials) {
    auto it = s.v.find(d.k);
    if (it == s.v.end() || (xs[sel].get(d.k).isNum() && xs[sel].get(d.k).num() == it->second)) continue;
    xs[sel] = fm::objWith(xs[sel], fm::key(d.k), Value::num(it->second));
    moved = true;
  }
  if (moved || !s.nest.count("vp")) s.nest["vp"] = fm::makeArr(std::move(xs));
}

void select(DeviceState& s, int pad) {
  store(s);
  s.v["vsel"] = pad;
  load(s);
}

std::string liveKey(const DeviceState& s, const std::string& k) { return "v" + std::to_string(selected(s)) + "." + k; }

int hit(SkSize z, SkPoint p) {
  for (int i = 0; i < kPads; ++i) if (padRect(z, i).makeOutset(3, 3).contains(p.x(), p.y())) return i;
  return -1;
}

void paint(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(0xff05050c)));
  const int sel = selected(a.s);
  static const VoiceLive none;
  const VoiceLive& mic = a.voice ? *a.voice : none;
  for (int i = 0; i < kPads; ++i) {
    const SkRect r = padRect(z, i);
    const VoiceLive::Hit* last = nullptr;
    if (mic.on) for (auto& h : mic.hits) if (h.pad == i) last = &h;
    const float age = last ? (float)(mic.now - last->t) : 9;
    const float rad = flatCorner(std::min(10.f, r.width() * .16f));
    const bool on = i == sel;
    c->drawRoundRect(r, rad, rad, fill(flatPage(0xff10121a)));
    if (on) c->drawRoundRect(r, rad, rad, fill(withAlpha(kPad[i].color, .16f)));
    if (age < 1) c->drawRoundRect(r.makeInset(2, 2), rad, rad, fill(withAlpha(kPad[i].color, std::exp(-age / .18f))));
    c->drawRoundRect(r.makeInset(.5f, .5f), rad, rad, stroke(kPad[i].color, on ? 2 : 1));
    if (last && age < 1.5f)  // the ring: how sure it is
      c->drawArc(SkRect::MakeXYWH(r.centerX() - r.width() * .26f, r.centerY() - r.width() * .26f, r.width() * .52f, r.width() * .52f), -90, 360 * std::max(.04f, last->sure), false,
                 stroke(white(.85f * std::max(.25f, 1 - age / 1.5f)), 2.5f));
    if (mic.known[i])  // the hits it learned
      for (int k = 0; k < VoiceLive::kTeach; ++k) c->drawRect(SkRect::MakeXYWH(r.centerX() - 16 + k * 4, r.top() + 5, 3, 3), fill(k < mic.known[i] ? kPad[i].color : white(.15f)));
    if (mic.teach == i) c->drawRoundRect(r.makeOutset(3, 3), rad + 1, rad + 1, stroke(SK_ColorWHITE, 1.5f, true, 4, 3));
    // how loud it plays: a bar at its foot
    const Value p = padAt(a.s, i);
    const double lvl = on ? v("lvl", .8) : p.get("lvl").isNum() ? p.get("lvl").num() : .8;
    c->drawRect(SkRect::MakeXYWH(r.left() + 7, r.bottom() - 8, (r.width() - 14) * (float)clampd(lvl, 0, 1), 2.5f), fill(withAlpha(kPad[i].color, .8f)));
    text(c, a, kPad[i].name, r.centerX(), r.bottom() + 12, white(on ? .95f : .6f), 9.5f, 1, on);
  }
  std::string kit = "Kit";
  for (auto& p : a.d.presets) if (p.id == a.s.preset) kit = p.name;
  static const char* const say[kPads] = {"a kick (b, p or a low \"boom\")", "a snare (\"pf\", \"k\" or \"psh\")", "a closed hat (a short \"t\" or \"ts\")", "an open hat (a long \"tsss\")",
                                         "a clap (a sharp \"ka\" or a click)", "a rim (a tongue click)", "a tom (a hummed \"dum\")"};
  if (mic.teach >= 0) text(c, a, std::string("Make ") + say[mic.teach] + fmt(": %d of %d", mic.taught, VoiceLive::kTeach), 14, 16, SK_ColorWHITE, 9);
  else {
    text(c, a, mic.plays.empty() ? kit : "Plays " + mic.plays, 14, 16, white(.5f), 9);
    const VoiceLive::Hit* h = mic.on && !mic.hits.empty() ? &mic.hits.back() : nullptr;
    text(c, a, h ? std::string(kPad[h->pad].name) + fmt(", %.0f%% sure", h->sure * 100) : mic.on ? "Listening: beatbox" : "click a pad to choose and hear it", z.width() - 34, 16, white(.4f), 9, 2);
  }
  if (!mic.on) return;
  auto Y = [&](double db) { return 24 + (z.height() - 32) * (1 - (float)clampd((db + 70) / 60, 0, 1)); };
  const float x = z.width() - 8, y1 = Y(-70), l = Y(mic.level), t = Y(v("thr", -48));
  c->drawRect(SkRect::MakeLTRB(x, Y(-10), x + 4, y1), fill(white(.08f)));
  c->drawRect(SkRect::MakeLTRB(x, l, x + 4, y1), fill(l < t ? 0xffffb347 : white(.35f)));
  c->drawRect(SkRect::MakeLTRB(x - 2, t - .5f, x + 6, t + .5f), fill(SK_ColorWHITE));
}

void light(SkCanvas* c, SkSize z, const PicArgs& a) {
  for (int i = 0; i < kPads; ++i) {
    float on = 0;
    for (const auto& n : a.heard->notes) if (n.pitch == kNotes[i]) on = std::max(on, a.heard->flash(n, .35) * (.4f + .6f * n.vel));
    if (on < .01f) continue;
    const SkRect r = padRect(z, i);
    const float rad = flatCorner(std::min(10.f, r.width() * .16f));
    c->drawRoundRect(r, rad, rad, fill(withAlpha(kPad[i].color, .6f * on)));
    c->drawRoundRect(r.makeInset(.5f, .5f), rad, rad, stroke(white(.85f * on), 2));
  }
}
}  // namespace fn::dev::mouth
