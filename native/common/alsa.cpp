// ALSA (Linux): the same device layer as coreaudio.cpp, for the app on Linux. Built only into the library the window app
// links (AL_ALSA); the checks keep the null device (nulldevice.cpp), which is what a build machine without a sound card has.
//   devices   first "default": what the computer plays through (PipeWire, PulseAudio or ALSA's own mixer), shared with the
//             other programs. Then every card and each of its PCM devices by itself ("hw:"): nothing in between, only this
//             program. A device has outputs and inputs in one, as on the Mac. uid = the ALSA name, the same after a restart
//   rate      any rate for "default" (the sound server converts); a card's own rates for a card
//   buffer    one period; the stream asks for it at its start, so a change is heard after the stream starts again
//   stream    a thread each, real time through the system's own service (rtkit, or the portal inside a Flatpak) when the
//             user may not ask for it directly
//   watcher   inotify on /dev/snd (cards come and go) and the mixer's own events (volume, mute). Nothing asks around.
// What a card can do is asked once and kept until the cards change: asking opens it, which another program would notice.
#if defined(__linux__) && defined(AL_ALSA)
#include <alsa/asoundlib.h>
#include <dlfcn.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "coreaudio.h"
#include "json.h"
#include "nulldevice.h"
#include "../engine/sample_convert.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstring>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace al {

