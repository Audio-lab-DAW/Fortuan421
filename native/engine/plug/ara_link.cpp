// ARA host in 421Thalamus (task ARA): see ara_link.h and docs/ara-plan.md.
#include "ara_link.h"
#include "plug_ui.h"
#include "../../host/plugin_api.h"
#include "../../third_party/ara_api/ARAInterface.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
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

std::string js(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
std::string num(double v) { if (!std::isfinite(v)) return "0"; char b[40]; std::snprintf(b, sizeof b, "%.9g", v); return b; }

struct Src {   // an audio source: one sound file at the graph's rate, and the plug-in's edit of it
    std::shared_ptr<const std::vector<float>> L, R;
    std::string id, modId;
    long frames = 0; double sr = 48000; int ch = 2;
    ARAAudioSourceRef ref = nullptr;
    ARAAudioModificationRef mod = nullptr;
    bool accessOn = false;
    int users = 0;          // playback regions on it, over every track
    float progress = -1;    // analysis: -1 none, 0..1, 2 done
};
struct Reader { Src* s; bool f64; };
struct ArchIO { const std::vector<uint8_t>* in = nullptr; std::vector<uint8_t>* out = nullptr; std::string id; };

// the song's musical context (araSetContext) and saved edits (araSetArchives); main thread only
struct SongCtx { std::vector<ARAContentTempoEntry> tempo; ARAContentBarSignature bar = {4, 4, 0.0}; long stamp = 0; } gCtx;
std::map<std::string, AraArchive> gArch;   // by factory id
long gArchEpoch = 0;
std::mutex gEvM; std::vector<std::string> gEv;   // event lines for araPump (plug-ins may ask for Play from any call)
void ev(const std::string& fields) { std::lock_guard<std::mutex> g(gEvM); if (gEv.size() < 4096) gEv.push_back("{\"ev\":\"ara\"," + fields + "}"); }
std::atomic<int> gDocCount{0};
}  // namespace

struct AraDoc;
struct AraLink::Lv { std::vector<AraClip> c; bool flat = true; };

struct AraLink::Impl {
    AraLink* self = nullptr;
    std::shared_ptr<AraDoc> doc;
    std::shared_ptr<PluginInstance> p;   // kept alive by the link: its regions leave the document first
    const ARAPlugInExtensionInstance* ext = nullptr;
    ARARegionSequenceRef rs = nullptr;
    std::string name;
    struct Reg { ARAPlaybackRegionRef ref = nullptr; Src* s = nullptr; long at = 0, off = 0, len = 0; bool keep = false; std::string id; };
    std::vector<std::unique_ptr<Reg>> regs;   // in the clips' order
    std::string sig;
};

