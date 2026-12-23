// Fortuan Native: the song's own wavetables for Wavetable and Ballistic (song key "wtu"), as in the old web app: up to 16 frames,
// each 255 harmonics as a sine and a cosine part. Every edit gives a table a new number, so nothing that keeps one by its
// number (the engine, the pictures) can hold an old one.
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn::dev::wave {

constexpr int kHarmonics = 256, kFrames = 16;  // harmonic 0 is always silent
using Cycle = std::vector<float>;              // one turn of the wave

struct Frame { std::vector<double> a, b; };    // sine and cosine part of each harmonic
struct Table {
  long long number = 0;
  std::string name;
  std::vector<Frame> frames;
};

Frame analyse(const Cycle& c);                 // its harmonics, scaled to the strength every frame has
Cycle synth(const Frame& f, int points);
void smooth(Frame& f);                         // softens the top harmonics
void normalize(Frame& f);
void flip(Frame& f);
Table make(const std::string& name, const std::vector<Cycle>& cycles);

// a sound as cycles: a file of single cycles (256, 512, 1024 or 2048 samples each) gives one per cycle, a very short one is
// one cycle, anything else is cut into 16 snapshots along its length
std::vector<Cycle> slice(const std::vector<float>& x);

Table read(const fm::Value& v);
fm::Value write(const Table& t);
std::vector<Table> readAll(const fm::Value& wtu);
long long newNumber(const fm::Value& wtu);     // higher than any the song has
// a copy of the table an instrument plays now (inst: the song's value of a Wavetable or Ballistic)
Table copyOf(const fm::Value& inst, const fm::Value& wtu);

// which own table the instrument plays (osc 1: Ballistic's oscillator B); 0: a built-in one
long long playing(const fm::Value& inst, int osc = 0);
fm::Value play(const fm::Value& inst, long long number, int osc = 0);         // 0: the first built-in one
fm::Value repoint(const fm::Value& inst, long long from, long long to);       // null: it does not play `from`

}  // namespace fn::dev::wave
