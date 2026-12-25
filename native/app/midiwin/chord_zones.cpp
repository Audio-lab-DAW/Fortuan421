// Fortuan Native: Chord Match in three zones (see ZoneTool in chordmatch.h; docs/native-ui/push.md): chords on top, one row that
// changes the chord you hold, and a melody below whose columns always are the same step from the chord's root.
#include <algorithm>
#include <cmath>

#include "midiwin/chordmatch.h"

namespace fn::midiwin {

namespace {
int pc(int v) { return (v % 12 + 12) % 12; }
}  // namespace

const char* ChordMatch::toolName(int t) {
  static const char* n[8] = {"Bass", "7", "9", "Sus", "Inv -", "Inv +", "Strum", "Hold"};
  return n[std::clamp(t, 0, 7)];
}

// a set that uses only its first row gets the second one from its key: the same chords, richer. The set itself stays as it is
bool ChordMatch::zoneChord(int i, Chord* c) const {
  fZ = current();
  fillRows(fZ, 2);
  if (i < 0 || i >= 16 || !fZ.has[(size_t)i]) return false;
  *c = fZ.ch[(size_t)i];
  return true;
}

std::vector<int> ChordMatch::zoneNotes(const Chord& c) const {
  const ScaleKey K = keyOf(current());
  const ScaleDef* d = scaleDef(K.sn);
  auto in = [&](int iv) {
    for (int s : (d ? d : scaleDef("major"))->steps) if (pc(K.r + s) == pc(c.r + iv)) return true;
    return false;
  };
  std::vector<int> iv = chordType(c.q).iv;
  auto has = [&](int a, int b) { for (int v : iv) if (v >= a && v <= b) return true; return false; };
  if (zone.sus)
    for (int& v : iv) if (v == 3 || v == 4) v = in(5) ? 5 : 2;
  if (zone.spice > 0 && !has(9, 11)) iv.push_back(has(6, 6) && !has(7, 7) ? (in(10) ? 10 : 9) : in(11) && !in(10) ? 11 : 10);
  if (zone.spice > 1 && !has(13, 14) && in(14)) iv.push_back(14);
  if (zone.spice > 2) {
    if (has(3, 3) && in(17)) iv.push_back(17);
    else if (in(21) && !has(9, 9)) iv.push_back(21);
  }
  std::sort(iv.begin(), iv.end());
  iv.erase(std::unique(iv.begin(), iv.end()), iv.end());
  const int base = 12 * (c.o + 1) + c.r, n = (int)iv.size();
  auto turned = [&](int k) {  // the k lowest notes go up an octave, or the highest ones down
    std::vector<int> a;
    for (int v : iv) a.push_back(base + v);
    for (; k > 0; k--) { a.front() += 12; std::sort(a.begin(), a.end()); }
    for (; k < 0; k++) { a.back() -= 12; std::sort(a.begin(), a.end()); }
    return a;
  };
  std::vector<int> a = turned(zone.inv ? zone.inv : c.inv > 0 ? std::min(c.inv, n - 1) : 0);
  if (!zone.inv && c.inv == -1 && !fLastV.empty()) {  // the hand moves as little as it can
    double best = 1e9;
    for (int k = 1 - n; k < n; k++) {
      const auto b = turned(k);
      double cost = std::abs(b[0] - base) * .3;
      for (int v : b) { int m = 99; for (int w : fLastV) m = std::min(m, std::abs(v - w)); cost += m; }
      if (cost < best) { best = cost; a = b; }
    }
  }
  if (zone.width == 1 && a.size() > 2) a[a.size() - 2] -= 12;
  if (zone.width >= 2 && a.size() > 2) a[1] += 12;
  if (zone.width == 3 && a.size() > 2) a[0] -= 12;
  if (zone.bass) a.push_back((zone.bass == 1 ? 36 : 24) + c.r);
  std::sort(a.begin(), a.end());
  a.erase(std::unique(a.begin(), a.end()), a.end());
  a.erase(std::remove_if(a.begin(), a.end(), [](int v) { return v < 0 || v > 127; }), a.end());
  return a;
}

// a melody pad: its column is the step from the chord's root, its row the octave
PadNote ChordMatch::zonePad(int x, int y, const Chord& c, bool* safe) const {
  if (safe) *safe = false;
  PadNote p;
  const ScaleKey K = keyOf(current());
  const ScaleDef* d = scaleDef(K.sn);
  auto in = [&](int iv) {
    for (int s : (d ? d : scaleDef("major"))->steps) if (pc(K.r + s) == pc(c.r + iv)) return true;
    return false;
  };
  int third = 4, fifth = 7, seventh = -1;
  std::vector<int> iv = chordType(c.q).iv;
  if (zone.sus) for (int& v : iv) if (v == 3 || v == 4) v = in(5) ? 5 : 2;
  bool haveThird = false;
  for (int v : iv) {
    if (v >= 2 && v <= 5 && !haveThird) third = v, haveThird = true;
    if (v >= 6 && v <= 8) fifth = v;
    if (v >= 9 && v <= 11) seventh = v;
  }
  if (!haveThird) third = in(3) && !in(4) ? 3 : 4;  // a power chord: the key says which third
  if (zone.spice > 0 && seventh < 0) seventh = in(11) && !in(10) ? 11 : 10;
  const int col[8] = {0, in(2) || !in(1) ? 2 : 1, third, in(5) || !in(6) ? 5 : 6, fifth, in(9) || !in(8) ? 9 : 8, seventh >= 0 ? seventh : in(10) || !in(11) ? 10 : 11, 12};
  const bool land = x == 0 || x == 2 || x == 4 || x == 7 || (x == 6 && seventh >= 0);
  int v = col[std::clamp(x, 0, 7)];
  if (!land)  // a half tone above a chord note it would rub: the chord note itself
    for (int q : {0, third, fifth, seventh})
      if (q >= 0 && pc(v - q) == 1) { v -= 1; if (safe) *safe = true; break; }
  const int root = K.r + (pc(c.r - K.r + 5) - 5);  // the root within a fourth of the key note: the hand stays where it is
  const int m = 36 + 12 * (y + zone.oct + current().cfg.mo) + root + v;
  if (m < 0 || m > 127) return p;
  p.m = m;
  p.root = x == 0 || x == 7;
  p.ct = land;
  p.deg = land ? x : -1;
  return p;
}

void ChordMatch::sound(int i, float vel, PadSink* out, double now) {
  Chord c;
  if (!zoneChord(i, &c)) return;
  for (int k = 64; k < 128; ++k) stop(k, out);
  const auto ns = zoneNotes(c);
  fLastV = ns;
  if (zone.bass && !fLastV.empty()) fLastV.erase(fLastV.begin());
  fCur = fHeld = i;
  fVel = vel;
  spread(64 + (7 - i / 8) * 8 + i % 8, ns, vel, zone.strumMs, out, now);
}

void ChordMatch::again(PadSink* out, double now) {
  if (fHeld < 0) return;
  fLastV.clear();
  sound(fHeld, fVel, out, now);
}

void ChordMatch::zonePress(int x, int y, float vel, PadSink* out, double now) {
  const int pad = y * 8 + x;
  if (isChordPad(x, y)) {
    const int i = chordIndex(x, y);
    Chord c;
    if (!zoneChord(i, &c)) return;
    if (fToolDown) {  // Hold is down: this chord joins the ones that play by themselves
      if (!fToolUsed) prog.clear();
      fToolUsed = true;
      if (prog.size() < 16) prog.push_back(i);
      sound(i, vel, out, now);
      return;
    }
    if (zone.hold && fHeld == i && prog.empty()) {  // the same one again: it stops
      for (int k = 64; k < 128; ++k) stop(k, out);
      fHeld = -1;
      return;
    }
    prog.clear();
    sound(i, vel, out, now);
    return;
  }
  if (const int t = toolAt(x, y); t >= 0) {
    switch ((ZoneTool)t) {
      case ZoneTool::Bass: zone.bass = zone.bass ? 0 : 1; break;
      case ZoneTool::Seventh: zone.spice = zone.spice ? 0 : 1; break;
      case ZoneTool::Ninth: zone.spice = zone.spice >= 2 ? 1 : 2; break;
      case ZoneTool::Sus: zone.sus = !zone.sus; break;
      case ZoneTool::InvDown: zone.inv = std::max(-4, zone.inv - 1); break;
      case ZoneTool::InvUp: zone.inv = std::min(4, zone.inv + 1); break;
      case ZoneTool::Strum: zone.strumMs = zone.strumMs ? 0 : zone.lastMs; break;
      case ZoneTool::Hold: fToolDown = true; fToolUsed = false; return;
    }
    again(out, now);
    return;
  }
  const Chord* c = harm();
  if (!c) return;
  const PadNote p = zonePad(x, y, *c);
  if (p.m < 0) return;
  stop(pad, out);
  spread(pad, {p.m}, vel, 0, out, now);
}

void ChordMatch::playBar(int64_t bar, PadSink* out, double now) {
  if (!progOn() || bar == fProgBar) return;
  fProgAt = fProgBar < 0 ? 0 : (int)((fProgAt + 1) % (int)prog.size());
  fProgBar = bar;
  sound(prog[(size_t)fProgAt], fVel, out, now);
}

void ChordMatch::suggest() {
  Chord c;
  int at = std::max(0, fCur);
  if (!zoneChord(at, &c)) return;
  prog = {at};
  while (prog.size() < 4) {
    const auto H = hints(fZ, prog.back(), 2);
    int next = -1, rank = 99;
    for (auto& [i, k] : H)
      if (k < rank && std::find(prog.begin(), prog.end(), i) == prog.end()) { next = i; rank = k; }
    if (next < 0) for (int i = 0; i < 7 && next < 0; i++) if (fZ.has[(size_t)i] && std::find(prog.begin(), prog.end(), i) == prog.end()) next = i;
    if (next < 0) break;
    prog.push_back(next);
  }
  fToolUsed = true;
  fProgAt = -1;
  fProgBar = -1;
}

void ChordMatch::silence(PadSink* out) {
  for (int k = 64; k < 128; ++k) stop(k, out);
  letRing(out);
  prog.clear();
  fHeld = -1;
  fProgAt = -1;
  fProgBar = -1;
}

std::vector<int> ChordMatch::strings() const {
  std::vector<int> r;
  Chord c;
  if (!zones || fHeld < 0 || !zoneChord(fHeld, &c)) return r;
  std::set<int> pcs;
  for (int m : zoneNotes(c)) pcs.insert(pc(m));
  for (int m = 48; r.size() < 12 && m < 120; m++) if (pcs.count(pc(m))) r.push_back(m);
  return r;
}
void ChordMatch::pluck(int k, float vel, PadSink* out) {
  const auto s = strings();
  if (k < 0 || k >= (int)s.size() || !out) return;
  const int m = s[(size_t)k];
  if (auto it = std::find(fPlucked.begin(), fPlucked.end(), m); it != fPlucked.end()) { out->note(0, m, 0, false); fPlucked.erase(it); }
  while (fPlucked.size() >= 5) { out->note(0, fPlucked.front(), 0, false); fPlucked.erase(fPlucked.begin()); }  // five strings ring at once
  out->note(0, m, vel, true);
  fPlucked.push_back(m);
}
void ChordMatch::letRing(PadSink* out) {
  if (out) for (int m : fPlucked) out->note(0, m, 0, false);
  fPlucked.clear();
}

void ChordMatch::turnZone(int dial, int d, PadSink* out, double now) {
  ZoneState& z = zone;
  const ZoneState was = z;
  switch (dial) {
    case 0: z.spice = std::clamp(z.spice + d, 0, 3); break;
    case 1: z.width = std::clamp(z.width + d, 0, 3); break;
    case 2: z.strumMs = std::clamp(z.strumMs + 10 * d, 0, 120); if (z.strumMs) z.lastMs = z.strumMs; break;
    case 3: z.bass = std::clamp(z.bass + d, 0, 2); break;
    default: return;
  }
  if (was.spice != z.spice || was.width != z.width || was.bass != z.bass) again(out, now);
}
double ChordMatch::zoneValue(int dial) const {
  return dial == 0 ? zone.spice / 3. : dial == 1 ? zone.width / 3. : dial == 2 ? zone.strumMs / 120. : zone.bass / 2.;
}
std::string ChordMatch::zoneText(int dial) const {
  static const char* spice[] = {"Plain", "7", "7 9", "7 9 11"};
  static const char* width[] = {"Close", "Fuller", "Open", "Wide"};
  static const char* bass[] = {"Off", "On", "Deep"};
  return dial == 0 ? spice[zone.spice] : dial == 1 ? width[zone.width] : dial == 2 ? (zone.strumMs ? std::to_string(zone.strumMs) + " ms" : "Off") : bass[zone.bass];
}

void ChordMatch::zoneLook(std::array<PadLook, 64>& L) const {
  const ChordSet& s = current();
  auto own = [](PadLook& p, const PadStyle& st) {  // a pad with its own look
    if (st.color) p.color = st.color;
    p.own = true;
    p.fx = st.fx;
    if (p.shade || p.fx) p.shade = st.bright;
  };
  const auto H = hintMap();  // (and fZ is the set with both rows)
  Chord c0;
  zoneChord(0, &c0);
  for (int i = 0; i < 16; ++i) {
    PadLook& p = L[(size_t)((7 - i / 8) * 8 + i % 8)];
    p.chord = true;
    if (!fZ.has[(size_t)i]) continue;
    p.color = chordColor(fZ, i);
    p.held = fHeld == i;
    p.shade = p.held || i == fCur ? 0 : i < 8 ? 1 : 2;
    if (const auto h = H.find(i); h != H.end() && !p.held) p.hint = h->second;
    if (const auto st = s.pads.find((7 - i / 8) * 8 + i % 8); st != s.pads.end()) own(p, st->second);
    p.text = chordName(fZ.ch[(size_t)i], s.cfg);
  }
  const bool on[8] = {zone.bass > 0, zone.spice > 0, zone.spice > 1, zone.sus, zone.inv < 0, zone.inv > 0, zone.strumMs > 0, zone.hold || !prog.empty() || fToolDown};
  for (int x = 0; x < 8; ++x) {
    PadLook& p = L[(size_t)(5 * 8 + x)];
    p.tool = x;
    p.on = on[x];
    p.color = x == (int)ZoneTool::Hold ? 0xffffe633 : 0xffffffff;  // colour: a light of the Push
    p.shade = p.on ? 0 : 2;
    p.text = toolName(x);
  }
  const Chord* c = harm();
  if (!c) return;
  const SkColor hc = fCur >= 0 && fZ.has[(size_t)std::min(fCur, 15)] ? chordColor(fZ, fCur) : jobColor(jobInKey(*c, keyOf(s)));
  std::set<int> held;
  for (auto& d : fDown) if (d.first < 64) for (int m : d.second) held.insert(m);
  const bool fl = flatNames(s.cfg);
  for (int y = 0; y < 5; ++y)
    for (int x = 0; x < 8; ++x) {
      bool safe = false;
      const PadNote n = zonePad(x, y, *c, &safe);
      PadLook& p = L[(size_t)(y * 8 + x)];
      if (n.m < 0) continue;
      p.color = n.ct ? hc : 0xffffffff;
      p.held = held.count(n.m) > 0 && !safe;
      p.level = n.root ? 0 : n.ct ? 1 : safe ? 3 : 2;
      p.shade = p.held ? 0 : n.ct ? 1 : 2;
      if (const auto st = s.pads.find(y * 8 + x); st != s.pads.end() && !p.held) { own(p, st->second); p.level = 0; }
      p.text = noteName(n.m, fl);
    }
}

}  // namespace fn::midiwin