struct AraDoc {
    std::thread::id home = std::this_thread::get_id();   // the thread it was made on: the plug-in wants all its calls there
    const ARAFactory* f = nullptr;
    std::string fid, name;
    const ARADocumentControllerInterface* dci = nullptr;
    ARADocumentControllerRef dc = nullptr;
    ARAMusicalContextRef mc = nullptr;
    std::map<std::string, std::unique_ptr<Src>> srcs;   // by persistent id (the sound file's name)
    std::vector<AraLink::Impl*> links;
    std::vector<std::weak_ptr<PluginInstance>> bound;   // every instance bound to the controller: it outlives them all
    std::vector<ARAContentTempoEntry> tempo = {{0.0, 0.0}, {0.5, 1.0}};
    ARAContentBarSignature bar = {4, 4, 0.0};
    long ctxStamp = -1, epoch = 0;
    bool docRestored = false, changed = false;
    ARADocumentControllerHostInstance host{};
    ARAAudioAccessControllerInterface audioI{};
    ARAArchivingControllerInterface archI{};
    ARAContentAccessControllerInterface contentI{};
    ARAModelUpdateControllerInterface modelI{};
    ARAPlaybackControllerInterface playI{};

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
    // ---- archiving: the plug-in's edits as bytes, kept by the engine and saved with the song by the app ----
    static ARASize ARA_CALL archSize(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef r) { const ArchIO* a = (const ArchIO*)r; return a && a->in ? (ARASize)a->in->size() : 0; }
    static ARABool ARA_CALL archRead(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef r, ARASize pos, ARASize len, ARAByte* buf) {
        const ArchIO* a = (const ArchIO*)r;
        if (!a || !a->in || pos > a->in->size() || len > a->in->size() - pos) return kARAFalse;
        if (len) std::memcpy(buf, a->in->data() + pos, len);
        return kARATrue;
    }
    static ARABool ARA_CALL archWrite(ARAArchivingControllerHostRef, ARAArchiveWriterHostRef w, ARASize pos, ARASize len, const ARAByte* buf) {
        ArchIO* a = (ArchIO*)w;
        if (!a || !a->out || pos > ((size_t)1 << 31) || len > ((size_t)1 << 31)) return kARAFalse;
        if (a->out->size() < pos + len) a->out->resize(pos + len);
        if (len) std::memcpy(a->out->data() + pos, buf, len);
        return kARATrue;
    }
    static void ARA_CALL archProgress(ARAArchivingControllerHostRef, float) {}
    static ARAPersistentID ARA_CALL archId(ARAArchivingControllerHostRef, ARAArchiveReaderHostRef r) { const ArchIO* a = (const ArchIO*)r; return a ? a->id.c_str() : nullptr; }
    // ---- content access: the song's tempo map and bar signature ----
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
    static ARAInt32 ARA_CALL evCount(ARAContentAccessControllerHostRef h, ARAContentReaderHostRef r) {
        const AraDoc* d = (const AraDoc*)h;
        return (intptr_t)r == kTempoReader ? (ARAInt32)d->tempo.size() : (intptr_t)r == kBarsReader ? 1 : 0;
    }
    static const void* ARA_CALL evData(ARAContentAccessControllerHostRef h, ARAContentReaderHostRef r, ARAInt32 i) {
        const AraDoc* d = (const AraDoc*)h;
        if ((intptr_t)r == kTempoReader && i >= 0 && i < (ARAInt32)d->tempo.size()) return &d->tempo[(size_t)i];
        if ((intptr_t)r == kBarsReader && i == 0) return &d->bar;
        return nullptr;
    }
    static void ARA_CALL evDone(ARAContentAccessControllerHostRef, ARAContentReaderHostRef) {}
    // ---- model updates (only inside notifyModelUpdates, araPump): analysis progress, changed content ----
    static void ARA_CALL progress(ARAModelUpdateControllerHostRef, ARAAudioSourceHostRef sh, ARAAnalysisProgressState st, float v) {
        Src* s = (Src*)sh; if (!s) return;
        s->progress = st == kARAAnalysisProgressCompleted ? 2.f : std::max(0.f, std::min(1.f, v));
        ev("\"k\":\"progress\",\"src\":" + js(s->id) + ",\"v\":" + num(s->progress));
    }
    void touched(const char* what, const Src* s) {
        changed = true;
        ev(std::string("\"k\":\"changed\",\"what\":\"") + what + "\",\"doc\":" + js(fid) + (s ? ",\"src\":" + js(s->id) : std::string()));
    }
    static void ARA_CALL srcChanged(ARAModelUpdateControllerHostRef h, ARAAudioSourceHostRef s, const ARAContentTimeRange*, ARAContentUpdateFlags) { ((AraDoc*)h)->touched("source", (const Src*)s); }
    static void ARA_CALL modChanged(ARAModelUpdateControllerHostRef h, ARAAudioModificationHostRef s, const ARAContentTimeRange*, ARAContentUpdateFlags) { ((AraDoc*)h)->touched("edit", (const Src*)s); }
    static void ARA_CALL regChanged(ARAModelUpdateControllerHostRef h, ARAPlaybackRegionHostRef r, const ARAContentTimeRange*, ARAContentUpdateFlags) {
        const AraLink::Impl::Reg* g = (const AraLink::Impl::Reg*)r; ((AraDoc*)h)->touched("region", g ? g->s : nullptr);
    }
    static void ARA_CALL docChanged(ARAModelUpdateControllerHostRef h) { ((AraDoc*)h)->touched("document", nullptr); }
    // ---- playback control: the plug-in's own Play, Stop and Locate drive the song (the app does it, from the event) ----
    static void ARA_CALL askPlay(ARAPlaybackControllerHostRef) { ev("\"k\":\"play\""); }
    static void ARA_CALL askStop(ARAPlaybackControllerHostRef) { ev("\"k\":\"stop\""); }
    static void ARA_CALL askLocate(ARAPlaybackControllerHostRef, ARATimePosition t) { ev("\"k\":\"locate\",\"t\":" + num(t)); }
    static void ARA_CALL askCycle(ARAPlaybackControllerHostRef, ARATimePosition t, ARATimeDuration d) { ev("\"k\":\"cycle\",\"t\":" + num(t) + ",\"d\":" + num(d)); }
    static void ARA_CALL askCycleOn(ARAPlaybackControllerHostRef, ARABool on) { ev(std::string("\"k\":\"cycleOn\",\"on\":") + (on ? "true" : "false")); }

