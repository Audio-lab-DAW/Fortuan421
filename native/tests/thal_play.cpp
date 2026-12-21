// task NUI1 (C++ stage 1): a song played through libthalamus in-process, the way the native app will use the engine:
// no alengine, no pipe; the typed calls of thalamus.h, the lines collected from the sink.
//
//   thaltest <scene.json> <out.wav> [beats=8] [tail=0.5]
//
// Opens the default output (48 kHz, 128 frames), loads the scene, plays it for a second and a half (the playhead must move
// at the device's pace, meter lines must come), stops, then exports beats + tail seconds through the 'bounce' command line
// into out.wav (tools/native-lab/thal_lib_check.py compares that file with alengine's export of the same scene, byte for
// byte). Prints one JSON line with what it saw; exit code 0 when everything held.
#include "thalamus.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

static std::mutex M; static std::condition_variable CV; static std::vector<std::string> L;
static std::atomic<int> meters{0}, bounceEv{0};

static bool waitFor(const std::string& prefix, std::string& got, double sec) {
    std::unique_lock<std::mutex> l(M);
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds((long long)(sec * 1000));
    for (;;) {
        for (size_t i = 0; i < L.size(); i++) if (L[i].compare(0, prefix.size(), prefix) == 0) { got = L[i]; L.erase(L.begin() + (long)i); return true; }
        if (CV.wait_until(l, until) == std::cv_status::timeout) return false;
    }
}
static std::string jesc(const std::string& s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: thaltest <scene.json> <out.wav> [beats] [tail]\n"); return 2; }
    const std::string scene = argv[1], outp = argv[2];
    const double beats = argc > 3 ? atof(argv[3]) : 8, tail = argc > 4 ? atof(argv[4]) : 0.5;
    thal::setSink([](const std::string& l) {
        if (l.rfind("{\"ev\":\"meters\"", 0) == 0) { meters++; return; }
        if (l.rfind("{\"ev\":\"bounce\"", 0) == 0) { bounceEv++; return; }
        std::lock_guard<std::mutex> g(M); L.push_back(l); CV.notify_all();
    }, [] {});
    thal::init(argv[0]);
    thal::start();
    std::string ready; const bool okReady = waitFor("{\"ev\":\"ready\"", ready, 5);

    bool ok = okReady; std::string why;
    auto need = [&](bool c, const char* w) { if (!c) { ok = false; why += std::string(why.empty() ? "" : "; ") + w; } };
    const std::string op = thal::openOutput("", 48000, 128);
    need(op.compare(0, 9, "\"ok\":true") == 0, "the output opens");
    const std::string ld = thal::loadProject(scene);
    need(ld.compare(0, 9, "\"ok\":true") == 0, "the scene loads");
    need(thal::loop(false), "loop off");
    const std::string pl = thal::play(0);
    need(pl.compare(0, 9, "\"ok\":true") == 0, "play");
    const auto t0 = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    const thal::Position p = thal::position();
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    // the playhead moves at the device's pace (the null device runs on a timer: within 25 %)
    need(p.playing && p.frame > 0 && p.frame > 0.75 * secs * 48000 && p.frame < 1.25 * secs * 48000 + 48000, "the playhead moves at the device's pace");
    need(p.heardFrame >= 0 && p.framesPerBeat > 0, "the heard frame and the beat length are known");
    const int metersSeen = meters.load();
    need(metersSeen >= 20, "meter lines come while playing");
    thal::stop();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    need(!thal::position().playing, "stop");
    const std::string st = thal::status();
    need(st.find("\"costs\":") != std::string::npos, "status answers"); if (getenv("THAL_SHOW")) fprintf(stderr, "%s\n", st.substr(st.size() > 300 ? st.size() - 300 : 0).c_str());

    // the export through a command line, as alengine's caller sends it
    char cmd[4096];
    snprintf(cmd, sizeof cmd, "{\"cmd\":\"bounce\",\"req\":7,\"out\":\"%s\",\"to\":%g,\"tail\":%g}", jesc(outp).c_str(), beats, tail);
    need(thal::command(cmd), "the bounce line is taken");
    std::string ans; const bool bd = waitFor("{\"re\":\"bounce\",\"req\":7", ans, 120);
    need(bd && ans.find("\"ok\":true") != std::string::npos, "the export is written");
    need(!thal::command("{\"cmd\":\"quit\"}"), "quit ends the command loop");
    thal::shutdown();
    printf("{\"ok\":%s,\"why\":\"%s\",\"frame\":%lld,\"seconds\":%.3f,\"meters\":%d,\"bounceEvents\":%d,\"ready\":%s,\"load\":{%s},\"bounce\":%s}\n",
           ok ? "true" : "false", jesc(why).c_str(), p.frame, secs, metersSeen, bounceEv.load(), okReady ? ready.c_str() : "null", ld.c_str(), bd ? ans.c_str() : "null");
    return ok ? 0 : 1;
}
