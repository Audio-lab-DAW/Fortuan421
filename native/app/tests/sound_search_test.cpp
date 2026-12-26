// Fortuan Native: typed search that finds samples by how they sound (docs/native-ui/sound-search.md).
//   fortuan_native_sound_search_test --out DIR [--theme ID] [--only views]      (exit 0 = every check passed)
// Always: the front end and the word pieces against the numbers of the Python original, the side file, the ranking, the scan
// on the listening thread, the download (with a stand-in server), the search with a stand-in model, alone and in the app,
// and what the user sees of it (sound_view_checks.h: --theme and --only are for that part).
// With the real model:
//   FN_ORT_LIB=/path/libonnxruntime.so FN_CLAP_DIR=/path (onnx/audio_model_quantized.onnx, onnx/text_model_quantized.onnx,
//   vocab.json, merges.txt)
//   FN_ESC_DIR=/path/ESC-50-master (audio/*.wav, meta/esc50.csv): 200 labelled recordings in a library, searched by words
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <thread>

#include "ai/onnx.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "platform/fontmgr.h"
#include "samples/install.h"
#include "samples/library.h"
#include "samples/sound_math.h"
#include "samples/sound_model.h"
#include "samples/sound_search.h"
#include "sound_words.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::smp;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  std::fflush(stdout);
  if (!ok) ++gFails;
}
double secs(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }
std::string num(double v, int digits = 3) {
  char b[40];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}
std::string U8(const fs::path& p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }

// the test signal of the original: a sweep with a tone that comes and goes, 2 s at 48 kHz
std::vector<float> signal() {
  std::vector<float> x(96000);
  const double pi = 3.14159265358979323846;
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = (double)i / 48000;
    x[i] = (float)(0.5 * std::sin(2 * pi * (200 * t + 400 * t * t)) + 0.25 * std::sin(2 * pi * 3000 * t) * ((int)std::floor(4 * t) % 2));
  }
  return x;
}
std::vector<float> axis(int i, double v = 1, int j = 0, double w = 0) {  // v along one direction, w along another, length 1
  std::vector<float> u((size_t)kSoundDim, 0.f);
  u[(size_t)i] += (float)v;
  u[(size_t)j] += (float)w;
  toUnit(u);
  return u;
}
std::string stem(const Sample& s) { return s.name; }
template <class V> std::string names(const V& v, size_t most = 12) {
  std::string o;
  for (size_t i = 0; i < v.size() && i < most; ++i) o += (i ? " " : "") + v[i].s.name;
  return o;
}

