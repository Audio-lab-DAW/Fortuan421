// Fortuan Native: the room of the Mixer's Stage view (stage.h; docs/native-ui/mixer.md, "The Stage view").
#include "mixer/stage.h"
#include "core/ui/materials.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "core/ui/anim.h"
#include "../../dsp/al_stage_test.h"
#include "include/core/SkBBHFactory.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"
#include "song/shape.h"

namespace fn::ui {
using namespace strip;
using namespace stage;

namespace {
constexpr float kPadX = 10, kPartH = 22, kRow1 = 9, kRow2 = 35, kGroupGap = 12, kLaneRow = 18, kLaneName = 92, kFs = 11;
constexpr float kLanesH = 3 * kLaneRow + 6;
constexpr float kBallLo = 5, kBallHi = 36;       // a ball's radius on the screen, whatever the room
constexpr float kPools[2][2] = {{1.05f, .045f}, {.6f, .075f}};  // the light on the floor under a sound: how wide, how strong
constexpr double kGlideSec = 0.35;
constexpr SkColor kBg = 0xff0f1115, kFloor = 0xff1b1e25, kGrid = 0xff2a2e38, kLine = 0xff3a3f4b, kInk = 0xffececf1, kMut = 0xff8a8e9b;
constexpr SkColor kRecRed = 0xffff4b5a;

// the walls as they are painted: a wash and its lines, by the order of al::stage::wallMaterials (wood, concrete, curtains, glass)
struct WallLook { SkColor fill, line; float step; char kind; const char* say; };  // kind: v upright lines, g a grid, d slanted
constexpr WallLook kWalls[4] = {{0x38b07a42, 0x4ddeaa6e, .7f, 'v', "warm"},
                                {0x29969caa, 0x38c4cad8, 2.2f, 'g', "hard"},
                                {0x4d96304a, 0x57d66078, .32f, 'v', "soft"},
                                {0x1778c8ff, 0x61b0e4ff, 3, 'd', "bright"}};

SkPaint dashed(SkColor c, float w, float on, float off) {
  SkPaint p = strokeP(c, w);
  const SkScalar iv[2] = {on, off};
  p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
  return p;
}
float nameW(const std::string& s) { return Slider::nameRoom(s); }  // before fonts exist too
bool hits(const SkRect& r, SkPoint p) { return !r.isEmpty() && r.contains(p.x(), p.y()); }
void join(SkRect& a, const SkRect& b) { if (!b.isEmpty()) { if (a.isEmpty()) a = b; else a.join(b); } }
SkRect around(SkPoint q, float r) { return SkRect::MakeLTRB(q.x() - r, q.y() - r, q.x() + r, q.y() + r); }
}  // namespace

StagePane::StagePane(MixerPanel* p) : fP(p) {
  outset = 0;
  shrink(0);
}
StagePane::~StagePane() = default;

// ============================================================================================ what is in the room

float StagePane::k() const { return std::clamp(std::max(fDimW, fDimD) / 9, .8f, 2.6f); }

V3 StagePane::world(double x, double y, double z) const {
  const RoomSize r = sizeOf(fRoom);
  const double ex = r.open ? 0 : fRoom.ear.x * fDimW / r.w, ey = r.open ? 0 : fRoom.ear.y * fDimD / r.d;
  return {(float)(x + ex), (float)(z + al::stage::kEar), (float)(y + ey)};
}

int StagePane::itemOf(int track) const { return track >= 0 && track < (int)fOfTrack.size() ? fOfTrack[(size_t)track] : -1; }

// Every channel but the returns. A group that was put into the room as a whole stands for its channels.
void StagePane::gather() {
  song::Song* S = fP->song();
  ArrangeScreen* A = fP->screen();
  std::vector<Item> was = std::move(fBalls);
  fBalls.clear();
  fOfTrack.assign(S ? S->tracks.size() : 0, -1);
  if (!S) return;
  const fm::Value sp = S->space();
  fSpace = sp.get("on").boolean();
  fPhones = sp.get("out").str() == "headphones";
  fRoom = roomOf(*S);
  bool solo = false;
  for (const song::Track& t : S->tracks) solo |= t.solo;
  for (int i = 0; i < (int)S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[(size_t)i];
    if (t.kind == "return") continue;
    const bool in = fSpace && S->place(i).on;
    if (t.kind == "group" && !in) continue;
    bool covered = false;
    for (int g = i, n = 0; fSpace && n < 12 && !S->tracks[(size_t)g].grp.empty(); ++n) {
      g = S->trackIndex(S->tracks[(size_t)g].grp);
      if (g < 0) break;
      covered |= S->place(g).on;
    }
    if (covered) continue;
    Item b;
    for (Item& w : was) if (w.id == t.id) { b = std::move(w); w.id.clear(); break; }
    if (b.name != t.name) b.textW = 0;
    b.track = i;
    b.id = t.id;
    b.name = t.name;
    b.col = t.color;
    b.in = in;
    b.mute = t.mute;
    b.dim = !S->audible(i, solo);
    b.arm = A->armed(t.id);
    b.wide = (float)S->place(i).w;
    if (const fm::Value v = S->trackValue(i); !v.sameNode(b.of)) {
      b.of = v;
      b.mods = false;
      for (int a = 0; a < 3 && in; ++a) b.mods |= A->knobLook(axisPid(*S, i, a)).mod.any;
    }
    b.moves = in && (b.mods || hasMove(*S, i));
    fOfTrack[(size_t)i] = (int)fBalls.size();
    fBalls.push_back(std::move(b));
  }
}

double StagePane::axis(int track, int a) const {
  song::Song* S = fP->song();
  const ArrangeScreen* A = fP->screen();
  const std::string pid = axisPid(*S, track, a);
  const ArrangeScreen::KnobLook l = A->knobLook(pid);
  double n = l.mod.any && (l.mod.live || l.mod.shown) ? l.mod.now : A->knobNow(pid);
  if (n >= 0) return al::stage::laneToMetres(a, std::clamp(n, 0.0, 1.0));
  const song::Song::Spot s = S->place(track);
  return a == 0 ? s.x : a == 1 ? s.y : s.z;
}

V3 StagePane::standAt(const Item& b) const {
  song::Song* S = fP->song();
  const RoomSize r = sizeOf(fRoom);
  if (holding(b.track)) return b.in ? world(fDrag.hx, fDrag.hy, fDrag.hz) : world(fDrag.hx, fDrag.hy, .04 - al::stage::kEar);
  if (!b.in) {
    const Spot2 p = mixSpot(fP->panNow(b.track), fP->gainNow(b.track), r);
    return world(p.x, p.y, .04 - al::stage::kEar);
  }
  al::stage::Vec p;
  if (b.moves) p = {axis(b.track, 0), axis(b.track, 1), axis(b.track, 2)};
  else { const song::Song::Spot s = S->place(b.track); p = {s.x, s.y, s.z}; }
  fP->alongAt(b.track, p.x, p.y);  // its fader is in the hand
  if (r.open) p = {std::clamp(p.x, -r.w / 2.0, r.w / 2.0), std::clamp(p.y, -r.d / 2.0, r.d / 2.0), std::clamp(p.z, .1 - al::stage::kEar, (double)r.h)};
  else p = fRoom.inside(p);
  return world(p.x, p.y, p.z);
}

void StagePane::startGlide() {
  if (Tween::instant || !window() || hidden()) return;
  fGlide = true;
  fGlideT = now();
  animate();
}

void StagePane::aim(bool glide) {
  const RoomSize r = sizeOf(fRoom);
  const bool other = r.w != fDimW || r.d != fDimD || r.h != fDimH;
  if (glide && !Tween::instant && window() && !hidden()) {
    fFromW = fDimW; fFromD = fDimD; fFromH = fDimH;
    for (Item& b : fBalls) b.from = b.at;
    startGlide();
    return;
  }
  if (fGlide && !other) return;  // on their way: the glide looks where they go at every frame
  fDimW = r.w; fDimD = r.d; fDimH = r.h;
  if (other) fBack = nullptr;
  for (Item& b : fBalls) b.at = standAt(b);
}

// The lanes of the stretch that is shown, as a line on the floor. A path that goes round again and again is kept once, so
// that its dashes stay dashes.
static std::vector<V3> wayOf(const song::Song& S, int track, double a, double b, const std::function<V3(double, double)>& at) {
  std::vector<V3> out;
  const std::vector<song::Pt>* L[2] = {nullptr, nullptr};
  for (int i = 0; i < 2; ++i) {
    const std::string pid = axisPid(S, track, i);
    if (auto f = S.pauto.find(pid); f != S.pauto.end() && !f->second.empty() && !S.laneOff(pid)) L[i] = &f->second;
  }
  if (!L[0] && !L[1]) return out;
  const song::Song::Spot s = S.place(track);
  const double rest[2] = {s.x, s.y};
  constexpr int n = 192;
  std::vector<std::pair<double, double>> q;
  for (int i = 0; i <= n; ++i) {
    const double t = a + (b - a) * i / n;
    double v[2];
    for (int k = 0; k < 2; ++k) v[k] = L[k] ? al::stage::laneToMetres(k, song::ptsAt(*L[k], t, .5)) : rest[k];
    q.push_back({v[0], v[1]});
  }
  size_t keep = q.size();
  for (size_t lag = 8; lag * 2 <= q.size(); ++lag) {
    bool same = true;
    for (size_t i = 0; same && i + lag < q.size(); ++i) same = std::hypot(q[i].first - q[i + lag].first, q[i].second - q[i + lag].second) < .12;
    if (same) { keep = lag + 1; break; }
  }
  for (size_t i = 0; i < keep; ++i) out.push_back(at(q[i].first, q[i].second));
  return out;
}

void StagePane::place(float w, float h) {
  if (w != fW || h != fH) fBack = nullptr;
  fW = w;
  fH = h;
  width(w).height(h);
  sync();
}

void StagePane::sync() {
  if (hidden() || fW <= 0) return;
  song::Song* S = fP->song();
  const bool space = fSpace;
  const int room = fRoom.room, wall = fRoom.wall, was = fPicked;
  gather();
  if (!S) { fBack = fLanePic = nullptr; invalidate(); return; }
  fPicked = fP->pickedSound();
  fPickedId = fPicked >= 0 ? S->tracks[(size_t)fPicked].id : "";
  if (!S->value().get("tracks").sameNode(fTracksOf) || !S->value().get("space").sameNode(fSpaceOf)) {
    fTracksOf = S->value().get("tracks");
    fSpaceOf = S->value().get("space");
    fPlaceNow = fSpace ? stage::placeNow(*S) : -1;
  }
  const bool glide = std::exchange(fWantGlide, false);
  const bool other = space != fSpace || room != fRoom.room || wall != fRoom.wall;
  if (other) fBack = nullptr;
  aim(glide || (room != fRoom.room && space == fSpace));
  range(fLaneA, fLaneB);
  for (Item& b : fBalls) b.path = b.moves ? wayOf(*S, b.track, fLaneA, fLaneB, [&](double x, double y) { return world(x, y, .02 - al::stage::kEar); }) : std::vector<V3>{};
  fLanePic = nullptr;
  if ((fDraw || fRecord) && (was != fPicked || itemOf(fPicked) < 0 || !fBalls[(size_t)itemOf(fPicked)].in)) fDraw = fRecord = false;
  layBars();
  look();
  project();
  invalidate();
}

// ============================================================================================ the picture's geometry

void StagePane::look() {
  if (fView.isEmpty()) return;
  const MixerOpts& o = fP->opts;
  const int v = std::clamp(o.stCam, 0, 2);
  const bool in = v == RoomCam::Inside;
  const SkRect box = in ? SkRect::MakeLTRB(fView.left(), fTop, fView.right(), fView.bottom())
                        : SkRect::MakeLTRB(fView.left() + 20, fTop + 8, fView.right() - 20, std::max(fTop + 30, fView.bottom() - 26));
  fCam.set((RoomCam::View)v, in ? fInYaw : o.stYaw, in ? fInPitch : o.stPitch, o.stZoom, fDimW, fDimD, fDimH, box, world(0, 0, 0));
}

void StagePane::moveAll() {
  fBack = nullptr;
  look();
  project();
  invalidate(fView);
}

// Where each ball, its shadow and its name are on the screen. What moved is drawn again: where it was and where it is.
void StagePane::project() {
  if (fView.isEmpty() || !window()) return;
  const Ctx x{window()->theme(), window()->text(), now()};
  int many = 0;
  for (const Item& b : fBalls) many += b.in;
  const float K = k(), Ks = std::min(K, 1.35f) * std::clamp(std::sqrt(9.f / std::max(1, many)), .55f, 1.f);  // many sounds: smaller balls
  SkRect dirty = SkRect::MakeEmpty();
  auto bounds = [&](V3 c, float r) {  // of a circle on the floor
    SkPath p;
    return fCam.face(p, RoomCam::ring(c, r, 16)) ? p.getBounds() : SkRect::MakeEmpty();
  };
  struct Lab { int i; float x, y, alt, w; int first; float dist; bool you; };
  std::vector<Lab> labs;
  for (int i = 0; i < (int)fBalls.size(); ++i) {
    Item& b = fBalls[(size_t)i];
    const SkPoint q0 = b.q;
    const float rad0 = b.rad;
    const SkRect box0 = b.box, disc0 = b.disc;
    const bool picked = b.track == fPicked;
    b.box = b.disc = SkRect::MakeEmpty();
    b.seen = fCam.at(b.at, b.q, &b.depth);
    if (b.seen) {
      b.footSeen = fCam.at({b.at.x, 0, b.at.z}, b.foot);
      if (!b.in) {
        b.rad = std::clamp(fCam.size(K * .34f, b.depth), kBallLo, kBallHi);
        b.disc = bounds(b.at, .48f * K).makeOutset(1.5f, 1.5f);
        b.box = bounds(b.at, .64f * K).makeOutset(2, 2);
      } else {
        b.rad = std::clamp(fCam.size(Ks * (.24f + b.wide * .26f), b.depth), kBallLo, kBallHi);
        b.disc = around(b.q, b.rad * 1.75f + 1.5f);
        b.box = around(b.q, b.rad + 8);
        if (b.footSeen) join(b.box, around(b.foot, 2));
        join(b.box, bounds({b.at.x, .01f, b.at.z}, kPools[0][0] * K));
      }
      if (b.textW <= 0) b.textW = std::min(150.f, txtW(x, b.name, kFs));
      const float side = b.in ? 0 : fCam.size(K * .5f, b.depth) + 5 + b.textW / 2;
      labs.push_back({i, b.q.x() + side, b.in ? b.q.y() - b.rad - 6 : b.q.y() + 5, b.in ? b.q.y() + b.rad + 14 : b.q.y() + 18, b.textW, picked ? 0 : fHot == Hit{Ball, i} ? 1 : 3, b.depth, false});
    }
    if (q0 != b.q || rad0 != b.rad || box0 != b.box) { join(dirty, box0); join(dirty, disc0); join(dirty, b.box); join(dirty, b.disc); }
  }
  fOrder.resize(fBalls.size());
  for (size_t i = 0; i < fOrder.size(); ++i) fOrder[i] = (int)i;
  std::stable_sort(fOrder.begin(), fOrder.end(), [&](int a, int b) { return fBalls[(size_t)a].depth > fBalls[(size_t)b].depth; });
  // the listener
  const SkRect you0 = fYou;
  fYou = SkRect::MakeEmpty();
  if (SkPoint q; fP->opts.stCam != RoomCam::Inside) {
    const V3 e = world(0, 0, 0);
    float z;
    if (fCam.at({e.x, .55f * K, e.z}, q, &z)) labs.push_back({-1, q.x(), q.y() + std::max(5.f, fCam.size(.22f * K, z)) + 14, q.y() - std::max(5.f, fCam.size(.22f * K, z)) - 5, txtW(x, "you", kFs), 2, 0, true});
  }
  // the names stand clear of each other: the picked one first, the one under the pointer, the listener's, then the near ones.
  // One that finds no free place is not written: the pointer on its ball shows it
  std::stable_sort(labs.begin(), labs.end(), [](const Lab& a, const Lab& b) { return a.first != b.first ? a.first < b.first : a.dist < b.dist; });
  constexpr float lh = 14;
  std::vector<SkRect> placed;
  for (Lab& l : labs) {
    auto at = [&](float y) { return SkRect::MakeLTRB(l.x - l.w / 2 - 2, y - lh + 3, l.x + l.w / 2 + 2, y + 3); };
    auto taken = [&](float y) { const SkRect r = at(y); for (const SkRect& p : placed) if (SkRect::Intersects(r, p)) return true; return false; };
    float y = l.first < 3 ? l.y - lh < fTop ? l.alt : l.y : 0;
    for (const float t : {l.y, l.alt, l.y - lh, l.alt + lh}) if (!taken(t) && t - lh > fTop) { y = t; break; }
    const SkRect r = y > 0 ? at(y) : SkRect::MakeEmpty();
    if (y > 0) placed.push_back(r);
    if (l.you) { fYou = r; continue; }
    Item& b = fBalls[(size_t)l.i];
    if (b.label != r) { join(dirty, b.label); join(dirty, r); b.label = r; }
  }
  if (fYou != you0) { join(dirty, you0); join(dirty, fYou); }
  echoes(dirty);
  testMoved();
  if (!dirty.isEmpty() && dirty.intersect(fView)) invalidate(dirty);
}

// The first echoes of the picked sound: from it to the wall and on to the ears
void StagePane::echoes(SkRect& dirty) {
  const SkRect was = fEchoBox;
  const bool had = !fEcho.empty();
  fEcho.clear();
  fEchoBox = SkRect::MakeEmpty();
  const int i = itemOf(fPicked);
  if (fP->opts.stEcho && fSpace && !fRoom.open && i >= 0 && !fGlide && fBalls[(size_t)i].in) {
    const V3 e = world(0, 0, 0), from = fBalls[(size_t)i].at, p = from - e;
    for (int w = 0; w < 6; ++w) {
      al::stage::Vec t;
      if (!fRoom.firstEcho({p.x, p.z, p.y}, w, t)) continue;
      const V3 m = world(t.x, t.y, t.z);
      Echo q;
      fCam.lines(q.way, {from, m, e});
      q.seen = fCam.at(m, q.at);
      q.flat = w >= 4;
      join(fEchoBox, q.way.getBounds().makeOutset(1.5f, 1.5f));
      if (q.seen) join(fEchoBox, around(q.at, 4));
      fEcho.push_back(std::move(q));
    }
  }
  if ((!had && fEcho.empty()) || was == fEchoBox) return;
  join(dirty, was);
  join(dirty, fEchoBox);
}

// ============================================================================================ the bars over the room

namespace {
struct Row { StagePane::What what; std::string word; std::vector<std::string> names; int at; bool chip = false; bool show = true; };
float blockW(const std::string& s) { return nameW(s) + 14; }
float rowW(const Row& r) {
  if (!r.show) return 0;
  const float w = r.word.empty() ? 0 : nameW(r.word) + 6;
  if (r.chip) return w + blockW(r.at >= 0 && r.at < (int)r.names.size() ? r.names[(size_t)r.at] : "By hand") + 12;
  float s = w;
  for (const std::string& n : r.names) s += blockW(n) + 2;
  return s - 2;
}
std::vector<std::string> roomNames() { int n; const auto* R = al::stage::rooms(n); std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(R[i].name); return v; }
std::vector<std::string> wallNames() { int n; const auto* M = al::stage::wallMaterials(n); std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(M[i].name); return v; }
std::vector<std::string> placeNames() { std::vector<std::string> v; for (int i = 0; i < kPlaces; ++i) v.push_back(placeName(i)); return v; }
std::vector<std::string> testNames() { int n; const auto* T = al::stage::testSounds(n); std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(T[i].name); return v; }
const std::vector<std::string> kCams = {"Outside", "Inside", "Top"};
}  // namespace

void StagePane::layBars() {
  fParts.clear();
  const float lanes = fSpace && fH >= 250 ? kLanesH : 0;
  fView = SkRect::MakeLTRB(1, 1, fW - 1, fH - 1 - lanes);
  fLanes = lanes > 0 ? SkRect::MakeLTRB(1, fH - 1 - lanes, fW - 1, fH - 1) : SkRect::MakeEmpty();
  const float R = fW - kPadX, avail = R - kPadX;
  auto put = [&](What w, int i, float x, float y, float width, std::string text, Part::Kind kind) { fParts.push_back({w, i, SkRect::MakeXYWH(x, y, width, kPartH), std::move(text), kind}); };
  auto lay = [&](const Row& r, float x, float y) {
    if (!r.show) return;
    if (!r.word.empty()) { put(r.what, -2, x, y, nameW(r.word) + 6, r.word, Part::Word); x += nameW(r.word) + 6; }
    if (r.chip) { put(r.what, -1, x, y, rowW(r) - (r.word.empty() ? 0 : nameW(r.word) + 6), r.at >= 0 && r.at < (int)r.names.size() ? r.names[(size_t)r.at] : "By hand", Part::Chip); return; }
    for (size_t i = 0; i < r.names.size(); ++i) { const float w = blockW(r.names[i]); put(r.what, (int)i, x, y, w, r.names[i], Part::Block); x += w + 2; }
  };
  // ---- the first row: Space, the rooms, and where one looks from
  const float sw = nameW("Space") + 22, zw = 2 * kPartH + 2;
  Row rooms{RoomB, "", roomNames(), fRoom.room}, cams{CamB, "", kCams, std::clamp(fP->opts.stCam, 0, 2)};
  bool zoomB = true;
  auto need1 = [&] { return sw + kGroupGap + rowW(rooms) + kGroupGap + rowW(cams) + (zoomB ? 6 + zw : 0); };
  if (need1() > avail) rooms.chip = true;
  if (need1() > avail) cams.chip = true;
  if (need1() > avail) zoomB = false;
  if (need1() > avail) rooms.show = false;
  put(SpaceSw, -1, kPadX, kRow1, sw, "Space", Part::Tick);
  lay(rooms, kPadX + sw + kGroupGap, kRow1);
  float x = R;
  if (zoomB) { put(ZoomB, 1, x - kPartH, kRow1, kPartH, "+", Part::Block); put(ZoomB, -1, x - 2 * kPartH - 2, kRow1, kPartH, "\xE2\x88\x92", Part::Block); x -= zw + 6; }
  lay(cams, x - rowW(cams), kRow1);
  fTop = kRow1 + kPartH + 4;
  if (!fSpace) return;
  // ---- the second: the walls, the ready-made placements, the first echoes
  const float ew = nameW("Echoes") + 22;
  Row walls{WallB, "Walls", wallNames(), fRoom.wall}, places{PlaceB, "Place", placeNames(), fPlaceNow};
  walls.show = !fRoom.open;
  bool echo = !fRoom.open;
  auto need2 = [&] { return rowW(walls) + (walls.show ? kGroupGap : 0) + rowW(places) + (echo ? kGroupGap + ew : 0); };
  if (need2() > avail) places.chip = true;
  if (need2() > avail) walls.chip = true;
  if (need2() > avail) echo = false;
  if (need2() > avail) walls.show = false;
  x = kPadX;
  lay(walls, x, kRow2);
  if (walls.show) x += rowW(walls) + kGroupGap;
  lay(places, x, kRow2);
  if (echo) put(EchoSw, -1, x + rowW(places) + kGroupGap, kRow2, ew, "Echoes", Part::Tick);
  fTop = kRow2 + kPartH + 4;
  // ---- in the lower right corner: a sound of the room's own, to hear it without the song
  if (fView.bottom() - fTop < 90) return;
  const std::vector<std::string> snd = testNames();
  const std::string name = snd[(size_t)std::clamp(fTestSound, 0, (int)snd.size() - 1)];
  const float tw = nameW("Test sound") + 26, cw = blockW(name) + 12, rw = nameW("Goes round") + 22, y = fView.bottom() - kPartH - 7;
  float left = R - tw;
  const bool all = avail >= tw + cw + rw + 10;
  if (all) {
    left = R - rw;
    put(RoundSw, -1, left, y, rw, "Goes round", Part::Tick);
    left -= cw + 8;
    put(TestPick, -1, left, y, cw, name, Part::Chip);
    left -= tw + 2;
  }
  put(TestB, -1, left, y, tw, "Test sound", Part::Block);
}

SkRect StagePane::partRect(What w, int i) const {
  if (w == Lane) return fLanes.isEmpty() || i < 0 || i > 2 ? SkRect::MakeEmpty() : SkRect::MakeXYWH(fLanes.left(), fLanes.top() + 3 + i * kLaneRow, fLanes.width(), kLaneRow);
  if (w == TestBall) return fTestBox;
  if (w == Ball) return i >= 0 && i < (int)fBalls.size() ? around(fBalls[(size_t)i].q, fBalls[(size_t)i].rad + 7) : SkRect::MakeEmpty();
  for (const Part& p : fParts) if (p.what == w && p.i == i) return p.r;
  return SkRect::MakeEmpty();
}

StagePane::Seen StagePane::seen(int track) const {
  Seen s;
  const int i = itemOf(track);
  if (i < 0) return s;
  const Item& b = fBalls[(size_t)i];
  return {b.track, b.in, b.moves, b.q, b.rad, b.lv, b.label};
}

// ============================================================================================ while it plays

void StagePane::range(double& a, double& b) const {
  song::Song* S = fP->song();
  a = 0;
  b = 16;
  if (!S) return;
  bool loop = false;
  double la = 0, lb = 0;
  if (fP->screen()->loopNow(loop, la, lb) && loop && lb > la + .01) { a = la; b = lb; return; }
  const int bars = std::max(4, 2 * pathBars());
  const int bar = S->sigs.pos(std::max(0.0, fP->screen()->playBeat())).bar, first = bar / bars * bars;
  a = S->sigs.barStart(first);
  b = std::max(a + 1, S->sigs.barStart(first + bars));
}

void StagePane::moved(int track) {
  const int i = itemOf(track);
  if (hidden() || i < 0 || fGlide) return;
  fBalls[(size_t)i].at = standAt(fBalls[(size_t)i]);
  project();
  if (const SkRect r = radar(); !r.isEmpty()) invalidate(r);
}

void StagePane::playheadMoved() {
  if (hidden() || fLanes.isEmpty()) return;
  double a, b;
  range(a, b);
  if (a != fLaneA || b != fLaneB) { sync(); return; }  // the next page
  const float x0 = fLanes.left() + kLaneName, x1 = fLanes.right() - 8;
  if (fPlay.moved(this, x0 + (x1 - x0) * (fP->screen()->playBeat() - a) / (b - a), x0, x1)) overlayMoved();
}

bool StagePane::step() {
  if (hidden() || fView.isEmpty()) return false;
  const bool plays = fP->screen()->playing();
  if (fDrag.kind == Drag::Take && plays) takeStep();
  bool falling = false, moved = false;
  for (Item& b : fBalls) {
    const float v = std::min(1.f, fP->levelNow(b.track) * 1.2f);
    b.lv = v >= b.lv ? v : b.lv + (v - b.lv) * .35f;
    if (b.lv < .004f) b.lv = 0;
    falling |= b.lv > 0;
    if (b.seen && !b.dim && (std::fabs(b.lv - b.shown) >= 1 / 28.f || (b.lv == 0 && b.shown > 0))) {
      const float big = std::max(b.lv, b.shown);
      b.shown = b.lv;
      invalidate(b.in ? around(b.q, b.rad * (1.25f + .7f * big) + 1.5f) : b.disc);
    }
    if (!fGlide && plays && b.moves && !holding(b.track)) {
      const V3 p = standAt(b);
      if (length(p - b.at) > .004f) { b.at = p; moved = true; }
    }
  }
  if (moved) { project(); if (const SkRect r = radar(); !r.isEmpty()) invalidate(r); }
  playheadMoved();
  return falling && !plays;
}

void StagePane::stopped() {
  if (hidden() || fGlide) return;
  bool moved = false;
  for (Item& b : fBalls)
    if (b.moves && !holding(b.track)) {
      const V3 p = standAt(b);
      if (length(p - b.at) > .004f) { b.at = p; moved = true; }
    }
  if (moved) { project(); invalidate(fView); }
  playheadMoved();
}

bool StagePane::tick(double t) {
  if (hidden()) { fGlide = false; return false; }
  bool more = false;
  if (fGlide) {
    const float u = (float)std::clamp((t - fGlideT) / kGlideSec, 0.0, 1.0), e = easeOut(u);
    const RoomSize r = sizeOf(fRoom);
    fGlide = u < 1;
    fDimW = fFromW + (r.w - fFromW) * e;
    fDimD = fFromD + (r.d - fFromD) * e;
    fDimH = fFromH + (r.h - fFromH) * e;
    for (Item& b : fBalls) b.at = fGlide ? between(b.from, standAt(b), e) : standAt(b);
    moveAll();
    more = fGlide;
  }
  if (fTest && fTestRound) {
    if (fTestT < 0 || t < fTestT || t - fTestT >= 1 / 31.0) { fTestT = t; testMoved(); }
    more = true;
  }
  return more;
}

void StagePane::stilled() {  // hidden, whatever hid it: nothing glides on behind it, and the test sound stops
  setTest(false);
  fGlide = false;
  fTestT = -1;
}

void StagePane::close() {
  if (fDrag.kind != Drag::None) letGo();
  fDraw = fRecord = false;
  if (fTest) setTest(false);
}

void StagePane::themeChanged() {
  fBack = fLanePic = nullptr;
  for (Item& b : fBalls) b.textW = 0;
}

// ============================================================================================ drawing

void StagePane::drawBack(SkCanvas* c) const {
  const float w = fDimW / 2, d = fDimD / 2, h = fDimH;
  const bool inside = fP->opts.stCam == RoomCam::Inside, top = fP->opts.stCam == RoomCam::Top, box = fSpace && !fRoom.open;
  const std::vector<V3> floor{{-w, 0, -d}, {w, 0, -d}, {w, 0, d}, {-w, 0, d}};
  const SkColor line = pageC(kLine), grid = pageC(kGrid);
  SkPath fl;
  if (fCam.face(fl, floor)) c->drawPath(fl, fillP(pageC(kFloor)));
  const float step = std::max(fDimW, fDimD) > 16 ? 2.f : 1.f;
  SkPath g;
  for (float x = std::ceil(-w / step) * step; x <= w; x += step) fCam.line(g, {x, 0, -d}, {x, 0, d});
  for (float z = std::ceil(-d / step) * step; z <= d; z += step) fCam.line(g, {-w, 0, z}, {w, 0, z});
  c->drawPath(g, strokeP(grid, .6f));
  const V3 wl[4][2] = {{{-w, 0, -d}, {w, 0, -d}}, {{w, 0, -d}, {w, 0, d}}, {{w, 0, d}, {-w, 0, d}}, {{-w, 0, d}, {-w, 0, -d}}};
  const V3 up{0, h, 0};
  if (box && !top) {
    const WallLook& m = kWalls[std::clamp(fRoom.wall, 0, 3)];
    if (SkPath p; inside && fCam.face(p, {floor[0] + up, floor[1] + up, floor[2] + up, floor[3] + up})) c->drawPath(p, fillP(withAlpha(mix(pageC(kGrid), pageC(kFloor), .5f), .5f)));
    const float mid = fCam.cam({0, h / 2, 0}).z;
    int order[4] = {0, 1, 2, 3};
    auto depth = [&](int i) { return fCam.cam(between(wl[i][0], wl[i][1], .5f) + V3{0, h / 2, 0}).z; };
    std::sort(order, order + 4, [&](int a, int b) { return depth(a) > depth(b); });
    for (int i : order) {
      const V3 a = wl[i][0], b = wl[i][1];
      const bool behind = inside || depth(i) > mid;
      SkPath p;
      if (!fCam.face(p, {a, b, b + up, a + up})) continue;
      if (behind) c->drawPath(p, fillP(m.fill));
      c->drawPath(p, strokeP(withAlpha(line, behind ? 1.f : .35f)));
      if (!behind) continue;
      const float len = length(b - a), st = std::max(m.step, len / 30);
      SkPath q;
      if (m.kind != 'd') for (float s = st / 2; s < len; s += st) { const V3 o = between(a, b, s / len); fCam.line(q, o, o + up); }
      if (m.kind == 'g') for (float y = st; y < h; y += st) fCam.line(q, a + V3{0, y, 0}, b + V3{0, y, 0});
      if (m.kind == 'd')
        for (float s = -h; s < len; s += st) {
          V3 o = between(a, b, std::clamp(s / len, 0.f, 1.f)), e = between(a, b, std::clamp((s + h) / len, 0.f, 1.f));
          o.y = s < 0 ? -s : 0;
          e.y = s + h > len ? len - s : h;
          fCam.line(q, o, e);
        }
      c->drawPath(q, strokeP(m.line, .7f));
    }
  } else if (!fSpace && !top) {  // no room: only its outline, as a picture frame for pan and level
    SkPath q;
    for (const auto& s : wl) { fCam.line(q, s[0], s[0] + up); fCam.line(q, s[0] + up, s[1] + up); }
    c->drawPath(q, dashed(line, 1, 3, 5));
  }
  SkPath edge;
  fCam.lines(edge, floor, true);
  c->drawPath(edge, strokeP(line, 1.2f));
  if (fSpace && !fl.isEmpty()) {  // how far away: a ring every two steps of the grid
    c->save();
    c->clipPath(fl, true);
    const V3 e = world(0, 0, 0);
    for (float r = step * 2; r < std::max(w, d) * 1.5f; r += step * 2) { SkPath q; fCam.lines(q, RoomCam::ring({e.x, .01f, e.z}, r, 48), true); c->drawPath(q, strokeP(grid)); }
    c->restore();
  }
}

void StagePane::drawBall(SkCanvas* c, const Ctx& x, const Item& b) const {
  SkRect all = b.box;
  join(all, b.disc);
  if (c->quickReject(all)) return;
  const float K = k(), al = b.dim ? .28f : 1.f, lv = b.dim ? 0 : b.shown;
  const bool picked = b.track == fPicked;
  if (!b.in) {
    SkPath p;
    if (fCam.face(p, RoomCam::ring(b.at, (.34f + lv * .14f) * K, 32))) {
      c->drawPath(p, fillP(withAlpha(b.col, (.3f + .6f * lv) * al)));
      c->drawPath(p, strokeP(withAlpha(b.col, al), 1.4f));
    }
    if (picked) if (SkPath r; fCam.face(r, RoomCam::ring(b.at, .62f * K, 32))) c->drawPath(r, strokeP(x.th.accent, 1.6f));
  } else {
    if (SkPath s; fCam.face(s, RoomCam::ring({b.at.x, .01f, b.at.z}, .3f * K, 24))) c->drawPath(s, fillP(withAlpha(SK_ColorBLACK, .4f)));
    if (b.footSeen) c->drawLine(b.foot, b.q, strokeP(withAlpha(b.col, .7f * al)));
    if (!b.dim) c->drawCircle(b.q, b.rad * (1.2f + lv * .55f), fillP(withAlpha(b.col, .1f + .16f * lv)));
    // two flat tones: the ball, and the part of it that looks up
    c->drawCircle(b.q, b.rad, fillP(withAlpha(mix(b.col, SK_ColorBLACK, .72f), al)));
    c->drawCircle(b.q.x() - b.rad * .1f, b.q.y() - b.rad * .14f, b.rad * .82f, fillP(withAlpha(b.col, al)));
    if (picked) c->drawCircle(b.q, b.rad + 5, strokeP(x.th.accent, 1.6f));
  }
  if (b.arm) c->drawCircle(b.q, b.rad + 2, strokeP(kRecRed, 1.4f));
  if (b.mute) drawTxt(c, x, "M", b.q.x(), b.q.y() + 3.8f, 10.5f, pageC(kInk), 20, true, false, true);
}

void StagePane::drawHead(SkCanvas* c, const Ctx& x) const {
  if (fP->opts.stCam == RoomCam::Inside) return;
  const float K = k();
  const V3 e = world(0, 0, 0), h{e.x, .55f * K, e.z};
  SkPoint q, n, f;
  float z;
  if (!fCam.at(h, q, &z)) return;
  const float r = std::max(5.f, fCam.size(.22f * K, z));
  const SkColor ink = pageC(kInk);
  if (fCam.at({h.x, 0, h.z}, f)) c->drawLine(f, q, strokeP(pageC(kMut)));
  if (fCam.at({h.x, h.y, h.z + .46f * K}, n)) {  // the nose: which way the listener looks
    const float a = std::atan2(n.y() - q.y(), n.x() - q.x());
    SkPath p;
    p.moveTo(n);
    p.lineTo(q.x() + r * std::cos(a + 1.1f), q.y() + r * std::sin(a + 1.1f));
    p.lineTo(q.x() + r * std::cos(a - 1.1f), q.y() + r * std::sin(a - 1.1f));
    p.close();
    c->drawPath(p, fillP(ink));
  }
  c->drawCircle(q, r, fillP(ink));
  if (fSpace && fPhones) c->drawArc(around(q, r + 2.5f), 198, 144, false, strokeP(x.th.accent, 2));
}

void StagePane::drawEchoes(SkCanvas* c) const {
  const int i = itemOf(fPicked);
  if (i < 0 || fEcho.empty() || c->quickReject(fEchoBox)) return;
  const SkColor col = fBalls[(size_t)i].col;
  for (const Echo& q : fEcho) {
    c->drawPath(q.way, dashed(withAlpha(col, q.flat ? .3f : .55f), 1, 2, 4));
    if (q.seen) c->drawCircle(q.at, 2.4f, fillP(withAlpha(col, .9f)));
  }
}

// Standing inside, a small map shows where one looks
SkRect StagePane::radar() const {
  if (fP->opts.stCam != RoomCam::Inside || fView.height() < 220 || fView.width() < 260) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH(fView.right() - 89, fView.bottom() - 77 - (fSpace ? kPartH + 18.f : 12.f), 78, 78);
}
void StagePane::drawRadar(SkCanvas* c, const Ctx& x) const {
  const SkRect at = radar();
  if (at.isEmpty() || c->quickReject(at)) return;
  const float cx = at.centerX(), cy = at.centerY(), r = at.width() / 2 - 1, s = r / (std::max(fDimW, fDimD) / 2);
  c->drawCircle(cx, cy, r, fillP(withAlpha(pageC(kBg), .85f)));
  c->drawCircle(cx, cy, r, strokeP(pageC(kLine)));
  const float a = -1.5707963f + fInYaw;
  SkPath p;
  p.moveTo(cx, cy);
  for (int i = 0; i <= 12; ++i) { const float t = a - .6f + 1.2f * (float)i / 12; p.lineTo(cx + r * std::cos(t), cy + r * std::sin(t)); }
  p.close();
  c->drawPath(p, fillP(withAlpha(x.th.accent, .22f)));
  for (const Item& b : fBalls) {
    const float dx = b.at.x * s, dy = -b.at.z * s;
    if (dx * dx + dy * dy <= r * r) c->drawCircle(cx + dx, cy + dy, b.track == fPicked ? 3.4f : 2.2f, fillP(withAlpha(b.col, b.dim ? .4f : 1.f)));
  }
  c->drawCircle(cx, cy, 2.6f, fillP(pageC(kInk)));
}

std::string StagePane::hintText() const {
  if (fDraw) return "Draw the path on the floor now.";
  if (fRecord) return "Recording: drag the sound through the room.";
  if (!fSpace) return "Space is off. Drag a sound: sideways is its pan, nearer is louder.";
  if (fP->opts.stCam == RoomCam::Inside) return "You stand in the room. Drag to look around, drag a sound to move it.";
  if (fP->opts.stCam == RoomCam::Top) return "Drag a sound to move it.";
  return "Drag the room to turn it, drag a sound to move it.";
}

bool StagePane::chosen(const Part& p) const {
  if (p.kind != Part::Block) return false;
  switch (p.what) {
    case RoomB: return fSpace && p.i == fRoom.room;
    case WallB: return p.i == fRoom.wall;
    case PlaceB: return p.i == fPlaceNow;
    case CamB: return p.i == fP->opts.stCam;
    case TestB: return fTest;
    default: return false;
  }
}

void StagePane::drawBars(SkCanvas* c, const Ctx& x, Lit& lit) const {
  const Theme& th = x.th;
  for (const Part& p : fParts) {
    if (c->quickReject(p.r)) continue;
    const bool hot = fHot == Hit{p.what, p.i};
    const float base = p.r.centerY() + 3.9f;
    if (p.kind == Part::Word) { drawTxt(c, x, p.text, p.r.left(), base, kFs, pageC(kMut)); continue; }
    if (p.kind == Part::Tick) {
      const bool set = p.what == SpaceSw ? fSpace : p.what == EchoSw ? fP->opts.stEcho : fTestRound;
      drawTick(c, th, SkRect::MakeXYWH(p.r.left(), p.r.centerY() - 7, 14, 14), set ? 1.f : 0.f, hot);
      drawTxt(c, x, p.text, p.r.left() + 20, base, kFs, set || hot ? pageC(kInk) : pageC(0xffb9bcc8));
      continue;
    }
    const bool set = chosen(p);
    lit.button(p.r, {.on = set, .hot = hot});
    const SkColor ink = set ? th.onAccent : th.btnInk;
    if (p.kind == Part::Chip) {
      drawTxt(c, x, p.text, p.r.left() + 8, base, kFs, ink);
      tri(c, p.r.right() - 9, p.r.centerY(), 3, true, ink);
    } else if (p.what == TestB) {
      const float ax = p.r.left() + 13, ay = p.r.centerY();
      if (fTest) c->drawRect(SkRect::MakeXYWH(ax - 4, ay - 3.5f, 7, 7), fillP(ink));
      else tri(c, ax, ay, 4, false, ink);
      drawTxt(c, x, p.text, p.r.left() + 21, base, kFs, ink);
    } else drawTxt(c, x, p.text, p.r.centerX(), base, p.what == ZoomB ? 13 : kFs, ink, 1e9f, true);
  }
  // a line that says what the hand does here, where it has room
  const std::string say = hintText();
  float right = fView.right() - 10;
  for (const Part& p : fParts) if (p.what == TestB) right = p.r.left() - 12;
  if (fP->opts.stCam == RoomCam::Inside && !fSpace) right = std::min(right, fView.right() - 100);
  if (fView.height() > 120 && txtW(x, say, kFs) <= right - kPadX) drawTxt(c, x, say, kPadX, fView.bottom() - 14, kFs, fDraw || fRecord ? pageC(kInk) : pageC(kMut));
}

// The picked sound's three lanes over the stretch: what a path or a take writes, as it stands in the arrangement
void StagePane::drawLanes(SkCanvas* c, const Ctx& x) {
  song::Song* S = fP->song();
  if (!S || fLanes.isEmpty()) return;
  if (!fLanePic) {
    ++lanePics;
    SkPictureRecorder rec;
    SkCanvas* g = rec.beginRecording(fLanes);
    static const char* const kNames[3] = {"Left / right", "Front / back", "Height"};
    const int i = itemOf(fPicked);
    const bool in = i >= 0 && fBalls[(size_t)i].in;
    const SkColor col = i >= 0 ? fBalls[(size_t)i].col : pageC(kMut), mut = pageC(kMut);
    const float x0 = fLanes.left() + kLaneName, x1 = fLanes.right() - 8, top = fLanes.top() + 3;
    g->drawRect(SkRect::MakeLTRB(fLanes.left(), fLanes.top(), fLanes.right(), fLanes.top() + 1), fillP(pageC(kGrid)));
    if (i >= 0) g->drawRect(SkRect::MakeXYWH(fLanes.left() + 3, top + 1, 3, 3 * kLaneRow - 2), fillP(col));
    bool any = false;
    const RoomSize r = sizeOf(fRoom);
    for (int a = 0; a < 3; ++a) {
      const SkRect row = SkRect::MakeLTRB(x0, top + a * kLaneRow + 1, x1, top + (a + 1) * kLaneRow - 1);
      g->drawRect(row, fillP(pageC(kGrid)));
      drawTxt(g, x, kNames[a], fLanes.left() + 13, row.centerY() + 3.9f, kFs, mut);
      if (i < 0 || !in) continue;
      const std::string pid = axisPid(*S, fPicked, a);
      auto f = S->pauto.find(pid);
      const bool lane = f != S->pauto.end() && !f->second.empty(), live = lane && !S->laneOff(pid);
      any |= lane;
      const song::Song::Spot s = S->place(fPicked);
      const double rest = a == 0 ? s.x : a == 1 ? s.y : s.z, half = a == 0 ? r.w / 2 : r.d / 2;
      SkPath p;
      for (float px = 0; px <= row.width() + .5f; px += 2) {
        const double b = fLaneA + (fLaneB - fLaneA) * px / row.width(), m = lane ? al::stage::laneToMetres(a, song::ptsAt(f->second, b, .5)) : rest;
        const double v = a == 2 ? (m + al::stage::kEar) / r.h * 2 - 1 : m / half;
        const float y = row.centerY() - (float)std::clamp(v, -1.0, 1.0) * (row.height() / 2 - 1.5f);
        px == 0 ? p.moveTo(row.left(), y) : p.lineTo(row.left() + px, y);
      }
      g->drawPath(p, strokeP(live ? col : withAlpha(mut, .6f), 1.3f));
    }
    if (!any) {
      const std::string say = i < 0 ? "" : !in ? "Not in the room" : fDrag.kind == Drag::Take ? "" : "Draw a path or record a move: its lines appear here and in the arrangement";
      const float w = txtW(x, say, kFs), y = top + 1.5f * kLaneRow;
      if (!say.empty() && w < x1 - x0 - 12) {
        g->drawRect(SkRect::MakeLTRB(x1 - w - 14, y - kLaneRow / 2 + 1, x1, y + kLaneRow / 2 - 1), fillP(pageC(kBg)));
        drawTxt(g, x, say, x1 - w - 6, y + 3.9f, kFs, mut);
      }
    }
    fLanePic = rec.finishRecordingAsPicture();
  }
  c->drawPicture(fLanePic);
  if (fHot.what == Lane) c->drawRect(partRect(Lane, fHot.i).makeInset(1, 1), fillP(withAlpha(pageC(kInk), .05f)));
}

void StagePane::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (fLanes.isEmpty() || fLaneB <= fLaneA) return;
  const float x0 = fLanes.left() + kLaneName, x1 = fLanes.right() - 8;
  const float px = LinePos::snap(this, x0 + (x1 - x0) * (float)((fP->screen()->playBeat() - fLaneA) / (fLaneB - fLaneA)));
  if (px >= x0 && px <= x1) drawPlayheadLine(c, this, fP->screen(), x.th, px, fLanes.top() + 3, fLanes.bottom() - 3);
}

