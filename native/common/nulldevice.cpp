// The null device (task NB-R2): the same device layer as coreaudio.cpp, for machines without Core Audio (Linux
// CI, a build machine with no sound card). Two pretend outputs that behave like the user's two DACs in the ways
// the engine has to respect:
//   1 "AudioLab null output"   like the iFi Gryphon: 16 kHz to 384 kHz, volume the computer can set, exclusive use
//   2 "AudioLab null output 2" like the Zoom AMS-24: 44.1 to 96 kHz, no volume the computer can set
// A stream runs on its own thread in real time (paced by the clock, at the device's buffer size) and calls the
// engine's render function exactly like the IOProc does. With AL_NULL_RECORD=/path.wav set, what the first stream
// plays is written to that file when it stops (32-bit float, stereo, at the rate it ended with), later streams to
// /path.wav.2.wav and so on.
// nullExternal() changes a device as another program would (rate, volume, unplug, a new uid): the watcher then tells the
// engine on its own thread, like a HAL listener. The engine's "null" command reaches it (Linux builds only).
#ifndef __APPLE__
#include <cmath>
#include "coreaudio.h"
#include "json.h"
#include "nulldevice.h"
#include "wav.h"
#include "../engine/sample_convert.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <process.h>   // task NB W1b: getpid
#else
#include <unistd.h>
#endif

namespace al {

namespace {
struct NullDev {
    uint32_t id; std::string name, uid; std::vector<double> rates; bool volume;
    double rate = 48000; uint32_t buffer = 256; double vol = 0.5; bool mute = false; int hogPid = -1; bool present = true;
    int bits = 32; bool isFloat = true, mixable = true;
};
std::mutex gLock;
std::vector<NullDev>& devs() {
    static std::vector<NullDev> d = {
        { 1, "AudioLab null output", "al-null-1", { 16000, 44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000 }, true },
        { 2, "AudioLab null output 2", "al-null-2", { 44100, 48000, 88200, 96000 }, false },
    };
    return d;
}
NullDev* find(uint32_t id) { for (auto& d : devs()) if (d.id == id && d.present) return &d; return nullptr; }

// the watcher's thread: events are queued and delivered one by one, never on the caller's thread
struct Events {
    std::mutex m; std::condition_variable cv; std::deque<std::pair<std::string, uint32_t>> q; bool run = false; std::thread t;
    Watcher* w = nullptr;
} gEv;
void post(const char* what, uint32_t dev) {
    std::lock_guard<std::mutex> g(gEv.m);
    if (!gEv.run) return;
    gEv.q.emplace_back(what, dev); gEv.cv.notify_one();
}
}  // namespace

static std::atomic<int> gClockJump{0};   // "null" change "clock-jump": frames the pretend device's clock leaves out once
static uint32_t gDefault = 1;   // task NB N0: the system default output, changed by "null" change "default" (as the user in System Settings)
uint32_t defaultOutputDevice() { std::lock_guard<std::mutex> g(gLock); return find(gDefault) ? gDefault : find(1) ? 1 : find(2) ? 2 : 0; }

static int infoChannels() { static const int n = getenv("AL_NULL_OUT_CH") ? std::max(2, atoi(getenv("AL_NULL_OUT_CH"))) : 2; return n; }   // tests: a device with more outputs
// AL_NULL_BLUETOOTH=1: the first output is a Bluetooth speaker: at most 1024 frames, 320 in its call mode (16 kHz), as Ilja's Bose
static bool nullBt(const NullDev& d) { static const bool on = getenv("AL_NULL_BLUETOOTH") != nullptr; return on && d.id == 1; }
static uint32_t nullMax(const NullDev& d) { return !nullBt(d) ? 8192 : d.rate <= 16000 ? 320 : 1024; }
static DeviceInfo infoOf(const NullDev& d) {
    DeviceInfo i; i.id = d.id; i.name = d.name; i.uid = d.uid; i.transport = nullBt(d) ? "Bluetooth" : "virtual"; i.manufacturer = "AudioLab";
    i.outChannels = infoChannels(); i.rate = d.rate; i.rates = d.rates; i.rateSettable = true;
    i.buffer = d.buffer; i.bufferMin = 15; i.bufferMax = nullMax(d); i.bufferSettable = true;
    i.hasVolume = d.volume; i.volumeSettable = d.volume; i.volumeWhere = d.volume ? "main" : ""; i.volume = d.volume ? d.vol : -1; i.hasMute = d.volume;
    i.hogPid = d.hogPid; i.hogSettable = true;
    i.physicalFormat = std::to_string(d.bits) + "-bit " + (d.isFloat ? "float" : "integer") + ", 2 ch, " + jnum(d.rate) + " Hz, " + (d.mixable ? "mixable" : "not mixable");
    i.physicalFormats = (int)d.rates.size() * 2;
    i.isDefaultOutput = find(gDefault) ? d.id == gDefault : (d.id == 1 || !find(1));
    return i;
}
std::vector<DeviceInfo> listDevices() { deviceScans()++; std::lock_guard<std::mutex> g(gLock); std::vector<DeviceInfo> v; for (auto& d : devs()) if (d.present) v.push_back(infoOf(d)); return v; }
DeviceInfo deviceInfo(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); return d ? infoOf(*d) : DeviceInfo(); }
double deviceRate(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); return d ? d->rate : 0; }
uint32_t deviceBuffer(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); return d ? d->buffer : 0; }
int deviceOwner(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); return d ? d->hogPid : -1; }
bool deviceThere(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); return find(dev) != nullptr; }
uint32_t deviceByUid(const std::string& uid) { std::lock_guard<std::mutex> g(gLock); for (auto& d : devs()) if (d.present && d.uid == uid) return d.id; return 0; }

