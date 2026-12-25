// Fortuan Native (task NBM): see b1.h.
#include "bench/b1.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#include "core/app_core.h"
#include "core/ui/materials.h"
#include "arrange/bar_parts.h"
#include "core/safe_text.h"
#include "devices/dock.h"
#include "frame/json.h"
#include "frame/store.h"
#include "mixer/mixer.h"

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <os/signpost.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <unistd.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace fn::bench {
namespace fs = std::filesystem;
using frame::Json;

// ---- the steps: the web's BMK.STEPS (B1) in order and length, then what only the native app measures
const std::vector<StepDef>& steps() {
  static const std::vector<StepDef> s = {
      {"play", "Play, hands off", 20},
      {"mixer", "Mixer open", 15},
      {"scroll", "Scroll and zoom", 10},
      {"nodes", "Node editing (envelope dots, Automation editor sliders)", 15},
      {"devices", "Devices panel and track select x5", 10},
      {"warp", "Warp view and Find hits", 8},
      {"track", "Add a track and delete it", 6},
      {"push", "Push: pads, modes, Mixer mode", 10},
      {"behind", "Window behind another window", 15},
      {"min", "Window minimised", 10},
      {"idle", "Back in front, Stop, idle", 10},
      {"mutesolo", "Mute/solo clicks, playing (native only)", 6},
  };
  return s;
}

// ---- web 1.761 numbers (Mac mini M4, 4K at 240 Hz, zoom 1.85, look Full; the Chromium trace was on in those runs):
// size, step, fps, worst 1 % frame ms, main thread ms per frame, freezes, CPU all (cores)
namespace {
struct WebRow { const char* size; const char* key; double fps, worst, mainMs, freezes, cpu; };
const WebRow kWeb1761[] = {
  {"light", "play", 51, 29.6, 10.15, 0, 2.22},
  {"light", "mixer", 34, 58.3, 20.92, 4, 2.57},
  {"light", "scroll", 40, 41.7, 16.40, 1, 2.62},
  {"light", "nodes", 49, 41.7, 13.32, 1, 2.47},
  {"light", "devices", 47, 79.2, 10.24, 3, 2.28},
  {"light", "warp", 55, 37.5, 8.73, 0, 2.21},
  {"light", "track", 51, 37.0, 9.55, 1, 2.27},
  {"light", "push", 46, 66.7, 10.98, 3, 2.35},
  {"light", "behind", 30, 41.7, 11.53, 0, 2.21},
  {"light", "min", 4, 4763.5, 20.58, 3, 1.29},
  {"light", "idle", 60, 29.4, 5.06, 1, 2.04},
  {"normal", "play", 49, 29.3, 12.28, 0, 2.13},
  {"normal", "mixer", 28, 66.4, 26.29, 5, 2.27},
  {"normal", "scroll", 32, 66.7, 19.43, 1, 2.23},
  {"normal", "nodes", 41, 91.6, 19.25, 5, 2.17},
  {"normal", "devices", 41, 95.9, 13.62, 5, 2.08},
  {"normal", "warp", 44, 91.9, 12.76, 4, 2.11},
  {"normal", "track", 42, 95.1, 13.42, 3, 2.03},
  {"normal", "push", 35, 108.3, 17.33, 5, 2.18},
  {"normal", "behind", 27, 54.4, 18.29, 1, 2.23},
  {"normal", "min", 3, 175.1, 36.34, 4, 1.08},
  {"normal", "idle", 57, 37.5, 6.70, 2, 2.21},
  {"heavy", "play", 43, 37.5, 20.74, 1, 3.76},
  {"heavy", "mixer", 17, 362.5, 50.37, 7, 3.55},
  {"heavy", "scroll", 21, 120.8, 41.89, 5, 4.13},
  {"heavy", "nodes", 20, 199.4, 42.47, 14, 3.54},
  {"heavy", "devices", 22, 204.2, 31.13, 13, 3.41},
  {"heavy", "warp", 31, 225.0, 27.54, 6, 3.49},
  {"heavy", "track", 18, 166.7, 36.76, 7, 3.50},
  {"heavy", "push", 18, 292.4, 40.43, 12, 3.82},
  {"heavy", "behind", 23, 104.2, 28.65, 5, 3.38},
  {"heavy", "min", 5, 880.5, 40.71, 41, 3.08},
  {"heavy", "idle", 41, 112.3, 11.30, 6, 2.89},
};

struct WebSet {
  std::string source;  // where the numbers come from
  std::unordered_map<std::string, WebRow> rows;
  std::vector<std::string> keep;  // owned strings for rows read from a file
};

std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }

const char* keyOfWebName(const std::string& n) {
  static const std::pair<const char*, const char*> m[] = {
      {"Play, hands off", "play"}, {"Mixer open", "mixer"}, {"Scroll and zoom", "scroll"}, {"Node editing", "nodes"},
      {"Devices panel", "devices"}, {"Warp view", "warp"}, {"Add a track", "track"}, {"Push: pads", "push"},
      {"Window behind", "behind"}, {"Window minimised", "min"}, {"Back in front", "idle"}};
  for (auto& [p, k] : m) if (n.rfind(p, 0) == 0) return k;
  return nullptr;
}

// the newest web report "Fortuan bench B1 <version> <size> full <stamp>.txt" in the reports folder, else the built-in 1.761
WebSet webNumbers(const std::string& dir, const std::string& size) {
  WebSet w;
  std::error_code ec;
  fs::path best;
  fs::file_time_type bestT{};
  for (auto& e : fs::directory_iterator(dir, ec)) {
    std::string n = e.path().filename().string();
    if (n.rfind("Fortuan bench B1 ", 0) != 0 || n.size() < 4 || n.substr(n.size() - 4) != ".txt") continue;
    if (n.find(" " + size + " full ") == std::string::npos) continue;
    auto t = e.last_write_time(ec);
    if (best.empty() || t > bestT) { best = e.path(); bestT = t; }
  }
  if (!best.empty()) {
    std::ifstream f(best);
    std::string l;
    bool in = false;
    int row = 0;
    while (std::getline(f, l)) {
      if (l.rfind("== BENCHMARK STEPS", 0) == 0) { in = true; row = 0; continue; }
      if (!in) continue;
      if (++row == 1) continue;  // column titles
      if (l.find_first_not_of(' ') == std::string::npos) break;
      if (l.size() < 44) continue;
      std::string name = l.substr(2, 40);
      const char* k = keyOfWebName(name);
      if (!k) continue;
      std::istringstream is(l.substr(42));
      std::string a[8];
      for (auto& x : a) is >> x;
      auto num = [](const std::string& s) { char* e = nullptr; double v = std::strtod(s.c_str(), &e); return e && e != s.c_str() ? v : -1; };
      w.keep.push_back(size);
      w.rows[k] = {nullptr, k, num(a[0]), num(a[1]), num(a[2]), num(a[3]), num(a[7])};
    }
    if (!w.rows.empty()) { w.source = "web report " + best.filename().string(); return w; }
  }
  for (const WebRow& r : kWeb1761) if (size == r.size) w.rows[r.key] = r;
  w.source = "web 1.761, Mac mini M4, 4K at 240 Hz, look Full (built in; those runs had the Chromium trace on, ~1-1.5 cores)";
  return w;
}

double pct(std::vector<double> v, double p) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[std::min(v.size() - 1, (size_t)(p * (v.size() - 1) + 0.5))];
}

