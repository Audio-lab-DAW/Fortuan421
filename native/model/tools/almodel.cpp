// almodel: command line for the song model (task NUI stage 2). Design: docs/native-ui/song-model.md.
//   almodel text IN OUT [IN OUT ...]   read each JSON text and write it back as the page's JSON.stringify would
//   almodel bench FILE [ROUNDS]        time reading and writing a JSON text, count memory
//   almodel fuzz FILE.json... [--steps N] [--runs R] [--seed S]   random edits/undo/redo against doc.h (tests/fuzz.h)
//   almodel selftest                   the store's rules: abort, amend, limits, refusals
#include "../json.h"
#include "../store.h"
#include "../tests/fuzz.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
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
    fprintf(stderr, "almodel: unknown command %s\n", c.c_str());
    return 2;
}
