#include "core/ui/live_sign.h"
#include "core/ui/materials.h"
#include "core/safe_text.h"
#include "arrange/hdr_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "song/song.h"

namespace fn::ui {
using fm::Value;
using frame::Json;

namespace {
struct Info { const char *key, *label, *hint; };
const Info kInfo[HpCount] = {
    {"strip", "Colour strip", "The track colour and number. It snaps to a side: left, right, top or bottom"},
    {"icon", "Track icon", "The instrument picture. Resize it with its corner"},
    {"title", "Track name", "The name of the track. Resize it with its corner"},
    {"level", "Level meter", "How loud the track plays. Resize it with its corner"},
    {"mute", "Mute", "Silence the track"},
    {"solo", "Solo", "Hear only this track"},
    {"vol", "Volume", "How loud the track is"},
    {"pan", "Pan", "Left and right position"},
    {"arm", "Record arm", "Get the track ready to record"},
    {"edit", "Edit channel", "Open the devices and effects"},
    {"read", "Read automation", "Follow the drawn automation or ignore it"},
    {"write", "Write automation", "Record what you do with this track's controls while the song plays"},
    {"lanes", "Automation lanes", "The track's automation lanes"},
    {"freeze", "Freeze", "Play a recording of the track to save computer power"},
    {"byp", "Effects off", "Turn all effects on the track off for a moment"},
    {"out", "Output", "Choose the master or a group"},
    {"sends", "Sends", "Send the track to a return, such as a shared reverb"},
    {"color", "Track colour", "Pick another colour"},
    {"phase", "Invert phase", "Flip the polarity of the track, for example to fix a thin sounding double-miked drum"},
    {"mono", "Mono", "Sum the track to mono"},
    {"mon", "Input monitor", "Hear what comes into an audio track while you record"},
};
using Cell = HdrLayout::Cell;
constexpr int kC = HdrLayout::kCols, kR = HdrLayout::kRows;
constexpr int kButtonRow[] = {HpEdit, HpRead, HpWrite, HpLanes, HpMon};

int dist(Cell a, Cell b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); }

Value cellV(Cell c) { return fm::makeArr({Value::num(c.x), Value::num(c.y)}); }
bool cellOf(const Value& v, Cell& c) {
  if (!v.isArr() || v.size() != 2 || !v.at(0).isNum() || !v.at(1).isNum()) return false;
  c = {(int)v.at(0).num(), (int)v.at(1).num()};
  return true;
}
Json cellJ(Cell c) { Json a = Json::array(); a.push(c.x); a.push(c.y); return a; }
bool cellOf(const Json* j, Cell& c) {
  if (!j || j->a.size() != 2) return false;
  c = {(int)j->a[0].num(-1), (int)j->a[1].num(-1)};
  return true;
}
const char* const kPan[] = {"slider", "half", "round"};
int panOf(const std::string& s) { return s == "half" ? 1 : s == "round" ? 2 : 0; }
// sizes from a file: kept inside what the window allows
void sizeIn(HdrLayout& L, int k, Cell s) {
  int w0, w1, h0, h1;
  HdrLayout::limits(k, w0, w1, h0, h1);
  if (w1) L.size[k] = {std::clamp(s.x, w0, w1), std::clamp(s.y, h0, h1)};
}
void posIn(HdrLayout& L, int k, Cell c) { if (c.x >= 0 && c.y >= 0 && c.x < kC && c.y < kR) L.pos[k] = c; }
}  // namespace

const char* hdrKey(int p) { return kInfo[p].key; }
const char* hdrLabel(int p) { return kInfo[p].label; }
const char* hdrHint(int p) { return kInfo[p].hint; }
int hdrPartOf(const std::string& k) {
  for (int i = 0; i < HpCount; ++i) if (k == kInfo[i].key) return i;
  return -1;
}

void HdrLayout::limits(int part, int& w0, int& w1, int& h0, int& h1) {
  w0 = h0 = 1; w1 = h1 = 0;
  switch (part) {
    case HpIcon: w1 = 4; h1 = kR; break;
    case HpTitle: case HpVol: w0 = 2; w1 = 8; h1 = 1; break;
    case HpLevel: w1 = 3; h1 = kR; break;
    case HpMute: case HpSolo: w1 = h1 = 2; break;
    default: break;
  }
}

