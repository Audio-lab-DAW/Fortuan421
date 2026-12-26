// Fortuan Native: training a Cortex model from recordings (train.h).
#include "ai/train.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "files/audio.h"
#include "frame/json.h"

namespace fs = std::filesystem;

namespace fn::ai {

namespace {
fs::path P(const std::string& s) { return fs::u8path(s); }
std::string U(const fs::path& p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string readAll(const std::string& p) {
  std::ifstream f(P(p), std::ios::binary);
  return f ? std::string((std::istreambuf_iterator<char>(f)), {}) : std::string();
}
// whole or not at all
bool writeAll(const std::string& p, const std::string& d) {
  const std::string part = p + ".part";
  {
    std::ofstream f(P(part), std::ios::binary);
    f.write(d.data(), (std::streamsize)d.size());
    if (!f) return false;
  }
  std::error_code ec;
  fs::rename(P(part), P(p), ec);
  return !ec;
}
std::string hex(uint64_t v) { char b[20]; std::snprintf(b, sizeof b, "%llx", (unsigned long long)v); return b; }
std::string timeId() {
  return hex((uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}
std::string timeText(double s) {
  if (s < 50) return "less than a minute";
  const int m = (int)std::lround(s / 60);
  return m <= 1 ? "about a minute" : "about " + std::to_string(m) + " minutes";
}
constexpr const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

constexpr double kPiece = 20, kShort = 2, kMost = 30 * 60, kLeast = 6;  // seconds

// The recordings as the helper takes them: 16-bit mono WAV pieces, each recording at the same level, silence left out.
// Returns the seconds of sound, or 0 and `err`.
double pieces(const std::vector<std::string>& paths, const std::string& out, const std::atomic<bool>& stop, std::string& err) {
  double secs = 0;
  int n = 0;
  for (auto& path : paths) {
    files::Pcm a;
    std::string e;
    const std::string name = U(P(path).filename());
    if (!files::readAudio(path, a, e)) { err = name + " could not be read: " + e; return 0; }
    for (size_t i = 0; i < a.R.size() && i < a.L.size(); ++i) a.L[i] = (a.L[i] + a.R[i]) * .5f;
    a.R.clear();
    float peak = 0;
    for (float v : a.L) if (std::isfinite(v)) peak = std::max(peak, std::fabs(v));
    if (peak < 1e-4f || a.sr < 8000) continue;
    const float g = .9f / peak;
    const size_t step = (size_t)(kPiece * a.sr), least = (size_t)(kShort * a.sr);
    for (size_t at = 0; at < a.L.size() && secs < kMost; at += step) {
      if (stop) { err = "stopped"; return 0; }
      files::Pcm c;
      c.sr = a.sr;
      c.L.assign(a.L.begin() + (ptrdiff_t)at, a.L.begin() + (ptrdiff_t)std::min(a.L.size(), at + step));
      float top = 0;
      for (float& v : c.L) { v = std::isfinite(v) ? v * g : 0; top = std::max(top, std::fabs(v)); }
      if (top < .01f || (at && c.L.size() < least)) continue;  // silence, or a last crumb
      secs += c.L.size() / a.sr;
      if (c.L.size() < least) c.L.resize(least, 0.f);
      files::WriteOpts o;
      o.bits = 16;
      char file[32];
      std::snprintf(file, sizeof file, "/p%04d.wav", n++);
      if (!files::writeAudio(out + file, c, o, e)) { err = e; return 0; }
    }
  }
  if (secs < kLeast) { err = "The recordings are too short: a few minutes of playing are needed"; return 0; }
  return secs;
}
}  // namespace

std::string toBase64(const std::string& in) {
  std::string o;
  o.reserve((in.size() + 2) / 3 * 4);
  for (size_t i = 0; i < in.size(); i += 3) {
    const size_t n = std::min<size_t>(3, in.size() - i);
    uint32_t v = 0;
    for (size_t k = 0; k < 3; ++k) v = v << 8 | (k < n ? (unsigned char)in[i + k] : 0);
    for (size_t k = 0; k < 4; ++k) o += k <= n ? kB64[v >> (18 - 6 * k) & 63] : '=';
  }
  return o;
}

std::string fromBase64(const std::string& in) {
  static const auto table = [] {
    std::vector<int> t(256, -1);
    for (int i = 0; i < 64; ++i) t[(unsigned char)kB64[i]] = i;
    return t;
  }();
  std::string o;
  o.reserve(in.size() / 4 * 3);
  uint32_t v = 0;
  int bits = 0;
  for (unsigned char c : in) {
    if (table[c] < 0) continue;
    v = v << 6 | (uint32_t)table[c];
    if ((bits += 6) >= 8) { bits -= 8; o += (char)(v >> bits & 255); }
  }
  return o;
}

CortexTrainer::CortexTrainer(Jobs& jobs, Http* http, std::string dir, std::string platform)
    : fJobs(jobs), fHttp(http), fDir(std::move(dir)), fPlatform(std::move(platform)) {
  std::error_code ec;  // what an earlier run of the app left behind
  fs::remove_all(P(fDir + "/cortex-train/jobs"), ec);
  fs::remove_all(P(mineDir() + "/play"), ec);
}

CortexTrainer::~CortexTrainer() {
  *fQuit = true;
  if (fStop) *fStop = true;
  fChild.reset();
  if (fStep == Running && !fSnap.empty()) {  // the app closes in the middle of a training: its newest version is kept
    const std::string b = readAll(fSnap);
    if (!b.empty()) keep({fId, fName + " (unfinished)", toBase64(b), ""});
  }
}

bool CortexTrainer::ownId(const std::string& id) {
  if (id.rfind("mine-", 0) != 0 || id.size() > 80) return false;
  return std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

std::vector<std::string> CortexTrainer::releaseUrls() {
  return {"https://api.github.com/repos/Fortuan-Audio/Fortuan/releases/tags/cortex-train",
          "https://api.github.com/repos/Audio-lab-DAW/Fortuan421/releases/tags/cortex-train"};
}

void CortexTrainer::run(std::function<std::function<void()>(Jobs::Cancel)> work) {
  fJobs.run(std::move(work));
  if (kick) kick();
}

void CortexTrainer::say(const std::string& text, bool bad) {
  fLive.line = text;
  fLive.bad = bad;
  tell();
}

void CortexTrainer::idle() {
  fStep = Idle;
  ++fJob;
  if (fStop) *fStop = true;
  fLive.busy = fLive.ending = fLive.canHear = false;
  fLive.part = 0;
  fSnap.clear();
  fChild.reset();
  std::error_code ec;
  if (!fJobId.empty()) fs::remove_all(P(jobDir()), ec);
}

void CortexTrainer::fail(const std::string& why) {
  idle();
  std::string t = why;
  if (!t.empty()) t[0] = (char)std::toupper((unsigned char)t[0]);
  say(t + ".", true);
}

void CortexTrainer::add(const std::string& path, const std::string& name) {
  if (fLive.busy || std::find(fPaths.begin(), fPaths.end(), path) != fPaths.end()) return;
  fPaths.push_back(path);
  fLive.takes.push_back({name.empty() ? U(P(path).stem()) : name, path});
  say("");
}

void CortexTrainer::ask(dev::TrainAsk what, const std::string& text, const std::string& track) {
  using A = dev::TrainAsk;
  switch (what) {
    case A::Remove: {
      const size_t i = (size_t)std::atoi(text.c_str());
      if (fLive.busy || i >= fPaths.size()) return;
      fPaths.erase(fPaths.begin() + (ptrdiff_t)i);
      fLive.takes.erase(fLive.takes.begin() + (ptrdiff_t)i);
      tell();
      return;
    }
    case A::Name: if (!fLive.busy) fLive.name = text; return;  // its field shows it already
    case A::Minutes: if (!fLive.busy) { fLive.minutes = std::clamp(std::atoi(text.c_str()), 1, 240); tell(); } return;
    case A::Like:
      for (auto& l : dev::trainLikes()) if (!fLive.busy && l.first == text) { fLive.like = text; tell(); }
      return;
    case A::Start: if (!fLive.busy) start(track); return;
    case A::Stop:
      if (!fLive.busy || fLive.ending) return;
      if (fStep == Running) {
        fLive.ending = true;
        fChild->say("stop");
        say("Finishing\xE2\x80\xA6");
      } else {
        const bool loading = fStep == Helper && fFetching;
        idle();
        say(loading ? "Stopped. The helper still downloads, so the next training can begin at once." : "Stopped.");
      }
      return;
    case A::Hear:
      if (fStep != Running || fSnap.empty()) return;
      if (!track.empty()) fTrack = track;
      finish(fSnap, "", false);
      return;
    case A::AddFiles: case A::AddSong: return;  // the app's part
  }
}

void CortexTrainer::start(const std::string& track) {
  if (fPaths.empty()) { say("Add recordings first.", true); return; }
  fChild.reset();
  ++fJob;
  fStop = std::make_shared<std::atomic<bool>>(false);
  fTrack = track;
  fName = fLive.name.substr(0, 60);
  while (!fName.empty() && std::isspace((unsigned char)fName.back())) fName.pop_back();
  if (fName.empty()) fName = "My model";
  std::string slug;
  for (char c : fName) {
    if (slug.size() >= 24) break;
    if (std::isalnum((unsigned char)c)) slug += (char)std::tolower((unsigned char)c);
    else if (!slug.empty() && slug.back() != '-') slug += '-';
  }
  if (!slug.empty() && slug.back() != '-') slug += '-';
  fJobId = timeId();
  fId = "mine-" + slug + fJobId;
  fSnap.clear();
  fLeft = -1;
  fLive.busy = true;
  fLive.ending = fLive.canHear = false;
  fLive.part = 0;
  if (!helper.empty()) { prepare(); return; }
  fStep = Helper;
  say("Looking for the training helper\xE2\x80\xA6");
  if (!fFetching) fetchHelper();
}

// ---- the helper: one folder per version, named by the start of its checksum; current.json names the one in use
bool CortexTrainer::ready(const std::string& dir, const std::string& platform, std::vector<std::string>& prog) {
  const std::string v = frame::Json::parse(readAll(dir + "/current.json")).get("dir");
  if (v.size() != 12 || v.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
  const std::string exe = dir + "/" + v + "/cortex-train/cortex-train" + (platform.rfind("win", 0) == 0 ? ".exe" : "");
  std::error_code ec;
  if (!fs::is_regular_file(P(exe), ec)) return false;
  prog = {exe};
  return true;
}

bool CortexTrainer::update(Http* http, const std::string& dir, const std::string& platform, const std::atomic<bool>& stop,
                           const std::function<void(double)>& part, const std::function<void()>& unpacking, std::string& err) {
  if (!http) { err = "this build cannot download the training helper"; return false; }
  const std::string zip = "cortex-train-" + platform + ".zip";
  std::string url, sum;
  err = "the training helper could not be downloaded: you seem to be offline";
  for (auto& u : releaseUrls()) {
    HttpRequest r;
    r.url = u;
    r.timeoutS = 15;
    r.headers = {{"Accept", "application/json"}, {"User-Agent", "Fortuan-Native"}};
    const HttpResponse res = http->send(r);
    if (res.status / 100 != 2) { if (res.status) err = "the training helper could not be downloaded: the server answered " + std::to_string(res.status); continue; }
    const frame::Json rel = frame::Json::parse(res.body);
    std::string sumUrl;
    if (auto* as = rel.find("assets"))
      for (auto& a : as->a) {
        if (a.get("name") == zip) url = a.get("browser_download_url");
        if (a.get("name") == zip + ".sha256") sumUrl = a.get("browser_download_url");
      }
    if (url.empty() || sumUrl.empty()) { err = "there is no training helper for this kind of computer yet"; continue; }
    r.url = sumUrl;
    sum = http->send(r).body.substr(0, 64);
    if (sum.size() == 64 && sum.find_first_not_of("0123456789abcdef") == std::string::npos) break;
    err = "the training helper's checksum could not be read";
    url.clear();
  }
  if (url.empty()) return false;
  const std::string v = sum.substr(0, 12);
  std::vector<std::string> prog;
  if (ready(dir, platform, prog) && prog[0].find("/" + v + "/") != std::string::npos) return true;  // nothing newer
  std::error_code ec;
  fs::create_directories(P(dir), ec);
  const std::string file = dir + "/" + v + ".zip", tmp = dir + "/" + v + ".new";
  const HttpResponse d = http->download(url, file, [&](int64_t got, int64_t all) { if (all > 0) part((double)got / (double)all); });
  auto drop = [&] { fs::remove(P(file), ec); fs::remove_all(P(tmp), ec); };
  if (stop || d.status / 100 != 2) {
    drop();
    err = d.status && d.status / 100 != 2 ? "the training helper could not be downloaded: the server answered " + std::to_string(d.status)
                                          : "the training helper could not be downloaded" + (d.err.empty() ? std::string() : ": " + d.err);
    return false;
  }
  if (sha256File(file) != sum) { drop(); err = "the downloaded training helper was damaged. Press Train to try again"; return false; }
  unpacking();
  fs::remove_all(P(tmp), ec);
  fs::create_directories(P(tmp), ec);
  std::vector<std::string> un = {"/usr/bin/unzip", "-q", file, "-d", tmp};
  if (platform.rfind("mac", 0) == 0) un = {"/usr/bin/ditto", "-x", "-k", file, tmp};
  if (platform.rfind("win", 0) == 0) {
    const char* root = std::getenv("SystemRoot");
    un = {std::string(root ? root : "C:\\Windows") + "\\System32\\tar.exe", "-xf", file, "-C", tmp};
  }
  const bool ok = Child::run(un, stop) == 0;
  fs::remove_all(P(dir + "/" + v), ec);
  if (ok) fs::rename(P(tmp), P(dir + "/" + v), ec);
  drop();
  frame::Json cur = frame::Json::object();
  cur.set("dir", v);
  if (!ok || ec || !writeAll(dir + "/current.json", cur.dump()) || !ready(dir, platform, prog)) {
    err = "the training helper could not be unpacked (it needs about 1 GB of free space)";
    return false;
  }
  for (auto& e : fs::directory_iterator(P(dir), ec)) {  // the versions before it
    const std::string n = U(e.path().filename());
    if (e.is_directory() && n.size() == 12 && n != v && n.find_first_not_of("0123456789abcdef") == std::string::npos) fs::remove_all(e.path(), ec);
  }
  return true;
}

void CortexTrainer::fetchHelper() {
  fFetching = true;
  std::weak_ptr<int> alive = fAlive;
  auto post = [jobs = &fJobs, alive, w = wake](std::function<void()> f) {  // from the worker to the page; this object may be gone by then
    jobs->post([alive, f = std::move(f)] { if (!alive.expired()) f(); });
    if (w) w();
  };
  run([this, alive, post, http = fHttp, dir = fDir + "/cortex-train", plat = fPlatform, quit = fQuit](Jobs::Cancel) -> std::function<void()> {
    int shown = -1;
    std::string err;
    std::vector<std::string> prog;
    bool ok = update(http, dir, plat, *quit, [&](double f) {
      if (const int pc = (int)(f * 100); pc != shown) {
        shown = pc;
        post([this, f, pc] {
          if (fStep != Helper) return;
          fLive.part = (float)f;
          say("Downloading the training helper, only this once: " + std::to_string(pc) + " %");
        });
      }
    }, [&] { post([this] { if (fStep == Helper) say("Unpacking the training helper\xE2\x80\xA6"); }); }, err);
    ok = ready(dir, plat, prog) || ok;  // offline, or the newer one did not arrive: the one that is here works too
    return [this, alive, ok, err] {
      if (alive.expired()) return;
      fFetching = false;
      if (fStep != Helper) return;
      if (ok) prepare(); else fail(err);
    };
  });
}

void CortexTrainer::prepare() {
  fStep = Preparing;
  fLive.part = 0;
  say("Reading the recordings\xE2\x80\xA6");
  run([this, alive = std::weak_ptr<int>(fAlive), job = fJob, paths = fPaths, dir = jobDir(), stop = fStop](Jobs::Cancel) -> std::function<void()> {
    std::error_code ec;
    fs::create_directories(P(dir + "/in"), ec);
    std::string err;
    const double secs = pieces(paths, dir + "/in", *stop, err);
    if (secs <= 0) fs::remove_all(P(dir), ec);
    return [this, alive, job, secs, err] {
      if (alive.expired() || job != fJob) return;
      if (secs <= 0) { fail(err); return; }
      fStep = Ready;
      if (fHold) sayHeld();
      else launch();
    };
  });
}

void CortexTrainer::launch() {
  std::vector<std::string> args = helper;
  std::string models = helperModels;
  if (args.empty()) {
    if (!ready(fDir + "/cortex-train", fPlatform, args)) { fail("the training helper is missing. Press Train to get it again"); return; }
    models = args[0].substr(0, args[0].find_last_of('/')) + "/models/";
  }
  for (const std::string& a : {std::string("--base"), models + "base.cortex", std::string("--perf"), models + "base.perf.cortex", std::string("--input"), jobDir() + "/in",
                               std::string("--out"), jobDir(), std::string("--name"), fName, std::string("--minutes"), std::to_string(fLive.minutes),
                               std::string("--like"), fLive.like})
    args.push_back(a);
  fChild = std::make_unique<Child>();
  auto post = [this, jobs = &fJobs, alive = std::weak_ptr<int>(fAlive), job = fJob, w = wake](std::function<void()> f) {
    jobs->post([this, alive, job, f = std::move(f)] { if (!alive.expired() && job == fJob) f(); });
    if (w) w();
  };
  fStep = Running;
  if (!fChild->start(args, jobDir() + "/log.txt", [this, post](const std::string& l) { post([this, l] { line(l); }); },
                     [this, post](int code) { post([this, code] { ended(code); }); })) {
    fail("the training helper did not start");
    return;
  }
  say("Starting\xE2\x80\xA6");
}

void CortexTrainer::line(const std::string& text) {
  if (fStep != Running) return;
  const frame::Json j = frame::Json::parse(text);
  const std::string t = j.get("t");
  auto show = [this](const std::string& s) { if (!fLive.ending && !fHold) say(s); };
  if (t == "label") show("Listening to the recordings: " + std::to_string((int)j.getNum("i")) + " of " + std::to_string((int)j.getNum("n")));
  else if (t == "progress") {
    fLeft = j.getNum("eta_s");
    fLive.part = (float)std::clamp(1 - fLeft / (fLive.minutes * 60.0), 0.0, 1.0);
    show("Training: " + timeText(fLeft) + " left");
  } else if (t == "snapshot") {
    fSnap = j.get("path");
    fLive.canHear = !fSnap.empty();
    tell();
  } else if (t == "done") {
    const std::string path = j.get("path");
    if (path.empty()) { idle(); say("Stopped before the training began."); return; }
    fLive.ending = true;
    say("Finishing\xE2\x80\xA6");
    finish(path, j.get("performer"), true);
  } else if (t == "error") {
    fail(j.get("msg", "the training did not work"));
  }
}

void CortexTrainer::ended(int code) {
  if (fStep != Running) return;
  std::string log = readAll(jobDir() + "/log.txt"), last;
  while (!log.empty() && (log.back() == '\n' || log.back() == '\r')) log.pop_back();
  last = log.substr(log.find_last_of('\n') == std::string::npos ? 0 : log.find_last_of('\n') + 1).substr(0, 120);
  fail("the training helper ended by itself (" + (last.empty() ? "code " + std::to_string(code) : last) + ")");
}

void CortexTrainer::finish(const std::string& path, const std::string& perf, bool final) {
  const int job = final ? ++fJob : fJob;  // nothing the helper still says counts after its last word
  if (final) fStep = Preparing;
  run([this, alive = std::weak_ptr<int>(fAlive), job, path, perf, final, track = fTrack, dir = jobDir(),
       m = OwnModel{fId, final ? fName : fName + " (training)", "", ""}](Jobs::Cancel) mutable -> std::function<void()> {
    m.b64 = toBase64(readAll(path));
    if (!perf.empty()) m.p64 = toBase64(readAll(perf));
    return [this, alive, job, m = std::move(m), final, track] {
      if (alive.expired() || job != fJob) return;
      if (m.b64.empty()) { if (final) fail("the finished model could not be read"); return; }
      if (!final) { if (made) made(track, m, false); return; }
      keep(m);
      idle();
      fMade.push_back({track, m});
      say(!fHold ? "" : fName + (fLiveIn ? " is ready. It goes onto the track when you stop singing or playing." : " is ready. It goes onto the track when the song stops."));
      if (!fHold) deliver();
    };
  });
}

void CortexTrainer::deliver() {
  auto list = std::move(fMade);
  fMade.clear();
  for (auto& d : list) {
    if (made) made(d.track, d.m, true);
    if (fStep == Idle) say(d.m.name + " is ready. You find it in the list of Model A.");
  }
}

void CortexTrainer::sayHeld() {
  if (fStep == Ready) say(fLiveIn ? "Waits until you stop singing or playing." : "Waits until the song stops.");
  else say(fLiveIn ? "Paused while you sing or play. It goes on by itself." : "Paused while the song plays. It goes on by itself.");
}

void CortexTrainer::hold(bool on, bool live) {
  if (on == fHold) {
    if (on && live != fLiveIn) {
      fLiveIn = live;
      if (fStep == Ready || (fStep == Running && !fLive.ending)) sayHeld();
    }
    return;
  }
  fHold = on;
  fLiveIn = live;
  if (fStep == Running && !fLive.ending) {
    fChild->say(on ? "pause" : "resume");
    if (on) sayHeld();
    else say(fLeft >= 0 ? "Training: " + timeText(fLeft) + " left" : "Listening to the recordings\xE2\x80\xA6");
  } else if (fStep == Ready) {
    if (on) sayHeld();
    else launch();
  }
  if (!on && !fMade.empty()) deliver();
}

// ---- the library
void CortexTrainer::keep(const OwnModel& m) const {
  library();
  std::error_code ec;
  const std::string base = mineDir() + "/" + m.id;
  fs::create_directories(P(mineDir()), ec);
  frame::Json j = frame::Json::object();
  j.set("name", m.name);
  if (!m.p64.empty()) writeAll(base + ".perf.cortex", fromBase64(m.p64));
  if (writeAll(base + ".cortex", fromBase64(m.b64)) && writeAll(base + ".json", j.dump())) fLibrary.insert(fLibrary.begin(), {m.id, m.name});
}

const std::vector<std::pair<std::string, std::string>>& CortexTrainer::library() const {
  if (fLibraryRead) return fLibrary;
  fLibraryRead = true;
  std::vector<std::pair<std::string, std::pair<std::string, std::string>>> found;  // the end of an id is the time it was made
  std::error_code ec;
  for (auto& e : fs::directory_iterator(P(mineDir()), ec)) {
    const std::string id = U(e.path().stem());
    if (e.path().extension() != ".json" || !ownId(id)) continue;
    found.push_back({id.substr(id.find_last_of('-')), {id, frame::Json::parse(readAll(U(e.path()))).get("name", "My model")}});
  }
  std::sort(found.rbegin(), found.rend());
  for (auto& f : found) fLibrary.push_back(f.second);
  return fLibrary;
}

bool CortexTrainer::fromLibrary(const std::string& id, OwnModel& out) const {
  if (!ownId(id)) return false;
  const std::string base = mineDir() + "/" + id;
  out = {id, frame::Json::parse(readAll(base + ".json")).get("name", "My model"), toBase64(readAll(base + ".cortex")), toBase64(readAll(base + ".perf.cortex"))};
  return !out.b64.empty();
}

std::string CortexTrainer::fileOf(const OwnModel& m) const {
  if (!ownId(m.id) || m.b64.empty()) return "";
  // the engine keeps models by their path, so another content is another file
  const std::hash<std::string> h;
  const std::string dir = mineDir() + "/play", base = dir + "/" + m.id + "-" + hex(h(m.b64) ^ (h(m.p64) * 31));
  std::error_code ec;
  if (fs::is_regular_file(P(base + ".cortex"), ec)) return base + ".cortex";
  fs::create_directories(P(dir), ec);
  if (!m.p64.empty() && !writeAll(base + ".perf.cortex", fromBase64(m.p64))) return "";
  return writeAll(base + ".cortex", fromBase64(m.b64)) ? base + ".cortex" : "";
}

}  // namespace fn::ai
