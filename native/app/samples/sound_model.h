// Fortuan Native: the model that hears what a sample sounds like and reads what somebody types, both as 512 numbers that lie
// close together when the words fit the sound. LAION CLAP (clap-htsat-unfused, Apache-2.0) as two quantized ONNX graphs,
// downloaded once from Hugging Face at a pinned revision (SHA-256 checked) and run on the CPU through ONNX Runtime
// (ai/onnx.h), like the stem splitter:
//   audio_model_quantized.onnx  input_features [1, 1, 1001, 64] -> audio_embeds [1, 512]
//   text_model_quantized.onnx   input_ids [1, n] (whole numbers, one text at a time) -> text_embeds [1, 512]
// Everything here blocks: the library's listening thread and a job thread call it, never the UI thread.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ai/models.h"
#include "ai/onnx.h"
#include "samples/library.h"
#include "samples/sound_math.h"

namespace fn::smp {

class SoundModel : public SoundListener {
 public:
  // whose numbers the side file holds; grows when the recipe changes (front end, windows, word bank)
  static constexpr const char* kId = "clap-htsat-unfused q8 r1";
  static const std::vector<ai::ModelFile>& files();  // audio graph, text graph, vocabulary, merges
  SoundModel(std::string modelsDir, std::string platform, ai::Http* http);

  virtual bool installed() const { return missingMb() <= 0; }  // the four files and ONNX Runtime are on this computer
  virtual double missingMb() const;                            // what is still to download
  // Downloads what is missing (progress over all of it), opens ONNX Runtime and gets the word bank ready (computed once,
  // then kept beside the model files). false + err; "stopped" when cancelled.
  virtual bool ready(const ai::Progress& p, const std::atomic<bool>& cancel, std::string& err);

  // unit vectors of 512
  bool hearMono(const std::vector<float>& mono48, const std::function<bool()>& stop, std::vector<float>& v, std::string& err);
  bool readText(const std::string& text, std::vector<float>& v, std::string& err);
  virtual bool readQuery(const std::string& words, std::vector<float>& v, std::string& err);  // the mean of its four texts
  float baseOf(const std::vector<float>& v) const;  // its mean closeness to the word bank

  // SoundListener
  Heard hear(const std::string& path, const std::function<bool()>& stop, SoundVec& out) override;
  void rest() override;         // closes the audio graph; the text graph stays for the next search
  virtual std::string broken() const;   // why it gave up ("" = it works)

 private:
  bool openText(std::string& err);  // fTextM is held
  bool bank(const std::atomic<bool>& cancel, std::string& err);
  ai::ModelStore fStore;
  ai::ModelFile fRuntime;
  SoundFront fFront;
  mutable std::mutex fAudioM, fTextM, fM;
  std::unique_ptr<ai::OnnxSession> fAudio, fText;
  WordPieces fWords;
  std::vector<float> fBank;     // the bank's mean vector: a dot product with it is the mean of the 127 closenesses
  std::string fBroken;
};
// tests, on every system: a stand-in for the model in the whole app (what SoundSearch uses instead of the real one)
extern std::shared_ptr<SoundModel> (*testSoundModel)();

}  // namespace fn::smp
