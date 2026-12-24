// Core Audio (HAL) device list and output stream. Task NM1. Uses the HAL directly (AudioObject properties and
// an IOProc on the device), the lowest public level: the same level that gives exclusive use, the device's
// real formats and its own buffer size.
#ifdef __APPLE__
#include "coreaudio.h"
#include "json.h"
#include "../engine/sample_convert.h"
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include <mach/mach.h>
#include <mach/thread_policy.h>
#include <os/workgroup.h>
#include <pthread.h>
#include <dlfcn.h>
#include <unistd.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <algorithm>
#include <cstring>
#include <unistd.h>

namespace al {

static AudioObjectPropertyAddress addr(AudioObjectPropertySelector s, AudioObjectPropertyScope sc = kAudioObjectPropertyScopeGlobal, UInt32 el = kAudioObjectPropertyElementMain) {
    AudioObjectPropertyAddress a = {s, sc, el};
    return a;
}
static bool has(AudioObjectID id, AudioObjectPropertyAddress a) { return AudioObjectHasProperty(id, &a); }
static bool settable(AudioObjectID id, AudioObjectPropertyAddress a) {
    Boolean s = false;
    if (!AudioObjectHasProperty(id, &a)) return false;
    return AudioObjectIsPropertySettable(id, &a, &s) == noErr && s;
}
template <class T> static bool get(AudioObjectID id, AudioObjectPropertyAddress a, T& v) {
    UInt32 sz = sizeof(T);
    if (!AudioObjectHasProperty(id, &a)) return false;
    return AudioObjectGetPropertyData(id, &a, 0, nullptr, &sz, &v) == noErr;
}
static std::vector<uint8_t> getBytes(AudioObjectID id, AudioObjectPropertyAddress a) {
    std::vector<uint8_t> b;
    UInt32 sz = 0;
    if (!AudioObjectHasProperty(id, &a)) return b;
    if (AudioObjectGetPropertyDataSize(id, &a, 0, nullptr, &sz) != noErr || !sz) return b;
    b.resize(sz);
    if (AudioObjectGetPropertyData(id, &a, 0, nullptr, &sz, b.data()) != noErr) b.clear(); else b.resize(sz);
    return b;
}
static std::string str(AudioObjectID id, AudioObjectPropertyAddress a) {
    CFStringRef s = nullptr;
    if (!get(id, a, s) || !s) return "";
    char buf[512] = {0};
    CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8);
    CFRelease(s);
    return buf;
}
static std::string transportName(UInt32 t) {
    switch (t) {
        case kAudioDeviceTransportTypeBuiltIn: return "built-in";
        case kAudioDeviceTransportTypeUSB: return "USB";
        case kAudioDeviceTransportTypeBluetooth: return "Bluetooth";
        case kAudioDeviceTransportTypeBluetoothLE: return "Bluetooth LE";
        case kAudioDeviceTransportTypeHDMI: return "HDMI";
        case kAudioDeviceTransportTypeDisplayPort: return "DisplayPort";
        case kAudioDeviceTransportTypeAirPlay: return "AirPlay";
        case kAudioDeviceTransportTypeThunderbolt: return "Thunderbolt";
        case kAudioDeviceTransportTypeFireWire: return "FireWire";
        case kAudioDeviceTransportTypePCI: return "PCI";
        case kAudioDeviceTransportTypeAggregate: return "aggregate";
        case kAudioDeviceTransportTypeVirtual: return "virtual";
        case kAudioDeviceTransportTypeAVB: return "AVB";
        default: {
            char c[5] = {(char)(t >> 24), (char)(t >> 16), (char)(t >> 8), (char)t, 0};
            return t ? std::string(c) : "unknown";
        }
    }
}
static int channels(AudioObjectID id, AudioObjectPropertyScope sc) {
    auto b = getBytes(id, addr(kAudioDevicePropertyStreamConfiguration, sc));
    if (b.size() < sizeof(UInt32)) return 0;
    const AudioBufferList* l = (const AudioBufferList*)b.data();
    int n = 0;
    for (UInt32 i = 0; i < l->mNumberBuffers; i++) n += (int)l->mBuffers[i].mNumberChannels;
    return n;
}
static std::string fmtName(const AudioStreamBasicDescription& f) {
    char b[160];
    const char* kind = f.mFormatID != kAudioFormatLinearPCM ? "not PCM" : (f.mFormatFlags & kAudioFormatFlagIsFloat) ? "float" : "integer";
    snprintf(b, sizeof b, "%u-bit %s, %u ch, %.0f Hz, %s", (unsigned)f.mBitsPerChannel, kind, (unsigned)f.mChannelsPerFrame, f.mSampleRate,
             (f.mFormatFlags & kAudioFormatFlagIsNonMixable) ? "not mixable (exclusive format)" : "mixable");
    return b;
}

uint32_t defaultOutputDevice() {
    AudioObjectID d = kAudioObjectUnknown;
    get(kAudioObjectSystemObject, addr(kAudioHardwarePropertyDefaultOutputDevice), d);
    return d;
}

