// WASAPI shared mode (Windows): the same device layer as coreaudio.cpp, for 421Brain on Windows. Task NB N3 W2
// (docs/native-windows-build.md). Built only into Windows' alengine (AL_WASAPI); alengine_null keeps the null device for
// the checks on GitHub's Windows machine, which has no sound card. Exclusive mode (setHog: the device's own format and
// rate, no Windows mixing, no fallback) came with W3 (see "task NB N3 W3" below); ASIO is W5.
//   devices   every active render endpoint, then every active capture endpoint, each with a number that stays the same
//             for the life of the process (uid = the endpoint's id string, so a chosen output is found again by uid)
//   rate      shared mode plays at the rate Windows' Sound settings give the device (the mix format): setDeviceRate
//             says so instead of changing it
//   buffer    IAudioClient3's engine periods when the driver offers them (a smaller buffer than the default 10 ms),
//             else the default period; setDeviceBuffer picks the nearest period and applies it at the next start
//   stream    event driven, its own thread in the "Pro Audio" MMCSS class, left and right on the first two channels
//   watcher   IMMNotificationClient (devices, default output, format) and IAudioEndpointVolumeCallback (volume, mute),
//             delivered on the watcher's own thread like the HAL's listeners
#if defined(_WIN32) && defined(AL_WASAPI)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <avrt.h>
#include "coreaudio.h"
#include "json.h"
#include "nulldevice.h"
#include "../engine/sample_convert.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace al {