std::string deviceJson(const DeviceInfo& d) {
    std::string s = "{";
    s += "\"id\":" + std::to_string(d.id) + ",\"name\":" + jstr(d.name) + ",\"maker\":" + jstr(d.manufacturer) + ",\"uid\":" + jstr(d.uid) + ",\"transport\":" + jstr(d.transport);
    s += ",\"outChannels\":" + std::to_string(d.outChannels) + ",\"inChannels\":" + std::to_string(d.inChannels);
    s += ",\"defaultOutput\":" + std::string(d.isDefaultOutput ? "true" : "false") + ",\"defaultInput\":false";
    s += ",\"rate\":" + jnum(d.rate) + ",\"rateSettable\":" + (d.rateSettable ? "true" : "false") + ",\"rates\":[";
    for (size_t i = 0; i < d.rates.size(); i++) s += (i ? "," : "") + jnum(d.rates[i]);
    s += "],\"rateRanges\":[],\"buffer\":" + std::to_string(d.buffer) + ",\"bufferMin\":" + std::to_string(d.bufferMin) + ",\"bufferMax\":" + std::to_string(d.bufferMax) + ",\"bufferSettable\":true";
    s += ",\"latencyFrames\":0,\"safetyOffsetFrames\":0,\"streamLatencyFrames\":0";
    s += ",\"hasVolume\":" + std::string(d.hasVolume ? "true" : "false") + ",\"volumeSettable\":" + (d.volumeSettable ? "true" : "false") + ",\"volumeWhere\":" + jstr(d.volumeWhere) + ",\"volume\":" + jnum(d.volume);
    s += ",\"hasMute\":" + std::string(d.hasMute ? "true" : "false") + ",\"hogPid\":" + std::to_string(d.hogPid) + ",\"hogSettable\":true";
    s += ",\"physicalFormat\":" + jstr(d.physicalFormat) + ",\"physicalFormats\":" + std::to_string(d.physicalFormats) + ",\"null\":true}";
    return s;
}
std::string devicesJson(const std::vector<DeviceInfo>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? ",\n  " : "\n  ") + deviceJson(v[i]);
    return s + "\n]";
}

