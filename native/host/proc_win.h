// task NB N3 W4 (VST3 on Windows, docs/native-windows-build.md): the scanner and the probe run every plug-in in a child
// process, so a bad plug-in cannot take the engine down. On the Mac and Linux that is fork and exec (scan.cpp, diag.cpp);
// on Windows it is CreateProcess, here. <windows.h> stays in proc_win.cpp so its macros never reach the host's code.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace alwinproc {
struct ChildResult {
    bool started = false;     // false: the program could not be started
    bool timedOut = false;    // it ran longer than the limit and was stopped
    bool crashed = false;     // it ended by an exception (an exit code from 0xC0000000 up) or by abort()
    unsigned long exitCode = 0;
    std::string out;          // what it printed (when asked for), \r removed
};
// Runs exe with args (UTF-8), no window, stderr to NUL; stdout captured when captureOut (else to NUL). Stops it after
// timeoutSeconds, or as soon as stopped() says so (asked twenty times a second; timedOut then too). Waits for it to end.
ChildResult run(const std::string& exe, const std::vector<std::string>& args, int timeoutSeconds, bool captureOut, const std::function<bool()>& stopped = {});
// In a child: no Windows error boxes (crash, missing DLL, abort), stdout in binary mode (no \r added).
void quietChild();
}  // namespace alwinproc