namespace {
// The GUIDs, written out here so the file builds the same with clang-cl, MSVC and MinGW (no uuid.lib differences).
const GUID kCLSID_Enum = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
const GUID kIID_Unknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
const GUID kIID_Enum = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
const GUID kIID_Client = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
const GUID kIID_Client3 = {0x7ED4EE07, 0x8E67, 0x4CD4, {0x8C, 0x1A, 0x2B, 0x7A, 0x59, 0x87, 0xAD, 0x42}};
const GUID kIID_Render = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
const GUID kIID_Capture = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};
const GUID kIID_Volume = {0x5CDF2C82, 0x841E, 0x4546, {0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A}};
const GUID kIID_Notify = {0x7991EEC9, 0x7E89, 0x4D85, {0x83, 0x90, 0x6C, 0x70, 0x3C, 0xEC, 0x60, 0xC0}};
const GUID kIID_VolCb = {0x657804FA, 0xD6AD, 0x4496, {0x8A, 0x60, 0x35, 0x27, 0x52, 0xAF, 0x4F, 0x89}};
const GUID kSubFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};
const PROPERTYKEY kFriendlyName = {{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};
const PROPERTYKEY kDeviceFormat = {{0xF19F064D, 0x082C, 0x4E27, {0xBC, 0x73, 0x68, 0x82, 0xA1, 0xBB, 0x8E, 0x4C}}, 0};   // PKEY_AudioEngine_DeviceFormat

template <class T> struct Com {   // a tiny owning pointer for COM objects
    T* p = nullptr;
    Com() {}
    ~Com() { reset(); }
    Com(const Com&) = delete; Com& operator=(const Com&) = delete;
    void reset() { if (p) p->Release(); p = nullptr; }
    T** put() { reset(); return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};
struct ComInit {   // each thread that calls WASAPI joins the multithreaded apartment
    bool ok;
    ComInit() { HRESULT h = CoInitializeEx(nullptr, COINIT_MULTITHREADED); ok = SUCCEEDED(h); }
    ~ComInit() { if (ok) CoUninitialize(); }
};

std::string utf8(const wchar_t* w) {
    if (!w) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "";
    std::string s((size_t)n - 1, '\0'); WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr); return s;
}
std::string hrText(HRESULT h) { char b[32]; snprintf(b, sizeof b, "0x%08lX", (unsigned long)h); return b; }

// endpoint id string <-> the engine's number; numbers are never reused while the process runs
std::mutex gIdLock;
std::vector<std::wstring> gIds;   // index + 1 = the number
std::map<uint32_t, bool> gIsCapture;
std::map<uint32_t, uint32_t> gWantBuf;   // setDeviceBuffer's wish, applied at the next start
std::atomic<uint32_t> gGoneTick{0};      // counts endpoints that went away (workgroupCancelled reads it without a COM call)
uint32_t idFor(const std::wstring& eid, bool capture) {
    std::lock_guard<std::mutex> g(gIdLock);
    for (size_t i = 0; i < gIds.size(); i++) if (gIds[i] == eid) return (uint32_t)i + 1;
    gIds.push_back(eid); uint32_t id = (uint32_t)gIds.size(); gIsCapture[id] = capture; return id;
}
bool eidOf(uint32_t id, std::wstring& eid) {
    std::lock_guard<std::mutex> g(gIdLock);
    if (!id || id > gIds.size()) return false;
    eid = gIds[id - 1]; return true;
}
bool isCapture(uint32_t id) { std::lock_guard<std::mutex> g(gIdLock); auto it = gIsCapture.find(id); return it != gIsCapture.end() && it->second; }

bool enumerator(Com<IMMDeviceEnumerator>& e) {
    return SUCCEEDED(CoCreateInstance(kCLSID_Enum, nullptr, CLSCTX_ALL, kIID_Enum, (void**)e.put()));
}
// the endpoint behind a number, only while it is active (plugged in and enabled)
bool deviceOf(uint32_t id, Com<IMMDevice>& d) {
    std::wstring eid; if (!eidOf(id, eid)) return false;
    Com<IMMDeviceEnumerator> e; if (!enumerator(e)) return false;
    if (FAILED(e->GetDevice(eid.c_str(), d.put()))) return false;
    DWORD st = 0; return SUCCEEDED(d->GetState(&st)) && st == DEVICE_STATE_ACTIVE;
}
std::wstring defaultEid(EDataFlow flow) {
    Com<IMMDeviceEnumerator> e; if (!enumerator(e)) return L"";
    Com<IMMDevice> d; if (FAILED(e->GetDefaultAudioEndpoint(flow, eConsole, d.put()))) return L"";
    LPWSTR w = nullptr; std::wstring s; if (SUCCEEDED(d->GetId(&w)) && w) { s = w; CoTaskMemFree(w); } return s;
}

struct Fmt { double rate = 0; int channels = 0, bits = 32, bytes = 4, block = 8; bool isFloat = true; };
bool mixFormat(IAudioClient* c, Fmt& f) {
    WAVEFORMATEX* w = nullptr;
    if (FAILED(c->GetMixFormat(&w)) || !w) return false;
    f.rate = w->nSamplesPerSec; f.channels = w->nChannels; f.block = w->nBlockAlign; f.bytes = w->nChannels ? w->nBlockAlign / w->nChannels : 4;
    f.bits = w->wBitsPerSample; f.isFloat = w->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    if (w->wFormatTag == WAVE_FORMAT_EXTENSIBLE && w->cbSize >= 22) {
        WAVEFORMATEXTENSIBLE* x = (WAVEFORMATEXTENSIBLE*)w;
        f.isFloat = IsEqualGUID(x->SubFormat, kSubFloat);
        if (x->Samples.wValidBitsPerSample) f.bits = x->Samples.wValidBitsPerSample;
    }
    CoTaskMemFree(w); return true;
}
std::string fmtText(const Fmt& f, bool excl = false) {
    return (f.isFloat ? std::string("32-bit float") : std::to_string(f.bits) + "-bit integer") + ", " + std::to_string(f.channels) + " ch, " + jnum(f.rate) + " Hz, " + (excl ? "exclusive (Windows does not mix)" : "shared (Windows mixes)");
}

// ---- task NB N3 W3: WASAPI exclusive mode ------------------------------------------------------------------------
// setHog(dev, true) is exclusive use: the next start opens the output in AUDCLNT_SHAREMODE_EXCLUSIVE, event driven, in
// a format the device itself takes (32-bit float first, then 32, 24 and 16-bit integer, or exactly the integer depth
// asked for), at the rate chosen with setDeviceRate (exclusive only; shared mode keeps Windows' rate). Nothing falls
// back: a device that another program holds, or that Windows' Sound settings keep from exclusive use, gives an error
// and plays nowhere (the N0 rule: exactly the chosen output or nothing). Inputs always stay shared.
const GUID kSubPcm = {0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};
struct Excl { bool on = false; double rate = 0; int bits = 0; bool isFloat = true; };   // bits 0: the best the device takes
std::map<uint32_t, Excl> gExcl;   // under gIdLock
Excl exclOf(uint32_t id) { std::lock_guard<std::mutex> g(gIdLock); auto it = gExcl.find(id); return it == gExcl.end() ? Excl() : it->second; }
const double kRates[] = {44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000};
struct Cand { bool isFloat; int bits, bytes; };
const Cand kCands[] = {{true, 32, 4}, {false, 32, 4}, {false, 24, 4}, {false, 24, 3}, {false, 16, 2}};

void makeFmt(WAVEFORMATEXTENSIBLE& x, double rate, int ch, const Cand& c) {
    memset(&x, 0, sizeof x);
    x.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE; x.Format.nChannels = (WORD)ch; x.Format.nSamplesPerSec = (DWORD)(rate + 0.5);
    x.Format.wBitsPerSample = (WORD)(c.bytes * 8); x.Format.nBlockAlign = (WORD)(ch * c.bytes);
    x.Format.nAvgBytesPerSec = x.Format.nSamplesPerSec * x.Format.nBlockAlign; x.Format.cbSize = 22;
    x.Samples.wValidBitsPerSample = (WORD)c.bits;
    x.dwChannelMask = ch == 1 ? SPEAKER_FRONT_CENTER : ch == 2 ? (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT) : 0;
    x.SubFormat = c.isFloat ? kSubFloat : kSubPcm;
}
// the device's own format (Sound settings' "Default Format"): its rate and channels; else the mix format's
bool devFormat(IMMDevice* d, IAudioClient* c, double& rate, int& ch) {
    rate = 0; ch = 0;
    Com<IPropertyStore> ps;
    if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, ps.put()))) {
        PROPVARIANT v; PropVariantInit(&v);
        if (SUCCEEDED(ps->GetValue(kDeviceFormat, &v)) && v.vt == VT_BLOB && v.blob.cbSize >= sizeof(WAVEFORMATEX)) {
            const WAVEFORMATEX* w = (const WAVEFORMATEX*)v.blob.pBlobData; rate = w->nSamplesPerSec; ch = w->nChannels;
        }
        PropVariantClear(&v);
    }
    if (rate <= 0 || ch <= 0) { Fmt f; if (!mixFormat(c, f)) return false; rate = f.rate; ch = f.channels; }
    return true;
}
// the first format the device takes in exclusive mode at a rate: with bits 0 the best (float first), else exactly
// that depth (an integer one, or float when isFloat and bits 32); the device's channel count first, then stereo
bool exFind(IMMDevice* d, IAudioClient* c, double rate, int bits, bool isFloat, WAVEFORMATEXTENSIBLE& out, Fmt& f) {
    double dr = 0; int dch = 0; if (!devFormat(d, c, dr, dch)) return false;
    if (rate <= 0) rate = dr;
    const int chs[2] = {dch, 2};
    for (int ci = 0; ci < 2; ci++) {
        if (ci == 1 && dch == 2) break;
        for (const Cand& k : kCands) {
            if (bits && (k.bits != bits || k.isFloat != isFloat)) continue;
            WAVEFORMATEXTENSIBLE x; makeFmt(x, rate, chs[ci], k);
            if (c->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE, (WAVEFORMATEX*)&x, nullptr) != S_OK) continue;
            out = x; f.rate = rate; f.channels = chs[ci]; f.bits = k.bits; f.bytes = k.bytes; f.block = chs[ci] * k.bytes; f.isFloat = k.isFloat;
            return true;
        }
    }
    return false;
}
bool clientOf(IMMDevice* d, Com<IAudioClient>& c) { return SUCCEEDED(d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put())); }
std::vector<double> exRates(IMMDevice* d, IAudioClient* c) {
    std::vector<double> v; WAVEFORMATEXTENSIBLE x; Fmt f;
    for (double r : kRates) if (exFind(d, c, r, 0, true, x, f)) v.push_back(r);
    return v;
}
uint32_t framesOf(REFERENCE_TIME t, double rate) { return (uint32_t)(t * rate / 1e7 + 0.5); }
// IAudioClient3's periods in frames: default, fundamental (the step), min, max; false when the driver has none
bool periods(IMMDevice* d, uint32_t& def, uint32_t& fund, uint32_t& mn, uint32_t& mx) {
    Com<IAudioClient3> c3; if (FAILED(d->Activate(kIID_Client3, CLSCTX_ALL, nullptr, (void**)c3.put()))) return false;
    WAVEFORMATEX* w = nullptr; if (FAILED(c3->GetMixFormat(&w)) || !w) return false;
    UINT32 a = 0, b = 0, c = 0, e = 0; HRESULT h = c3->GetSharedModeEnginePeriod(w, &a, &b, &c, &e);
    CoTaskMemFree(w);
    if (FAILED(h) || !b) return false;
    def = a; fund = b; mn = c; mx = e; return true;
}
bool volumeOf(IMMDevice* d, Com<IAudioEndpointVolume>& v) { return SUCCEEDED(d->Activate(kIID_Volume, CLSCTX_ALL, nullptr, (void**)v.put())); }