std::string fmt(const char* f, double v) {
  if (v < 0 || !std::isfinite(v)) return "-";
  char b[48];
  std::snprintf(b, sizeof b, f, v);
  return b;
}

std::string pad(std::string s, size_t n, bool right = false) {
  if (s.size() > n) s = s.substr(0, n);
  std::string sp(n - s.size(), ' ');
  return right ? sp + s : s + sp;
}

std::string stampNow() {
  std::time_t t = std::time(nullptr);
  std::tm lt{};
#if defined(_WIN32)
  localtime_s(&lt, &t);
#else
  localtime_r(&t, &lt);
#endif
  char b[32];
  std::strftime(b, sizeof b, "%Y-%m-%d-%H-%M-%S", &lt);
  return b;
}

std::string exeDir() {
#if defined(__APPLE__)
  char buf[4096];
  uint32_t n = sizeof buf;
  if (_NSGetExecutablePath(buf, &n) == 0) return fs::path(buf).parent_path().string();
#elif defined(_WIN32)
  wchar_t buf[4096];
  DWORD n = GetModuleFileNameW(nullptr, buf, 4096);
  if (n > 0 && n < 4096) return fs::path(buf).parent_path().string();
#elif defined(__linux__)
  std::error_code ec;
  fs::path p = fs::read_symlink("/proc/self/exe", ec);
  if (!ec) return p.parent_path().string();
#endif
  return ".";
}

// engine status numbers: render time so far (µs), callbacks, overloads, worst buffer (µs), buffer frames, rate
struct Eng { bool ok = false; double sumUs = 0, cb = 0, worstUs = 0, buffer = 0, rate = 0; long long ov = 0, late = -1; std::string device; };
Eng engineNow(song::Engine& e) {
  Eng r;
  std::string s = e.statusJson();
  if (s.empty()) return r;
  bool ok = false;
  Json j = Json::parse(s, &ok);
  if (!ok) return r;
  r.ok = true;
  r.cb = j.getNum("callbacks");
  r.sumUs = j.getNum("renderAvgMicroseconds") * r.cb;
  r.worstUs = j.getNum("renderWorstMicroseconds");
  r.ov = (long long)j.getNum("overloads");
  r.buffer = j.getNum("buffer");
  r.rate = j.getNum("rate");
  r.device = j.get("device");
  if (const Json* t = j.find("twoBuf"); t && t->get("state") != "off") r.late = (long long)t->getNum("late", -1);
  return r;
}
}  // namespace

// ---- probes

double processCpuSeconds() {
#if defined(_WIN32)
  FILETIME c, e, k, u;
  if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return -1;
  auto s = [](FILETIME f) { return (double)(((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e7; };
  return s(k) + s(u);
#elif defined(__EMSCRIPTEN__)
  return -1;
#else
  rusage r{};
  if (getrusage(RUSAGE_SELF, &r) != 0) return -1;
  return r.ru_utime.tv_sec + r.ru_utime.tv_usec / 1e6 + r.ru_stime.tv_sec + r.ru_stime.tv_usec / 1e6;
#endif
}

double threadCpuMs() {
#if defined(_WIN32)
  FILETIME c, e, k, u;
  if (!GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u)) return -1;
  auto ms = [](FILETIME f) { return (double)(((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e4; };
  return ms(k) + ms(u);
#elif defined(__EMSCRIPTEN__)
  return -1;
#else
  timespec t{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) != 0) return -1;
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
#endif
}

double processMemoryMB() {
#if defined(__APPLE__)
  task_vm_info_data_t vi{};
  mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
  if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vi, &n) == KERN_SUCCESS) return vi.phys_footprint / 1048576.0;
  return -1;
#elif defined(_WIN32)
  PROCESS_MEMORY_COUNTERS_EX pm{};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pm, sizeof pm)) return pm.PrivateUsage / 1048576.0;
  return -1;
#elif defined(__linux__)
  std::ifstream f("/proc/self/statm");
  long pages = 0, res = 0;
  if (f >> pages >> res) return res * (double)sysconf(_SC_PAGESIZE) / 1048576.0;
  return -1;
#else
  return -1;
#endif
}

std::string machineLine() {
  std::string o;
  unsigned cores = std::thread::hardware_concurrency();
#if defined(__APPLE__)
  auto sys = [](const char* k) { char b[256] = {0}; size_t n = sizeof b; return sysctlbyname(k, b, &n, nullptr, 0) == 0 ? std::string(b) : std::string(); };
  uint64_t mem = 0;
  size_t n = sizeof mem;
  sysctlbyname("hw.memsize", &mem, &n, nullptr, 0);
  o = sys("hw.model") + ", " + sys("machdep.cpu.brand_string") + ", " + std::to_string(cores) + " cores, " +
      std::to_string((int)std::round(mem / 1073741824.0)) + " GB";
#elif defined(_WIN32)
  char cpu[256] = {0};
  DWORD sz = sizeof cpu;
  RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", RRF_RT_REG_SZ,
               nullptr, cpu, &sz);
  MEMORYSTATUSEX ms{};
  ms.dwLength = sizeof ms;
  GlobalMemoryStatusEx(&ms);
  o = std::string(cpu) + ", " + std::to_string(cores) + " cores, " + std::to_string((int)std::round(ms.ullTotalPhys / 1073741824.0)) + " GB";
#else
  std::ifstream f("/proc/cpuinfo");
  std::string l, cpu;
  while (std::getline(f, l)) if (l.rfind("model name", 0) == 0) { cpu = l.substr(l.find(':') + 2); break; }
  o = (cpu.empty() ? std::string("unknown CPU") : cpu) + ", " + std::to_string(cores) + " cores";