namespace {
const double kRates[] = {44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000};
struct Fmt { snd_pcm_format_t f; bool isFloat; int bits, bytes; bool high; };   // high: the bits sit at the top of the container
const Fmt kFmts[] = {{SND_PCM_FORMAT_S32_LE, false, 32, 4, true}, {SND_PCM_FORMAT_FLOAT_LE, true, 32, 4, true}, {SND_PCM_FORMAT_S24_LE, false, 24, 4, false},
                     {SND_PCM_FORMAT_S24_3LE, false, 24, 3, true}, {SND_PCM_FORMAT_S16_LE, false, 16, 2, true}};
const uint32_t kUsualBuffer = 512;
const int kMostChannels = 64;

struct Dev {   // what is known of one device
    std::string uid, name, maker;
    int card = -1;                 // -1: "default"
    bool there = false, known = false;
    int outCh = 0, inCh = 0;
    int plays = -1;                // "default": the card its output goes to, -1 = a sound server has it
    std::vector<double> rates;     // of the output, or of the input when it has no output
    std::vector<int> fmts;         // indexes into kFmts, what the output takes
    uint32_t bufMin = 32, bufMax = 8192;
    // chosen here, used at the next start
    double rate = 0; uint32_t buffer = kUsualBuffer; int bits = 0; bool hog = false;
    bool shared() const { return card < 0; }
};
std::mutex gLock;
std::vector<Dev> gDevs;   // index + 1 = the engine's number; never taken away, so a number stays what it was
bool gScanned = false;
std::atomic<bool> gMoved{false};  // "default" is there again, or goes to another card now: what plays through it has to be opened again
std::atomic<int> gAgain{0};       // the system's sound broke off (its server starts again): looks that are left, one a second
std::atomic<uint32_t> gGone{0};   // counts what went away (workgroupCancelled looks at it without a system call)

void sayNothing(const char*, int, const char*, int, const char*, ...) {}
void quiet() {   // ALSA writes every failed look to stderr
    static std::once_flag o;
    std::call_once(o, [] { snd_lib_error_set_handler(sayNothing); });
}
std::string why(int e) {
    if (e == -EBUSY) return "another program is using this sound card. Close it, or choose the system's sound output";
    if (e == -EACCES || e == -EPERM) return "this user may not use the sound card";
    if (e == -ENOENT || e == -ENODEV) return "the sound card is not there";
    return snd_strerror(e);
}

struct Params { snd_pcm_hw_params_t* p = nullptr; Params() { snd_pcm_hw_params_malloc(&p); } ~Params() { snd_pcm_hw_params_free(p); } Params(const Params&) = delete; };

// asks a device what it can do. False = it could not be opened now; held = because somebody (also this app) has it, or the
// rights on its file are being set
bool look(Dev& d, snd_pcm_stream_t dir, bool& held) {
    snd_pcm_t* h = nullptr;
    int e = snd_pcm_open(&h, d.uid.c_str(), dir, SND_PCM_NONBLOCK);
    if (e == -EBUSY || e == -EAGAIN || e == -EACCES || e == -EPERM) held = true;
    if (e < 0) return e == -ENOENT || e == -ENODEV || e == -ENXIO;   // it has no such side
    Params p; int& ch = dir == SND_PCM_STREAM_PLAYBACK ? d.outCh : d.inCh;
    if (snd_pcm_hw_params_any(h, p.p) >= 0) {
        unsigned lo = 0, hi = 0; snd_pcm_hw_params_get_channels_min(p.p, &lo); snd_pcm_hw_params_get_channels_max(p.p, &hi);
        ch = d.shared() ? 2 : (int)std::min<unsigned>(hi, kMostChannels);
        if (d.rates.empty()) {
            for (double r : kRates) if (d.shared() ? r <= 192000 : snd_pcm_hw_params_test_rate(h, p.p, (unsigned)r, 0) == 0) d.rates.push_back(r);
            snd_pcm_uframes_t a = 0, b = 0; int s = 0;
            snd_pcm_hw_params_get_period_size_min(p.p, &a, &s); snd_pcm_hw_params_get_buffer_size_max(p.p, &b);
            d.bufMin = (uint32_t)std::clamp<snd_pcm_uframes_t>(a, d.shared() ? 64 : 16, 1024); d.bufMax = (uint32_t)std::clamp<snd_pcm_uframes_t>(b / 2, d.bufMin, 8192);
        }
        if (dir == SND_PCM_STREAM_PLAYBACK)
            for (int i = 0; i < (int)(sizeof kFmts / sizeof *kFmts); i++) if (snd_pcm_hw_params_test_format(h, p.p, kFmts[i].f) == 0) d.fmts.push_back(i);
    }
    if (d.shared() && dir == SND_PCM_STREAM_PLAYBACK) {
        snd_pcm_info_t* i = nullptr; snd_pcm_info_malloc(&i);
        d.plays = i && snd_pcm_info(h, i) >= 0 ? snd_pcm_info_get_card(i) : -1;
        snd_pcm_info_free(i);
    }
    snd_pcm_close(h);
    return true;
}
void learn(Dev& d, bool out, bool in) {
    const Dev was = d;
    d.outCh = d.inCh = 0; d.rates.clear(); d.fmts.clear();
    bool ok = true, held = false;
    if (out) ok = look(d, SND_PCM_STREAM_PLAYBACK, held) && ok;
    if (in) ok = look(d, SND_PCM_STREAM_CAPTURE, held) && ok;
    if (held && was.there && was.known) { d = was; return; }   // "default" can be one card, opened directly: while it plays it is still there
    d.known = (ok || (d.shared() && (d.outCh || !held))) && !d.rates.empty();   // "default" is whatever its settings say: an output alone is enough
    if (!d.known) {   // in use by somebody: it is shown, with what every card can do, and asked again next time
        if (out && !d.outCh) d.outCh = 2;
        if (in && !d.inCh) d.inCh = 2;
        if (d.rates.empty()) d.rates = {44100, 48000};
    }
    if (std::find(d.rates.begin(), d.rates.end(), d.rate) == d.rates.end())
        d.rate = std::find(d.rates.begin(), d.rates.end(), 48000.0) != d.rates.end() ? 48000 : d.rates.front();
    d.buffer = std::clamp(d.buffer, d.bufMin, d.bufMax);
}
Dev& devOf(const std::string& uid) {
    for (auto& d : gDevs) if (d.uid == uid) return d;
    gDevs.emplace_back(); gDevs.back().uid = uid; return gDevs.back();
}
// under gLock. Goes through the cards again only when told so, or while something is not known yet
void scan(bool again) {
    quiet();
    if (gScanned && !again && std::all_of(gDevs.begin(), gDevs.end(), [](const Dev& d) { return !d.there || d.known; })) return;
    std::vector<std::string> seen;
    gDevs.reserve(256);   // devOf() hands out references
    snd_config_update();
    {
        Dev& d = devOf("default"); d.name = "System sound"; d.card = -1;
        const bool there = d.there; const int plays = d.plays;
        if (!d.known || again) learn(d, true, true);
        d.there = d.known && (d.outCh || d.inCh);   // no sound server and no card: there is none
        if (gScanned && d.there && d.outCh && (!there || (plays >= 0 && d.plays >= 0 && plays != d.plays))) gMoved = true;
        seen.push_back(d.uid);
    }
    snd_ctl_card_info_t* ci; snd_ctl_card_info_malloc(&ci);
    snd_pcm_info_t* pi; snd_pcm_info_malloc(&pi);
    for (int card = -1; snd_card_next(&card) >= 0 && card >= 0;) {
        snd_ctl_t* c = nullptr;
        if (snd_ctl_open(&c, ("hw:" + std::to_string(card)).c_str(), SND_CTL_NONBLOCK) < 0) continue;
        if (snd_ctl_card_info(c, ci) >= 0) {
            const std::string id = snd_ctl_card_info_get_id(ci), cname = snd_ctl_card_info_get_name(ci), driver = snd_ctl_card_info_get_driver(ci);
            for (int dev = -1; snd_ctl_pcm_next_device(c, &dev) >= 0 && dev >= 0;) {
                bool side[2] = {}; std::string pname;
                for (int s = 0; s < 2; s++) {
                    snd_pcm_info_set_device(pi, (unsigned)dev); snd_pcm_info_set_subdevice(pi, 0);
                    snd_pcm_info_set_stream(pi, s ? SND_PCM_STREAM_CAPTURE : SND_PCM_STREAM_PLAYBACK);
                    if (snd_ctl_pcm_info(c, pi) < 0) continue;
                    side[s] = true; if (pname.empty()) pname = snd_pcm_info_get_name(pi);
                }
                if (!side[0] && !side[1]) continue;
                Dev& d = devOf("hw:CARD=" + id + ",DEV=" + std::to_string(dev));
                d.card = card; d.maker = driver;
                d.name = pname.empty() || pname == cname || pname == "USB Audio" ? cname : cname + ", " + pname;
                if (!d.known || !d.there) learn(d, side[0], side[1]);
                d.there = true; seen.push_back(d.uid);
            }
        }
        snd_ctl_close(c);
    }
    snd_pcm_info_free(pi); snd_ctl_card_info_free(ci);
    for (auto& d : gDevs) if (std::find(seen.begin(), seen.end(), d.uid) == seen.end() && d.there) { d.there = d.known = false; gGone++; }
    gScanned = true;
}
Dev* find(uint32_t id) { return id && id <= gDevs.size() && gDevs[id - 1].there ? &gDevs[id - 1] : nullptr; }

const Fmt& fmtOf(const Dev& d) {   // what the output is opened with: the depth asked for, else the server's float or the card's deepest
    for (int i : d.fmts) if (d.bits && kFmts[i].bits == d.bits && !kFmts[i].isFloat) return kFmts[i];
    if (d.shared()) return kFmts[1];
    return d.fmts.empty() ? kFmts[0] : kFmts[d.fmts.front()];
}
std::string fmtText(const Fmt& f, int ch, double rate, bool shared) {
    return (f.isFloat ? std::string("32-bit float") : std::to_string(f.bits) + "-bit integer") + ", " + std::to_string(ch) + " ch, " + jnum(rate) + " Hz, " + (shared ? "shared (the system mixes)" : "straight to the card");
}

// ---- volume: the mixer element that stands for the whole output
struct Mix {
    snd_mixer_t* m = nullptr; snd_mixer_elem_t* e = nullptr;
    ~Mix() { if (m) snd_mixer_close(m); }
    Mix() {}
    Mix(const Mix&) = delete;
    bool open(int card) {
        quiet();
        const std::string n = card < 0 ? "default" : "hw:" + std::to_string(card);
        if (snd_mixer_open(&m, 0) < 0) { m = nullptr; return false; }
        if (snd_mixer_attach(m, n.c_str()) < 0 || snd_mixer_selem_register(m, nullptr, nullptr) < 0 || snd_mixer_load(m) < 0) return false;
        for (const char* want : {"Master", "PCM", "Digital", "Speaker", "Headphone", ""})
            for (snd_mixer_elem_t* x = snd_mixer_first_elem(m); x; x = snd_mixer_elem_next(x))
                if (snd_mixer_selem_is_active(x) && snd_mixer_selem_has_playback_volume(x) && (!*want || !strcmp(snd_mixer_selem_get_name(x), want))) { e = x; return true; }
        return false;
    }
    // as alsamixer shows it: near to how loud it is heard, not the card's raw steps
    bool dB(long& lo, long& hi) const { return snd_mixer_selem_get_playback_dB_range(e, &lo, &hi) >= 0 && hi > lo && hi - lo > 2400; }
    double get() const {
        long lo = 0, hi = 0, v = 0;
        if (dB(lo, hi) && snd_mixer_selem_get_playback_dB(e, SND_MIXER_SCHN_FRONT_LEFT, &v) >= 0) {
            const double bot = lo == SND_CTL_TLV_DB_GAIN_MUTE ? 0 : std::pow(10, (lo - hi) / 6000.0);
            return std::clamp((std::pow(10, (v - hi) / 6000.0) - bot) / (1 - bot), 0.0, 1.0);
        }
        if (snd_mixer_selem_get_playback_volume_range(e, &lo, &hi) < 0 || hi <= lo || snd_mixer_selem_get_playback_volume(e, SND_MIXER_SCHN_FRONT_LEFT, &v) < 0) return -1;
        return (double)(v - lo) / (double)(hi - lo);
    }
    bool set(double x) const {
        long lo = 0, hi = 0;
        x = std::clamp(x, 0.0, 1.0);
        if (dB(lo, hi)) {
            const double bot = lo == SND_CTL_TLV_DB_GAIN_MUTE ? 0 : std::pow(10, (lo - hi) / 6000.0), y = x * (1 - bot) + bot;
            return snd_mixer_selem_set_playback_dB_all(e, y <= 1e-6 ? lo : (long)std::lround(6000 * std::log10(y)) + hi, 0) >= 0;
        }
        return snd_mixer_selem_get_playback_volume_range(e, &lo, &hi) >= 0 && snd_mixer_selem_set_playback_volume_all(e, lo + std::lround(x * (hi - lo))) >= 0;
    }
    bool hasMute() const { return snd_mixer_selem_has_playback_switch(e); }
    bool muted() const { int on = 1; snd_mixer_selem_get_playback_switch(e, SND_MIXER_SCHN_FRONT_LEFT, &on); return !on; }
};
bool cardOf(uint32_t dev, int& card) { std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); if (!d || !d->outCh) return false; card = d->card; return true; }

