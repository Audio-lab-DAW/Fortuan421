// Fortuan Native: Punch Card's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics9.cpp).
// The card itself: 16 columns, a row for each thing the tape head can be told (engine/core/dev_pcard.h). A click punches a hole
// or closes one, a pull goes on doing so along the way. While sound passes the column that plays is lit, and the mark under the
// card stands where the head reads. "Print" makes a card by chance; "Copy code" and "Paste code" pass one on as 22 signs.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

#include "devices/live_kit.h"
#include "devices/pic_tools.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kColumns = 16, kRows = 8;
constexpr const char* kSays[kRows] = {"Back 1", "Back 2", "Back 4", "Reverse", "Half speed", "Octave up", "Roll", "Silence"};
constexpr SkColor kPrint = 0xff4a3b22, kPale = 0xffb29a66, kHole = 0xff14110c, kNow = 0xfff7c768, kHot = 0xffc2410c;  // colour: a paper card and its print
using Holes = std::array<int, kColumns>;

Holes holesOf(const DeviceState& s) {
  Holes o{};
  auto it = s.nest.find("card");
  if (it != s.nest.end())
    for (size_t i = 0; i < kColumns && i < it->second.size(); ++i) {
      const fm::Value x = it->second.at(i);
      if (x.isNum()) o[i] = (int)clampd(x.num(), 0, 255);
    }
  return o;
}
void setHoles(DeviceState& s, const Holes& h) {
  std::vector<fm::Value> xs;
  for (int q : h) xs.push_back(fm::Value::num(q));
  s.nest["card"] = fm::makeArr(std::move(xs));
}

struct CardBox {
  SkRect card;
  float L, T, cw, rh;
  explicit CardBox(SkSize z) {
    card = SkRect::MakeLTRB(6, 6, z.width() - 6, z.height() - 16);
    L = card.left() + 68;
    T = card.top() + 18;
    cw = (card.right() - 8 - L) / kColumns;
    rh = (card.bottom() - 5 - T) / kRows;
  }
  SkPoint mid(int col, int row) const { return {L + cw * ((float)col + .5f), T + rh * ((float)row + .5f)}; }
  bool at(SkPoint p, int& col, int& row) const {
    if (p.x() < L || p.y() < T) return false;
    col = (int)((p.x() - L) / cw);
    row = (int)((p.y() - T) / rh);
    return col < kColumns && row < kRows;
  }
};

void column(SkCanvas* c, const PicArgs& a, const CardBox& G, int i, int holes, bool now) {
  if (now) c->drawRect(SkRect::MakeLTRB(G.L + G.cw * (float)i, G.T - 14, G.L + G.cw * (float)(i + 1), G.card.bottom() - 3), fill(kNow));
  if (i % 4 == 0) text(c, a, fmt("%d", i / 4 + 1), G.mid(i, 0).x(), G.T - 4, now ? kPrint : kPale, 9.5f, 1, true);
  for (int r = 0; r < kRows; ++r) {
    const SkPoint m = G.mid(i, r);
    const float w = std::min(9.f, G.cw * .56f), h = G.rh * .72f;
    if (holes >> r & 1) c->drawRect(SkRect::MakeXYWH(m.x() - w / 2, m.y() - h / 2, w, h), fill(now ? kHot : kHole));
    else text(c, a, fmt("%d", r), m.x(), m.y() + 3, now ? kPrint : kPale, 8.5f, 1);
  }
}

void pcardPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const CardBox G(z);
  const Holes h = holesOf(a.s);
  const SkRect& k = G.card;
  SkPathBuilder b;
  b.moveTo(k.left() + 16, k.top()).lineTo(k.right(), k.top()).lineTo(k.right(), k.bottom()).lineTo(k.left(), k.bottom()).lineTo(k.left(), k.top() + 16).close();
  c->drawPath(b.detach(), fill(a.col));
  int used = 0;
  for (int q : h) used |= q;
  for (int r = 0; r < kRows; ++r) text(c, a, kSays[r], k.left() + 8, G.mid(0, r).y() + 3.2f, used >> r & 1 ? kPrint : withAlpha(kPrint, .62f), 9.5f, 0, used >> r & 1);
  for (int i = 0; i < kColumns; ++i) column(c, a, G, i, h[(size_t)i], false);
}

bool pcardTold(const std::vector<float>& r) { return r.size() >= 6 && (r[4] > kQuiet || r[5] > kQuiet); }
void pcardMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 6) return;
  const CardBox G(z);
  const int now = std::clamp((int)r[0], 0, kColumns - 1);
  column(c, a, G, now, holesOf(a.s)[(size_t)now], true);
  // the head: where it reads, over the edge of the card it comes in at the other side; its point shows which way it runs
  const float at = r[0] - r[2], x = G.L + G.cw * (at - kColumns * std::floor(at / kColumns)), y = G.card.bottom() + 7, way = r[3] < 0 ? -1.f : 1.f;
  SkPathBuilder b;
  if (r[3] == 0) b.addRect(SkRect::MakeXYWH(x - 4, y - 1, 8, 2));
  else b.moveTo(x - 4 * way, y - 5).lineTo(x + 5 * way, y).lineTo(x - 4 * way, y + 5).close();
  c->drawPath(b.detach(), fill(r[2] > .02f || r[3] < 0 ? a.col : white(.45f)));
}