    void fill() {
        audioI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioAccessControllerInterface, destroyAudioReader), &createReader, &readSamples, &destroyReader};
        archI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAArchivingControllerInterface, getDocumentArchiveID), &archSize, &archRead, &archWrite, &archProgress, &archProgress, &archId};
        contentI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAContentAccessControllerInterface, destroyContentReader), &mcAvail, &mcGrade, &mcReader, &asAvail, &asGrade, &asReader, &evCount, &evData, &evDone};
        modelI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAModelUpdateControllerInterface, notifyDocumentDataChanged), &progress, &srcChanged, &modChanged, &regChanged, &docChanged};
        playI = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAPlaybackControllerInterface, requestEnableCycle), &askPlay, &askStop, &askLocate, &askCycle, &askCycleOn};
        host = {ARA_IMPLEMENTED_STRUCT_SIZE(ARADocumentControllerHostInstance, playbackControllerInterface),
                (ARAAudioAccessControllerHostRef)this, &audioI, (ARAArchivingControllerHostRef)this, &archI, (ARAContentAccessControllerHostRef)this, &contentI,
                (ARAModelUpdateControllerHostRef)this, &modelI, (ARAPlaybackControllerHostRef)this, &playI};
    }
    // the song's context when it changed (inside an edit cycle)
    void context(double bpm) {
        if (gCtx.tempo.size() >= 2) {
            if (ctxStamp == gCtx.stamp) return;
            tempo = gCtx.tempo; bar = gCtx.bar; ctxStamp = gCtx.stamp;
        } else {
            const double b = bpm > 1 ? bpm : 120;
            if (tempo.size() == 2 && tempo[0].timePosition == 0 && std::fabs(tempo[1].timePosition - 60.0 / b) < 1e-12) return;
            tempo = {{0.0, 0.0}, {60.0 / b, 1.0}};
        }
        dci->updateMusicalContextContent(dc, mc, nullptr, kARAContentUpdateEverythingChanged);
    }
    bool archiveFits(const std::string& id) const {
        if (!f || id.empty()) return false;
        if (f->documentArchiveID && id == f->documentArchiveID) return true;
        for (ARASize i = 0; f->compatibleDocumentArchiveIDs && i < f->compatibleDocumentArchiveIDsCount; i++)
            if (f->compatibleDocumentArchiveIDs[i] && id == f->compatibleDocumentArchiveIDs[i]) return true;
        return false;
    }
    // sources just made get their saved edits back (inside the edit cycle that made them). Answers how many were asked for.
    int restore(const std::vector<Src*>& fresh, std::string& note) {
        auto it = gArch.find(fid);
        if (it == gArch.end() || it->second.data.empty() || fresh.empty()) return 0;
        if (!archiveFits(it->second.archiveId)) { note = "; saved edits are from a version of the plug-in this one cannot read"; return 0; }
        std::vector<ARAPersistentID> sid, mid;
        for (Src* s : fresh) { sid.push_back(s->id.c_str()); mid.push_back(s->modId.c_str()); }
        ARARestoreObjectsFilter flt = {ARA_IMPLEMENTED_STRUCT_SIZE(ARARestoreObjectsFilter, audioModificationCurrentIDs), docRestored ? kARAFalse : kARATrue,
                                       sid.size(), sid.data(), nullptr, mid.size(), mid.data(), nullptr};
        ArchIO io; io.in = &it->second.data; io.id = it->second.archiveId;
        const bool ok = dci->restoreObjectsFromArchive(dc, (ARAArchiveReaderHostRef)&io, &flt) != kARAFalse;
        docRestored = true;
        if (!ok) note = "; the plug-in could not read all saved edits";
        return (int)fresh.size();
    }
    bool store(std::vector<uint8_t>& out) {
        ArchIO io; io.out = &out;
        return dci->storeObjectsToArchive(dc, (ARAArchiveWriterHostRef)&io, nullptr) != kARAFalse;
    }
    // sources no clip plays any more go (their edits with them: the archive of the song's last save still has them)
    void dropUnused() {
        std::vector<Src*> gone;
        for (auto& kv : srcs) if (kv.second->users <= 0) gone.push_back(kv.second.get());
        if (gone.empty()) return;
        for (Src* s : gone) if (s->accessOn) { dci->enableAudioSourceSamplesAccess(dc, s->ref, kARAFalse); s->accessOn = false; }
        dci->beginEditing(dc);
        for (Src* s : gone) { dci->destroyAudioModification(dc, s->mod); dci->destroyAudioSource(dc, s->ref); }
        dci->endEditing(dc);
        for (auto it = srcs.begin(); it != srcs.end();) { if (it->second->users <= 0) it = srcs.erase(it); else ++it; }
    }
    bool idle() {   // no track uses it and every instance that was bound to it is gone
        if (!links.empty()) return false;
        for (auto& w : bound) if (!w.expired()) return false;
        return true;
    }
    ~AraDoc() {
        if (!dci) return;
        for (auto& kv : srcs) if (kv.second->accessOn) dci->enableAudioSourceSamplesAccess(dc, kv.second->ref, kARAFalse);
        dci->beginEditing(dc);
        for (auto& kv : srcs) { dci->destroyAudioModification(dc, kv.second->mod); dci->destroyAudioSource(dc, kv.second->ref); }
        if (mc) dci->destroyMusicalContext(dc, mc);
        dci->endEditing(dc);
        dci->destroyDocumentController(dc);
        gDocCount.fetch_sub(1);
    }
};

