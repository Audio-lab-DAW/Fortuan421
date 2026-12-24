// Fortuan Native: the Stage view's side of the song (stage_song.h).
#include "mixer/stage_song.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "ai/studio.h"
#include "scene.h"
#include "song/knobs.h"
#include "song/shape.h"

namespace fn::ui::stage {

namespace {
constexpr double kOpenSide = 24, kOpenHigh = 4;  // the piece of ground that stands for the open air
constexpr double kLoud = 6, kQuiet = -30;        // the fader's dB at the listener and at the far end

double num(const fm::Value& v, double d) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double dbOf(double gain) { return gain <= 1e-4 ? -80 : 20 * std::log10(gain); }

// The places of the ready-made placements, for each kind of sound: left -1 .. right 1, behind -1 .. in front 1, height 0 .. 1
enum Role { rKick, rBass, rDrums, rClap, rSnare, rHat, rPerc, rLead, rVocal, rPluck, rKeys, rPad, rAtmos, rFx, rOther, kRoles };
struct At { float x, y, h; };
constexpr At kTable[3][kRoles] = {
    // around you
    {{.05f, .34f, .1f}, {-.1f, .44f, .1f}, {0, .55f, .25f}, {.3f, .62f, .3f}, {-.3f, .62f, .28f}, {.66f, .22f, .6f}, {.74f, -.3f, .32f}, {-.52f, .3f, .45f},
     {.04f, .5f, .4f}, {.38f, -.72f, .2f}, {.6f, .5f, .35f}, {-.72f, -.46f, .3f}, {-.86f, .06f, .7f}, {-.16f, -.84f, .55f}, {.5f, .34f, .4f}},
    // a band on a stage
    {{0, .5f, .1f}, {-.17f, .56f, .1f}, {0, .66f, .2f}, {.22f, .64f, .3f}, {-.32f, .68f, .28f}, {.42f, .5f, .55f}, {.6f, .36f, .35f}, {-.52f, .42f, .45f},
     {.03f, .34f, .42f}, {.74f, .6f, .25f}, {.55f, .72f, .3f}, {-.74f, .72f, .5f}, {-.3f, .9f, .75f}, {.3f, .88f, .75f}, {-.6f, .6f, .35f}},
    // wide open
    {{0, .4f, .1f}, {0, .56f, .1f}, {0, .66f, .25f}, {-.8f, .5f, .3f}, {.8f, .5f, .3f}, {-.84f, .1f, .6f}, {.84f, .1f, .35f}, {-.8f, -.3f, .45f},
     {.04f, .45f, .42f}, {.8f, -.3f, .25f}, {.62f, .7f, .35f}, {-.7f, .82f, .5f}, {0, -.84f, .7f}, {.7f, .82f, .7f}, {-.6f, .3f, .4f}}};

Role roleOf(const fm::Value& t) {
  // from its name, else its instrument (ai/studio.h); kept, because it reads with patterns
  static std::unordered_map<std::string, Role> known;
  auto text = [](const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); };
  const std::string name = text(t.get("name")), key = name + "\n" + text(t.get("kind")) + "\n" + text(t.get("inst").get("preset"));
  if (auto i = known.find(key); i != known.end()) return i->second;
  static const std::pair<const char*, Role> all[] = {{"kick", rKick}, {"sub", rBass}, {"bass", rBass}, {"drums", rDrums}, {"snare", rSnare}, {"hats", rHat}, {"perc", rPerc},
                                                     {"lead", rLead}, {"vocal", rVocal}, {"pluck", rPluck}, {"keys", rKeys}, {"chords", rKeys}, {"pad", rPad}, {"fx", rFx}};
  Role r = rOther;
  const std::string said = ai::roleOf(t), low = ai::lowerText(name);
  for (auto& [k, v] : all) if (said == k) r = v;
  if (r == rSnare && low.find("clap") != std::string::npos) r = rClap;
  if (r == rPad && (low.find("atmo") != std::string::npos || low.find("drone") != std::string::npos)) r = rAtmos;
  if (low.find("acid") != std::string::npos) r = rPluck;  // a line of its own, not the bass under the song
  if (known.size() > 4000) known.clear();
  known[key] = r;
  return r;
}

double high(const RoomSize& r, double h) { return 0.25 + h * (r.h - 0.5) - al::stage::kEar; }  // 0..1 between floor and ceiling, from the ears
}  // namespace

// ============================================================================================ the room

RoomSize sizeOf(const al::stage::Room& r) {
  if (r.open) return {(float)kOpenSide, (float)kOpenSide, (float)kOpenHigh, true};
  return {(float)r.w, (float)r.d, (float)r.h, false};
}

