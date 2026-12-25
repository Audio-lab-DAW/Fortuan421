// Audio Units behind the AudioLab plug-in interface (plugin_api.h), on the Mac only. The C interface of version 2
// (AudioToolbox) reaches version 3 plug-ins too: the system puts a bridge around them.
//   - The system knows every Audio Unit and what it is, so listing them loads none and takes no scanner process.
//   - A plug-in's path is "au:" and its type, subtype and maker as 24 hexadecimal digits; its uid is the same.
//   - Parameters have plain ranges here; the interface wants 0..1, so they are turned both ways (some by a logarithm, as the
//     plug-in's own flags say).
//   - What the plug-in changes itself (its window) comes through an event listener on the main queue.
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <Cocoa/Cocoa.h>
#import <CoreAudioKit/CoreAudioKit.h>
#include <mach/mach_time.h>

#include "plugin_api.h"
#include "live_tools.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>

namespace al {
class AuInstance;
}

// the plug-in's view sits in this one: when the plug-in makes its view another size, the window follows
@interface ALAuHolder : NSView
@property(nonatomic, copy) void (^resized)(NSSize);
@property(nonatomic, strong) NSView* inner;
@property(nonatomic) BOOL setting;
- (void)hold:(NSView*)v;
- (void)fit:(NSSize)s;
- (void)drop;
@end
@implementation ALAuHolder
- (void)hold:(NSView*)v {
    self.inner = v;
    [self addSubview:v];
    [v setFrameOrigin:NSZeroPoint];
    v.postsFrameChangedNotifications = YES;
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(moved:) name:NSViewFrameDidChangeNotification object:v];
}
- (void)moved:(NSNotification*)n {
    (void)n;
    const NSSize s = self.inner.frame.size;
    if (self.setting || (s.width == self.frame.size.width && s.height == self.frame.size.height) || s.width < 1 || s.height < 1) return;
    [self fit:s];
    if (self.resized) self.resized(s);
}
// The plug-in's view leads and this one follows. AppKit must not size the view after this one in turn: a view laid out by
// constraints (Apple's own effects) then gave another size each time, and the two chased each other until the app crashed.
- (void)fit:(NSSize)s {
    const BOOL was = self.setting;
    self.setting = YES;
    [self setFrameSize:s];
    self.setting = was;
}
- (void)resizeSubviewsWithOldSize:(NSSize)o { (void)o; }
- (void)drop {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [self.inner removeFromSuperview];
    self.inner = nil;
    self.resized = nil;
}
@end

namespace al {
namespace {
std::string text(NSString* s) { return s.length ? asciiClean(s.UTF8String ? s.UTF8String : "") : std::string(); }

std::string pathOf(const AudioComponentDescription& d) {
    char b[32]; snprintf(b, sizeof b, "au:%08x%08x%08x", (unsigned)d.componentType, (unsigned)d.componentSubType, (unsigned)d.componentManufacturer);
    return b;
}
bool descriptionOf(const std::string& path, AudioComponentDescription& d) {
    unsigned t = 0, s = 0, m = 0;
    if (path.size() != 27 || sscanf(path.c_str(), "au:%8x%8x%8x", &t, &s, &m) != 3) return false;
    d = {}; d.componentType = t; d.componentSubType = s; d.componentManufacturer = m;
    return true;
}
std::string failed(const char* what, OSStatus e) {
    char b[160]; snprintf(b, sizeof b, "%s (error %d)", what, (int)e); return b;
}

PluginInfo infoOf(AVAudioUnitComponent* c) {
    PluginInfo p;
    const AudioComponentDescription d = c.audioComponentDescription;
    p.format = "au"; p.path = p.uid = pathOf(d); p.name = text(c.name); p.vendor = text(c.manufacturerName); p.version = text(c.versionString); p.sdk = "Audio Unit";
    p.isInstrument = d.componentType == kAudioUnitType_MusicDevice; p.isEffect = !p.isInstrument;
    p.categories = p.isInstrument ? "Instrument" : "Fx";
    static const struct { const char* tag; const char* group; } kGroups[] = {   // the maker's tags, in the browser's words
        {"equalizer", "EQ"}, {"eq", "EQ"}, {"dynamics", "Dynamics"}, {"compressor", "Dynamics"}, {"limiter", "Dynamics"}, {"reverb", "Reverb"}, {"delay", "Delay"},
        {"distortion", "Distortion"}, {"filter", "Filter"}, {"modulation", "Modulation"}, {"chorus", "Modulation"}, {"pitch", "Pitch Shift"}, {"imaging", "Spatial"},
        {"panner", "Spatial"}, {"analyzer", "Analyzer"}, {"metering", "Analyzer"}, {"drums", "Drum"}, {"sampler", "Sampler"}, {"synthesizer", "Synth"}, {"synth", "Synth"}};
    std::string found;
    for (NSString* t in c.allTagNames) {
        const std::string low = text(t.lowercaseString);
        for (auto& g : kGroups) if (found.empty() && low == g.tag) found = g.group;
    }
    if (!found.empty()) p.categories += "|" + found;
    return p;
}

struct AuParam {
    AudioUnitParameterID id = 0;
    ParamInfo shown;
    double lo = 0, hi = 1;
    bool log = false, whole = false, strings = false;
    AudioUnitParameterUnit unit = kAudioUnitParameterUnit_Generic;
    std::vector<std::string> names;
    double norm(double v) const {
        if (hi <= lo) return 0;
        v = std::clamp(v, lo, hi);
        return log ? std::log(v / lo) / std::log(hi / lo) : (v - lo) / (hi - lo);
    }
    double plain(double n) const {
        n = std::clamp(n, 0.0, 1.0);
        const double v = log ? lo * std::pow(hi / lo, n) : lo + n * (hi - lo);
        return whole ? std::round(v) : v;
    }
};
}  // namespace

class AuInstance : public PluginInstance {
public:
    PluginInfo pinfo;
    AudioUnit unit = nullptr;