namespace {
std::map<const ARAFactory*, std::shared_ptr<AraDoc>> gDocs;   // main thread only

// documents nothing is bound to any more are closed (their edits are kept for an undo, until another song is opened)
void reap(bool keepEdits) {
    for (auto it = gDocs.begin(); it != gDocs.end();) {
        AraDoc& d = *it->second;
        if (!d.idle()) { ++it; continue; }
        if (keepEdits && d.epoch == gArchEpoch && !d.srcs.empty()) {
            AraArchive a; a.factory = d.fid; a.name = d.name; a.archiveId = d.f->documentArchiveID ? d.f->documentArchiveID : "";
            if (d.store(a.data) && !a.data.empty()) gArch[d.fid] = std::move(a);
        }
        it = gDocs.erase(it);
    }
}
}  // namespace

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
    std::shared_ptr<AraDoc> doc;
    auto it = gDocs.find(f);
    if (it != gDocs.end()) doc = it->second;
    else {
        doc = std::make_shared<AraDoc>();
        doc->f = f; doc->fid = f->factoryID ? f->factoryID : ""; doc->name = f->plugInName ? f->plugInName : ""; doc->epoch = gArchEpoch; doc->fill();
        ARADocumentProperties dp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARADocumentProperties, name), "Fortuan"};
        const ARADocumentControllerInstance* dci = f->createDocumentControllerWithDocument(&doc->host, &dp);
        if (!dci || !dci->documentControllerInterface) { err = "the plug-in made no ARA document"; return nullptr; }
        doc->dc = dci->documentControllerRef; doc->dci = dci->documentControllerInterface;
        gDocCount.fetch_add(1);
        doc->dci->beginEditing(doc->dc);
        ARAMusicalContextProperties mp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAMusicalContextProperties, color), "Song", 0, nullptr};
        doc->mc = doc->dci->createMusicalContext(doc->dc, (ARAMusicalContextHostRef)doc.get(), &mp);
        doc->dci->endEditing(doc->dc);
        gDocs[f] = doc;
    }
    std::shared_ptr<AraLink> l(new AraLink(), [](AraLink* x) { plugUiSync([x] { delete x; }); });   // its regions leave the document on the main thread, whoever lets go last
    l->d_ = new Impl(); Impl& d = *l->d_;
    d.self = l.get(); d.p = p; d.doc = doc; d.name = name;
    l->factoryName = doc->name; l->factoryId = doc->fid;
    doc->dci->beginEditing(doc->dc);
    ARARegionSequenceProperties rp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARARegionSequenceProperties, color), d.name.c_str(), (ARAInt32)doc->links.size(), doc->mc, nullptr};
    d.rs = doc->dci->createRegionSequence(doc->dc, (ARARegionSequenceHostRef)&d, &rp);
    doc->dci->endEditing(doc->dc);
    const ARAPlugInInstanceRoleFlags roles = kARAPlaybackRendererRole | kARAEditorRendererRole | kARAEditorViewRole;
    d.ext = (const ARAPlugInExtensionInstance*)d.p->araBind((void*)doc->dc, roles, roles);
    if (!d.ext || !d.ext->playbackRendererInterface) {
        err = "the plug-in refused to bind to the ARA document"; d.ext = nullptr;
        return nullptr;   // ~AraLink takes the region sequence back
    }
    doc->bound.erase(std::remove_if(doc->bound.begin(), doc->bound.end(), [](const std::weak_ptr<PluginInstance>& w) { return w.expired(); }), doc->bound.end());
    doc->bound.push_back(p);
    doc->links.push_back(&d);
    return l;
}