al::stage::Room roomOf(const song::Song& S) {
  const fm::Value s = S.space();
  al::stage::Room r;
  r.make(al::stage::roomIndex(std::string(s.get("room").str()).c_str()), al::stage::wallIndex(std::string(s.get("wall").str()).c_str()), 1, num(s.get("tail"), 100) / 100);
  return r;
}

double roomShare(const al::stage::Room& r, double metres, double amtDb, double trimDb) {
  const double e = r.tailEnergy() * metres * metres * std::pow(10, (amtDb + trimDb + r.mixDb) / 10);
  return e / (1 + e);
}

Spot2 mixSpot(double pan, double gain, const RoomSize& r) {
  const double away = std::clamp((kLoud - dbOf(gain)) / (kLoud - kQuiet), 0.0, 1.0);
  return {std::clamp(pan, -1.0, 1.0) * r.w / 2 * kUse, r.d / 2 * kUse * (0.22 + 0.72 * away)};
}

void mixOf(Spot2 p, const RoomSize& r, double& pan, double& gain) {
  pan = std::clamp(p.x / (r.w / 2 * kUse), -1.0, 1.0);
  const double away = std::clamp((p.y / (r.d / 2 * kUse) - 0.22) / 0.72, 0.0, 1.0);
  gain = std::pow(10, (kLoud - away * (kLoud - kQuiet)) / 20);
}

// ============================================================================================ placements

const char* placeName(int p) {
  static const char* const n[kPlaces] = {"As mixed", "Around you", "Band on stage", "Wall of sound", "Wide open"};
  return n[std::clamp(p, 0, kPlaces - 1)];
}
const char* placeTip(int p) {
  static const char* const n[kPlaces] = {"Every sound in front of you where its pan points, louder ones nearer", "The sounds stand on all sides of you", "The drums in the middle, the others beside and behind them, all in front of you",
                                         "All sounds side by side along the front wall", "The sounds at the sides and in the corners, the middle free for kick and bass"};
  return n[std::clamp(p, 0, kPlaces - 1)];
}

bool isSound(const song::Track& t) { return t.kind != "return" && t.kind != "group"; }

bool staysDry(const song::Song& S, int track) {
  const Role r = roleOf(S.trackValue(track));
  return r == rKick || r == rBass;
}

std::vector<song::Song::PlaceAt> placement(const song::Song& S, int place, const al::stage::Room& room) {
  const RoomSize R = sizeOf(room);
  std::vector<song::Song::PlaceAt> out;
  int n = 0, seen[kRoles] = {}, k = 0;
  for (const song::Track& t : S.tracks) n += isSound(t);
  // "As mixed": the loudest is nearest. Most channels of a song are about equally loud, so the order counts more than the dB
  std::vector<int> loud;
  if (place == kAsMixed) for (int i = 0; i < (int)S.tracks.size(); ++i) if (isSound(S.tracks[(size_t)i])) loud.push_back(i);
  std::stable_sort(loud.begin(), loud.end(), [&](int a, int b) { return S.tracks[(size_t)a].vol > S.tracks[(size_t)b].vol; });
  for (int i = 0; i < (int)S.tracks.size(); ++i) {
    const song::Track& t = S.tracks[(size_t)i];
    const song::Song::Spot was = S.place(i);
    if (t.kind == "group" && was.on) out.push_back({i, false, was.x, was.y, was.z});  // its channels stand by themselves again
    if (!isSound(t)) continue;
    const Role r = roleOf(S.trackValue(i));
    At a = kTable[place == kOnStage ? 1 : place == kWide ? 2 : 0][r];
    if (place == kWall) a = {n > 1 ? -.9f + 1.8f * (float)k / (float)(n - 1) : 0, .8f, k % 2 ? .62f : .2f};
    else if (const int again = seen[r]++; again > 0) {  // the second one of a kind stands on the other side, the next ones further on
      if (std::fabs(a.x) < .12f) a.x = (again % 2 ? .2f : -.2f) * (float)((again + 1) / 2);
      else if (again % 2) a.x = -a.x;
      a.y += (a.y < 0 ? -.13f : .13f) * (float)(again / 2) * (std::fabs(a.y) > .6f ? -1.f : 1.f);
      a.h += .12f * (float)(again % 3);
      a = {std::clamp(a.x, -.92f, .92f), std::clamp(a.y, -.92f, .92f), std::clamp(a.h, 0.f, .9f)};
    }
    ++k;
    song::Song::PlaceAt p;
    p.track = i;
    p.on = was.on || (r != rKick && r != rBass);
    p.z = high(R, a.h);
    if (place == kAsMixed) {  // in the direction its pan points
      const double pan = std::clamp(t.panMid(), -1.0, 1.0), at = n > 1 ? (double)(std::find(loud.begin(), loud.end(), i) - loud.begin()) / (n - 1) : 0.3;
      const double m = 0.3 * mixSpot(pan, t.vol, R).y + 0.7 * R.d / 2 * kUse * (0.24 + 0.76 * at);
      p.x = m * pan;
      p.y = m * std::sqrt(std::max(0.0, 1 - pan * pan));
    } else {
      p.x = a.x * R.w / 2 * .92;
      p.y = a.y * R.d / 2 * .92;
    }
    out.push_back(p);
  }
  return out;
}