HdrLayout HdrLayout::preset(const std::string& mode) {
  HdrLayout L;
  L.size.fill({1, 1});
  L.size[HpIcon] = {2, 2};
  L.size[HpTitle] = {4, 1};
  L.size[HpLevel] = {1, 5};
  L.size[HpVol] = {4, 1};
  L.size[HpPan] = {3, 1};
  L.size[HpLanes] = {2, 1};
  auto put = [&](int k, int x, int y) { L.on[k] = true; L.pos[k] = {x, y}; };
  L.on[HpStrip] = true;
  put(HpLevel, 9, 0);
  if (mode == "min") {
    put(HpTitle, 0, 0); put(HpMute, 4, 0); put(HpSolo, 5, 0); put(HpVol, 0, 1);
    return L;
  }
  put(HpIcon, 0, 0);
  put(HpTitle, 2, 0);
  put(HpVol, 2, 1);
  if (mode == "mix") {
    L.setPan(2);
    L.size[HpMute] = L.size[HpSolo] = {2, 1};
    put(HpPan, 6, 0); put(HpSends, 6, 1); put(HpOut, 7, 1); put(HpMute, 2, 2); put(HpSolo, 4, 2);
    return L;
  }
  put(HpMute, 6, 0); put(HpSolo, 7, 0); put(HpArm, 8, 0); put(HpPan, 6, 1);
  put(HpEdit, 0, 2); put(HpRead, 1, 2); put(HpWrite, 2, 2); put(HpLanes, 3, 2); put(HpMon, 8, 2);
  if (mode == "all") {
    put(HpFreeze, 5, 2); put(HpByp, 6, 2); put(HpOut, 7, 2); put(HpSends, 8, 2);
    put(HpColor, 0, 3); put(HpPhase, 1, 3); put(HpMono, 2, 3); put(HpMon, 3, 3);
  }
  return L;
}

bool HdrLayout::same(const HdrLayout& o) const {
  if (on != o.on || side != o.side || pan != o.pan) return false;
  for (int k = 1; k < HpCount; ++k) if (on[k] && (!(pos[k] == o.pos[k]) || !(size[k] == o.size[k]))) return false;
  return true;
}

bool HdrLayout::classic() const {
  static const HdrLayout std = preset("std");
  HdrLayout s = std;
  for (int k : {HpIcon, HpVol, HpPan}) s.on[k] = on[k];
  for (int k : kButtonRow) s.on[k] = on[HpEdit];
  return same(s);
}

void HdrLayout::mark(int k, Cell c, std::vector<char>& u) const {
  for (int j = 0; j < h(k); ++j) for (int i = 0; i < w(k); ++i) u[(c.y + j) * kC + c.x + i] = 1;
}
bool HdrLayout::fits(int k, Cell c, const std::vector<char>& u) const {
  if (c.x < 0 || c.y < 0 || c.x + w(k) > kC || c.y + h(k) > kR) return false;
  for (int j = 0; j < h(k); ++j) for (int i = 0; i < w(k); ++i) if (u[(c.y + j) * kC + c.x + i]) return false;
  return true;
}
bool HdrLayout::firstFree(int k, std::vector<char>& u) {
  for (int y = 0; y < kR; ++y) for (int x = 0; x < kC; ++x) if (fits(k, {x, y}, u)) { pos[k] = {x, y}; mark(k, pos[k], u); return true; }
  return false;
}
void HdrLayout::settle() {
  std::vector<char> u(kC * kR, 0);
  std::vector<int> miss;
  for (int k = 1; k < HpCount; ++k) {
    if (!on[k]) continue;
    if (fits(k, pos[k], u)) mark(k, pos[k], u); else miss.push_back(k);
  }
  for (int k : miss) if (!firstFree(k, u)) on[k] = false;  // a full track: the part goes back to the tray
}
void HdrLayout::show(int k, bool yes) {
  if (on[k] == yes) return;
  on[k] = yes;
  if (!yes || k == HpStrip) return;
  std::vector<char> u(kC * kR, 0);
  for (int o = 1; o < HpCount; ++o) if (o != k && on[o]) mark(o, pos[o], u);
  if (!fits(k, pos[k], u) && !firstFree(k, u)) on[k] = false;
}
void HdrLayout::setPan(int style) {
  pan = std::clamp(style, 0, 2);
  size[HpPan] = {pan == 2 ? 2 : 3, 1};
  if (on[HpPan]) settle();
}