DeviceInfo infoOf(IMMDevice* d, uint32_t id, bool capture, const std::wstring& defOut, const std::wstring& defIn) {
    DeviceInfo i; i.id = id; i.transport = "WASAPI shared";
    LPWSTR w = nullptr; std::wstring eid; if (SUCCEEDED(d->GetId(&w)) && w) { eid = w; CoTaskMemFree(w); }
    i.uid = utf8(eid.c_str());
    Com<IPropertyStore> ps;
    if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, ps.put()))) {
        PROPVARIANT v; PropVariantInit(&v);
        if (SUCCEEDED(ps->GetValue(kFriendlyName, &v)) && v.vt == VT_LPWSTR) i.name = utf8(v.pwszVal);
        PropVariantClear(&v);
    }
    Com<IAudioClient> c; Fmt f;
    if (SUCCEEDED(d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put())) && mixFormat(c.p, f)) {
        (capture ? i.inChannels : i.outChannels) = f.channels; i.rate = f.rate; i.rates = { f.rate };
        i.physicalFormat = fmtText(f); i.physicalFormats = 1;
        REFERENCE_TIME dp = 0, mp = 0;
        if (SUCCEEDED(c->GetDevicePeriod(&dp, &mp))) { i.buffer = (uint32_t)(dp * f.rate / 1e7 + 0.5); i.bufferMin = i.bufferMax = i.buffer; }
    }
    uint32_t def = 0, fund = 0, mn = 0, mx = 0;
    if (!capture && periods(d, def, fund, mn, mx)) {
        i.bufferMin = mn; i.bufferMax = mx; i.bufferSettable = mn < mx;
        uint32_t want = 0; { std::lock_guard<std::mutex> g(gIdLock); auto it = gWantBuf.find(id); if (it != gWantBuf.end()) want = it->second; }
        i.buffer = want ? want : def;
    }
    Com<IAudioEndpointVolume> vol;
    if (volumeOf(d, vol)) {
        float s = 0; BOOL m = FALSE;
        if (SUCCEEDED(vol->GetMasterVolumeLevelScalar(&s))) { i.hasVolume = i.volumeSettable = true; i.volumeWhere = "main"; i.volume = s; }
        if (SUCCEEDED(vol->GetMute(&m))) i.hasMute = true;
    }
    i.isDefaultOutput = !capture && eid == defOut; i.isDefaultInput = capture && eid == defIn;
    i.hogSettable = !capture;
    Excl ex = capture ? Excl() : exclOf(id);
    if (ex.on && c) {   // task NB N3 W3: exclusive use: the rate and format the next start opens, the device's own periods
        WAVEFORMATEXTENSIBLE x; Fmt ef;
        i.transport = "WASAPI exclusive"; i.hogPid = (int)GetCurrentProcessId(); i.rateSettable = true;
        i.rates = exRates(d, c.p);
        if (exFind(d, c.p, ex.rate, ex.bits, ex.isFloat, x, ef)) { i.rate = ef.rate; i.outChannels = ef.channels; i.physicalFormat = fmtText(ef, true); }
        if (std::find(i.rates.begin(), i.rates.end(), i.rate) == i.rates.end()) i.rates.push_back(i.rate);
        i.physicalFormats = (int)i.rates.size();
        REFERENCE_TIME dp = 0, mp = 0;
        if (SUCCEEDED(c->GetDevicePeriod(&dp, &mp))) {
            i.bufferMin = std::max<uint32_t>(16, framesOf(mp, i.rate)); i.bufferMax = 8192; i.bufferSettable = true;
            uint32_t want = 0; { std::lock_guard<std::mutex> g(gIdLock); auto it = gWantBuf.find(id); if (it != gWantBuf.end()) want = it->second; }
            i.buffer = want ? std::max(want, i.bufferMin) : std::max(framesOf(dp, i.rate), i.bufferMin);
        }
    }
    return i;
}
}  // namespace

std::vector<DeviceInfo> listDevices() {
    deviceScans()++;
    ComInit ci; std::vector<DeviceInfo> out;
    Com<IMMDeviceEnumerator> e; if (!enumerator(e)) return out;
    const std::wstring defOut = defaultEid(eRender), defIn = defaultEid(eCapture);
    for (int pass = 0; pass < 2; pass++) {
        Com<IMMDeviceCollection> col;
        if (FAILED(e->EnumAudioEndpoints(pass ? eCapture : eRender, DEVICE_STATE_ACTIVE, col.put()))) continue;
        UINT n = 0; col->GetCount(&n);
        for (UINT k = 0; k < n; k++) {
            Com<IMMDevice> d; if (FAILED(col->Item(k, d.put()))) continue;
            LPWSTR w = nullptr; if (FAILED(d->GetId(&w)) || !w) continue;
            std::wstring eid = w; CoTaskMemFree(w);
            out.push_back(infoOf(d.p, idFor(eid, pass == 1), pass == 1, defOut, defIn));
        }
    }
    return out;
}
uint32_t defaultOutputDevice() { ComInit ci; std::wstring e = defaultEid(eRender); return e.empty() ? 0 : idFor(e, false); }
int micAccess(bool) { return 1; }   // Windows refuses when the input opens
uint32_t defaultInputDevice() { ComInit ci; std::wstring e = defaultEid(eCapture); return e.empty() ? 0 : idFor(e, true); }
DeviceInfo deviceInfo(uint32_t dev) {
    ComInit ci; Com<IMMDevice> d; if (!deviceOf(dev, d)) return DeviceInfo();
    return infoOf(d.p, dev, isCapture(dev), defaultEid(eRender), defaultEid(eCapture));
}
double deviceRate(uint32_t dev) { return deviceInfo(dev).rate; }
uint32_t deviceBuffer(uint32_t dev) { return deviceInfo(dev).buffer; }
int deviceOwner(uint32_t dev) { return deviceInfo(dev).hogPid; }
bool deviceThere(uint32_t dev) { for (auto& d : listDevices()) if (d.id == dev) return true; return false; }
uint32_t deviceByUid(const std::string& uid) { for (auto& d : listDevices()) if (d.uid == uid) return d.id; return 0; }