#endif
  return o;
}

#if defined(__APPLE__)
static os_log_t spLog() {
  static os_log_t l = os_log_create("com.fortuan.421.native", OS_LOG_CATEGORY_POINTS_OF_INTEREST);
  return l;
}
void signpostStep(bool begin, const std::string& name) {
  os_log_t l = spLog();
  if (!os_signpost_enabled(l)) return;
  static os_signpost_id_t id = OS_SIGNPOST_ID_NULL;
  if (begin) {
    id = os_signpost_id_generate(l);
    os_signpost_interval_begin(l, id, "Bench step", "%{public}s", name.c_str());
  } else if (id != OS_SIGNPOST_ID_NULL) {
    os_signpost_interval_end(l, id, "Bench step", "%{public}s", name.c_str());
    id = OS_SIGNPOST_ID_NULL;
  }
}
void signpostFrame(const FrameTiming& t) {
  os_log_t l = spLog();
  if (!os_signpost_enabled(l)) return;  // free unless Instruments records
  os_signpost_event_emit(l, OS_SIGNPOST_ID_EXCLUSIVE, "Frame", "ui %.2f ms gpu %.2f ms interval %.2f ms", t.cpuMs, t.gpuMs, t.intervalMs);
  if (t.intervalMs > 33.4) os_signpost_event_emit(l, OS_SIGNPOST_ID_EXCLUSIVE, "Long frame", "%.1f ms", t.intervalMs);
}
#else
void signpostStep(bool, const std::string&) {}
void signpostFrame(const FrameTiming&) {}
#endif

// ---- the runner

B1Runner::B1Runner(AppCore& app) : fApp(app) {
  width(0);
  height(0);
  setHidden(true);
}

std::string B1Runner::songDir() {
  std::error_code ec;
  auto has = [&](const fs::path& d) { return fs::exists(d / "bench-B1-light.421", ec); };
  if (const char* e = std::getenv("FN_BENCH_DIR")) if (has(e)) return e;
  fs::path x = exeDir();
  for (fs::path d : {x / ".." / "Resources" / "bench", x / "bench", x / ".." / "bench"})
    if (has(d)) return d.lexically_normal().string();
#ifdef FN_SOURCE_DIR
  if (has(fs::path(FN_SOURCE_DIR) / "bench" / "b1")) return (fs::path(FN_SOURCE_DIR) / "bench" / "b1").string();
#endif
  return "";
}

std::string B1Runner::reportDir() {
  const char* home = std::getenv("HOME");
#if defined(_WIN32)
  if (const char* up = std::getenv("USERPROFILE")) home = up;
#endif
  fs::path d = fs::path(home ? home : ".") / "Downloads" / "Fortuan performance reports";
  std::error_code ec;
  fs::create_directories(d, ec);
  return d.string();
}

void B1Runner::start(const std::string& sizes, bool trace, bool quitAfter) {
  if (fRunning) return;
  ui::Window& w = fApp.ui();
  std::string dir = songDir();
  if (dir.empty()) { w.notify("Benchmark songs not found (bench-B1-*.421 next to the app)", 3); if (quitAfter) fApp.host().quit(); return; }
  fSizes.clear();
  std::string s = lower(sizes);
  if (s == "all" || s.empty()) fSizes = {"light", "normal", "heavy"};
  else fSizes = {s};
  fDone.clear();
  fTrace = trace;
  fQuit = quitAfter;
  fRunning = true;
  fStamp = stampNow();
  fTracePath.clear();
#if defined(__APPLE__)
  if (trace) {
    // Instruments for the whole run (Time Profiler + the signposts); the .trace lands beside the reports
    double total = 0;
    for (auto& st : steps()) total += st.seconds * stepScale;
    total = total * fSizes.size() + 40.0 * fSizes.size();
    std::string out = (outDirOverride.empty() ? reportDir() : outDirOverride) + "/Fortuan native bench B1 " + fStamp + ".trace";
    fTracePath = out;
    std::string pid = std::to_string((int)getpid()), lim = std::to_string((int)total) + "s";
    std::string log = out + ".log";
    std::string cmd = "(xcrun xctrace record --template 'Time Profiler' --instrument os_signpost --attach " + pid + " --time-limit " + lim +
                      " --output '" + out + "' || xcrun xctrace record --template 'Time Profiler' --attach " + pid + " --time-limit " + lim +
                      " --output '" + out + "') > '" + log + "' 2>&1 &";
    std::system(cmd.c_str());
  }
#endif
  fStage = Between;
  fT0 = -1;
  fWait = -1;
  animate();  // ticks while between steps, then wakes only when something is due
}

void B1Runner::stopRun() {
  if (!fRunning) return;
  fSizes.clear();
  if (fStage == Step) endStep(fNow);
  finishSize();
  fRunning = false;
  fStage = Idle;
}

void B1Runner::frameBegins() {
  if (!fRunning) return;
  const double c = threadCpuMs();
  fBusy = c >= 0 && fCpuEnd >= 0 ? std::max(0.0, c - fCpuEnd) : -1;
}

void B1Runner::frame(const FrameTiming& t, double dirty) {
  signpostFrame(t);
  // a frame that only showed the kept picture again (the window's dirty share then still holds the last real frame's)
  uint64_t blit = fApp.ui().stats().framesBlitOnly;
  if (blit != fBlit) { fBlit = blit; dirty = 0; }
  const ui::DrawStats& d = fApp.ui().stats();
  const uint64_t loads = fApp.arrangement()->stats.loads;
  if (fRunning && fStage == Step && fFrames.size() < 2000000) {
    FrameRec r{fApp.ui().now() - fT0, t.cpuMs, t.gpuMs, t.intervalMs, (float)dirty};
    r.tickMs = (float)d.tickMs;
    r.layoutMs = (float)d.layoutMs;
    r.paintMs = dirty > 0 ? (float)d.paintMs : 0;
    r.waitMs = (float)t.waitMs;
    r.areas = dirty > 0 ? d.dirtyRects : 0;
    if (dirty > 0) r.big = d.dirtyBig;
    r.sentSong = loads != fSeenLoads;
    r.laidOut = d.layouts != fSeenLayouts;
    r.busyMs = (float)fBusy;
    fFrames.push_back(r);
    if (dirty > 0 && !r.big.isEmpty() && !fAsked.empty()) {  // who asked, counted for this frame's area group
      auto q = [](float v) { return (int)std::lround(v / 8) * 8; };
      const RectKey k{q(r.big.left()), q(r.big.top()), q(r.big.right()), q(r.big.bottom())};
      auto it = std::find_if(fAskBy.begin(), fAskBy.end(), [&](const auto& e) { return e.first == k; });
      if (it == fAskBy.end() && fAskBy.size() < 400) { fAskBy.push_back({k, {}}); it = fAskBy.end() - 1; }
      if (it != fAskBy.end()) {
        std::vector<int> names;  // a name counts once per frame, however many parts carry it
        for (const ui::View* v : fAsked) {
          const int n = fNameOf[v];
          if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
        }
        for (int n : names) {
          if ((int)it->second.size() <= n) it->second.resize((size_t)n + 1, 0);
          ++it->second[(size_t)n];
        }
      }
    }
  }
  fAsked.clear();
  if (fRunning) fCpuEnd = threadCpuMs();
  fSeenLoads = loads;
  fSeenLayouts = d.layouts;
}