bool setDeviceRate(uint32_t dev, double rate, double& now, std::string& err) {
    bool changed = false, ok = false;
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
      for (double r : d->rates) if (r == rate) ok = true;
      if (ok && d->rate != rate) { d->rate = rate; changed = true; }
      now = d->rate; if (!ok) err = "the device does not offer " + jnum(rate) + " Hz"; }
    if (changed) post("rate", dev);
    return ok;
}
bool setDeviceBuffer(uint32_t dev, uint32_t frames, uint32_t& now, std::string& err) {
    bool changed = false;
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
      if (frames < 15 || frames > nullMax(*d)) { now = d->buffer; err = "15 to " + std::to_string(nullMax(*d)) + " frames"; return false; }
      changed = d->buffer != frames; d->buffer = frames; now = frames; }
    if (changed) post("buffer", dev);
    return true;
}
bool setHog(uint32_t dev, bool take, int& ownerPid, std::string& err) {
    std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
    int me = (int)getpid();
    if (take) { if (d->hogPid != -1 && d->hogPid != me) { ownerPid = d->hogPid; return false; } d->hogPid = me; }
    else if (d->hogPid == me) d->hogPid = -1;
    ownerPid = d->hogPid; return true;
}
std::vector<PhysFormat> listPhysicalFormats(uint32_t dev) {
    std::lock_guard<std::mutex> g(gLock); std::vector<PhysFormat> v; NullDev* d = find(dev); if (!d) return v;
    // task NB-N1c: like the Gryphon, integer formats the system mixes (16 and 24 bits) as well as ones it does not
    for (double r : d->rates) { v.push_back({ r, 32, 2, true, true }); v.push_back({ r, 24, 2, false, false }); v.push_back({ r, 16, 2, false, false });
                                v.push_back({ r, 24, 2, false, true }); v.push_back({ r, 16, 2, false, true }); }
    return v;
}
bool setPhysicalFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
    if (bits != 32 && bits != 24 && bits != 16) { err = "32-bit float, 24-bit or 16-bit integer"; now = infoOf(*d).physicalFormat; return false; }
    d->bits = bits; d->isFloat = bits == 32; d->mixable = mixable; d->rate = rate > 0 ? rate : d->rate; now = infoOf(*d).physicalFormat; return true;
}
int deepestIntegerBits(uint32_t dev, double rate, bool mixable) {
    int best = 0;
    for (auto& f : listPhysicalFormats(dev)) if (!f.isFloat && f.mixable == mixable && f.rate == rate && f.bits > best) best = f.bits;
    return best;
}
bool setIntegerFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    if (bits != 24 && bits != 16) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); err = "the device does not offer " + std::to_string(bits) + "-bit integer at this rate"; if (d) now = infoOf(*d).physicalFormat; return false; }
    bool ok; { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
      bool rateOk = false; for (double r : d->rates) if (r == rate) rateOk = true;
      if (!rateOk) { err = "the device does not offer " + jnum(rate) + " Hz"; now = infoOf(*d).physicalFormat; return false; }
      if (d->bits == bits && !d->isFloat && d->mixable == mixable && d->rate == rate) { now = infoOf(*d).physicalFormat; return true; }   // task VKS: as coreaudio.cpp, never set again
      ok = true; d->bits = bits; d->isFloat = false; d->mixable = mixable; d->rate = rate; now = infoOf(*d).physicalFormat; }
    post("format", dev);   // as the HAL tells a listener: the stream starts again in the new layout
    return ok;
}
bool getVolume(uint32_t dev, double& v) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d || !d->volume) return false; v = d->vol; return true; }
bool setVolume(uint32_t dev, double v, std::string& err) {
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) { err = "no such device"; return false; }
      if (!d->volume) { err = "this device has no volume the computer can set"; return false; }
      d->vol = v < 0 ? 0 : v > 1 ? 1 : v; }
    post("volume", dev); return true;
}
bool getMute(uint32_t dev, bool& m) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d || !d->volume) return false; m = d->mute; return true; }
bool setMute(uint32_t dev, bool m) { { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d || !d->volume) return false; d->mute = m; } post("mute", dev); return true; }
// an integer format the system does not mix is handed to the program as it is (as Core Audio does); otherwise float
static bool nullInt(const NullDev& d) { return !d.isFloat && !d.mixable; }
std::string virtualFormatText(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d) return ""; return (nullInt(*d) ? std::to_string(d->bits) + "-bit integer" : std::string("32-bit float")) + ", 2 ch, " + jnum(d->rate) + " Hz (null device)"; }
bool recordInput(uint32_t, double, std::vector<float>&, double&, std::string& err) { err = "the null device has no inputs"; return false; }