std::string deviceJson(const DeviceInfo& d) {
    std::string s = "{";
    s += "\"id\":" + std::to_string(d.id) + ",\"name\":" + jstr(d.name) + ",\"maker\":" + jstr(d.manufacturer) + ",\"uid\":" + jstr(d.uid) + ",\"transport\":" + jstr(d.transport);
    s += ",\"outChannels\":" + std::to_string(d.outChannels) + ",\"inChannels\":" + std::to_string(d.inChannels);
    s += ",\"defaultOutput\":" + std::string(d.isDefaultOutput ? "true" : "false") + ",\"defaultInput\":" + (d.isDefaultInput ? "true" : "false");
    s += ",\"rate\":" + jnum(d.rate) + ",\"rateSettable\":" + (d.rateSettable ? "true" : "false") + ",\"rates\":[";
    for (size_t i = 0; i < d.rates.size(); i++) s += (i ? "," : "") + jnum(d.rates[i]);
    s += "],\"rateRanges\":[],\"buffer\":" + std::to_string(d.buffer) + ",\"bufferMin\":" + std::to_string(d.bufferMin) + ",\"bufferMax\":" + std::to_string(d.bufferMax) + ",\"bufferSettable\":" + (d.bufferSettable ? "true" : "false");
    s += ",\"latencyFrames\":" + std::to_string(d.latency) + ",\"safetyOffsetFrames\":0,\"streamLatencyFrames\":" + std::to_string(d.streamLatency);
    s += ",\"hasVolume\":" + std::string(d.hasVolume ? "true" : "false") + ",\"volumeSettable\":" + (d.volumeSettable ? "true" : "false") + ",\"volumeWhere\":" + jstr(d.volumeWhere) + ",\"volume\":" + jnum(d.volume);
    s += ",\"hasMute\":" + std::string(d.hasMute ? "true" : "false") + ",\"hogPid\":" + std::to_string(d.hogPid) + ",\"hogSettable\":" + (d.hogSettable ? "true" : "false");
    s += ",\"physicalFormat\":" + jstr(d.physicalFormat) + ",\"physicalFormats\":" + std::to_string(d.physicalFormats) + ",\"backend\":\"wasapi\"}";
    return s;
}
std::string devicesJson(const std::vector<DeviceInfo>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? ",\n  " : "\n  ") + deviceJson(v[i]);
    return s + "\n]";
}

bool setDeviceRate(uint32_t dev, double rate, double& now, std::string& err) {
    now = deviceInfo(dev).rate;
    if (now == rate) return true;
    Excl ex = exclOf(dev);
    if (!ex.on) { err = "in shared mode Windows plays at the rate chosen in Sound settings; turn on exclusive use to choose the rate"; return false; }
    ComInit ci; Com<IMMDevice> d; Com<IAudioClient> c; WAVEFORMATEXTENSIBLE x; Fmt f;
    if (!deviceOf(dev, d) || !clientOf(d.p, c)) { err = "no such device"; return false; }
    // task NB N3 W3: keep the depth asked for when the device has it at the new rate, else the best it takes there
    if (!exFind(d.p, c.p, rate, ex.bits, ex.isFloat, x, f) && !exFind(d.p, c.p, rate, 0, true, x, f)) { err = "the device takes no exclusive format at " + jnum(rate) + " Hz"; return false; }
    { std::lock_guard<std::mutex> g(gIdLock); Excl& e = gExcl[dev]; e.rate = rate; e.bits = f.bits; e.isFloat = f.isFloat; }
    now = rate; return true;   // the engine opens the stream again after this
}
bool setDeviceBuffer(uint32_t dev, uint32_t frames, uint32_t& now, std::string& err) {
    ComInit ci; Com<IMMDevice> d; if (!deviceOf(dev, d)) { err = "no such device"; now = 0; return false; }
    if (exclOf(dev).on) {   // task NB N3 W3: any size from the device's shortest period up, applied at the next start
        DeviceInfo i = deviceInfo(dev);
        uint32_t f = std::max(i.bufferMin, std::min(i.bufferMax ? i.bufferMax : 8192u, frames));
        { std::lock_guard<std::mutex> g(gIdLock); gWantBuf[dev] = f; }
        now = f; return f == frames;
    }
    uint32_t def = 0, fund = 0, mn = 0, mx = 0;
    if (!periods(d.p, def, fund, mn, mx) || mn >= mx) { now = deviceInfo(dev).buffer; err = "this driver has one buffer size in shared mode"; return now == frames; }
    uint32_t f = std::max(mn, std::min(mx, frames));
    f = mn + (f - mn + fund / 2) / fund * fund; if (f > mx) f = mx;   // the nearest period the driver offers
    { std::lock_guard<std::mutex> g(gIdLock); gWantBuf[dev] = f; }
    now = f; return f == frames;   // takes effect when the stream starts again (the engine reopens after a change)
}
bool setHog(uint32_t dev, bool take, int& ownerPid, std::string& err) {
    ownerPid = -1;
    if (!take) { std::lock_guard<std::mutex> g(gIdLock); gExcl[dev].on = false; return true; }
    if (isCapture(dev)) { err = "inputs always stay shared"; return false; }
    ComInit ci; Com<IMMDevice> d; Com<IAudioClient> c; WAVEFORMATEXTENSIBLE x; Fmt f;
    if (!deviceOf(dev, d) || !clientOf(d.p, c)) { err = "no such device"; return false; }
    Excl ex = exclOf(dev);
    if (!exFind(d.p, c.p, ex.rate, ex.bits, ex.isFloat, x, f) && !exFind(d.p, c.p, 0, 0, true, x, f)) { err = "this device takes no format for exclusive use"; return false; }
    { std::lock_guard<std::mutex> g(gIdLock); Excl& e = gExcl[dev]; e.on = true; e.rate = f.rate; e.bits = f.bits; e.isFloat = f.isFloat; }
    ownerPid = (int)GetCurrentProcessId();   // whether another program holds it shows when the stream starts
    return true;
}
std::vector<PhysFormat> listPhysicalFormats(uint32_t dev) {
    std::vector<PhysFormat> v;
    ComInit ci; Com<IMMDevice> d; Com<IAudioClient> c; if (!deviceOf(dev, d) || !clientOf(d.p, c)) return v;
    Fmt m; if (mixFormat(c.p, m)) { PhysFormat p; p.rate = m.rate; p.bits = 32; p.isFloat = true; p.mixable = true; p.channels = m.channels; v.push_back(p); }
    if (isCapture(dev)) return v;
    for (double r : kRates) for (const Cand& k : kCands) {   // task NB N3 W3: what exclusive mode can open
        if (k.bits == 24 && k.bytes == 3) continue;   // one entry per depth (the 4-byte container is tried first)
        WAVEFORMATEXTENSIBLE x; Fmt f;
        if (!exFind(d.p, c.p, r, k.bits, k.isFloat, x, f) && !(k.bits == 24 && exFind(d.p, c.p, r, 24, false, x, f))) continue;
        PhysFormat p; p.rate = r; p.bits = k.bits; p.isFloat = k.isFloat; p.mixable = false; p.channels = f.channels; v.push_back(p);
    }
    return v;
}
// exclusive only: exactly this depth (integer, or float at 32 when isFloat) at this rate, applied at the next start
static bool setExclFormat(uint32_t dev, double rate, int bits, bool isFloat, std::string& now, std::string& err) {
    now = deviceInfo(dev).physicalFormat;
    if (!exclOf(dev).on) { err = "turn on exclusive use first: in shared mode Windows mixes in 32-bit float"; return false; }
    ComInit ci; Com<IMMDevice> d; Com<IAudioClient> c; WAVEFORMATEXTENSIBLE x; Fmt f;
    if (!deviceOf(dev, d) || !clientOf(d.p, c)) { err = "no such device"; return false; }
    if (!exFind(d.p, c.p, rate, bits, isFloat, x, f)) { err = "the device takes no " + (isFloat ? std::string("32-bit float") : std::to_string(bits) + "-bit integer") + " at " + jnum(rate) + " Hz in exclusive mode"; return false; }
    { std::lock_guard<std::mutex> g(gIdLock); Excl& e = gExcl[dev]; e.rate = f.rate; e.bits = f.bits; e.isFloat = f.isFloat; }
    now = fmtText(f, true); return true;
}
bool setPhysicalFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    if (!mixable) return setExclFormat(dev, rate, bits ? bits : 32, bits == 0 || bits == 32, now, err);
    DeviceInfo i = deviceInfo(dev); now = i.physicalFormat;
    if (exclOf(dev).on) { err = "exclusive use is on: Windows does not mix this device"; return false; }
    if (i.rate == rate && (bits == 32 || bits == 0)) return true;
    err = "shared mode uses the format Windows mixes in"; return false;
}
int deepestIntegerBits(uint32_t dev, double rate, bool mixable) {
    if (mixable || isCapture(dev)) return 0;   // Windows mixes in float only; integer means exclusive
    ComInit ci; Com<IMMDevice> d; Com<IAudioClient> c; if (!deviceOf(dev, d) || !clientOf(d.p, c)) return 0;
    for (int b : {32, 24, 16}) { WAVEFORMATEXTENSIBLE x; Fmt f; if (exFind(d.p, c.p, rate, b, false, x, f)) return b; }
    return 0;
}
bool setIntegerFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    if (mixable) { now = deviceInfo(dev).physicalFormat; err = "Windows mixes in 32-bit float; integer formats need exclusive use"; return false; }
    return setExclFormat(dev, rate, bits, false, now, err);
}
bool getVolume(uint32_t dev, double& v) {
    ComInit ci; Com<IMMDevice> d; Com<IAudioEndpointVolume> vol; float s = 0;
    if (!deviceOf(dev, d) || !volumeOf(d.p, vol) || FAILED(vol->GetMasterVolumeLevelScalar(&s))) return false;
    v = s; return true;
}
bool setVolume(uint32_t dev, double v, std::string& err) {
    ComInit ci; Com<IMMDevice> d; Com<IAudioEndpointVolume> vol;
    if (!deviceOf(dev, d) || !volumeOf(d.p, vol)) { err = "this device has no volume"; return false; }
    HRESULT h = vol->SetMasterVolumeLevelScalar((float)std::max(0.0, std::min(1.0, v)), nullptr);
    if (FAILED(h)) { err = "error " + hrText(h); return false; }
    return true;
}
bool getMute(uint32_t dev, bool& m) {
    ComInit ci; Com<IMMDevice> d; Com<IAudioEndpointVolume> vol; BOOL b = FALSE;
    if (!deviceOf(dev, d) || !volumeOf(d.p, vol) || FAILED(vol->GetMute(&b))) return false;
    m = b != FALSE; return true;
}
bool setMute(uint32_t dev, bool m) {
    ComInit ci; Com<IMMDevice> d; Com<IAudioEndpointVolume> vol;
    return deviceOf(dev, d) && volumeOf(d.p, vol) && SUCCEEDED(vol->SetMute(m ? TRUE : FALSE, nullptr));
}
std::string virtualFormatText(uint32_t dev) { return deviceInfo(dev).physicalFormat; }
std::string nullExternal(const std::string&, double, uint32_t) { return "this engine plays on real devices (WASAPI), not the null device"; }

