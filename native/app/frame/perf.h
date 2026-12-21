// Fortuan Native (task NUI stage 14): performance report and benchmark run. One recorder sees every presented frame
// (AppFrame::frameDone) and writes nothing until asked. A report is plain text and JSON: the numbers Ilja's goals are
// stated in (fps, UI ms p50/p95, GPU ms, dropped frames, redrawn share), per step when a benchmark ran.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/json.h"
#include "platform/platform.h"

namespace fn::frame {

struct PerfSummary {
  std::string name;
  int frames = 0;
  double seconds = 0, fps = 0;
  double intervalP50 = 0, intervalP95 = 0, intervalMax = 0;
  double uiP50 = 0, uiP95 = 0, uiMax = 0;
  double gpuAvg = -1;
  int dropped = 0;  // intervals longer than 1.5 display frames
  double dirtyShare = 0;
  Json toJson() const;
  std::string line() const;  // one table row
};

class PerfRecorder {
 public:
  void setDisplayHz(double hz) { fHz = hz > 0 ? hz : 60; }
  void frame(const FrameTiming& t, double dirtyShare);
  // A segment is a named stretch of frames (a benchmark step); beginSegment ends the one before.
  void beginSegment(const std::string& name);
  PerfSummary endSegment();
  PerfSummary summary(const std::string& name, size_t from, size_t to) const;
  PerfSummary whole() const { return summary("all", 0, fFrames.size()); }
  PerfSummary lastSeconds(double s) const;
  const std::vector<PerfSummary>& segments() const { return fDone; }
  void clear() { fFrames.clear(); fDone.clear(); fOpen = false; }
  size_t count() const { return fFrames.size(); }

 private:
  struct F { FrameTiming t; float dirty; };
  std::vector<F> fFrames;
  std::vector<PerfSummary> fDone;
  size_t fSegFrom = 0;
  std::string fSegName;
  bool fOpen = false;
  double fHz = 60;
};

// The text a user pastes into a bug report: build, platform, backend, summary, steps, extra lines from the engine.
struct ReportHeader {
  std::string version, platform, backend, window;
  double displayHz = 0;
  std::vector<std::string> extra;  // e.g. engine CPU, heaviest tracks (stage 6+ add theirs)
};
std::string makeReport(const ReportHeader& h, const PerfRecorder& r);
Json makeReportJson(const ReportHeader& h, const PerfRecorder& r);

// Benchmark: scripted steps run on the frame clock (one animate() view, no timer). Each step has an action run at its
// start (open the Mixer, scroll, play...) and a length in seconds. Results are the recorder's segments.
struct BenchStep {
  std::string name;
  double seconds = 3;
  std::function<void()> start;
  std::function<void()> end;
};
class Benchmark {
 public:
  Benchmark(ui::Window& w, PerfRecorder& r) : fWin(w), fRec(r) {}
  void run(std::vector<BenchStep> steps, std::function<void()> done);
  bool running() const { return fRunning; }
  // called by the AppFrame's clock view on every frame while running
  bool tick(double now);
  int step() const { return fIdx; }

 private:
  ui::Window& fWin;
  PerfRecorder& fRec;
  std::vector<BenchStep> fSteps;
  std::function<void()> fDone;
  int fIdx = -1;
  double fT0 = 0;
  bool fRunning = false, fIn = false;
};

// The Performance window: live numbers (refreshed once a second by one wake), Copy report, Run benchmark.
ui::View* openPerformance(ui::Window& w, PerfRecorder& r, std::function<ReportHeader()> header,
                          std::function<void()> runBenchmark);

}  // namespace fn::frame
