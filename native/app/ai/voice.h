// Fortuan Native (task NUI stage 15b): AI voices, the port of desktop/voice-ai.js + voice-ai-worker.js (task Z2).
// Model: OpenVoice V2 tone-colour converter (MyShell, MIT) as two ONNX graphs (fp16 build by moonbox-dev, MIT), downloaded
// once from Hugging Face at a pinned revision (SHA-256 checked) and run on the CPU through ONNX Runtime (onnx.h):
//   ref_encoder.onnx  spectrogram [1, T, 513] -> the voice's tone colour (256 numbers)
//   converter.onnx    spectrogram [1, 513, T] + noise [1, 192, T] + source / target colour [1, 256, 1] -> audio
// Audio in and out is mono at 22050 Hz. "Make a voice" = the colour of an example recording (saved in
// <settings>/voice-ai/voices as JSON, usable in every song); "Sing with a voice" = a recording converted to that colour.
// Three built-in blends (VocalSet, CC BY 4.0) come from the page's VAIB table (their 0-semitone colours).
// Not ported (Ilja 21 Dec: it only has to work): the page's pitch fitting (moved colours per semitone, probe runs) and
// choir layers; the converted take is a new audio track instead of the Voice device's note-following render.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ai/audio.h"
#include "ai/models.h"
#include "ai/onnx.h"
#include "ai/stems.h"  // ModelRun

namespace fn::ai {

constexpr int kVoiceSr = 22050;

struct Voice {
  std::string id, name, from;
  double hz = 0;       // the voice's middle pitch (0 = not measured)
  bool builtin = false;
  std::vector<float> se;  // 256 numbers
};

class VoiceAi {
 public:
  VoiceAi(ModelStore& s, std::string platform, std::string dir);
  static const std::vector<ModelFile>& files();  // converter + ref_encoder
  bool installed() const;                        // runtime and both graphs on disk
  double downloadMb() const;                     // what is still missing
  // Blocking (job thread): runtime + both graphs, then opens the sessions.
  bool ready(const Progress& p, const std::atomic<bool>& cancel, std::string& err);

  std::vector<Voice> voices() const;  // built-in first, then saved (newest first)
  bool saveVoice(Voice& v, std::string& err);  // gives v an id
  bool removeVoice(const std::string& id);
  const std::string& voiceDir() const { return fVoices; }

  // Whole flows (blocking, job thread). Uses the stand-in runs when set (tests), else the real graphs.
  bool makeVoice(const std::string& name, const std::string& from, const Audio& example, Voice& out, std::string& err);
  bool sing(const Audio& rec, const Voice& v, Audio& out, const std::function<void(double)>& p, const std::atomic<bool>& cancel,
            std::string& err);
  ModelRun encRun, convRun;

  // The pieces, public for tests.
  static constexpr int NFFT = 1024, HOP = 256, NB = NFFT / 2 + 1;
  static std::vector<float> spectrogram(const std::vector<float>& x, int& T);  // [NB][T], like spectrogram_torch(center=False)
  static std::vector<float> noise(int t0, int T);                             // [192][T], fixed per frame index
  static bool embed(const ModelRun& enc, const std::vector<float>& x22, std::vector<float>& se, std::string& err);
  static bool convert(const ModelRun& conv, const std::vector<float>& x22, const std::vector<float>& src, const std::vector<float>& tgt,
                      std::vector<float>& y, const std::function<void(double)>& p, const std::atomic<bool>& cancel, std::string& err);
  static double voicedSeconds(const std::vector<float>& x22);  // how much of it is loud enough to be a voice

 private:
  bool runs(ModelRun& enc, ModelRun& conv, std::string& err);
  ModelStore& fStore;
  std::string fPlat, fVoices;
  std::mutex fM;
  std::unique_ptr<OnnxSession> fEnc, fConv;
};

}  // namespace fn::ai