// ---- the watcher: system callbacks are queued and delivered on the watcher's own thread ------------------
namespace {
struct Events {
    std::mutex m; std::condition_variable cv; std::deque<std::pair<std::string, uint32_t>> q; bool run = false; std::thread t;
    Watcher* w = nullptr;
} gEv;
void post(const char* what, uint32_t dev) {
    std::lock_guard<std::mutex> g(gEv.m);
    if (!gEv.run) return;
    gEv.q.emplace_back(what, dev); gEv.cv.notify_one();
}
uint32_t knownId(LPCWSTR eid) {   // only endpoints the engine has seen get a number here; others count as "devices"
    if (!eid) return 0;
    std::lock_guard<std::mutex> g(gIdLock);
    for (size_t i = 0; i < gIds.size(); i++) if (gIds[i] == eid) return (uint32_t)i + 1;
    return 0;
}
struct Notify final : IMMNotificationClient {
    std::atomic<ULONG> refs{1};
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --refs; if (!r) delete this; return r; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** p) override {
        if (IsEqualGUID(id, kIID_Unknown) || IsEqualGUID(id, kIID_Notify)) { *p = (IMMNotificationClient*)this; AddRef(); return S_OK; }
        *p = nullptr; return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR eid, DWORD st) override {
        uint32_t id = knownId(eid); if (id && st != DEVICE_STATE_ACTIVE) { gGoneTick++; post("alive", id); }
        post("devices", 0); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { post("devices", 0); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR eid) override { if (knownId(eid)) gGoneTick++; post("devices", 0); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && role == eConsole) post("default-output", 0);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR eid, const PROPERTYKEY key) override {
        if (IsEqualGUID(key.fmtid, kDeviceFormat.fmtid) && key.pid == kDeviceFormat.pid) { uint32_t id = knownId(eid); if (id) { post("format", id); post("rate", id); } }
        return S_OK;
    }
};
struct VolCb final : IAudioEndpointVolumeCallback {
    std::atomic<ULONG> refs{1}; uint32_t dev = 0; std::atomic<int> lastMute{-1};
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --refs; if (!r) delete this; return r; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** p) override {
        if (IsEqualGUID(id, kIID_Unknown) || IsEqualGUID(id, kIID_VolCb)) { *p = (IAudioEndpointVolumeCallback*)this; AddRef(); return S_OK; }
        *p = nullptr; return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA d) override {
        if (!d) return S_OK;
        int m = d->bMuted ? 1 : 0; int was = lastMute.exchange(m);
        if (was != -1 && was != m) post("mute", dev); else post("volume", dev);
        return S_OK;
    }
};
struct WatchCom {   // the system registrations, owned by the watcher's thread
    Com<IMMDeviceEnumerator> e; Notify* n = nullptr; Com<IAudioEndpointVolume> vol; VolCb* vcb = nullptr; uint32_t volDev = 0;
};
}  // namespace

