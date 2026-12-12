// ARA host in 421Thalamus (task ARA stage 2): see ara_link.h and docs/ara-plan.md.
#include "ara_link.h"
#include "../../host/plugin_api.h"
#include "../../third_party/ara_api/ARAInterface.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace al {
using namespace ARA;

namespace {
// what this host implements: ARA 2.0 (the generation every ARA 2 plug-in takes)
const ARAAPIGeneration kHostGen = kARAAPIGeneration_2_0_Final;

std::mutex gInitM;
std::set<const ARAFactory*> gInited;   // initializeARAWithConfiguration once per factory for the life of the engine

struct Src {   // an audio source: one sound file at the graph's rate
    std::shared_ptr<const std::vector<float>> L, R;
    std::string id;
    long frames = 0; double sr = 48000; int ch = 2;
    ARAAudioSourceRef ref = nullptr;
    ARAAudioModificationRef mod = nullptr;
    bool used = false, accessOn = false;
};
struct Reader { Src* s; bool f64; };
}  // namespace

struct AraLink::Impl {
    AraLink* self = nullptr;
    std::shared_ptr<PluginInstance> p;   // kept alive by the link: the document goes first, then the plug-in
    const ARAFactory* f = nullptr;
    const ARADocumentControllerInterface* dci = nullptr;
    ARADocumentControllerRef dc = nullptr;
    const ARAPlugInExtensionInstance* ext = nullptr;
    ARAMusicalContextRef mc = nullptr;
    ARARegionSequenceRef rs = nullptr;
    std::map<const void*, std::unique_ptr<Src>> srcs;   // by the left buffer (the decoded-file cache keeps it across loads)
    std::vector<ARAPlaybackRegionRef> regs;
    std::string sig;
    double bpm = 120;
    ARAContentTempoEntry tempo[2] = {{0.0, 0.0}, {0.5, 1.0}};
    ARAContentBarSignature bars = {4, 4, 0.0};
    ARADocumentControllerHostInstance host{};
    ARAAudioAccessControllerInterface audioI{};
    ARAArchivingControllerInterface archI{};
    ARAContentAccessControllerInterface contentI{};
    ARAModelUpdateControllerInterface modelI{};