    ~AuInstance() override {
        closeEditor();
        if (listener_) AUListenerDispose(listener_);
        listener_ = nullptr;
        if (!unit) return;
        if (active_) AudioUnitUninitialize(unit);
        AudioComponentInstanceDispose(unit);
    }

    bool start(AudioComponent comp, std::string& err) {
        // a version 3 plug-in is made in its own process and answers on another queue
        AudioComponentDescription d{};
        AudioComponentGetDescription(comp, &d);
        OSStatus e = noErr;
        if (d.componentFlags & kAudioComponentFlag_RequiresAsyncInstantiation) {
            __block AudioUnit made = nullptr; __block OSStatus res = noErr; __block bool there = false;
            AudioComponentInstantiate(comp, kAudioComponentInstantiation_LoadOutOfProcess, ^(AudioComponentInstance u, OSStatus s) { dispatch_async(dispatch_get_main_queue(), ^{ made = u; res = s; there = true; }); });
            const CFAbsoluteTime until = CFAbsoluteTimeGetCurrent() + 15;
            while (!there && CFAbsoluteTimeGetCurrent() < until) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
            if (!there) { err = "the plug-in did not start in 15 seconds"; return false; }
            unit = made; e = res;
        } else e = AudioComponentInstanceNew(comp, &unit);
        if (e != noErr || !unit) { err = failed("the plug-in could not be made", e); unit = nullptr; return false; }
        readParams();
        listen();
        return true;
    }

    const PluginInfo& info() const override { return pinfo; }
    BusLayout buses() const override {
        BusLayout b; b.audioIns = inCh_ ? 1 : 0; b.audioOuts = 1; b.mainInChannels = inCh_; b.mainOutChannels = outCh_; b.eventIns = midi() ? 1 : 0;
        return b;
    }

