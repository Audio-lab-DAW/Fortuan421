// A plug-in's window pictured in a process of its own (plug_snap.h); the same on every system.
#include "plug_snap.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>

#include "../../host/plugin_api.h"
#include "plug_ui.h"
#ifdef _WIN32
#include "../../host/proc_win.h"
#include <process.h>
#else
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace al {

bool plugSnapWrite(const std::string& file, int w, int h, const std::vector<unsigned char>& px) {
    if (w < 1 || h < 1 || px.size() != (size_t)w * h * 4) return false;
    std::ofstream f(std::filesystem::u8path(file), std::ios::binary);
    const uint32_t d[2] = {(uint32_t)w, (uint32_t)h};
    f.write("FNPX", 4); f.write((const char*)d, 8); f.write((const char*)px.data(), (std::streamsize)px.size());
    return (bool)f.flush();
}

bool plugSnapOpen(const std::string& key, const std::string& file, std::string& err, const std::function<void(const std::function<void()>&)>& onMain) {
    PlugSnapSpot s;
    bool ok = false;
    onMain([&] { ok = plugUiSnapSpot(key, s, err); });
    if (!ok) return false;
    if (s.window && plugSnapWindow(s, file, err)) return true;
    err.clear();
    onMain([&] { ok = plugUiSnap(key, file, err); });
    return ok;
}

#ifdef __APPLE__
constexpr int kShotX = 0;        // under the desktop picture (plugShotStart)
#else
constexpr int kShotX = -20000;   // off every screen
#endif
bool plugShotChild(int argc, char** argv, int& code) {
    if (argc < 5 || strcmp(argv[1], "--al-shot-one")) return false;
    const int secs = argc > 5 ? atoi(argv[5]) : 25;
#ifdef _WIN32
    alwinproc::quietChild();
#else
    if (nice(10) == -1) {}
    alarm((unsigned)secs);
#endif
    code = 3;
    plugShotStart();
    plugUiAttach();
    setPluginMainPost([](std::function<void()> f) { plugUiPost(std::move(f)); });
    PluginInfo info;
    info.path = argv[2]; info.uid = argv[3]; info.format = formatOf(info.path)->name();
    std::string err;
    std::shared_ptr<PluginInstance> p(formatOf(info.path)->create(info, err).release());
    int w = 0, h = 0;
    if (p && p->prepare(48000, 512, false, err) && plugUiOpen("shot", "Plug-in", p, [] {}, w, h, err, true)) {
        PlugFrame f; f.x = kShotX; f.y = 100; f.w = w > 0 ? w : 600; f.h = h > 0 ? h : 400;
        plugUiFrame("shot", f, w, h, err);
        for (int i = 0; i < 3 && code; ++i) {
            plugShotRun(2.5);   // most draw a moment after they open, some load their pictures first
            if (plugSnapOpen("shot", argv[4], err, [](const std::function<void()>& f) { f(); })) code = 0;
        }
    }
    if (code) {   // why, for the app's list of pictures
        fprintf(stderr, "%s\n", err.c_str());
        std::ofstream(std::filesystem::u8path(std::string(argv[4]) + ".txt"), std::ios::binary) << err;
    }
    fflush(stderr);
    _exit(code);   // without the plug-in's unload code, as the scanner
    return true;
}

bool plugShot(const std::string& self, const std::string& path, const std::string& uid, const std::string& file, int secs, const std::function<bool()>& stopped) {
#ifdef _WIN32
    const auto c = alwinproc::run(self, {"--al-shot-one", path, uid, file, std::to_string(secs)}, secs, false, stopped);
    return c.started && !c.timedOut && !c.crashed && c.exitCode == 0;
#else
    const std::string t = std::to_string(secs);
    const char* av[] = {self.c_str(), "--al-shot-one", path.c_str(), uid.c_str(), file.c_str(), t.c_str(), nullptr};
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    posix_spawnattr_t at;
    posix_spawnattr_init(&at);
#ifdef __APPLE__
    posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT);   // none of the app's files and pipes
#endif
    pid_t pid = 0;
    const int e = posix_spawn(&pid, self.c_str(), &fa, &at, const_cast<char**>(av), environ);
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&at);
    if (e) return false;
    // its own alarm ends it; one that switched the alarm off is ended here
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(secs + 3);
    int st = 0;
    for (pid_t r; (r = waitpid(pid, &st, WNOHANG)) != pid;) {
        if (r < 0) return false;
        if (std::chrono::steady_clock::now() > end || (stopped && stopped())) { kill(pid, SIGKILL); waitpid(pid, &st, 0); return false; }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
#endif
}

#ifndef __APPLE__
bool plugSnapWindow(const PlugSnapSpot&, const std::string&, std::string& err) { err = "only on the Mac"; return false; }
#endif
#if !defined(__APPLE__) && !defined(_WIN32)
bool plugSnapView(void*, int, int, const std::string&, std::string& err) { err = "no plug-in windows here"; return false; }
void plugShotStart() {}
void plugShotRun(double) {}
#endif
}  // namespace al