    // ---- audio access (the plug-in's threads) ----
    static ARAAudioReaderHostRef ARA_CALL createReader(ARAAudioAccessControllerHostRef, ARAAudioSourceHostRef s, ARABool use64) {
        return (ARAAudioReaderHostRef) new Reader{(Src*)s, use64 != kARAFalse};
    }
    static ARABool ARA_CALL readSamples(ARAAudioAccessControllerHostRef, ARAAudioReaderHostRef r, ARASamplePosition pos, ARASampleCount n, void* const bufs[]) {
        const Reader* rd = (const Reader*)r; const Src* s = rd->s;
        if (!s || n < 0) return kARAFalse;
        const std::vector<float>* ch[2] = {s->L.get(), s->R.get()};
        for (int c = 0; c < s->ch; c++) {
            const std::vector<float>& v = *ch[c < 2 ? c : 1];
            for (ARASampleCount i = 0; i < n; i++) {
                const long long k = pos + i;
                const float x = (k >= 0 && k < (long long)v.size()) ? v[(size_t)k] : 0.f;
                if (rd->f64) ((double*)bufs[c])[i] = x; else ((float*)bufs[c])[i] = x;
            }
        }
        return kARATrue;
    }
    static void ARA_CALL destroyReader(ARAAudioAccessControllerHostRef, ARAAudioReaderHostRef r) { delete (Reader*)r; }
    // ---- archiving: stage 3 (the plug-in's edits are not saved in the project yet) ----
    static ARASize ARA_CALL archSize(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef) { return 0; }
    static ARABool ARA_CALL archRead(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef, ARASize, ARASize, ARAByte*) { return kARAFalse; }
    static ARABool ARA_CALL archWrite(ARAArchivingControllerHostRef, ARAArchiveWriterHostRef, ARASize, ARASize, const ARAByte*) { return kARAFalse; }
    static void ARA_CALL archProgress(ARAArchivingControllerHostRef, float) {}
    static ARAPersistentID ARA_CALL archId(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef) { return nullptr; }
    // ---- content access: the song's tempo (one tempo, the engine's line) and 4/4 ----
    enum { kTempoReader = 1, kBarsReader = 2 };
    static ARABool ARA_CALL mcAvail(ARAContentAccessControllerHostRef, ARAMusicalContextHostRef, ARAContentType t) {
        return (t == kARAContentTypeTempoEntries || t == kARAContentTypeBarSignatures) ? kARATrue : kARAFalse;
    }
    static ARAContentGrade ARA_CALL mcGrade(ARAContentAccessControllerHostRef, ARAMusicalContextHostRef, ARAContentType) { return kARAContentGradeAdjusted; }
    static ARAContentReaderHostRef ARA_CALL mcReader(ARAContentAccessControllerHostRef, ARAMusicalContextHostRef, ARAContentType t, const ARAContentTimeRange*) {
        return t == kARAContentTypeTempoEntries ? (ARAContentReaderHostRef)(intptr_t)kTempoReader : t == kARAContentTypeBarSignatures ? (ARAContentReaderHostRef)(intptr_t)kBarsReader : nullptr;
    }
    static ARABool ARA_CALL asAvail(ARAContentAccessControllerHostRef, ARAAudioSourceHostRef, ARAContentType) { return kARAFalse; }
    static ARAContentGrade ARA_CALL asGrade(ARAContentAccessControllerHostRef, ARAAudioSourceHostRef, ARAContentType) { return kARAContentGradeInitial; }
    static ARAContentReaderHostRef ARA_CALL asReader(ARAContentAccessControllerHostRef, ARAAudioSourceHostRef, ARAContentType, const ARAContentTimeRange*) { return nullptr; }
    static ARAInt32 ARA_CALL evCount(ARAContentAccessControllerHostRef, ARAContentReaderHostRef r) {
        return (intptr_t)r == kTempoReader ? 2 : (intptr_t)r == kBarsReader ? 1 : 0;
    }
    static const void* ARA_CALL evData(ARAContentAccessControllerHostRef h, ARAContentReaderHostRef r, ARAInt32 i) {
        const Impl* d = (const Impl*)h;
        if ((intptr_t)r == kTempoReader && i >= 0 && i < 2) return &d->tempo[i];
        if ((intptr_t)r == kBarsReader && i == 0) return &d->bars;
        return nullptr;
    }
    static void ARA_CALL evDone(ARAContentAccessControllerHostRef, ARAContentReaderHostRef) {}
    // ---- model updates: analysis progress for the page (stage 5 reads the content back) ----
    static void ARA_CALL progress(ARAModelUpdateControllerHostRef h, ARAAudioSourceHostRef, ARAAnalysisProgressState st, float v) {
        AraLink* l = ((Impl*)h)->self; if (l) l->progress_.store(st == kARAAnalysisProgressCompleted ? 2.f : std::max(0.f, std::min(1.f, v)));
    }
    static void ARA_CALL srcChanged(ARAModelUpdateControllerHostRef, ARAAudioSourceHostRef, const ARAContentTimeRange*, ARAContentUpdateFlags) {}
    static void ARA_CALL modChanged(ARAModelUpdateControllerHostRef, ARAAudioModificationHostRef, const ARAContentTimeRange*, ARAContentUpdateFlags) {}
    static void ARA_CALL regChanged(ARAModelUpdateControllerHostRef, ARAPlaybackRegionHostRef, const ARAContentTimeRange*, ARAContentUpdateFlags) {}
    static void ARA_CALL docChanged(ARAModelUpdateControllerHostRef) {}

    void fill() {
        audioI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioAccessControllerInterface, destroyAudioReader), &createReader, &readSamples, &destroyReader};
        archI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAArchivingControllerInterface, getDocumentArchiveID), &archSize, &archRead, &archWrite, &archProgress, &archProgress, &archId};
        contentI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAContentAccessControllerInterface, destroyContentReader), &mcAvail, &mcGrade, &mcReader, &asAvail, &asGrade, &asReader, &evCount, &evData, &evDone};
        modelI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAModelUpdateControllerInterface, notifyDocumentDataChanged), &progress, &srcChanged, &modChanged, &regChanged, &docChanged};
        ARAAudioAccessControllerHostRef me = (ARAAudioAccessControllerHostRef)this;
        host = {ARA_IMPLEMENTED_STRUCT_SIZE(ARADocumentControllerHostInstance, playbackControllerInterface),
                me, &audioI, (ARAArchivingControllerHostRef)this, &archI, (ARAContentAccessControllerHostRef)this, &contentI,
                (ARAModelUpdateControllerHostRef)this, &modelI, nullptr, nullptr};
    }
    void setTempo(double b) {
        bpm = b > 1 ? b : 120;
        tempo[0] = {0.0, 0.0}; tempo[1] = {60.0 / bpm, 1.0};
    }
};