void B1Runner::nextSize() {
  ui::ArrangeScreen* a = fApp.arrangement();
  std::string size = fSizes.front();
  fSizes.erase(fSizes.begin());
  fCur = SizeResult{};
  fCur.size = size;
  fCur.file = songDir() + "/bench-B1-" + size + ".421";
  if (a->playing()) a->stop();
  for (ui::View* l : fApp.ui().layers()) fApp.ui().closeLayer(l);  // start screen, menus, notifications' layers
  fApp.showArrangement(true);
  fLoads0 = a->stats.loads;
  fLoadT0 = fNow;
  std::string err;
  if (!a->open(fCur.file, err)) {
    fCur.error = "could not open " + fCur.file + ": " + err;
    finishSize();
    fStage = Between;
    return;
  }
  fCur.tracks = a->song() ? (int)a->song()->tracks.size() : 0;
  fStage = Loading;
  fApp.ui().notify("Benchmark B1 · " + size + " · loading the song", 2);
}

void B1Runner::beginStep(double now) {
  const StepDef& d = steps()[fStep];
  ui::ArrangeScreen* a = fApp.arrangement();
  StepResult r;
  r.key = d.key;
  r.name = d.name;
  // the native app's own steps; others come from ports (later stages) or are skipped
  auto it = fPorts.find(d.key);
  bool own = r.key == "play" || r.key == "scroll" || r.key == "idle" || r.key == "mutesolo";
  if (!own && it == fPorts.end()) {
    r.skipped = "not in the native app yet";
    fCur.steps.push_back(r);
    fStage = Between;
    return;
  }
  fCur.steps.push_back(r);
  fT0 = now;
  fSlot = -1;
  fFrameFrom = fFrames.size();
  fCpu0 = processCpuSeconds();
  fCur.steps.back().memStart = processMemoryMB();
  Eng e = engineNow(a->engine());
  fEngSum0 = e.sumUs;
  fEngCb0 = e.cb;
  fOv0 = e.ov;
  fLate0 = std::max(0LL, e.late);
  fSame0 = fApp.ui().stats().framesSkipped;
  fAsked.clear(); fNameOf.clear(); fNames.clear(); fAskBy.clear();
  fApp.ui().onInvalid = [this](const ui::View* v, const SkRect&) {
    if (!v || std::find(fAsked.begin(), fAsked.end(), v) != fAsked.end() || fAsked.size() >= 64) return;
    if (fNameOf.find(v) == fNameOf.end()) {  // its name, or whose part it is; the same name is one entry
      std::string n;
      for (const ui::View* p = v; p && n.empty(); p = p->parent()) {
        n = p->describe();
        if (!n.empty() && p != v) n = "in " + n;
      }
      if (n.empty()) {  // no name anywhere above it: where it is (window points, to 8)
        const SkRect w = v->winRect();
        char q[64];
        std::snprintf(q, sizeof q, "the part at %.0f,%.0f %.0fx%.0f", std::round(w.left() / 8) * 8, std::round(w.top() / 8) * 8, std::round(w.width() / 8) * 8, std::round(w.height() / 8) * 8);
        n = q;
      }
      if (n.size() > 36) n = utf8::cut(n, 36);
      auto it = std::find(fNames.begin(), fNames.end(), n);
      if (it == fNames.end()) { fNames.push_back(n); it = fNames.end() - 1; }
      fNameOf[v] = (int)(it - fNames.begin());
    }
    fAsked.push_back(v);
  };
  signpostStep(true, d.name);
  // no notification per step: its fade would be measured (the idle step must draw nothing)
  if (r.key == "play") { a->follow = true; a->play(0); }
  else if (r.key == "scroll") { a->follow = false; fScrollAt = -1; if (!a->playing()) a->play(a->beatNow()); }
  else if (r.key == "idle") {
    a->stop();
    a->follow = true;
    // the Play button's turn back into a triangle belongs to the Stop, not to the still screen that this step measures (as with
    // the notification above): it takes its end shape at once
    for (auto& k : a->barControls())
      if (k.id == "transport.play" && k.view) static_cast<ui::PlayStop*>(k.view)->settle();
    a->clock()->playing(false);
    a->clock()->settle();  // and the moon's way back into the T+
  }
  else if (r.key == "mutesolo") { if (!a->playing()) a->play(a->beatNow()); }
  if (it != fPorts.end() && it->second.start) it->second.start();
  fStage = Step;
}