std::string AraLink::setClips(const std::vector<AraClip>& clips, double sr, double bpm) {
    Impl& d = *d_; AraDoc& D = *d.doc;
    if (!d.ext) return "";
    std::string sig = std::to_string(sr) + "|" + std::to_string(bpm) + "|" + std::to_string(gCtx.stamp) + "|" + std::to_string(gArchEpoch);
    for (const AraClip& c : clips)
        sig += "|" + std::to_string((uintptr_t)c.L.get()) + ":" + std::to_string(c.at) + ":" + std::to_string(c.off) + ":" + std::to_string(c.len) + ":" + num(c.gain) + ":" +
               std::to_string(c.fi) + ":" + std::to_string(c.fo) + ":" + num(c.ki) + ":" + num(c.ko) + (c.si ? "s" : "") + (c.so ? "S" : "") + ":" + c.id;
    if (sig == d.sig) return "";
    typedef Impl::Reg Reg;
    // what is wanted: one region per clip; a region that exists on the same sound file is kept (and moved when the clip moved)
    struct Want { const AraClip* c; std::string id; Src* s = nullptr; Reg* reuse = nullptr; };
    std::vector<Want> want;
    for (const AraClip& c : clips) {
        if (!c.L || c.len <= 0) continue;
        Want w; w.c = &c; w.id = c.src.empty() ? "buffer-" + std::to_string((uintptr_t)c.L.get()) : c.src;
        auto it = D.srcs.find(w.id); if (it != D.srcs.end()) w.s = it->second.get();
        want.push_back(w);
    }
    for (auto& r : d.regs) r->keep = false;
    for (int pass = 0; pass < 2; pass++)   // first the regions that stand exactly where a clip is, then any on the same file
        for (Want& w : want) {
            if (w.reuse || !w.s) continue;
            for (auto& r : d.regs) {
                if (r->keep || r->s != w.s) continue;
                if (pass == 0 && (r->at != w.c->at || r->off != w.c->off || r->len != w.c->len)) continue;
                r->keep = true; w.reuse = r.get(); break;
            }
        }
    bool setChanges = false;
    for (const Want& w : want) if (!w.reuse) setChanges = true;
    for (auto& r : d.regs) if (!r->keep) setChanges = true;
    // a sound file whose samples changed under the same name (another rate, rendered again): the plug-in reads it again
    std::vector<std::pair<Src*, const AraClip*>> swapped;
    for (const Want& w : want) if (w.s && (w.s->L.get() != w.c->L.get() || w.s->sr != sr)) {
        bool seen = false; for (auto& sw : swapped) if (sw.first == w.s) seen = true;
        if (!seen) swapped.push_back({w.s, w.c});
    }
    for (auto& sw : swapped) if (sw.first->accessOn) { D.dci->enableAudioSourceSamplesAccess(D.dc, sw.first->ref, kARAFalse); sw.first->accessOn = false; }
    const ARAPlaybackRendererInterface* pri = d.ext->playbackRendererInterface;
    const ARAEditorRendererInterface* eri = d.ext->editorRendererInterface;
    if (setChanges) {   // the set of regions changes: the plug-in must not render meanwhile (ARA's rule), the audio thread is kept out
        hold_.store(true); holds_.fetch_add(1);
        for (int i = 0; busy_.load() && i < 2000; i++) std::this_thread::sleep_for(std::chrono::microseconds(500));
        if (busy_.load()) { hold_.store(false); return "ARA: the audio thread did not let go; regions not changed"; }
        d.p->araSuspend(true);
    }
    D.dci->beginEditing(D.dc);
    D.context(bpm);
    auto srcProps = [&](Src* s) {
        return ARAAudioSourceProperties{ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioSourceProperties, merits64BitSamples), s->id.c_str(), s->id.c_str(),
                                        (ARASampleCount)s->frames, s->sr, (ARAChannelCount)s->ch, kARAFalse};
    };
    auto fillSrc = [&](Src* s, const AraClip& c) {
        s->L = c.L; s->R = c.R ? c.R : c.L; s->frames = (long)c.L->size(); s->sr = sr; s->ch = (c.R && c.R.get() != c.L.get()) ? 2 : 1;
    };
    for (auto& sw : swapped) {
        fillSrc(sw.first, *sw.second);
        const ARAAudioSourceProperties ap = srcProps(sw.first);
        D.dci->updateAudioSourceProperties(D.dc, sw.first->ref, &ap);
        D.dci->updateAudioSourceContent(D.dc, sw.first->ref, nullptr, kARAContentUpdateEverythingChanged);
    }
    std::vector<Src*> fresh;
    for (Want& w : want) {
        if (w.s) continue;
        auto it = D.srcs.find(w.id);
        if (it != D.srcs.end()) { w.s = it->second.get(); continue; }   // made for an earlier clip of this call
        std::unique_ptr<Src> s(new Src());
        s->id = w.id; s->modId = w.id + "#edit"; fillSrc(s.get(), *w.c);
        const ARAAudioSourceProperties ap = srcProps(s.get());
        s->ref = D.dci->createAudioSource(D.dc, (ARAAudioSourceHostRef)s.get(), &ap);
        ARAAudioModificationProperties mp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAAudioModificationProperties, persistentID), s->id.c_str(), s->modId.c_str()};
        s->mod = s->ref ? D.dci->createAudioModification(D.dc, s->ref, (ARAAudioModificationHostRef)s.get(), &mp) : nullptr;
        if (!s->ref || !s->mod) { if (s->ref) D.dci->destroyAudioSource(D.dc, s->ref); continue; }
        w.s = s.get(); fresh.push_back(s.get());
        D.srcs.emplace(w.id, std::move(s));
    }
    std::string note;
    const int asked = D.restore(fresh, note);
    if (!fresh.empty()) D.epoch = gArchEpoch;   // the document now holds this song's sounds: its edits are kept when it closes
    std::vector<std::unique_ptr<Reg>> next;
    int moved = 0, made = 0;
    for (Want& w : want) {
        if (!w.s) continue;
        const AraClip& c = *w.c;
        ARAPlaybackRegionProperties pp = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAPlaybackRegionProperties, color), kARAPlaybackTransformationNoChanges,
                                          c.off / sr, c.len / sr, c.at / sr, c.len / sr, nullptr, d.rs, w.s->id.c_str(), nullptr};
        if (w.reuse) {
            Reg* r = w.reuse;
            if (r->at != c.at || r->off != c.off || r->len != c.len) { D.dci->updatePlaybackRegionProperties(D.dc, r->ref, &pp); r->at = c.at; r->off = c.off; r->len = c.len; moved++; }
            r->id = c.id;
            for (auto& o : d.regs) if (o.get() == r) { next.push_back(std::move(o)); break; }
            continue;
        }
        std::unique_ptr<Reg> r(new Reg());
        r->s = w.s; r->at = c.at; r->off = c.off; r->len = c.len; r->id = c.id;
        r->ref = D.dci->createPlaybackRegion(D.dc, w.s->mod, (ARAPlaybackRegionHostRef)r.get(), &pp);
        if (!r->ref) continue;
        w.s->users++; made++;
        pri->addPlaybackRegion(d.ext->playbackRendererRef, r->ref);
        if (eri) eri->addPlaybackRegion(d.ext->editorRendererRef, r->ref);
        next.push_back(std::move(r));
    }
    int gone = 0;
    for (auto& r : d.regs) {
        if (!r) continue;   // moved into next
        pri->removePlaybackRegion(d.ext->playbackRendererRef, r->ref);
        if (eri) eri->removePlaybackRegion(d.ext->editorRendererRef, r->ref);
        D.dci->destroyPlaybackRegion(D.dc, r->ref);
        r->s->users--; gone++;
    }
    d.regs.swap(next);
    D.dci->endEditing(D.dc);
    for (auto& kv : D.srcs) if (!kv.second->accessOn) { D.dci->enableAudioSourceSamplesAccess(D.dc, kv.second->ref, kARATrue); kv.second->accessOn = true; }
    bool back = true;
    if (setChanges) back = d.p->araSuspend(false);
    // the clips' own levels for the audio thread (the table before the last stays until the next change: a block that
    // still reads it ends long before)
    {
        Lv* t = new Lv();
        for (const Want& w : want) if (w.s) { AraClip c = *w.c; c.L.reset(); c.R.reset(); c.src.clear(); if (!c.flat()) t->flat = false; t->c.push_back(c); }
        std::stable_sort(t->c.begin(), t->c.end(), [](const AraClip& a, const AraClip& b) { return a.at < b.at; });
        lv_.store(t);
        delete lvOld_; lvOld_ = lvCur_; lvCur_ = t;
    }
    d.sig = sig;
    std::set<const Src*> mine; for (auto& r : d.regs) mine.insert(r->s);
    nRegions_.store((int)d.regs.size()); nSources_.store((int)mine.size());
    if (setChanges) hold_.store(false);
    return "ARA: " + std::to_string(d.regs.size()) + " region(s) on " + std::to_string(mine.size()) + " source(s)" +
           (made ? ", " + std::to_string(made) + " new" : "") + (gone ? ", " + std::to_string(gone) + " removed" : "") + (moved ? ", " + std::to_string(moved) + " moved" : "") +
           (fresh.empty() ? "" : ", " + std::to_string(fresh.size()) + " new source(s)") + (asked ? ", saved edits read" : "") + note +
           (swapped.empty() ? "" : ", " + std::to_string(swapped.size()) + " source(s) read again") + (back ? "" : "; the plug-in did not switch back on");
}