bool HdrLayout::place(int k, Cell q) {
  if (k == HpStrip) {  // the nearest side
    const float d[4] = {q.x / float(kC), (kC - 1 - q.x) / float(kC), q.y / float(kR), (kR - 1 - q.y) / float(kR)};
    side = "LRTB"[std::min_element(d, d + 4) - d];
    on[k] = true;
    return true;
  }
  q = {std::clamp(q.x, 0, kC - w(k)), std::clamp(q.y, 0, kR - h(k))};
  const bool had = on[k];
  const Cell old = pos[k];
  if (had && old == q) return true;
  std::vector<char> u(kC * kR, 0);
  mark(k, q, u);
  std::vector<int> hit;
  for (int o = 1; o < HpCount; ++o) {
    if (o == k || !on[o]) continue;
    if (fits(o, pos[o], u)) continue;
    hit.push_back(o);
  }
  for (int o = 1; o < HpCount; ++o) if (o != k && on[o] && !std::count(hit.begin(), hit.end(), o)) mark(o, pos[o], u);
  std::stable_sort(hit.begin(), hit.end(), [&](int a, int b) { return dist(pos[a], q) < dist(pos[b], q); });
  std::array<Cell, HpCount> np = pos;
  for (int o : hit) {
    const Cell p0 = pos[o];
    const int ow = w(o), oh = h(o);
    std::vector<Cell> C;
    if (had) { C.push_back({old.x + p0.x - q.x, old.y + p0.y - q.y}); C.push_back(old); C.push_back({old.x + w(k) - ow, old.y}); }
    std::vector<Cell> beside = {{q.x + w(k), p0.y}, {q.x - ow, p0.y}, {p0.x, q.y + h(k)}, {p0.x, q.y - oh}};
    std::stable_sort(beside.begin(), beside.end(), [&](Cell a, Cell b) { return dist(a, p0) < dist(b, p0); });
    C.insert(C.end(), beside.begin(), beside.end());
    for (int r = 1; r <= 2; ++r) for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) if (std::abs(dx) + std::abs(dy) == r) C.push_back({p0.x + dx, p0.y + dy});
    auto to = std::find_if(C.begin(), C.end(), [&](Cell c) { return fits(o, c, u); });
    if (to == C.end()) return false;
    np[o] = *to;
    mark(o, *to, u);
  }
  pos = np;
  pos[k] = q;
  on[k] = true;
  return true;
}

bool HdrLayout::resize(int k, int nw, int nh) {
  int w0, w1, h0, h1;
  limits(k, w0, w1, h0, h1);
  if (!w1 || !on[k]) return false;
  const Cell n{std::clamp(nw, w0, std::min(w1, kC - pos[k].x)), std::clamp(nh, h0, std::min(h1, kR - pos[k].y))};
  if (n == size[k]) return true;
  HdrLayout t = *this;
  const Cell q = pos[k];
  t.size[k] = n;
  t.on[k] = false;  // it has no old place to give away: what it grows over moves aside
  if (!t.place(k, q)) return false;
  *this = t;
  return true;
}

std::vector<int> HdrLayout::trayParts() const {
  std::vector<int> v;
  for (int k : tray) if (k >= 0 && k < HpCount && !on[k] && !std::count(v.begin(), v.end(), k)) v.push_back(k);
  for (int k = 0; k < HpCount; ++k) if (!on[k] && !std::count(v.begin(), v.end(), k)) v.push_back(k);
  return v;
}

Json HdrLayout::json() const {
  Json j = Json::object(), o = Json::array(), p = Json::object(), z = Json::object(), t = Json::array();
  const HdrLayout d = preset("std");
  for (int k = 0; k < HpCount; ++k) {
    if (on[k]) o.push(hdrKey(k));
    if (k != HpStrip && pos[k].x >= 0) p.set(hdrKey(k), cellJ(pos[k]));
    if (k != HpPan && !(size[k] == d.size[k])) z.set(hdrKey(k), cellJ(size[k]));
  }
  for (int k : tray) t.push(hdrKey(k));
  j.set("order", o).set("pos", p).set("sz", z).set("side", std::string(1, side)).set("pan", kPan[pan]).set("tray", t);
  return j;
}

HdrLayout HdrLayout::from(const Json& j) {
  HdrLayout L = preset("std");
  const Json* o = j.find("order");
  if (j.type != Json::Obj || !o) return L;
  L.on.fill(false);
  for (auto& k : o->a) if (int p = hdrPartOf(k.str()); p >= 0) L.on[p] = true;
  L.setPan(panOf(j.get("pan")));
  const std::string s = j.get("side", "L");
  if (s.size() == 1 && std::string("LRTB").find(s) != std::string::npos) L.side = s[0];
  if (auto* z = j.find("sz")) for (auto& [k, v] : z->o) { Cell c; if (int p = hdrPartOf(k); p >= 0 && cellOf(&v, c)) sizeIn(L, p, c); }
  if (auto* z = j.find("pos")) for (auto& [k, v] : z->o) { Cell c; if (int p = hdrPartOf(k); p > 0 && cellOf(&v, c)) posIn(L, p, c); }
  if (auto* t = j.find("tray")) for (auto& k : t->a) if (int p = hdrPartOf(k.str()); p >= 0) L.tray.push_back(p);
  L.settle();
  return L;
}