void StagePane::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  const SkRect b = bounds();
  const float rad = cardCorner(8);
  Lit lit(this, c, x);
  if (fP->song() && !fView.isEmpty()) for (const Part& p : fParts) if (chosen(p)) lit.lamp(p.r, x.th.onTop);
  lit.ready();
  c->drawRect(b, fillP(pageC(kSlate)));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(pageC(kBg)));
  if (!fP->song()) return;
  if (!fView.isEmpty() && !c->quickReject(fView)) {
    c->save();
    if (fLanes.isEmpty()) c->clipRRect(SkRRect::MakeRectXY(fView, rad - 1, rad - 1), true);
    else {
      SkRRect r;
      const SkVector q{rad - 1, rad - 1}, corners[4] = {q, q, {0, 0}, {0, 0}};
      r.setRectRadii(fView, corners);
      c->clipRRect(r, true);
    }
    if (!fBack) {
      ++backs;
      SkRTreeFactory tree;
      SkPictureRecorder rec;
      drawBack(rec.beginRecording(fView, &tree));
      fBack = rec.finishRecordingAsPicture();
    }
    c->drawPicture(fBack);
    // the light under the sounds, then the ways they go
    const float K = k();
    if (fSpace)
      for (const Item& i : fBalls)
        if (i.in && i.seen && !c->quickReject(i.box))
          for (const auto& p : kPools) if (SkPath q; fCam.face(q, RoomCam::ring({i.at.x, .01f, i.at.z}, p[0] * K, 24))) c->drawPath(q, fillP(withAlpha(i.col, p[1] * (i.dim ? .4f : 1.f))));
    for (const Item& i : fBalls) {
      if (i.path.size() < 2) continue;
      SkPath q;
      fCam.lines(q, i.path);
      if (!c->quickReject(q.getBounds().makeOutset(2, 2))) c->drawPath(q, dashed(withAlpha(i.col, i.track == fPicked ? .95f : .45f), i.track == fPicked ? 1.6f : 1.f, 5, 4));
    }
    if (fDrag.kind == Drag::Path && fLine.size() > 1) {
      std::vector<V3> v;
      for (const Spot2& p : fLine) v.push_back(world(p.x, p.y, .02 - al::stage::kEar));
      SkPath q;
      fCam.lines(q, v);
      c->drawPath(q, strokeP(x.th.accent, 2));
    }
    if (fDrag.kind == Drag::Take && fTake.size() > 1) {
      std::vector<V3> v;
      for (const Move& p : fTake) v.push_back(world(p.x, p.y, .02 - al::stage::kEar));
      SkPath q;
      fCam.lines(q, v);
      c->drawPath(q, strokeP(kRecRed, 2));
    }
    drawEchoes(c);
    // far sounds first, the listener among them
    const V3 e = world(0, 0, 0);
    const float ez = fCam.cam({e.x, .55f * K, e.z}).z;
    bool head = false;
    for (int i : fOrder) {
      if (i >= (int)fBalls.size() || !fBalls[(size_t)i].seen) continue;
      const Item& it = fBalls[(size_t)i];
      if (!head && it.depth < ez) { drawHead(c, x); head = true; }
      drawBall(c, x, it);
    }
    if (!head) drawHead(c, x);
    const SkColor bg = withAlpha(pageC(kBg), .55f), mut = pageC(0xffb9bcc8);
    for (const Item& i : fBalls) {
      if (!i.seen || i.label.isEmpty() || c->quickReject(i.label)) continue;
      const bool picked = i.track == fPicked;
      c->drawRect(i.label, fillP(bg));
      drawTxt(c, x, i.name, i.label.left() + 2, i.label.bottom() - 3.5f, kFs, withAlpha(picked ? pageC(kInk) : mut, i.dim ? .5f : 1.f), i.textW + .5f);
    }
    if (!fYou.isEmpty()) { c->drawRect(fYou, fillP(bg)); drawTxt(c, x, "you", fYou.left() + 2, fYou.bottom() - 3.5f, kFs, mut); }
    if (fTest && !fTestBox.isEmpty() && !c->quickReject(fTestBox)) {
      c->drawCircle(fTestQ, 7, fillP(pageC(kInk)));
      c->drawCircle(fTestQ, 3, fillP(pageC(kBg)));
      const V3 d = fTestNow - e;
      char s[48];
      std::snprintf(s, sizeof s, "Test sound %.1f m", length(d));
      const float w = txtW(x, s, kFs);
      c->drawRect(SkRect::MakeLTRB(fTestQ.x() - w / 2 - 3, fTestQ.y() - 24, fTestQ.x() + w / 2 + 3, fTestQ.y() - 9), fillP(withAlpha(pageC(kBg), .85f)));
      drawTxt(c, x, s, fTestQ.x(), fTestQ.y() - 12, kFs, pageC(kInk), 1e9f, true);
    }
    drawRadar(c, x);
    c->restore();
    drawBars(c, x, lit);
  }
  if (!fLanes.isEmpty() && !c->quickReject(fLanes)) drawLanes(c, x);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), rad - .5f, rad - .5f), strokeP(pageC(kSlateLine)));
  if (fP->refShown()) c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(withAlpha(pageC(kSlate), .6f)));  // the reference sounds in the mix's place
}

