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
  c->drawRect(SkRect::MakeSize(z), fill(0xff05050c));
  const int sel = selected(a.s);
  for (int i = 0; i < kPads; ++i) {
    const SkRect r = padRect(z, i);
    const float rad = std::min(10.f, r.width() * .16f);
    const bool on = i == sel;
    c->drawRoundRect(r, rad, rad, fill(0xff10121a));
    if (on) c->drawRoundRect(r, rad, rad, fill(withAlpha(kPad[i].color, .16f)));
    c->drawRoundRect(r.makeInset(.5f, .5f), rad, rad, stroke(kPad[i].color, on ? 2 : 1));
    // how loud it plays: a bar at its foot
    const Value p = padAt(a.s, i);
    const double lvl = on ? v("lvl", .8) : p.get("lvl").isNum() ? p.get("lvl").num() : .8;
    c->drawRect(SkRect::MakeXYWH(r.left() + 7, r.bottom() - 8, (r.width() - 14) * (float)clampd(lvl, 0, 1), 2.5f), fill(withAlpha(kPad[i].color, .8f)));
    text(c, a, kPad[i].name, r.centerX(), r.bottom() + 12, white(on ? .95f : .6f), 9.5f, 1, on);
  }
  std::string kit = "Kit";
  for (auto& p : a.d.presets) if (p.id == a.s.preset) kit = p.name;
  text(c, a, kit, 14, 16, white(.5f), 9);
  text(c, a, "click a pad to choose and hear it", z.width() - 34, 16, white(.4f), 9, 2);
}

void light(SkCanvas* c, SkSize z, const PicArgs& a) {
  for (int i = 0; i < kPads; ++i) {
    float on = 0;
    for (const auto& n : a.heard->notes) if (n.pitch == kNotes[i]) on = std::max(on, a.heard->flash(n, .35) * (.4f + .6f * n.vel));
    if (on < .01f) continue;
    const SkRect r = padRect(z, i);
    const float rad = std::min(10.f, r.width() * .16f);
    c->drawRoundRect(r, rad, rad, fill(withAlpha(kPad[i].color, .6f * on)));
    c->drawRoundRect(r.makeInset(.5f, .5f), rad, rad, stroke(white(.85f * on), 2));
  }
}
}  // namespace fn::dev::mouth