Value HdrLayout::diff(const HdrLayout& b) const {  // the web app's t.hczd.norm: {add, rem, pos, sz, v, ss}
  std::vector<Value> add, rem;
  fm::ObjBuilder p, z, d;
  bool ap = false, az = false, any = false;
  for (int k = 0; k < HpCount; ++k) {
    if (on[k] && !b.on[k]) add.push_back(Value::str(hdrKey(k)));
    if (!on[k] && b.on[k]) rem.push_back(Value::str(hdrKey(k)));
    if (k == HpStrip) continue;
    if (on[k] && !(pos[k] == b.pos[k])) { p.set(fm::key(hdrKey(k)), cellV(pos[k])); ap = true; }
    if (k != HpPan && !(size[k] == b.size[k])) { z.set(fm::key(hdrKey(k)), cellV(size[k])); az = true; }
  }
  auto put = [&](const char* k, Value v) { d.set(fm::key(k), std::move(v)); any = true; };
  if (!add.empty()) put("add", fm::makeArr(std::move(add)));
  if (!rem.empty()) put("rem", fm::makeArr(std::move(rem)));
  if (ap) put("pos", p.build());
  if (az) put("sz", z.build());
  if (pan != b.pan) { fm::ObjBuilder v; v.set(fm::key("pan"), Value::str(kPan[pan])); put("v", v.build()); }
  if (side != b.side) put("ss", Value::str(side == 'L' ? "left" : side == 'R' ? "right" : side == 'T' ? "top" : "bottom"));
  return any ? d.build() : Value();
}

HdrLayout HdrLayout::with(const Value& d) const {
  if (!d.isObj()) return *this;
  HdrLayout L = *this;
  auto each = [](const Value& o, const std::function<void(int, const Value&)>& f) {
    if (o.isObj()) for (uint32_t i = 0; i < o.obj()->size(); ++i) if (int p = hdrPartOf(fm::keyText(o.obj()->keyAt(i))); p >= 0) f(p, o.obj()->valAt(i));
  };
  for (size_t i = 0; i < d.get("rem").size(); ++i) if (int p = hdrPartOf(std::string(d.get("rem").at(i).str())); p >= 0) L.on[p] = false;
  for (size_t i = 0; i < d.get("add").size(); ++i) if (int p = hdrPartOf(std::string(d.get("add").at(i).str())); p >= 0) L.on[p] = true;
  if (const Value v = d.get("v").get("pan"); v.isStr()) { L.pan = panOf(std::string(v.str())); L.size[HpPan] = {L.pan == 2 ? 2 : 3, 1}; }
  if (const Value s = d.get("ss"); s.isStr() && !s.str().empty()) L.side = (char)std::toupper((unsigned char)s.str()[0]);
  if (std::string("LRTB").find(L.side) == std::string::npos) L.side = side;
  each(d.get("sz"), [&](int k, const Value& v) { Cell c; if (cellOf(v, c)) sizeIn(L, k, c); });
  each(d.get("pos"), [&](int k, const Value& v) { Cell c; if (k > 0 && cellOf(v, c)) posIn(L, k, c); });
  L.settle();
  return L;
}

// ---------------------------------------------------------------------------------------------------- shared + per track

HdrLayout HdrLayouts::full(const Value& hczd, bool small) const {
  if (!small) return norm.with(hczd.get("norm"));
  // a track's own Compact moves; without any, small tracks show its normal layout as every track does without Compact
  if (hasCompact) return compact.with(hczd.get("cmp"));
  return hczd.get("cmp").isObj() ? norm.with(hczd.get("cmp")) : norm.with(hczd.get("norm"));
}

const HdrLayout* HdrLayouts::of(const song::Track& t, float height) const {
  const bool small = height < kSmall;
  if (!t.hczd.isObj()) {
    const HdrLayout& L = shared(small);
    return !(small && hasCompact) && L.classic() ? nullptr : &L;
  }
  const Own* w = nullptr;
  for (const Own& o : fCache) if (o.d.sameNode(t.hczd)) { w = &o; break; }
  if (!w) {
    if (fCache.size() > 400) fCache.clear();
    if (fCache.capacity() < 401) fCache.reserve(401);  // the pointers handed out stay good
    fCache.push_back({t.hczd, full(t.hczd, false), full(t.hczd, true)});
    w = &fCache.back();
  }
  return small ? &w->small : &w->norm;
}

Json HdrLayouts::json() const {
  Json j = Json::object();
  j.set("norm", norm.json());
  if (hasCompact) j.set("cmp", compact.json());
  if (hasCustom) j.set("custom", custom.json());
  if (hasCustomCompact) j.set("customCmp", customCompact.json());
  return j;
}
void HdrLayouts::load(const Json& j) {
  auto get = [&](const char* k, HdrLayout& L, bool& has) { const Json* v = j.find(k); has = v != nullptr; if (v) L = HdrLayout::from(*v); };
  bool n;
  norm = HdrLayout::preset("std");
  get("norm", norm, n);
  get("cmp", compact, hasCompact);
  get("custom", custom, hasCustom);
  get("customCmp", customCompact, hasCustomCompact);
  changed();
}