void AraLink::levels(float* L, float* R, int n, long long frame) {
    const Lv* t = lv_.load();
    if (!t || t->flat) return;
    const std::vector<AraClip>& c = t->c;
    // the clip that covers a frame is the last one that starts at or before it (a later clip lies over an earlier one)
    size_t k = (size_t)(std::upper_bound(c.begin(), c.end(), frame, [](long long f, const AraClip& a) { return f < (long long)a.at; }) - c.begin());
    for (int i = 0; i < n; i++) {
        const long long f = frame + i;
        while (k < c.size() && (long long)c[k].at <= f) k++;
        if (k == 0) continue;
        const AraClip& a = c[k - 1];
        const long long r = f - a.at;
        if (r >= a.len) continue;
        const float g = a.level((long)r);
        L[i] *= g; R[i] *= g;
    }
}

bool AraLink::select(const std::vector<std::string>& clips) {
    Impl& d = *d_;
    if (!d.ext || !d.ext->editorViewInterface || !d.ext->editorViewInterface->notifySelection) return false;
    std::vector<ARAPlaybackRegionRef> refs;
    for (const std::string& id : clips) for (auto& r : d.regs) if (!id.empty() && r->id == id) refs.push_back(r->ref);
    ARARegionSequenceRef rs[1] = {d.rs};
    ARAViewSelection sel = {ARA_IMPLEMENTED_STRUCT_SIZE(ARAViewSelection, timeRange), refs.size(), refs.empty() ? nullptr : refs.data(), 1, rs, nullptr};
    d.ext->editorViewInterface->notifySelection(d.ext->editorViewRef, &sel);
    return true;
}

