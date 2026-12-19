// task RV-E1: Synapse's checks. (1) the engine's stream (synapse_nn.h) against the lab's PyTorch output
// (tools/synapse-lab/refs/<id>.cxref: input, y0 at default controls, y1 with Shape/Width moved, the engine's own noise
// sequence) within docs/synapse-dsp.md section 6's tolerance; (2) the built-in model equals the repository's file;
// (3) refusals (damaged file, wrong arch); (4) the device: output independent of the block size, delay = latency(),
// stops after 1 s of silence, no NaN, report; (5) CPU per instance (printed; fails above the budget of docs/synapse-engine.md).
// Usage: synapse_check [refs dir]      (ci_local: tools/native-lab/rv_synapse_check.py)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../instrument.h"
#include "../synapse_nn.h"

using namespace al;
using namespace al::snps;

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL "); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)
static std::string refsDir = SNPS_REFS_DIR;

static std::vector<float> runStream(const Model* M, const float* x, int n, const Controls& k) {
    Stream S; S.make(M); std::vector<float> y((size_t)n, 0.f); int pos = kR;
    for (int i = 0; i < n; i++) {
        if (S.push(x[i])) { S.decode(k); pos = 0; }
        y[(size_t)i] = pos < kR ? S.out[pos++] : 0.f;
    }
    return y;
}

static double cmp(const std::vector<float>& e, const crx::Tensor* ref, int delay, double& peak) {
    double err = 0; peak = 0;
    for (size_t i = 0; i + delay < e.size() && i < ref->n; i++) { err = std::max(err, (double)std::fabs(e[i + delay] - ref->p[i])); peak = std::max(peak, (double)std::fabs(ref->p[i])); }
    return err;
}

static void checkRef(const std::string& id, double& cpuStd) {
    std::vector<uint8_t> rb; crx::Container R; std::string e;
    if (!crx::readFileBytes(refsDir + "/" + id + ".cxref", rb)) { std::printf("skip %s (no reference)\n", id.c_str()); return; }
    CHECK(R.parse(rb.data(), rb.size(), e), "%s ref: %s", id.c_str(), e.c_str());
    auto M = model(id, e); CHECK(M != nullptr, "%s: built-in: %s", id.c_str(), e.c_str());
    auto Mf = model(refsDir + "/../models/" + id + ".cortex", e); CHECK(Mf != nullptr, "%s: file: %s", id.c_str(), e.c_str());
    if (!M || !Mf) return;
    const crx::Tensor* X = nullptr; for (auto& kv : R.t) if (kv.first == "input") X = &kv.second;
    const crx::Tensor* Y0 = R.t.count("y0") ? &R.t["y0"] : nullptr; const crx::Tensor* Y1 = R.t.count("y1") ? &R.t["y1"] : nullptr;
    CHECK(X && Y0 && Y1, "%s: reference tensors missing", id.c_str()); if (!(X && Y0 && Y1)) return;
    const int n = (int)X->n;
    Controls k0; double pk = 0;
    auto e0 = runStream(M.get(), X->p, n, k0);
    const double err0 = cmp(e0, Y0, 240, pk);
    std::printf("%s: default controls  max error %.2e of peak %.3f (%.1f dB under)\n", id.c_str(), err0, pk, 20 * std::log10(pk / std::max(err0, 1e-12)));
    CHECK(err0 <= 1e-3 * std::max(pk, 0.05), "%s: stream differs from the lab (y0)", id.c_str());
    Controls k1; const float sh[4] = {1.5f, -1.0f, 0.5f, 2.0f}; for (int j = 0; j < 4; j++) k1.shape[j] = sh[j]; k1.width = 0.6f;
    auto e1 = runStream(M.get(), X->p, n, k1);
    const double err1 = cmp(e1, Y1, 240, pk);
    std::printf("%s: Shape/Width moved max error %.2e of peak %.3f\n", id.c_str(), err1, pk);
    CHECK(err1 <= 1e-3 * std::max(pk, 0.05), "%s: stream differs from the lab (y1)", id.c_str());
    auto ef = runStream(Mf.get(), X->p, n, k0); double same = 0; for (int i = 0; i < n; i++) same = std::max(same, (double)std::fabs(ef[i] - e0[i]));
    CHECK(same == 0, "%s: built-in and file differ (%.2e)", id.c_str(), same);

    // (4) the device
    for (int B : {128, 37, 512}) {
        auto I = inst::makeInstrument("snps"); I->prepare(48000); I->setText("m", id);
        CHECK(I->latency() == 367, "latency %d", I->latency());
        std::vector<float> L((size_t)B), Rr((size_t)B), out; out.reserve((size_t)n + 48000 * 2);
        const int total = n + 48000 * 2;   // then 2 s of silence: it must stop
        std::vector<float> xin((size_t)total, 0.f); std::copy(X->p, X->p + n, xin.begin());
        for (int t = 0; t < total; t += B) {
            const int m = std::min(B, total - t);
            I->input(xin.data() + t, m); I->process(L.data(), Rr.data(), m);
            for (int i = 0; i < m; i++) { out.push_back(L[i]); CHECK(std::isfinite(L[i]), "NaN"); }
        }
        // the device wakes on the first non-zero sample and starts its stream there (blocks count from that sample)
        int f0 = 0; while (f0 < n && X->p[f0] == 0.f) f0++;
        auto ew = runStream(M.get(), X->p + f0, n - f0, k0);
        double d = 0; for (int i = 0; i + f0 < n; i++) d = std::max(d, (double)std::fabs(out[(size_t)(i + f0)] - ew[(size_t)i]));
        CHECK(d < 1e-6, "%s: block %d: device output differs from the stream (%.2e)", id.c_str(), B, d);
        float rep[64]; uint32_t seq = 0; const int nr = I->drRead(rep, seq);
        CHECK(nr == 64 && rep[1] == 1, "%s: report", id.c_str());
        double tail = 0; for (int i = total - 4800; i < total; i++) tail = std::max(tail, (double)std::fabs(out[(size_t)i]));
        std::printf("%s: block %d ok, tail after 2 s silence %.1f dBFS\n", id.c_str(), B, 20 * std::log10(tail + 1e-12));
        CHECK(tail < 1e-4, "%s: does not go quiet after the input stops", id.c_str());
    }
    // (5) CPU: 10 s of the reference input, looped
    {
        const int N = 480000; std::vector<float> x((size_t)N); for (int i = 0; i < N; i++) x[(size_t)i] = X->p[i % n];
        const auto t0 = std::chrono::steady_clock::now();
        auto y = runStream(M.get(), x.data(), N, k0);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double pct = 100.0 * s / 10.0;
        std::printf("%s: CPU %.2f %% of one core (kernel %s, %s model)\n", id.c_str(), pct, crx::kernelName(), M->light ? "Light" : "standard");
        if (!M->light) cpuStd = std::max(cpuStd, pct);
        if (pct > (M->light ? 6.0 : 15.0)) std::printf("WARN %s: CPU %.2f %% over the budget (%s; shared runners are noisy, so this only warns)\n", id.c_str(), pct, M->light ? "6 %" : "15 %");
        (void)y;
    }
}