// ---------------------------------------------------------------------------------------------------- squares

HdrGrid HdrGrid::of(const HdrLayout& L, SkRect r, float indent) {
  HdrGrid g;
  g.small = r.height() < HdrLayouts::kSmall;
  g.side = L.on[HpStrip] ? L.side : 0;
  SkRect in = SkRect::MakeLTRB(r.left() + indent, r.top(), r.right(), r.bottom());
  g.strip = SkRect::MakeEmpty();
  switch (g.side) {
    case 'L': g.strip = SkRect::MakeLTRB(in.left(), in.top(), in.left() + 18, in.bottom()); in.fLeft += 18; break;
    case 'R': g.strip = SkRect::MakeLTRB(in.right() - 18, in.top(), in.right(), in.bottom()); in.fRight -= 18; break;
    case 'T': g.strip = SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.top() + 6); in.fTop += 6; break;
    case 'B': g.strip = SkRect::MakeLTRB(in.left(), in.bottom() - 6, in.right(), in.bottom()); in.fBottom -= 6; break;
    default: break;
  }
  g.gx = 2;
  g.gy = g.small ? 2 : 3;
  g.rh = g.small ? 11 : 18;
  g.x0 = in.left() + 4;
  g.y0 = in.top() + 3;
  g.cw = std::max(4.f, (in.width() - 8 - (kC - 1) * g.gx) / kC);
  g.rows = std::clamp((int)std::floor((in.height() - 6 + g.gy) / (g.rh + g.gy)), 1, kR);
  if (g.rows == 1) g.rh = std::clamp(in.height() - 6, 8.f, 18.f);  // one thin row: as tall as it can be
  return g;
}

SkRect HdrGrid::rect(const HdrLayout& L, int k) const {
  if (k == HpStrip) return strip;
  if (!L.on[k] || L.pos[k].x < 0 || L.pos[k].y >= rows) return SkRect::MakeEmpty();
  return cell(L.pos[k].x, L.pos[k].y, L.w(k), std::min(L.h(k), rows - L.pos[k].y));
}

// the colour of a part that is on and shines: its face (drawHdrPart) and its lamp (ArrHeaders::paint) read it here
SkColor hdrOnColor(int part) {
  switch (part) {
    case HpFreeze: return 0xff3b9fd8;
    case HpByp: case HpPhase: return 0xffe0a03b;
    case HpOut: case HpSends: case HpMono: return 0xff4c6fd8;
    default: return 0;
  }
}

bool hdrBare(const Theme& th, int part, bool on) {
  if (!th.flat) return false;
  switch (part) {
    case HpEdit: case HpRead: case HpLanes: case HpOut: case HpSends: case HpMono: case HpColor: return true;
    case HpWrite: case HpFreeze: case HpByp: case HpPhase: case HpMon: return !on;
    default: return false;
  }
}

void hdrWell(SkCanvas* c, const Theme& th, const SkRect& r) {
  if (th.flat) { c->drawRect(r, fillP(th.well)); return; }  // the 1 px corner of a mark is not seen on a field, and a plain rect costs least
  c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(pageC(0xff0d0e10)));
  SkPaint rim = lineP(pageC(0xff2b2e34));
  rim.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 3, 3), rim);
}

// ---------------------------------------------------------------------------------------------------- drawing one part

namespace {
void mid(SkCanvas* c, const Ctx& x, const std::string& s, SkRect r, float size, SkColor ink) {
  textAt(c, x, s, r.centerX() - textW(x, s, size) / 2, r.centerY() + size * 0.36f, size, ink, false, true);
}
}  // namespace

static SkColor signInk(Sign s) { return s == Sign::Mic ? pageTheme().rec : pageTheme().accent; }

void drawSignPicture(SkCanvas* c, const SkRect& box, const TrackSign& g) {
  const float h = std::min(24.f, std::min(box.width(), box.height()) * 0.7f);
  drawSign(c, g.sign, {box.centerX() - signWidth(g.sign, h) / 2, box.centerY() - h / 2}, h, signInk(g.sign), g.turned, g.value);
}

float signBefore(SkCanvas* c, float left, const SkRect& r, const TrackSign& g) {
  const float h = std::min(15.f, r.height() - 2);
  drawSign(c, g.sign, {left, r.centerY() - h / 2}, h, signInk(g.sign), g.turned, g.value);
  return signWidth(g.sign, h) + 5;
}

void drawArrow(SkCanvas* c, SkPoint at, float size, float down, const SkPaint& line) {
  const float a = down * 1.5707963f, cs = std::cos(a) * size, sn = std::sin(a) * size;
  auto P = [&](float x, float y) { return SkPoint{at.x() + x * cs - y * sn, at.y() + x * sn + y * cs}; };
  SkPathBuilder b;
  b.moveTo(P(-1.25f, -3)); b.lineTo(P(1.25f, 0)); b.lineTo(P(-1.25f, 3));
  c->drawPath(b.detach(), line);
}