void Watcher::start(WatchFn f, void* u) {
    fn = f; user = u; system = true;
    std::lock_guard<std::mutex> g(gEv.m);
    if (gEv.run) return;
    gEv.run = true; gEv.w = this;
    gEv.t = std::thread([] {
        std::unique_lock<std::mutex> lk(gEv.m);
        while (gEv.run) {
            gEv.cv.wait(lk, [] { return !gEv.run || !gEv.q.empty(); });
            while (!gEv.q.empty()) {
                auto e = gEv.q.front(); gEv.q.pop_front();
                Watcher* w = gEv.w; uint32_t wd = w ? w->dev : 0; lk.unlock();   // dev read under the lock (watchDevice writes it)
                if (w && w->fn && (e.second == 0 || e.second == wd || e.first == "devices" || e.first == "default-output")) w->fn(w->user, e.first.c_str(), e.second);
                lk.lock();
            }
        }
    });
}
void Watcher::watchDevice(uint32_t d) { std::lock_guard<std::mutex> g(gEv.m); dev = d; }
void Watcher::stop() {
    { std::lock_guard<std::mutex> g(gEv.m); if (!gEv.run) return; gEv.run = false; gEv.cv.notify_all(); }
    if (gEv.t.joinable()) gEv.t.join();
    gEv.q.clear(); gEv.w = nullptr;
}

// ---- the stream: a thread in real time ----------------------------------------------------------------
namespace {
struct StreamRun { std::thread t; std::atomic<bool> run{false}; Wav rec; bool recording = false; std::string recPath; };
std::mutex gStreamLock;
std::vector<std::pair<OutputStream*, std::unique_ptr<StreamRun>>> gStreams;
StreamRun* runOf(OutputStream* s) { for (auto& p : gStreams) if (p.first == s) return p.second.get(); return nullptr; }
}  // namespace