std::shared_ptr<AraLink> AraLink::make(std::shared_ptr<PluginInstance> p, const std::string& name, std::string& err) {
    const ARAFactory* f = p ? (const ARAFactory*)p->araFactory() : nullptr;
    if (!f) { err = "the plug-in offers no ARA"; return nullptr; }
    if (f->structSize < kARAFactoryMinSize) { err = "the plug-in's ARA factory is too old"; return nullptr; }
    if (f->lowestSupportedApiGeneration > kHostGen || f->highestSupportedApiGeneration < kHostGen) { err = "the plug-in does not speak ARA 2.0"; return nullptr; }
    {
        std::lock_guard<std::mutex> g(gInitM);
        if (!gInited.count(f)) {
            ARAInterfaceConfiguration cfg = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAInterfaceConfiguration, assertFunctionAddress), kHostGen, nullptr};
            f->initializeARAWithConfiguration(&cfg);
            gInited.insert(f);
        }
    }
    std::shared_ptr<AraLink> l(new AraLink());
    l->d_ = new Impl(); Impl& d = *l->d_;
    d.self = l.get(); d.p = p; d.f = f; d.fill();
    l->factoryName = f->plugInName ? f->plugInName : "";
    const std::string docName = "Fortuan 4:2:1 " + name;
    ARADocumentProperties dp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARADocumentProperties, name), docName.c_str()};
    const ARADocumentControllerInstance* dci = f->createDocumentControllerWithDocument(&d.host, &dp);
    if (!dci || !dci->documentControllerInterface) { err = "the plug-in made no ARA document"; return nullptr; }
    d.dc = dci->documentControllerRef; d.dci = dci->documentControllerInterface;
    d.dci->beginEditing(d.dc);
    ARAMusicalContextProperties mp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAMusicalContextProperties, color), "Song", 0, nullptr};
    d.mc = d.dci->createMusicalContext(d.dc, (ARAMusicalContextHostRef)&d, &mp);
    ARARegionSequenceProperties rp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARARegionSequenceProperties, color), name.c_str(), 0, d.mc, nullptr};
    d.rs = d.dci->createRegionSequence(d.dc, (ARARegionSequenceHostRef)&d, &rp);
    d.dci->endEditing(d.dc);
    const ARAPlugInInstanceRoleFlags roles = kARAPlaybackRendererRole | kARAEditorRendererRole | kARAEditorViewRole;
    d.ext = (const ARAPlugInExtensionInstance*)d.p->araBind((void*)d.dc, roles, roles);
    if (!d.ext || !d.ext->playbackRendererInterface) { err = "the plug-in refused to bind to the ARA document"; d.ext = nullptr; d.p.reset(); return nullptr; }
    return l;
}