void Watcher::start(WatchFn f, void* u) {
    fn = f; user = u; system = true;
    std::lock_guard<std::mutex> g(gEv.m);
    if (gEv.run) return;
    gEv.run = true; gEv.w = this;
    gEv.t = std::thread([] {
        ComInit ci; WatchCom wc;
        if (enumerator(wc.e)) { wc.n = new Notify(); if (FAILED(wc.e->RegisterEndpointNotificationCallback(wc.n))) { wc.n->Release(); wc.n = nullptr; } }
        auto follow = [&](uint32_t d) {   // the volume callback follows the watched device
            if (d == wc.volDev) return;
            if (wc.vol && wc.vcb) wc.vol->UnregisterControlChangeNotify(wc.vcb);
            if (wc.vcb) { wc.vcb->Release(); wc.vcb = nullptr; }
            wc.vol.reset(); wc.volDev = d;
            Com<IMMDevice> dv;
            if (d && deviceOf(d, dv) && volumeOf(dv.p, wc.vol)) {
                wc.vcb = new VolCb(); wc.vcb->dev = d;
                if (FAILED(wc.vol->RegisterControlChangeNotify(wc.vcb))) { wc.vcb->Release(); wc.vcb = nullptr; }
            }
        };
        std::unique_lock<std::mutex> lk(gEv.m);
        while (gEv.run) {
            gEv.cv.wait_for(lk, std::chrono::milliseconds(250), [] { return !gEv.run || !gEv.q.empty(); });
            uint32_t wd = gEv.w ? gEv.w->dev : 0;
            lk.unlock(); follow(wd); lk.lock();
            while (!gEv.q.empty()) {
                auto e = gEv.q.front(); gEv.q.pop_front();
                Watcher* w = gEv.w; uint32_t d2 = w ? w->dev : 0; lk.unlock();
                if (w && w->fn && (e.second == 0 || e.second == d2 || e.first == "devices" || e.first == "default-output")) w->fn(w->user, e.first.c_str(), e.second);
                lk.lock();
            }
        }
        lk.unlock();
        follow(0);
        if (wc.n) { wc.e->UnregisterEndpointNotificationCallback(wc.n); wc.n->Release(); }
    });
}
void Watcher::watchDevice(uint32_t d) { std::lock_guard<std::mutex> g(gEv.m); dev = d; gEv.cv.notify_one(); }
void Watcher::stop() {
    { std::lock_guard<std::mutex> g(gEv.m); if (!gEv.run) return; gEv.run = false; gEv.cv.notify_all(); }
    if (gEv.t.joinable()) gEv.t.join();
    gEv.q.clear(); gEv.w = nullptr;
}

// ---- the streams: an event-driven thread each, in the "Pro Audio" MMCSS class ------------------------------
namespace {
struct Run { std::thread t; std::atomic<bool> run{false}; HANDLE ev = nullptr; };
std::mutex gRunLock;
std::map<const void*, std::unique_ptr<Run>> gRuns;
Run* runFor(const void* s, bool make) {
    std::lock_guard<std::mutex> g(gRunLock);
    auto it = gRuns.find(s); if (it != gRuns.end()) return it->second.get();
    if (!make) return nullptr;
    Run* r = new Run(); gRuns[s].reset(r); return r;
}
void stopRun(const void* s) {
    Run* r = runFor(s, false); if (!r || !r->run.load()) return;
    r->run = false; if (r->ev) SetEvent(r->ev);
    if (r->t.joinable()) r->t.join();
    if (r->ev) { CloseHandle(r->ev); r->ev = nullptr; }
}
struct Mmcss { HANDLE h = nullptr; DWORD task = 0; Mmcss() { h = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task); if (h) AvSetMmThreadPriority(h, AVRT_PRIORITY_HIGH); } ~Mmcss() { if (h) AvRevertMmThreadCharacteristics(h); } };
// opens the device's client in shared, event-driven mode; with IAudioClient3 at the wished period when there is one
bool openClient(uint32_t dev, bool capture, Com<IAudioClient>& c, Fmt& f, HANDLE ev, uint32_t& period, std::string& err) {
    Com<IMMDevice> d; if (!deviceOf(dev, d)) { err = "no such device"; return false; }
    if (isCapture(dev) != capture) { err = capture ? "this device has no inputs" : "this device has no outputs"; return false; }
    WAVEFORMATEX* w = nullptr; HRESULT h;
    uint32_t want = 0; { std::lock_guard<std::mutex> g(gIdLock); auto it = gWantBuf.find(dev); if (it != gWantBuf.end()) want = it->second; }
    Excl ex = capture ? Excl() : exclOf(dev);
    if (ex.on) {   // task NB N3 W3: exclusive, event driven: buffer duration = period, the device's own format, no fallback
        if (FAILED(h = d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put()))) { err = "cannot open the device (" + hrText(h) + ")"; return false; }
        WAVEFORMATEXTENSIBLE x;
        if (!exFind(d.p, c.p, ex.rate, ex.bits, ex.isFloat, x, f)) { err = "the device takes no exclusive format at " + jnum(ex.rate) + " Hz"; return false; }
        REFERENCE_TIME dp = 0, mp = 0; c->GetDevicePeriod(&dp, &mp);
        REFERENCE_TIME per = want ? (REFERENCE_TIME)(want * 1e7 / f.rate + 0.5) : dp;
        if (per < mp) per = mp;
        h = c->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, per, per, (WAVEFORMATEX*)&x, nullptr);
        if (h == (HRESULT)AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED) {   // Windows' documented answer: the aligned size, a new client
            UINT32 n = 0; c->GetBufferSize(&n); c.reset();
            per = (REFERENCE_TIME)(n * 1e7 / f.rate + 0.5);
            if (FAILED(h = d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put()))) { err = "cannot open the device (" + hrText(h) + ")"; return false; }
            h = c->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, per, per, (WAVEFORMATEX*)&x, nullptr);
        }
        if (FAILED(h)) {
            err = h == (HRESULT)AUDCLNT_E_DEVICE_IN_USE ? "another program is using the device, so exclusive use is not possible now"
                : h == (HRESULT)AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED ? "Windows' Sound settings do not allow exclusive use of this device (Properties, Advanced: \u201cAllow applications to take exclusive control\u201d)"
                : h == (HRESULT)AUDCLNT_E_UNSUPPORTED_FORMAT ? "the device refused the exclusive format " + fmtText(f, true)
                : "cannot start the device in exclusive mode";
            err += " (" + hrText(h) + ")"; c.reset(); return false;
        }
        if (FAILED(h = c->SetEventHandle(ev))) { err = "the device takes no event (" + hrText(h) + ")"; return false; }
        UINT32 n = 0; c->GetBufferSize(&n); period = n;
        return true;
    }
    Com<IAudioClient3> c3; period = 0;
    if (!capture && want && SUCCEEDED(d->Activate(kIID_Client3, CLSCTX_ALL, nullptr, (void**)c3.put())) && SUCCEEDED(c3->GetMixFormat(&w)) && w) {
        h = c3->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK, want, w, nullptr);
        CoTaskMemFree(w); w = nullptr;
        if (SUCCEEDED(h)) { period = want; c3->QueryInterface(kIID_Client, (void**)c.put()); }
    }
    if (!c) {
        if (FAILED(h = d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put()))) { err = "cannot open the device (" + hrText(h) + ")"; return false; }
        if (FAILED(h = c->GetMixFormat(&w)) || !w) { err = "the device gives no format (" + hrText(h) + ")"; return false; }
        h = c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, w, nullptr);
        CoTaskMemFree(w);
        if (FAILED(h)) { err = (h == (HRESULT)AUDCLNT_E_DEVICE_IN_USE ? std::string("another program uses the device exclusively") : "cannot start the device") + " (" + hrText(h) + ")"; return false; }
    }
    if (!mixFormat(c.p, f)) { err = "the device gives no format"; return false; }
    if (FAILED(h = c->SetEventHandle(ev))) { err = "the device takes no event (" + hrText(h) + ")"; return false; }
    if (!period) { REFERENCE_TIME dp = 0, mp = 0; if (SUCCEEDED(c->GetDevicePeriod(&dp, &mp))) period = (uint32_t)(dp * f.rate / 1e7 + 0.5); }
    return true;
}
}  // namespace