// ============================================================================================ the hand

StagePane::Hit StagePane::hit(SkPoint p) const {
  for (const Part& q : fParts) if (q.kind != Part::Word && hits(q.r, p)) return {q.what, q.i};
  for (int i = 0; i < 3; ++i) if (hits(partRect(Lane, i), p)) return {Lane, i};
  if (!hits(fView, p)) return {};
  if (fDraw) return {Ground, -1};
  if (fTest && SkPoint::Distance(p, fTestQ) < 11) return {TestBall, -1};
  int best = -1;
  for (int i = 0; i < (int)fBalls.size(); ++i) {
    const Item& b = fBalls[(size_t)i];
    if (b.seen && SkPoint::Distance(p, b.q) < b.rad + 7 && (best < 0 || b.depth < fBalls[(size_t)best].depth)) best = i;
  }
  if (best >= 0) return {Ball, best};
  for (int i = 0; i < (int)fBalls.size(); ++i) if (fBalls[(size_t)i].seen && hits(fBalls[(size_t)i].label, p)) return {Ball, i};
  return {Ground, -1};
}

void StagePane::hot(const Hit& h) {
  if (h == fHot) return;
  auto dirty = [&](const Hit& q) { if (q.what != Nothing && q.what < Ball) if (const SkRect r = partRect(q.what, q.i); !r.isEmpty()) invalidate(r); };
  const bool names = fHot.what == Ball || h.what == Ball;
  dirty(fHot);
  fHot = h;
  dirty(fHot);
  if (names) project();  // its name is written, also where there is little room
}
void StagePane::hoverChanged() { if (!hovered() && fDrag.kind == Drag::None) hot({}); }