void pcardHandles(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}
bool pcardPress(const DeviceDef&, const DeviceState& st, SkSize z, SkPoint p, PicHandle& held) {
  const CardBox G(z);
  int col = 0, row = 0;
  if (!G.at(p, col, row)) return false;
  const int punch = holesOf(st)[(size_t)col] >> row & 1 ? 0 : 1;  // the first one says what the whole pull does
  auto was = std::make_shared<SkPoint>(p);
  held = handle("card", p.x(), p.y(), kTone, fmt("%s, column %d", kSays[row], col + 1), {"card"}, [G, punch, was](DeviceState& s, SkPoint to, SkPoint) {
    Holes h = holesOf(s);
    const SkPoint from = *was;
    const int n = 1 + (int)(std::max(std::fabs(to.x() - from.x()) / G.cw, std::fabs(to.y() - from.y()) / G.rh) * 2);  // a quick pull leaves none out
    for (int i = 0; i <= n; ++i) {
      const float t = (float)i / (float)n;
      int q = 0, r = 0;
      if (G.at({from.x() + (to.x() - from.x()) * t, from.y() + (to.y() - from.y()) * t}, q, r)) h[(size_t)q] = punch ? h[(size_t)q] | 1 << r : h[(size_t)q] & ~(1 << r);
    }
    *was = to;
    setHoles(s, h);
  });
  held.look = PicHandle::Box;
  held.box = SkRect::MakeXYWH(G.L + G.cw * (float)col, G.T + G.rh * (float)row, G.cw, G.rh);
  held.now = true;
  return true;
}

// ---- the buttons
const std::vector<PicTool> kCardTools = {kEarlier, kLater, {"rnd", "Print", "a new card, by chance"}, {"clr", "Blank", "closes every hole"},
                                         {"copy", "Copy code", "the card as 22 signs, to pass on"}, {"paste", "Paste code", "the card whose code was copied"}};
Holes printed() {  // a card by chance that still knows the beat: few holes on one and three, most at the end of a half
  Holes h{};
  for (int i = 0; i < kColumns; ++i) {
    const double likely = i % 4 == 0 ? .12 : i % 8 >= 5 ? .62 : .3;
    if (toolChance() >= likely) continue;
    const double what = toolChance();
    int q = what < .5 ? 1 << (int)(toolChance() * 3) : what < .66 ? 64 : what < .8 ? 8 : what < .9 ? 16 : what < .95 ? 128 : 32 | 1;
    if (toolChance() < .25 && q < 8) q |= toolChance() < .5 ? 32 : 64;
    h[(size_t)i] = q;
  }
  return h;
}
bool pcardTool(const DeviceDef&, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  Holes h = holesOf(s);
  if (id == "rnd") h = printed();
  else if (id == "clr") h = {};
  else if (id == "shl") std::rotate(h.begin(), h.begin() + 1, h.end());
  else if (id == "shr") std::rotate(h.begin(), h.end() - 1, h.end());
  else return false;
  setHoles(s, h);
  keys.push_back("card");
  return true;
}

// 16 columns of eight bits as 22 signs of six
constexpr char kSigns[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
constexpr const char* kStart = "punch:";
std::string pcardCode(const DeviceState& s) {
  std::string o = kStart;
  int bits = 0, n = 0;
  for (int q : holesOf(s)) {
    bits = bits << 8 | q;
    for (n += 8; n >= 6; n -= 6) o += kSigns[bits >> (n - 6) & 63];
    bits &= (1 << n) - 1;
  }
  return o + kSigns[bits << (6 - n) & 63];
}
bool pcardFromCode(DeviceState& s, const std::string& code, std::vector<std::string>& keys) {
  const size_t at = code.find(kStart);
  if (at == std::string::npos) return false;
  Holes h{};
  int bits = 0, n = 0;
  size_t col = 0;
  for (size_t i = at + 6; i < code.size() && col < kColumns; ++i) {
    const char* p = code[i] ? std::strchr(kSigns, code[i]) : nullptr;
    if (!p) return false;
    bits = bits << 6 | (int)(p - kSigns);
    if ((n += 6) >= 8) { n -= 8; h[col++] = bits >> n & 255; bits &= (1 << n) - 1; }
  }
  if (col < kColumns) return false;
  setHoles(s, h);
  keys.push_back("card");
  return true;
}
}  // namespace

void punchCardPics(std::map<std::string, InstPic>& o) {
  InstPic p{330, pcardPaint, pcardHandles};
  p.press = pcardPress;
  p.move = pcardMove;
  p.told = pcardTold;
  p.tools = &kCardTools;
  p.tool = pcardTool;
  p.code = pcardCode;
  p.fromCode = pcardFromCode;
  o["pcard"] = p;
}
}  // namespace fn::dev
