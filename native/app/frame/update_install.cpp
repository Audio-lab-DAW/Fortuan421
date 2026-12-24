#include "frame/update_install.h"

#include "fn_version.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

#include "frame/json.h"
#include "frame/updater.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <cerrno>
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fn::frame {
namespace fs = std::filesystem;
namespace {

fs::path P(const std::string& s) { return fs::u8path(s); }
std::string U(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

#if defined(_WIN32)
constexpr const char* kProgram = "Fortuan Native.exe";
#else
constexpr const char* kProgram = "Fortuan Native";
#endif

#if defined(_WIN32)
std::wstring W(const std::string& s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}
// one argument as CommandLineToArgvW reads it back
std::wstring quoted(const std::string& s) {
  std::wstring r = L"\"";
  size_t slashes = 0;
  for (wchar_t c : W(s)) {
    if (c == L'\\') { ++slashes; continue; }
    r.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
    slashes = 0;
    r += c;
  }
  r.append(slashes * 2, L'\\');
  return r + L"\"";
}
#endif

// Starts a program. waitS > 0: waits for it and returns its exit code (-1 = not started or too slow, then it is ended);
// waitS == 0: leaves it running on its own and returns 0 (-1 = not started).
int run(const std::vector<std::string>& args, double waitS, const std::string& cwd = "") {
#if defined(_WIN32)
  std::wstring line;
  for (auto& a : args) line += (line.empty() ? L"" : L" ") + quoted(a);
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {};
  const std::wstring dir = W(cwd);
  if (!CreateProcessW(W(args[0]).c_str(), line.data(), nullptr, nullptr, FALSE, waitS > 0 ? CREATE_NO_WINDOW : CREATE_NEW_PROCESS_GROUP, nullptr,
                      cwd.empty() ? nullptr : dir.c_str(), &si, &pi))
    return -1;
  int code = 0;
  if (waitS > 0) {
    DWORD c = 0;
    if (WaitForSingleObject(pi.hProcess, (DWORD)(waitS * 1000)) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &c)) code = (int)c;
    else { TerminateProcess(pi.hProcess, 1); code = -1; }
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return code;
#elif defined(__EMSCRIPTEN__)
  return -1;
#else
  std::vector<char*> av;
  for (auto& a : args) av.push_back(const_cast<char*>(a.c_str()));
  av.push_back(nullptr);
  posix_spawnattr_t at;
  posix_spawnattr_init(&at);
  if (waitS <= 0) posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSID);  // it lives on when this app closes
  pid_t pid = 0;
  const int e = posix_spawn(&pid, av[0], nullptr, &at, av.data(), environ);
  posix_spawnattr_destroy(&at);
  if (e) return -1;
  if (waitS <= 0) return 0;
  for (double t = 0; t < waitS; t += 0.02) {
    int st = 0;
    const pid_t r = waitpid(pid, &st, WNOHANG);
    if (r == pid) return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (r < 0 && errno != EINTR) return -1;
    nap(20);
  }
  kill(pid, SIGKILL);
  waitpid(pid, nullptr, 0);
  return -1;
#endif
}

long long ownPid() {
#if defined(_WIN32)
  return (long long)GetCurrentProcessId();
#elif defined(__EMSCRIPTEN__)
  return 0;
#else
  return (long long)getpid();
#endif
}

bool waitGone(long long pid, double seconds) {
#if defined(_WIN32)
  HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
  if (!h) return true;  // no such process any more
  const bool gone = WaitForSingleObject(h, (DWORD)(seconds * 1000)) == WAIT_OBJECT_0;
  CloseHandle(h);
  return gone;
#elif defined(__EMSCRIPTEN__)
  return false;
#else
  for (double t = 0; t < seconds; t += 0.1) {
    if (kill((pid_t)pid, 0) != 0 && errno == ESRCH) return true;
    nap(100);
  }
  return false;
#endif
}

void writeResult(const std::string& file, bool ok, const std::string& label, const std::string& error) {
  Json j = Json::object();
  j.set("ok", ok).set("label", label).set("error", error);
  std::ofstream(P(file), std::ios::binary) << j.dump();
}

void openApp(const std::string& app) {
  if (std::getenv("FN_UPDATE_NO_START")) return;  // the package check in CI
#if defined(__APPLE__)
  if (P(app).extension() == ".app") { run({"/usr/bin/open", app}, 20); return; }
#endif
  run({programIn(app)}, 0, app);
}

// renames, trying again for a while: on Windows a virus scanner can hold a file for a moment after the app has closed
bool renameSoon(const fs::path& a, const fs::path& b, double seconds, std::error_code& ec) {
  for (double t = 0;; t += 0.25) {
    fs::rename(a, b, ec);
    if (!ec) return true;
    if (t >= seconds) return false;
    nap(250);
  }
}

}  // namespace

std::string whyNotReplaceable(const std::string& app) {
  std::error_code ec;
  if (app.empty() || !fs::exists(P(app), ec)) return "Fortuan cannot find its own files.";
#if defined(__APPLE__)
  if (app.find("/AppTranslocation/") != std::string::npos)
    return "macOS runs this copy from a protected place. Close Fortuan, move it to Applications in the Finder and open it from there.";
  const fs::path dir = P(app).parent_path();
#else
  const fs::path dir = P(app);
#endif
  const fs::path probe = dir / (".fortuan-update-" + std::to_string(ownPid()));
  bool ok = false;
  { std::ofstream f(probe, std::ios::binary); f << "x"; f.flush(); ok = f.good(); }
  fs::remove(probe, ec);
  return ok ? "" : "Fortuan may not write in its own folder (" + U(dir) + "). Move it to a folder of yours.";
}

bool unpackUpdate(const std::string& zip, const std::string& dir, std::string* err) {
  std::error_code ec;
  fs::remove_all(P(dir), ec);
  fs::create_directories(P(dir), ec);
#if defined(__APPLE__)
  const int c = run({"/usr/bin/ditto", "-x", "-k", zip, dir}, 300);
#elif defined(_WIN32)
  wchar_t sys[MAX_PATH] = {};
  GetSystemDirectoryW(sys, MAX_PATH);
  const int c = run({U(fs::path(sys) / "tar.exe"), "-xf", zip, "-C", dir}, 300);  // part of Windows since 2018; reads zip files
#else
  const int c = run({"/usr/bin/unzip", "-q", zip, "-d", dir}, 300);
#endif
  if (c != 0) { if (err) *err = "The update could not be unpacked. Is the disk full?"; return false; }
  return true;
}

std::string programIn(const std::string& payload) {
  const fs::path p = P(payload);
  return U(p.extension() == ".app" ? p / "Contents" / "MacOS" / kProgram : p / kProgram);
}

std::string findPayload(const std::string& dir) {
  std::error_code ec;
  for (auto& e : fs::directory_iterator(P(dir), ec)) {
    std::error_code e2;
    if (e.is_directory(e2) && fs::exists(P(programIn(U(e.path()))), e2)) return U(e.path());
  }
  return "";
}

bool probeUpdate(const std::string& payload, const std::string& version, int build, std::string* err) {
#if defined(__APPLE__)
  if (P(payload).extension() == ".app" && run({"/usr/bin/codesign", "--verify", "--deep", "--strict", payload}, 120) != 0) {
    if (err) *err = "The new version is damaged, so it was not used.";
    return false;
  }
#endif
  std::error_code ec;
  const fs::path out = P(payload).parent_path() / "probe.txt";
  fs::remove(out, ec);
  const int c = run({programIn(payload), "--update-probe", U(out)}, 60);
  std::string v;
  int b = -1;
  {
    std::ifstream f(out);
    f >> v >> b;
  }
  fs::remove(out, ec);
  if (c != 0 || v.empty()) { if (err) *err = "The new version does not start on this computer, so it was not used."; return false; }
  if (v != version || b != build) { if (err) *err = "The download holds version " + v + ", not " + version + ", so it was not used."; return false; }
  return true;
}

std::vector<SwapPair> swapList(const std::string& payload, const std::string& app) {
  if (P(payload).extension() == ".app") return {{payload, app}};
  std::vector<SwapPair> r;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(P(payload), ec)) r.push_back({U(e.path()), U(P(app) / e.path().filename())});
  return r;
}