std::string AraLink::notesJson(const std::string& clip) {
    Impl& d = *d_; AraDoc& D = *d.doc;
    Impl::Reg* rp = nullptr;
    for (auto& x : d.regs) if (!clip.empty() && x->id == clip) { rp = x.get(); break; }
    if (!rp) return "\"ok\":false,\"error\":\"no such clip on the ARA track\"";
    Impl::Reg& r = *rp;
    if (!D.dci->isPlaybackRegionContentAvailable(D.dc, r.ref, kARAContentTypeNotes)) {
        bool can = false;
        for (ARASize i = 0; D.f->analyzeableContentTypes && i < D.f->analyzeableContentTypesCount; i++) if (D.f->analyzeableContentTypes[i] == kARAContentTypeNotes) can = true;
        if (!can) return "\"ok\":false,\"error\":" + js(D.name + " does not find notes");
        const ARAContentType t[1] = {kARAContentTypeNotes};
        D.dci->requestAudioSourceContentAnalysis(D.dc, r.s->ref, 1, t);
        return "\"ok\":true,\"pending\":true,\"notes\":[]";
    }
    ARAContentReaderRef rd = D.dci->createPlaybackRegionContentReader(D.dc, r.ref, kARAContentTypeNotes, nullptr);
    if (!rd) return "\"ok\":false,\"error\":\"the plug-in gave no notes\"";
    std::string s = "\"ok\":true,\"notes\":[";
    const ARAInt32 n = D.dci->getContentReaderEventCount(D.dc, rd);
    bool first = true;
    for (ARAInt32 i = 0; i < n && i < 200000; i++) {
        const ARAContentNote* q = (const ARAContentNote*)D.dci->getContentReaderDataForEvent(D.dc, rd, i);
        if (!q) continue;
        s += (first ? "[" : ",[") + num(q->startPosition) + "," + num(q->noteDuration) + "," + (q->pitchNumber == kARAInvalidPitchNumber ? std::string("null") : std::to_string((int)q->pitchNumber)) + "," +
             num(q->volume) + "," + num(q->frequency) + "]";
        first = false;
    }
    D.dci->destroyContentReader(D.dc, rd);
    return s + "]";
}

AraLink::~AraLink() {
    std::unique_ptr<Impl> own(d_);
    delete lvCur_; delete lvOld_;
    if (!d_ || !d_->doc) return;
    Impl& d = *d_; AraDoc& D = *d.doc;
    if (d.ext && !d.regs.empty()) {   // the regions leave the plug-in (switched off) before they are destroyed
        d.p->araSuspend(true);
        for (auto& r : d.regs) {
            d.ext->playbackRendererInterface->removePlaybackRegion(d.ext->playbackRendererRef, r->ref);
            if (d.ext->editorRendererInterface) d.ext->editorRendererInterface->removePlaybackRegion(d.ext->editorRendererRef, r->ref);
        }
    }
    D.dci->beginEditing(D.dc);
    for (auto& r : d.regs) { D.dci->destroyPlaybackRegion(D.dc, r->ref); r->s->users--; }
    if (d.rs) D.dci->destroyRegionSequence(D.dc, d.rs);
    D.dci->endEditing(D.dc);
    D.links.erase(std::remove(D.links.begin(), D.links.end(), &d), D.links.end());
    // the document stays until every instance bound to it is gone (araPump closes it, keeping its edits for an undo)
}