std::string AraLink::setClips(const std::vector<AraClip>& clips, double sr, double bpm) {
    Impl& d = *d_;
    std::string sig = std::to_string(sr) + "|" + std::to_string(bpm);
    for (const AraClip& c : clips) sig += "|" + std::to_string((uintptr_t)c.L.get()) + ":" + std::to_string(c.at) + ":" + std::to_string(c.off) + ":" + std::to_string(c.len);
    if (sig == d.sig) return "";
    // keep the audio thread out while the plug-in is switched off and its regions change
    hold_.store(true);
    for (int i = 0; busy_.load() && i < 2000; i++) std::this_thread::sleep_for(std::chrono::microseconds(500));
    if (busy_.load()) { hold_.store(false); return "ARA: the audio thread did not let go; regions not changed"; }
    d.p->araSuspend(true);
    const ARAPlaybackRendererInterface* pri = d.ext->playbackRendererInterface;
    const ARAEditorRendererInterface* eri = d.ext->editorRendererInterface;
    for (auto& kv : d.srcs) kv.second->used = false;
    for (const AraClip& c : clips) { auto it = d.srcs.find(c.L.get()); if (it != d.srcs.end()) it->second->used = true; }
    for (auto& kv : d.srcs) if (!kv.second->used && kv.second->accessOn) { d.dci->enableAudioSourceSamplesAccess(d.dc, kv.second->ref, kARAFalse); kv.second->accessOn = false; }
    d.dci->beginEditing(d.dc);
    for (ARAPlaybackRegionRef r : d.regs) {
        pri->removePlaybackRegion(d.ext->playbackRendererRef, r);
        if (eri) eri->removePlaybackRegion(d.ext->editorRendererRef, r);
        d.dci->destroyPlaybackRegion(d.dc, r);
    }
    d.regs.clear();
    for (auto it = d.srcs.begin(); it != d.srcs.end();) {
        if (it->second->used) { ++it; continue; }
        d.dci->destroyAudioModification(d.dc, it->second->mod);
        d.dci->destroyAudioSource(d.dc, it->second->ref);
        it = d.srcs.erase(it);
    }
    if (std::fabs(bpm - d.bpm) > 1e-9) {
        d.setTempo(bpm);
        d.dci->updateMusicalContextContent(d.dc, d.mc, nullptr, kARAContentUpdateEverythingChanged);
    }
    std::vector<Src*> fresh;
    for (const AraClip& c : clips) {
        if (!c.L || c.len <= 0) continue;
        auto it = d.srcs.find(c.L.get());
        if (it == d.srcs.end()) {
            std::unique_ptr<Src> s(new Src());
            s->L = c.L; s->R = c.R ? c.R : c.L; s->frames = (long)c.L->size(); s->sr = sr; s->ch = (c.R && c.R.get() != c.L.get()) ? 2 : 1;
            s->id = c.src.empty() ? "src" + std::to_string(d.srcs.size()) : c.src;
            ARAAudioSourceProperties ap = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioSourceProperties, merits64BitSamples), s->id.c_str(), s->id.c_str(),
                                           (ARASampleCount)s->frames, sr, (ARAChannelCount)s->ch, kARAFalse};
            s->ref = d.dci->createAudioSource(d.dc, (ARAAudioSourceHostRef)s.get(), &ap);
            const std::string mid = s->id + "#edit";
            ARAAudioModificationProperties mp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioModificationProperties, persistentID), s->id.c_str(), mid.c_str()};
            s->mod = s->ref ? d.dci->createAudioModification(d.dc, s->ref, (ARAAudioModificationHostRef)s.get(), &mp) : nullptr;
            if (!s->ref || !s->mod) continue;
            s->used = true; fresh.push_back(s.get());
            it = d.srcs.emplace(c.L.get(), std::move(s)).first;
        }
        ARAPlaybackRegionProperties pp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAPlaybackRegionProperties, color), kARAPlaybackTransformationNoChanges,
                                          c.off / sr, c.len / sr, c.at / sr, c.len / sr, nullptr, d.rs, it->second->id.c_str(), nullptr};
        ARAPlaybackRegionRef r = d.dci->createPlaybackRegion(d.dc, it->second->mod, (ARAPlaybackRegionHostRef)it->second.get(), &pp);
        if (!r) continue;
        d.regs.push_back(r);
        pri->addPlaybackRegion(d.ext->playbackRendererRef, r);
        if (eri) eri->addPlaybackRegion(d.ext->editorRendererRef, r);
    }
    d.dci->endEditing(d.dc);
    for (auto& kv : d.srcs) if (!kv.second->accessOn) { d.dci->enableAudioSourceSamplesAccess(d.dc, kv.second->ref, kARATrue); kv.second->accessOn = true; }
    const bool back = d.p->araSuspend(false);
    d.sig = sig;
    nRegions_.store((int)d.regs.size()); nSources_.store((int)d.srcs.size());
    hold_.store(false);
    return "ARA: " + std::to_string(d.regs.size()) + " region(s), " + std::to_string(d.srcs.size()) + " source(s)" + (fresh.empty() ? "" : ", " + std::to_string(fresh.size()) + " new") + (back ? "" : "; the plug-in did not switch back on");
}

AraLink::~AraLink() {
    std::unique_ptr<Impl> own(d_);
    if (!d_ || !d_->dci) return;
    Impl& d = *d_;
    if (d.ext && !d.regs.empty()) {   // the regions leave the plug-in (switched off) before they are destroyed
        d.p->araSuspend(true);
        for (ARAPlaybackRegionRef r : d.regs) {
            d.ext->playbackRendererInterface->removePlaybackRegion(d.ext->playbackRendererRef, r);
            if (d.ext->editorRendererInterface) d.ext->editorRendererInterface->removePlaybackRegion(d.ext->editorRendererRef, r);
        }
    }
    for (auto& kv : d.srcs) if (kv.second->accessOn) d.dci->enableAudioSourceSamplesAccess(d.dc, kv.second->ref, kARAFalse);
    d.dci->beginEditing(d.dc);
    for (ARAPlaybackRegionRef r : d.regs) d.dci->destroyPlaybackRegion(d.dc, r);
    for (auto& kv : d.srcs) { d.dci->destroyAudioModification(d.dc, kv.second->mod); d.dci->destroyAudioSource(d.dc, kv.second->ref); }
    if (d.rs) d.dci->destroyRegionSequence(d.dc, d.rs);
    if (d.mc) d.dci->destroyMusicalContext(d.dc, d.mc);
    d.dci->endEditing(d.dc);
    d.dci->destroyDocumentController(d.dc);
}

}  // namespace al
