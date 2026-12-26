// Fortuan Native: the listening model (see sound_model.h).
#include "samples/sound_model.h"

#include "../../dsp/al_resample.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

#include "frame/store.h"

namespace fn::smp {

namespace {
const std::string kFrom = "https://huggingface.co/Xenova/clap-htsat-unfused/resolve/c28f2883575e590e04d3146ff0713c2448d691ba/";

// Half the cores at most: the app and the rest of the computer go on beside it.
int threads() { return (int)std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u); }

const char* const kNoAnswer = "the model gave no answer";
// the word bank's file: the words it was made from, then the numbers
std::string bankStamp() {
  std::string t = std::string("FNBANK1 ") + SoundModel::kId;
  for (auto& w : soundBank()) t += "\n" + w;
  return ai::sha256(t.data(), t.size());
}
}  // namespace

std::shared_ptr<SoundModel> (*testSoundModel)() = nullptr;

const std::vector<ai::ModelFile>& SoundModel::files() {
  static const std::vector<ai::ModelFile> F = [] {
    std::vector<ai::ModelFile> v;
    auto add = [&](const char* at, const char* file, double bytes, const char* sha, const char* licence) {
      ai::ModelFile f;
      f.id = "clap-htsat-unfused";
      f.file = file;
      f.url = kFrom + at;
      f.sha256 = sha;
      f.mb = bytes / 1048576;
      f.licence = licence;
      v.push_back(std::move(f));
    };
    add("onnx/audio_model_quantized.onnx", "audio_model_quantized.onnx", 34301667, "3fcff2c8824e7bcb83a983f2a49edab3b60cbcf4872ac70efee517355173bd1f", "Apache-2.0");
    add("onnx/text_model_quantized.onnx", "text_model_quantized.onnx", 126603263, "1a3df8b197e249816e08415fd040434c44762b2eea7eb7bf8a48a0f0bf3c14e5", "Apache-2.0");
    add("vocab.json", "vocab.json", 798293, "ed19656ea1707df69134c4af35c8ceda2cc9860bf2c3495026153a133670ab5e", "MIT");
    add("merges.txt", "merges.txt", 456318, "1ce1664773c50f3e0cc8842619a93edc4624525b728b188a9e0be33b7726adc5", "MIT");
    return v;
  }();
  return F;
}

SoundModel::SoundModel(std::string modelsDir, std::string platform, ai::Http* http)
    : fStore(std::move(modelsDir), http), fRuntime(ai::ModelStore::onnxRuntime(platform)) {}

double SoundModel::missingMb() const {
  double mb = ai::OnnxRuntime::loaded() || fStore.installed(fRuntime) ? 0 : fRuntime.mb;
  for (auto& f : files()) if (!fStore.installed(f)) mb += f.mb;
  return mb;
}

bool SoundModel::ready(const ai::Progress& p, const std::atomic<bool>& cancel, std::string& err) {
  std::vector<const ai::ModelFile*> need;
  if (!ai::OnnxRuntime::loaded() && !fStore.installed(fRuntime)) need.push_back(&fRuntime);
  for (auto& f : files()) if (!fStore.installed(f)) need.push_back(&f);
  double all = 0, done = 0;
  for (auto* f : need) all += f->mb;
  for (auto* f : need) {
    if (cancel) { err = "stopped"; return false; }
    if (!fStore.fetch(*f, [&](double, double mb) { if (p) p(std::min(1.0, (done + std::min(mb, f->mb)) / all), done + mb); }, cancel, err)) return false;
    done += f->mb;
  }
  if (cancel) { err = "stopped"; return false; }
  if (!ai::OnnxRuntime::loaded() && !ai::OnnxRuntime::load(fStore.pathOf(fRuntime), err)) return false;
  return bank(cancel, err);
}

bool SoundModel::openText(std::string& err) {
  if (!fWords.ready()) {
    std::string vocab, merges;
    if (!frame::readFile(fStore.pathOf(files()[2]), &vocab) || !frame::readFile(fStore.pathOf(files()[3]), &merges)) { err = "the word list is missing"; return false; }
    if (!fWords.load(vocab, merges, err)) return false;
  }
  if (fText) return true;
  ai::OnnxRuntime* rt = ai::OnnxRuntime::loaded();
  if (!rt) { err = "ONNX Runtime is not loaded"; return false; }
  fText = rt->open(fStore.pathOf(files()[1]), threads(), err);
  return fText != nullptr;
}

bool SoundModel::readText(const std::string& text, std::vector<float>& v, std::string& err) {
  std::lock_guard<std::mutex> g(fTextM);
  if (!openText(err)) return false;
  ai::Tensor in;
  in.ints = fWords.ids(text);
  in.shape = {1, (int64_t)in.ints.size()};
  std::vector<ai::Tensor> out;
  if (!fText->run({{"input_ids", &in}}, {"text_embeds"}, out, err)) return false;
  if (out.empty() || out[0].data.size() != (size_t)kSoundDim) { err = "the model gave an unexpected shape"; return false; }
  v = std::move(out[0].data);
  if (!toUnit(v)) { err = kNoAnswer; return false; }
  return true;
}

