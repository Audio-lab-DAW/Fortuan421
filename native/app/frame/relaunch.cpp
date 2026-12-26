// Fortuan Native: starts the app again after this run has ended (Restart Fortuan). A small shell waits two seconds, so the
// old copy has let go of the sound card and its settings, then opens the app.
#include "frame/relaunch.h"

#include <string>

#if defined(_WIN32)
#include <windows.h>
#include <appmodel.h>
#elif !defined(__EMSCRIPTEN__)
#include <climits>
#include <cstdlib>
#include <filesystem>
#include <spawn.h>
extern char** environ;
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

namespace fn::frame {

bool relaunchApp() {
#if defined(__EMSCRIPTEN__)
  return false;
#elif defined(_WIN32)
  wchar_t exe[4096];
  const DWORD n = GetModuleFileNameW(nullptr, exe, 4096);
  if (n == 0 || n >= 4096) return false;
  std::wstring target(exe, n);
  wchar_t id[256];
  UINT32 idLen = 256;
  if (GetCurrentApplicationUserModelId(&idLen, id) == ERROR_SUCCESS) target = L"shell:AppsFolder\\" + std::wstring(id);  // the Store's copy
  std::wstring line = L"cmd.exe /d /c ping -n 3 127.0.0.1 >nul & start \"\" \"" + target + L"\"";
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
#else
  std::string exe;
  std::string script = "sleep 2; exec \"$0\"";
#if defined(__APPLE__)
  char buf[PATH_MAX];
  uint32_t n = sizeof buf;
  if (_NSGetExecutablePath(buf, &n) != 0) return false;
  exe = buf;
  // <App>.app/Contents/MacOS/<binary>: the app bundle opens as from the Finder
  const std::filesystem::path app = std::filesystem::path(exe).parent_path().parent_path().parent_path();
  if (app.extension() == ".app") {
    exe = app.string();
    script = "sleep 2; exec /usr/bin/open -n \"$0\"";
  }
#else
  std::error_code ec;
  exe = std::filesystem::read_symlink("/proc/self/exe", ec).string();
  if (ec) return false;
  if (const char* image = std::getenv("APPIMAGE")) exe = image;  // the program itself is in a folder that goes when this run ends
#endif
  char sh[] = "/bin/sh", c[] = "-c";
  char* args[] = {sh, c, script.data(), exe.data(), nullptr};
  pid_t pid = 0;
  return posix_spawn(&pid, sh, nullptr, nullptr, args, environ) == 0;
#endif
}

}  // namespace fn::frame