Cursor StagePane::cursorAt(SkPoint p, uint32_t) const {
  if (fDrag.kind == Drag::Sound || fDrag.kind == Drag::Take || fDrag.kind == Drag::Test || fDrag.kind == Drag::Turn) return Cursor::Grabbing;
  switch (hit(p).what) {
    case Nothing: return Cursor::None;
    case Ground: return fDraw ? Cursor::Cross : fP->opts.stCam == RoomCam::Top ? Cursor::None : Cursor::Move;
    case Ball: case TestBall: return Cursor::Grab;
    default: return Cursor::Point;
  }
}

// A knob in the hand. Without a lane or a recording that would have to know, only the engine hears the way: a song of many
// channels is not written several times a frame
void StagePane::turn(const std::string& pid, double n) {
  ArrangeScreen* A = fP->screen();
  if (fDrag.light) {
    n = std::clamp(n, 0.0, 1.0);
    A->hearKnob(pid, n);
    const size_t i = (size_t)(std::find(fDrag.pids.begin(), fDrag.pids.end(), pid) - fDrag.pids.begin());
    if (i == fDrag.pids.size()) { fDrag.pids.push_back(pid); fDrag.to.push_back(n); }
    else fDrag.to[i] = n;
    return;
  }
  MixerPanel* P = fP;
  P->holdStrips = true;  // a lane may go off: that reports a changed song
  if (std::find(fDrag.pids.begin(), fDrag.pids.end(), pid) == fDrag.pids.end()) { fDrag.pids.push_back(pid); A->holdKnob(pid, true); }
  A->turnKnob(pid, std::clamp(n, 0.0, 1.0));
  P->holdStrips = false;
}