bool usePlace(song::Song& S, int place) { return S.placeTracks(placement(S, place, roomOf(S)), placeName(place)); }

int placeNow(const song::Song& S) {
  const al::stage::Room R = roomOf(S);
  for (int p = 0; p < kPlaces; ++p) {
    const auto list = placement(S, p, R);
    bool same = !list.empty();
    for (const auto& a : list) {
      const song::Song::Spot s = S.place(a.track);
      if (S.tracks[(size_t)a.track].kind == "group") { same = false; break; }  // a group is placed as one
      if (!s.on) continue;  // it was taken out of the room by hand
      if (std::hypot(s.x - a.x, s.y - a.y) > .03 || std::fabs(s.z - a.z) > .03) { same = false; break; }
    }
    if (same) return p;
  }
  return -1;
}

// ============================================================================================ the room's switches

bool setRoom(song::Song& S, const std::string& id) {
  const al::stage::Room from = roomOf(S);
  al::stage::Room to = from;
  to.make(al::stage::roomIndex(id.c_str()), from.wall, 1, from.tail);
  if (to.room == from.room) return false;
  const RoomSize a = sizeOf(from), b = sizeOf(to);
  std::vector<song::Song::PlaceAt> list;
  for (int i = 0; i < (int)S.tracks.size(); ++i) {
    if (!S.trackValue(i).get("sp").get("x").isNum()) continue;
    const song::Song::Spot s = S.place(i);
    const double h = std::clamp((s.z + al::stage::kEar - 0.25) / (a.h - 0.5), 0.0, 1.0);
    list.push_back({i, s.on, s.x * b.w / a.w, s.y * b.d / a.d, high(b, h)});
  }
  bool any = S.placeTracks(list, "Room");
  for (int i = 0; i < (int)S.tracks.size(); ++i)  // and the moves through the song
    for (int k = 0; k < 3; ++k) {
      const std::string pid = axisPid(S, i, k);
      const auto it = S.pauto.find(pid);
      if (it == S.pauto.end() || it->second.empty()) continue;
      std::vector<song::Pt> pts = it->second;
      for (song::Pt& p : pts) {
        const double m = al::stage::laneToMetres(k, p.v);
        p.v = al::stage::metresToLane(k, k == 0 ? m * b.w / a.w : k == 1 ? m * b.d / a.d : high(b, std::clamp((m + al::stage::kEar - 0.25) / (a.h - 0.5), 0.0, 1.0)));
      }
      if (any) S.amendNext();
      any = S.setPoints(i, "p:" + pid, "", pts, false, "Room") || any;
      S.amendNext(false);
    }
  if (any) S.amendNext();
  else S.label("Room");
  return S.setSpace("room", fm::Value::str(id.c_str()));
}

bool spaceSwitch(song::Song& S, bool on) {
  bool any = false;
  for (int i = 0; i < (int)S.tracks.size(); ++i) any = any || S.trackValue(i).get("sp").get("x").isNum();
  if (on && !any && S.placeTracks(placement(S, kAsMixed, roomOf(S)), "Space on")) S.amendNext();
  return S.setSpace("on", fm::Value::boolean(on));
}

bool follows(const song::Song& S, int track) {
  const fm::Value f = S.trackValue(track).get("sp").get("fol");
  return !f.isBool() || f.boolean();
}

double nearFar(double metres, double gainFrom, double gainTo) {
  return std::max(al::stage::kMinDist, metres) * std::clamp(std::max(1e-3, gainFrom) / std::max(1e-3, gainTo), 0.05, 20.0);
}
double louder(double gain, double from, double to) {
  return std::clamp(gain * std::max(al::stage::kMinDist, from) / std::max(al::stage::kMinDist, to), 0.0, 2.0);
}

// ============================================================================================ a move through the song

const char* const kAxis[3] = {"sx", "sy", "sz"};

std::string axisPid(const song::Song& S, int track, int axis) { return "t:" + S.tracks[(size_t)track].id + ":" + kAxis[axis]; }

