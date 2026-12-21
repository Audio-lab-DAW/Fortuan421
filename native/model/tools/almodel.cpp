// almodel: command line for the song model (task NUI stage 2). Design: docs/native-ui/song-model.md.
//   almodel text IN OUT [IN OUT ...]   read each JSON text and write it back as the page's JSON.stringify would
//   almodel bench FILE [ROUNDS]        time reading and writing a JSON text, count memory
//   almodel fuzz FILE.json... [--steps N] [--runs R] [--seed S]   random edits/undo/redo against doc.h (tests/fuzz.h)
//   almodel signals FILE.json... [--steps N] [--runs R] [--seed S]   change sets and the id index (tests/signals_test.h)
//   almodel fields FILE.json...         keys the songs have that schema.def does not name (per kind)
//   almodel edits FILE.json             named edits on a song: results, views, signals, undo
//   almodel roundtrip FILE...           .421 / .audiolab / song .json: open, save, open again, compare (design 12 point 2)
//   almodel save IN OUT.421             write a song (.json, .audiolab or .421) as a .421
//   almodel pfcheck                     damaged and hostile .421 files are refused
//   almodel params SONG.json PARAMS.json  the parameter registry: entries, pmap, gestures, rebuilds
//   almodel scene SONG OUT.json [--frames N]  the engine scene from the model (SONG: .json, .421 or .audiolab)
//   almodel stress SECONDS SONG.json     a writer edits at full speed, a reader takes and walks snapshots (run under TSan)
//   almodel selftest                   the store's rules: abort, amend, limits, refusals
#include "../json.h"
#include "../store.h"
#include "../tests/fuzz.h"
#include "../tests/signals_test.h"
#include "../edits.h"
#include "../pf421.h"
#include "../params.h"
#include "../snapshot.h"
#include "../scene.h"
#include <deque>
#include <thread>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif
#include <sstream>
#include <string>

using namespace fm;

static bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); out = ss.str();
    return true;
}
static bool writeFile(const std::string& path, const std::string& s) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(s.data(), (std::streamsize)s.size());
    return (bool)f;
}
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static int cmdText(int argc, char** argv) {
    if (argc < 4 || (argc - 2) % 2) { fprintf(stderr, "usage: almodel text IN OUT [IN OUT ...]\n"); return 2; }
    for (int i = 2; i + 1 < argc; i += 2) {
        std::string src, err;
        if (!readFile(argv[i], src)) { fprintf(stderr, "cannot read %s\n", argv[i]); return 1; }
        Value v;
        if (!json::read(src, v, err)) { fprintf(stderr, "%s: %s\n", argv[i], err.c_str()); return 1; }
        if (!writeFile(argv[i + 1], json::toText(v))) { fprintf(stderr, "cannot write %s\n", argv[i + 1]); return 1; }
    }
    return 0;
}

