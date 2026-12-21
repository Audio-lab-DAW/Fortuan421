// alengine: 421Thalamus as a helper program for the Electron app (task NB-N1; since task NUI1, 21 Dec 2026, a thin
// program over libthalamus, native/engine/thalamus/). One JSON object per line on stdin, one per line on stdout; the
// protocol is in the notes at the top of thalamus/engine.cpp and in docs/native-state-protocol.md.
// This file holds only what belongs to a helper process: the line reader (with the 'ping' fast path), the watch on the
// parent process, and the shutdown guard. Everything the engine does is in the library.
#include "thalamus/thalamus.h"
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#ifdef _WIN32
#include "plat_win.h"   // task NB W1b: exitWithParent
#else
#include <unistd.h>
#endif

// task OVS (14 Dec 2026): the line reader. Commands run one at a time on the command thread (a project load can take seconds
// on a slow Mac); 'ping' is answered right here, by the thread that reads the lines, from atomics only (thal::pingLine), so
// the shell's watchdog never takes a busy engine that still plays for a hung one. Every other line is queued.
namespace rdq {
std::mutex m; std::condition_variable cv; std::deque<std::string> q; bool eof = false;
static void reader() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (thal::pingLine(line)) continue;
        std::lock_guard<std::mutex> l(m); q.push_back(std::move(line)); line.clear(); cv.notify_one();
    }
    std::lock_guard<std::mutex> l(m); eof = true; cv.notify_one();
}
static bool next(std::string& line) {
    std::unique_lock<std::mutex> l(m);
    cv.wait(l, [] { return !q.empty() || eof; });
    if (q.empty()) return false;
    line = std::move(q.front()); q.pop_front(); return true;
}
}  // namespace rdq

static int run() {
    // task NB-R4b: std::cin is tied to std::cout, so every getline flushed stdout and the command thread waited on the
    // stdio lock whenever the writer was stuck on a full pipe (found by engine_null_test.py's unread-pipe case)
    std::cin.tie(nullptr);
    thal::start();
    // task NB (the user's report of 30 Nov: the test app did not quit): the engine never outlives the app. If the app
    // is gone (it was force quit, or crashed, and our stdin stays open because a child holds it) the engine ends
    // within a quarter of a second; and a shutdown that hangs (a device or a plug-in that does not let go) is cut
    // short after 1.5 s.
#ifdef _WIN32
    alwin::exitWithParent();   // task NB W1b: Windows waits on the parent process itself
#else
    {
        const pid_t parent = getppid();
        std::thread([parent] { for (;;) { std::this_thread::sleep_for(std::chrono::milliseconds(250)); if (getppid() != parent) _exit(0); } }).detach();
    }
#endif
    std::string line;
    std::thread(rdq::reader).detach();   // task OVS: 'ping' answered at once, the rest in order here
    while (rdq::next(line)) {
        if (line.empty()) continue;
        if (!thal::command(line)) break;   // "quit"
    }
    std::thread([] { std::this_thread::sleep_for(std::chrono::milliseconds(1500)); _exit(0); }).detach();   // task NB: a shutdown never hangs
    thal::shutdown();
    return 0;
}

int main(int argc, char** argv) {
    { int code = 0; if (thal::scannerChild(argc, argv, code)) return code; }   // the scanner child (--al-scan-one)
    thal::init(argv[0]);
    if (argc > 1 && std::string(argv[1]) == "selftest") return thal::selftest();
#ifdef AL_WASAPI
    // task NB N3 W2: 'alengine devices' prints what WASAPI sees and ends (the Windows job's look at the runner's devices)
    if (argc > 1 && std::string(argv[1]) == "devices") { printf("%s\n", thal::devicesLine().c_str()); return 0; }
#endif
    return thal::hostMain([] { return run(); });   // task NB, 0.9: on the Mac the main thread runs the plug-ins' windows
}