// ---------------------------------------------------------------------------------------------- the maths
void mathChecks() {
  const SoundFront front;
  const auto x = signal();
  auto t0 = std::chrono::steady_clock::now();
  const auto m = front.levels(x.data(), x.size());
  const double ms = secs(t0) * 1000;
  check(m.size() == (size_t)kSoundFrames * kSoundMels, "the front end gives 1001 x 64 levels (" + num(ms, 1) + " ms)");
  double sum = 0, lo = 1e9, hi = -1e9, off = 0;
  for (float v : m) { sum += v; lo = std::min(lo, (double)v); hi = std::max(hi, (double)v); }
  for (auto& p : kMelPoints) off = std::max(off, std::fabs(m[(size_t)p.frame * kSoundMels + (size_t)p.mel] - p.db));
  check(off < 0.01, "twelve levels as in the original, the furthest off by " + num(off, 5) + " dB");
  check(std::fabs(sum / (double)m.size() - kMelMean) < 0.001 && std::fabs(lo - kMelMin) < 0.001 && std::fabs(hi - kMelMax) < 0.001,
        "mean, least and most as in the original (" + num(sum / (double)m.size(), 4) + " dB)");
  check(front.levels(nullptr, 0).size() == m.size(), "no sound at all gives silence, not a crash");
  const float one = 0.5f;
  check(front.levels(&one, 1).size() == m.size(), "neither does a sample of one number");

  using W = std::vector<size_t>;
  check(soundWindows(48000) == W{0} && soundWindows(480000) == W{0} && soundWindows(500000) == W{0}, "up to 11 s: one window");
  check(soundWindows(720000) == (W{0, 240000}), "15 s: two, the first and the last 10 s");
  check(soundWindows(48000 * 60) == (W{0, 800000, 1600000, 2400000}) && soundWindows(48000 * 900).size() == 4 && soundWindows(48000 * 900).back() == 2400000,
        "a long file: four, spread over its first minute");

  WordPieces w;
  std::string err;
  check(!w.load("no json", "", err) && !w.ready() && !err.empty(), "a damaged word list is refused");
  check(w.load(kSmallVocab, kSmallMerges, err) && w.ready(), "the word list loads");
  int bad = 0;
  for (auto& [text, ids] : kTokens)
    if (w.ids(text) != ids) {
      ++bad;
      std::string got;
      for (auto i : w.ids(text)) got += " " + std::to_string(i);
      std::printf("     \"%s\" gave%s\n", text.c_str(), got.c_str());
    }
  check(bad == 0, std::to_string(kTokens.size()) + " texts are cut into the same pieces as the original");
  auto cut = [](const std::string& s) { std::string o; for (auto p : WordPieces::split(s)) o += "[" + std::string(p) + "]"; return o; };
  check(cut("we'll  go\t!'s 12a ") == "[we]['ll][ ][ go][\t][!'][s][ 12][a][ ]", "text is cut as the vocabulary expects: " + cut("we'll  go\t!'s 12a "));
  std::string big;
  for (int i = 0; i < 300; ++i) big += "car alarm ";
  check(w.ids(big).size() == 77 && w.ids(big).front() == 0 && w.ids(big).back() == 2, "a long text ends at 77 pieces");
  check(w.ids("") == (std::vector<int64_t>{0, 2}), "no text: only its two ends");
  check(soundQuery("  Car \t ALARM ") == "car alarm" && soundQuery("c").empty() && soundQuery("   ").empty() && soundQuery("\xE7\x8A\xAC") == "\xE7\x8A\xAC",
        "typed text is asked in small letters; a single letter is not asked");
  check(soundTexts("rain").size() == 4 && soundTexts("rain")[0] == "This is a sound of rain." && soundBank().size() == 127, "four texts a query, 127 words in the bank");

  // the small numbers against the whole ones
  std::mt19937 g(7);
  std::normal_distribution<float> d;
  double worst = 0;
  for (int k = 0; k < 200; ++k) {
    std::vector<float> a((size_t)kSoundDim), b((size_t)kSoundDim);
    for (auto& v : a) v = d(g);
    for (size_t i = 0; i < b.size(); ++i) b[i] = 0.4f * a[i] + d(g);
    toUnit(a);
    toUnit(b);
    double c = 0;
    for (size_t i = 0; i < a.size(); ++i) c += (double)a[i] * b[i];
    worst = std::max(worst, std::fabs(c - SoundAsk(b).closeness(soundVec(a, 0))));
  }
  check(worst < 0.012, "closeness from the small numbers is off by at most " + num(worst, 4));
  check(std::fabs(SoundAsk(axis(3)).closeness(soundVec(axis(3), 0)) - 1) < 1e-3 && std::fabs(SoundAsk(axis(3, -1)).closeness(soundVec(axis(3), 0)) + 1) < 1e-3,
        "a sound is as close as can be to itself, and nothing overflows");

  // the side file
  std::vector<SoundEntry> es;
  es.push_back({"/a/\xC3\xBC one.wav", 12345, 6789012345.0, std::make_shared<SoundVec>(soundVec(axis(1, 1, 2, 0.5), 0.25f))});
  es.push_back({"C:\\b\\two.wav", 1e12, 1, std::make_shared<SoundVec>(soundVec(axis(4), -0.5f))});
  es.push_back({"/unreadable.wav", 1, 1, std::make_shared<SoundVec>()});
  const std::string f = packSounds("m1", es);
  std::vector<SoundEntry> in;
  bool same = unpackSounds(f, "m1", in) && in.size() == 2;
  for (size_t i = 0; same && i < 2; ++i)
    same = in[i].path == es[i].path && in[i].size == es[i].size && in[i].mtime == es[i].mtime && in[i].v->heard && in[i].v->base == es[i].v->base &&
           !std::memcmp(in[i].v->q, es[i].v->q, kSoundDim);
  check(same, "the side file comes back as it was written; a sample that could not be read is not in it");
  check(!unpackSounds(f, "m2", in) && in.empty(), "another model's file is not used");
  check(unpackSounds(f.substr(0, f.size() - 100), "m1", in) && in.size() == 1, "a file cut short gives what is whole");
  bool held = true;
  for (size_t n = 0; n < f.size(); n += 7) { unpackSounds(f.substr(0, n), "m1", in); held = held && in.size() <= 2; }
  std::string wild = f;
  for (size_t i = 8; i < wild.size(); i += 3) wild[i] = (char)0xff;
  held = held && !unpackSounds(wild, "m1", in) && !unpackSounds("", "m1", in) && !unpackSounds("hello, no such file", "m1", in);
  check(held, "a damaged file does no harm");
}

