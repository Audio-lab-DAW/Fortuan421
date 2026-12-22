// albus: renders a mixer scene with groups, sends, returns, delay compensation and the master's devices
// (task NB-N3d). Offline, no sound card; macOS and Linux. The scene is one JSON file, as make_bus_ref.py writes it:
//   {"sr":48000,"frames":24000,"quantum":512,"master":0.8,
//    "masterFx":[{"type":"limit","p":{...}}],
//    "nodes":[{"id":"a","kind":"audio","in":"in_st_a.wav","vol":0.7,"pan":-0.4,"fx":[{"type":"chorus","p":{...}}],"delay":0}, ...],
//    "inputs":{"g":[{"from":"a"},{"from":"b"}], "r":[{"from":"a","send":0.5}], "@master":[{"from":"g"},{"from":"r"}]},
//    "order":{"@master":[2,0,1]}}                       (order: optional, the summing order of a bus's inputs)
// An instrument track (task NB, the instruments of task NB2): "inst" is the track's instrument object from the
// project as it is (t.inst, its "preset" picks the instrument) and "clips" the app's MIDI clips, in beats:
//    {"id":"bass","kind":"midi","inst":{"preset":"psyb","cut":900},"clips":[{"s":0,"l":4,"off":0,"notes":[{"p":40,"s":0.25,"l":0.2,"v":0.9}]}]}
//    "trim" (dB), "width" (%), "phase": the track's own utility; a "duck" device's p.src names its trigger track.
//    a note plays when off <= n.s < off + l, at clip.s + n.s - off; muted notes (m) do not. The scene's "bpm" times them.
// Device settings ("p") are the ones the page posts to the worklet. Paths are relative to the scene's folder.
//   albus scene.json out.wav [--reps N] [--order bus=2,0,1] [--threads N]     (threads: the tracks on N threads, the same bits)
//   albus scene.json --plan        (no render: the delay compensation's plan as JSON, for tools/native-lab/nb_pdc_check.py)
#include "../../common/json.h"
#include "../../common/wav.h"
#include "../core/json_value.h"
#include "scene_load.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace al;

// the delays the graph planned: per node its own latency, the delay after its devices and the one before them, and what each
// connection and key waits
static int printPlan(const char* path) {
    BusGraph g; size_t frames = 0; std::string err;
    if (!loadScene(path, g, frames, {}, err)) { fprintf(stderr, "%s\n", err.c_str()); return 2; }
    auto conns = [&](const std::vector<BusConn>& v) {
        std::string o = "[";
        for (auto& c : v) o += (o.size() > 1 ? "," : "") + std::string("{\"from\":") + jstr(g.nodes[c.from].id) + ",\"send\":" + (c.send ? "true" : "false") + ",\"late\":" + std::to_string(c.late) + "}";
        return o + "]";
    };
    printf("{\"planned\":%s,\"lead\":%d,\"master\":%s,\"nodes\":[", g.planned ? "true" : "false", g.sourceDelay(), conns(g.masterIn).c_str());
    for (size_t i = 0; i < g.nodes.size(); i++) {
        const BusNode& n = g.nodes[i]; std::string k = "[";
        for (size_t q = 0; q < n.keys.size(); q++) k += (q ? "," : "") + std::string("{\"slot\":") + std::to_string(n.keys[q].first) + ",\"from\":" + jstr(g.nodes[n.keys[q].second].id) + ",\"late\":" + std::to_string(n.keyLines[q].late) + "}";
        printf("%s{\"id\":%s,\"latency\":%d,\"delay\":%d,\"head\":%d,\"in\":%s,\"keys\":%s]}", i ? "," : "", jstr(n.id).c_str(), n.ownLat, n.delay, n.head, conns(n.in).c_str(), k.c_str());
    }
    printf("]}\n");
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: albus scene.json out.wav [--reps N] [--order bus=2,0,1]...\n"); return 2; }
    if (std::string(argv[2]) == "--plan") return printPlan(argv[1]);
    int reps = 1, threads = 1;
    std::vector<std::pair<std::string, std::vector<int>>> orders;
    for (int i = 3; i + 1 < argc; i++) {
        std::string a = argv[i];
        if (a == "--reps") reps = atoi(argv[++i]);
        else if (a == "--threads") threads = atoi(argv[++i]);
        else if (a == "--order") {
            std::string o = argv[++i]; size_t eq = o.find('='); if (eq == std::string::npos) continue;
            std::vector<int> v; std::string l = o.substr(eq + 1); size_t p = 0;
            while (p <= l.size() && !l.empty()) { size_t k = l.find(',', p); if (k == std::string::npos) k = l.size(); v.push_back(atoi(l.substr(p, k - p).c_str())); p = k + 1; }
            orders.push_back({o.substr(0, eq), v});
        }
    }
    std::vector<float> L, R; double best = 1e9; size_t frames = 0; std::string err;
    std::unique_ptr<NodePool> pool; if (threads > 1) pool.reset(new NodePool(threads));
    BusGraph* last = nullptr; std::unique_ptr<BusGraph> keep;
    for (int r = 0; r < reps; r++) {
        keep.reset(new BusGraph());
        if (!loadScene(argv[1], *keep, frames, orders, err)) { fprintf(stderr, "%s\n", err.c_str()); return 2; }
        L.assign(frames, 0); R.assign(frames, 0);
        auto t0 = std::chrono::steady_clock::now();
        keep->render(frames, L.data(), R.data(), pool.get(), threads);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (s < best) best = s;
        last = keep.get();
    }
    Wav out; out.sr = (int)last->sr; out.ch = 2; out.data.resize(frames * 2);
    for (size_t i = 0; i < frames; i++) { out.data[2 * i] = L[i]; out.data[2 * i + 1] = R[i]; }
    if (!wavWrite(argv[2], out)) { fprintf(stderr, "cannot write %s\n", argv[2]); return 2; }
    size_t devs = last->masterChain ? last->masterChain->size() : 0; for (auto& n : last->nodes) devs += n.chain ? n.chain->size() : 0;
    printf("{\"frames\":%zu,\"nodes\":%zu,\"devices\":%zu,\"quantum\":%d,\"renderSeconds\":%s,\"timesRealTime\":%s}\n", frames, last->nodes.size(), devs, last->quantum,
           jnum(best).c_str(), jnum(best > 0 ? frames / last->sr / best : 0).c_str());
    return 0;
}
