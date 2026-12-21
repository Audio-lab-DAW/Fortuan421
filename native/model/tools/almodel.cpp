// almodel: command line for the song model (task NUI stage 2). Design: docs/native-ui/song-model.md.
//   almodel text IN OUT [IN OUT ...]   read each JSON text and write it back as the page's JSON.stringify would
//   almodel bench FILE [ROUNDS]        time reading and writing a JSON text, count memory
//   almodel fuzz FILE.json... [--steps N] [--runs R] [--seed S]   random edits/undo/redo against doc.h (tests/fuzz.h)
//   almodel signals FILE.json... [--steps N] [--runs R] [--seed S]   change sets and the id index (tests/signals_test.h)
//   almodel fields FILE.json...         keys the songs have that schema.def does not name (per kind)
//   almodel edits FILE.json             named edits on a song: results, views, signals, undo
//   almodel selftest                   the store's rules: abort, amend, limits, refusals
#include "../json.h"
#include "../store.h"
#include "../tests/fuzz.h"
#include "../tests/signals_test.h"
#include "../edits.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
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
    if (c == "edits") return cmdEdits(argc, argv);
    fprintf(stderr, "almodel: unknown command %s\n", c.c_str());
    return 2;
}
