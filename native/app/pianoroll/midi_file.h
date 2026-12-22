// Fortuan Native (task NUI stage 10): Export MIDI (the page's project.exportMidi): a Standard MIDI File, type 1,
// 480 ticks a beat, the song's tempo and time signatures with every change (a glide as steps of 1/4 beat), one track per instrument track with notes. Muted clips and notes are left out.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::pr {
// clipIds empty = the whole song; returns the file's bytes ("" when there are no notes)
std::string midiFile(const song::Song& s, const std::vector<std::string>& clipIds);
// reads back the notes of a file midiFile wrote (tests): {track index, song beat, length, pitch, velocity 1..127}
struct MidiNote { int track; double beat, len; int p, v; };
// bpm = the first tempo; time = every tempo and time signature in the file ([0] at beat 0; empty lists when it has none)
struct MidiTime { std::vector<song::TempoPt> tempo; std::vector<song::SigPt> sigs; };
std::vector<MidiNote> readMidi(const std::string& bytes, double* bpm = nullptr, MidiTime* time = nullptr);
}  // namespace fn::pr
