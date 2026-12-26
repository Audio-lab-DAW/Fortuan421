// Fortuan Native: finding samples by how they sound, the part that needs no model and no app (docs/native-ui/sound-search.md):
//   - SoundFront: what the listening model hears: 10 s of mono at 48 kHz as 1001 x 64 mel levels in dB
//   - WordPieces: typed text as the numbers the word model reads (byte-level BPE, the RoBERTa / GPT-2 vocabulary)
//   - SoundVec: what a sample sounds like, 512 small numbers and its closeness to every word (base)
//   - the side file samples.sound next to samples.json
// The recipe is the published one of LAION CLAP; the numbers tests/sound_search_test.cpp checks come from the Python original.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fn::smp {

constexpr int kSoundRate = 48000;         // the model's sample rate
constexpr int kSoundWindow = 480000;      // samples it hears at a time (10 s)
constexpr int kSoundFrames = 1001, kSoundMels = 64;
constexpr int kSoundDim = 512;            // numbers per sound
constexpr double kSoundCut = 0.10;        // sound matches end this far under the best one
constexpr size_t kSoundMost = 150;        // and there are never more

// ---- sound -> what the model reads
class SoundFront {
 public:
  SoundFront();
  // mono at 48 kHz; shorter than the window: repeated, then silence; longer: its first 10 s. Returns [frame][mel] in dB
  std::vector<float> levels(const float* x, size_t n) const;

 private:
  struct Band { int from = 0; std::vector<double> w; };  // a mel filter: its first bin and its weights
  std::vector<Band> fBands;
  std::vector<double> fWin;
};
// where the windows of a file of n samples at 48 kHz start: at most four, spread evenly over what was read (60 s)
std::vector<size_t> soundWindows(size_t n);

// ---- text -> what the model reads
class WordPieces {
 public:
  bool load(const std::string& vocabJson, const std::string& mergesTxt, std::string& err);  // the files' contents
  bool ready() const { return !fIds.empty(); }
  std::vector<int64_t> ids(const std::string& text, size_t most = 77) const;  // 0, the pieces, 2
  static std::vector<std::string_view> split(std::string_view text);  // words, numbers, signs, each with the space before it

 private:
  void piece(std::string_view word, std::vector<int64_t>& out) const;
  std::unordered_map<std::string, int> fIds;
  std::unordered_map<std::string, int> fRank;  // "left right" -> its place in the list, first = joined first
  std::string fByte[256];                      // each byte as the visible character the vocabulary uses
};
// what a typed query is asked as: the mean of these four
std::vector<std::string> soundTexts(const std::string& words);
// typed text as it is asked and remembered: small letters, single spaces; "" = nothing to ask (nothing, or one plain letter)
std::string soundQuery(const std::string& typed);
// the word bank (127 kinds of sound): how close a sample is to all of them is taken off its score
const std::vector<std::string>& soundBank();

// ---- what a sample sounds like
struct SoundVec {
  int8_t q[kSoundDim] = {};  // the unit vector times 127
  float base = 0;            // its mean closeness to the word bank
  bool heard = false;        // false = the file could not be read: not tried again until it changes or the app starts again
};
bool toUnit(std::vector<float>& v);  // length 1; false = it has none
SoundVec soundVec(const std::vector<float>& unit, float base);
// a query made ready for many comparisons
struct SoundAsk {
  SoundAsk() = default;
  explicit SoundAsk(const std::vector<float>& unit);
  bool empty() const { return q.empty(); }
  double closeness(const SoundVec& v) const;               // cosine, -1..1
  double score(const SoundVec& v) const { return closeness(v) - v.base; }
  std::vector<int16_t> q;
};

// ---- the side file: one entry per sample, only for the model that made it
struct SoundEntry {
  std::string path;
  double size = 0, mtime = 0;
  std::shared_ptr<const SoundVec> v;
};
std::string packSounds(const std::string& model, const std::vector<SoundEntry>& e);
// false = not such a file, another format or another model; a file cut short gives the entries that are whole
bool unpackSounds(const std::string& data, const std::string& model, std::vector<SoundEntry>& out);

}  // namespace fn::smp