// task NB, recording (alengine 0.12): the null device's input is a loop-back cable from its own output. What the output
// renders reaches the input after exactly (the output's latencyFrames: its buffer) + (the input's latencyFrames: one
// buffer) frames, the round trip a real interface has, so the engine's placement of a take can be checked to the frame.
namespace {
struct NullTap { std::mutex m; InputStream* in = nullptr; std::vector<float> dl[2]; size_t w = 0; } gTap;
}
int micAccess(bool) { return 1; }
uint32_t defaultInputDevice() { return defaultOutputDevice(); }
bool InputStream::start(uint32_t device, InputFn f, void* u, std::string& err) {
    stop();
    if (device == kComputerAudioDevice) device = defaultOutputDevice();   // task NGP8: the computer's sound = what the output plays
    uint32_t buf = 256; double r = 48000;
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(device); if (!d) { err = "no such device"; return false; } buf = d->buffer; r = d->rate; }
    // task CXR (alengine 1.57): AL_NULL_INPUT_RATE=<Hz> makes the input run at another rate than the output (with
    // AL_NULL_INPUT_TONE: the tone at that rate, about frames * inRate / outRate per call), as a USB microphone beside a
    // Bluetooth speaker does
    if (getenv("AL_NULL_INPUT_RATE") && atof(getenv("AL_NULL_INPUT_RATE")) > 0) r = atof(getenv("AL_NULL_INPUT_RATE"));
    dev = device; fn = f; user = u; channels = 2; rate = r; latencyFrames = buf;
    if (getenv("AL_NULL_INPUT_CHANNELS") && atoi(getenv("AL_NULL_INPUT_CHANNELS")) == 1) channels = 1;   // a one-channel microphone
    const size_t cap = 16384; scratch.assign(cap * 2, 0.f); ptrs = { scratch.data(), scratch.data() + cap };
    std::lock_guard<std::mutex> g(gTap.m);
    const size_t D = (size_t)buf /* the output's latencyFrames (its buffer) */ + latencyFrames
        + (getenv("AL_NULL_EXTRA_DELAY") ? (size_t)std::max(0, atoi(getenv("AL_NULL_EXTRA_DELAY"))) : 0);   // tests: a delay the device does not report
    gTap.dl[0].assign(D, 0.f); gTap.dl[1].assign(D, 0.f); gTap.w = 0; gTap.in = this;
    running = true;
    return true;
}
void InputStream::stop() {
    std::lock_guard<std::mutex> g(gTap.m);
    if (gTap.in == this) gTap.in = nullptr;
    running = false;
}
static void nullLoop(uint32_t dev, const float* L, const float* R, uint32_t n) {
    std::lock_guard<std::mutex> g(gTap.m);
    InputStream* s = gTap.in;
    if (!s || s->dev != dev || !s->fn || gTap.dl[0].empty() || n > s->scratch.size() / 2) return;
    const size_t D = gTap.dl[0].size(), cap = s->scratch.size() / 2; float* o0 = s->scratch.data(); float* o1 = o0 + cap;
    for (uint32_t i = 0; i < n; i++) { size_t w = gTap.w; o0[i] = gTap.dl[0][w]; o1[i] = gTap.dl[1][w]; gTap.dl[0][w] = L[i]; gTap.dl[1][w] = R[i]; gTap.w = (w + 1) % D; }
    // task NB, alengine 0.17 (input monitoring tests): AL_NULL_INPUT_TONE=<Hz> makes the input a sine at -12 dBFS on the
    // first channel (the second silent), so monitoring can be heard without a feedback loop
    const double toneHz = getenv("AL_NULL_INPUT_TONE") ? atof(getenv("AL_NULL_INPUT_TONE")) : 0.0; static double ph = 0;
    if (toneHz > 0) for (uint32_t i = 0; i < n; i++) { o0[i] = (float)(0.25 * std::sin(ph * 6.283185307179586)); o1[i] = 0.f; ph += toneHz / s->rate; if (ph >= 1) ph -= 1; }
    // task NP 13b (alengine 0.61, the Mouth Kit's checks): AL_NULL_INPUT_HITS=<ms> makes the input a mouth-sound pattern on the
    // first channel: every <ms> a hit, in turn a low "boom" (a kick), a short "ts" (a closed hat) and a long "tsss" (an open hat)
    const double hitMs = getenv("AL_NULL_INPUT_HITS") ? atof(getenv("AL_NULL_INPUT_HITS")) : 0.0; static uint64_t hf = 0; static uint32_t hs = 12345; static double z1 = 0, h1 = 0;
    if (hitMs > 0) for (uint32_t i = 0; i < n; i++, hf++) {
        const uint64_t per = (uint64_t)(s->rate * hitMs / 1000); const uint64_t k = hf / per, f = hf % per; const double t = f / (double)s->rate;
        hs = hs * 1103515245u + 12345u; const double z = ((hs >> 9) & 0xffff) / 32768.0 - 1;
        const double d1 = z - z1, d2 = d1 - h1; z1 = z; h1 = d1;   // a "ts" is bright: noise without its lows
        double y = 0; const int c = (int)(k % 3);
        if (c == 0) y = .5 * std::sin(6.283185307179586 * 70 * t * (1 + 1.2 * std::exp(-t / .008))) * std::exp(-t / .06);
        else y = .15 * d2 * std::exp(-t / (c == 1 ? .016 : .25)) * (t < .4 ? 1 : 0);
        o0[i] = (float)y; o1[i] = 0.f;
    }
    if (getenv("AL_NULL_INPUT_RATE") && toneHz > 0) {   // task CXR: the tone at the input's own rate, its own frame count
        double outRate = 48000; { std::lock_guard<std::mutex> g2(gLock); NullDev* d = find(dev); if (d) outRate = d->rate; }
        static double acc = 0; acc += n * s->rate / outRate; uint32_t m = (uint32_t)acc; acc -= m; static double ph2 = 0;
        if (m > cap) m = (uint32_t)cap;
        for (uint32_t i = 0; i < m; i++) { o0[i] = (float)(0.25 * std::sin(ph2 * 6.283185307179586)); o1[i] = 0.f; ph2 += toneHz / s->rate; if (ph2 >= 1) ph2 -= 1; }
        n = m;
    }
    s->fn(s->user, s->ptrs.data(), s->channels, (int)n);
    s->callbacks++; s->framesTotal += n;
}

