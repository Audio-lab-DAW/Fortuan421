// Fortuan Native: a background program with two pipes (child.h).
#include "ai/child.h"

#include <chrono>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <pthread/qos.h>
#include <pthread/spawn.h>
#endif
extern char** environ;
#endif

namespace fn::ai {

namespace {
// feeds bytes in, hands whole lines on
struct Lines {
  std::string left;
  const std::function<void(const std::string&)>& on;
  void add(const char* p, size_t n) {
    left.append(p, n);
    size_t a = 0;
    for (size_t e; (e = left.find('\n', a)) != std::string::npos; a = e + 1) {
      std::string l = left.substr(a, e - a);
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (on && !l.empty()) on(l);
    }
    left.erase(0, a);
  }
};
}  // namespace

#if defined(_WIN32)

namespace {
std::wstring W(const std::string& s) {
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w((size_t)n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}
std::wstring quoted(const std::string& s) {  // as CommandLineToArgvW reads it back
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
std::wstring commandLine(const std::vector<std::string>& args) {
  std::wstring l;
  for (auto& a : args) l += (l.empty() ? L"" : L" ") + quoted(a);
  return l;
}
}  // namespace

struct Child::Sys {
  std::mutex m;
  HANDLE proc = nullptr, in = nullptr, out = nullptr;
};

bool Child::start(const std::vector<std::string>& args, const std::string& errFile, std::function<void(const std::string&)> onLine,
                  std::function<void(int)> onEnd) {
  if (fS || args.empty()) return false;
  SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
  HANDLE inR = nullptr, inW = nullptr, outR = nullptr, outW = nullptr;
  if (!CreatePipe(&inR, &inW, &sa, 0)) return false;
  if (!CreatePipe(&outR, &outW, &sa, 0)) { CloseHandle(inR); CloseHandle(inW); return false; }
  SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
  HANDLE err = CreateFileW(W(errFile).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (err == INVALID_HANDLE_VALUE) err = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
  // only these three go to the program, nothing else the app has open
  HANDLE give[3] = {inR, outW, err};
  SIZE_T need = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &need);
  std::vector<char> room(need);
  auto* list = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data();
  bool ok = InitializeProcThreadAttributeList(list, 1, 0, &need);
  const bool made = ok;
  ok = ok && UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, give, sizeof(give), nullptr, nullptr);
  STARTUPINFOEXW si = {};
  si.StartupInfo.cb = sizeof(si);
  si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  si.StartupInfo.hStdInput = inR;
  si.StartupInfo.hStdOutput = outW;
  si.StartupInfo.hStdError = err;
  si.lpAttributeList = list;
  PROCESS_INFORMATION pi = {};
  std::wstring line = commandLine(args);
  ok = ok && CreateProcessW(W(args[0]).c_str(), line.data(), nullptr, nullptr, TRUE,
                            CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &si.StartupInfo, &pi);
  if (made) DeleteProcThreadAttributeList(list);
  CloseHandle(inR);
  CloseHandle(outW);
  CloseHandle(err);
  if (!ok) { CloseHandle(inW); CloseHandle(outR); return false; }
  CloseHandle(pi.hThread);
  fS = std::make_unique<Sys>();
  fS->proc = pi.hProcess;
  fS->in = inW;
  fS->out = outR;
  fRead = std::thread([s = fS.get(), onLine = std::move(onLine), onEnd = std::move(onEnd)] {
    Lines lines{"", onLine};
    char b[4096];
    DWORD n = 0;
    while (ReadFile(s->out, b, sizeof b, &n, nullptr) && n) lines.add(b, n);
    WaitForSingleObject(s->proc, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(s->proc, &code);
    if (onEnd) onEnd((int)code);
  });
  return true;
}

void Child::say(const std::string& line) {
  if (!fS) return;
  std::lock_guard<std::mutex> l(fS->m);
  DWORD n = 0;
  const std::string t = line + "\n";
  WriteFile(fS->in, t.data(), (DWORD)t.size(), &n, nullptr);
}

void Child::kill() {
  if (fS) TerminateProcess(fS->proc, 1);
}

Child::~Child() {
  kill();
  if (fRead.joinable()) fRead.join();
  if (fS) for (HANDLE h : {fS->proc, fS->in, fS->out}) if (h) CloseHandle(h);
}

int Child::run(const std::vector<std::string>& args, const std::atomic<bool>& stop) {
  STARTUPINFOW si = {};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi = {};
  std::wstring line = commandLine(args);
  if (!CreateProcessW(W(args[0]).c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) return -1;
  while (WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT)
    if (stop) TerminateProcess(pi.hProcess, 1);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return stop ? -1 : (int)code;
}

#elif defined(__EMSCRIPTEN__)

struct Child::Sys {};
bool Child::start(const std::vector<std::string>&, const std::string&, std::function<void(const std::string&)>, std::function<void(int)>) { return false; }
void Child::say(const std::string&) {}
void Child::kill() {}
Child::~Child() = default;
int Child::run(const std::vector<std::string>&, const std::atomic<bool>&) { return -1; }

#else

struct Child::Sys {
  std::mutex m;
  pid_t pid = 0;  // 0 = it has ended
  int in = -1, out = -1;
};

namespace {
bool spawn(const std::vector<std::string>& args, posix_spawn_file_actions_t* fa, pid_t& pid) {
  std::vector<char*> av;
  for (auto& a : args) av.push_back(const_cast<char*>(a.c_str()));
  av.push_back(nullptr);
  posix_spawnattr_t at;
  posix_spawnattr_init(&at);
#if defined(__APPLE__)
  posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT);
  posix_spawnattr_set_qos_class_np(&at, QOS_CLASS_UTILITY);
#endif
  const int e = posix_spawn(&pid, av[0], fa, &at, av.data(), environ);
  posix_spawnattr_destroy(&at);
  if (e) return false;
  setpriority(PRIO_PROCESS, (id_t)pid, 15);
  return true;
}
bool pipes(int p[2]) {
#if defined(__linux__)
  return pipe2(p, O_CLOEXEC) == 0;
#else
  if (pipe(p)) return false;
  for (int i = 0; i < 2; ++i) fcntl(p[i], F_SETFD, FD_CLOEXEC);
  return true;
#endif
}
}  // namespace

bool Child::start(const std::vector<std::string>& args, const std::string& errFile, std::function<void(const std::string&)> onLine,
                  std::function<void(int)> onEnd) {
  if (fS || args.empty()) return false;
  std::signal(SIGPIPE, SIG_IGN);  // a command to a program that has just ended is no reason to end too
  int in[2], out[2];
  if (!pipes(in)) return false;
  if (!pipes(out)) { close(in[0]); close(in[1]); return false; }
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, in[0], 0);
  posix_spawn_file_actions_adddup2(&fa, out[1], 1);
  posix_spawn_file_actions_addopen(&fa, 2, errFile.empty() ? "/dev/null" : errFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  pid_t pid = 0;
  const bool ok = spawn(args, &fa, pid);
  posix_spawn_file_actions_destroy(&fa);
  close(in[0]);
  close(out[1]);
  if (!ok) { close(in[1]); close(out[0]); return false; }
  fS = std::make_unique<Sys>();
  fS->pid = pid;
  fS->in = in[1];
  fS->out = out[0];
  fRead = std::thread([s = fS.get(), pid, onLine = std::move(onLine), onEnd = std::move(onEnd)] {
    Lines lines{"", onLine};
    char b[4096];
    for (;;) {
      const ssize_t n = read(s->out, b, sizeof b);
      if (n > 0) lines.add(b, (size_t)n);
      else if (n == 0 || errno != EINTR) break;
    }
    // wait without taking it away, so kill() never meets a number that belongs to another program by now
    siginfo_t si;
    while (waitid(P_PID, (id_t)pid, &si, WEXITED | WNOWAIT) != 0 && errno == EINTR) {}
    int st = 0;
    {
      std::lock_guard<std::mutex> l(s->m);
      while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
      s->pid = 0;
    }
    if (onEnd) onEnd(WIFEXITED(st) ? WEXITSTATUS(st) : -1);
  });
  return true;
}

void Child::say(const std::string& line) {
  if (!fS) return;
  const std::string t = line + "\n";
  while (write(fS->in, t.data(), t.size()) < 0 && errno == EINTR) {}
}

void Child::kill() {
  if (!fS) return;
  std::lock_guard<std::mutex> l(fS->m);
  if (fS->pid > 0) ::kill(fS->pid, SIGKILL);
}

Child::~Child() {
  kill();
  if (fRead.joinable()) fRead.join();
  if (fS) { close(fS->in); close(fS->out); }
}

int Child::run(const std::vector<std::string>& args, const std::atomic<bool>& stop) {
  pid_t pid = 0;
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  for (int i = 0; i < 3; ++i) posix_spawn_file_actions_addopen(&fa, i, "/dev/null", i ? O_WRONLY : O_RDONLY, 0);
  const bool ok = spawn(args, &fa, pid);
  posix_spawn_file_actions_destroy(&fa);
  if (!ok) return -1;
  for (;;) {
    int st = 0;
    const pid_t r = waitpid(pid, &st, WNOHANG);
    if (r == pid) return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (r < 0 && errno != EINTR) return -1;
    if (stop) { ::kill(pid, SIGKILL); waitpid(pid, &st, 0); return -1; }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

#endif

Child::Child() = default;  // here, where Sys is known

}  // namespace fn::ai