// ---------------------------------------------------------------------------------------------- the library
// what each sample "sounds like", by its name
std::map<std::string, std::pair<std::vector<float>, float>> gSounds;
struct FakeListener : SoundListener {
  std::atomic<int> asked{0}, rests{0};
  std::atomic<bool> later{false}, broken{false};
  Heard hear(const std::string& path, const std::function<bool()>& stop, SoundVec& out) override {
    if (broken) return Heard::Broken;
    if (later || stop()) return Heard::Later;
    ++asked;
    auto it = gSounds.find(U8(fs::path(std::u8string(path.begin(), path.end())).stem()));
    if (it == gSounds.end()) return Heard::Unreadable;
    out = soundVec(it->second.first, it->second.second);
    return Heard::Yes;
  }
  void rest() override { ++rests; }
};
void wav(const fs::path& p, double hz, double len = 0.3) {
  std::vector<float> x((size_t)(44100 * len));
  for (size_t i = 0; i < x.size(); ++i) x[i] = (float)(0.4 * std::sin(6.283185307 * hz * (double)i / 44100));
  writeWav(p.string(), x, {}, 44100);
}
bool sampleNamed(const Library& lib, const std::string& n, Sample* out) {
  for (auto& s : lib.all()) if (stem(s) == n) { *out = s; return true; }
  return false;
}
bool waitFor(const std::function<bool()>& done, double most = 60) {
  const auto t0 = std::chrono::steady_clock::now();
  while (!done()) {
    if (secs(t0) > most) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return true;
}

// a folder of small sounds: direction 1 = "dog", 2 = "rain"
void makeSounds(const fs::path& dir) {
  fs::create_directories(dir);
  gSounds.clear();
  auto put = [&](const std::string& n, std::vector<float> v, float base) { gSounds[n] = {std::move(v), base}; wav(dir / (n + ".wav"), 200 + 20 * (double)gSounds.size()); };
  put("Dog bark", axis(1, 0.9, 9, 0.4), 0.16f);
  put("Doghouse door", axis(2, 0.3, 8, 0.9), 0.1f);  // has it in its name only
  put("take 01", axis(1, 0.80, 9, 0.60), 0.10f);     // 0.80 - 0.10 = 0.70
  put("take 02", axis(1, 0.84, 9, 0.5426), 0.30f);   // 0.84 - 0.30 = 0.54: closer, but close to everything
  put("take 03", axis(1, 0.75, 9, 0.6614), 0.09f);   // 0.66
  put("take 04", axis(1, 0.65, 9, 0.7599), 0.06f);   // 0.59: the last one that is less than 0.15 under the best
  put("take 05", axis(2, 0.95, 9, 0.3122), 0.10f);   // rain
  put("take 06", axis(5), 0.10f);
}

void libraryChecks(const fs::path& root) {
  const fs::path dir = root / "sounds";
  makeSounds(dir);
  const std::string index = (root / "lib" / "samples.json").string();
  const SoundAsk dog(axis(1)), rain(axis(2));
  Query q;
  q.text = "dog";
  {
    Library lib(index);
    lib.addFolder(dir.string());
    check(lib.soundCount().total == 8 && lib.soundTodo() == 8 && lib.hearNow() == 0, "without a listener nothing is heard");
    auto l = std::make_shared<FakeListener>();
    lib.setSoundListener(l, "m1");
    check(lib.hearNow() == 0, "a sample gets its fingerprint first");
    lib.listenNow();
    const uint64_t v0 = lib.version();
    check(lib.hearNow() == 8 && lib.soundTodo() == 0 && lib.version() > v0, "then all eight are heard, and the views are told");
    check(lib.search(q).size() == 2, "the search by name is what it was");
    auto m = lib.soundMatches(q, dog);
    check(names(m) == "take 01 take 03 take 04" && m[0].bySound, "\"dog\" by sound: the best first, what is close to everything and what is far under the best left out (" + names(m) + ")");
    check(m.size() == 3 && std::fabs(m[0].score - 0.70) < 0.01 && std::fabs(m[1].score - 0.66) < 0.01, "a score is the closeness less the sample's own mean");
    check(names(lib.soundMatches(q, dog, 0.2)) == "take 01 take 03 take 04 take 02", "with a wider cut: " + names(lib.soundMatches(q, dog, 0.2)));
    check(lib.soundMatches(q, dog, 2, 3).size() == 3, "never more than asked for");
    Query none;
    none.text = "zzz";
    check(names(lib.soundMatches(none, dog)) == "Dog bark take 01 take 03", "words that are in no name: only by sound (" + names(lib.soundMatches(none, dog)) + ")");
    check(names(lib.soundMatches(none, rain)) == "take 05", "\"rain\": the one that sounds like it");
    Sample s;
    check(sampleNamed(lib, "take 03", &s), "a sample is found by its name");
    lib.setFav(s.path, true);
    lib.putColor(s.path, 0xff00ff00, true);
    Query fav = q;
    fav.favOnly = true;
    check(names(lib.soundMatches(fav, dog)) == "take 03", "only favourites: also by sound");
    Query col = q;
    col.color = 0xff00ff00;
    check(names(lib.soundMatches(col, dog)) == "take 03", "only one colour: also by sound");
    Query kind = q;
    kind.kind = "loop";
    check(lib.soundMatches(kind, dog).empty(), "only loops: none of these short sounds");
    check(lib.soundMatches(q, SoundAsk()).empty(), "nothing asked, nothing found");
    lib.save();
    check(fs::exists(lib.soundPath()) && fs::file_size(lib.soundPath()) > 8 * 512, "samples.sound lies beside samples.json");
    // a changed file is heard again, the others are not
    check(sampleNamed(lib, "take 05", &s), "take 05 is there");
    wav(dir / "take 05.wav", 900, 0.5);
    const int before = l->asked;
    lib.rescan();
    lib.listenNow();
    check(lib.hearNow() == 1 && l->asked == before + 1, "a changed file is heard again, only that one");
    lib.save();
  }
  {
    Library lib(index);
    check(lib.load() && lib.soundTodo() == 8, "the next start: the side file is not read while the feature is off");
    auto l = std::make_shared<FakeListener>();
    lib.setSoundListener(l, "m1");
    check(lib.soundTodo() == 0 && names(lib.soundMatches(q, dog)) == "take 01 take 03 take 04" && l->asked == 0, "switched on: everything is still known");
    lib.setSoundListener(l, "m2");
    check(lib.soundTodo() == 8, "a new model starts over");
  }
  {  // the listening thread
    fs::remove(root / "lib" / "samples.sound");
    Library lib(index);
    lib.load();
    std::atomic<bool> playing{true};
    auto l = std::make_shared<FakeListener>();
    lib.startIdle([&] { return playing.load(); });
    lib.setSoundListener(l, "m1");
    const bool waits = waitFor([&] { return lib.idleWaits() >= 2; });
    check(waits && l->asked == 0 && lib.soundTodo() == 8, "nothing is heard while the song plays");
    playing = false;
    check(waitFor([&] { return lib.soundTodo() == 0 && l->rests > 0; }) && l->asked == 8, "stopped: the thread hears all eight, then lets the model go");
    check(waitFor([&] { return fs::exists(lib.soundPath()); }), "and writes the side file");
    lib.stopIdle();
    lib.setSoundListener(nullptr, "m1");
    auto b = std::make_shared<FakeListener>();
    b->broken = true;
    lib.setSoundListener(b, "m3");
    lib.startIdle([] { return false; });
    check(waitFor([&] { return b.use_count() == 1; }), "a model that does not work is dropped, the thread goes on");
    auto w = std::make_shared<FakeListener>();
    w->later = true;
    lib.setSoundListener(w, "m3");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    auto t0 = std::chrono::steady_clock::now();
    lib.stopIdle();
    check(secs(t0) < 2, "closing does not wait for a listener that wants to be asked later");
  }
}

// a library of n made-up samples: how long a search takes
void speedChecks(const fs::path& root) {
  const int n = 100000;
  const std::string index = (root / "many" / "samples.json").string();
  fs::create_directories(root / "many");
  std::mt19937 g(3);
  std::normal_distribution<float> d;
  std::vector<SoundEntry> es;
  frame::Json j = frame::Json::object(), S = frame::Json::array(), F = frame::Json::array();
  std::vector<std::vector<float>> kinds;
  for (int k = 0; k < 50; ++k) { std::vector<float> v((size_t)kSoundDim); for (auto& x : v) x = d(g); toUnit(v); kinds.push_back(v); }
  for (int i = 0; i < n; ++i) {
    char name[32];
    std::snprintf(name, sizeof name, "s%06d", i);
    SoundEntry e;
    e.path = std::string("/many/") + name + ".wav";
    e.size = i;
    e.mtime = 1;
    std::vector<float> v = kinds[(size_t)i % 50];
    for (auto& x : v) x += 0.05f * d(g);
    toUnit(v);
    e.v = std::make_shared<SoundVec>(soundVec(v, 0.1f));
    frame::Json o = frame::Json::object(), a = frame::Json::object();
    a.set("v", 1).set("kind", "one-shot");
    o.set("path", e.path).set("name", std::string(name)).set("folder", "/many").set("size", e.size).set("mtime", 1).set("a", a);
    S.push(o);
    es.push_back(std::move(e));
  }
  j.set("folders", F).set("samples", S);
  Library lib(index);
  lib.fromJson(j);
  { std::ofstream f(lib.soundPath(), std::ios::binary); const std::string b = packSounds("m", es); f.write(b.data(), (std::streamsize)b.size()); }
  auto t0 = std::chrono::steady_clock::now();
  lib.setSoundListener(std::make_shared<FakeListener>(), "m");
  const double read = secs(t0) * 1000;
  check(lib.soundTodo() == 0, "100,000 samples and their sounds are read in " + num(read, 0) + " ms (not on the UI thread), the side file has " + num((double)fs::file_size(lib.soundPath()) / 1e6, 1) + " MB");
  Query q;
  q.text = "zzz";
  const SoundAsk ask(kinds[7]);
  double best = 1e9, all = 0;
  size_t found = 0;
  for (int k = 0; k < 10; ++k) {
    t0 = std::chrono::steady_clock::now();
    found = lib.soundMatches(q, ask).size();
    const double ms = secs(t0) * 1000;
    best = std::min(best, ms);
    all += ms;
  }
  t0 = std::chrono::steady_clock::now();
  lib.search(q);
  const double byName = secs(t0) * 1000;
  std::printf("     by sound over %d samples: %.1f ms on the average, %.1f at best; by name: %.1f ms\n", n, all / 10, best, byName);
  check(found == kSoundMost && best < 250, "a search by sound over 100,000 samples takes " + num(best, 1) + " ms and gives " + std::to_string(found));
}

// ---------------------------------------------------------------------------------------------- the search
// a server: hands out the real files when there are any, else whatever the test wants
struct FileServer : ai::Http {
  fs::path from;
  std::string body = "not the model";
  int status = 200, asked = 0;
  std::atomic<bool> hang{false};
  std::vector<std::string> urls;
  ai::HttpResponse send(const ai::HttpRequest& r) override {
    ++asked;
    urls.push_back(r.url);
    ai::HttpResponse a;
    while (hang && !stop) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    if (stop) { a.err = "stopped"; return a; }
    a.status = status;
    const size_t at = r.url.find("691ba/");
    a.body = from.empty() || at == std::string::npos ? body : slurp(from / r.url.substr(at + 6));
    return a;
  }
};
// a stand-in for the model: knows a few words, hears by name (gSounds)
struct StandIn : SoundModel {
  StandIn() : SoundModel("", "linux-x64", nullptr) {}
  FakeListener ears;
  static inline std::atomic<int> reads{0};
  static inline std::atomic<bool> slow{false}, fails{false};
  static inline std::atomic<double> missing{0}, part{0};  // MB to download, and how much of it is here
  static inline std::atomic<bool> asleep{false}, asCar{false};
  double missingMb() const override { return missing; }
  bool ready(const ai::Progress& p, const std::atomic<bool>& cancel, std::string& err) override {
    while (missing > 0 && !cancel) {
      if (p) p(part, missing * part);
      if (part >= 1) missing = 0;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    while (asleep && !cancel) std::this_thread::sleep_for(std::chrono::milliseconds(1));  // it gets ready
    if (cancel) err = "stopped";
    return !cancel;
  }
  bool readQuery(const std::string& w, std::vector<float>& v, std::string& err) override {
    ++reads;
    while (slow) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if (fails) { err = "it does not work"; return false; }
    v = w == "dog" || w == "car" || asCar ? axis(1) : w == "rain" ? axis(2) : axis(20);
    return true;
  }
  static inline std::atomic<int> most{1 << 30};  // so many more are heard, then it wants to be asked later
  Heard hear(const std::string& p, const std::function<bool()>& stop, SoundVec& out) override {
    if (most <= 0) return Heard::Later;
    const Heard h = ears.hear(p, stop, out);
    most -= h != Heard::Later;
    return h;
  }
  void rest() override {}
};

using State = SoundSearch::State;
bool pumpTill(SoundSearch& s, const std::function<bool()>& done, double most = 120) {
  return waitFor([&] { s.pump(); return done(); }, most);
}

void searchChecks(const fs::path& root) {
  const fs::path dir = root / "sounds";
  {
    Library lib;
    SoundSearch none(lib, {(root / "nothing").string(), "linux-x64", nullptr, {}, {}});
    none.enable();
    check(none.state() == State::Unavailable && !none.on() && !none.busy(), "no network layer and no model files: not available, switching it on does nothing");
  }
  {  // the download
    Library lib;
    auto http = std::make_unique<FileServer>();
    FileServer* srv = http.get();
    std::vector<bool> kept;
    std::atomic<int> woken{0};
    int told = 0;
    SoundSearch s(lib, {(root / "dl").string(), "linux-x64", std::move(http), [&] { ++woken; }, [&](bool on) { kept.push_back(on); }});
    const int tok = s.observe([&] { ++told; });
    check(s.state() == State::Off && s.downloadMb() > 150 && s.downloadMb() < 175, "off at first; it says how much it would download: " + num(s.downloadMb(), 0) + " MB");
    check(srv->asked == 0 && lib.soundTodo() == 0, "and asks nobody for anything");
    srv->hang = true;
    s.enable();
    s.enable();
    check(s.state() == State::Downloading && s.on() && kept == std::vector<bool>{true}, "switched on: it downloads, and the switch is kept");
    waitFor([&] { return srv->asked > 0; });
    s.disable();
    check(s.state() == State::Off && kept.back() == false && pumpTill(s, [&] { return !s.busy(); }, 10), "switched off while it downloads: the download ends at once");
    srv->hang = false;
    srv->status = 404;
    s.enable();
    pumpTill(s, [&] { return s.state() == State::Failed; }, 10);
    check(s.state() == State::Failed && !s.error().empty(), "the server does not have it: " + s.error());
    srv->status = 200;
    s.enable();
    pumpTill(s, [&] { return s.state() != State::Downloading && s.state() != State::Preparing; }, 10);
    check(s.state() == State::Failed && !s.error().empty() && s.on(), "a wrong file is not used: " + s.error());
    check(woken > 0 && told >= 6, "the app is woken and the views are told at every step");
    bool here = true;
    for (auto& u : srv->urls) here = here && (u.rfind("https://huggingface.co/", 0) == 0 || u.rfind("https://github.com/", 0) == 0);
    check(here && !srv->urls.empty(), "only huggingface.co and github.com are asked");
    s.unobserve(tok);
  }
  {  // the search, with a stand-in for the model
    testSoundModel = []() -> std::shared_ptr<SoundModel> { return std::make_shared<StandIn>(); };
    Library lib;
    lib.addFolder(dir.string());
    lib.listenNow();
    int told = 0;
    SoundSearch s(lib, {"", "linux-x64", nullptr, {}, {}});
    s.observe([&] { ++told; });
    Query q;
    q.text = "dog";
    auto r = s.search(q);
    check(r.list.size() == 2 && r.byName == 2 && !r.waiting, "off: the search finds names, as ever");
    s.enable();
    check(pumpTill(s, [&] { return s.state() == State::Ready; }, 10), "switched on, it is ready");
    lib.hearNow(4);
    check(s.progress().done == 4 && s.progress().total == 8, "progress: 4 of 8");
    lib.hearNow();
    const uint64_t v0 = lib.version();
    told = 0;
    r = s.search(q);
    check(r.waiting && r.list.size() == 2, "the first time the names are there at once, the sounds follow");
    check(pumpTill(s, [&] { return told > 0; }, 10) && lib.version() > v0, "the view is told when the words are read");
    r = s.search(q);
    check(!r.waiting && r.byName == 2 && names(r.list) == "Dog bark Doghouse door take 01 take 03 take 04", "names first, then sounds: " + names(r.list));
    check(!r.list[1].bySound && r.list[2].bySound && r.list[0].score > r.list[1].score, "each says what it was found by, and how much it sounds like it");
    q.text = "  DOG ";
    check(!s.search(q).waiting, "the same words in capitals are known already");
    q.text = "";
    check(s.search(q).list.size() == 8 && !s.search(q).waiting, "no words: the whole library");
    // while somebody types only the newest words wait
    StandIn::slow = true;
    const int reads = StandIn::reads;
    for (const char* t : {"ra", "rai", "rain w", "rain"}) { q.text = t; s.search(q); }
    StandIn::slow = false;
    check(pumpTill(s, [&] { return !s.search(q).waiting; }, 10) && StandIn::reads == reads + 2 && names(s.search(q).list) == "take 05", "typing: the words in between are not read");
    for (int i = 0; i < 40; ++i) { q.text = "word " + std::to_string(i); s.search(q); pumpTill(s, [&] { return !s.search(q).waiting; }, 10); }
    q.text = "word 39";
    const bool last = !s.search(q).waiting;
    q.text = "rain";
    check(last && s.search(q).waiting, "the last 32 are remembered");
    pumpTill(s, [&] { return !s.search(q).waiting; }, 10);
    StandIn::fails = true;
    q.text = "something new";
    s.search(q);
    pumpTill(s, [&] { return s.state() == State::Failed; }, 10);
    check(s.state() == State::Failed && s.search(q).byName == 0 && !s.search(q).waiting, "a model that fails says so: " + s.error());
    StandIn::fails = false;
    s.enable();
    check(pumpTill(s, [&] { return s.state() == State::Ready; }, 10), "and can be tried again");
    s.disable();
    q.text = "dog";
    check(s.state() == State::Off && s.search(q).list.size() == 2, "switched off: names only");
    testSoundModel = nullptr;
  }
}

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

void appChecks(const fs::path& root) {
  TestHost host;
  host.dir = (root / "state").string();
  fs::create_directories(host.dir);
  {
    AppCore app(host, 0, false);
    SoundSearch& s = app.samples()->sound;
    check(!s.on() && (s.state() == State::Off || s.state() == State::Unavailable) && !app.frame().prefs.flag(kSoundSearchPref), "in the app it is off until the user asks for it");
  }
  testSoundModel = []() -> std::shared_ptr<SoundModel> { return std::make_shared<StandIn>(); };
  auto ready = [](AppCore& app) { return waitFor([&] { app.engineReady(); return app.samples()->sound.state() == State::Ready; }, 20); };
  {
    AppCore app(host, 0, false);
    app.samples()->lib.addFolder((root / "sounds").string());
    app.frame().prefs.set(kSoundSearchPref, frame::Json(true));
    check(app.samples()->sound.on() && ready(app), "the setting switches it on");
    SoundSearch& s = app.samples()->sound;
    check(waitFor([&] { return s.progress().total == 8 && s.progress().done == 8; }), "the app hears the samples by itself while the song stands");
    Query q;
    q.text = "dog";
    s.search(q);
    waitFor([&] { app.engineReady(); return !s.search(q).waiting; }, 20);
    check(names(s.search(q).list) == "Dog bark Doghouse door take 01 take 03 take 04", "and finds them: " + names(s.search(q).list));
    app.frame().prefs.save();
  }
  {
    AppCore app(host, 0, false);
    check(app.samples()->sound.on() && ready(app), "the next start: still on, ready by itself");
    check(app.samples()->sound.progress().done == 8, "and nothing has to be heard again");
    app.samples()->sound.disable();
    check(!app.frame().prefs.flag(kSoundSearchPref), "switched off, the setting follows");
  }
  testSoundModel = nullptr;
}

// ---------------------------------------------------------------------------------------------- the real model
struct Row { std::string file, what; int target = 0; };
std::vector<Row> escRows(const fs::path& esc) {
  std::vector<Row> v;
  std::istringstream in(slurp(esc / "meta" / "esc50.csv"));
  std::string line;
  std::getline(in, line);
  while (std::getline(in, line)) {
    std::vector<std::string> c;
    std::istringstream l(line);
    for (std::string x; std::getline(l, x, ',');) c.push_back(x);
    if (c.size() < 4) continue;
    Row r{c[0], c[3], std::atoi(c[2].c_str())};
    std::replace(r.what.begin(), r.what.end(), '_', ' ');
    v.push_back(std::move(r));
  }
  return v;
}

void realChecks(const fs::path& root, const char* ort, const char* clap, const char* esc) {
  std::string err;
  if (!ai::OnnxRuntime::load(ort, err)) { check(false, "ONNX Runtime loads: " + err); return; }
  const std::string index = (root / "real" / "samples.json").string();
  Library lib(index);
  auto http = std::make_unique<FileServer>();
  http->from = clap;
  FileServer* srv = http.get();
  SoundSearch s(lib, {(root / "models").string(), "linux-x64", std::move(http), {}, {}});
  double seen = 0;
  bool preparing = false, back = false;
  auto t0 = std::chrono::steady_clock::now();
  s.enable();
  const bool ok = pumpTill(s, [&] {
    const double f = s.downloadFrac();
    back = back || f < seen;
    seen = f;
    preparing = preparing || s.state() == State::Preparing;
    return s.state() == State::Ready || s.state() == State::Failed;
  }, 300);
  check(ok && s.state() == State::Ready, "the real files are downloaded (from this disk), their checksums hold, the model is ready in " + num(secs(t0), 1) + " s " + s.error());
  if (s.state() != State::Ready) return;
  check(srv->asked == 4 && seen > 0.999 && !back && preparing, "four files, the progress only grows, then it prepares");
  check(fs::exists(root / "models" / "clap-htsat-unfused" / "words.bank"), "the word bank's numbers are kept");

  // the numbers of the original
  SoundModel m((root / "models").string(), "linux-x64", nullptr);
  const std::atomic<bool> go{false};
  t0 = std::chrono::steady_clock::now();
  check(m.installed() && m.ready({}, go, err), "a second start opens it in " + num(secs(t0) * 1000, 0) + " ms " + err);
  WordPieces w;
  int bad = 0;
  check(w.load(slurp(fs::path(clap) / "vocab.json"), slurp(fs::path(clap) / "merges.txt"), err), "the whole vocabulary loads " + err);
  for (auto& [text, ids] : kTokens) bad += w.ids(text) != ids;
  check(bad == 0, "and gives the original's pieces");
  std::vector<float> a;
  check(m.hearMono(signal(), {}, a, err), "the test signal is heard " + err);
  double off = 0;
  for (size_t i = 0; i < 8 && i < a.size(); ++i) off = std::max(off, (double)std::fabs(a[i] - kAudio8[i]));
  check(off < 0.02, "its numbers are the original's, off by at most " + num(off, 4));
  t0 = std::chrono::steady_clock::now();
  std::vector<float> qv;
  const bool read = m.readQuery("dog", qv, err);
  std::printf("     the first words after a start take %.0f ms (the word model is opened)\n", secs(t0) * 1000);
  check(read, "words are read " + err);
  for (auto& t : kRealTexts) {
    std::vector<float> v;
    if (!m.readText(t.text, v, err)) { check(false, err); continue; }
    double d = 0, c = 0;
    for (size_t i = 0; i < 8; ++i) d = std::max(d, (double)std::fabs(v[i] - t.first8[i]));
    for (size_t i = 0; i < v.size(); ++i) c += (double)v[i] * a[i];
    check(d < 0.02 && std::fabs(c - t.cos) < 0.02, std::string("\"") + t.text + "\": closeness " + num(c) + ", the original's " + num(t.cos));
  }
  t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 10; ++i) m.readQuery("car alarm", qv, err);
  std::printf("     words are read in %.1f ms (four texts)\n", secs(t0) * 100);
  if (!esc) return;

  // 200 labelled recordings, 4 of each of 50 kinds, copied under names that say nothing
  const fs::path dir = root / "recordings";
  fs::create_directories(dir);
  std::map<std::string, std::string> kindOf;  // copy's name -> what it is
  std::map<std::string, int> per;
  std::vector<std::string> kinds;
  for (auto& r : escRows(esc)) {
    if (per[r.what]++ >= 4) continue;
    if (per[r.what] == 1) kinds.push_back(r.what);
    char n[16];
    std::snprintf(n, sizeof n, "x%04zu", kindOf.size() * 7919 % 10000);
    fs::copy_file(fs::path(esc) / "audio" / r.file, dir / (std::string(n) + ".wav"), fs::copy_options::overwrite_existing);
    kindOf[n] = r.what;
  }
  lib.addFolder(dir.string());
  check(lib.size() == 200 && kindOf.size() == 200, "200 recordings of " + std::to_string(kinds.size()) + " kinds in the library");
  lib.listenNow();
  t0 = std::chrono::steady_clock::now();
  const int heard = lib.hearNow();
  const double per1 = secs(t0) / 200;
  check(heard == 200 && s.progress().done == 200, "all are heard, " + num(per1) + " s each (" + std::to_string(std::thread::hardware_concurrency()) + " cores here)");
  auto find = [&](const std::string& words) {
    Query q;
    q.text = words;
    SoundResults r = s.search(q);
    if (r.waiting) { pumpTill(s, [&] { return !s.busy(); }); s.pump(); r = s.search(q); }
    return r;
  };
  for (const char* t : {"dog", "car", "water", "rain", "car alarm", "beep", "birds", "baby"}) {
    const SoundResults r = find(t);
    std::string top;
    for (size_t i = 0; i < r.list.size() && i < 8; ++i) top += (i ? ", " : "") + kindOf[r.list[i].s.name] + " " + num(r.list[i].score, 2);
    std::printf("     \"%s\" (%zu found): %s\n", t, r.list.size(), top.c_str());
  }
  // what is shown: the results have to be right; how many of the four there are depends on the cut
  auto shown = [&](const char* words, size_t least, std::vector<std::string> good, size_t wrong = 0) {
    const SoundResults r = find(words);
    size_t n = 0;
    for (auto& m : r.list) n += std::count(good.begin(), good.end(), kindOf[m.s.name]) > 0;
    check(n >= least && n + wrong >= r.list.size(), std::string("\"") + words + "\": " + std::to_string(r.list.size()) + " shown, " + std::to_string(n) + " of them right");
  };
  shown("dog", 3, {"dog"});
  shown("car", 2, {"car horn", "engine", "siren"}, 1);  // the fourth and last one is a mouse click
  shown("rain", 3, {"rain"});
  shown("water", 3, {"water drops", "pouring water", "rain", "sea waves", "toilet flush", "washing machine", "drinking sipping"});
  // every kind by its own name: the order (the first four of all 200, nothing cut), then what each cut would show
  int first = 0, four = 0;
  std::map<std::string, SoundAsk> asks;
  for (auto& k : kinds) {
    std::vector<float> v;
    if (!m.readQuery(k, v, err)) { check(false, err); return; }
    asks[k] = SoundAsk(v);
    Query q;
    q.text = "zzz";
    const auto r = lib.soundMatches(q, asks[k], 9, 4);
    for (size_t i = 0; i < r.size(); ++i) { const bool is = kindOf[r[i].s.name] == k; four += is; first += is && i == 0; }
  }
  check(first >= 42 && four >= 150, "50 kinds asked by name: the first result is right for " + std::to_string(first) + ", of the first four " + num(four / 2.0, 1) + " %");
  for (double cut : {0.05, 0.10, 0.15, 0.20, 0.25}) {
    int n = 0, right = 0;
    for (auto& k : kinds) {
      Query q;
      q.text = "zzz";
      for (auto& x : lib.soundMatches(q, asks[k], cut)) { ++n; right += kindOf[x.s.name] == k; }
    }
    std::printf("     cut %.2f: %.1f shown a search, %.0f %% of them right, %.0f %% of the right ones shown\n", cut, n / 50.0, 100.0 * right / n, right / 2.0);
  }
  // the next start: all of it known
  Library again(index);
  lib.save();
  again.load();
  again.setSoundListener(std::make_shared<FakeListener>(), SoundModel::kId);
  check(again.soundTodo() == 0, "after a restart nothing has to be heard again");
}

// the whole app with the real files in its settings folder: its own thread hears, its own wake-ups bring the answers
void realAppChecks(const fs::path& root, const char* esc) {
  TestHost host;
  const fs::path state = root / "real-app", dir = root / "few";
  host.dir = state.string();
  fs::create_directories(state);
  fs::create_directories(dir);
  std::error_code ec;
  fs::rename(root / "models", state / "models", ec);
  std::map<std::string, std::string> kindOf;
  std::map<std::string, int> per;
  for (auto& r : escRows(esc)) {
    if ((r.what != "dog" && r.what != "rain" && r.what != "church bells") || per[r.what]++ >= 3) continue;
    const std::string n = "y" + std::to_string(kindOf.size());
    fs::copy_file(fs::path(esc) / "audio" / r.file, dir / (n + ".wav"), fs::copy_options::overwrite_existing);
    kindOf[n] = r.what;
  }
  AppCore app(host, 0, false);
  SoundSearch& s = app.samples()->sound;
  check(!ec && s.state() == State::Off && s.downloadMb() <= 0, "the app finds the files that are there: nothing to download");
  app.samples()->lib.addFolder(dir.string());
  s.enable();
  check(waitFor([&] { app.engineReady(); return s.state() == State::Ready; }), "it gets ready " + s.error());
  check(waitFor([&] { return s.progress().total == 9 && s.progress().done == 9; }), "its thread hears the nine samples");
  Query q;
  q.text = "dog";
  check(s.search(q).waiting && waitFor([&] { app.engineReady(); return !s.search(q).waiting; }), "the words are read");
  const auto r = s.search(q);
  size_t dogs = 0;
  for (auto& m : r.list) dogs += kindOf[m.s.name] == "dog";
  check(dogs >= 2 && dogs == r.list.size(), "\"dog\" in the app: " + std::to_string(r.list.size()) + " shown, all dogs");
}
}  // namespace

#include "sound_view_checks.h"

int main(int argc, char** argv) {
  std::string out = "out-sound-search", theme, only;
  for (int i = 1; i + 1 < argc; ++i) {
    if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
    if (!std::strcmp(argv[i], "--theme")) theme = argv[i + 1];
    if (!std::strcmp(argv[i], "--only")) only = argv[i + 1];  // views
  }
  const fs::path root = fs::absolute(out);
  fs::create_directories(root);
  if (only != "views") {
    mathChecks();
    libraryChecks(root);
    speedChecks(root);
    searchChecks(root);
    appChecks(root);
  }
  viewChecks(root, theme);
  const char *ort = std::getenv("FN_ORT_LIB"), *clap = std::getenv("FN_CLAP_DIR"), *esc = std::getenv("FN_ESC_DIR");
  if (ort && clap) {
    realChecks(root, ort, clap, esc);
    if (esc) realAppChecks(root, esc);
  }
  else std::printf("     the real model was not asked (FN_ORT_LIB and FN_CLAP_DIR are not set)\n");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