    // ---- parameters
    std::vector<ParamInfo> params() const override { std::vector<ParamInfo> v; for (auto& p : params_) v.push_back(p.shown); return v; }
    double getParam(uint32_t id) const override {
        const AuParam* p = find(id);
        AudioUnitParameterValue v = 0;
        if (!p || AudioUnitGetParameter(unit, id, kAudioUnitScope_Global, 0, &v) != noErr) return 0;
        return p->norm(v);
    }
    void setParam(uint32_t id, double value) override {
        const AuParam* p = find(id);
        if (!p) return;
        touch(id);
        AudioUnitParameter q{unit, id, kAudioUnitScope_Global, 0};
        AUParameterSet(listener_, (__bridge void*)[NSNull null], &q, (AudioUnitParameterValue)p->plain(value), 0);   // its window follows; our own listener is left out
    }
    void automate(uint32_t id, double value) override {   // audio thread: the unit takes a value at any time
        if (const AuParam* p = find(id)) AudioUnitSetParameter(unit, id, kAudioUnitScope_Global, 0, (AudioUnitParameterValue)p->plain(value), 0);
    }
    std::string paramText(uint32_t id, double value) const override {
        const AuParam* p = find(id);
        if (!p) return "";
        AudioUnitParameterValue v = (AudioUnitParameterValue)p->plain(value);
        if (!p->names.empty()) { const long k = std::lround(v - p->lo); return k >= 0 && k < (long)p->names.size() ? p->names[(size_t)k] : ""; }
        if (p->strings) {
            AudioUnitParameterStringFromValue s{id, &v, nullptr};
            UInt32 n = sizeof s;
            if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterStringFromValue, kAudioUnitScope_Global, 0, &s, &n) == noErr && s.outString) return text((__bridge_transfer NSString*)s.outString);
        }
        if (p->unit == kAudioUnitParameterUnit_Boolean) return v >= 0.5 ? "On" : "Off";
        char b[48]; const double a = std::fabs(v);
        snprintf(b, sizeof b, p->whole ? "%.0f" : a >= 100 ? "%.0f" : a >= 10 ? "%.1f" : "%.2f", (double)v);
        return b;
    }

    // ---- sound
    bool prepare(double sr, int block, bool offline, std::string& err) override {
        std::lock_guard<std::mutex> g(procM_);
        if (active_) { AudioUnitUninitialize(unit); active_ = false; }
        why_ = "being set up";
        UInt32 frames = (UInt32)block, off = offline ? 1 : 0;
        AudioUnitSetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &frames, sizeof frames);
        AudioUnitSetProperty(unit, kAudioUnitProperty_OfflineRender, kAudioUnitScope_Global, 0, &off, sizeof off);
        const bool wantsIn = pinfo.isEffect;
        if (!format(kAudioUnitScope_Output, sr, outCh_)) { err = why_ = "the plug-in takes neither stereo nor mono"; return false; }
        inCh_ = 0;
        if (wantsIn) {
            if (!format(kAudioUnitScope_Input, sr, inCh_)) { err = why_ = "the plug-in takes neither stereo nor mono"; return false; }
            AURenderCallbackStruct cb{&AuInstance::pull, this};
            const OSStatus e = AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
            if (e != noErr) { err = why_ = failed("the plug-in takes no sound", e); return false; }
        }
        HostCallbackInfo h{}; h.hostUserData = this; h.beatAndTempoProc = &AuInstance::beatAndTempo; h.musicalTimeLocationProc = &AuInstance::musicalTime; h.transportStateProc = &AuInstance::transport;
        AudioUnitSetProperty(unit, kAudioUnitProperty_HostCallbacks, kAudioUnitScope_Global, 0, &h, sizeof h);
        const OSStatus e = AudioUnitInitialize(unit);
        if (e != noErr) { err = why_ = failed("the plug-in refused to be switched on", e); return false; }
        for (auto& b : own_) b.assign((size_t)block, 0.f);
        block_ = block; rate_ = sr; at_ = 0; blocks_ = 0; lastNs_ = 0; why_.clear(); active_ = true;
        readLatency();
        return true;
    }
    bool process(const float* const* in, int inCh, float** out, int outCh, int frames, const NoteEvent* notes, int noteCount, const ProcessContext& c) override {
        if (!active_ || frames < 1 || frames > block_ || !procM_.try_lock()) return false;
        std::lock_guard<std::mutex> g(procM_, std::adopt_lock);
        in_ = in; inHave_ = inCh; tempo_ = c.tempo; beat_ = c.beats(); sample_ = (double)c.samplePos; playing_ = c.playing;
        if (midi()) for (int i = 0; i < noteCount; i++) {
            const NoteEvent& n = notes[i];
            const UInt32 ch = (UInt32)(n.channel & 15), at = (UInt32)std::clamp(n.offset, 0, frames - 1), key = (UInt32)(n.pitch & 127);
            const UInt32 v = (UInt32)std::clamp((int)std::lround(n.velocity * 127), 0, 127);
            if (n.kind == 0) MusicDeviceMIDIEvent(unit, (n.on ? 0x90 : 0x80) | ch, key, n.on ? std::max<UInt32>(1, v) : 0, at);
            else if (n.kind == 1) MusicDeviceMIDIEvent(unit, 0xB0 | ch, key, v, at);
            else if (n.kind == 3) MusicDeviceMIDIEvent(unit, 0xD0 | ch, v, 0, at);
            else { const int b = std::clamp((int)std::lround((n.velocity + 1) * 8192), 0, 16383); MusicDeviceMIDIEvent(unit, 0xE0 | ch, (UInt32)(b & 127), (UInt32)(b >> 7), at); }
        }
        struct { AudioBufferList l; AudioBuffer second; } bl{};
        bl.l.mNumberBuffers = (UInt32)outCh_;
        for (int i = 0; i < outCh_; i++) { std::memset(own_[i].data(), 0, sizeof(float) * (size_t)frames); bl.l.mBuffers[i].mNumberChannels = 1; bl.l.mBuffers[i].mDataByteSize = (UInt32)(sizeof(float) * (size_t)frames); bl.l.mBuffers[i].mData = own_[i].data(); }
        AudioTimeStamp t{}; t.mFlags = kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid; t.mSampleTime = at_; t.mHostTime = mach_absolute_time();
        AudioUnitRenderActionFlags fl = 0;
        const OSStatus e = AudioUnitRender(unit, &fl, &t, 0, (UInt32)frames, &bl.l);
        at_ += frames; blocks_++; lastNs_ = (int64_t)nowNs();
        if (e != noErr) return false;
        for (int i = 0; i < outCh; i++) {
            const float* s = (const float*)bl.l.mBuffers[std::min(i, outCh_ - 1)].mData;   // (a plug-in may answer with a buffer of its own)
            if (s) std::memcpy(out[i], s, sizeof(float) * (size_t)frames); else std::memset(out[i], 0, sizeof(float) * (size_t)frames);
        }
        return true;
    }
    int latencySamples() const override { return latency_; }
    bool mapsController(int) const override { return midi(); }
    int64_t tailSamples() const override {
        Float64 s = 0; UInt32 n = sizeof s;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_TailTime, kAudioUnitScope_Global, 0, &s, &n) != noErr) return 0;
        return s > 3600 ? -1 : (int64_t)(s * rate_);
    }

    // ---- its settings: the property list every Audio Unit gives, as binary
    bool getState(std::vector<uint8_t>& o) const override {
        CFPropertyListRef pl = nullptr; UInt32 n = sizeof pl;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, &n) != noErr || !pl) return false;
        NSError* e = nil;
        NSData* d = [NSPropertyListSerialization dataWithPropertyList:(__bridge_transfer id)pl format:NSPropertyListBinaryFormat_v1_0 options:0 error:&e];
        if (!d) return false;
        o.assign({'A', 'L', 'A', 'U'});
        o.insert(o.end(), (const uint8_t*)d.bytes, (const uint8_t*)d.bytes + d.length);
        return true;
    }
    bool setState(const std::vector<uint8_t>& in) override {
        if (in.size() < 4 || std::memcmp(in.data(), "ALAU", 4)) return false;
        NSData* d = [NSData dataWithBytes:in.data() + 4 length:in.size() - 4];
        id pl = [NSPropertyListSerialization propertyListWithData:d options:NSPropertyListImmutable format:nil error:nil];
        if (![pl isKindOfClass:[NSDictionary class]]) return false;
        CFPropertyListRef r = (__bridge CFPropertyListRef)pl;
        if (AudioUnitSetProperty(unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &r, sizeof r) != noErr) return false;
        everythingChanged();
        if (sink_) sink_(evStateSet, (uint32_t)in.size());
        return true;
    }
    std::vector<PresetInfo> presets() override {
        std::vector<PresetInfo> v;
        CFArrayRef a = nullptr; UInt32 n = sizeof a;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_FactoryPresets, kAudioUnitScope_Global, 0, &a, &n) != noErr || !a) return v;
        for (CFIndex i = 0; i < CFArrayGetCount(a); i++) {
            const AUPreset* p = (const AUPreset*)CFArrayGetValueAtIndex(a, i);
            if (!p) continue;
            PresetInfo q; q.name = text((__bridge NSString*)p->presetName); q.source = "program list"; q.index = (int)p->presetNumber;
            v.push_back(std::move(q));
        }
        CFRelease(a);
        return v;
    }
    bool loadPreset(const PresetInfo& p, std::string& err) override {
        if (p.source != "program list") {   // an .aupreset file: the same property list its settings are
            NSData* d = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:p.source.c_str()] ?: @""];
            std::vector<uint8_t> b = {'A', 'L', 'A', 'U'};
            if (d) b.insert(b.end(), (const uint8_t*)d.bytes, (const uint8_t*)d.bytes + d.length);
            if (!d || !setState(b)) { err = d ? "the preset file was not accepted (another plug-in's, or damaged)" : "could not open " + p.source; return false; }
            if (sink_) sink_(evPresetLoaded, 0);
            return true;
        }
        NSString* name = [NSString stringWithUTF8String:p.name.c_str()] ?: @"";
        AUPreset q{(SInt32)p.index, (__bridge CFStringRef)name};
        const OSStatus e = AudioUnitSetProperty(unit, kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0, &q, sizeof q);
        if (e != noErr) { err = failed("the preset did not load", e); return false; }
        everythingChanged();
        if (sink_) sink_(evPresetLoaded, (uint32_t)p.index);
        return true;
    }

    // ---- its window: its own Cocoa view, a version 3 plug-in's view controller, else the system's plain list of parameters
    bool hasEditor() override { return true; }
    bool openEditor(void* parent, int& w, int& h, std::function<void(int, int)> onResize, std::string& err) override {
        closeEditor();
        NSView* v = cocoaView();
        if (!v) v = controllerView();
        if (!v) {
            AUGenericView* gv = [[AUGenericView alloc] initWithAudioUnit:unit displayFlags:AUViewTitleDisplayFlag | AUViewParametersDisplayFlag];
            gv.showsExpertParameters = NO;
            v = gv;
        }
        if (!v) { err = "the plug-in has no window of its own"; return false; }
        NSSize s = v.frame.size;
        if (s.width < 1 || s.height < 1) { s = v.fittingSize; if (s.width < 1 || s.height < 1) s = NSMakeSize(480, 320); [v setFrameSize:s]; }
        holder_ = [[ALAuHolder alloc] initWithFrame:NSMakeRect(0, 0, s.width, s.height)];
        [holder_ hold:v];
        std::function<void(int, int)> f = std::move(onResize);
        holder_.resized = ^(NSSize n) { if (f) f((int)std::lround(n.width), (int)std::lround(n.height)); };
        if (parent) [(__bridge NSView*)parent addSubview:holder_];
        w = (int)std::lround(s.width); h = (int)std::lround(s.height);
        return true;
    }
    void closeEditor() override {
        if (!holder_) return;
        [holder_ drop];
        [holder_ removeFromSuperview];
        holder_ = nil; controller_ = nil;
    }
    bool editorCanResize() override { return holder_ && (holder_.inner.autoresizingMask & (NSViewWidthSizable | NSViewHeightSizable)) != 0; }
    bool resizeEditor(int& w, int& h) override {
        if (!editorCanResize() || w < 1 || h < 1) return false;
        holder_.setting = YES;
        [holder_.inner setFrameSize:NSMakeSize(w, h)];
        holder_.setting = NO;
        const NSSize s = holder_.inner.frame.size;   // what it took
        [holder_ fit:s];
        w = (int)std::lround(s.width); h = (int)std::lround(s.height);
        return w > 0 && h > 0;
    }

    bool takeLatencyChanged() override { return latChanged_.exchange(false); }
    int editsFromEditor() const override { return edits_; }
    EditStats editStats() const override { EditStats s; s.performs = edits_; s.begins = begins_; s.ends = ends_; s.restarts = s.valueRestarts = restarts_; return s; }
    void setEventSink(std::function<void(uint32_t, uint32_t)> f) override { sink_ = std::move(f); }
    std::set<uint32_t> takeTouchedParams() override { std::lock_guard<std::mutex> g(touchM_); std::set<uint32_t> t; t.swap(touched_); return t; }
    RunState runState() const override { RunState r; r.active = r.processing = active_; r.blocks = blocks_; r.lastProcessNs = lastNs_; r.why = why_; return r; }