void drawHdrPart(SkCanvas* c, const Ctx& x, int part, SkRect r, const HdrState& s, int pan, bool small, Lit* lit) {
  if (r.isEmpty() || s.gone) return;
  const Theme& th = x.th;
  const float fs = small ? 8.5f : 10.5f;
  const bool lit1 = s.on && !s.na, bare = hdrBare(th, part, lit1);
  auto face = [&](SkColor onFace, bool on) { if (bare) return; const Face f{.on = on && !s.na, .onColor = onFace, .radius = 3}; if (lit) lit->button(r, f); else flatFace(c, th, r, f); };
  // the flat look: signs in the label grey; one without a box shows that it is on by its colour
  const SkColor off = s.na ? th.dis : th.lab;
  const SkColor ink = !th.flat ? (s.na ? 0xff55585f : 0xffd9dce2) : !lit1 ? off : !bare ? SkColor(0xffffffff) : part == HpRead ? th.ok : mix(th.accent, SK_ColorWHITE, 0.75f);  // a lighter accent: it stands on the track's own colour
  SkPaint lp = lineP(ink, small ? 1.1f : 1.3f);
  lp.setAntiAlias(true);
  lp.setStrokeCap(SkPaint::kRound_Cap);
  const float cx = r.centerX(), cy = r.centerY(), u = small ? 0.72f : 1;  // pictures are drawn 14 x 12 around the middle
  auto P = [&](float px, float py) { return SkPoint{cx + px * u, cy + py * u}; };
  auto poly = [&](std::initializer_list<SkPoint> v, bool close = false) {
    SkPathBuilder b;
    bool first = true;
    for (SkPoint q : v) { if (first) b.moveTo(P(q.x(), q.y())); else b.lineTo(P(q.x(), q.y())); first = false; }
    if (close) b.close();
    c->drawPath(b.detach(), lp);
  };
  switch (part) {
    case HpStrip: {
      if (th.flat && r.width() >= 10 && r.width() < r.height()) {  // the flat look: a thin bar at the outer edge, the number beside it in grey
        const SkRect bar = SkRect::MakeXYWH(s.right ? r.right() - 3 : r.left(), r.top(), 3, r.height());
        c->drawRect(bar, fillP(s.mute ? th.dis : s.color));
        if (!s.group) mid(c, x, s.number, SkRect::MakeXYWH(r.left() + (s.right ? -1.5f : 1.5f), r.top() + (r.height() < 30 ? (r.height() - 14) / 2 : 3), r.width(), 14), 11, th.lab);
        break;
      }
      c->drawRect(r, fillP(s.mute ? th.dis : s.color));
      if (r.width() < 10 || r.height() < 10) break;  // a line along the top or bottom
      if (!s.group) mid(c, x, s.number, SkRect::MakeXYWH(r.left(), r.top() + (r.height() < 30 ? (r.height() - 14) / 2 : 3), r.width(), 14), 11, 0xff15161a);
      break;
    }
    case HpIcon: {
      const float q = ctlCorner(4);
      c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillP(th.flat ? th.strip : pageC(0xff24272c)));
      if (!th.flat) {
        SkPaint rim = lineP(pageC(0xff41454c));
        rim.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 4, 4), rim);
      }
      if (s.icon) {
        const float k = std::min(r.width(), r.height()) / 26;  // the pictures are about 18 across
        c->save();
        c->clipRect(r);
        c->translate(cx, cy);
        c->scale(k, k);
        s.icon(c, SkRect::MakeLTRB(-13, -13, 13, 13));
        c->restore();
      }
      break;
    }
    case HpTitle: {
      const float size = small ? std::min(12.f, r.height() - 1) : 13;
      float l = r.left() + 3 + s.indent;
      if (s.frozen) {
        SkPaint fp = lineP(pageC(0xff7fd0ff), 1.3f);
        fp.setAntiAlias(true);
        const float rr = small ? 3.5f : 5;
        for (int q = 0; q < 3; ++q) { const float a = 1.5707963f + q * 1.0471976f; c->drawLine(l + rr - std::cos(a) * rr, cy - std::sin(a) * rr, l + rr + std::cos(a) * rr, cy + std::sin(a) * rr, fp); }
        l += rr * 2 + 4;
      }
      if (s.sign.on) l += signBefore(c, l, r, s.sign);
      std::string n = s.name;
      if (textW(x, n, size) > r.right() - l) {
        while (!n.empty() && textW(x, n + "...", size) > r.right() - l) utf8::pop(n);
        n += "...";
      }
      c->save();
      c->clipRect(r.makeOutset(0, 2));  // a g's foot hangs a little under a thin row's name
      textAt(c, x, n, l, cy + size * 0.36f, size, s.mute ? (th.flat ? th.lab : th.dis) : pageC(0xfff1f2f5), false, true);
      c->restore();
      break;
    }
    case HpLevel: c->drawRRect(SkRRect::MakeRectXY(r, markCorner(2), markCorner(2)), fillP(th.flat ? th.well : pageC(0xff0b0c0e))); break;  // the levels are a MeterView's
    case HpMute: face(0xffe0a03b, s.on); mid(c, x, "M", r, fs, s.on ? 0xff101114 : ink); break;
    case HpSolo: face(0xff3b78e0, s.on); mid(c, x, "S", r, fs, s.on ? 0xffffffff : ink); break;
    case HpVol: {
      hdrWell(c, th, r);
      const float v = (float)std::clamp(s.vol, 0.0, 1.0), l = r.left() + 4, sp = r.width() - 8, hx = l + v * sp, zx = l + 0.82f * sp;
      if (small) {  // a thin slider without the number
        c->drawRect(SkRect::MakeLTRB(l, cy - 1.25f, hx, cy + 1.25f), fillP(th.flat ? th.accent : withAlpha(th.accent, 0.8f)));
        c->drawRect(SkRect::MakeXYWH(hx - 1.5f, r.top() + 1.5f, 3, r.height() - 3), fillP(pageC(0xfff4f5f7)));
        break;
      }
      const double db = s.vol > 1e-6 ? 20 * std::log10(s.vol) : -99;
      char dv[16];
      std::snprintf(dv, sizeof dv, db <= -60 ? "-inf" : "%.1f", db);
      textAt(c, x, dv, r.left() + 6, cy + 4.2f, 12, pageC(0xffeef0f3), true);
      const SkColor hand = th.flat ? th.lab : pageC(0xfff4f5f7);
      if (std::fabs(zx - hx) > 4) c->drawLine(zx, r.top() + 4, zx, r.bottom() - 4, lineP(pageC(0xff4a4e56)));
      SkPathBuilder h;
      h.moveTo(hx - 4.5f, r.top() + 2); h.lineTo(hx + 4.5f, r.top() + 2); h.lineTo(hx + 1, r.top() + 7); h.lineTo(hx + 1, r.bottom() - 2);
      h.lineTo(hx - 1, r.bottom() - 2); h.lineTo(hx - 1, r.top() + 7); h.close();
      c->drawPath(h.detach(), fillP(hand));
      break;
    }
    case HpPan: {
      const float v = (float)std::clamp(s.pan, -1.0, 1.0);
      if (s.split) {  // two places: always a slider, a dial has one hand
        hdrWell(c, th, r);
        SplitPan::draw(c, x, r, s.sides, s.held);
        break;
      }
      if (pan == 0) {
        hdrWell(c, th, r);
        const float px = cx + v * (r.width() / 2 - 4);
        if (std::fabs(v) > 0.01f) c->drawRect(SkRect::MakeLTRB(std::min(cx, px), cy - 2, std::max(cx, px), cy + 2), fillP(th.flat ? th.accent : withAlpha(th.accent, 0.55f)));
        c->drawRect(SkRect::MakeXYWH(px - 0.75f, r.top() + 2, 1.5f, r.height() - 4), fillP(pageC(0xfff4f5f7)));
        break;
      }
      // a half circle (as tall as its row) or a small round knob; the lit arc runs from the middle to where the sound sits
      const bool half = pan == 1;
      const float rad = half ? std::min(r.width() / 2 - 2, r.height() - 3) : std::min(r.width(), r.height()) / 2 - 1;
      const float ox = cx, oy = half ? r.bottom() - 1.5f : cy, sweep = half ? 90.f : 135.f;
      const SkRect a = SkRect::MakeLTRB(ox - rad, oy - rad, ox + rad, oy + rad);
      SkPaint ap = lineP(pageC(0xff41454c), small ? 1.6f : 2.2f);
      ap.setAntiAlias(true);
      c->drawArc(a, 270 - sweep, sweep * 2, false, ap);
      ap.setColor(th.accent);
      if (std::fabs(v) > 0.01f) c->drawArc(a, 270, sweep * v, false, ap);
      const float an = (270 + sweep * v) * 3.14159265f / 180;
      SkPaint np = lineP(pageC(0xfff4f5f7), small ? 1.3f : 1.7f);
      np.setAntiAlias(true);
      c->drawLine(ox + std::cos(an) * rad * 0.25f, oy + std::sin(an) * rad * 0.25f, ox + std::cos(an) * rad, oy + std::sin(an) * rad, np);
      break;
    }
    case HpArm:
      face(0xffd8404a, s.on);
      c->drawCircle(cx, cy, small ? 2.6f : 3.6f, fillP(s.on && !s.na ? pageC(0xffffffff) : ink));
      break;
    case HpEdit: face(0, false); mid(c, x, "e", r, fs, ink); break;
    case HpRead: face(0xff2f9e57, s.on); mid(c, x, "R", r, fs, s.on && !bare ? 0xffffffff : ink); break;
    case HpWrite: face(0xffd8404a, s.on); poly({{-5, 4}, {-1.5f, 0}, {0.5f, 1.5f}, {5, -4}}); break;
    case HpLanes: {
      face(0xff4c6fd8, s.on);
      if (small) {  // the curve and the arrow; on the narrowest button both are smaller
        const bool wide = r.width() >= 19;
        const float k = wide ? 1 : 0.72f, dx = wide ? -4 : -3;
        poly({{dx - 5 * k, 4 * k}, {dx - 1 * k, -3 * k}, {dx + 2 * k, 1 * k}, {dx + 6 * k, -4 * k}});
        drawArrow(c, {r.right() - (wide ? 4.75f : 3.25f), cy}, wide ? 0.72f : 0.55f, s.arrow, lp);
        break;
      }
      const float ax = std::min(cx + 13.75f, r.right() - 4.75f), dx = -7;  // the arrow stays inside a narrower button
      poly({{dx - 5, 4}, {dx - 1, -3}, {dx + 2, 1}, {dx + 6, -4}});
      if (s.lanes > 0) mid(c, x, std::to_string(s.lanes), SkRect::MakeLTRB(cx, r.top(), ax - 2, r.height() + r.top()), fs, ink);
      drawArrow(c, {ax, cy}, 1, s.arrow, lp);
      break;
    }
    case HpFreeze:
      face(hdrOnColor(HpFreeze), s.on);
      for (int q = 0; q < 3; ++q) { const float an = 1.5707963f + q * 1.0471976f, dx = std::cos(an) * 5, dy = std::sin(an) * 5; poly({{-dx, -dy}, {dx, dy}}); }
      break;
    case HpByp: face(hdrOnColor(HpByp), s.on); mid(c, x, "FX", r, small ? 7 : 9, s.on ? 0xff101114 : ink); break;
    case HpOut: face(hdrOnColor(HpOut), s.on); poly({{-6, 0}, {2, 0}}); poly({{-1, -3.5f}, {2.5f, 0}, {-1, 3.5f}}); poly({{5.5f, -5}, {5.5f, 5}}); break;
    case HpSends: face(hdrOnColor(HpSends), s.on); poly({{5, -5}, {5, -0.5f}, {2, 2.5f}, {-5, 2.5f}}); poly({{-2, -0.5f}, {-5, 2.5f}, {-2, 5.5f}}); break;
    case HpColor: face(0, false); c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 5 * u, cy - 5 * u, cx + 5 * u, cy + 5 * u), 2, 2), fillP(s.color)); break;
    case HpPhase: face(hdrOnColor(HpPhase), s.on); lp.setColor(s.on ? 0xff101114 : ink); c->drawCircle(cx, cy, 4 * u, lp); poly({{-4.5f, 4.5f}, {4.5f, -4.5f}}); break;
    case HpMon: {  // headphones: lit orange = heard now (In, or Auto while it listens), an orange outline and an A = Auto that waits
      const SkColor orange = 0xfff0962f;
      face(orange, s.on);
      const SkColor col = s.on ? 0xff1b1004 : s.half ? orange : ink;
      lp.setColor(col);
      SkPathBuilder arc;
      arc.moveTo(P(-4, 1.5f));
      arc.lineTo(P(-4, 0));
      arc.arcTo(SkRect::MakeLTRB(cx - 4 * u, cy - 4 * u, cx + 4 * u, cy + 4 * u), 180, 180, false);
      arc.lineTo(P(4, 1.5f));
      c->drawPath(arc.detach(), lp);
      for (float ex : {-5.f, 2.6f}) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx + ex * u, cy + 1 * u, 2.4f * u, 3.8f * u), 0.8f, 0.8f), fillP(col));
      if (!s.half || s.on) break;
      if (!th.flat) {
        SkPaint rim = lineP(withAlpha(orange, 0.8f));
        rim.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 3, 3), rim);
      }
      mid(c, x, "A", SkRect::MakeLTRB(cx - 4 * u, cy - 1.5f * u, cx + 4 * u, cy + 5 * u), small ? 4.5f : 6.5f, orange);
      break;
    }
    case HpMono: face(hdrOnColor(HpMono), s.on); c->drawCircle(cx - 2.2f * u, cy, 3.4f * u, lp); c->drawCircle(cx + 2.2f * u, cy, 3.4f * u, lp); break;
    default: break;
  }
}

}  // namespace fn::ui