void B1Runner::endStep(double now) {
  const StepDef& d = steps()[fStep];
  ui::ArrangeScreen* a = fApp.arrangement();
  auto it = fPorts.find(d.key);
  if (it != fPorts.end() && it->second.end) it->second.end();
  if (std::string(d.key) == "mutesolo" && a->song()) {  // leave every track as it was
    for (size_t i = 0; i < a->song()->tracks.size(); ++i) {
      if (a->song()->tracks[i].mute) a->toggleTrack((int)i, "mute");
      if (a->song()->tracks[i].solo) a->toggleTrack((int)i, "solo");
    }
  }
  if (std::string(d.key) == "scroll") { a->follow = true; }
  signpostStep(false, d.name);
  fApp.ui().onInvalid = nullptr;
  StepResult& r = fCur.steps.back();
  r.wall = now - fT0;
  std::vector<double> iv, ui, gpu;
  double dirty = 0, uiSum = 0;
  for (size_t i = fFrameFrom; i < fFrames.size(); ++i) {
    const FrameRec& f = fFrames[i];
    if (i > fFrameFrom && f.intervalMs > 0) iv.push_back(f.intervalMs);
    if (f.intervalMs > 33.4) ++r.long33;
    ui.push_back(f.cpuMs);
    uiSum += f.cpuMs;
    if (f.gpuMs >= 0) gpu.push_back(f.gpuMs);
    dirty += f.dirty;
    if (f.dirty <= 0) ++r.copyOnly;
  }
  r.frames = (int)(fFrames.size() - fFrameFrom);
  {  // where the UI time went, and the longest frames
    double tick = 0, lay = 0, paint = 0, wait = 0;
    int waits = 0;
    std::vector<size_t> order;
    for (size_t i = fFrameFrom; i < fFrames.size(); ++i) {
      const FrameRec& f = fFrames[i];
      tick += f.tickMs; lay += f.layoutMs; paint += f.paintMs;
      if (f.waitMs >= 0) { wait += f.waitMs; ++waits; }
      r.layouts += f.laidOut;
      r.songsSent += f.sentSong;
      if (i > fFrameFrom) order.push_back(i);  // the first frame's interval reaches back into the step before
    }
    if (r.frames) {
      r.uiTick = tick / r.frames; r.uiLayout = lay / r.frames; r.uiPaint = paint / r.frames;
      r.uiPresent = std::max(0.0, uiSum / r.frames - r.uiTick - r.uiLayout - r.uiPaint);
      if (waits) r.uiWait = wait / waits;
    }
    const size_t keep = std::min<size_t>(order.size(), 8);
    std::partial_sort(order.begin(), order.begin() + keep, order.end(), [this](size_t a, size_t b) { return fFrames[a].intervalMs > fFrames[b].intervalMs; });
    for (size_t i = 0; i < keep; ++i) r.worst.push_back(fFrames[order[i]]);
    for (size_t i = fFrameFrom; i < fFrames.size(); ++i) {
      const FrameRec& f = fFrames[i];
      if (f.dirty <= 0 || f.big.isEmpty()) continue;
      auto q = [](float v) { return std::round(v / 8) * 8; };
      const SkRect k = SkRect::MakeLTRB(q(f.big.left()), q(f.big.top()), q(f.big.right()), q(f.big.bottom()));
      auto it = std::find_if(r.areas.begin(), r.areas.end(), [&](const StepResult::Area& a) { return a.r == k; });
      if (it == r.areas.end()) { r.areas.push_back({k}); it = r.areas.end() - 1; }
      ++it->frames; it->paintMs += f.paintMs; it->uiMs += f.cpuMs;
    }
    std::sort(r.areas.begin(), r.areas.end(), [](const StepResult::Area& a, const StepResult::Area& b) {
      return a.uiMs > b.uiMs;
    });
    if (r.areas.size() > 6) r.areas.resize(6);
    for (auto& a : r.areas) { a.paintMs /= a.frames; a.uiMs /= a.frames; }
    for (auto& a : r.areas) {  // who asked in those frames: the four most frequent
      const RectKey k{(int)a.r.left(), (int)a.r.top(), (int)a.r.right(), (int)a.r.bottom()};
      auto it = std::find_if(fAskBy.begin(), fAskBy.end(), [&](const auto& e) { return e.first == k; });
      if (it == fAskBy.end()) continue;
      for (size_t n = 0; n < it->second.size(); ++n) if (it->second[n] > 0 && n < fNames.size()) a.askedBy.push_back({fNames[n], it->second[n]});
      std::stable_sort(a.askedBy.begin(), a.askedBy.end(), [](const auto& p, const auto& q) { return p.second > q.second; });
      if (a.askedBy.size() > 4) a.askedBy.resize(4);
    }
  }
  r.same = (int)(fApp.ui().stats().framesSkipped - fSame0);
  r.fps = r.wall > 0 ? (r.frames + r.same) / r.wall : 0;
  r.ivP50 = pct(iv, 0.5);
  r.ivP95 = pct(iv, 0.95);
  r.ivP99 = pct(iv, 0.99);
  r.ivMax = iv.empty() ? 0 : *std::max_element(iv.begin(), iv.end());
  r.uiP50 = pct(ui, 0.5);
  r.uiP95 = pct(ui, 0.95);
  r.uiP99 = pct(ui, 0.99);
  r.uiAvg = ui.empty() ? 0 : uiSum / ui.size();
  if (!gpu.empty()) {
    double s = 0;
    for (double g : gpu) s += g;
    r.gpuAvg = s / gpu.size();
    r.gpuP95 = pct(gpu, 0.95);
  }
  r.dirty = r.frames ? dirty / r.frames : 0;
  double c1 = processCpuSeconds();
  if (fCpu0 >= 0 && c1 >= 0 && r.wall > 0) r.cpuCores = (c1 - fCpu0) / r.wall;
  r.memEnd = processMemoryMB();
  Eng e = engineNow(a->engine());
  if (e.ok) {
    double dCb = e.cb - fEngCb0;
    if (dCb > 0 && e.buffer > 0 && e.rate > 0) {
      double bufUs = e.buffer / e.rate * 1e6;
      r.engLoad = (e.sumUs - fEngSum0) / (dCb * bufUs) * 100;
      r.engWorst = e.worstUs / bufUs * 100;  // since the device opened (the engine keeps one worst)
    }
    r.overloads = e.ov - fOv0;
    if (e.late >= 0) r.late = e.late - fLate0;
  }
  fStage = Between;
}

namespace {
// the version Fortuan shows (1.833), not the program's inner number
std::string shownVersion(AppCore& app) {
  const frame::FrameInfo& fi = app.frame().info;
  return fi.product.empty() ? fi.version : fi.product;
}
// what was on the screen: it decides what a frame costs
std::string screenLine(AppCore& app) {
  ui::ArrangeScreen* a = app.arrangement();
  std::string o = "look " + app.ui().theme().name;
  o += std::string(" · Mixer ") + (a->mixer() && !a->mixer()->hidden() ? "open" : "closed");
  o += std::string(" · devices panel ") + (app.devicesDock() && !app.devicesDock()->hidden() ? "open" : "closed");
  char b[96];
  std::snprintf(b, sizeof b, " · button light %.0f %% · textures %s · interface size %.0f %%", ui::LightEngine::power * 100, ui::texturesOn ? "on" : "off", app.ui().zoom() * 100);
  o += b;
  if (app.hudVisible()) o += " · frame-rate read-out on";
  return o;
}
}  // namespace