void StagePane::heardPlace(int track, double x, double y, double z) {
  const double m[3] = {x, y, z};
  for (int a = 0; a < 3; ++a) fP->screen()->hearKnob(axisPid(*fP->song(), track, a), al::stage::metresToLane(a, m[a]));
}

bool StagePane::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fP->song();
  if (!S) return false;
  ArrangeScreen* A = fP->screen();
  if (e.kind == PointerEvent::Move && fDrag.kind == Drag::None) { hot(hit(p)); return false; }
  if (e.kind == PointerEvent::Down && fDrag.kind == Drag::None) {
    const Hit h = hit(p);
    if (e.button == 1) {
      if (h.what != Ball) return false;
      const int t = fBalls[(size_t)h.i].track;
      fP->selectOnly(t);
      const SkRect w = winRect();
      A->trackMenu(t, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
      return true;
    }
    if (e.button != 0) return false;
    fDrag = Drag{};
    fDrag.down = p;
    if (h.what == Ball) {
      const Item b = fBalls[(size_t)h.i];
      const V3 m = b.at - world(0, 0, 0);
      fDrag.track = b.track;
      fDrag.id = b.id;
      fDrag.in = b.in;
      fDrag.x = fDrag.hx = m.x;
      fDrag.y = fDrag.hy = m.z;
      fDrag.z = fDrag.hz = m.y;
      fDrag.gain = fP->gainNow(b.track);
      fDrag.pan = fP->panNow(b.track);
      const bool take = b.in && (fRecord || (A->playing() && A->writesAuto(b.track)));
      const bool armed = fRecord;
      fP->selectOnly(b.track);  // (it may lay the Mixer out again, for the channel beside the room)
      fRecord = armed;
      fDrag.kind = take ? Drag::Take : Drag::Sound;
      fDrag.light = !take && !A->writesAuto(b.track) && !hasMove(*S, b.track);
      for (const char* n : {":vol", ":pan"}) if (auto l = S->pauto.find("t:" + b.id + n); l != S->pauto.end() && !l->second.empty() && !S->laneOff(l->first)) fDrag.light = false;
      if (take) {
        fTake.clear();
        fTook = false;
        // its own lanes are quiet during the take, or they would pull against the hand
        for (int a = 0; a < 3; ++a) {
          const std::string pid = axisPid(*S, b.track, a);
          auto f = S->pauto.find(pid);
          if (f == S->pauto.end() || f->second.empty() || S->laneOff(pid)) continue;
          if (fTook) S->amendNext();
          S->setLaneOff(b.track, "p:" + pid, true);
          fTook = true;
        }
        if (fTook) A->soundChanged(false);
        if (!A->playing()) A->togglePlay();
        takeStep();
      }
      sync();
      return true;
    }
    if (h.what == TestBall) { fDrag.kind = Drag::Test; fDrag.x = fTestX; fDrag.y = fTestY; fDrag.z = fTestZ; return true; }
    if (h.what == Ground) {
      if (fDraw) {
        fDrag.kind = Drag::Path;
        fLine.clear();
        dragTo(p, e.mods);
        return true;
      }
      if (e.clicks >= 2) { resetCam(); return true; }
      if (fP->opts.stCam == RoomCam::Top) return true;
      const bool in = fP->opts.stCam == RoomCam::Inside;
      fDrag.kind = Drag::Turn;
      fDrag.yaw = in ? fInYaw : fP->opts.stYaw;
      fDrag.pitch = in ? fInPitch : fP->opts.stPitch;
      return true;
    }
    if (h.what == Nothing) return false;  // an empty place: it moves the Mixer
    press(h);
    return true;
  }
  if (fDrag.kind == Drag::None) return e.kind == PointerEvent::Up;
  if (e.kind == PointerEvent::Move) { dragTo(p, e.mods); return true; }
  letGo();
  hot(hit(p));
  return true;
}