DeviceInfo infoOf(const Dev& d, uint32_t id) {
    DeviceInfo i; i.id = id; i.name = d.name; i.uid = d.uid; i.manufacturer = d.maker; i.transport = d.shared() ? "ALSA shared" : "ALSA card";
    i.outChannels = d.outCh; i.inChannels = d.inCh; i.rate = d.rate; i.rates = d.rates; i.rateSettable = d.rates.size() > 1;
    i.buffer = d.buffer; i.bufferMin = d.bufMin; i.bufferMax = d.bufMax; i.bufferSettable = true;
    i.streamLatency = d.shared() ? 2 * d.buffer : d.buffer;   // the stream keeps that many periods beyond the one being played
    i.hogPid = d.hog ? (int)getpid() : -1; i.hogSettable = !d.shared();
    i.physicalFormat = fmtText(fmtOf(d), std::max(1, d.outCh ? d.outCh : d.inCh), d.rate, d.shared()); i.physicalFormats = (int)(d.rates.size() * std::max<size_t>(1, d.fmts.size()));
    i.isDefaultOutput = d.shared() && d.outCh; i.isDefaultInput = d.shared() && d.inCh;
    return i;
}
void addVolume(DeviceInfo& i, int card) {
    if (!i.outChannels) return;
    Mix m; if (!m.open(card)) return;
    i.volume = m.get(); i.hasVolume = i.volumeSettable = i.volume >= 0; i.volumeWhere = i.hasVolume ? "main" : ""; i.hasMute = m.hasMute();
}
}  // namespace

std::vector<DeviceInfo> listDevices() {
    deviceScans()++;
    std::vector<DeviceInfo> v; std::vector<int> cards;
    {
        std::lock_guard<std::mutex> g(gLock); scan(false);
        for (size_t i = 0; i < gDevs.size(); i++) if (gDevs[i].there) { v.push_back(infoOf(gDevs[i], (uint32_t)i + 1)); cards.push_back(gDevs[i].card); }
    }
    for (size_t i = 0; i < v.size(); i++) addVolume(v[i], cards[i]);
    return v;
}
DeviceInfo deviceInfo(uint32_t dev) {
    DeviceInfo i; int card = -1;
    { std::lock_guard<std::mutex> g(gLock); scan(false); Dev* d = find(dev); if (!d) return i; i = infoOf(*d, dev); card = d->card; }
    addVolume(i, card); return i;
}
static uint32_t firstWith(bool in) {   // the system's own, else the first card
    std::lock_guard<std::mutex> g(gLock); scan(false);
    for (size_t i = 0; i < gDevs.size(); i++) if (gDevs[i].there && (in ? gDevs[i].inCh : gDevs[i].outCh)) return (uint32_t)i + 1;
    return 0;
}
uint32_t defaultOutputDevice() { return firstWith(false); }
uint32_t defaultInputDevice() { return firstWith(true); }
int micAccess(bool) { return 1; }
double deviceRate(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); return d ? d->rate : 0; }
uint32_t deviceBuffer(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); return d ? d->buffer : 0; }
int deviceOwner(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); return d && d->hog ? (int)getpid() : -1; }
bool deviceThere(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); return find(dev) != nullptr; }
uint32_t deviceByUid(const std::string& uid) {
    std::lock_guard<std::mutex> g(gLock); scan(false);
    for (size_t i = 0; i < gDevs.size(); i++) if (gDevs[i].there && gDevs[i].uid == uid) return (uint32_t)i + 1;
    return 0;
}