bool swapFiles(const std::vector<SwapPair>& list, std::string* err, double retrySeconds) {
  auto side = [](const std::string& to, const char* ext) { return P(to + ext); };
  auto dropNew = [&] { std::error_code e; for (auto& s : list) fs::remove_all(side(s.to, ".update-new"), e); };
  std::error_code ec;
  if (list.empty()) { if (err) *err = "The update is empty."; return false; }
  // the slow part first, beside the old files, which stay untouched
  for (auto& s : list) {
    fs::remove_all(side(s.to, ".update-new"), ec);
    fs::remove_all(side(s.to, ".update-old"), ec);
    fs::copy(P(s.from), side(s.to, ".update-new"), fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
    if (ec) { if (err) *err = "The new files could not be written (" + ec.message() + ")."; dropNew(); return false; }
  }
  size_t done = 0;
  bool ok = true;
  for (; ok && done < list.size(); ++done) {
    const fs::path to = P(list[done].to), old = side(list[done].to, ".update-old");
    const bool had = fs::exists(fs::symlink_status(to, ec));
    if (had && !renameSoon(to, old, retrySeconds, ec)) { ok = false; break; }
    if (!renameSoon(side(list[done].to, ".update-new"), to, retrySeconds, ec)) {
      std::error_code e2;
      if (had) renameSoon(old, to, retrySeconds, e2);
      ok = false;
      break;
    }
  }
  if (!ok) {
    if (err) *err = "The old files could not be replaced (" + ec.message() + ").";
    while (done-- > 0) {  // back to the old app, whole
      std::error_code e2;
      const fs::path to = P(list[done].to), old = side(list[done].to, ".update-old");
      fs::remove_all(to, e2);
      if (fs::exists(old, e2)) renameSoon(old, to, retrySeconds, e2);
    }
    dropNew();
    return false;
  }
  for (auto& s : list) fs::remove_all(side(s.to, ".update-old"), ec);
  return true;
}

bool startFinish(const std::string& payload, const std::string& app, const std::string& resultFile, const std::string& label) {
  if (run({programIn(payload), "--update-finish", std::to_string(ownPid()), payload, app, resultFile, label}, 0, U(P(payload).parent_path())) == 0) return true;
  writeResult(resultFile, false, label, "The new version could not be started.");
  return false;
}

namespace {
// a text value of an Info.plist in its XML form, "" = not there
std::string plistText(const std::string& s, const std::string& key) {
  size_t i = s.find("<key>" + key + "</key>");
  if (i == std::string::npos) return "";
  i += key.size() + 11;
  const size_t a = s.find("<string>", i), next = s.find("<key>", i);
  if (a == std::string::npos || a > next) return "";
  const size_t b = s.find("</string>", a);
  return b == std::string::npos ? "" : s.substr(a + 8, b - a - 8);
}
}  // namespace

std::vector<AppCopy> olderCopies(const std::string& app, const std::vector<std::string>& dirs, const std::string& version, int build) {
  std::vector<AppCopy> r;
  std::error_code ec;
  const fs::path me = fs::canonical(P(app), ec);
  if (ec || me.extension() != ".app") return r;
  bool home = false;
  for (auto& d : dirs) home |= fs::equivalent(P(d), me.parent_path(), ec);
  for (auto& d : dirs)
    for (fs::directory_iterator it(P(d), ec), end; !ec && it != end; it.increment(ec)) {
      std::error_code e2;
      const fs::path p = it->path();
      if (p.extension() != ".app" || it->is_symlink(e2) || !it->is_directory(e2) || fs::equivalent(p, me, e2)) continue;
      std::ifstream f(p / "Contents" / "Info.plist", std::ios::binary);
      const std::string s((std::istreambuf_iterator<char>(f)), {});
      const std::string id = plistText(s, "CFBundleIdentifier"), v = plistText(s, "CFBundleShortVersionString");
      if (id == "com.fortuan.421.native") {
        if (!home) continue;  // this one was opened from somewhere else: the copy in Applications may be the user's real one
        const int c = compareVersions(v, version);
        if (v.empty() || c > 0 || (c == 0 && std::atoi(plistText(s, "CFBundleVersion").c_str()) > build)) continue;
      } else if (id != "com.fortuan.421" && id != "com.audiolab.nativetest") {  // the web-based apps before the native one
        continue;
      }
      r.push_back({U(p), v});
    }
  return r;
}

void removeSwapLeftovers(const std::string& app) {
  std::vector<fs::path> gone;
  std::error_code ec;
  auto add = [&](const fs::path& p) { if (fs::exists(fs::symlink_status(p, ec))) gone.push_back(p); };
  if (P(app).extension() == ".app") {
    for (const char* e : {".update-new", ".update-old"}) add(P(app + e));
  } else {  // Windows: beside each of the package's own entries
    for (fs::directory_iterator it(P(app), ec), end; !ec && it != end; it.increment(ec)) {
      const auto e = it->path().extension();
      if (e == ".update-new" || e == ".update-old") gone.push_back(it->path());
    }
  }
  for (auto& p : gone) fs::remove_all(p, ec);
}

UpdateResult takeUpdateResult(const std::string& file) {
  UpdateResult r;
  std::string s;
  {
    std::ifstream f(P(file), std::ios::binary);
    if (!f) return r;
    s.assign((std::istreambuf_iterator<char>(f)), {});
  }
  std::error_code ec;
  fs::remove(P(file), ec);
  bool parsed = false;
  Json j = Json::parse(s, &parsed);
  if (!parsed || j.type != Json::Obj) return r;
  r.found = true;
  const Json* ok = j.find("ok");
  r.ok = ok && ok->boolean();
  r.label = j.get("label");
  r.error = j.get("error");
  return r;
}

bool updateChild(int argc, const char* const* argv, int& code) {
  const std::string a = argc > 1 ? argv[1] : "";
  if (a == "--update-probe" && argc > 2) {
    std::ofstream f(P(argv[2]));
    f << FN_DAW_VERSION << " " << std::atoi(FN_BUILD_NUMBER) << "\n";
    f.flush();
    code = f.good() ? 0 : 1;
    return true;
  }
  if (a == "--update-finish" && argc > 6) {
    const std::string payload = argv[3], app = argv[4], result = argv[5], label = argv[6];
    code = 1;
    if (!waitGone(std::atoll(argv[2]), 120)) {
      writeResult(result, false, label, "Fortuan did not close, so nothing was changed.");
      return true;
    }
    std::string err;
    const bool ok = swapFiles(swapList(payload, app), &err);
    writeResult(result, ok, label, err);
    openApp(app);  // the new one, or after a failure the old one, which is still whole
    code = ok ? 0 : 1;
    return true;
  }
  return false;
}

}  // namespace fn::frame