// everything about one device
static DeviceInfo infoOf(AudioObjectID id, AudioObjectID defOut, AudioObjectID defIn) {
    DeviceInfo d;
    d.id = id;
    d.name = str(id, addr(kAudioObjectPropertyName));
    d.manufacturer = str(id, addr(kAudioObjectPropertyManufacturer));
    d.uid = str(id, addr(kAudioDevicePropertyDeviceUID));
    UInt32 t = 0; get(id, addr(kAudioDevicePropertyTransportType), t); d.transport = transportName(t);
    const AudioObjectPropertyScope O = kAudioObjectPropertyScopeOutput, I = kAudioObjectPropertyScopeInput;
    d.outChannels = channels(id, O); d.inChannels = channels(id, I);
    Float64 r = 0; get(id, addr(kAudioDevicePropertyNominalSampleRate), r); d.rate = r;
    d.rateSettable = settable(id, addr(kAudioDevicePropertyNominalSampleRate));
    auto rb = getBytes(id, addr(kAudioDevicePropertyAvailableNominalSampleRates));
    const AudioValueRange* vr = (const AudioValueRange*)rb.data();
    for (size_t k = 0; k < rb.size() / sizeof(AudioValueRange); k++) {
        if (vr[k].mMinimum == vr[k].mMaximum) d.rates.push_back(vr[k].mMinimum);
        else d.rateRanges.push_back({vr[k].mMinimum, vr[k].mMaximum});
    }
    UInt32 u = 0;
    if (get(id, addr(kAudioDevicePropertyBufferFrameSize), u)) d.buffer = u;
    d.bufferSettable = settable(id, addr(kAudioDevicePropertyBufferFrameSize));
    AudioValueRange br = {0, 0};
    if (get(id, addr(kAudioDevicePropertyBufferFrameSizeRange), br)) { d.bufferMin = (uint32_t)br.mMinimum; d.bufferMax = (uint32_t)br.mMaximum; }
    const AudioObjectPropertyScope S = d.outChannels ? O : I;
    if (get(id, addr(kAudioDevicePropertyLatency, S), u)) d.latency = u;
    if (get(id, addr(kAudioDevicePropertySafetyOffset, S), u)) d.safetyOffset = u;
    // volume: on the main element, or per channel (1 and 2)
    if (d.outChannels) {
        Float32 v = 0;
        if (has(id, addr(kAudioDevicePropertyVolumeScalar, O, kAudioObjectPropertyElementMain))) {
            d.hasVolume = true; d.volumeWhere = "main";
            d.volumeSettable = settable(id, addr(kAudioDevicePropertyVolumeScalar, O, kAudioObjectPropertyElementMain));
            if (get(id, addr(kAudioDevicePropertyVolumeScalar, O, kAudioObjectPropertyElementMain), v)) d.volume = v;
        } else if (has(id, addr(kAudioDevicePropertyVolumeScalar, O, 1))) {
            d.hasVolume = true; d.volumeWhere = "channels 1+2";
            d.volumeSettable = settable(id, addr(kAudioDevicePropertyVolumeScalar, O, 1));
            if (get(id, addr(kAudioDevicePropertyVolumeScalar, O, 1), v)) d.volume = v;
        }
        d.hasMute = has(id, addr(kAudioDevicePropertyMute, O, kAudioObjectPropertyElementMain)) || has(id, addr(kAudioDevicePropertyMute, O, 1));
        auto sb = getBytes(id, addr(kAudioDevicePropertyStreams, O));
        if (sb.size() >= sizeof(AudioStreamID)) {
            AudioStreamID st = *(const AudioStreamID*)sb.data();
            AudioStreamBasicDescription f = {};
            if (get(st, addr(kAudioStreamPropertyPhysicalFormat), f)) d.physicalFormat = fmtName(f);
            auto fb = getBytes(st, addr(kAudioStreamPropertyAvailablePhysicalFormats));
            d.physicalFormats = (int)(fb.size() / sizeof(AudioStreamRangedDescription));
            if (get(st, addr(kAudioStreamPropertyLatency), u)) d.streamLatency = u;
        }
    }
    pid_t hp = -1;
    if (get(id, addr(kAudioDevicePropertyHogMode), hp)) d.hogPid = (int)hp;
    d.hogSettable = settable(id, addr(kAudioDevicePropertyHogMode));
    d.isDefaultOutput = id == defOut; d.isDefaultInput = id == defIn;
    return d;
}
static std::vector<AudioObjectID> deviceIds() {
    auto b = getBytes(kAudioObjectSystemObject, addr(kAudioHardwarePropertyDevices));
    const AudioObjectID* ids = (const AudioObjectID*)b.data();
    return std::vector<AudioObjectID>(ids, ids + b.size() / sizeof(AudioObjectID));
}
static AudioObjectID defaultIn() { AudioObjectID d = kAudioObjectUnknown; get(kAudioObjectSystemObject, addr(kAudioHardwarePropertyDefaultInputDevice), d); return d; }

std::vector<DeviceInfo> listDevices() {
    deviceScans()++;
    std::vector<DeviceInfo> out;
    const AudioObjectID defOut = defaultOutputDevice(), defIn = defaultIn();
    for (AudioObjectID id : deviceIds()) out.push_back(infoOf(id, defOut, defIn));
    return out;
}
bool deviceThere(uint32_t dev) { for (AudioObjectID id : deviceIds()) if (id == dev) return true; return false; }
// only the device asked for: the others (virtual and Bluetooth ones answer slowly) are left alone
DeviceInfo deviceInfo(uint32_t dev) { return dev && deviceThere(dev) ? infoOf(dev, defaultOutputDevice(), defaultIn()) : DeviceInfo(); }
double deviceRate(uint32_t dev) { Float64 r = 0; return get(dev, addr(kAudioDevicePropertyNominalSampleRate), r) ? r : 0; }
uint32_t deviceBuffer(uint32_t dev) { UInt32 f = 0; return get(dev, addr(kAudioDevicePropertyBufferFrameSize), f) ? f : 0; }
int deviceOwner(uint32_t dev) { pid_t p = -1; return get(dev, addr(kAudioDevicePropertyHogMode), p) ? (int)p : -1; }

std::string deviceJson(const DeviceInfo& d) {
    std::string s = "{";
    s += "\"id\":" + std::to_string(d.id) + ",\"name\":" + jstr(d.name) + ",\"maker\":" + jstr(d.manufacturer) + ",\"uid\":" + jstr(d.uid) + ",\"transport\":" + jstr(d.transport);
    s += ",\"outChannels\":" + std::to_string(d.outChannels) + ",\"inChannels\":" + std::to_string(d.inChannels);
    s += ",\"defaultOutput\":" + std::string(d.isDefaultOutput ? "true" : "false") + ",\"defaultInput\":" + std::string(d.isDefaultInput ? "true" : "false");
    s += ",\"rate\":" + jnum(d.rate) + ",\"rateSettable\":" + (d.rateSettable ? "true" : "false") + ",\"rates\":[";
    for (size_t i = 0; i < d.rates.size(); i++) s += (i ? "," : "") + jnum(d.rates[i]);
    s += "],\"rateRanges\":[";
    for (size_t i = 0; i < d.rateRanges.size(); i++) s += std::string(i ? "," : "") + "[" + jnum(d.rateRanges[i].first) + "," + jnum(d.rateRanges[i].second) + "]";
    s += "],\"buffer\":" + std::to_string(d.buffer) + ",\"bufferMin\":" + std::to_string(d.bufferMin) + ",\"bufferMax\":" + std::to_string(d.bufferMax) + ",\"bufferSettable\":" + (d.bufferSettable ? "true" : "false");
    s += ",\"latencyFrames\":" + std::to_string(d.latency) + ",\"safetyOffsetFrames\":" + std::to_string(d.safetyOffset) + ",\"streamLatencyFrames\":" + std::to_string(d.streamLatency);
    s += ",\"hasVolume\":" + std::string(d.hasVolume ? "true" : "false") + ",\"volumeSettable\":" + (d.volumeSettable ? "true" : "false") + ",\"volumeWhere\":" + jstr(d.volumeWhere) + ",\"volume\":" + jnum(d.volume);
    s += ",\"hasMute\":" + std::string(d.hasMute ? "true" : "false");
    s += ",\"hogPid\":" + std::to_string(d.hogPid) + ",\"hogSettable\":" + (d.hogSettable ? "true" : "false");
    s += ",\"physicalFormat\":" + jstr(d.physicalFormat) + ",\"physicalFormats\":" + std::to_string(d.physicalFormats) + "}";
    return s;
}
std::string devicesJson(const std::vector<DeviceInfo>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? ",\n  " : "\n  ") + deviceJson(v[i]);
    return s + "\n]";
}