std::string deviceJson(const DeviceInfo& d) {
    auto tf = [](bool b) { return b ? "true" : "false"; };
    std::string s = "{\"id\":" + std::to_string(d.id) + ",\"name\":" + jstr(d.name) + ",\"maker\":" + jstr(d.manufacturer) + ",\"uid\":" + jstr(d.uid) + ",\"transport\":" + jstr(d.transport);
    s += ",\"outChannels\":" + std::to_string(d.outChannels) + ",\"inChannels\":" + std::to_string(d.inChannels);
    s += std::string(",\"defaultOutput\":") + tf(d.isDefaultOutput) + ",\"defaultInput\":" + tf(d.isDefaultInput);
    s += ",\"rate\":" + jnum(d.rate) + ",\"rateSettable\":" + tf(d.rateSettable) + ",\"rates\":[";
    for (size_t i = 0; i < d.rates.size(); i++) s += (i ? "," : "") + jnum(d.rates[i]);
    s += "],\"rateRanges\":[],\"buffer\":" + std::to_string(d.buffer) + ",\"bufferMin\":" + std::to_string(d.bufferMin) + ",\"bufferMax\":" + std::to_string(d.bufferMax) + ",\"bufferSettable\":" + tf(d.bufferSettable);
    s += ",\"latencyFrames\":" + std::to_string(d.latency) + ",\"safetyOffsetFrames\":0,\"streamLatencyFrames\":" + std::to_string(d.streamLatency);
    s += std::string(",\"hasVolume\":") + tf(d.hasVolume) + ",\"volumeSettable\":" + tf(d.volumeSettable) + ",\"volumeWhere\":" + jstr(d.volumeWhere) + ",\"volume\":" + jnum(d.volume);
    s += std::string(",\"hasMute\":") + tf(d.hasMute) + ",\"hogPid\":" + std::to_string(d.hogPid) + ",\"hogSettable\":" + tf(d.hogSettable);
    return s + ",\"physicalFormat\":" + jstr(d.physicalFormat) + ",\"physicalFormats\":" + std::to_string(d.physicalFormats) + ",\"backend\":\"alsa\"}";
}
std::string devicesJson(const std::vector<DeviceInfo>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? ",\n  " : "\n  ") + deviceJson(v[i]);
    return s + "\n]";
}

// the engine starts the stream again after each of these
bool setDeviceRate(uint32_t dev, double rate, double& now, std::string& err) {
    std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); if (!d) { err = "no such device"; now = 0; return false; }
    const bool ok = std::find(d->rates.begin(), d->rates.end(), rate) != d->rates.end();
    if (ok) d->rate = rate; else err = "the device does not offer " + jnum(rate) + " Hz";
    now = d->rate; return ok;
}
bool setDeviceBuffer(uint32_t dev, uint32_t frames, uint32_t& now, std::string& err) {
    std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); if (!d) { err = "no such device"; now = 0; return false; }
    now = d->buffer = std::clamp(frames, d->bufMin, d->bufMax);
    if (now != frames) err = std::to_string(d->bufMin) + " to " + std::to_string(d->bufMax) + " frames";
    return now == frames;
}
bool setHog(uint32_t dev, bool take, int& ownerPid, std::string& err) {   // a card itself is never shared; the flag is what the app shows
    ownerPid = -1;
    std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); if (!d) { err = "no such device"; return false; }
    if (take && d->shared()) { err = "the system's sound output is always shared. Choose the card itself to have it alone"; return false; }
    d->hog = take; if (take) ownerPid = (int)getpid();
    return true;
}
std::vector<PhysFormat> listPhysicalFormats(uint32_t dev) {
    std::lock_guard<std::mutex> g(gLock); std::vector<PhysFormat> v; Dev* d = find(dev); if (!d) return v;
    for (double r : d->rates) for (int i : d->fmts) { PhysFormat p; p.rate = r; p.bits = kFmts[i].bits; p.isFloat = kFmts[i].isFloat; p.mixable = d->shared(); p.channels = d->outCh; v.push_back(p); }
    return v;
}
bool setIntegerFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); if (!d) { err = "no such device"; return false; }
    const bool has = std::any_of(d->fmts.begin(), d->fmts.end(), [&](int i) { return !kFmts[i].isFloat && kFmts[i].bits == bits; });
    if (d->shared() || mixable) err = "the system mixes in 32-bit float. Choose the card itself for an integer format";
    else if (!has || std::find(d->rates.begin(), d->rates.end(), rate) == d->rates.end()) err = "the card takes no " + std::to_string(bits) + "-bit integer at " + jnum(rate) + " Hz";
    else { d->bits = bits; d->rate = rate; }
    now = infoOf(*d, dev).physicalFormat; return err.empty();
}
bool setPhysicalFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    {
        std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev);
        if (d && d->shared() && mixable && (bits == 32 || !bits)) { now = infoOf(*d, dev).physicalFormat; return true; }
    }
    return setIntegerFormat(dev, rate, bits ? bits : 32, false, now, err);
}
int deepestIntegerBits(uint32_t dev, double rate, bool mixable) {
    int best = 0;
    if (!mixable) for (auto& f : listPhysicalFormats(dev)) if (!f.isFloat && !f.mixable && f.rate == rate) best = std::max(best, f.bits);
    return best;
}
bool getVolume(uint32_t dev, double& v) { int c; Mix m; if (!cardOf(dev, c) || !m.open(c)) return false; v = m.get(); return v >= 0; }
bool setVolume(uint32_t dev, double v, std::string& err) {
    int c; Mix m; if (!cardOf(dev, c) || !m.open(c)) { err = "this device has no volume"; return false; }
    if (!m.set(v)) { err = "the volume could not be set"; return false; }
    return true;
}
bool getMute(uint32_t dev, bool& m) { int c; Mix x; if (!cardOf(dev, c) || !x.open(c) || !x.hasMute()) return false; m = x.muted(); return true; }
bool setMute(uint32_t dev, bool m) { int c; Mix x; return cardOf(dev, c) && x.open(c) && x.hasMute() && snd_mixer_selem_set_playback_switch_all(x.e, m ? 0 : 1) >= 0; }
std::string virtualFormatText(uint32_t dev) { std::lock_guard<std::mutex> g(gLock); Dev* d = find(dev); return d ? infoOf(*d, dev).physicalFormat : ""; }
std::string nullExternal(const std::string&, double, uint32_t) { return "this engine plays on real devices (ALSA), not the null device"; }

