// Fortuan Native (task NUI stage 15): the stem splitter with the page's model drop-down (task SGM, six choices):
//   n4   Balanced · 4 stems       HTDemucs v4 (Meta, MIT)         waveform in/out, 7.8 s chunks, 25 % linear cross-fades
//   n6   Balanced · 6 stems       HTDemucs v4 6s (Meta, MIT)
//   vox  Clean vocals             Mel-Band RoFormer Kim           spectrogram in/out (unblend's ONNX contract)
//   sw6  Best quality · 6 stems   BS-RoFormer SW
//   quick Quick (sketch)          built in (no model): harmonic/percussive split + bands
//   kar  Karaoke: lead / backing  Mel-Band RoFormer karaoke (aufr33, viperx): one complex mask over the input
// Native runs the models on the CPU through ONNX Runtime (onnx.h), always the fp32 files of the RoFormer models (the page
// needed WebGPU for them; ONNX Runtime on the CPU has no 4 GB limit). The STFT/iSTFT and chunking follow the page
// (index.html sgmSetup/sgmStft/sgmIstft/sgmSep, HTDemucs worker NEUW); not bit for bit (Ilja 21 Dec: it must work).
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "ai/audio.h"
#include "ai/models.h"
#include "ai/onnx.h"

namespace fn::ai {

struct StemModel {
  std::string key, label, model, best, group;
  std::vector<std::string> stems;
  std::vector<uint32_t> colors;  // ARGB
  int family = 0;                // 0 built in, 1 HTDemucs (waveform), 2 RoFormer (spectrogram)
  ModelFile file;                // what to download (family 1/2)
  // RoFormer: segment samples, FFT size, hop; ns = graph stems; comp = the graph gives stem 0, 'rest' = mix - stem 0;
  // kara = the karaoke file's packed input and complex-mask output
  int L = 0, nfft = 2048, hop = 512, ns = 1;
  bool comp = false, kara = false;
};

const std::vector<StemModel>& stemModels();  // in the drop-down's order
const StemModel* stemModel(const std::string& key);

struct SplitProgress {
  std::string phase;  // "runtime", "download", "load", "run", "done"
  double frac = 0, mb = 0;
};

struct SplitResult {
  std::vector<Audio> stems;      // one per model stem (empty Audio where not kept)
  std::vector<std::string> names;
  double seconds = 0;            // how long the split took
};

// The model step for tests and the real thing: takes a chunk's inputs, returns the outputs (named like the graph's).
using ModelRun = std::function<bool(const std::vector<std::pair<std::string, const Tensor*>>&, std::vector<Tensor>&, std::string&)>;

class StemSplitter {
 public:
  StemSplitter(ModelStore& store, std::string platform) : fStore(store), fPlat(std::move(platform)) {}
  // Blocking (job thread). keep[k] = build stem k (empty = all). Loads runtime + model on first use.
  bool split(const std::string& key, const Audio& in, const std::vector<bool>& keep, SplitResult& out,
             const std::function<void(const SplitProgress&)>& prog, const std::atomic<bool>& cancel, std::string& err);
  // The pieces, public for tests (run = a fake model):
  static bool demucs(const StemModel& m, const ModelRun& run, const Audio& in44, const std::vector<bool>& keep,
                     std::vector<Audio>& out, const std::function<void(double)>& p, const std::atomic<bool>& cancel,
                     std::string& err, int chunk = 343980);
  static bool roformer(const StemModel& m, const ModelRun& run, const Audio& in44, const std::vector<bool>& keep,
                       std::vector<Audio>& out, const std::function<void(double)>& p, const std::atomic<bool>& cancel,
                       std::string& err);
  static void quick(const Audio& in44, const std::vector<bool>& keep, std::vector<Audio>& out, const std::atomic<bool>& cancel);

 private:
  ModelStore& fStore;
  std::string fPlat;
  std::string fLoaded;
  std::unique_ptr<OnnxSession> fSess;
};

// STFT the page's way (reflect padding, centred frames, Hann, irfft ignoring DC/Nyquist imaginary parts). Public for tests.
struct Stft {
  Stft(int nfft, int hop, int L);
  int N, F, T, hop, L, P;
  std::vector<double> w, env;
  void forward(const float* x, float* re, float* im) const;    // x: L samples -> re/im [F*T] (f-major)
  void inverse(const float* re, const float* im, float* y) const;  // -> y: L samples
};

}  // namespace fn::ai
