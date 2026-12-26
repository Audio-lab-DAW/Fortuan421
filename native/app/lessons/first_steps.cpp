// Fortuan Native: the first four tutorials (A rolling bass, Sidechain kick and bass, A build with a filter sweep, Mixing a drop):
// where each step happens and how the hand does it. What they check, say and do stands in Runner (runner.h).
#include "lessons/runner.h"

namespace fn::lessons {

namespace {
// 0..1 of a knob's travel
double at(Runner& R, const std::string& pid, double real) {
  const song::Knob k = song::findKnob(song::knobTracks(R.S()->shown(), pid), pid);
  return k ? k.norm(real) : -1;
}
Place noTrack(Runner& R, bool bass) {
  Runner* r = &R;
  return addTrackPlace(R, false, bass ? "No Bass track here yet. Add one first: + Instrument, then a bass" : "No Kick track here yet. Add one first: + Instrument, then a kick",
                       [r, bass] { r->addTrack(bass); });
}
Place instKnob(Runner& R, const char* what, double lo, double hi, double to, const std::string& goal) {
  const int b = R.trk("bass");
  Runner::Par p;
  if (b < 0 || !R.par(b, what, p)) return noTrack(R, true);
  const std::string pid = instPid(R, b, p.k);
  auto n = [&](double v) { return at(R, pid, std::clamp(v / p.ms, p.lo, p.hi)); };
  return knobPlace(R, pid, n(lo), n(hi), n(to), goal);
}
Slide instSlide(Runner& R, const char* what, double to) {
  const int b = R.trk("bass");
  Runner::Par p;
  return b >= 0 && R.par(b, what, p) ? turnSlide(R, instPid(R, b, p.k), std::clamp(to / p.ms, p.lo, p.hi)) : nullptr;
}
Place pumpKnob(Runner& R, bool depth) {
  const int b = R.trk("bass");
  Runner::Pump P;
  if (b < 0) return noTrack(R, true);
  if (!R.pump(b, P)) return devicePlace(R, b, "", false);
  const std::string pid = fxPid(R, b, P.slot, P.side ? (depth ? "depth" : "shape") : (depth ? "amt" : "rl"));
  const double per = P.side ? 100 / std::max(1.0, P.per) : 1;  // milliseconds to what the knob shows
  if (depth) return knobPlace(R, pid, at(R, pid, 50), at(R, pid, 85), at(R, pid, 70), "50 to 80 %");
  const double t = R.six();
  return knobPlace(R, pid, at(R, pid, t * .6 * per), at(R, pid, std::min(P.side ? 100.0 : 1e9, t * 1.5 * per)), at(R, pid, t * per), "");
}
Slide pumpSlide(Runner& R, bool depth) {
  const int b = R.trk("bass");
  Runner::Pump P;
  if (b < 0 || !R.pump(b, P)) return nullptr;
  const std::string pid = fxPid(R, b, P.slot, P.side ? (depth ? "depth" : "shape") : (depth ? "amt" : "rl"));
  return turnSlide(R, pid, depth ? 70 : P.side ? std::clamp(100 * R.six() / P.per, 5.0, 100.0) : R.six());
}
Place pumpPlace(Runner& R) {
  const int b = R.trk("bass");
  Runner::Pump P;
  if (b < 0) return noTrack(R, true);
  return R.pump(b, P) ? devicePlace(R, b, R.S()->tracks[(size_t)b].fx[(size_t)P.slot].id, true) : devicePlace(R, b, "", false);
}
Place loopPlace(Runner& R, bool drop) {
  Runner::Span r;
  if (R.named(drop, r))
    if (Place p = lanePlace(R, r.a, r.b, 0); !p.r.isEmpty()) return p;
  if (!R.span(drop, r)) { r = R.here(); r.b = std::max(r.b, r.a + 4); }
  Place p = lanePlace(R, r.a, r.b, 2);
  p.act = Place::Drag;
  p.by = {p.r.width() * .8f, 0};
  p.ghost = {p.r};
  return p;
}
Place soloPlace(Runner& R) {
  const int k = R.trk("kick");
  return k < 0 ? noTrack(R, false) : headPlace(R, k, 1);
}
Place volPlace(Runner& R, bool bass) {
  const int t = R.trk(bass ? "bass" : "kick");
  if (t < 0) return noTrack(R, bass);
  Place p = knobPlace(R, "t:" + R.S()->tracks[(size_t)t].id + ":vol", -1, -1, -1);
  p.by = {bass ? -14.f : 14.f, 0};
  return p;
}
void needBoth(Runner& R) { R.needKick(); R.needBass(); }
}  // namespace

void addFirstWorks(std::map<std::string, Work>& W) {
  auto add = [&](const char* c, std::function<Place(Runner&)> place, std::function<void(Runner&)> prepare = nullptr, std::function<Slide(Runner&)> slide = nullptr, double secs = .9) {
    Work w;
    w.place = std::move(place);
    w.prepare = std::move(prepare);
    w.slide = std::move(slide);
    w.secs = secs;
    W[c] = std::move(w);
  };
  auto bass = [](Runner& R) { R.needBass(); };
  add("tempo", [](Runner& R) {
        Place p = barPlace(R, "transport.tempo");
        p.act = Place::Drag;
        p.by = {0, R.S()->bpm > 145 ? 50.f : -50.f};
        p.goal = "145";
        return p;
      }, nullptr, [](Runner& R) -> Slide {
        if (R.S()->tempo.on()) return nullptr;  // fix lifts all of it
        Runner* r = &R;
        const double from = R.S()->bpm;
        return [r, from](double k) { if (r->A()) r->A()->setBpm(std::round(from + (145 - from) * k)); };
      });
  add("playing", [](Runner& R) { return barPlace(R, "transport.play"); });
  add("roll", [](Runner& R) {
        const int b = R.trk("bass");
        if (b < 0) return noTrack(R, true);
        const song::Clip* c = R.stepClip();
        if (!c) return headPlace(R, b, -1);
        return notesPlace(R, b, c->id, R.offbeats(c));
      }, needBoth, [](Runner& R) -> Slide {
        const song::Clip* c = R.stepClip();
        return c ? drawSlide(R, c->id, missing(R, c->id, R.offbeats(c))) : nullptr;
      }, 2.4);
  add("decay", [](Runner& R) { return instKnob(R, "decay", 0, R.six(), R.six() * .7, fmt("under %.0f ms", R.six())); }, bass, [](Runner& R) { return instSlide(R, "decay", R.six() * .7); }, 1.3);
  add("cutoff", [](Runner& R) { return instKnob(R, "cutoff", 300, 2000, R.cutTo(), "300 to 2000 Hz"); }, bass, [](Runner& R) { return instSlide(R, "cutoff", R.cutTo()); }, 1.6);
  add("dark", [](Runner& R) { return instKnob(R, "cutoff", 0, 200, 150, "under 200 Hz"); }, bass, [](Runner& R) { return instSlide(R, "cutoff", 150); }, 1.3);
  add("pumpOn", pumpPlace, bass);
  add("depth", [](Runner& R) { return pumpKnob(R, true); }, [](Runner& R) { int b; Runner::Pump P; R.needPump(b, P); }, [](Runner& R) { return pumpSlide(R, true); }, 1.3);
  add("release", [](Runner& R) { return pumpKnob(R, false); }, [](Runner& R) { int b; Runner::Pump P; R.needPump(b, P); }, [](Runner& R) { return pumpSlide(R, false); }, 1.3);
  add("compare", pumpPlace, [](Runner& R) { int b; Runner::Pump P; R.needPump(b, P); });
  add("loopBuild", [](Runner& R) { return loopPlace(R, false); });
  add("loopDrop", [](Runner& R) { return loopPlace(R, true); });
  add("writeOn", [](Runner& R) { return barPlace(R, "track.recordAutomation"); });
  add("writeOff", [](Runner& R) { return barPlace(R, "track.recordAutomation"); });
  add("sweep", [](Runner& R) { return instKnob(R, "cutoff", 0, 1e9, 8000, ""); }, bass, [](Runner& R) -> Slide {
        const int b = R.trk("bass");
        Runner::Par p;
        if (!R.par(b, "cutoff", p)) return nullptr;
        return [](double) {};  // the line is written by fix; the hand only shows the way
      }, 2.2);
  add("soloKick", soloPlace, [](Runner& R) { R.needKick(); });
  add("unsolo", soloPlace);
  add("kickLevel", [](Runner& R) { return volPlace(R, false); }, [](Runner& R) { R.needKick(); });
  add("bassFit", [](Runner& R) { return volPlace(R, true); }, needBoth);
  add("pumpCheck", [](Runner& R) { return pumpKnob(R, true); }, bass);
}

}  // namespace fn::lessons