// ---- the watcher: one thread that sleeps until the system says something ----------------------------------------------
namespace {
struct Events {
    std::mutex m; std::deque<std::pair<std::string, uint32_t>> q; bool run = false; std::thread t; int wake = -1;
    Watcher* w = nullptr;
} gEv;
void poke() { const uint64_t one = 1; if (gEv.wake >= 0) { const ssize_t n = write(gEv.wake, &one, sizeof one); (void)n; } }
void post(const char* what, uint32_t dev) {
    std::lock_guard<std::mutex> g(gEv.m);
    if (!gEv.run) return;
    gEv.q.emplace_back(what, dev); poke();
}
void watchLoop() {
    const int ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    auto follow = [&] {
        if (ino >= 0 && inotify_add_watch(ino, "/dev/snd", IN_CREATE | IN_DELETE | IN_ATTRIB) < 0) inotify_add_watch(ino, "/dev", IN_CREATE);   // no card now: the folder comes with the first one
    };
    follow();
    std::unique_ptr<Mix> mix; uint32_t mixDev = 0; double vol = -1; bool mute = false; bool changed = false;
    int later = 0;   // a card came or went: the system may set its default a moment after that, so two more looks, one a second
    for (;;) {
        uint32_t wd;
        { std::lock_guard<std::mutex> g(gEv.m); if (!gEv.run) break; wd = gEv.w ? gEv.w->dev : 0; }
        if (wd != mixDev) {
            mixDev = wd; mix.reset(); int c = 0;
            if (wd && cardOf(wd, c)) { mix = std::make_unique<Mix>(); if (mix->open(c)) { vol = mix->get(); mute = mix->muted(); } else mix.reset(); }
        }
        std::vector<pollfd> f = {{gEv.wake, POLLIN, 0}, {ino, POLLIN, 0}};
        if (mix) { const int n = snd_mixer_poll_descriptors_count(mix->m); if (n > 0) { f.resize(2 + (size_t)n); snd_mixer_poll_descriptors(mix->m, f.data() + 2, (unsigned)n); } }
        const bool again = gAgain.load() > 0 || later > 0;
        const int r = poll(f.data(), f.size(), changed ? 400 : again ? 1000 : -1);   // a card brings several files: look once they are all there
        if (r == 0 && (changed || again)) {
            if (changed) later = 2; else if (later > 0) later--;
            changed = false; follow();
            if (gAgain.load() > 0) gAgain--;
            const uint32_t gone = gGone.load();
            { std::lock_guard<std::mutex> g(gLock); scan(true); if (gDevs.front().there) gAgain = 0; }
            if (gone != gGone.load() && wd && !deviceThere(wd)) post("alive", wd);
            mixDev = 0; mix.reset(); post("devices", 0);
            if (gMoved.exchange(false)) post("default-output", 0);
        }
        if (f[0].revents) { uint64_t x; const ssize_t n = read(gEv.wake, &x, sizeof x); (void)n; }
        if (f[1].revents & POLLIN) {
            alignas(inotify_event) char b[4096];
            while (read(ino, b, sizeof b) > 0) {}
            changed = true;
        }
        if (mix && f.size() > 2 && std::any_of(f.begin() + 2, f.end(), [](const pollfd& p) { return p.revents != 0; })) {
            if (snd_mixer_handle_events(mix->m) < 0 || std::any_of(f.begin() + 2, f.end(), [](const pollfd& p) { return p.revents & (POLLERR | POLLHUP | POLLNVAL); })) mix.reset();
            else {
                const double v = mix->get(); const bool m = mix->muted();
                if (m != mute) post("mute", wd);
                if (v != vol) post("volume", wd);
                vol = v; mute = m;
            }
        }
        std::unique_lock<std::mutex> lk(gEv.m);
        while (gEv.run && !gEv.q.empty()) {
            auto e = gEv.q.front(); gEv.q.pop_front();
            Watcher* w = gEv.w; const uint32_t d = w ? w->dev : 0; lk.unlock();
            if (w && w->fn && (e.second == 0 || e.second == d || e.first == "devices")) w->fn(w->user, e.first.c_str(), e.second);
            lk.lock();
        }
    }
    if (ino >= 0) close(ino);
}
}  // namespace
void Watcher::start(WatchFn f, void* u) {
    fn = f; user = u; system = true;
    std::lock_guard<std::mutex> g(gEv.m);
    if (gEv.run) return;
    if (gEv.wake < 0) gEv.wake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    gEv.run = true; gEv.w = this; gEv.t = std::thread(watchLoop);
}
void Watcher::watchDevice(uint32_t d) { std::lock_guard<std::mutex> g(gEv.m); dev = d; poke(); }
void Watcher::stop() {
    { std::lock_guard<std::mutex> g(gEv.m); if (!gEv.run) return; gEv.run = false; poke(); }
    if (gEv.t.joinable()) gEv.t.join();
    gEv.q.clear(); gEv.w = nullptr;
}