static std::string osErr(OSStatus e) {
    char c[5] = {(char)(e >> 24), (char)(e >> 16), (char)(e >> 8), (char)e, 0};
    bool printable = true;
    for (int i = 0; i < 4; i++) if (c[i] < 32 || c[i] > 126) printable = false;
    return printable ? std::string("'") + c + "'" : std::to_string((int)e);
}

bool setDeviceRate(uint32_t dev, double rate, double& now, std::string& err) {
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyNominalSampleRate);
    Float64 r = rate;
    OSStatus e = AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof r, &r);
    if (e != noErr) { err = "error " + osErr(e); }
    // the change is not instant: wait up to 2 seconds for the device to report it
    for (int i = 0; i < 40; i++) {
        Float64 g = 0; get(dev, a, g); now = g;
        if (g == rate) break;
        usleep(50000);
    }
    return e == noErr && now == rate;
}
bool setDeviceBuffer(uint32_t dev, uint32_t frames, uint32_t& now, std::string& err) {
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyBufferFrameSize);
    UInt32 f = frames;
    OSStatus e = AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof f, &f);
    if (e != noErr) err = "error " + osErr(e);
    UInt32 g = 0; get(dev, a, g); now = g;
    return e == noErr && g == frames;
}
bool setHog(uint32_t dev, bool take, int& ownerPid, std::string& err) {
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyHogMode);
    pid_t p = take ? getpid() : -1;
    OSStatus e = AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof p, &p);
    if (e != noErr) err = "error " + osErr(e);
    pid_t g = -1; get(dev, a, g); ownerPid = (int)g;
    return e == noErr && (take ? g == getpid() : g == -1);
}

static OSStatus ioProc(AudioObjectID, const AudioTimeStamp*, const AudioBufferList*, const AudioTimeStamp*, AudioBufferList* out, const AudioTimeStamp* outTime, void* ctx) {
    OutputStream* s = (OutputStream*)ctx;
    if (!out || !out->mNumberBuffers) return noErr;
    // frames in this cycle, from the first buffer
    const AudioBuffer& b0 = out->mBuffers[0];
    UInt32 nch0 = b0.mNumberChannels ? b0.mNumberChannels : 1;
    UInt32 frames = b0.mDataByteSize / ((s->vFloat ? (UInt32)sizeof(Float32) : (UInt32)s->vBytes) * nch0);
    if (outTime && (outTime->mFlags & kAudioTimeStampSampleTimeValid)) s->clock(outTime->mSampleTime, frames);
    if (frames > s->scratch[0].size()) frames = (UInt32)s->scratch[0].size();
    float* ch[2] = {s->scratch[0].data(), s->scratch[1].data()};
    uint64_t t0 = mach_absolute_time();
    s->fn(s->user, ch, 2, (int)frames);
    uint64_t dt = mach_absolute_time() - t0;
    static mach_timebase_info_data_t tb = {0, 0};
    if (!tb.denom) mach_timebase_info(&tb);
    uint64_t ns = dt * tb.numer / tb.denom;
    s->sumNs += ns;
    if (ns > s->worstNs) s->worstNs = ns;
    // the device's buffers: one interleaved buffer, or one buffer per channel / stream. Left and right go to
    // the chosen two channels (outPair), everything else is silence.
    UInt32 chanIndex = 0, all = 0;
    for (UInt32 i = 0; i < out->mNumberBuffers; i++) all += out->mBuffers[i].mNumberChannels ? out->mBuffers[i].mNumberChannels : 1;
    const UInt32 c0 = (UInt32)outFirst((int)all);   // the chosen pair of outputs
    for (UInt32 i = 0; i < out->mNumberBuffers; i++) {
        AudioBuffer& b = out->mBuffers[i];
        UInt32 nch = b.mNumberChannels ? b.mNumberChannels : 1;
        Float32* d = (Float32*)b.mData;
        UInt32 fr = b.mDataByteSize / (sizeof(Float32) * nch);
        if (!d) { chanIndex += nch; continue; }
        if (!s->vFloat) {
            // the device's own integer format: this program writes the bytes
            SampleFormat sf; sf.isFloat = false; sf.bits = s->vBits; sf.bytes = s->vBytes; sf.alignedHigh = s->vAlignedHigh; sf.bigEndian = s->vBigEndian;
            Dither dth; dth.s = s->ditherState;
            int stride = (int)(sf.bytes * nch);
            UInt32 fri = b.mDataByteSize / (UInt32)stride;
            memset(b.mData, 0, b.mDataByteSize);
            for (UInt32 c = 0; c < nch; c++, chanIndex++) {
                if (chanIndex >= c0 && chanIndex < c0 + 2) writeChannel(ch[chanIndex - c0], (int)(fri < frames ? fri : frames), (uint8_t*)b.mData + c * sf.bytes, stride, sf, (sf.bits <= 16 && s->dither16) ? &dth : nullptr);
            }
            s->ditherState = dth.s;
            continue;
        }
        for (UInt32 c = 0; c < nch; c++, chanIndex++) {
            if (chanIndex >= c0 && chanIndex < c0 + 2) { const float* src = ch[chanIndex - c0]; for (UInt32 k = 0; k < fr; k++) d[k * nch + c] = k < frames ? src[k] : 0.f; }
            else for (UInt32 k = 0; k < fr; k++) d[k * nch + c] = 0.f;
        }
    }
    s->callbacks++;
    s->framesTotal += frames;
    if (frames < s->minFrames) s->minFrames = frames;
    if (frames > s->maxFrames) s->maxFrames = frames;
    return noErr;
}
static OSStatus overloadListener(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void* ctx) {
    ((OutputStream*)ctx)->overloads++;
    return noErr;
}