void StagePane::dragTo(SkPoint p, uint32_t mods) {
  song::Song* S = fP->song();
  const RoomSize r = sizeOf(fRoom);
  const V3 e = world(0, 0, 0);
  const float dx = p.x() - fDrag.down.x(), dy = p.y() - fDrag.down.y();
  if (fDrag.kind == Drag::Turn) {
    const bool in = fP->opts.stCam == RoomCam::Inside;
    if (in) {
      fInYaw = fDrag.yaw - dx / fCam.s;
      fInPitch = std::clamp(fDrag.pitch + dy / std::max(50.f, fView.height()) * 1.4f, RoomCam::kInLo, RoomCam::kInHi);
    } else {
      fP->opts.stYaw = fDrag.yaw + dx / std::max(50.f, fView.width()) * 3.4f;
      fP->opts.stPitch = std::clamp(fDrag.pitch + dy / std::max(50.f, fView.height()) * 1.8f, RoomCam::kPitchLo, RoomCam::kPitchHi);
    }
    fDrag.moved = true;
    moveAll();
    return;
  }
  auto keep = [&](double& x, double& y) {  // inside the walls
    if (r.open) { x = std::clamp(x, -r.w * .48, r.w * .48); y = std::clamp(y, -r.d * .48, r.d * .48); return; }
    const al::stage::Vec q = fRoom.inside({x, y, 0});
    x = q.x;
    y = q.y;
  };
  if (fDrag.kind == Drag::Path) {
    V3 q;
    if (!fCam.onPlane(p, 0, q)) return;
    double x = q.x - e.x, y = q.z - e.z;
    keep(x, y);
    if (fLine.empty() || std::hypot(x - fLine.back().x, y - fLine.back().y) > .02 * r.d) { fLine.push_back({x, y}); invalidate(fView); }
    return;
  }
  if (!fDrag.moved && std::hypot(dx, dy) < 3) return;
  fDrag.moved = true;
  const bool test = fDrag.kind == Drag::Test, flat = !test && !fDrag.in;
  double x = fDrag.hx, y = fDrag.hy, z = fDrag.hz;
  if (test) { x = fTestX; y = fTestY; z = fTestZ; }
  const V3 from = world(fDrag.x, fDrag.y, flat ? .04 - al::stage::kEar : fDrag.z);
  const double away = std::hypot(fDrag.x, fDrag.y);
  if (fP->opts.stCam == RoomCam::Inside) {  // from one's own head: sideways it goes round, up and down it is lifted
    const double a = std::atan2(fDrag.x, fDrag.y) + dx / fCam.s * 1.1;
    x = away * std::sin(a);
    y = away * std::cos(a);
    if (!flat) z = fDrag.z - dy / fCam.s * std::hypot(away, fDrag.z);
  } else if ((mods & kAlt) && !flat && fP->opts.stCam == RoomCam::Outside) {  // straight up and down
    const float depth = std::max(RoomCam::kNear, fCam.cam(from).z);
    z = fDrag.z - dy * depth / fCam.s / std::max(.25f, fCam.U.y);
  } else {
    SkPoint q;
    V3 at;
    if (!fCam.at(from, q) || !fCam.onPlane(q + SkPoint{dx, dy}, from.y, at)) return;
    x = at.x - e.x;
    y = at.z - e.z;
  }
  z = std::clamp(z, .15 - al::stage::kEar, r.h - .15 - al::stage::kEar);
  if (test) { keep(x, y); putTest(x, y, z); return; }
  const int t = S->trackIndex(fDrag.id);
  if (t != fDrag.track || t < 0) return;
  const std::string pre = "t:" + fDrag.id + ":";
  auto laned = [&](const char* k) { return S->pauto.count(pre + k) && !S->pauto.at(pre + k).empty() && !S->laneOff(pre + k); };
  if (flat) {
    double pan, gain;
    x = std::clamp(x, -r.w / 2 * kUse, r.w / 2 * kUse);
    y = std::clamp(y, .22 * r.d / 2 * kUse, .94 * r.d / 2 * kUse);
    mixOf({x, y}, r, pan, gain);
    if (std::fabs(pan) < .02) { pan = 0; x = 0; }
    turn(pre + "pan", (S->tracks[(size_t)t].panFor(pan) + 1) / 2);
    if (fP->opts.stCam != RoomCam::Inside) turn(pre + "vol", song::gainPos(gain));
    if (fDrag.light) fP->showLive(t, fP->opts.stCam != RoomCam::Inside ? gain : -1, pan);
  } else {
    keep(x, y);
    if (fDrag.kind == Drag::Take) {
      fDrag.hx = x; fDrag.hy = y; fDrag.hz = z;
      heardPlace(t, x, y, z);
      takeStep();
    } else {
      const double d = std::max(al::stage::kMinDist, std::hypot(x, y));
      turn(axisPid(*S, t, 0), al::stage::metresToLane(0, x));
      turn(axisPid(*S, t, 1), al::stage::metresToLane(1, y));
      if (std::fabs(z - fDrag.z) > 1e-6 || z != fDrag.hz) turn(axisPid(*S, t, 2), al::stage::metresToLane(2, z));
      const double pan = std::clamp(x / d, -1.0, 1.0), gain = follows(*S, t) && std::fabs(d - away) > 1e-4 ? louder(fDrag.gain, away, d) : -1;
      if (!laned("pan")) turn(pre + "pan", (S->tracks[(size_t)t].panFor(pan) + 1) / 2);
      if (!laned("vol") && gain >= 0) turn(pre + "vol", song::gainPos(gain));
      if (fDrag.light) fP->showLive(t, gain, pan);
    }
  }
  fDrag.hx = x;
  fDrag.hy = y;
  fDrag.hz = z;
  if (const int i = itemOf(t); i >= 0) {
    fBalls[(size_t)i].at = standAt(fBalls[(size_t)i]);
    project();
    if (const SkRect r = radar(); !r.isEmpty()) invalidate(r);
  }
  fP->stageFacts();
}