bool OutputStream::start(uint32_t device, RenderFn f, void* u, std::string& err) {
    stop();
    dev = device; fn = f; user = u;
    for (auto& s : scratch) s.assign(8192, 0.f);
    Run* r = runFor(this, true);
    r->ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!r->ev) { err = "no event"; return false; }
    auto ready = std::make_shared<std::promise<std::string>>(); std::future<std::string> res = ready->get_future();
    r->run = true;
    OutputStream* self = this;
    r->t = std::thread([self, r, ready] {
        ComInit ci; Mmcss mm;
        Com<IAudioClient> c; Fmt fm; uint32_t period = 0; std::string e;
        if (!openClient(self->dev, false, c, fm, r->ev, period, e)) { r->run = false; ready->set_value(e); return; }
        Com<IAudioRenderClient> rc; UINT32 cap = 0;
        if (FAILED(c->GetService(kIID_Render, (void**)rc.put())) || FAILED(c->GetBufferSize(&cap))) { r->run = false; ready->set_value("the device gives no render buffer"); return; }
        self->vFloat = fm.isFloat; self->vBits = fm.bits; self->vBytes = fm.bytes; self->vAlignedHigh = true; self->vBigEndian = false;
        const bool excl = exclOf(self->dev).on;   // task NB N3 W3
        self->formatText = fmtText(fm, excl);
        for (auto& v : self->scratch) if (v.size() < cap) v.assign(cap, 0.f);   // exclusive writes the whole buffer at once
        SampleFormat sf; sf.isFloat = fm.isFloat; sf.bits = fm.bits; sf.bytes = fm.bytes; sf.alignedHigh = true;
        BYTE* buf = nullptr;   // the first buffer is silence, so the device starts on a full buffer
        if (SUCCEEDED(rc->GetBuffer(cap, &buf))) rc->ReleaseBuffer(cap, AUDCLNT_BUFFERFLAGS_SILENT);
        if (FAILED(c->Start())) { r->run = false; ready->set_value("the device does not start"); return; }
        ready->set_value("");
        float* ch[2] = { self->scratch[0].data(), self->scratch[1].data() };
        const UINT32 chunk = (UINT32)self->scratch[0].size();
        Dither dth;
        while (r->run.load()) {
            DWORD w = WaitForSingleObject(r->ev, 200);
            if (!r->run.load()) break;
            UINT32 pad = 0; HRESULT h = c->GetCurrentPadding(&pad);
            if (h == (HRESULT)AUDCLNT_E_DEVICE_INVALIDATED) { gGoneTick++; post("alive", self->dev); break; }   // unplugged: this thread stops, as the HAL's IOProc would
            if (FAILED(h)) continue;
            if (w == WAIT_TIMEOUT || (!excl && pad == 0)) self->overloads++;   // the device ran dry before it was fed
            UINT32 avail = excl ? cap : cap - pad;   // exclusive: each event asks for one whole buffer
            while (avail > 0 && r->run.load()) {
                UINT32 n = std::min(avail, chunk);
                if (FAILED(rc->GetBuffer(n, &buf))) break;
                auto t0 = std::chrono::steady_clock::now();
                self->fn(self->user, ch, 2, (int)n);
                uint64_t ns = (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
                self->callbacks++; self->framesTotal += n; self->sumNs += ns;
                if (ns > self->worstNs.load()) self->worstNs = ns;
                if (n < self->minFrames.load()) self->minFrames = n;
                if (n > self->maxFrames.load()) self->maxFrames = n;
                // left and right on the first two channels, the others silent; a mono device gets the left
                memset(buf, 0, (size_t)n * fm.block);
                dth.s = self->ditherState;
                const int c0 = outFirst(fm.channels);   // the chosen pair of outputs
                for (int k = 0; k < std::min(2, fm.channels); k++)
                    writeChannel(ch[k], (int)n, buf + (size_t)(c0 + k) * fm.bytes, fm.block, sf, (!fm.isFloat && fm.bits <= 16 && self->dither16) ? &dth : nullptr);
                self->ditherState = dth.s;
                rc->ReleaseBuffer(n, 0);
                avail -= n;
            }
        }
        c->Stop();
    });
    std::string e = res.get();
    if (!e.empty()) { if (r->t.joinable()) r->t.join(); CloseHandle(r->ev); r->ev = nullptr; err = e; running = false; return false; }
    running = true; return true;
}
void OutputStream::stop() { stopRun(this); running = false; }