bool OutputStream::start(uint32_t device, RenderFn f, void* u, std::string& err) {
    dev = device; fn = f; user = u; nextSample = -1;
    scratch[0].assign(16384, 0.f); scratch[1].assign(16384, 0.f);
    {   // which format does the system hand us for this device?
        vFloat = true; vBits = 32; vBytes = 4; vAlignedHigh = true; vBigEndian = false; formatText = "32-bit float";
        auto sb = getBytes(dev, addr(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput));
        if (sb.size() >= sizeof(AudioStreamID)) {
            AudioStreamID st = *(const AudioStreamID*)sb.data();
            AudioStreamBasicDescription f = {};
            if (get(st, addr(kAudioStreamPropertyVirtualFormat), f) && f.mFormatID == kAudioFormatLinearPCM && f.mChannelsPerFrame > 0) {
                vFloat = (f.mFormatFlags & kAudioFormatFlagIsFloat) != 0;
                vBits = (int)f.mBitsPerChannel;
                vBytes = (int)(f.mBytesPerFrame / f.mChannelsPerFrame);
                vAlignedHigh = (f.mFormatFlags & kAudioFormatFlagIsAlignedHigh) != 0 || (f.mFormatFlags & kAudioFormatFlagIsPacked) != 0;
                vBigEndian = (f.mFormatFlags & kAudioFormatFlagIsBigEndian) != 0;
                formatText = fmtName(f);
                if (!vFloat && (vBytes < 2 || vBytes > 4 || vBits < 8 || vBits > 32)) { err = "the device's format is not one this program can write: " + formatText; return false; }
                if (vFloat && vBytes != 4) { err = "the device's float format is not 32-bit: " + formatText; return false; }
            }
        }
    }
    AudioDeviceIOProcID pid = nullptr;
    OSStatus e = AudioDeviceCreateIOProcID(dev, ioProc, this, &pid);
    if (e != noErr || !pid) { err = "AudioDeviceCreateIOProcID: error " + osErr(e); return false; }
    procId = (void*)pid;
    AudioObjectPropertyAddress a = addr(kAudioDeviceProcessorOverload);
    AudioObjectAddPropertyListener(dev, &a, overloadListener, this);
    e = AudioDeviceStart(dev, pid);
    if (e != noErr) { err = "AudioDeviceStart: error " + osErr(e); AudioDeviceDestroyIOProcID(dev, pid); procId = nullptr; return false; }
    running = true;
    return true;
}
void OutputStream::stop() {
    if (!procId) return;
    AudioDeviceIOProcID pid = (AudioDeviceIOProcID)procId;
    AudioDeviceStop(dev, pid);
    AudioObjectPropertyAddress a = addr(kAudioDeviceProcessorOverload);
    AudioObjectRemovePropertyListener(dev, &a, overloadListener, this);
    AudioDeviceDestroyIOProcID(dev, pid);
    procId = nullptr; running = false;
}

// ---------------------------------------------------------------------------------------------------
// added for the engine (task NB-N1)