// ---- real time ------------------------------------------------------------------------------------------------------
// A user who may not ask the kernel for it (most) gets it from rtkit, or inside a Flatpak from the desktop portal, through
// D-Bus (libdbus, opened only here). Both want a limit on how long such a thread runs without a rest (RLIMIT_RTTIME): over it
// the kernel sends SIGXCPU, and our answer is to give the real time back, so a stuck plug-in never freezes the computer.
namespace {
std::atomic<int> gRt[32];   // the threads that have it
void overLimit(int) { for (auto& t : gRt) if (const int id = t.exchange(0)) { sched_param p{}; sched_setscheduler(id, SCHED_OTHER, &p); } }
int myTid() { return (int)syscall(SYS_gettid); }
struct Bus {   // the few calls of libdbus used here; DBusError is 32 bytes with the name first
    void* lib = nullptr;
    template <class F> F sym(const char* n) const { return (F)dlsym(lib, n); }
    bool ask(int bus, const char* dest, const char* path, const char* iface, const char* method, bool withPid, uint32_t prio) const {
        struct Err { const char* name; const char* text; unsigned bits; void* pad; } err{};
        auto errInit = sym<void (*)(Err*)>("dbus_error_init"); auto errFree = sym<void (*)(Err*)>("dbus_error_free");
        auto get = sym<void* (*)(int, Err*)>("dbus_bus_get_private"); auto noExit = sym<void (*)(void*, unsigned)>("dbus_connection_set_exit_on_disconnect");
        auto shut = sym<void (*)(void*)>("dbus_connection_close"); auto unref = sym<void (*)(void*)>("dbus_connection_unref");
        auto make = sym<void* (*)(const char*, const char*, const char*, const char*)>("dbus_message_new_method_call"); auto drop = sym<void (*)(void*)>("dbus_message_unref");
        auto args = sym<unsigned (*)(void*, int, ...)>("dbus_message_append_args");
        auto send = sym<void* (*)(void*, void*, int, Err*)>("dbus_connection_send_with_reply_and_block");
        if (!errInit || !errFree || !get || !noExit || !shut || !unref || !make || !drop || !args || !send) return false;
        errInit(&err);
        void* c = get(bus, &err); if (!c) { errFree(&err); return false; }
        noExit(c, 0);
        bool ok = false;
        if (void* m = make(dest, path, iface, method)) {
            uint64_t pid = (uint64_t)getpid(), tid = (uint64_t)myTid(); const int u64 = 't', u32 = 'u';
            if (withPid) args(m, u64, &pid, u64, &tid, u32, &prio, 0); else args(m, u64, &tid, u32, &prio, 0);
            if (void* r = send(c, m, 1000, &err)) { ok = true; drop(r); }
            drop(m);
        }
        errFree(&err); shut(c); unref(c); return ok;
    }
};
bool goRealtime(std::string& say) {
    sched_param p{}; p.sched_priority = 60;
    bool ok = pthread_setschedparam(pthread_self(), SCHED_FIFO | SCHED_RESET_ON_FORK, &p) == 0;
    if (!ok) {
        static std::once_flag o; static Bus bus;
        std::call_once(o, [] {
            bus.lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
            struct sigaction old{}, sa{}; sa.sa_handler = overLimit; sa.sa_flags = SA_RESTART;
            if (sigaction(SIGXCPU, nullptr, &old) == 0 && old.sa_handler == SIG_DFL) sigaction(SIGXCPU, &sa, nullptr);
            rlimit l{}; if (getrlimit(RLIMIT_RTTIME, &l) == 0) { l.rlim_max = std::min<rlim_t>(l.rlim_max, 200000); l.rlim_cur = std::min<rlim_t>(l.rlim_max, 100000); setrlimit(RLIMIT_RTTIME, &l); }
        });
        sched_param none{}; sched_setscheduler(0, SCHED_OTHER | SCHED_RESET_ON_FORK, &none);   // rtkit asks for this flag
        if (bus.lib) ok = bus.ask(1, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1", "org.freedesktop.RealtimeKit1", "MakeThreadRealtime", false, 20)
                       || bus.ask(0, "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Realtime", "MakeThreadRealtimeWithPID", true, 20);
    }
    if (!ok) { say = "the system gives no real-time threads (rtkit)"; return false; }
    const int id = myTid(); for (auto& t : gRt) { int zero = 0; if (t.compare_exchange_strong(zero, id)) break; }
    return true;
}
void endRealtime() {
    const int id = myTid(); for (auto& t : gRt) { int me = id; t.compare_exchange_strong(me, 0); }
    sched_param p{}; sched_setscheduler(0, SCHED_OTHER, &p);
}
struct Realtime { bool on; Realtime() { std::string s; on = goRealtime(s); } ~Realtime() { if (on) endRealtime(); } };
}  // namespace
bool joinDeviceWorkgroup(uint32_t dev, double, WorkgroupJoin& j, std::string& why) {
    if (j.joined) leaveDeviceWorkgroup(j);
    j.realtime = false;
    if (!deviceThere(dev)) { why = "no device"; return false; }
    if (!goRealtime(why)) return false;
    const uint32_t tick = gGone.load(); memcpy(j.token, &tick, sizeof tick);
    j.dev = dev; j.joined = j.realtime = true; why.clear(); return true;
}
void leaveDeviceWorkgroup(WorkgroupJoin& j) { if (j.joined) endRealtime(); j.joined = false; j.wg = nullptr; }
bool workgroupCancelled(const WorkgroupJoin& j) {
    if (!j.joined) return false;
    uint32_t tick; memcpy(&tick, j.token, sizeof tick);
    return tick != gGone.load() && !deviceThere(j.dev);
}

// ---- the streams ------------------------------------------------------------------------------------------------------
namespace {
struct Run { std::thread t; std::atomic<bool> run{false}; };
std::mutex gRunLock;
std::map<const void*, std::unique_ptr<Run>> gRuns;
Run* runFor(const void* s, bool make) {
    std::lock_guard<std::mutex> g(gRunLock);
    auto it = gRuns.find(s); if (it != gRuns.end()) return it->second.get();
    if (!make) return nullptr;
    Run* r = new Run(); gRuns[s].reset(r); return r;
}
void stopRun(const void* s) {
    Run* r = runFor(s, false); if (!r) return;
    r->run = false;   // the thread looks at it after every period, at most 200 ms later when the card has stopped
    if (r->t.joinable()) r->t.join();
}
struct Pcm { snd_pcm_t* h = nullptr; Fmt f = kFmts[1]; int ch = 2; double rate = 0; snd_pcm_uframes_t period = 0, buffer = 0; Pcm() {} ~Pcm() { if (h) snd_pcm_close(h); } Pcm(const Pcm&) = delete; };

int config(Pcm& p, const Dev& d, bool capture, bool exact) {
    Params hp; int e;
    if ((e = snd_pcm_hw_params_any(p.h, hp.p)) < 0) return e;
    snd_pcm_hw_params_set_rate_resample(p.h, hp.p, exact ? 0 : 1);
    if ((e = snd_pcm_hw_params_set_access(p.h, hp.p, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0) return e;
    p.f = fmtOf(d); e = -EINVAL;
    if (!capture || d.shared()) e = snd_pcm_hw_params_set_format(p.h, hp.p, p.f.f);
    for (const Fmt& f : kFmts) { if (e >= 0) break; p.f = f; e = snd_pcm_hw_params_set_format(p.h, hp.p, f.f); }
    if (e < 0) return e;
    unsigned ch = (unsigned)std::max(1, capture ? d.inCh : d.outCh);
    if ((e = snd_pcm_hw_params_set_channels_near(p.h, hp.p, &ch)) < 0) return e;
    unsigned rate = (unsigned)d.rate; int dir = 0;
    if ((e = snd_pcm_hw_params_set_rate_near(p.h, hp.p, &rate, &dir)) < 0) return e;
    p.period = d.buffer; dir = 0;
    if ((e = snd_pcm_hw_params_set_period_size_near(p.h, hp.p, &p.period, &dir)) < 0) return e;
    p.buffer = p.period * (capture ? 8 : d.shared() ? 3 : 2);
    if ((e = snd_pcm_hw_params_set_buffer_size_near(p.h, hp.p, &p.buffer)) < 0) return e;
    if ((e = snd_pcm_hw_params(p.h, hp.p)) < 0) return e;
    snd_pcm_hw_params_get_period_size(hp.p, &p.period, &dir); snd_pcm_hw_params_get_buffer_size(hp.p, &p.buffer);
    p.ch = (int)ch; p.rate = rate;
    snd_pcm_sw_params_t* sp; snd_pcm_sw_params_malloc(&sp);
    e = snd_pcm_sw_params_current(p.h, sp);
    if (e >= 0) { snd_pcm_uframes_t edge = 0; snd_pcm_sw_params_get_boundary(sp, &edge); snd_pcm_sw_params_set_start_threshold(p.h, sp, capture ? 1 : edge); snd_pcm_sw_params_set_avail_min(p.h, sp, p.period); e = snd_pcm_sw_params(p.h, sp); }
    snd_pcm_sw_params_free(sp);
    return e < 0 ? e : snd_pcm_prepare(p.h);
}
bool openPcm(uint32_t dev, bool capture, Pcm& p, std::string& err) {
    Dev d;
    if (dev == kComputerAudioDevice) {   // what the computer plays: the sound server's own copy of its output
        quiet(); snd_config_update();
        snd_config_t* top = nullptr; snd_input_t* in = nullptr; int e = -ENOMEM;
        const char text[] = "pcm.fortuan_computer { type pulse device \"@DEFAULT_MONITOR@\" }";
        d.uid = "computer"; d.inCh = 2; d.rate = 48000; d.known = d.there = true;
        if (snd_config_copy(&top, snd_config) >= 0 && snd_input_buffer_open(&in, text, (ssize_t)strlen(text)) >= 0 && (e = snd_config_load(top, in)) >= 0)
            e = snd_pcm_open_lconf(&p.h, "fortuan_computer", SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK, top);
        if (in) snd_input_close(in);
        if (top) snd_config_delete(top);
        if (e >= 0) e = config(p, d, true, false);
        if (e < 0) err = "this computer does not hand out what it plays (it needs PipeWire or PulseAudio)";
        return e >= 0;
    }
    { std::lock_guard<std::mutex> g(gLock); Dev* x = find(dev); if (!x) { err = "no such device"; return false; } d = *x; }
    if (!(capture ? d.inCh : d.outCh)) { err = capture ? "this device has no inputs" : "this device has no outputs"; return false; }
    int e = -EBUSY;   // a sound server gives an idle card back a moment after it was asked
    for (int i = 0; i < 10 && e == -EBUSY; i++) { if (i) std::this_thread::sleep_for(std::chrono::milliseconds(50)); e = snd_pcm_open(&p.h, d.uid.c_str(), capture ? SND_PCM_STREAM_CAPTURE : SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK); }
    if (e >= 0) e = config(p, d, capture, !d.shared());
    if (e < 0 && e != -EBUSY && p.h && !d.shared()) {   // cards that only take their channels one after the other: ALSA sorts them
        snd_pcm_close(p.h); p.h = nullptr;
        if ((e = snd_pcm_open(&p.h, ("plug" + d.uid).c_str(), capture ? SND_PCM_STREAM_CAPTURE : SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK)) >= 0) e = config(p, d, capture, true);
    }
    if (e < 0) { err = why(e); return false; }
    return true;
}
bool gone(int e) { return e == -ENODEV || e == -EBADFD || e == -ENOTTY || e == -EIO; }
void lost(uint32_t dev) {   // unplugged: this thread ends, as the Mac's does; the watcher's thread looks what is left
    { std::lock_guard<std::mutex> g(gLock); if (Dev* d = find(dev)) { d->there = d->known = false; gGone++; if (d->shared()) gAgain = 10; } }
    post("alive", dev); post("devices", 0);
}
// starts the thread and waits until its device runs; the body calls ready("") or ready(what is wrong)
template <class Body> bool launch(const void* self, Body body, std::string& err) {
    Run* r = runFor(self, true);
    auto said = std::make_shared<std::promise<std::string>>(); auto res = said->get_future();
    r->run = true;
    r->t = std::thread([r, said, body] { body(*r, [&](const std::string& s) { said->set_value(s); }); });
    const std::string e = res.get();
    if (e.empty()) return true;
    r->run = false; r->t.join(); err = e; return false;
}
}  // namespace

bool OutputStream::start(uint32_t device, RenderFn f, void* u, std::string& err) {
    stop();
    dev = device; fn = f; user = u;
    running = launch(this, [this](Run& r, auto ready) {
        Pcm p; std::string e;
        if (!openPcm(dev, false, p, e)) { ready(e); return; }
        vFloat = p.f.isFloat; vBits = p.f.bits; vBytes = p.f.bytes; vAlignedHigh = p.f.high; vBigEndian = false;
        formatText = virtualFormatText(dev);
        const size_t frame = (size_t)p.ch * p.f.bytes, n = p.period;
        for (auto& s : scratch) s.assign(std::max<size_t>(8192, n), 0.f);
        std::vector<uint8_t> buf(n * frame, 0);
        SampleFormat sf; sf.isFloat = p.f.isFloat; sf.bits = p.f.bits; sf.bytes = p.f.bytes; sf.alignedHigh = p.f.high;
        float* ch[2] = {scratch[0].data(), scratch[1].data()};
        Dither dth;
        auto fill = [&] {   // silence up to the brim, then it runs
            std::fill(buf.begin(), buf.end(), (uint8_t)0);
            for (snd_pcm_sframes_t room; (room = snd_pcm_avail_update(p.h)) >= (snd_pcm_sframes_t)n;) if (snd_pcm_writei(p.h, buf.data(), n) <= 0) break;
            return snd_pcm_start(p.h);
        };
        int s = fill(); if (s < 0) { ready(why(s)); return; }
        ready("");
        Realtime rt;
        auto recover = [&](int x) {
            if (gone(x)) return false;
            overloads++;
            if (snd_pcm_recover(p.h, x, 1) < 0) return false;
            return fill() >= 0;
        };
        while (r.run.load()) {
            snd_pcm_sframes_t room = snd_pcm_avail_update(p.h);
            if (room >= 0 && room < (snd_pcm_sframes_t)n) { const int w = snd_pcm_wait(p.h, 200); if (w >= 0) continue; room = w; }
            if (room < 0) { if (recover((int)room)) continue; lost(dev); break; }
            const auto t0 = std::chrono::steady_clock::now();
            fn(user, ch, 2, (int)n);
            const uint64_t ns = (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
            callbacks++; framesTotal += n; sumNs += ns;
            if (ns > worstNs.load()) worstNs = ns;
            if (n < minFrames.load()) minFrames = (uint32_t)n;
            if (n > maxFrames.load()) maxFrames = (uint32_t)n;
            // left and right on the chosen pair, the other channels silent; a card with one channel gets the left
            std::fill(buf.begin(), buf.end(), (uint8_t)0);
            dth.s = ditherState;
            const int c0 = outFirst(p.ch);
            for (int k = 0; k < std::min(2, p.ch); k++) writeChannel(ch[k], (int)n, buf.data() + (size_t)(c0 + k) * p.f.bytes, (int)frame, sf, !p.f.isFloat && p.f.bits <= 16 && dither16 ? &dth : nullptr);
            ditherState = dth.s;
            bool ok = true;
            for (size_t done = 0; ok && done < n && r.run.load();) {
                const snd_pcm_sframes_t w = snd_pcm_writei(p.h, buf.data() + done * frame, n - done);
                if (w == -EAGAIN) snd_pcm_wait(p.h, 200);
                else if (w < 0) { ok = recover((int)w); break; }
                else done += (size_t)w;
            }
            if (!ok) { lost(dev); break; }
        }
        snd_pcm_drop(p.h);
    }, err);
    return running;
}
void OutputStream::stop() { stopRun(this); running = false; }

bool InputStream::start(uint32_t device, InputFn f, void* u, std::string& err) {
    stop();
    dev = device; fn = f; user = u;
    running = launch(this, [this](Run& r, auto ready) {
        Pcm p; std::string e;
        if (!openPcm(dev, true, p, e)) { ready(e); return; }
        const size_t cap = std::max<size_t>(p.period, 1024), frame = (size_t)p.ch * p.f.bytes;
        channels = p.ch; rate = p.rate; latencyFrames = (uint32_t)(dev == kComputerAudioDevice || deviceOwner(dev) < 0 ? 2 * p.period : p.period);
        scratch.assign(cap * (size_t)p.ch, 0.f); ptrs.resize((size_t)p.ch);
        for (int k = 0; k < p.ch; k++) ptrs[(size_t)k] = scratch.data() + cap * (size_t)k;
        std::vector<uint8_t> buf(cap * frame);
        const int s = snd_pcm_start(p.h); if (s < 0) { ready(why(s)); return; }
        ready("");
        Realtime rt;
        while (r.run.load()) {
            snd_pcm_sframes_t got = snd_pcm_readi(p.h, buf.data(), std::min<size_t>(cap, p.period));
            if (got == -EAGAIN || got == 0) { const int w = snd_pcm_wait(p.h, 200); if (w >= 0) continue; got = w; }
            if (got < 0) {
                if (!gone((int)got) && snd_pcm_recover(p.h, (int)got, 1) >= 0 && (snd_pcm_state(p.h) == SND_PCM_STATE_RUNNING || snd_pcm_start(p.h) >= 0)) continue;
                lost(dev); break;
            }
            for (int k = 0; k < p.ch; k++) {
                float* o = scratch.data() + cap * (size_t)k; const uint8_t* x = buf.data() + (size_t)k * p.f.bytes;
                for (snd_pcm_sframes_t i = 0; i < got; i++, x += frame) {
                    if (p.f.isFloat) { memcpy(&o[i], x, 4); continue; }
                    uint32_t v = 0; for (int b = 0; b < p.f.bytes; b++) v |= (uint32_t)x[b] << (8 * b);
                    o[i] = (float)((double)(int32_t)(v << (32 - (p.f.high ? 8 * p.f.bytes : p.f.bits))) / 2147483648.0);
                }
            }
            if (fn) fn(user, ptrs.data(), p.ch, (int)got);
            callbacks++; framesTotal += (uint64_t)got;
        }
        snd_pcm_drop(p.h);
    }, err);
    return running;
}
void InputStream::stop() { stopRun(this); running = false; }

bool recordInput(uint32_t dev, double seconds, std::vector<float>& interleaved, double& rate, std::string& err) {
    interleaved.clear(); InputStream s;
    if (!s.start(dev, [](void* u, const float* const* in, int ch, int n) {
        auto& o = *(std::vector<float>*)u; for (int i = 0; i < n; i++) { o.push_back(in[0][i]); o.push_back(in[ch > 1 ? 1 : 0][i]); }
    }, &interleaved, err)) return false;
    rate = s.rate;
    std::this_thread::sleep_for(std::chrono::milliseconds((int)(seconds * 1000)));
    s.stop(); return true;
}

}  // namespace al
#endif  // __linux__ && AL_ALSA