// task NGP8 (rec.computer): the default output as a capture (loopback, shared mode, event driven: Windows 10 and later)
static bool openLoopback(Com<IAudioClient>& c, Fmt& f, HANDLE ev, uint32_t& period, std::string& err) {
    const uint32_t out = defaultOutputDevice();
    Com<IMMDevice> d; if (!out || !deviceOf(out, d)) { err = "no output to record from"; return false; }
    WAVEFORMATEX* w = nullptr; HRESULT h;
    if (FAILED(h = d->Activate(kIID_Client, CLSCTX_ALL, nullptr, (void**)c.put()))) { err = "cannot open the output (" + hrText(h) + ")"; return false; }
    if (FAILED(h = c->GetMixFormat(&w)) || !w) { err = "the output gives no format (" + hrText(h) + ")"; return false; }
    h = c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, w, nullptr);
    CoTaskMemFree(w);
    if (FAILED(h)) { err = "Windows does not record the computer's sound here (" + hrText(h) + ")"; return false; }
    if (!mixFormat(c.p, f)) { err = "the output gives no format"; return false; }
    if (FAILED(h = c->SetEventHandle(ev))) { err = "the output takes no event (" + hrText(h) + ")"; return false; }
    UINT32 n = 0; c->GetBufferSize(&n); period = n;
    return true;
}
bool InputStream::start(uint32_t device, InputFn f, void* u, std::string& err) {
    stop();
    dev = device; fn = f; user = u;
    Run* r = runFor(this, true);
    r->ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!r->ev) { err = "no event"; return false; }
    auto ready = std::make_shared<std::promise<std::string>>(); std::future<std::string> res = ready->get_future();
    r->run = true;
    InputStream* self = this;
    r->t = std::thread([self, r, ready] {
        ComInit ci; Mmcss mm;
        Com<IAudioClient> c; Fmt fm; uint32_t period = 0; std::string e;
        if (self->dev == kComputerAudioDevice) { if (!openLoopback(c, fm, r->ev, period, e)) { r->run = false; ready->set_value(e); return; } }   // task NGP8
        else if (!openClient(self->dev, true, c, fm, r->ev, period, e)) { r->run = false; ready->set_value(e); return; }
        Com<IAudioCaptureClient> cc;
        if (FAILED(c->GetService(kIID_Capture, (void**)cc.put()))) { r->run = false; ready->set_value("the device gives no capture buffer"); return; }
        REFERENCE_TIME lat = 0; c->GetStreamLatency(&lat);
        self->channels = std::max(1, fm.channels); self->rate = fm.rate;
        self->latencyFrames = period + (uint32_t)(lat * fm.rate / 1e7 + 0.5);
        const size_t cap = 16384;
        self->scratch.assign(cap * (size_t)self->channels, 0.f); self->ptrs.resize((size_t)self->channels);
        for (int k = 0; k < self->channels; k++) self->ptrs[(size_t)k] = self->scratch.data() + cap * (size_t)k;
        if (FAILED(c->Start())) { r->run = false; ready->set_value("the device does not start"); return; }
        ready->set_value("");
        while (r->run.load()) {
            WaitForSingleObject(r->ev, 200);
            if (!r->run.load()) break;
            for (;;) {
                BYTE* data = nullptr; UINT32 n = 0; DWORD flags = 0;
                HRESULT h = cc->GetBuffer(&data, &n, &flags, nullptr, nullptr);
                if (h == (HRESULT)AUDCLNT_E_DEVICE_INVALIDATED) { gGoneTick++; post("alive", self->dev); r->run = false; break; }
                if (h != S_OK || n == 0) break;   // AUDCLNT_S_BUFFER_EMPTY: until the next event
                UINT32 m = (UINT32)std::min<size_t>(n, cap);
                for (int k = 0; k < self->channels; k++) {
                    float* o = self->scratch.data() + cap * (size_t)k;
                    if (flags & AUDCLNT_BUFFERFLAGS_SILENT) { std::fill(o, o + m, 0.f); continue; }
                    for (UINT32 i = 0; i < m; i++) {
                        const BYTE* p = data + (size_t)i * fm.block + (size_t)k * fm.bytes;
                        if (fm.isFloat) { float x; memcpy(&x, p, 4); o[i] = x; }
                        else { uint32_t v = 0; for (int b = 0; b < fm.bytes; b++) v |= (uint32_t)p[b] << (8 * b); int32_t s = (int32_t)(v << (32 - 8 * fm.bytes)); o[i] = (float)((double)s / 2147483648.0); }
                    }
                }
                cc->ReleaseBuffer(n);
                if (self->fn) self->fn(self->user, (const float* const*)self->ptrs.data(), self->channels, (int)m);
                self->callbacks++; self->framesTotal += m;
            }
        }
        c->Stop();
    });
    std::string e = res.get();
    if (!e.empty()) { if (r->t.joinable()) r->t.join(); CloseHandle(r->ev); r->ev = nullptr; err = e; running = false; return false; }
    running = true; return true;
}
void InputStream::stop() { stopRun(this); running = false; }

namespace {
struct Rec { std::mutex m; std::vector<float>* out; int ch = 0; };
void recFn(void* u, const float* const* in, int channels, int frames) {
    Rec* r = (Rec*)u; std::lock_guard<std::mutex> g(r->m);
    for (int i = 0; i < frames; i++) { r->out->push_back(in[0][i]); r->out->push_back(in[channels > 1 ? 1 : 0][i]); }
}
}  // namespace
bool recordInput(uint32_t dev, double seconds, std::vector<float>& interleaved, double& rate, std::string& err) {
    interleaved.clear(); Rec r; r.out = &interleaved;
    InputStream s; if (!s.start(dev, recFn, &r, err)) return false;
    rate = s.rate;
    std::this_thread::sleep_for(std::chrono::milliseconds((int)(seconds * 1000)));
    s.stop(); return true;
}

// ---- the playback thread joins the "Pro Audio" class (Windows' counterpart of the Mac's audio workgroup) ------
bool joinDeviceWorkgroup(uint32_t dev, double, WorkgroupJoin& j, std::string& why) {
    if (j.joined) leaveDeviceWorkgroup(j);
    j.realtime = false;
    { ComInit ci; Com<IMMDevice> d; if (!deviceOf(dev, d)) { why = "no device"; return false; } }
    DWORD task = 0; HANDLE h = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
    if (!h) { why = "MMCSS refused (" + std::to_string((unsigned long)GetLastError()) + ")"; return false; }
    AvSetMmThreadPriority(h, AVRT_PRIORITY_HIGH);
    uint32_t tick = gGoneTick.load(); memcpy(j.token, &tick, sizeof tick);
    j.wg = h; j.dev = dev; j.joined = true; j.realtime = true; why.clear(); return true;
}
void leaveDeviceWorkgroup(WorkgroupJoin& j) { if (j.wg) AvRevertMmThreadCharacteristics((HANDLE)j.wg); j.joined = false; j.wg = nullptr; }
bool workgroupCancelled(const WorkgroupJoin& j) {   // an endpoint went away since the join: check (rarely) whether it was ours
    if (!j.joined) return false;
    uint32_t tick; memcpy(&tick, j.token, sizeof tick);
    if (tick == gGoneTick.load()) return false;
    ComInit ci; Com<IMMDevice> d; return !deviceOf(j.dev, d);
}

}  // namespace al
#endif  // _WIN32 && AL_WASAPI (task NB N3 W2)