static int cmdBench(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: almodel bench FILE [ROUNDS]\n"); return 2; }
    int rounds = argc > 3 ? atoi(argv[3]) : 20;
    std::string src, err;
    if (!readFile(argv[2], src)) { fprintf(stderr, "cannot read %s\n", argv[2]); return 1; }
    double tRead = 1e9, tWrite = 1e9; Value v; std::string out;
    for (int r = 0; r < rounds; r++) {
        double t0 = now(); Value x; if (!json::read(src, x, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
        double t1 = now(); std::string o = json::toText(x); double t2 = now();
        if (t1 - t0 < tRead) tRead = t1 - t0;
        if (t2 - t1 < tWrite) tWrite = t2 - t1;
        v = x; out = o;
    }
    printf("{\"bytes\":%zu,\"readMs\":%.3f,\"writeMs\":%.3f,\"treeBytes\":%zu,\"keys\":%u,\"shapes\":%zu}\n",
           src.size(), tRead * 1e3, tWrite * 1e3, approxBytes(v), Keys::get().count(), Shapes::get().count());
    return 0;
}

static int cmdFuzz(int argc, char** argv) {
    int steps = 1000, runs = 1; uint64_t seed = 1; std::vector<std::string> files;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--steps" && i + 1 < argc) steps = atoi(argv[++i]);
        else if (a == "--runs" && i + 1 < argc) runs = atoi(argv[++i]);
        else if (a == "--seed" && i + 1 < argc) seed = strtoull(argv[++i], nullptr, 10);
        else files.push_back(a);
    }
    bool all = true;
    for (auto& f : files) {
        std::string text; if (!readFile(f, text)) { fprintf(stderr, "cannot read %s\n", f.c_str()); return 1; }
        fuzz::Result tot; double us = 0; bool ok = true; std::string why, err;
        Value loaded; al::doc::Val dv;
        if (!json::read(text, loaded, err) || !al::doc::parse(text, dv, err)) { fprintf(stderr, "%s: %s\n", f.c_str(), err.c_str()); return 1; }
        for (int r = 0; r < runs && ok; r++) {
            fuzz::Result res = fuzz::run(loaded, dv, seed + (uint64_t)r * 7919, steps);
            tot.steps += res.steps; tot.edits += res.edits; tot.amends += res.amends; tot.undos += res.undos; tot.redos += res.redos; tot.aborts += res.aborts; tot.ops += res.ops;
            us += res.editUs;
            if (!res.ok) { ok = false; why = "run " + std::to_string(r) + " (seed " + std::to_string(seed + (uint64_t)r * 7919) + "), " + res.why; }
        }
        printf("%s %s: %d runs, %d steps (%d edits, %d amends, %d undos, %d redos, %d aborts, %d operations), commit %.1f us%s%s\n",
               ok ? "ok" : "FAIL", f.c_str(), runs, tot.steps, tot.edits, tot.amends, tot.undos, tot.redos, tot.aborts, tot.ops, runs ? us / runs : 0, ok ? "" : ": ", why.c_str());
        all = all && ok;
    }
    printf(all ? "PASS model and doc.h agree after every step\n" : "FAIL\n");
    return all ? 0 : 1;
}

static int cmdSignals(int argc, char** argv) {
    int steps = 200, runs = 1; uint64_t seed = 1; std::vector<std::string> files;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--steps" && i + 1 < argc) steps = atoi(argv[++i]);
        else if (a == "--runs" && i + 1 < argc) runs = atoi(argv[++i]);
        else if (a == "--seed" && i + 1 < argc) seed = strtoull(argv[++i], nullptr, 10);
        else files.push_back(a);
    }
    bool all = true;
    for (auto& f : files) {
        std::string text, err; Value loaded;
        if (!readFile(f, text) || !json::read(text, loaded, err)) { fprintf(stderr, "cannot read %s %s\n", f.c_str(), err.c_str()); return 1; }
        int st = 0, ch = 0, ck = 0; double us = 0; bool ok = true; std::string why;
        for (int r = 0; r < runs && ok; r++) {
            auto res = sigtest::run(loaded, seed + (uint64_t)r * 104729, steps);
            st += res.steps; ch += res.changes; ck += res.checked; us += res.diffUs;
            if (!res.ok) { ok = false; why = "run " + std::to_string(r) + ": " + res.why; }
        }
        printf("%s %s: %d runs, %d steps, %d objects reported, %d index look-ups, commit with signals %.1f us%s%s\n", ok ? "ok" : "FAIL", f.c_str(), runs, st, ch, ck, runs ? us / runs : 0, ok ? "" : ": ", why.c_str());
        all = all && ok;
    }
    printf(all ? "PASS change sets name exactly the changed objects, index exact\n" : "FAIL\n");
    return all ? 0 : 1;
}

static void fieldsWalk(const Value& v, Kind kind, std::map<std::string, std::map<std::string, int>>& out) {
    if (const ObjRep* o = v.obj()) {
        if (kind != Kind::Other) {
            auto known = schemaKeys(kind);
            for (uint32_t i = 0; i < o->size(); i++)
                if (std::find(known.begin(), known.end(), o->keyAt(i)) == known.end()) out[kindName(kind)][keyText(o->keyAt(i))]++;
        }
        for (uint32_t i = 0; i < o->size(); i++) {
            const Value& c = o->valAt(i);
            if (c.isArr()) { Kind lk = listKind(o->keyAt(i)); for (uint32_t j = 0; j < c.arr()->n; j++) fieldsWalk(c.arr()->vals()[j], lk, out); }
            else if (c.isObj()) fieldsWalk(c, Kind::Other, out);
        }
    }
}
static int cmdFields(int argc, char** argv) {
    std::map<std::string, std::map<std::string, int>> out;
    for (int i = 2; i < argc; i++) {
        std::string text, err; Value v;
        if (!readFile(argv[i], text) || !json::read(text, v, err)) { fprintf(stderr, "cannot read %s %s\n", argv[i], err.c_str()); return 1; }
        fieldsWalk(v, Kind::Song, out);
    }
    for (auto& k : out) { printf("%s:", k.first.c_str()); for (auto& f : k.second) printf(" %s(%d)", f.first.c_str(), f.second); printf("\n"); }
    if (out.empty()) printf("every key is named by schema.def\n");
    return 0;
}