void araSetContext(const std::vector<AraTempo>& tempo, int sigNum, int sigDen) {
    std::vector<ARAContentTempoEntry> t;
    for (const AraTempo& e : tempo) {
        if (!std::isfinite(e.sec) || !std::isfinite(e.quarter)) continue;
        if (!t.empty() && !(e.sec > t.back().timePosition && e.quarter > t.back().quarterPosition)) continue;
        t.push_back({e.sec, e.quarter});
    }
    if (t.size() < 2) return;
    ARAContentBarSignature bar = {sigNum > 0 && sigNum <= 64 ? sigNum : 4, sigDen > 0 && sigDen <= 64 ? sigDen : 4, 0.0};
    bool same = t.size() == gCtx.tempo.size() && bar.numerator == gCtx.bar.numerator && bar.denominator == gCtx.bar.denominator;
    for (size_t i = 0; same && i < t.size(); i++) same = t[i].timePosition == gCtx.tempo[i].timePosition && t[i].quarterPosition == gCtx.tempo[i].quarterPosition;
    if (same) return;
    gCtx.tempo = std::move(t); gCtx.bar = bar; gCtx.stamp++;
    for (auto& kv : gDocs) {   // documents hear it now (a track whose clips did not change is not handed its clips again)
        AraDoc& D = *kv.second;
        D.dci->beginEditing(D.dc); D.context(0); D.dci->endEditing(D.dc);
    }
}

void araSetArchives(std::vector<AraArchive> a) {
    gArch.clear();
    for (AraArchive& x : a) if (!x.factory.empty() && !x.data.empty()) { const std::string k = x.factory; gArch[k] = std::move(x); }
    gArchEpoch++;
    reap(false);
    for (auto& kv : gDocs) kv.second->dropUnused();
}

std::vector<AraArchive> araStoreArchives() {
    reap(true);
    std::vector<AraArchive> out;
    std::set<std::string> live;
    for (auto& kv : gDocs) {
        AraDoc& D = *kv.second;
        if (D.srcs.empty()) continue;
        AraArchive a; a.factory = D.fid; a.name = D.name; a.archiveId = D.f->documentArchiveID ? D.f->documentArchiveID : "";
        if (!D.store(a.data) || a.data.empty()) continue;
        D.changed = false;
        live.insert(a.factory); out.push_back(std::move(a));
    }
    for (auto& kv : gArch) if (!live.count(kv.first)) out.push_back(kv.second);
    return out;
}

std::vector<std::string> araPump() {
    // (a command from another thread than the documents' own, as the app's last ones while it closes, only takes the lines)
    if (!gDocs.empty() && gDocs.begin()->second->home == std::this_thread::get_id()) {
        for (auto& kv : gDocs) kv.second->dci->notifyModelUpdates(kv.second->dc);
        for (auto& kv : gDocs)
            for (AraLink::Impl* l : kv.second->links) {
                float lo = 3; bool any = false, all = !l->regs.empty();
                for (auto& r : l->regs) { const float p = r->s->progress; if (p >= 0 && p < 2) { any = true; lo = std::min(lo, p); } if (p < 2) all = false; }
                l->self->progressIs(any ? lo : all ? 2.f : -1.f);
            }
        reap(true);
    }
    std::vector<std::string> out;
    { std::lock_guard<std::mutex> g(gEvM); out.swap(gEv); }
    return out;
}

std::string araStatusJson() {
    std::string s = "\"docs\":[";
    bool first = true;
    for (auto& kv : gDocs) {
        const AraDoc& D = *kv.second;
        int regs = 0; for (const AraLink::Impl* l : D.links) regs += (int)l->regs.size();
        s += std::string(first ? "" : ",") + "{\"factory\":" + js(D.fid) + ",\"name\":" + js(D.name) + ",\"tracks\":" + std::to_string(D.links.size()) + ",\"sources\":" + std::to_string(D.srcs.size()) +
             ",\"regions\":" + std::to_string(regs) + ",\"changed\":" + (D.changed ? "true" : "false") + ",\"tempo\":" + std::to_string(D.tempo.size()) +
             ",\"sig\":[" + std::to_string(D.bar.numerator) + "," + std::to_string(D.bar.denominator) + "]}";
        first = false;
    }
    return s + "]";
}

bool araAny() { return gDocCount.load() > 0; }

bool araHome() { return gDocs.empty() || gDocs.begin()->second->home == std::this_thread::get_id(); }

// the engine ends: the documents nothing is bound to any more close, then ARA itself is closed in every plug-in that has
// none left (ARA asks for uninitializeARA before the plug-in is unloaded)
void araShutdown() {
    reap(false);
    std::lock_guard<std::mutex> g(gInitM);
    for (auto it = gInited.begin(); it != gInited.end();) {
        const ARAFactory* f = *it;
        bool used = false;
        for (auto& kv : gDocs) if (kv.second->f == f) used = true;
        if (used) { ++it; continue; }
        f->uninitializeARA();
        it = gInited.erase(it);
    }
}

}  // namespace al