static AudioStreamID firstOutStream(uint32_t dev) {
    auto sb = getBytes(dev, addr(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput));
    return sb.size() >= sizeof(AudioStreamID) ? *(const AudioStreamID*)sb.data() : 0;
}
std::vector<PhysFormat> listPhysicalFormats(uint32_t dev) {
    std::vector<PhysFormat> v;
    AudioStreamID st = firstOutStream(dev);
    if (!st) return v;
    auto fb = getBytes(st, addr(kAudioStreamPropertyAvailablePhysicalFormats));
    const AudioStreamRangedDescription* r = (const AudioStreamRangedDescription*)fb.data();
    for (size_t i = 0; i < fb.size() / sizeof(AudioStreamRangedDescription); i++) {
        const AudioStreamBasicDescription& f = r[i].mFormat;
        if (f.mFormatID != kAudioFormatLinearPCM) continue;
        PhysFormat p; p.rate = f.mSampleRate ? f.mSampleRate : r[i].mSampleRateRange.mMinimum; p.bits = (int)f.mBitsPerChannel; p.channels = (int)f.mChannelsPerFrame;
        p.isFloat = (f.mFormatFlags & kAudioFormatFlagIsFloat) != 0; p.mixable = (f.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0;
        v.push_back(p);
    }
    return v;
}
bool setPhysicalFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    AudioStreamID st = firstOutStream(dev);
    if (!st) { err = "the device has no output stream"; return false; }
    auto fb = getBytes(st, addr(kAudioStreamPropertyAvailablePhysicalFormats));
    const AudioStreamRangedDescription* r = (const AudioStreamRangedDescription*)fb.data();
    const AudioStreamBasicDescription* pick = nullptr;
    for (size_t i = 0; i < fb.size() / sizeof(AudioStreamRangedDescription); i++) {
        const AudioStreamBasicDescription& f = r[i].mFormat;
        if (f.mFormatID != kAudioFormatLinearPCM) continue;
        bool mix = (f.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0;
        bool rateOk = f.mSampleRate == rate || (f.mSampleRate == 0 && rate >= r[i].mSampleRateRange.mMinimum && rate <= r[i].mSampleRateRange.mMaximum);
        if (rateOk && (int)f.mBitsPerChannel == bits && mix == mixable) { pick = &f; break; }
    }
    if (!pick) { err = "the device does not offer this format"; AudioStreamBasicDescription c = {}; if (get(st, addr(kAudioStreamPropertyPhysicalFormat), c)) now = fmtName(c); return false; }
    AudioStreamBasicDescription want = *pick; want.mSampleRate = rate;
    AudioObjectPropertyAddress a = addr(kAudioStreamPropertyPhysicalFormat);
    OSStatus e = AudioObjectSetPropertyData(st, &a, 0, nullptr, sizeof want, &want);
    if (e != noErr) err = "error " + osErr(e);
    AudioStreamBasicDescription c = {};
    for (int i = 0; i < 40; i++) {
        get(st, a, c);
        if (c.mSampleRate == rate && (int)c.mBitsPerChannel == bits && ((c.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0) == mixable) break;
        usleep(50000);
    }
    now = fmtName(c);
    return e == noErr && c.mSampleRate == rate && (int)c.mBitsPerChannel == bits && ((c.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0) == mixable;
}
// task NB-N1c: integer formats only, a format with a rate range counts when the rate is inside it
static bool intFmtMatches(const AudioStreamRangedDescription& r, double rate, bool mixable) {
    const AudioStreamBasicDescription& f = r.mFormat;
    if (f.mFormatID != kAudioFormatLinearPCM || (f.mFormatFlags & kAudioFormatFlagIsFloat)) return false;
    if (((f.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0) != mixable) return false;
    return f.mSampleRate == rate || (f.mSampleRate == 0 && rate >= r.mSampleRateRange.mMinimum && rate <= r.mSampleRateRange.mMaximum);
}
int deepestIntegerBits(uint32_t dev, double rate, bool mixable) {
    AudioStreamID st = firstOutStream(dev); if (!st) return 0;
    auto fb = getBytes(st, addr(kAudioStreamPropertyAvailablePhysicalFormats));
    const AudioStreamRangedDescription* r = (const AudioStreamRangedDescription*)fb.data();
    int best = 0;
    for (size_t i = 0; i < fb.size() / sizeof(AudioStreamRangedDescription); i++)
        if (intFmtMatches(r[i], rate, mixable) && (int)r[i].mFormat.mBitsPerChannel > best) best = (int)r[i].mFormat.mBitsPerChannel;
    return best;
}
bool setIntegerFormat(uint32_t dev, double rate, int bits, bool mixable, std::string& now, std::string& err) {
    AudioStreamID st = firstOutStream(dev);
    if (!st) { err = "the device has no output stream"; return false; }
    auto fb = getBytes(st, addr(kAudioStreamPropertyAvailablePhysicalFormats));
    const AudioStreamRangedDescription* r = (const AudioStreamRangedDescription*)fb.data();
    const AudioStreamBasicDescription* pick = nullptr;
    // of the matching ones, the widest container (24 bits packed in 3 bytes or in 4: the device's own first choice)
    for (size_t i = 0; i < fb.size() / sizeof(AudioStreamRangedDescription); i++)
        if (intFmtMatches(r[i], rate, mixable) && (int)r[i].mFormat.mBitsPerChannel == bits) { pick = &r[i].mFormat; break; }
    AudioObjectPropertyAddress a = addr(kAudioStreamPropertyPhysicalFormat);
    AudioStreamBasicDescription c = {};
    if (!pick) { err = "the device does not offer " + std::to_string(bits) + "-bit integer at this rate"; if (get(st, a, c)) now = fmtName(c); return false; }
    AudioStreamBasicDescription want = *pick; want.mSampleRate = rate;
    auto okNow = [&] { return c.mSampleRate == rate && (int)c.mBitsPerChannel == bits && !(c.mFormatFlags & kAudioFormatFlagIsFloat) && ((c.mFormatFlags & kAudioFormatFlagIsNonMixable) == 0) == mixable; };
    // task VKS: already on the wire: setting it again makes the device start over (an audible skip), so leave it alone
    if (get(st, a, c) && okNow() && c.mBytesPerFrame == want.mBytesPerFrame) { now = fmtName(c); return true; }
    OSStatus e = AudioObjectSetPropertyData(st, &a, 0, nullptr, sizeof want, &want);
    if (e != noErr) err = "error " + osErr(e);
    for (int i = 0; i < 40; i++) { get(st, a, c); if (okNow()) break; usleep(50000); }
    now = fmtName(c);
    return e == noErr && okNow();
}
static UInt32 volumeElement(uint32_t dev, bool& found) {
    const AudioObjectPropertyScope O = kAudioObjectPropertyScopeOutput;
    found = true;
    if (has(dev, addr(kAudioDevicePropertyVolumeScalar, O, kAudioObjectPropertyElementMain))) return kAudioObjectPropertyElementMain;
    if (has(dev, addr(kAudioDevicePropertyVolumeScalar, O, 1))) return 1;
    found = false; return 0;
}
bool getVolume(uint32_t dev, double& v) {
    bool f; UInt32 el = volumeElement(dev, f); if (!f) return false;
    Float32 x = 0; if (!get(dev, addr(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeOutput, el), x)) return false;
    v = x; return true;
}
bool setVolume(uint32_t dev, double v, std::string& err) {
    bool f; UInt32 el = volumeElement(dev, f); if (!f) { err = "this device has no volume the computer can set"; return false; }
    Float32 x = (Float32)(v < 0 ? 0 : v > 1 ? 1 : v);
    bool ok = true;
    for (UInt32 e = el; e <= (el == 1 ? 2u : el); e++) {      // per channel: both channels
        AudioObjectPropertyAddress a = addr(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeOutput, e);
        if (!AudioObjectHasProperty(dev, &a)) continue;
        OSStatus st = AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof x, &x);
        if (st != noErr) { ok = false; err = "error " + osErr(st); }
    }
    return ok;
}
bool getMute(uint32_t dev, bool& m) {
    UInt32 x = 0; const AudioObjectPropertyScope O = kAudioObjectPropertyScopeOutput;
    if (get(dev, addr(kAudioDevicePropertyMute, O, kAudioObjectPropertyElementMain), x) || get(dev, addr(kAudioDevicePropertyMute, O, 1), x)) { m = x != 0; return true; }
    return false;
}
bool setMute(uint32_t dev, bool m) {
    UInt32 x = m ? 1 : 0; bool any = false; const AudioObjectPropertyScope O = kAudioObjectPropertyScopeOutput;
    for (UInt32 e = 0; e <= 2; e++) {
        AudioObjectPropertyAddress a = addr(kAudioDevicePropertyMute, O, e);
        if (!AudioObjectHasProperty(dev, &a)) continue;
        if (AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof x, &x) == noErr) any = true;
    }
    return any;
}
uint32_t deviceByUid(const std::string& uid) { for (AudioObjectID id : deviceIds()) if (str(id, addr(kAudioDevicePropertyDeviceUID)) == uid) return id; return 0; }
std::string virtualFormatText(uint32_t dev) {
    AudioStreamID st = firstOutStream(dev); AudioStreamBasicDescription f = {};
    if (st && get(st, addr(kAudioStreamPropertyVirtualFormat), f)) return fmtName(f);
    return "";
}

static OSStatus watchProc(AudioObjectID obj, UInt32 n, const AudioObjectPropertyAddress* a, void* ctx) {
    Watcher* w = (Watcher*)ctx;
    for (UInt32 i = 0; i < n; i++) {
        const char* what = nullptr;
        switch (a[i].mSelector) {
            case kAudioHardwarePropertyDevices: what = "devices"; break;
            case kAudioHardwarePropertyDefaultOutputDevice: what = "default-output"; break;
            case kAudioDevicePropertyVolumeScalar: what = "volume"; break;
            case kAudioDevicePropertyMute: what = "mute"; break;
            case kAudioDevicePropertyNominalSampleRate: what = "rate"; break;
            case kAudioDevicePropertyDeviceIsAlive: what = "alive"; break;
            case kAudioDevicePropertyHogMode: what = "exclusive"; break;
            case kAudioDevicePropertyBufferFrameSize: what = "buffer"; break;
            case kAudioStreamPropertyVirtualFormat: case kAudioStreamPropertyPhysicalFormat: what = "format"; break;   // task NB-R4 (C7)
            default: break;
        }
        if (what && w->fn) w->fn(w->user, what, obj == kAudioObjectSystemObject ? 0 : (uint32_t)obj);
    }
    return noErr;
}
static void deviceWatchAddrs(std::vector<AudioObjectPropertyAddress>& v) {
    const AudioObjectPropertyScope O = kAudioObjectPropertyScopeOutput;
    for (UInt32 e = 0; e <= 2; e++) { v.push_back(addr(kAudioDevicePropertyVolumeScalar, O, e)); v.push_back(addr(kAudioDevicePropertyMute, O, e)); }
    v.push_back(addr(kAudioDevicePropertyNominalSampleRate)); v.push_back(addr(kAudioDevicePropertyDeviceIsAlive));
    v.push_back(addr(kAudioDevicePropertyHogMode)); v.push_back(addr(kAudioDevicePropertyBufferFrameSize));
}
void Watcher::start(WatchFn f, void* u) {
    fn = f; user = u;
    // no run loop in a command line program: let the system call us on its own thread
    CFRunLoopRef none = nullptr; AudioObjectPropertyAddress rl = addr(kAudioHardwarePropertyRunLoop);
    AudioObjectSetPropertyData(kAudioObjectSystemObject, &rl, 0, nullptr, sizeof none, &none);
    AudioObjectPropertyAddress a1 = addr(kAudioHardwarePropertyDevices), a2 = addr(kAudioHardwarePropertyDefaultOutputDevice);
    AudioObjectAddPropertyListener(kAudioObjectSystemObject, &a1, watchProc, this);
    AudioObjectAddPropertyListener(kAudioObjectSystemObject, &a2, watchProc, this);
    system = true;
}
void Watcher::watchDevice(uint32_t d) {
    std::vector<AudioObjectPropertyAddress> v; deviceWatchAddrs(v);
    // task NB-R4 (review C7): the format lives on the device's first output stream, not on the device
    AudioObjectPropertyAddress sf[2] = { addr(kAudioStreamPropertyVirtualFormat), addr(kAudioStreamPropertyPhysicalFormat) };
    if (dev) for (auto& a : v) if (AudioObjectHasProperty(dev, &a)) AudioObjectRemovePropertyListener(dev, &a, watchProc, this);
    if (stream) for (auto& a : sf) if (AudioObjectHasProperty(stream, &a)) AudioObjectRemovePropertyListener(stream, &a, watchProc, this);
    dev = d; stream = 0;
    if (dev) for (auto& a : v) if (AudioObjectHasProperty(dev, &a)) AudioObjectAddPropertyListener(dev, &a, watchProc, this);
    if (dev) {
        auto sb = getBytes(dev, addr(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput));
        if (sb.size() >= sizeof(AudioStreamID)) stream = *(const AudioStreamID*)sb.data();
        if (stream) for (auto& a : sf) if (AudioObjectHasProperty(stream, &a)) AudioObjectAddPropertyListener(stream, &a, watchProc, this);
    }
}
void Watcher::stop() {
    watchDevice(0);
    if (system) {
        AudioObjectPropertyAddress a1 = addr(kAudioHardwarePropertyDevices), a2 = addr(kAudioHardwarePropertyDefaultOutputDevice);
        AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &a1, watchProc, this);
        AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &a2, watchProc, this);
        system = false;
    }
}