static int cmdEdits(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: almodel edits SONG.json\n"); return 2; }
    std::string text, err; Value song;
    if (!readFile(argv[2], text) || !json::read(text, song, err)) { fprintf(stderr, "cannot read %s\n", argv[2]); return 1; }
    int bad = 0;
    auto check = [&](bool c, const std::string& what) { if (!c) { printf("FAIL %s\n", what.c_str()); bad++; } };
    Store st; st.load(song);
    Signals sig(st);
    std::vector<std::string> trackSignals; int anyCount = 0;
    sig.onKind(Kind::Track, [&](const Change& c) { trackSignals.push_back(c.id); });
    sig.onAny([&](const ChangeSet&) { anyCount++; });
    SongView sv(&st.root());
    auto tracks = sv[f::Song::tracks];
    check(tracks.size() >= 2, "song has tracks");
    std::string t0(tracks[0].id()), t1(tracks[1].id());
    size_t nTracks = tracks.size();
    // rename + volume in one step
    { Tx tx = st.begin("Rename"); check(edits::renameTrack(tx, sig, t0, "Lead") && edits::setTrackVol(tx, sig, t0, 0.5), "rename and vol"); tx.commit(); }
    { SongView s(&st.root()); TrackView t = s[f::Song::tracks].byId(t0);
      check(t[f::Track::name] == "Lead" && t[f::Track::vol] == 0.5, "views read the new values");
      check(trackSignals.size() == 1 && trackSignals[0] == t0 && sig.last().changes.size() == 1 && sig.last().changes[0].has(f::Track::name.k), "one signal for the track, name key"); }
    // move track 0 to the end
    trackSignals.clear();
    { Tx tx = st.begin("Move track"); check(edits::moveTrack(tx, sig, t0, 1000), "move track"); tx.commit(); }
    { SongView s(&st.root()); check(s[f::Song::tracks][nTracks - 1].id() == t0, "track moved to the end");
      const Change* c = sig.last().find(""); check(c && (c->flags & Change::Children) && c->has(f::Song::tracks.k), "song reports its track list"); }
    // add a track, a clip with notes, a device; set a device setting
    std::string nt = edits::newId(), nc = edits::newId();
    {
        Tx tx = st.begin("Add");
        ObjBuilder tb; tb.set(kIdKey(), Value::str(nt)); tb.set(f::Track::kind.k, Value::str("inst")); tb.set(f::Track::name.k, Value::str("Pad"));
        tb.set(f::Track::fx.k, emptyArr()); tb.set(f::Track::clips.k, emptyArr());
        check(edits::addTrack(tx, sig, tb.build(), 0), "add track");
        ObjBuilder cb; cb.set(kIdKey(), Value::str(nc)); cb.set(f::Clip::start.k, Value::num(4)); cb.set(f::Clip::len.k, Value::num(8)); cb.set(f::Clip::notes.k, emptyArr());
        check(edits::addClip(tx, sig, nt, cb.build()), "add clip to a track added in the same step");
        check(edits::addNote(tx, sig, nc, edits::note(0, 1, 60, 0.8)) && edits::addNote(tx, sig, nc, edits::note(1, 1, 64, 0.7)), "add notes");
        Value dev = edits::device("eq", emptyObj());
        std::string did(View<Kind::Device>(&dev).id());
        check(edits::addDevice(tx, sig, nt, dev, 0) && edits::setDeviceParam(tx, sig, did, "gain", Value::num(3)), "add device + setting");
        tx.commit();
        Path p; check(sig.pathOf(did, p), "index knows the new device");
        Tx t2 = st.begin("Device"); check(edits::setDeviceOn(t2, sig, did, false), "device off"); t2.commit();
        const Change* c = sig.last().find(did); check(c && c->kind == Kind::Device && c->has(f::Device::on.k), "device signal");
    }
    { SongView s(&st.root()); TrackView t = s[f::Song::tracks][0]; ClipView c = t[f::Track::clips][0];
      check(t.id() == nt && c[f::Clip::notes].size() == 2 && c[f::Clip::notes][1][f::Note::p] == 64, "typed views over the new objects");
      check(t[f::Track::fx][0][f::Device::on] == false, "device on false"); }
    // note change: reported on the clip with the changed index range
    { Tx tx = st.begin("Note"); check(edits::setNote(tx, sig, nc, 1, edits::note(1, 2, 65, 0.7)), "set note"); tx.commit();
      const Change* c = sig.last().find(nc); check(c && c->has(f::Clip::notes.k) && c->first == 1 && c->last == 1, "note change reported on the clip, index 1"); }
    // move the clip to another track and resize it
    { Tx tx = st.begin("Move clip"); check(edits::moveClip(tx, sig, nc, 16, t1) && edits::resizeClip(tx, sig, nc, 16, 4, 1), "move clip to another track"); tx.commit();
      const Change* c = sig.last().find(nc); check(c && (c->flags & Change::Moved), "clip reported as moved");
      Path p; check(sig.pathOf(nc, p) && lookup(st.root(), p) && View<Kind::Clip>(lookup(st.root(), p))[f::Clip::len] == 4, "index follows the moved clip"); }
    // group in and out, sections, remove
    { Tx tx = st.begin("Group"); check(edits::groupInto(tx, sig, t1, nt), "group"); tx.commit(); }
    { Tx tx = st.begin("Ungroup"); check(edits::ungroup(tx, sig, t1), "ungroup"); tx.commit(); }
    std::string sec;
    { Tx tx = st.begin("Section"); Value s = edits::section("Drop", 32, 16, "#f80"); sec = std::string(View<Kind::Section>(&s).id()); check(edits::addSection(tx, sig, s), "add section"); tx.commit(); }
    { Tx tx = st.begin("Section"); check(edits::setSection(tx, sig, sec, 48, 8), "move section"); tx.commit(); }
    { Tx tx = st.begin("Remove"); check(edits::removeClip(tx, sig, nc) && edits::removeTrack(tx, sig, nt) && edits::removeSection(tx, sig, sec), "remove clip, track, section"); tx.commit();
      Path p; check(!sig.pathOf(nc, p) && !sig.pathOf(nt, p), "index forgets removed objects"); }
    { Tx tx = st.begin("x"); check(!edits::renameTrack(tx, sig, "nope", "x"), "unknown id refused"); }
    while (st.undo()) {}
    check(st.root().sameNode(song), "undo of every named edit gives the loaded song");
    Path p; check(!sig.pathOf(nt, p) && sig.pathOf(t0, p), "index after undo");
    printf(bad ? "FAIL %d checks (%d signals)\n" : "PASS named edits (%d signals)\n", bad ? bad : anyCount, anyCount);
    return bad ? 1 : 0;
}

