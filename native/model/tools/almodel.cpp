// almodel: command line for the song model (task NUI stage 2). Design: docs/native-ui/song-model.md.
//   almodel text IN OUT [IN OUT ...]   read each JSON text and write it back as the page's JSON.stringify would
//   almodel bench FILE [ROUNDS]        time reading and writing a JSON text, count memory
#include "../json.h"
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

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "almodel: text | bench\n"); return 2; }
    std::string c = argv[1];
    if (c == "text") return cmdText(argc, argv);
    if (c == "bench") return cmdBench(argc, argv);
    fprintf(stderr, "almodel: unknown command %s\n", c.c_str());
    return 2;
}