bool OutputStream::start(uint32_t device, RenderFn f, void* u, std::string& err) {
    stop();
    { std::lock_guard<std::mutex> g(gLock); if (!find(device)) { err = "no such device"; return false; } }
    dev = device; fn = f; user = u; nextSample = -1;
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(device); bool in = d && nullInt(*d);
      vFloat = !in; vBits = in ? d->bits : 32; vBytes = in ? (d->bits == 16 ? 2 : 4) : 4; vAlignedHigh = true; vBigEndian = false; }
    formatText = virtualFormatText(device);
    std::lock_guard<std::mutex> g(gStreamLock);
    StreamRun* r = runOf(this); if (!r) { gStreams.emplace_back(this, std::unique_ptr<StreamRun>(new StreamRun())); r = gStreams.back().second.get(); }
    const char* rp = getenv("AL_NULL_RECORD");
    r->recording = rp && *rp; r->recPath = rp ? rp : ""; r->rec = Wav(); r->rec.ch = 2;
    r->run = true; running = true;
    OutputStream* self = this;
    r->t = std::thread([self, r] {
        using clk = std::chrono::steady_clock;
        auto next = clk::now(); double at = 0; std::vector<float> L(8192), R(8192); float* out[2] = { L.data(), R.data() };
        while (r->run.load()) {
            double rate; uint32_t n; bool here;
            { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(self->dev); here = d != nullptr; rate = d ? d->rate : 48000; n = d ? d->buffer : 256; }
            if (!here) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); continue; }   // unplugged: the device's thread stops calling
            at += gClockJump.exchange(0); self->clock(at, n); at += n;
            auto t0 = clk::now();
            self->fn(self->user, out, 2, (int)n);
            uint64_t ns = (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(clk::now() - t0).count();
            self->callbacks++; self->framesTotal += n; self->sumNs += ns;
            if (ns > self->worstNs.load()) self->worstNs = ns;
            if (n < self->minFrames.load()) self->minFrames = n;
            if (n > self->maxFrames.load()) self->maxFrames = n;
            if (!self->vFloat) {   // task NB-R4: an integer format: the bytes are written as for the DAC, the recording is what they decode to
                SampleFormat sf; sf.isFloat = false; sf.bits = self->vBits; sf.bytes = self->vBytes; sf.alignedHigh = true;
                Dither dth; dth.s = self->ditherState; std::vector<uint8_t> by((size_t)n * sf.bytes * 2);
                for (int c = 0; c < 2; c++) writeChannel(out[c], (int)n, by.data() + c * sf.bytes, sf.bytes * 2, sf, (sf.bits <= 16 && self->dither16) ? &dth : nullptr);
                self->ditherState = dth.s;
                double sc = (double)((int64_t)1 << (sf.bits - 1));
                for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) {
                    uint32_t u = 0; const uint8_t* p = by.data() + ((size_t)i * 2 + c) * sf.bytes; for (int b = 0; b < sf.bytes; b++) u |= (uint32_t)p[b] << (8 * b);
                    int32_t s = (int32_t)u >> (sf.bytes * 8 - sf.bits);   // aligned high: the sign comes down with the value
                    out[c][i] = (float)((double)s / sc);
                }
            }
            if (outFirst(infoChannels())) { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); }   // the cable (and the recording) is on 1 and 2
            nullLoop(self->dev, L.data(), R.data(), n);   // task NB, recording: the loop-back input
            if (r->recording) { r->rec.sr = (int)rate; for (uint32_t i = 0; i < n; i++) { r->rec.data.push_back(L[i]); r->rec.data.push_back(R[i]); } }
            next += std::chrono::nanoseconds((int64_t)(1e9 * n / rate));
            auto now = clk::now();
            if (next < now - std::chrono::milliseconds(50)) { self->overloads++; next = now; }   // fell far behind: count it, as the HAL does
            std::this_thread::sleep_until(next);
        }
    });
    return true;
}
void OutputStream::stop() {
    StreamRun* r;
    { std::lock_guard<std::mutex> g(gStreamLock); r = runOf(this); }
    if (!r || !r->run.load()) { running = false; return; }
    r->run = false;
    if (r->t.joinable()) r->t.join();
    if (r->recording && !r->rec.data.empty()) {   // the first stream writes the path itself, later ones path.2.wav, path.3.wav ...
        static int n = 0; n++;
        wavWrite(n == 1 ? r->recPath : r->recPath + "." + std::to_string(n) + ".wav", r->rec);
    }
    r->rec.data.clear();
    running = false;
}