void B1Runner::finishSize() {
  if (fCur.size.empty()) return;
  fDone.push_back(fCur);
  std::string dir = outDirOverride.empty() ? reportDir() : outDirOverride;
  std::string base = dir + "/Fortuan native bench B1 " + shownVersion(fApp) + " " + fCur.size + " " + fStamp;
  fLastReport = report(fCur);
  fLastPath = base + ".txt";
  frame::writeFileAtomic(fLastPath, fLastReport);
  frame::writeFileAtomic(base + ".json", reportJson(fCur));
  fCur = SizeResult{};
}

// The runner never forces frames of its own: it wakes at the next thing due (load check, settle, step end) and ticks on
// every frame only in steps that act per frame (scroll and zoom, the clicks, a port with 'each'), where frames happen anyway.
bool B1Runner::tick(double now) { return advance(now); }
void B1Runner::wake(double now) { if (advance(now)) animate(); }

bool B1Runner::perFrame() const {
  if (fStage == Between) return true;
  if (fStage != Step) return false;
  std::string k = steps()[fStep].key;
  auto it = fPorts.find(k);
  return k == "scroll" || k == "mutesolo" || (it != fPorts.end() && it->second.each);
}

bool B1Runner::advance(double now) {
  fNow = now;
  if (!fRunning) return false;
  ui::ArrangeScreen* a = fApp.arrangement();
  switch (fStage) {
    case Loading:
      if (a->engine().loading() || a->stats.loads == fLoads0) { fT0 = -1; if (now - fLoadT0 > 120) { fCur.error = "the song did not load in 2 minutes"; finishSize(); fStage = Between; } break; }
      if (fT0 < 0) fT0 = now;
      if (now - fT0 > 0.3) {  // the load callback has run (poll on the arrangement's frames)
        fCur.loadSec = now - fLoadT0 - 0.3;
        if (!a->stats.loadOk && a->engine().hasSound()) fCur.error = "421Thalamus: " + a->stats.lastLoad.substr(0, 200);
        a->locate(0);
        fT0 = now;
        fStage = Settle;
      }
      break;
    case Settle:
      if (now - fT0 >= 2.0) { fStep = 0; beginStep(now); }
      break;
    case Step: {
      const StepDef& d = steps()[fStep];
      double t = now - fT0;
      std::string k = d.key;
      if (k == "scroll") {
        // the web's pattern in spirit: wheel scrolling right and down, then back, with a zoom in and out every 2 s
        // by the clock, not by the frame (23 Dec 2026): 0.6 beats and 6 points per 1/60 s, so a 240 Hz display does not
        // scroll four times as far as a 60 Hz one
        double ph = std::fmod(t, 2.0);
        const double k = fScrollAt < 0 ? 1 : std::clamp((now - fScrollAt) * 60, 0.0, 4.0);
        fScrollAt = now;
        a->scrollBy((ph < 1 ? 0.6 : -0.6) * k, (float)((ph < 1 ? 6 : -6) * k));
        int slot = (int)(t * 2);  // a zoom step every half second: in, in, out, out
        if (slot != fSlot) { fSlot = slot; a->zoomAt(slot % 4 < 2 ? 1.25 : 0.8, a->timelineWidth() * 0.5f); }
      } else if (k == "mutesolo" && a->song() && !a->song()->tracks.empty()) {
        int n = (int)a->song()->tracks.size();
        int slot = (int)(t * 1.5);  // a click every 2/3 s (the engine gets the tracks' levels, ArrangeScreen::sendLevels)
        if (slot != fSlot) { fSlot = slot; a->toggleTrack(slot % n, slot % 3 == 2 ? "solo" : "mute"); }
      }
      auto it = fPorts.find(k);
      if (it != fPorts.end() && it->second.each) it->second.each(t);
      if (t >= d.seconds * stepScale) endStep(now);
      break;
    }
    case Between:
      if (fCur.size.empty() || fStep < 0 || fStep + 1 >= (int)steps().size()) {
        if (!fCur.size.empty()) { if (a->playing()) a->stop(); finishSize(); }
        if (fSizes.empty()) {
          fRunning = false;
          fStage = Idle;
          if (a->playing()) a->stop();
          std::string msg = "Benchmark done · report in " + (outDirOverride.empty() ? reportDir() : outDirOverride);
          fApp.ui().notify(msg, 1);
          if (!fLastReport.empty()) fApp.host().setClipboardText(fLastReport);
          if (fQuit) { fApp.frame().shutdown(); fApp.host().quit(); }
          return false;
        }
        if (fWait < 0) fWait = now + 1.5;  // a breath before each song (first run: the start-up layers have opened)
        if (now < fWait) break;
        fWait = -1;
        fStep = -1;
        nextSize();
      } else {
        ++fStep;
        beginStep(now);
      }
      break;
    default: break;
  }
  if (!fRunning) return false;
  if (perFrame()) return true;
  double due = now + 0.1;  // Loading: look again soon
  if (fStage == Settle) due = fT0 + 2.0;
  if (fStage == Step) due = fT0 + steps()[fStep].seconds * stepScale;
  wakeAt(std::max(due, now + 0.001));
  return false;
}

// ---- report