private:
    bool midi() const { return pinfo.isInstrument || pinfo.path.compare(3, 8, "61756d66") == 0; }   // 'aumf', an effect that takes notes
    const AuParam* find(uint32_t id) const { const auto i = byId_.find(id); return i == byId_.end() ? nullptr : &params_[i->second]; }
    void touch(uint32_t id) { std::lock_guard<std::mutex> g(touchM_); if (touched_.size() < 100000) touched_.insert(id); }

    void readParams() {
        params_.clear(); byId_.clear();
        UInt32 n = 0; Boolean w = false;
        if (AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &n, &w) != noErr || !n) return;
        std::vector<AudioUnitParameterID> ids(n / sizeof(AudioUnitParameterID));
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids.data(), &n) != noErr) return;
        ids.resize(n / sizeof(AudioUnitParameterID));
        for (AudioUnitParameterID id : ids) {
            AudioUnitParameterInfo i{}; UInt32 k = sizeof i;
            if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &i, &k) != noErr) continue;
            AuParam p;
            p.id = id; p.lo = i.minValue; p.hi = i.maxValue; p.unit = i.unit;
            if ((i.flags & kAudioUnitParameterFlag_HasCFNameString) && i.cfNameString) {
                p.shown.name = text((__bridge NSString*)i.cfNameString);
                if (i.flags & kAudioUnitParameterFlag_CFNameRelease) CFRelease(i.cfNameString);
            } else p.shown.name = asciiClean(std::string(i.name, strnlen(i.name, sizeof i.name)));
            if (i.unit == kAudioUnitParameterUnit_CustomUnit && i.unitName) p.shown.units = text((__bridge NSString*)i.unitName);
            else p.shown.units = unitName(i.unit);
            p.whole = i.unit == kAudioUnitParameterUnit_Indexed || i.unit == kAudioUnitParameterUnit_Boolean;
            p.log = (i.flags & kAudioUnitParameterFlag_DisplayMask) == kAudioUnitParameterFlag_DisplayLogarithmic && p.lo > 0 && p.hi > p.lo && !p.whole;
            p.strings = (i.flags & kAudioUnitParameterFlag_ValuesHaveStrings) != 0;
            if (i.unit == kAudioUnitParameterUnit_Indexed) {
                CFArrayRef a = nullptr; UInt32 m = sizeof a;
                if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterValueStrings, kAudioUnitScope_Global, id, &a, &m) == noErr && a) {
                    for (NSObject* s in (__bridge_transfer NSArray*)a) p.names.push_back([s isKindOfClass:[NSString class]] ? text((NSString*)s) : std::string());
                }
            }
            if (p.strings || !p.names.empty()) p.shown.units.clear();   // the plug-in's own text says it
            p.shown.id = id; p.shown.defaultValue = p.norm(i.defaultValue);
            p.shown.steps = p.whole ? (int)std::clamp(std::round(p.hi - p.lo), 1.0, 100000.0) : 0;
            p.shown.readOnly = !(i.flags & kAudioUnitParameterFlag_IsWritable);
            p.shown.automatable = !p.shown.readOnly && !(i.flags & kAudioUnitParameterFlag_NonRealTime);
            p.shown.hidden = !(i.flags & kAudioUnitParameterFlag_IsReadable) && p.shown.readOnly;
            byId_[id] = params_.size();
            params_.push_back(std::move(p));
        }
    }
    static const char* unitName(AudioUnitParameterUnit u) {
        switch (u) {
            case kAudioUnitParameterUnit_Percent: return "%";
            case kAudioUnitParameterUnit_Seconds: return "s";
            case kAudioUnitParameterUnit_Milliseconds: return "ms";
            case kAudioUnitParameterUnit_Hertz: return "Hz";
            case kAudioUnitParameterUnit_Decibels: return "dB";
            case kAudioUnitParameterUnit_Cents: case kAudioUnitParameterUnit_AbsoluteCents: return "ct";
            case kAudioUnitParameterUnit_RelativeSemiTones: return "st";
            case kAudioUnitParameterUnit_Degrees: case kAudioUnitParameterUnit_Phase: return "deg";
            case kAudioUnitParameterUnit_BPM: return "BPM";
            case kAudioUnitParameterUnit_Beats: return "beats";
            case kAudioUnitParameterUnit_Octaves: return "oct";
            case kAudioUnitParameterUnit_Meters: return "m";
            default: return "";
        }
    }

    bool format(AudioUnitScope scope, double sr, int& channels) {
        for (int ch : {2, 1}) {
            AudioStreamBasicDescription f{};
            f.mSampleRate = sr; f.mFormatID = kAudioFormatLinearPCM; f.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
            f.mBytesPerPacket = f.mBytesPerFrame = 4; f.mFramesPerPacket = 1; f.mChannelsPerFrame = (UInt32)ch; f.mBitsPerChannel = 32;
            if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, scope, 0, &f, sizeof f) == noErr) { channels = ch; return true; }
        }
        return false;
    }
    void readLatency() {
        Float64 s = 0; UInt32 n = sizeof s;
        latency_ = AudioUnitGetProperty(unit, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &s, &n) == noErr ? (int)std::lround(s * rate_) : 0;
    }
    void everythingChanged() {
        AudioUnitParameter any{unit, kAUParameterListener_AnyParameter, 0, 0};
        AUParameterListenerNotify(nullptr, nullptr, &any);   // its window reads its values again
        restarts_++;
    }

    void listen() {
        AuInstance* me = this;   // (the listener goes before the instance does)
        const OSStatus e = AUEventListenerCreateWithDispatchQueue(&listener_, 0.03f, 0.03f, dispatch_get_main_queue(), ^(void*, const AudioUnitEvent* ev, UInt64, AudioUnitParameterValue) { me->heard(*ev); });
        if (e != noErr) { listener_ = nullptr; return; }
        auto add = [&](AudioUnitEventType t, AudioUnitParameterID id) {
            AudioUnitEvent ev{}; ev.mEventType = t; ev.mArgument.mParameter = {unit, id, kAudioUnitScope_Global, 0};
            AUEventListenerAddEventType(listener_, (__bridge void*)[NSNull null], &ev);
        };
        for (auto& p : params_) for (AudioUnitEventType t : std::initializer_list<AudioUnitEventType>{kAudioUnitEvent_ParameterValueChange, kAudioUnitEvent_BeginParameterChangeGesture, kAudioUnitEvent_EndParameterChangeGesture}) add(t, p.id);
        for (AudioUnitPropertyID id : std::initializer_list<AudioUnitPropertyID>{kAudioUnitProperty_Latency, kAudioUnitProperty_PresentPreset, kAudioUnitProperty_ParameterList, kAudioUnitProperty_ParameterInfo}) {
            AudioUnitEvent ev{}; ev.mEventType = kAudioUnitEvent_PropertyChange; ev.mArgument.mProperty = {unit, id, kAudioUnitScope_Global, 0};
            AUEventListenerAddEventType(listener_, (__bridge void*)[NSNull null], &ev);
        }
    }
    void heard(const AudioUnitEvent& ev) {   // main thread
        const uint32_t id = ev.mArgument.mParameter.mParameterID;
        switch (ev.mEventType) {
            case kAudioUnitEvent_ParameterValueChange: edits_++; touch(id); break;
            case kAudioUnitEvent_BeginParameterChangeGesture: begins_++; touch(id); if (sink_) sink_(evGestureBegin, id); break;
            case kAudioUnitEvent_EndParameterChangeGesture: ends_++; touch(id); if (sink_) sink_(evGestureEnd, id); break;
            case kAudioUnitEvent_PropertyChange:
                if (ev.mArgument.mProperty.mPropertyID == kAudioUnitProperty_Latency) { const int was = latency_; readLatency(); if (latency_ != was) latChanged_ = true; }
                else { restarts_++; if (ev.mArgument.mProperty.mPropertyID != kAudioUnitProperty_PresentPreset) readParams(); if (sink_) sink_(evRestart, 0); }
                break;
            default: break;
        }
    }

    NSView* cocoaView() {
        UInt32 n = 0; Boolean w = false;
        if (AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &n, &w) != noErr || n < sizeof(AudioUnitCocoaViewInfo)) return nil;
        std::vector<uint8_t> b(n);
        auto* i = (AudioUnitCocoaViewInfo*)b.data();
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, i, &n) != noErr) return nil;
        NSURL* url = (__bridge_transfer NSURL*)i->mCocoaAUViewBundleLocation;
        NSString* cls = (__bridge_transfer NSString*)i->mCocoaAUViewClass[0];
        for (size_t k = 1; k < (n - sizeof(CFURLRef)) / sizeof(CFStringRef); k++) if (i->mCocoaAUViewClass[k]) CFRelease(i->mCocoaAUViewClass[k]);
        NSBundle* bundle = url ? [NSBundle bundleWithURL:url] : nil;
        Class c = cls ? [bundle classNamed:cls] : Nil;
        if (!c || ![c instancesRespondToSelector:@selector(uiViewForAudioUnit:withSize:)]) return nil;
        id<AUCocoaUIBase> maker = [[c alloc] init];
        return [maker uiViewForAudioUnit:unit withSize:NSMakeSize(0, 0)];
    }
    NSView* controllerView() {
        UInt32 n = 0; Boolean w = false;
        if (AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_RequestViewController, kAudioUnitScope_Global, 0, &n, &w) != noErr) return nil;
        __block AUViewControllerBase* got = nil; __block bool there = false;
        void (^ask)(AUViewControllerBase*) = ^(AUViewControllerBase* c) { dispatch_async(dispatch_get_main_queue(), ^{ got = c; there = true; }); };
        if (AudioUnitSetProperty(unit, kAudioUnitProperty_RequestViewController, kAudioUnitScope_Global, 0, &ask, sizeof ask) != noErr) return nil;
        const CFAbsoluteTime until = CFAbsoluteTimeGetCurrent() + 5;
        while (!there && CFAbsoluteTimeGetCurrent() < until) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
        controller_ = got;
        NSView* v = got.view;
        if (v && (v.frame.size.width < 1 || v.frame.size.height < 1) && got.preferredContentSize.width > 0) [v setFrameSize:got.preferredContentSize];
        return v;
    }

    // ---- called back while it renders
    static OSStatus pull(void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* b) {
        auto* s = (AuInstance*)ref;
        for (UInt32 i = 0; i < b->mNumberBuffers; i++) {
            AudioBuffer& o = b->mBuffers[i];
            const float* src = s->in_ && s->inHave_ > 0 ? s->in_[std::min((int)i, s->inHave_ - 1)] : nullptr;
            if (!o.mData) { if (!src) return kAudioUnitErr_NoConnection; o.mData = const_cast<float*>(src); o.mDataByteSize = (UInt32)(frames * sizeof(float)); }
            else if (src) std::memcpy(o.mData, src, std::min<size_t>(o.mDataByteSize, frames * sizeof(float)));
            else std::memset(o.mData, 0, o.mDataByteSize);
        }
        return noErr;
    }
    static OSStatus beatAndTempo(void* ref, Float64* beat, Float64* tempo) {
        auto* s = (AuInstance*)ref; if (beat) *beat = s->beat_; if (tempo) *tempo = s->tempo_; return noErr;
    }
    static OSStatus musicalTime(void* ref, UInt32* toNext, Float32* num, UInt32* den, Float64* bar) {
        auto* s = (AuInstance*)ref;
        if (toNext) *toNext = (UInt32)std::lround((std::ceil(s->beat_) - s->beat_) * 60 / std::max(1.0, s->tempo_) * s->rate_);
        if (num) *num = 4; if (den) *den = 4;
        if (bar) *bar = std::floor(s->beat_ / 4) * 4;
        return noErr;
    }
    static OSStatus transport(void* ref, Boolean* playing, Boolean* changed, Float64* sample, Boolean* cycling, Float64* a, Float64* b) {
        auto* s = (AuInstance*)ref;
        if (playing) *playing = s->playing_;
        if (changed) { *changed = s->playing_ != s->was_; s->was_ = s->playing_; }
        if (sample) *sample = s->sample_;
        if (cycling) *cycling = false; if (a) *a = 0; if (b) *b = 0;
        return noErr;
    }

    std::vector<AuParam> params_;
    std::map<uint32_t, size_t> byId_;
    AUEventListenerRef listener_ = nullptr;
    std::mutex procM_, touchM_;
    std::set<uint32_t> touched_;
    std::vector<float> own_[2];
    const float* const* in_ = nullptr;
    int inHave_ = 0, inCh_ = 0, outCh_ = 2, block_ = 0;
    double rate_ = 48000, at_ = 0, tempo_ = 120, beat_ = 0, sample_ = 0;
    bool playing_ = false, was_ = false;
    std::atomic<bool> active_{false}, latChanged_{false};
    std::atomic<int> latency_{0}, edits_{0}, begins_{0}, ends_{0}, restarts_{0};
    std::atomic<uint64_t> blocks_{0};
    std::atomic<int64_t> lastNs_{0};
    std::string why_;
    std::function<void(uint32_t, uint32_t)> sink_;
    ALAuHolder* holder_ = nil;
    AUViewControllerBase* controller_ = nil;
};