bool hasMove(const song::Song& S, int track) {
  for (int a = 0; a < 3; ++a) {
    const std::string pid = axisPid(S, track, a);
    if (auto i = S.pauto.find(pid); i != S.pauto.end() && !i->second.empty() && !S.laneOff(pid)) return true;
  }
  return false;
}

bool writeMove(song::Song& S, int track, const std::vector<Move>& m, bool across, bool height, const char* label) {
  if (track < 0 || track >= (int)S.tracks.size() || m.empty()) return false;
  bool any = false;
  for (int a = 0; a < 3; ++a) {
    if (a < 2 ? !across : !height) continue;
    const std::string pid = axisPid(S, track, a), key = "p:" + pid;
    std::vector<song::Pt> old, pts;
    if (auto i = S.pauto.find(pid); i != S.pauto.end()) old = i->second;
    pts.reserve(m.size());
    for (const Move& q : m) {
      song::Pt p;
      p.b = std::max(0.0, q.beat);
      p.v = al::stage::metresToLane(a, a == 0 ? q.x : a == 1 ? q.y : q.z);
      pts.push_back(p);
    }
    pts = song::fitPts(pts, -1e9, 1e9, 0.0015);
    const double b0 = pts.front().b - 1e-3, b1 = pts.back().b + 1e-3;
    std::vector<song::Pt> q;
    for (const song::Pt& p : old) if (p.b < b0) q.push_back(p);
    auto edge = [&](double b) { if (old.empty() || b < 0) return; song::Pt p; p.b = b; p.v = song::ptsAt(old, b, 0.5); q.push_back(p); };
    edge(b0);
    q.insert(q.end(), pts.begin(), pts.end());
    edge(b1);
    for (const song::Pt& p : old) if (p.b > b1) q.push_back(p);
    if (any) S.amendNext();
    if (!S.setPoints(track, key, "", q, false, label)) continue;
    any = true;
    S.amendNext();
    S.showLane(track, key, true);
    if (S.laneOff(pid)) { S.amendNext(); S.setLaneOff(track, key, false); }
    S.amendNext(false);  // nothing to show or to switch on: the next change is a step of its own
  }
  return any;
}

bool clearMove(song::Song& S, int track) {
  if (track < 0 || track >= (int)S.tracks.size()) return false;
  bool any = false;
  for (int a = 0; a < 3; ++a) {
    const std::string pid = axisPid(S, track, a);
    if (auto i = S.pauto.find(pid); i == S.pauto.end() || i->second.empty()) continue;
    if (any) S.amendNext();
    any = S.removeLane(track, "p:" + pid, false) || any;
    S.amendNext(false);
  }
  return any;
}

std::vector<Move> alongPath(const std::vector<Spot2>& in, double from, double to, double beats, bool round) {
  std::vector<Move> out;
  if (in.size() < 2 || beats <= 0 || to <= from) return out;
  std::vector<Spot2> v = in;
  if (round) v.push_back(in.front());  // the way back to its start is part of it, so the pace stays even
  std::vector<double> at{0};
  for (size_t i = 1; i < v.size(); ++i) at.push_back(at.back() + std::hypot(v[i].x - v[i - 1].x, v[i].y - v[i - 1].y));
  const double whole = at.back();
  if (whole < 0.05) return out;
  auto where = [&](double t) {  // t = 0..1 of the way
    const double s = std::clamp(t, 0.0, 1.0) * whole;
    const size_t i = std::clamp<size_t>((size_t)(std::upper_bound(at.begin(), at.end(), s) - at.begin()), 1, at.size() - 1);
    const double k = at[i] - at[i - 1] > 1e-9 ? (s - at[i - 1]) / (at[i] - at[i - 1]) : 0;
    return Spot2{v[i - 1].x + (v[i].x - v[i - 1].x) * k, v[i - 1].y + (v[i].y - v[i - 1].y) * k};
  };
  const double end = round ? to : std::min(to, from + beats), times = (end - from) / beats;
  int n = std::clamp((int)std::ceil(whole / 0.3), 24, 72);
  while (n > 16 && n * times > 6000) n -= 4;
  for (int i = 0; i <= (int)std::floor(times * n + 1e-6); ++i) {
    const double t = (double)i / n;
    const Spot2 p = where(round ? t - std::floor(t + 1e-9) : t);
    out.push_back({from + t * beats, p.x, p.y, 0});
  }
  if (out.back().beat < end - 1e-6) { const double t = times - std::floor(times); const Spot2 p = where(round ? t : times); out.push_back({end, p.x, p.y, 0}); }
  return out;
}

}  // namespace fn::ui::stage