std::string B1Runner::report(const SizeResult& r) const {
  AppCore& app = fApp;
  const frame::FrameInfo& fi = app.frame().info;
  Host& h = app.host();
  SkSize ws = app.ui().size();
  char b[512];
  std::string o;
  static const std::unordered_map<std::string, std::string> sizeName = {
      {"light", "Light (8 tracks)"}, {"normal", "Normal (24 tracks, like a real song)"}, {"heavy", "Heavy (64 tracks, with stress tracks)"}};
  auto sn = sizeName.find(r.size);
  const std::string label = h.buildLabel();
  o += "FORTUAN NATIVE BENCHMARK B1 · size " + (sn != sizeName.end() ? sn->second : r.size) + " · Fortuan Native " + shownVersion(app) +
       (fi.build.empty() ? "" : " (" + fi.build + ")") + (label.empty() ? "" : " · " + label) + " · " + fi.platform + "\n";
  std::snprintf(b, sizeof b, "machine: %s · display %.0f Hz · window %dx%d pt at %.2gx · backend %s\n", machineLine().c_str(), h.displayHz(),
                (int)ws.width(), (int)ws.height(), app.lastScale(), h.backendName().c_str());
  o += b;
  o += "screen: " + screenLine(app) + "\n";
  Eng e = engineNow(app.arrangement()->engine());
  o += "engine: " + app.arrangement()->engine().name();
  if (e.ok) { std::snprintf(b, sizeof b, " · device %s, %.0f Hz, buffer %.0f frames", e.device.c_str(), e.rate, e.buffer); o += b; }
  o += " · song " + r.file + " (" + std::to_string(r.tracks) + " tracks)";
  if (r.loadSec >= 0) { std::snprintf(b, sizeof b, " · loaded and ready in %.2f s", r.loadSec); o += b; }
  o += "\n";
  if (!r.error.empty()) o += "!!! " + r.error + "\n";
#if defined(__APPLE__)
  o += "trace: signposts 'com.fortuan.421.native' (Points of Interest: one interval per step, one event per frame, 'Long frame' > 33 ms)";
  o += fTracePath.empty() ? " · Instruments trace off (View > Run the benchmark with an Instruments trace)\n" : " · Instruments trace " + fTracePath + "\n";
#else
  o += "trace: none on this platform yet (signposts are Mac only)\n";
#endif
  o += "steps (s): ";
  for (auto& s : r.steps) if (s.skipped.empty()) { std::snprintf(b, sizeof b, "%s %.0f, ", s.key.c_str(), s.wall); o += b; }
  o += "\n\n== STEPS (fps = display frames kept up with / seconds; 'copy' = nothing repainted, only the playhead or another line\n"
       "   moved over the kept picture; 'same' = nothing changed, so nothing was presented; a still screen presents ~0 frames.\n"
       "   421T load = time in the sound card's own callback; look-ahead work runs beside it; late = look-ahead blocks not ready)\n";
  o += "  " + pad("step", 40) + "frames  copy  same   fps  frame ms p50/p95/p99   >33ms  UI ms p50/p95/p99    GPU ms avg/p95  redrawn  CPU cores  421T load avg/worst  ovl  late  MB start>end\n";
  std::vector<std::string> skipped;
  for (auto& s : r.steps) {
    if (!s.skipped.empty()) { skipped.push_back(s.name); continue; }
    std::string l = "  " + pad(s.name, 40);
    l += pad(std::to_string(s.frames), 6, true) + pad(std::to_string(s.copyOnly), 6, true) + pad(std::to_string(s.same), 6, true) + pad(fmt("%.1f", s.fps), 6, true) + "  ";
    l += pad(fmt("%.1f", s.ivP50) + "/" + fmt("%.1f", s.ivP95) + "/" + fmt("%.1f", s.ivP99), 20) + pad(std::to_string(s.long33), 6, true) + "  ";
    l += pad(fmt("%.2f", s.uiP50) + "/" + fmt("%.2f", s.uiP95) + "/" + fmt("%.2f", s.uiP99), 20);
    l += pad(fmt("%.2f", s.gpuAvg) + "/" + fmt("%.2f", s.gpuP95), 16) + pad(fmt("%.0f %%", s.dirty * 100), 8, true) + "  ";
    l += pad(fmt("%.2f", s.cpuCores), 9, true) + "  " + pad(fmt("%.1f %%", s.engLoad) + "/" + fmt("%.0f %%", s.engWorst), 19, true);
    l += pad(s.overloads < 0 ? "-" : std::to_string(s.overloads), 5, true) + pad(s.late < 0 ? "-" : std::to_string(s.late), 6, true) + "  " + fmt("%.0f", s.memStart) + ">" + fmt("%.0f", s.memEnd);
    o += l + "\n";
  }
  if (!skipped.empty()) {
    o += "  not in the native app yet (skipped, no waiting): ";
    for (size_t i = 0; i < skipped.size(); ++i) o += (i ? ", " : "") + skipped[i];
    o += "\n";
  }
  // where the UI thread's time went
  o += "\n== WHERE THE UI TIME WENT (ms per frame, average. ticks = animations, meters, timers; layout = placing the window's parts;\n"
       "   paint = drawing the areas that changed; present = handing the picture to the GPU and the display; wait = the part of\n"
       "   present spent waiting for the display to take the next picture, '-' = not measured here)\n";
  o += "  " + pad("step", 40) + " ticks  layout   paint  present    wait   layouts  song sent to the engine\n";
  for (auto& s : r.steps) {
    if (!s.skipped.empty()) continue;
    o += "  " + pad(s.name, 40) + pad(fmt("%.2f", s.uiTick), 6, true) + pad(fmt("%.2f", s.uiLayout), 8, true) + pad(fmt("%.2f", s.uiPaint), 8, true) +
         pad(fmt("%.2f", s.uiPresent), 9, true) + pad(s.uiWait < 0 ? "-" : fmt("%.2f", s.uiWait), 8, true) + pad(std::to_string(s.layouts), 10, true) +
         pad(std::to_string(s.songsSent), 9, true) + "\n";
  }
  o += "\n== LONGEST FRAMES (up to 8 per step, the longest first; 'frame' = time since the frame before, 'UI' = the UI thread's work\n"
       "   in it and its parts as above. A long frame with little UI time was not held up by the app's own drawing.\n"
       "   'busy before' = the UI thread's own work between the frame before and this one (timers, input, song work): with\n"
       "   little of that too, the frame was held up outside Fortuan, by the display or the system.\n"
       "   'biggest' = the largest area redrawn, as left,top width x height in window points)\n";
  for (auto& s : r.steps) {
    if (!s.skipped.empty()) continue;
    o += "  " + s.name + ": " + std::to_string(s.long33) + " over 33 ms\n";
    for (const FrameRec& f : s.worst) {
      const double present = std::max(0.0, f.cpuMs - f.tickMs - f.layoutMs - f.paintMs);
      std::string l = "    at " + pad(fmt("%.2f", f.t), 6, true) + " s  frame " + pad(fmt("%.1f", f.intervalMs), 6, true) + " ms  UI " + pad(fmt("%.2f", f.cpuMs), 6, true) +
                      " = ticks " + fmt("%.2f", f.tickMs) + " + layout " + fmt("%.2f", f.layoutMs) + " + paint " + fmt("%.2f", f.paintMs) + " + present " + fmt("%.2f", present);
      if (f.waitMs >= 0) l += " (wait " + fmt("%.2f", f.waitMs) + ")";
      if (f.gpuMs >= 0) l += " · GPU " + fmt("%.2f", f.gpuMs);
      if (f.busyMs >= 0) l += " · busy before " + fmt("%.2f", f.busyMs);
      if (f.dirty > 0) {
        std::snprintf(b, sizeof b, " · redrawn %.0f %% in %d area%s, biggest %.0f,%.0f %.0fx%.0f", f.dirty * 100, f.areas, f.areas == 1 ? "" : "s", f.big.left(), f.big.top(), f.big.width(), f.big.height());
        l += b;
      } else {
        l += " · nothing redrawn";
      }
      if (f.laidOut) l += " · window laid out";
      if (f.sentSong) l += " · song sent to the engine";
      o += l + "\n";
    }
  }
  o += "\n== WHAT WAS REDRAWN MOST (frames of a step grouped by their biggest redrawn area, the group that took the most UI time first;\n"
       "   area as left,top width x height in window points, 'of window' = its share; paint and UI = ms per such frame, average;\n"
       "   'asked by' = the parts of the window that asked for a redraw in those frames, with the number of frames)\n";
  for (auto& s : r.steps) {
    if (s.skipped.empty() && s.areas.empty()) o += "  " + s.name + ": nothing redrawn\n";
    if (!s.skipped.empty() || s.areas.empty()) continue;
    o += "  " + s.name + "\n";
    const double win = std::max(1.0, (double)ws.width() * ws.height());
    for (const auto& a : s.areas) {
      std::snprintf(b, sizeof b, "    %5d frames  %4.0f,%-4.0f %4.0fx%-4.0f  %3.0f %% of window  paint %6.2f  UI %6.2f\n", a.frames, a.r.left(), a.r.top(), a.r.width(), a.r.height(),
                    a.r.width() * a.r.height() / win * 100, a.paintMs, a.uiMs);
      o += b;
      if (!a.askedBy.empty()) {
        std::string w = "                  asked by: ";
        for (size_t i = 0; i < a.askedBy.size(); ++i) w += (i ? ", " : "") + a.askedBy[i].first + " x" + std::to_string(a.askedBy[i].second);
        o += w + "\n";
      }
    }
  }
  // side by side
  WebSet w = webNumbers(outDirOverride.empty() ? reportDir() : outDirOverride, r.size);
  o += "\n== NATIVE vs WEB (" + w.source + ")\n";
  o += "  web 'worst 1%' = the slowest 1 % of frames; native 'p99' = the same thing. Web 'main ms/fr' = page main thread per frame; native = UI thread per frame.\n";
  o += "  " + pad("step", 40) + "fps web > native   worst1% web > p99 native   main/UI ms web > native   CPU cores web > native\n";
  for (auto& s : r.steps) {
    if (!s.skipped.empty()) continue;
    auto it = w.rows.find(s.key);
    std::string l = "  " + pad(s.name, 40);
    if (it == w.rows.end()) { o += l + "(no web number)\n"; continue; }
    const WebRow& x = it->second;
    l += pad(fmt("%.0f", x.fps) + " > " + fmt("%.0f", s.fps), 18) + pad(fmt("%.1f", x.worst) + " > " + fmt("%.1f", s.ivP99), 27);
    l += pad(fmt("%.2f", x.mainMs) + " > " + fmt("%.2f", s.uiAvg), 26) + fmt("%.2f", x.cpu) + " > " + fmt("%.2f", s.cpuCores);
    o += l + "\n";
  }
  o += "\nNot measured natively (no counterpart): Chromium layers/style/paint, page timers. Push press > light: not in the native app yet.\n";
  return o;
}