bool SoundModel::readQuery(const std::string& words, std::vector<float>& v, std::string& err) {
  v.assign((size_t)kSoundDim, 0.f);
  for (auto& t : soundTexts(words)) {
    std::vector<float> one;
    if (!readText(t, one, err)) return false;
    for (size_t i = 0; i < v.size(); ++i) v[i] += one[i];
  }
  if (!toUnit(v)) { err = kNoAnswer; return false; }
  return true;
}

// Some samples lie close to every word. What a sample is close to on the average is taken off its score, so that a search
// finds what is closer to these words than to others. The mean of the closenesses is the closeness to the mean vector.
bool SoundModel::bank(const std::atomic<bool>& cancel, std::string& err) {
  {
    std::lock_guard<std::mutex> g(fM);
    if (!fBank.empty()) return true;
  }
  const std::string at = fStore.root() + "/" + files()[0].id + "/words.bank", stamp = bankStamp();
  const size_t bytes = (size_t)kSoundDim * 4;
  std::string data;
  std::vector<float> mean((size_t)kSoundDim, 0.f);
  bool kept = false;
  if (frame::readFile(at, &data) && data.size() == stamp.size() + bytes && data.compare(0, stamp.size(), stamp) == 0) {
    std::memcpy(mean.data(), data.data() + stamp.size(), bytes);
    kept = std::all_of(mean.begin(), mean.end(), [](float x) { return std::isfinite(x); });
  }
  if (!kept) {
    std::vector<double> sum((size_t)kSoundDim, 0.0);
    for (auto& w : soundBank()) {
      if (cancel) { err = "stopped"; return false; }
      std::vector<float> v;
      if (!readQuery(w, v, err)) return false;
      for (size_t i = 0; i < v.size(); ++i) sum[i] += v[i];
    }
    for (size_t i = 0; i < sum.size(); ++i) mean[i] = (float)(sum[i] / (double)soundBank().size());
    data = stamp;
    data.append((const char*)mean.data(), bytes);
    frame::writeFileAtomic(at, data);  // not written: worked out again at the next start
  }
  std::lock_guard<std::mutex> g(fM);
  fBank = std::move(mean);
  return true;
}

float SoundModel::baseOf(const std::vector<float>& v) const {
  std::lock_guard<std::mutex> g(fM);
  double s = 0;
  for (size_t i = 0; i < fBank.size() && i < v.size(); ++i) s += (double)fBank[i] * v[i];
  return (float)s;
}

bool SoundModel::hearMono(const std::vector<float>& x, const std::function<bool()>& stop, std::vector<float>& v, std::string& err) {
  if (x.empty()) { err = "no sound"; return false; }
  std::lock_guard<std::mutex> g(fAudioM);
  if (!fAudio) {
    ai::OnnxRuntime* rt = ai::OnnxRuntime::loaded();
    if (!rt) { err = "ONNX Runtime is not loaded"; return false; }
    fAudio = rt->open(fStore.pathOf(files()[0]), threads(), err);
    if (!fAudio) return false;
  }
  v.assign((size_t)kSoundDim, 0.f);
  for (size_t at : soundWindows(x.size())) {
    if (stop && stop()) { err = "stopped"; return false; }
    ai::Tensor in;
    in.shape = {1, 1, kSoundFrames, kSoundMels};
    in.data = fFront.levels(x.data() + at, x.size() - at);
    std::vector<ai::Tensor> out;
    if (!fAudio->run({{"input_features", &in}}, {"audio_embeds"}, out, err)) return false;
    if (out.empty() || out[0].data.size() != (size_t)kSoundDim || !toUnit(out[0].data)) { err = kNoAnswer; return false; }
    for (size_t i = 0; i < v.size(); ++i) v[i] += out[0].data[i];
  }
  if (!toUnit(v)) { err = kNoAnswer; return false; }
  return true;
}

SoundListener::Heard SoundModel::hear(const std::string& path, const std::function<bool()>& stop, SoundVec& out) {
  Pcm a;
  if (!decodeFile(path, a, 60) || a.L.empty()) return Heard::Unreadable;
  if (stop && stop()) return Heard::Later;
  std::vector<float> m(a.L.size());
  for (size_t i = 0; i < m.size(); ++i) {
    const float x = i < a.R.size() ? 0.5f * (a.L[i] + a.R[i]) : a.L[i];
    m[i] = std::isfinite(x) ? x : 0.f;
  }
  if (std::fabs(a.sr - kSoundRate) > 1e-9) {
    std::vector<float> y(std::max<size_t>(1, (size_t)std::floor((double)m.size() * kSoundRate / a.sr)));
    al::dsp::Resampler(a.sr, kSoundRate).run(m.data(), m.size(), 1, y.data(), y.size());
    m.swap(y);
  }
  std::vector<float> v;
  std::string err;
  if (hearMono(m, stop, v, err)) { out = soundVec(v, baseOf(v)); return Heard::Yes; }
  if (err == "stopped") return Heard::Later;
  if (err == kNoAnswer) return Heard::Unreadable;  // this one file, not the model
  std::lock_guard<std::mutex> g(fM);
  fBroken = err;
  return Heard::Broken;
}

void SoundModel::rest() {
  std::lock_guard<std::mutex> g(fAudioM);
  fAudio.reset();
}

std::string SoundModel::broken() const {
  std::lock_guard<std::mutex> g(fM);
  return fBroken;
}

}  // namespace fn::smp
