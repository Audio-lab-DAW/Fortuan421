// Fortuan Native: the slide on the pads (see pad_slide.h).
#include "song/pad_slide.h"

#include <algorithm>
#include <cmath>

#include "devices/main_dials.h"
#include "devices/song_link.h"

namespace fn::song {
using fm::Value;

namespace {
constexpr double kAmount = 0.5;
const dev::DeviceDef* instOf(const Value& track) {
  const Value I = track.get("inst");
  const std::string ty(I.get("preset").str());
  // a plug-in gets no slide of single notes, and a kit's dials belong to its pads
  if (!I.isObj() || dev::songPlug(I).isObj() || ty == "vst3" || ty == "drums" || ty == "vxkit") return nullptr;
  return dev::Catalog::get().inst(ty);
}
bool slides(const dev::ParamDef& q) {  // a dial that shapes the sound: no level, no tuning, no dice, no counts
  static const char* no[] = {"gain", "level", "lv", "vol", "seed", "tseed", "voices", "vox", "maxv", "tune", "fine", "cpit", "cfin", "glide", "gl"};
  return q.k.find(':') == std::string::npos && !q.count && q.hi > q.lo && std::none_of(std::begin(no), std::end(no), [&](const char* k) { return q.k == k; });
}
}  // namespace

std::vector<const dev::ParamDef*> padSlideDials(const Value& track) {
  std::vector<const dev::ParamDef*> o;
  const dev::DeviceDef* d = instOf(track);
  if (!d) return o;
  if (const dev::ParamDef* q = d->param(dev::mainDials(*d).slide)) o.push_back(q);
  for (const dev::ParamDef* q : dev::dialOrder(*d)) if (slides(*q) && std::find(o.begin(), o.end(), q) == o.end()) o.push_back(q);
  return o;
}

PadSlide padSlide(const Value& track) {
  PadSlide s;
  const dev::DeviceDef* d = instOf(track);
  if (!d) return s;
  const Value v = track.get("slide");
  const std::string k(v.get("k").str());
  if (k == "-") return s;
  if (const Value a = v.get("a"); a.isNum() && std::isfinite(a.num())) s.amount = std::clamp(a.num(), -1.0, 1.0);
  s.dial = k.empty() ? nullptr : d->param(k);
  if (!s.dial) s.dial = d->param(dev::mainDials(*d).slide);  // another instrument came: its own
  if (s.amount == 0) s.dial = nullptr;
  return s;
}

Value padSlideValue(const std::string& dial, double amount) {
  fm::ObjBuilder b;
  b.set(fm::key("k"), Value::str(dial));
  b.set(fm::key("a"), Value::num(amount));
  return b.build();
}

static bool slid(const Value& clips) {
  for (size_t i = 0; i < clips.size(); ++i) {
    const Value N = clips.at(i).get("notes");
    for (size_t k = 0; k < N.size(); ++k) if (const Value x = N.at(k).get("nex"); x.isObj() && x.get("pt").size()) return true;
  }
  return false;
}

Value withPadSlides(Value scene, const Value& tracks) {
  const Value N = scene.get("nodes");
  std::vector<Value> out;
  bool any = false;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if (n.get("inst").isObj() && !n.get("slide").isObj() && (n.get("npmpe").isNum() || slid(n.get("clips"))))
      for (size_t t = 0; t < tracks.size(); ++t) {
        if (tracks.at(t).get("id").str() != n.get("id").str()) continue;
        const PadSlide s = padSlide(tracks.at(t));
        if (!s.dial) break;
        fm::ObjBuilder b;
        b.set(fm::key("k"), Value::str(s.dial->k));
        b.set(fm::key("a"), Value::num(s.amount));
        b.set(fm::key("lo"), Value::num(s.dial->lo));
        b.set(fm::key("hi"), Value::num(s.dial->hi));
        if (s.dial->log) b.set(fm::key("log"), Value::boolean(true));
        n = fm::objWith(n, fm::key("slide"), b.build());
        any = true;
        break;
      }
    out.push_back(n);
  }
  return any ? fm::objWith(scene, fm::key("nodes"), fm::makeArr(std::move(out))) : scene;
}

ui::MenuItem padSlideItem(const Value& track, std::function<void(const Value&)> set) {
  ui::MenuItem m;
  const std::vector<const dev::ParamDef*> dials = padSlideDials(track);
  if (dials.empty()) return m;
  const PadSlide now = padSlide(track);
  const double amount = now.amount ? now.amount : kAmount;
  m.label = "Slide on the pads";
  m.value = now.dial ? now.dial->label : "Off";
  m.tip = "A finger that slides up or down its pad moves this dial, for its own note only. For a Push 3, Seaboard or LinnStrument with MPE Input on, and for the notes' Pad slide lane";
  ui::MenuItem head{"The finger on its pad moves"};
  head.head = true;
  m.kids.push_back(std::move(head));
  auto dial = [&](const dev::ParamDef* q) {
    ui::MenuItem k{q->label, [set, q, amount] { set(padSlideValue(q->k, amount)); }};
    k.check = true;
    k.checked = now.dial == q;
    return k;
  };
  constexpr size_t kFirst = 8;
  ui::MenuItem more{"More"};
  for (size_t i = 0; i < dials.size(); ++i) (i < kFirst || dials.size() <= kFirst + 2 ? m.kids : more.kids).push_back(dial(dials[i]));
  if (!more.kids.empty()) {
    if (std::any_of(more.kids.begin(), more.kids.end(), [](const ui::MenuItem& k) { return k.checked; })) more.value = now.dial->label;
    m.kids.push_back(std::move(more));
  }
  ui::MenuItem off{"Nothing", [set, amount] { set(padSlideValue("-", amount)); }};
  off.check = true;
  off.checked = !now.dial;
  m.kids.push_back(std::move(off));
  m.kids.push_back({"-"});
  ui::MenuItem far1{"How far"};
  far1.chips = true;
  for (int p : {-100, -50, 25, 50, 100}) {
    ui::MenuItem k{std::to_string(p) + "%", [set, p, key = now.dial ? now.dial->k : std::string("-")] { set(padSlideValue(key, p / 100.0)); }};
    k.check = true;
    k.checked = now.dial && std::lround(amount * 100) == p;
    k.disabled = !now.dial;
    k.tip = p < 0 ? "Turned over: up on the pad turns the dial down" : "How much of its way the dial goes from the middle of the pad to its edge";
    far1.kids.push_back(std::move(k));
  }
  m.kids.push_back(std::move(far1));
  return m;
}

}  // namespace fn::song