class AuFormat : public PluginFormat {
public:
    std::string name() const override { return "au"; }
    std::vector<std::string> defaultFolders() const override { return {}; }
    std::vector<std::string> findBundles(const std::vector<std::string>&) const override { return {}; }
    bool listsAll() const override { return true; }
    std::vector<ScanResult> listAll() override {
        std::vector<ScanResult> out;
        @autoreleasepool {
            for (OSType type : std::initializer_list<OSType>{kAudioUnitType_MusicDevice, kAudioUnitType_Effect, kAudioUnitType_MusicEffect}) {
                AudioComponentDescription want{}; want.componentType = type;
                for (AVAudioUnitComponent* c in [[AVAudioUnitComponentManager sharedAudioUnitComponentManager] componentsMatchingDescription:want]) {
                    ScanResult r;
                    r.plugins.push_back(infoOf(c));
                    r.path = r.plugins[0].path; r.ok = true; r.stamp = r.plugins[0].version;
                    if (r.plugins[0].name.empty()) continue;
                    out.push_back(std::move(r));
                }
            }
        }
        return out;
    }
    ScanResult scanInProcess(const std::string& path) override {
        ScanResult r; r.path = path;
        for (ScanResult& x : listAll()) if (x.path == path) return x;
        r.error = "this Audio Unit is not installed";
        return r;
    }
    std::unique_ptr<PluginInstance> create(const PluginInfo& info, std::string& err) override {
        @autoreleasepool {
            AudioComponentDescription d{};
            AudioComponent comp = descriptionOf(info.path, d) ? AudioComponentFindNext(nullptr, &d) : nullptr;
            if (!comp) { err = "this Audio Unit is not installed"; return nullptr; }
            auto p = std::make_unique<AuInstance>();
            p->pinfo = info; p->pinfo.format = "au";
            AVAudioUnitComponent* c = [[AVAudioUnitComponentManager sharedAudioUnitComponentManager] componentsMatchingDescription:d].firstObject;
            if (c) p->pinfo = infoOf(c);
            else { p->pinfo.isInstrument = d.componentType == kAudioUnitType_MusicDevice; p->pinfo.isEffect = !p->pinfo.isInstrument; }
            if (!p->start(comp, err)) return nullptr;
            return p;
        }
    }
};

PluginFormat* auFormat() { static AuFormat f; return &f; }

}  // namespace al