struct RecCtx { std::vector<float>* out; size_t want; std::atomic<bool> done{false}; };
static OSStatus recProc(AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*, void* ctx) {
    RecCtx* c = (RecCtx*)ctx;
    if (!in || !in->mNumberBuffers || c->done.load()) return noErr;
    const AudioBuffer& b0 = in->mBuffers[0];
    UInt32 nch = b0.mNumberChannels ? b0.mNumberChannels : 1;
    UInt32 frames = b0.mDataByteSize / (sizeof(Float32) * nch);
    const Float32* d0 = (const Float32*)b0.mData;
    const Float32* d1 = (nch < 2 && in->mNumberBuffers > 1) ? (const Float32*)in->mBuffers[1].mData : nullptr;
    if (!d0) return noErr;
    for (UInt32 k = 0; k < frames; k++) {
        if (c->out->size() >= c->want) { c->done = true; break; }
        c->out->push_back(d0[k * nch]);
        c->out->push_back(nch > 1 ? d0[k * nch + 1] : d1 ? d1[k] : d0[k * nch]);
    }
    return noErr;
}
bool recordInput(uint32_t dev, double seconds, std::vector<float>& interleaved, double& rate, std::string& err) {
    Float64 r = 0; get(dev, addr(kAudioDevicePropertyNominalSampleRate), r); rate = r;
    if (r <= 0) { err = "the device reports no sample rate"; return false; }
    RecCtx c; c.out = &interleaved; c.want = (size_t)(seconds * r) * 2; interleaved.clear(); interleaved.reserve(c.want + 8192);
    AudioDeviceIOProcID pid = nullptr;
    OSStatus e = AudioDeviceCreateIOProcID(dev, recProc, &c, &pid);
    if (e != noErr || !pid) { err = "AudioDeviceCreateIOProcID: error " + osErr(e); return false; }
    e = AudioDeviceStart(dev, pid);
    if (e != noErr) { err = "AudioDeviceStart: error " + osErr(e); AudioDeviceDestroyIOProcID(dev, pid); return false; }
    for (int i = 0; i < (int)(seconds * 100) + 300 && !c.done.load(); i++) usleep(10000);
    AudioDeviceStop(dev, pid); AudioDeviceDestroyIOProcID(dev, pid);
    return true;
}

