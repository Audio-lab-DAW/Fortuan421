// Fortuan Native (task NUI stage 3): the GPU self-test both window platforms run in CI and on request
// ("Fortuan Native" --selftest <dir>): draws the test scene into ONE offscreen GPU surface for 240 frames, measures UI ms
// (draw + flush + submit) and GPU ms (Skia's GPU stats when the backend has them), writes a PNG and summary.json.
#pragma once
#include <string>

class GrDirectContext;

namespace fn {
class Host;
int runGpuSelftest(GrDirectContext* ctx, Host& host, const std::string& outDir, int widthPx = 2560, int heightPx = 1600,
                   float scale = 2, int shapes = 2000);
}  // namespace fn