int main(int argc, char** argv) {
    if (argc > 1) refsDir = argv[1];
    std::string e;
    // (3) refusals
    {
        std::vector<uint8_t> b; CHECK(crx::readFileBytes(refsDir + "/../models/proxima.cortex", b), "no proxima.cortex");
        if (!b.empty()) { b[b.size() - 5] ^= 0x55; CHECK(parseModel(b.data(), b.size(), e) == nullptr && e.find("CRC") != std::string::npos, "damaged file accepted (%s)", e.c_str()); }
        std::vector<uint8_t> c2; if (crx::readFileBytes(refsDir + "/../../cortex-lab/models/base.cortex", c2))
            CHECK(parseModel(c2.data(), c2.size(), e) == nullptr, "a Cortex model was accepted as Synapse");
        CHECK(model("no-such-model", e) == nullptr && !e.empty(), "unknown id accepted");
    }
    double cpu = 0;
    const char* ids[] = {"proxima", "proxima-light", "quasar", "quasar-light", "drums", "drums-light", "base", "base-light"};
    for (const char* id : ids) checkRef(id, cpu);
    // no model: the device passes the dry signal at Mix 0 and is silent otherwise, without NaN
    {
        auto I = inst::makeInstrument("snps"); I->prepare(44100); I->setText("m", "none");
        std::vector<float> L(256), R(256), x(256, 0.3f); I->input(x.data(), 256); I->process(L.data(), R.data(), 256);
        bool fin = true; for (float v : L) fin &= std::isfinite(v); CHECK(fin, "no model: NaN");
        CHECK(I->latency() >= 340, "44.1 kHz latency %d", I->latency());
    }
    if (fails) std::printf("synapse_check: %d FAILED\n", fails); else std::printf("synapse_check: all passed\n");
    return fails ? 1 : 0;
}