// ---- task NB, recording (alengine 0.12): the input stream ------------------------------------------------
int micAccess(bool ask) {   // AVCaptureDevice, reached at run time (no AVFoundation link for the engine's tools)
    static void* av = dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_LAZY);
    Class C = av ? objc_getClass("AVCaptureDevice") : nullptr;
    if (!C) return 1;
    const CFStringRef audio = CFSTR("soun");   // AVMediaTypeAudio
    const long st = ((long (*)(Class, SEL, id))objc_msgSend)(C, sel_registerName("authorizationStatusForMediaType:"), (id)audio);
    if (st == 3) return 1;
    if (st != 0) return -1;   // denied, or not allowed by a profile
    if (ask) {
        void (^done)(BOOL) = ^(BOOL) {};
        ((void (*)(Class, SEL, id, void (^)(BOOL)))objc_msgSend)(C, sel_registerName("requestAccessForMediaType:completionHandler:"), (id)audio, done);
    }
    return 0;
}
uint32_t defaultInputDevice() {
    AudioObjectID d = kAudioObjectUnknown;
    get(kAudioObjectSystemObject, addr(kAudioHardwarePropertyDefaultInputDevice), d);
    return d;
}
static OSStatus inProc(AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*, void* ctx) {
    InputStream* s = (InputStream*)ctx;
    if (!in || !in->mNumberBuffers || !s->fn || s->channels <= 0) return noErr;
    const UInt32 cap = (UInt32)(s->scratch.size() / (size_t)s->channels);
    UInt32 frames = 0;
    { const AudioBuffer& b0 = in->mBuffers[0]; UInt32 n0 = b0.mNumberChannels ? b0.mNumberChannels : 1; frames = b0.mDataByteSize / (UInt32)(sizeof(Float32) * n0); }
    if (frames > cap) frames = cap;
    int c = 0;
    for (UInt32 b = 0; b < in->mNumberBuffers && c < s->channels; b++) {   // each stream's channels, interleaved within the stream
        const AudioBuffer& bb = in->mBuffers[b]; const Float32* d = (const Float32*)bb.mData; UInt32 nch = bb.mNumberChannels ? bb.mNumberChannels : 1;
        for (UInt32 k = 0; k < nch && c < s->channels; k++, c++) {
            float* o = s->scratch.data() + (size_t)c * cap;
            if (d && bb.mDataByteSize >= frames * nch * sizeof(Float32)) for (UInt32 i = 0; i < frames; i++) o[i] = d[i * nch + k];
            else memset(o, 0, sizeof(float) * frames);
        }
    }
    for (; c < s->channels; c++) memset(s->scratch.data() + (size_t)c * cap, 0, sizeof(float) * frames);
    s->fn(s->user, s->ptrs.data(), s->channels, (int)frames);
    s->callbacks++; s->framesTotal += frames;
    return noErr;
}
// ---- task NGP8 (rec.computer): the computer's sound through a process tap (macOS 14.2+). The tap API is reached at run time
// (dlsym, the Objective-C runtime), so the app builds with any SDK and older systems get a plain answer instead of a crash.
static AudioObjectID gCompTap = 0, gCompAgg = 0;
static void computerTapEnd() {
    if (gCompAgg) { AudioHardwareDestroyAggregateDevice(gCompAgg); gCompAgg = 0; }
    if (gCompTap) {
        typedef OSStatus (*DestroyTap)(AudioObjectID);
        if (auto d = (DestroyTap)dlsym(RTLD_DEFAULT, "AudioHardwareDestroyProcessTap")) d(gCompTap);
        gCompTap = 0;
    }
}
static bool computerTap(AudioObjectID& out, std::string& err) {
    computerTapEnd();
    typedef OSStatus (*CreateTap)(id, AudioObjectID*);
    auto create = (CreateTap)dlsym(RTLD_DEFAULT, "AudioHardwareCreateProcessTap");
    Class D = objc_getClass("CATapDescription"), A = objc_getClass("NSArray");
    if (!create || !D || !A) { err = "recording the computer's sound needs macOS 14.2 or later"; return false; }
    id none = ((id (*)(Class, SEL))objc_msgSend)(A, sel_registerName("array"));
    id desc = ((id (*)(Class, SEL))objc_msgSend)(D, sel_registerName("alloc"));
    desc = ((id (*)(id, SEL, id))objc_msgSend)(desc, sel_registerName("initStereoGlobalTapButExcludeProcesses:"), none);
    if (!desc) { err = "the system made no tap"; return false; }
    ((void (*)(id, SEL, BOOL))objc_msgSend)(desc, sel_registerName("setPrivate:"), (BOOL)1);
    AudioObjectID tap = 0;
    OSStatus e = create(desc, &tap);
    if (e != noErr || !tap) {
        ((void (*)(id, SEL))objc_msgSend)(desc, sel_registerName("release"));
        err = "macOS did not allow recording the computer's sound (System Settings, Privacy & Security, Screen & System Audio Recording): error " + osErr(e);
        return false;
    }
    gCompTap = tap;
    id uuid = ((id (*)(id, SEL))objc_msgSend)(desc, sel_registerName("UUID"));
    CFStringRef tapUid = (CFStringRef)((id (*)(id, SEL))objc_msgSend)(uuid, sel_registerName("UUIDString"));
    CFMutableDictionaryRef sub = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(sub, CFSTR("uid"), tapUid);          // kAudioSubTapUIDKey
    CFDictionarySetValue(sub, CFSTR("drift"), kCFBooleanTrue); // kAudioSubTapDriftCompensationKey
    CFArrayRef taps = CFArrayCreate(nullptr, (const void**)&sub, 1, &kCFTypeArrayCallBacks);
    char name[96]; snprintf(name, sizeof name, "com.fortuan.computer-audio.%d", (int)getpid());
    CFStringRef aggUid = CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
    CFMutableDictionaryRef agg = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(agg, CFSTR(kAudioAggregateDeviceUIDKey), aggUid);
    CFDictionarySetValue(agg, CFSTR(kAudioAggregateDeviceNameKey), CFSTR("Fortuan computer audio"));
    CFDictionarySetValue(agg, CFSTR(kAudioAggregateDeviceIsPrivateKey), kCFBooleanTrue);
    CFDictionarySetValue(agg, CFSTR("taps"), taps);               // kAudioAggregateDeviceTapListKey
    CFDictionarySetValue(agg, CFSTR("tapautostart"), kCFBooleanTrue);   // kAudioAggregateDeviceTapAutoStartKey
    AudioObjectID dev = 0;
    e = AudioHardwareCreateAggregateDevice(agg, &dev);
    CFRelease(agg); CFRelease(aggUid); CFRelease(taps); CFRelease(sub);
    ((void (*)(id, SEL))objc_msgSend)(desc, sel_registerName("release"));
    if (e != noErr || !dev) { computerTapEnd(); err = "the computer's sound could not be opened: error " + osErr(e); return false; }
    gCompAgg = dev; out = dev;
    return true;
}
bool InputStream::start(uint32_t device, InputFn f, void* u, std::string& err) {
    stop();
    if (device == kComputerAudioDevice) { AudioObjectID a = 0; if (!computerTap(a, err)) return false; device = a; }   // task NGP8
    const AudioObjectPropertyScope I = kAudioObjectPropertyScopeInput;
    int nch = ::al::channels(device, I);   // the file's helper, not the member
    if (nch <= 0) { err = "this device has no inputs"; return false; }
    if (nch > 64) nch = 64;
    Float64 r = 0; get(device, addr(kAudioDevicePropertyNominalSampleRate), r);
    if (r <= 0) { err = "the input reports no sample rate"; return false; }
    UInt32 u32 = 0, lat = 0, buf = 512;
    if (get(device, addr(kAudioDevicePropertyLatency, I), u32)) lat += u32;
    if (get(device, addr(kAudioDevicePropertySafetyOffset, I), u32)) lat += u32;
    if (get(device, addr(kAudioDevicePropertyBufferFrameSize), u32)) buf = u32;
    { auto sb = getBytes(device, addr(kAudioDevicePropertyStreams, I));
      if (sb.size() >= sizeof(AudioObjectID)) { AudioObjectID st = *(const AudioObjectID*)sb.data(); UInt32 sl = 0; if (get(st, addr(kAudioStreamPropertyLatency), sl)) lat += sl;
        AudioStreamBasicDescription vf{}; if (get(st, addr(kAudioStreamPropertyVirtualFormat), vf) && !(vf.mFormatID == kAudioFormatLinearPCM && (vf.mFormatFlags & kAudioFormatFlagIsFloat) && vf.mBitsPerChannel == 32)) { err = "the input does not hand over 32-bit float (it may be in exclusive integer mode)"; return false; } } }
    dev = device; fn = f; user = u; channels = nch; rate = r; latencyFrames = lat + buf;
    const size_t cap = 16384;   // frames per callback at most (far above any buffer size the HAL allows)
    scratch.assign(cap * (size_t)nch, 0.f); ptrs.resize((size_t)nch);
    for (int c = 0; c < nch; c++) ptrs[(size_t)c] = scratch.data() + (size_t)c * cap;
    AudioDeviceIOProcID pid = nullptr;
    OSStatus e = AudioDeviceCreateIOProcID(device, inProc, this, &pid);
    if (e != noErr || !pid) { err = "AudioDeviceCreateIOProcID (input): error " + osErr(e); return false; }
    procId = (void*)pid;
    e = AudioDeviceStart(device, pid);
    if (e != noErr) { err = "AudioDeviceStart (input): error " + osErr(e); AudioDeviceDestroyIOProcID(device, pid); procId = nullptr; return false; }
    running = true;
    return true;
}
void InputStream::stop() {
    if (!procId) { running = false; if (gCompAgg && dev == gCompAgg) computerTapEnd(); return; }
    AudioDeviceIOProcID pid = (AudioDeviceIOProcID)procId;
    AudioDeviceStop(dev, pid);
    AudioDeviceDestroyIOProcID(dev, pid);
    procId = nullptr; running = false;
    if (gCompAgg && dev == gCompAgg) computerTapEnd();   // task NGP8: the tap goes with the recording (the Mac's indicator goes off)
}