void StagePane::letGo() {
  song::Song* S = fP->song();
  ArrangeScreen* A = fP->screen();
  MixerPanel* P = fP;
  Drag d = fDrag;
  if (d.kind == Drag::Turn) {
    fDrag = Drag{};
    if (d.moved && P->onOpts) P->onOpts(P->opts);
    return;
  }
  if (d.kind == Drag::Path) {
    fDrag = Drag{};
    fDraw = false;
    const int t = fPicked;
    double len = 0;
    for (size_t i = 1; i < fLine.size(); ++i) len += std::hypot(fLine[i].x - fLine[i - 1].x, fLine[i].y - fLine[i - 1].y);
    if (S && t >= 0 && fLine.size() > 3 && len > .5) {
      bool loop = false;
      double a = 0, b = 0;
      const bool round = pathRepeats();
      if (!(A->loopNow(loop, a, b) && loop && b > a + .01)) { a = S->sigs.barAt(std::max(0.0, A->playBeat())); b = 0; }
      const double beats = pathBars() * S->barBeats(a);
      if (b <= a) b = round ? std::max(S->endBeat, a + beats) : a + beats;
      P->holdStrips = true;
      if (writeMove(*S, t, alongPath(fLine, a, b, beats, round), true, false, "Draw a path")) A->edited(false);
      P->holdStrips = false;
      P->noteStep();
    }
    fLine.clear();
    sync();
    P->stageFacts();
    return;
  }
  if (d.kind == Drag::Take) {
    takeEnd(true);
    fDrag = Drag{};
    fRecord = false;
    P->noteStep();
    sync();
    P->stageFacts();
    return;
  }
  P->holdStrips = true;
  if (d.light) {
    P->showLive(d.track, -1, -9);
    for (const std::string& pid : d.pids) A->holdKnob(pid, true);
    for (size_t i = 0; i < d.pids.size(); ++i) A->turnKnob(d.pids[i], d.to[i]);
  }
  for (const std::string& pid : d.pids) A->holdKnob(pid, false);
  P->holdStrips = false;
  fDrag = Drag{};
  if (!d.pids.empty()) { P->noteStep(); sync(); P->stageFacts(); }
}

// ---- a take: where the hand has the sound, at every step of the meters and of the hand
void StagePane::takeStep() {
  ArrangeScreen* A = fP->screen();
  if (!A->playing()) return;
  const double b = A->playBeat();
  if (!fTake.empty() && b < fTake.back().beat - .05) takeEnd(false);  // the loop jumped back: a new pass
  const Move m{b, fDrag.hx, fDrag.hy, fDrag.hz};
  if (!fTake.empty() && b < fTake.back().beat + 1e-6) fTake.back() = m;
  else fTake.push_back(m);
  if (fTake.size() > 1) invalidate(fView);
}

void StagePane::takeEnd(bool last) {
  song::Song* S = fP->song();
  const int t = S ? S->trackIndex(fDrag.id) : -1;
  if (t >= 0 && !fTake.empty()) {
    fP->holdStrips = true;
    if (fTook) S->amendNext();
    fTook = writeMove(*S, t, fTake, true, true, "Record a move") || fTook;
    if (last) fP->screen()->edited(false);
    fP->holdStrips = false;
  }
  fTake.clear();
}

bool StagePane::scroll(const ScrollEvent& e, SkPoint p) {
  if (!hits(fView, p) || e.dy == 0) return false;
  zoom(e.pinch ? (float)e.pinchZoom() : std::exp(std::clamp(e.dy, -60.f, 60.f) * .004f));
  return true;
}

void StagePane::zoom(float by) {
  float& z = fP->opts.stZoom;
  const float to = std::clamp(z * by, .6f, 2.4f);
  if (to == z) return;
  z = to;
  moveAll();
  if (fP->onOpts) fP->onOpts(fP->opts);
}

void StagePane::resetCam() {
  MixerOpts& o = fP->opts;
  const MixerOpts d;
  o.stYaw = d.stYaw;
  o.stPitch = d.stPitch;
  o.stZoom = 1;
  fInYaw = -.35f;
  fInPitch = .1f;
  moveAll();
  if (fP->onOpts) fP->onOpts(o);
}

void StagePane::setCam(int v) {
  if (v == fP->opts.stCam) return;
  fP->opts.stCam = std::clamp(v, 0, 2);
  if (fDraw && v == RoomCam::Inside) fDraw = false;
  layBars();
  moveAll();
  invalidate();
  if (fP->onOpts) fP->onOpts(fP->opts);
}

void StagePane::drop(const Hit& h) {
  if (!window()) return;
  const SkRect r = partRect(h.what, -1), w = winRect();
  std::vector<std::string> names = h.what == RoomB ? roomNames() : h.what == WallB ? wallNames() : h.what == PlaceB ? placeNames() : h.what == CamB ? kCams : testNames();
  const int at = h.what == RoomB ? (fSpace ? fRoom.room : -1) : h.what == WallB ? fRoom.wall : h.what == PlaceB ? fPlaceNow : h.what == CamB ? fP->opts.stCam : fTestSound;
  std::vector<MenuItem> items;
  for (int i = 0; i < (int)names.size(); ++i) {
    MenuItem m;
    m.label = names[(size_t)i];
    m.check = true;
    m.checked = i == at;
    if (h.what == PlaceB) m.tip = placeTip(i);
    m.run = [this, what = h.what, i] { if (what == TestPick) setTestSound(i); else press({what, i}); };
    items.push_back(std::move(m));
  }
  fP->lastLayer = openMenu(*window(), std::move(items), {w.left() + r.left() * winScale(), w.top() + (r.bottom() + 3) * winScale()});
}

void StagePane::press(const Hit& h) {
  if (h.i < 0 && (h.what == RoomB || h.what == WallB || h.what == PlaceB || h.what == CamB || h.what == TestPick)) { drop(h); return; }
  int n;
  switch (h.what) {
    case SpaceSw: space(!fSpace); break;
    case RoomB: takeRoom(al::stage::rooms(n)[h.i].id); break;
    case WallB: takeWall(al::stage::wallMaterials(n)[h.i].id); break;
    case PlaceB: takePlace(h.i); break;
    case CamB: setCam(h.i); break;
    case ZoomB: zoom(h.i > 0 ? 1.2f : 1 / 1.2f); break;
    case EchoSw: fP->opts.stEcho = !fP->opts.stEcho; project(); invalidate(fView); if (fP->onOpts) fP->onOpts(fP->opts); break;
    case TestB: setTest(!fTest); break;
    case RoundSw: setTestRound(!fTestRound); break;
    case Lane:
      if (const song::Song* S = fP->song(); S && fPicked >= 0) fP->screen()->showKnobLane(axisPid(*S, fPicked, h.i));
      break;
    default: break;
  }
}

