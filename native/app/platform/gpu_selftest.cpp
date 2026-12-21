// Fortuan Native (task NUI stage 3): see gpu_selftest.h.
#include "platform/gpu_selftest.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#include "core/app_core.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "include/gpu/GpuTypes.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"

namespace fn {

namespace {
struct GpuDone {
  double* slot;
};
void onDone(void* ctx, const skgpu::GpuStats& s) {
  auto* d = static_cast<GpuDone*>(ctx);
  if (s.elapsedTime) *d->slot = s.elapsedTime / 1e6;  // ns -> ms
  delete d;
}
}  // namespace

int runGpuSelftest(GrDirectContext* ctx, Host& host, const std::string& out, int W, int H, float scale, int shapes) {
  std::filesystem::create_directories(out);
  auto fail = [&](const char* why) {
    std::ofstream(out + "/summary.json") << "{\"ok\":false,\"why\":\"" << why << "\"}\n";
    std::fprintf(stderr, "selftest: %s\n", why);
    return 1;
  };
  if (!ctx) return fail("no GPU context");
  SkImageInfo ii = SkImageInfo::Make(W, H, kRGBA_8888_SkColorType, kPremul_SkAlphaType, SkColorSpace::MakeSRGB());
  auto surf = SkSurfaces::RenderTarget(ctx, skgpu::Budgeted::kNo, ii, 1, kTopLeft_GrSurfaceOrigin, nullptr);
  if (!surf) return fail("could not make a GPU render target");

  AppCore app(host, shapes, false);
  app.newSong("");  // the app as it opens: the arrangement with the empty start song (no test screens in the app)
  using clk = std::chrono::steady_clock;
  const int N = 240;
  static double gpu[N];
  for (double& g : gpu) g = -1;
  double cpuSum = 0, cpuMax = 0, gpuSum = 0;
  std::vector<double> gpuWait, cpuSteady;  // last 60 frames (after shader warm-up)
  int gpuN = 0;
  auto start = clk::now();
  for (int i = 0; i < N; ++i) {
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, scale, i / 60.0);
    GrFlushInfo fi;
    fi.fGpuStatsFlags = skgpu::GpuStatsFlags::kElapsedTime;
    fi.fFinishedWithStatsProc = onDone;
    fi.fFinishedContext = new GpuDone{&gpu[i]};
    ctx->flush(surf.get(), SkSurfaces::BackendSurfaceAccess::kNoAccess, fi);
    ctx->submit(GrSyncCpu::kNo);
    double cpu = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    cpuSum += cpu;
    cpuMax = std::max(cpuMax, cpu);
    app.frameDone({cpu, i > 2 ? gpu[i - 3] : -1, 1000.0 / 60});
    if (i >= N - 60) {  // the last 60 frames wait for the GPU: that wait is the GPU time when the backend has no stats
      auto w0 = clk::now();
      ctx->submit(GrSyncCpu::kYes);
      gpuWait.push_back(std::chrono::duration<double, std::milli>(clk::now() - w0).count());
      cpuSteady.push_back(cpu);
    } else if (i % 3 == 2) {
      ctx->submit(GrSyncCpu::kYes);  // keep at most a few frames in flight, like a swap chain
    }
  }
  ctx->submit(GrSyncCpu::kYes);
  ctx->checkAsyncWorkCompletion();
  double wall = std::chrono::duration<double, std::milli>(clk::now() - start).count();
  for (double g : gpu)
    if (g >= 0) { gpuSum += g; ++gpuN; }

  SkBitmap bm;
  bm.allocPixels(ii);
  bool read = surf->readPixels(bm, 0, 0);
  if (read) {
    SkFILEWStream f((out + "/gpu-frame.png").c_str());
    SkPngEncoder::Encode(&f, bm.pixmap(), {});
  }
  auto avgOf = [](const std::vector<double>& v) {
    double t = 0;
    for (double x : v) t += x;
    return v.empty() ? -1.0 : t / v.size();
  };
  char json[800];
  std::snprintf(json, sizeof json,
                "{\"ok\":%s,\"backend\":\"%s\",\"size\":\"%dx%d\",\"shapes\":%d,\"frames\":%d,\"ui_ms_avg\":%.3f,"
                "\"ui_ms_max\":%.3f,\"ui_ms_steady\":%.3f,\"gpu_ms_avg\":%.3f,\"gpu_ms_frames\":%d,\"gpu_wait_ms_steady\":%.3f,"
                "\"wall_ms_per_frame\":%.3f}\n",
                read ? "true" : "false", host.backendName().c_str(), W, H, shapes, N, cpuSum / N, cpuMax,
                avgOf(cpuSteady), gpuN ? gpuSum / gpuN : -1.0, gpuN, avgOf(gpuWait), wall / N);
  std::ofstream(out + "/summary.json") << json;
  std::printf("%s", json);
  return read ? 0 : 1;
}

}  // namespace fn
