// Fortuan Native (task NUI stage 16): audio files in and out. Reads WAV (16/24/32-bit int, 32/64-bit float), FLAC and MP3,
// writes WAV (16 / 24 bit, 32-bit float), FLAC (16 / 24 bit, own encoder: fixed predictors + Rice codes) and MP3 (shine,
// LGPL, 44.1 / 48 / 32 kHz), and does the export's post-processing (loudness to a target, peak normalise, true-peak
// limiter, TPDF dither with optional noise shaping). Everything here is plain functions on a stereo float buffer.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::files {

struct Pcm {
  std::vector<float> L, R;  // R empty = mono
  double sr = 48000;
  size_t frames() const { return L.size(); }
  int channels() const { return R.empty() ? 1 : 2; }
};

// reading: WAV, FLAC, OGG (stb_vorbis), M4A (FAAD2) or MP3 (dr_mp3), told apart by the file's first bytes
bool readAudio(const std::string& path, Pcm& out, std::string& err);
bool readAudioBytes(const std::string& bytes, Pcm& out, std::string& err);

enum class Format { Wav, Flac, Mp3 };
struct WriteOpts {
  Format format = Format::Wav;
  int bits = 24;            // 16, 24, 32 (= float, WAV only; FLAC takes 24)
  int mp3Kbps = 320;
  bool dither = true;       // TPDF when the bits go down (16 / 24 bit)
  bool shape = false;       // + first-order noise shaping
  bool flacBest = true;     // FLAC: the smaller file, a little slower
  uint32_t seed = 0x2f6b3a1u;  // the dither's noise (a fixed seed: the same export twice = the same file)
};
// encodes to bytes; false + err (MP3 at a rate it cannot take, ...)
bool encodeAudio(const Pcm& in, const WriteOpts& o, std::string& bytes, std::string& err);
bool writeAudio(const std::string& path, const Pcm& in, const WriteOpts& o, std::string& err);
std::string formatExt(Format f);
// FLAC alone (the song file's audio parts use it too)
std::string encodeFlac(const Pcm& in, int bits);
std::string encodeFlac(const Pcm& in, const WriteOpts& o);

// ---- loudness and post-processing
struct Loudness {
  double integrated = -70;  // LUFS (ITU-R BS.1770-4, gated)
  double samplePeak = -120; // dBFS
  double truePeak = -120;   // dBTP (4x oversampled)
};
Loudness measure(const Pcm& in);

struct PostOpts {
  double lufsTarget = 0;    // 0 = off, else e.g. -14
  double normalizePeak = 1; // 1 = off, else the peak in dBFS (e.g. -1.0)
  bool limiter = true;      // true-peak safety limiter
  double ceiling = -1.0;    // dBTP
};
struct PostReport {
  Loudness before, after;
  double gainDb = 0;        // gain applied before the limiter
  double limitedDb = 0;     // the limiter's deepest reduction (negative)
};
PostReport postProcess(Pcm& io, const PostOpts& o);

// a short text report (loudness, peaks, what was done), one item per line
std::string reportText(const std::string& title, const PostReport& r, const std::string& file);

// int / float WAV files the engine writes (header and data, any size)
bool parseWav(const std::string& bytes, Pcm& out, std::string& err);

}  // namespace fn::files