// ---- changes from outside (the engine's "null" command, tests) -----------------------------------------
std::string nullExternal(const std::string& what, double value, uint32_t dev) {
    std::string ev;
    { std::lock_guard<std::mutex> g(gLock);
      NullDev* d = nullptr; for (auto& x : devs()) if (x.id == dev) d = &x;
      if (!d) return "no such device";
      if (what == "rate") { bool ok = false; for (double r : d->rates) if (r == value) ok = true; if (!ok) return "the device does not offer that rate"; if (d->rate == value) return ""; d->rate = value; d->buffer = std::min(d->buffer, nullMax(*d)); ev = "rate"; }
      else if (what == "volume") { if (!d->volume) return "this device has no volume"; d->vol = value; ev = "volume"; }
      else if (what == "unplug") { d->present = false; if (d->hogPid != -1) d->hogPid = -1; ev = "devices"; }
      else if (what == "plug") { d->present = true; ev = "devices"; }
      else if (what == "default") { gDefault = d->id; ev = "default-output"; }   // task NB N0
      else if (what == "reuid") { d->uid = "al-null-" + std::to_string(d->id) + "-port" + std::to_string((int)value); ev = "devices"; }   // task NB 1.03: plugged into another port, a new uid
      else if (what == "hog") { d->hogPid = (int)value; ev = "exclusive"; }
      // task VKS: the system's repeats with nothing changed (one per channel element on a volume step; rate, buffer and
      // format again when another program, such as the volume key's feedback click, starts its own sound on the device)
      else if (what == "clock-jump") { gClockJump = (int)value; return ""; }   // the device's clock starts over or leaves time out
      else if (what == "overload") { std::lock_guard<std::mutex> sg(gStreamLock); for (auto& x : gStreams) if (x.first->dev == dev) x.first->overloads += (uint64_t)value; return ""; }   // the card dropped out that many times
      else if (what == "repeat-volume") ev = "volume";
      else if (what == "repeat-rate") ev = "rate";
      else if (what == "repeat-buffer") ev = "buffer";
      else if (what == "repeat-format") ev = "format";
      // task NB-R4: another program changes the device's format (32 float and mixable, or 24 or 16 integer and not mixable)
      else if (what == "format") { int b = (int)value; if (b != 32 && b != 24 && b != 16) return "32, 24 or 16"; d->bits = b; d->isFloat = b == 32; d->mixable = b == 32; ev = "format"; }
      else return "unknown change"; }
    post(ev.c_str(), dev);
    return "";
}


// ---- task NB: the playback thread's workgroup, pretended (any present device; cancelled when it is unplugged) ----------
bool joinDeviceWorkgroup(uint32_t dev, double, WorkgroupJoin& j, std::string& why) {
    if (j.joined) leaveDeviceWorkgroup(j);
    j.realtime = false;
    { std::lock_guard<std::mutex> g(gLock); NullDev* d = find(dev); if (!d || !d->present) { why = "no device"; return false; } }
    j.dev = dev; j.joined = true; why.clear(); return true;
}
void leaveDeviceWorkgroup(WorkgroupJoin& j) { j.joined = false; j.wg = nullptr; }
bool workgroupCancelled(const WorkgroupJoin& j) {
    if (!j.joined) return false;
    std::lock_guard<std::mutex> g(gLock); NullDev* d = find(j.dev); return !d || !d->present;
}

}  // namespace al
#endif