std::string StagePane::hintAt(SkPoint p) const {
  const Hit h = hit(p);
  switch (h.what) {
    case Ball: return fBalls[(size_t)h.i].in ? "Sound \xC2\xB7 Drag: move it \xC2\xB7 Alt-drag: higher or lower \xC2\xB7 Right-click: menu" : "Sound \xC2\xB7 Drag: pan and volume \xC2\xB7 Right-click: menu";
    case Ground: return fDraw ? "Draw the path of the picked sound" : "Room \xC2\xB7 Drag: turn it \xC2\xB7 Wheel: larger or smaller \xC2\xB7 Double-click: as it was";
    case TestBall: return "Test sound \xC2\xB7 Drag: hear it from there";
    case Lane: return "Click: this lane in the arrangement";
    default: return {};
  }
}

std::string StagePane::helpAt(SkPoint p, SkRect* area) const {
  const Hit h = hit(p);
  if (const SkRect r = h.what == Ball || h.what == TestBall || h.what < Ball ? partRect(h.what, h.i) : SkRect::MakeEmpty(); !r.isEmpty()) *area = r;
  switch (h.what) {
    case SpaceSw: return "Space|Puts the song into a room: every sound is heard from where it stands, with the room's echoes. Off, the picture shows only pan and level.";
    case RoomB: return "Room|How large the room is. The sounds keep their place in it.";
    case WallB: return "Walls|Wood is warm, concrete hard with a longer tail, curtains soft with a short tail, glass bright.";
    case PlaceB: return h.i >= 0 ? std::string(placeName(h.i)) + "|" + placeTip(h.i) + "." : std::string("Place|Ready-made placements for all sounds.");
    case CamB: return "View|Outside shows the whole room, Inside is what you see standing in it, Top is a plan.";
    case ZoomB: return "Zoom|Larger or smaller. The mouse wheel does it too.";
    case EchoSw: return "Echoes|Shows where the first echoes of the picked sound meet the walls.";
    case TestB: case TestPick: case TestBall: return "Test sound|A sound of the room's own, to hear the room without your song. Drag its marker nearer or further away.";
    case RoundSw: return "Goes round|The test sound goes round you.";
    case Lane: return "Lanes|The picked sound's place over the loop or these bars. Click one to see it in the arrangement.";
    case Ball: return "Sound|A channel, where it is heard from. The circle round it is its level.";
    default: return "Stage|The room your song plays in, with you in the middle.";
  }
}

// ============================================================================================ what the buttons do

void StagePane::roomChanged() {
  fP->commit(true);  // the engine takes what is different; the Mixer lays itself out again and calls sync()
  if (fTest) sendTest();
  sync();
  fP->stageFacts();
}

void StagePane::space(bool to) {
  song::Song* S = fP->song();
  if (!S || to == fSpace) return;
  if (!to && fTest) setTest(false);
  fWantGlide = true;
  S->label(to ? "Space on" : "Space off");
  spaceSwitch(*S, to);
  roomChanged();
  layBars();
  moveAll();
  invalidate();
}

void StagePane::takeRoom(const std::string& id) {
  song::Song* S = fP->song();
  if (!S) return;
  bool any = false;
  if (!fSpace) { spaceSwitch(*S, true); any = true; S->amendNext(); }
  any = setRoom(*S, id) || any;
  S->amendNext(false);
  if (!any) return;
  fWantGlide = true;
  roomChanged();
}

void StagePane::takeWall(const std::string& id) {
  song::Song* S = fP->song();
  if (!S || std::string(S->space().get("wall").str()) == id) return;
  S->label("Walls");
  S->setSpace("wall", fm::Value::str(id));
  roomChanged();
}

void StagePane::takePlace(int p) {
  song::Song* S = fP->song();
  if (!S || !usePlace(*S, p)) return;
  fWantGlide = true;
  roomChanged();
}

void StagePane::putIn(int track, bool in) {
  song::Song* S = fP->song();
  if (!S || track < 0 || track >= (int)S->tracks.size() || S->place(track).on == in) return;
  const std::string say = (in ? "Into the room: " : "Out of the room: ") + S->tracks[(size_t)track].name;
  S->label(say.c_str());
  if (in && !S->trackValue(track).get("sp").get("x").isNum()) {
    // where "As mixed" would put it
    const double pan = std::clamp(S->tracks[(size_t)track].panMid(), -1.0, 1.0), m = mixSpot(pan, S->tracks[(size_t)track].vol, sizeOf(fRoom)).y;
    double x = m * pan, y = m * std::sqrt(std::max(0.0, 1 - pan * pan)), z = 0;
    for (const auto& a : placement(*S, kAsMixed, fRoom)) if (a.track == track) { x = a.x; y = a.y; z = a.z; }
    S->movePlace(track, x, y, z, false);
  } else S->setPlace(track, "on", fm::Value::boolean(in));
  fWantGlide = true;
  roomChanged();
}

void StagePane::setFollow(int track, bool to) {
  song::Song* S = fP->song();
  if (!S || track < 0) return;
  S->label("Fader moves it");
  S->setPlace(track, "fol", fm::Value::boolean(to));
  fP->commit(false);
  fP->stageFacts();
}

void StagePane::setOut(bool phones) {
  song::Song* S = fP->song();
  if (!S || phones == fPhones) return;
  S->label(phones ? "Room on headphones" : "Room on speakers");
  S->setSpace("out", fm::Value::str(phones ? "headphones" : "speakers"));
  roomChanged();
}

void StagePane::setDrawing(bool to) {
  if (to && fP->opts.stCam == RoomCam::Inside) setCam(RoomCam::Outside);  // a path is drawn on the floor, seen from above
  fDraw = to;
  fRecord = false;
  invalidate(fView);
  fP->stageFacts();
}
void StagePane::setRecording(bool to) {
  fRecord = to;
  fDraw = false;
  invalidate(fView);
  fP->stageFacts();
}

void StagePane::clear() {
  song::Song* S = fP->song();
  if (!S || fPicked < 0) return;
  fP->holdStrips = true;
  if (clearMove(*S, fPicked)) fP->screen()->edited(false);
  fP->holdStrips = false;
  fP->noteStep();
  fWantGlide = true;
  sync();
  fP->stageFacts();
}

int StagePane::pathBars() const {
  const song::Song* S = fP->song();
  const fm::Value v = S ? S->value().get("space").get("pbars") : fm::Value();
  return v.isNum() ? std::clamp((int)std::lround(v.num()), 1, 32) : 2;
}
bool StagePane::pathRepeats() const {
  const song::Song* S = fP->song();
  const fm::Value v = S ? S->value().get("space").get("prep") : fm::Value();
  return !v.isBool() || v.boolean();
}
void StagePane::setPathBars(int n) {
  if (song::Song* S = fP->song()) { S->label("Length of a path"); S->setSpace("pbars", fm::Value::num(n)); fP->commit(false); sync(); fP->stageFacts(); }
}
void StagePane::setPathRepeats(bool to) {
  if (song::Song* S = fP->song()) { S->label("Path repeats"); S->setSpace("prep", fm::Value::boolean(to)); fP->commit(false); fP->stageFacts(); }
}

StagePane::Facts StagePane::facts(int track) const {
  Facts f;
  const int i = itemOf(track);
  song::Song* S = fP->song();
  if (i < 0 || !S) return f;
  const Item& b = fBalls[(size_t)i];
  const V3 to = standAt(b), p = to - world(0, 0, 0);  // (while it glides: where it goes)
  f.in = b.in;
  f.metres = length(p);
  f.turn = std::atan2(p.x, p.z) * 57.29578;
  f.height = to.y;
  const fm::Value amt = S->space().get("amt");
  f.share = b.in ? roomShare(fRoom, f.metres, amt.isNum() ? amt.num() : 0, S->place(track).amt) : 0;
  return f;
}

std::string StagePane::roomWords() const {
  if (fRoom.open) return "no walls, only distance and air";
  char s[80];
  std::snprintf(s, sizeof s, "%s, tail %.1f s", kWalls[std::clamp(fRoom.wall, 0, 3)].say, fRoom.tMid());
  return s;
}

// ============================================================================================ the test sound

void StagePane::sendTest(bool again) {
  song::Song* S = fP->song();
  if (!S) return;
  song::RoomTest t = S->roomTest(fTestSound, fTestX, fTestY, fTestZ, fTestRound);
  t.on = fTest;
  t.again = again;
  fP->engine().roomTest(t);
}

void StagePane::setTest(bool to) {
  if (to == fTest) return;
  fTest = to;
  if (to) {  // in front, at a third of the way to the wall, unless it was put somewhere
    const RoomSize r = sizeOf(fRoom);
    if (fTestX == 0 && fTestY == 2) fTestY = std::clamp((double)r.d / 6, 1.0, 3.0);
  }
  sendTest(to);
  fTestT = -1;
  testMoved();
  if (to && fTestRound) animate();
  invalidate(fView);
}
void StagePane::setTestSound(int i) {
  int n;
  al::stage::testSounds(n);
  fTestSound = std::clamp(i, 0, n - 1);
  if (fTest) sendTest(true);
  layBars();
  invalidate(fView);
}
void StagePane::setTestRound(bool to) {
  fTestRound = to;
  if (fTest) sendTest();
  if (fTest && to) animate();
  testMoved();
  invalidate(fView);
}
void StagePane::putTest(double x, double y, double z) {
  fTestX = x;
  fTestY = y;
  fTestZ = z;
  if (fTest) sendTest();
  testMoved();
}

// where its marker is: where the engine says it is heard now
void StagePane::testMoved() {
  if (!fTest) { if (!fTestBox.isEmpty()) invalidate(fTestBox); fTestBox = SkRect::MakeEmpty(); return; }
  double x = fTestX, y = fTestY, z = fTestZ;
  if (fTestRound) fP->engine().roomTestWhere(x, y, z);
  fTestNow = world(x, y, z);
  const SkRect was = fTestBox;
  fTestBox = fCam.at(fTestNow, fTestQ) ? SkRect::MakeLTRB(fTestQ.x() - 62, fTestQ.y() - 26, fTestQ.x() + 62, fTestQ.y() + 9) : SkRect::MakeEmpty();
  if (was == fTestBox) return;
  if (!was.isEmpty()) invalidate(was);
  if (!fTestBox.isEmpty()) invalidate(fTestBox);
}

}  // namespace fn::ui
