// Fortuan Native (task RST-A, 22 Dec 2026): tempo changes, time signatures and the skipped part of a song, as the old web
// app had them. The song keeps them in the page's own keys: S.tempo [{b,bpm,ramp}] (S.bpm = the first tempo, S.tempoRamp0 =
// it glides to the first change), S.sigs [{b,n,d}] (S.sigN / S.sigD = the first signature), S.skipR {a,b}.
//
// 421Thalamus counts beats at one tempo (the scene's bpm). While a song has tempo changes, every beat handed to it goes onto
// its straight line, w(b) = secOf(b) * bpm / 60 (the same second at the first tempo), and the scene carries 'tmap' so synced
// devices follow the song. That happens in one place, the engine link (thal_engine.cpp), with the functions below. A song
// without changes takes none of these paths.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "value.h"

namespace fm { class Value; }

namespace fn::song {

struct TempoPt {
  double b = 0, bpm = 120;
  bool ramp = false;  // glides to the next change (false = jumps there)
  double s = 0;       // seconds from the song's start (worked out)
};

struct TempoMap {
  std::vector<TempoPt> pts{TempoPt{}};  // [0] is at beat 0
  bool on() const { return pts.size() > 1; }
  double first() const { return pts[0].bpm; }
  double secOf(double beat) const;
  double beatOf(double sec) const;
  double bpmAt(double beat) const;
  double span(double a, double b) const { return secOf(b) - secOf(a); }
  double line(double beat) const { return on() ? secOf(beat) * first() / 60 : beat; }
  double unline(double w) const { return on() ? beatOf(w * 60 / first()) : w; }
  void set(double bpm0, bool ramp0, std::vector<TempoPt> changes);  // sorts, drops what is not usable, works out s
  bool operator==(const TempoMap& o) const;
  bool operator!=(const TempoMap& o) const { return !(*this == o); }
};

// A warped recording's markers (seconds of it, beats from `og` = the song beat of its beat 0) as (seconds of it, seconds from
// og), following the song: more points at every tempo change between two markers and every 1/2 beat of a glide, and the
// first and last stretch carried on to the recording's start and end (`length` seconds). Sorted. Only for a map that is on.
std::vector<std::pair<double, double>> warpLine(std::vector<std::pair<double, double>> marks, double length, double og, const TempoMap& m);

struct SigPt {
  double b = 0;
  int n = 4, d = 4, bar = 0;  // bar = the 0-based bar it starts at
  double barLen() const { return n * 4.0 / d; }
};
struct SigMap {
  std::vector<SigPt> list{SigPt{}};
  bool flat() const { return list.size() < 2 && list[0].n == 4 && list[0].d == 4; }
  struct Pos { int bar = 0; double start = 0, len = 4, in = 0; const SigPt* sig = nullptr; };
  const SigPt& at(double beat) const;
  Pos pos(double beat) const;
  double barStart(int bar) const;
  double nearestBar(double beat) const;  // the bar line closest to the beat
  double barAt(double beat) const { return pos(beat > 0 ? beat : 0).start; }                         // the start of the beat's bar
  double barEnd(double beat) const { const Pos p = pos(beat > 0 ? beat : 0); return p.in > 1e-6 ? p.start + p.len : p.start; }  // the first bar line at or after it
  double barsIn(double a, double b) const;  // how many bars from a to b, parts of a bar too
  std::string bar(double beat) const;      // "5"
  std::string barBeat(double beat) const;  // "5.2"
  void set(int n0, int d0, std::vector<SigPt> changes);  // changes land on bar lines
};

// a song value's own maps; bpm = its first tempo, as Song::bpm reads it
TempoMap tempoOf(const fm::Value& song, double bpm);
SigMap sigsOf(const fm::Value& song);

// ---- onto the engine's line (JSON text in and out; each returns its input when the map is off or the text is not usable)
std::string lineScene(const std::string& scene, const TempoMap& m);   // clips, notes, controller lanes, audio clips, 'tmap'
fm::Value lineNodeValue(const fm::Value& node, const TempoMap& m);        // one node of a scene: its clips and audio clips
fm::Value tmapOf(const TempoMap& m);                                      // the scene's 'tmap'
std::string lineNode(const std::string& node, const TempoMap& m);     // {"clips":[...]} of a launched clip
std::string lineAuto(const std::string& list, const TempoMap& m);     // the 'auto' list's points
std::string unlineTakes(const std::string& body, const TempoMap& m);  // a recording's answer: "beat":w back to song beats

}  // namespace fn::song