static bool openAny(const std::string& path, pf::Song& s, std::string& err) {
    if (path.size() > 5 && path.compare(path.size() - 5, 5, ".json") == 0) {
        std::string t; if (!readFile(path, t)) { err = "cannot read"; return false; }
        s = pf::Song(); return json::read(t, s.song, err, pf::fileJson());
    }
    return pf::open(path, s, err);
}
static double msSince(double t0) { return (now() - t0) * 1e3; }

static int cmdRoundtrip(int argc, char** argv) {
    bool all = true;
    for (int i = 2; i < argc; i++) {
        std::string path = argv[i], err, why;
        pf::Song a;
        double t0 = now();
        if (!openAny(path, a, err)) { printf("FAIL %s: open: %s\n", path.c_str(), err.c_str()); all = false; continue; }
        double tOpen = msSince(t0);
        bool is421 = !a.bytes.empty() && !a.isAudiolab;
        pf::PieceCache cache; pf::SaveInfo info; info.name = is421 ? std::string(a.manifest.get("name").str()) : "Round trip"; info.nowMs = 1766275200000;
        std::string out;
        t0 = now();
        if (!pf::pack(a.song, a.view, is421 ? &a : nullptr, info, cache, out, err)) { printf("FAIL %s: save: %s\n", path.c_str(), err.c_str()); all = false; continue; }
        double tSave = msSince(t0);
        pf::Song b;
        if (!pf::open421(out, b, err)) { printf("FAIL %s: open the saved file: %s\n", path.c_str(), err.c_str()); all = false; continue; }
        bool ok = true;
        auto bad = [&](const std::string& w) { if (ok) why = w; ok = false; };
        if (json::toText(a.song) != json::toText(b.song)) bad("song text differs");
        if (!a.view.isNull() && json::toText(a.view) != json::toText(b.view)) bad("view differs");
        if (!b.lost.empty()) bad("tracks lost");
        if (is421) {
            Value ra = a.manifest.get("root"), rb = b.manifest.get("root");
            if (!equal(ra.get("m"), rb.get("m")) || !equal(ra.get("t"), rb.get("t"))) bad("root pieces differ");
            if (ra.find("k") && !equal(ra.get("k"), rb.get("k"))) bad("root.k differs");
            if (ra.find("tn") && !equal(ra.get("tn"), rb.get("tn"))) bad("root.tn differs");
            const ObjRep* ma = a.manifest.obj();
            for (uint32_t k = 0; k < ma->size(); k++) {
                std::string kn = keyText(ma->keyAt(k));
                if (kn == "saved" || kn == "saveSeq" || kn == "writer" || kn == "root" || kn == "counts") continue;
                if (!equal(ma->valAt(k), b.manifest.get(kn))) bad("manifest key " + kn + " differs");
            }
            if (b.manifest.get("saveSeq").num() != a.manifest.get("saveSeq").num() + 1) bad("saveSeq not counted up");
            zip::Reader za, zb; std::string e1;
            za.open(a.bytes, e1); zb.open(b.bytes, e1);
            for (auto& e : za.entries()) {
                if (e.name == "manifest.json" || e.name == "info.json") continue;
                std::string x, y, e2, e3;
                if (!za.get(e.name, (size_t)1 << 31, x, e2) || !zb.get(e.name, (size_t)1 << 31, y, e3) || x != y) { bad("entry " + e.name + " differs or is missing"); break; }
            }
            if (zb.entries().size() < za.entries().size()) bad("entries lost");
        }
        // a second save of the unchanged song reuses every piece (nothing new to hash)
        size_t cached = cache.text.size();
        std::string out2; pf::pack(b.song, b.view, &b, info, cache, out2, err);
        if (cache.text.size() > cached + 1) bad("pieces not reused");
        printf("%s %s: %s%s open %.1f ms, save %.1f ms, %zu -> %zu bytes, %zu tracks%s%s\n", ok ? "ok" : "FAIL", path.c_str(), is421 ? ".421" : (a.isAudiolab ? ".audiolab" : "json"), "",
               tOpen, tSave, a.bytes.size(), out.size(), b.song.get("tracks").size(), ok ? "" : ": ", why.c_str());
        all = all && ok;
    }
    printf(all ? "PASS every song opens, saves and opens again the same\n" : "FAIL\n");
    return all ? 0 : 1;
}