std::string B1Runner::reportJson(const SizeResult& r) const {
  Json j = Json::object();
  const frame::FrameInfo& fi = fApp.frame().info;
  j.set("test", "B1").set("app", "Fortuan Native").set("version", shownVersion(fApp)).set("build", fi.build).set("label", fApp.host().buildLabel());
  j.set("platform", fi.platform).set("screen", screenLine(fApp));
  j.set("machine", machineLine()).set("displayHz", fApp.host().displayHz()).set("backend", fApp.host().backendName());
  j.set("size", r.size).set("song", r.file).set("tracks", r.tracks).set("loadSec", r.loadSec).set("error", r.error);
  Json st = Json::array();
  for (auto& s : r.steps) {
    Json x = Json::object();
    x.set("key", s.key).set("name", s.name);
    if (!s.skipped.empty()) { x.set("skipped", s.skipped); st.push(std::move(x)); continue; }
    x.set("seconds", s.wall).set("frames", s.frames).set("copyOnly", s.copyOnly).set("same", s.same).set("fps", s.fps);
    x.set("frameP50", s.ivP50).set("frameP95", s.ivP95).set("frameP99", s.ivP99).set("frameMax", s.ivMax).set("long33", s.long33);
    x.set("uiP50", s.uiP50).set("uiP95", s.uiP95).set("uiP99", s.uiP99).set("uiAvg", s.uiAvg);
    x.set("gpuAvg", s.gpuAvg).set("gpuP95", s.gpuP95).set("redrawn", s.dirty).set("cpuCores", s.cpuCores);
    x.set("engineLoad", s.engLoad).set("engineWorst", s.engWorst).set("overloads", (double)s.overloads).set("late", (double)s.late);
    x.set("memStartMB", s.memStart).set("memEndMB", s.memEnd);
    x.set("uiTicks", s.uiTick).set("uiLayout", s.uiLayout).set("uiPaint", s.uiPaint).set("uiPresent", s.uiPresent).set("uiWait", s.uiWait);
    x.set("layouts", s.layouts).set("songsSent", s.songsSent);
    Json wf = Json::array();
    for (const FrameRec& f : s.worst) {
      Json y = Json::object();
      y.set("at", f.t).set("frame", f.intervalMs).set("ui", f.cpuMs).set("gpu", f.gpuMs).set("ticks", f.tickMs).set("layout", f.layoutMs).set("paint", f.paintMs);
      y.set("wait", f.waitMs).set("redrawn", f.dirty).set("areas", f.areas).set("laidOut", f.laidOut).set("songSent", f.sentSong).set("busyBefore", f.busyMs);
      Json bg = Json::array();
      for (float v : {f.big.left(), f.big.top(), f.big.width(), f.big.height()}) bg.push(Json((double)v));
      y.set("biggest", std::move(bg));
      wf.push(std::move(y));
    }
    x.set("longest", std::move(wf));
    Json ar = Json::array();
    for (const auto& a : s.areas) {
      Json y = Json::object();
      Json bg = Json::array();
      for (float v : {a.r.left(), a.r.top(), a.r.width(), a.r.height()}) bg.push(Json((double)v));
      y.set("area", std::move(bg)).set("frames", a.frames).set("paint", a.paintMs).set("ui", a.uiMs);
      Json who = Json::array();
      for (const auto& w : a.askedBy) who.push(Json::object().set("part", w.first).set("frames", w.second));
      y.set("askedBy", std::move(who));
      ar.push(std::move(y));
    }
    x.set("redrawnMost", std::move(ar));
    st.push(std::move(x));
  }
  j.set("steps", std::move(st));
  return j.dump(true);
}

}  // namespace fn::bench