// ---- task NB: the playback thread on the device's audio workgroup -----------------------------------------
static bool rtPolicy(double periodSec) {
    mach_timebase_info_data_t tb; mach_timebase_info(&tb);
    const double ticksPerNs = (double)tb.denom / (double)tb.numer;
    const double ns = std::max(0.0005, std::min(0.05, periodSec)) * 1e9;
    thread_time_constraint_policy_data_t pol;
    pol.period = (uint32_t)(ns * ticksPerNs); pol.computation = (uint32_t)(ns * 0.5 * ticksPerNs);
    pol.constraint = (uint32_t)(ns * ticksPerNs); pol.preemptible = 1;
    return thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&pol, THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_SUCCESS;
}
bool joinDeviceWorkgroup(uint32_t dev, double periodSec, WorkgroupJoin& j, std::string& why) {
    static_assert(sizeof(os_workgroup_join_token_s) <= sizeof(j.token), "token space");
    if (j.joined) leaveDeviceWorkgroup(j);
    j.realtime = rtPolicy(periodSec);
    if (!dev) { why = "no device"; return false; }
    if (__builtin_available(macOS 11.0, *)) {
        AudioObjectPropertyAddress a = addr(kAudioDevicePropertyIOThreadOSWorkgroup);
        if (!AudioObjectHasProperty(dev, &a)) { why = "the device has no workgroup"; return false; }
        os_workgroup_t wg = nullptr; UInt32 sz = sizeof(wg);
        OSStatus e = AudioObjectGetPropertyData(dev, &a, 0, nullptr, &sz, &wg);
        if (e != noErr || !wg) { why = "no workgroup: " + osErr(e); return false; }
        if (os_workgroup_testcancel(wg)) { os_release(wg); why = "the device's workgroup was cancelled"; return false; }
        int r = os_workgroup_join(wg, (os_workgroup_join_token_t)j.token);
        if (r != 0) { os_release(wg); why = "join refused (" + std::to_string(r) + ")"; return false; }
        j.wg = (void*)wg; j.dev = dev; j.joined = true; why.clear(); return true;
    }
    why = "macOS 11 or later needed"; return false;
}
void leaveDeviceWorkgroup(WorkgroupJoin& j) {
    if (!j.joined) return;
    if (__builtin_available(macOS 11.0, *)) {
        os_workgroup_t wg = (os_workgroup_t)j.wg;
        os_workgroup_leave(wg, (os_workgroup_join_token_t)j.token); os_release(wg);
    }
    j.wg = nullptr; j.joined = false; std::memset(j.token, 0, sizeof(j.token));
}
bool workgroupCancelled(const WorkgroupJoin& j) {
    if (!j.joined) return false;
    if (__builtin_available(macOS 11.0, *)) return os_workgroup_testcancel((os_workgroup_t)j.wg);
    return false;
}

}  // namespace al
#endif