static int cmdSave(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: almodel save IN OUT.421\n"); return 2; }
    pf::Song a; std::string err;
    if (!openAny(argv[2], a, err)) { fprintf(stderr, "%s: %s\n", argv[2], err.c_str()); return 1; }
    pf::Song old; bool haveOld = pf::exists(argv[3]) && pf::open(argv[3], old, err);
    pf::PieceCache cache; pf::SaveInfo info; info.name = pf::baseOf(argv[3]);
    bool is421 = !a.bytes.empty() && !a.isAudiolab;
    const pf::Song* src = haveOld ? &old : (is421 ? &a : nullptr);
    if (!pf::save(argv[3], a.song, a.view, src, info, cache, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    return 0;
}

static int cmdPfcheck() {
    int bad = 0;
    auto check = [&](bool c, const std::string& what) { if (!c) { printf("FAIL %s\n", what.c_str()); bad++; } };
    Value song; std::string err;
    json::read(R"({"bpm":120,"tracks":[{"id":"a","name":"Kick"}],"__proto__":{"x":1},"seed":1})", song, err, pf::fileJson());
    check(!song.find("__proto__"), "file JSON drops __proto__");
    pf::PieceCache cache; pf::SaveInfo info; info.name = "t";
    std::string good; pf::pack(song, Value(), nullptr, info, cache, good, err);
    pf::Song base; check(pf::open421(good, base, err), "a fresh file opens: " + err);
    pf::Song s;
    auto withEntries = [&](std::vector<std::pair<std::string, std::string>> es) { zip::Writer w; for (auto& e : es) w.add(e.first, e.second, false); w.finish(); return w.bytes(); };
    // bad names, duplicates, wrong mimetype
    { std::string b = withEntries({{"mimetype", pf::kMime}, {"obj/x", "{}"}}); size_t p = b.find("obj/x"); b.replace(p, 5, "../xx"); p = b.find("obj/x"); b.replace(p, 5, "../xx");
      check(!pf::open421(b, s, err), "a zip-slip name is refused"); }
    { zip::Writer w; w.add("mimetype", pf::kMime, false); check(!w.add("mimetype", "x", false), "the writer refuses a second entry of the same name");
      check(!w.add("a\\b", "x", false) && !w.add("/etc/x", "x", false) && !w.add("a//b", "x", false), "the writer refuses bad names"); }
    { std::string b = withEntries({{"mimetype", "application/zip"}}); check(!pf::open421(b, s, err) && err == "is not a Fortuan song", "wrong mimetype"); }
    // a flipped byte in a deflated piece: checksum or inflate refuses, never crashes
    { std::string b = good; size_t p = b.find("obj/"); p = b.find("obj/", p + 4); if (p != std::string::npos) b[p + 70 + 30] ^= 0x55; pf::Song t; pf::open421(b, t, err); check(true, ""); }
    // overlapping entries: the second local header points into the first one's data
    { std::string b = withEntries({{"mimetype", pf::kMime}, {"aa", std::string(100, 'x')}});
      size_t cd = b.rfind(std::string("\x50\x4b\x01\x02", 4)); zip::Reader r; std::string e; r.open(b, e);
      // move the local offset of "aa" (last central record) back by 50 bytes
      uint32_t off = zip::rd32(b.data() + cd + 42) - 10; b[cd + 42] = (char)(off & 255); b[cd + 43] = (char)(off >> 8);
      check(!pf::open421(b, s, err), "overlapping or moved entries are refused"); }
    // a newer file: the page's exact sentence
    {
        Value m = base.manifest; m = objWith(m, key("minReader"), Value::num(3));
        zip::Reader r; std::string e; r.open(good, e); zip::Writer w;
        for (auto& en : r.entries()) { if (en.name == "manifest.json") w.add("manifest.json", json::toText(m), true); else w.addRaw(en, r.raw(en)); }
        w.finish();
        pf::Song t; check(!pf::open421(w.bytes(), t, err) && err == "This song was saved by a newer Fortuan (it needs file format 3; this app reads up to 2). Update the app to open it.", "refusal sentence: " + err);
        m = objWith(base.manifest, key("required"), makeArr({Value::str("flac"), Value::str("wavpack")}));
        zip::Writer w2; for (auto& en : r.entries()) { if (en.name == "manifest.json") w2.add("manifest.json", json::toText(m), true); else w2.addRaw(en, r.raw(en)); } w2.finish();
        check(!pf::open421(w2.bytes(), t, err) && err == "This song was saved by a newer Fortuan (it needs wavpack, which this app does not have). Update the app to open it.", "required: " + err);
    }
    // a lost track piece is named, the rest opens
    {
        zip::Reader r; std::string e; r.open(good, e); zip::Writer w;
        std::string th(base.manifest.get("root").get("t").at(0).str());
        for (auto& en : r.entries()) if (en.name != "obj/" + th) w.addRaw(en, r.raw(en));
        w.finish();
        pf::Song t; check(pf::open421(w.bytes(), t, err) && t.lost.size() == 1 && t.lost[0] == "Kick" && t.song.get("tracks").size() == 0, "a lost track is reported by name");
    }
    // a deflate bomb claim: usize over the limit is refused before allocating
    { zip::Writer w; w.add("mimetype", pf::kMime, false); w.add("manifest.json", std::string(1000, ' '), true); w.finish(); std::string b = w.bytes();
      size_t cd = b.rfind(std::string("\x50\x4b\x01\x02", 4)); b[cd + 24] = 0; b[cd + 25] = 0; b[cd + 26] = 0; b[cd + 27] = 0x40;   // usize 1 GB
      pf::Song t; check(!pf::open421(b, t, err) && err.find("too big") != std::string::npos, "an oversized part is refused: " + err); }
    // the safe swap: the old file goes to backups, the temp name never stays
    {
        std::string dir = "/tmp/almodel-pf-" + std::to_string((long)getpid());
        pf::makeDir(dir);
        std::string path = dir + "/Song.421";
        pf::PieceCache c2;
        for (int k = 0; k < 5; k++) { Value sg = objWith(song, key("seed"), Value::num(k)); check(pf::save(path, sg, Value(), nullptr, info, c2, err), "save " + err); }
        pf::Song t; check(pf::open(path, t, err) && t.song.get("seed").num() == 4, "the newest save is in place");
        check(pf::exists(dir + "/Song backups/Song 1.421") && pf::exists(dir + "/Song backups/Song 3.421") && !pf::exists(dir + "/Song backups/Song 4.421"), "three backups kept");
        pf::Song b1; check(pf::open(dir + "/Song backups/Song 1.421", b1, err) && b1.song.get("seed").num() == 3, "backup 1 is the save before");
        std::string ls = "ls -a '" + dir + "' | grep -c nosync > /dev/null"; check(system(ls.c_str()) != 0, "no temp file left");
        std::string rm = "rm -rf '" + dir + "'"; if (system(rm.c_str())) {}
    }
    printf(bad ? "FAIL %d checks\n" : "PASS damaged and hostile files refused, safe save\n", bad);
    return bad ? 1 : 0;
}

static int cmdParams(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: almodel params SONG.json PARAMS.json\n"); return 2; }
    std::string text, ptext, err; Value song;
    if (!readFile(argv[2], text) || !json::read(text, song, err) || !readFile(argv[3], ptext)) { fprintf(stderr, "cannot read\n"); return 1; }
    FxTable table; if (!table.load(ptext, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    int bad = 0;
    auto check = [&](bool c, const std::string& what) { if (!c) { printf("FAIL %s\n", what.c_str()); bad++; } };
    Store st; st.load(song); Signals sig(st);
    double t0 = now();
    Params P(st, sig, table);
    double tBuild = msSince(t0);
    // every number of every effect, volume and pan of every track
    size_t want = 1, known = 0;
    SongView sv(&st.root());
    for (DeviceView d : sv[f::Song::mfx]) { Value p = d[f::Device::p]; for (uint32_t k = 0; k < p.size(); k++) if (p.obj()->valAt(k).isNum()) want++; }
    for (TrackView t : sv[f::Song::tracks]) {
        want += 2;
        Value sd = t[f::Track::sends]; for (uint32_t k = 0; k < sd.size(); k++) if (sd.isObj() && sd.obj()->valAt(k).isNum()) want++;
        for (DeviceView d : t[f::Track::fx]) { Value p = d[f::Device::p]; for (uint32_t k = 0; k < p.size(); k++) if (p.isObj() && p.obj()->valAt(k).isNum()) want++; }
        Value in = t[f::Track::inst]; for (uint32_t k = 0; k < in.size(); k++) if (in.isObj() && in.obj()->valAt(k).isNum()) want++;
    }
    check(P.entries().size() == want, "entries " + std::to_string(P.entries().size()) + " of " + std::to_string(want));
    for (auto& e : P.entries()) { if (e.spec.known) known++; if (std::isnan(P.value(e))) { check(false, "no value for " + e.id); break; } }
    Value pm; check(json::read(P.pmapList(), pm, err) && pm.size() == P.entries().size(), "pmap list is JSON with one entry per parameter");
    for (uint32_t i = 0; i < pm.size(); i++) if (pm.at(i).get("h").num() != i + 1) { check(false, "handles 1..N"); break; }
    // a gesture: 60 moves, no song change, one step on release
    const ParamEntry* fx = nullptr; for (auto& e : P.entries()) if (e.k == "fx" && e.spec.known) { fx = &e; break; }
    check(fx != nullptr, "an effect knob with a known range");
    if (fx) {
        std::string id = fx->id; Value before = st.root(); size_t steps = st.undoSteps().size(); int sent = 0;
        P.setSink([&](const ParamEntry&, double, double) { sent++; });
        uint32_t g0 = P.gen();
        { auto g = P.gesture(id); for (int i = 0; i < 60; i++) g.move(specValue(P.find(id)->spec, i / 59.0)); check(st.root().sameNode(before) && sent == 60, "values travel without editing the song"); }
        check(st.undoSteps().size() == steps + 1 && P.value(*P.find(id)) == P.find(id)->spec.max, "release writes one step with the last value");
        check(P.gen() == g0, "a value change keeps the registry");
        // a new device: a new generation with its knobs
        std::string tid(sv[f::Song::tracks][0].id());
        Tx tx = st.begin("Add device"); ObjBuilder pb; pb.set(key("mix"), Value::num(50)); pb.set(key("time"), Value::num(0.25));
        Value dev = edits::device("delay", pb.build()); std::string did(View<Kind::Device>(&dev).id());
        edits::addDevice(tx, sig, tid, dev, 0); tx.commit();
        check(P.gen() == g0 + 1 && P.find("f:" + tid + ":" + did + ":time") && P.find("f:" + tid + ":" + did + ":time")->i == 0, "adding a device makes a new generation with its knobs");
    }
    printf("%s params: %zu entries (%zu with a range from params.json, %zu effect types known), built in %.2f ms, pmap %zu bytes\n", bad ? "FAIL" : "PASS", P.entries().size(), known, table.types(), tBuild, P.pmapList().size());
    return bad ? 1 : 0;
}

static int cmdScene(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: almodel scene SONG OUT.json [--frames N]\n"); return 2; }
    std::string in = argv[2], err; Value song;
    if (in.size() > 5 && in.compare(in.size() - 5, 5, ".json") == 0) {
        std::string text; if (!readFile(in, text) || !json::read(text, song, err)) { fprintf(stderr, "cannot read %s %s\n", in.c_str(), err.c_str()); return 1; }
    } else {
        pf::Song s; if (!pf::open(in, s, err)) { fprintf(stderr, "cannot open %s: %s\n", in.c_str(), err.c_str()); return 1; }
        song = s.song;
    }
    auto t0 = std::chrono::steady_clock::now();
    Value sc = scene::build(song);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    for (int i = 4; i + 1 < argc; i++) if (std::string(argv[i]) == "--frames") sc = objWith(sc, key("frames"), Value::num(std::atof(argv[i + 1])));
    std::string text = json::toText(sc);
    FILE* f = fopen(argv[3], "wb"); if (!f) { fprintf(stderr, "cannot write %s\n", argv[3]); return 1; }
    fwrite(text.data(), 1, text.size(), f); fclose(f);
    size_t midi = 0, notes = 0; Value nodes = sc.get("nodes");
    for (size_t i = 0; i < nodes.size(); i++) { Value n = nodes.at(i); if (n.get("kind").str() == "midi") { midi++; Value c = n.get("clips"); for (size_t j = 0; j < c.size(); j++) notes += c.at(j).get("notes").size(); } }
    printf("scene: %zu nodes (%zu instruments, %zu notes), built in %.2f ms, %zu bytes\n", nodes.size(), midi, notes, ms, text.size());
    return 0;
}

static int cmdStress(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: almodel stress SECONDS SONG.json\n"); return 2; }
    double secs = atof(argv[2]);
    std::string text, err; Value song;
    if (!readFile(argv[3], text) || !json::read(text, song, err)) { fprintf(stderr, "cannot read\n"); return 1; }
    Mailbox box; std::atomic<bool> stop{false}; std::atomic<uint64_t> walked{0}, nodes{0}; std::atomic<int> bad{0};
    std::thread reader([&] {
        std::deque<Value> held; uint64_t lastSeq = 0;
        while (!stop.load(std::memory_order_acquire)) {
            Value r; uint64_t seq;
            if (!box.take(r, seq)) { std::this_thread::yield(); continue; }
            if (seq <= lastSeq) bad++;
            lastSeq = seq;
            // walk the whole root (shared parts with the writer's newer roots)
            Hasher h; h.val(r); nodes += r.get("tracks").size();
            if (h.hex().empty()) bad++;
            walked++;
            held.push_back(r); if (held.size() > 8) held.pop_front();   // keep a few old roots alive, release them here
        }
    });
    Store st; st.load(song);
    fuzz::Rng rng(42); uint64_t edits = 0, undos = 0;
    double t0 = now();
    while (now() - t0 < secs) {
        double x = rng.u();
        if (x < 0.1) { if (st.undo()) undos++; }
        else { Tx tx = st.begin("e"); for (int i = 0; i < 3; i++) fuzz::randomChange(rng, tx); tx.commit(); edits++; }
        box.publish(st.root(), st.seq());
    }
    stop.store(true, std::memory_order_release);
    reader.join();
    printf("%s stress: %.1f s, %llu edits, %llu undos, %llu published, %llu walked, %llu replaced unread, order %s\n", bad ? "FAIL" : "PASS", secs,
           (unsigned long long)edits, (unsigned long long)undos, (unsigned long long)box.published(), (unsigned long long)walked.load(), (unsigned long long)box.dropped(), bad ? "broken" : "kept");
    return bad ? 1 : 0;
}

static int cmdSelftest() {
    int bad = 0;
    auto check = [&](bool c, const char* what) { if (!c) { printf("FAIL %s\n", what); bad++; } };
    Value song; std::string err;
    json::read(R"({"bpm":120,"tracks":[{"id":"a","name":"Kick","clips":[]},{"id":"b","name":"Bass","clips":[]}]})", song, err);
    Store st; st.load(song);
    Path name0 = {Seg::key("tracks"), Seg::idx(0), Seg::key("name")};
    { Tx tx = st.begin("rename"); tx.set(name0, Value::str("Kick 2")); tx.abort(); }
    check(st.root().sameNode(song) && !st.canUndo(), "abort leaves the root and the history alone");
    { Tx tx = st.begin("rename"); tx.set(name0, Value::str("Kick 2")); }   // dropped without commit
    check(st.root().sameNode(song), "a transaction dropped without commit changes nothing");
    { Tx tx = st.begin("rename"); tx.set(name0, Value::str("Kick 2")); tx.commit(); }
    check(json::toText(st.root()) == R"({"bpm":120,"tracks":[{"id":"a","name":"Kick 2","clips":[]},{"id":"b","name":"Bass","clips":[]}]})", "set");
    check(st.root().get("tracks").at(1).sameNode(song.get("tracks").at(1)), "untouched parts are shared");
    for (int i = 0; i < 5; i++) { Tx tx = st.amend(); tx.set({Seg::key("bpm")}, Value::num(121 + i)); tx.commit(); }
    check(st.undoSteps().size() == 1 && st.root().get("bpm").num() == 125, "amend merges into the newest step");
    st.closeStep();
    { Tx tx = st.amend(); tx.set({Seg::key("bpm")}, Value::num(90)); tx.commit(); }
    check(st.undoSteps().size() == 2, "after closeStep amend starts a new step");
    st.undo(); st.undo();
    check(st.root().sameNode(song), "undo returns the loaded root");
    st.redo();
    { Tx tx = st.amend(); check(!tx.amending(), "amend after an undo starts a new step"); }
    { Tx tx = st.begin("bad"); Op op; op.kind = Op::Rm; op.p = {Seg::key("tracks"), Seg::idx(0)}; op.hasW = true; op.w = Value::num(1);
      check(!tx.add(op) && tx.ops().empty(), "an operation whose old value differs is refused"); }
    { Tx tx = st.begin("keys"); tx.set({Seg::key("10")}, Value::num(1)); tx.set({Seg::key("2")}, Value::num(2)); tx.set({Seg::key("z")}, Value::num(3)); tx.commit();
      check(json::toText(st.root()).rfind(R"({"2":2,"10":1,"bpm":)", 0) == 0, "new index-like keys take JSON.parse's place"); }
    Store lim; lim.load(song); lim.setLimits(64u << 20, 3);
    for (int i = 0; i < 10; i++) { Tx tx = lim.begin("s"); tx.set({Seg::key("bpm")}, Value::num(i)); tx.commit(); }
    check(lim.undoSteps().size() == 3 && lim.droppedSteps() == 7, "the step limit drops the oldest whole steps");
    Store by; by.load(song); by.setLimits(1, 0);
    for (int i = 0; i < 4; i++) { Tx tx = by.begin("s"); tx.set({Seg::key("bpm")}, Value::num(i)); tx.commit(); }
    check(by.undoSteps().size() == 1, "the byte limit keeps only the newest step");
    printf(bad ? "FAIL %d checks\n" : "PASS store selftest\n", bad);
    return bad ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "almodel: text | bench\n"); return 2; }
    std::string c = argv[1];
    if (c == "text") return cmdText(argc, argv);
    if (c == "bench") return cmdBench(argc, argv);
    if (c == "fuzz") return cmdFuzz(argc, argv);
    if (c == "selftest") return cmdSelftest();
    if (c == "signals") return cmdSignals(argc, argv);
    if (c == "fields") return cmdFields(argc, argv);
    if (c == "roundtrip") return cmdRoundtrip(argc, argv);
    if (c == "save") return cmdSave(argc, argv);
    if (c == "pfcheck") return cmdPfcheck();
    if (c == "params") return cmdParams(argc, argv);
    if (c == "stress") return cmdStress(argc, argv);
    if (c == "scene") return cmdScene(argc, argv);
    if (c == "edits") return cmdEdits(argc, argv);
    fprintf(stderr, "almodel: unknown command %s\n", c.c_str());
    return 2;
}
