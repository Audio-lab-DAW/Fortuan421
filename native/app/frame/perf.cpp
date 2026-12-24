#include "frame/perf.h"

#include <algorithm>
#include <cstdio>

#include "core/ui/win_tab.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

static double pct(std::vector<double> v, double p) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[std::min(v.size() - 1, (size_t)(p * (v.size() - 1) + 0.5))];
}

void PerfRecorder::frame(const FrameTiming& t, double dirty) {
  if (fFrames.size() < 600000) fFrames.push_back({t, (float)dirty});
}

void PerfRecorder::beginSegment(const std::string& name) {
  if (fOpen) endSegment();
  fSegFrom = fFrames.size();
  fSegName = name;
  fOpen = true;
}

PerfSummary PerfRecorder::endSegment() {
  PerfSummary s = summary(fSegName, fSegFrom, fFrames.size());
  if (fOpen) fDone.push_back(s);
  fOpen = false;
  return s;
}

PerfSummary PerfRecorder::summary(const std::string& name, size_t from, size_t to) const {
  PerfSummary s;
  s.name = name;
  to = std::min(to, fFrames.size());
  if (from >= to) return s;
  std::vector<double> iv, ui;
  double gpu = 0, dirty = 0;
  int gn = 0;
  for (size_t i = from; i < to; ++i) {
    const FrameTiming& t = fFrames[i].t;
    if (t.intervalMs > 0 && i > from) { iv.push_back(t.intervalMs); s.seconds += t.intervalMs / 1000; }
    ui.push_back(t.cpuMs);
    if (t.gpuMs >= 0) { gpu += t.gpuMs; ++gn; }
    dirty += fFrames[i].dirty;
    if (t.intervalMs > 1.5 * 1000.0 / fHz) ++s.dropped;
  }
  s.frames = (int)(to - from);
  s.fps = s.seconds > 0 ? iv.size() / s.seconds : 0;
  s.intervalP50 = pct(iv, 0.5);
  s.intervalP95 = pct(iv, 0.95);
  s.intervalMax = iv.empty() ? 0 : *std::max_element(iv.begin(), iv.end());
  s.uiP50 = pct(ui, 0.5);
  s.uiP95 = pct(ui, 0.95);
  s.uiMax = ui.empty() ? 0 : *std::max_element(ui.begin(), ui.end());
  s.gpuAvg = gn ? gpu / gn : -1;
  s.dirtyShare = dirty / (to - from);
  return s;
}

PerfSummary PerfRecorder::lastSeconds(double sec) const {
  double t = 0;
  size_t i = fFrames.size();
  while (i > 0 && t < sec * 1000) t += fFrames[--i].t.intervalMs;
  return summary("last " + std::to_string((int)sec) + " s", i, fFrames.size());
}

Json PerfSummary::toJson() const {
  Json j = Json::object();
  j.set("name", name).set("frames", frames);
  j.set("seconds", seconds);
  j.set("fps", fps);
  j.set("intervalP50", intervalP50);
  j.set("intervalP95", intervalP95);
  j.set("intervalMax", intervalMax);
  j.set("uiP50", uiP50);
  j.set("uiP95", uiP95);
  j.set("uiMax", uiMax);
  j.set("gpuAvg", gpuAvg);
  j.set("dropped", dropped);
  j.set("dirtyShare", dirtyShare);
  return j;
}

std::string PerfSummary::line() const {
  char gpuTxt[24], b[256];
  if (gpuAvg < 0) std::snprintf(gpuTxt, sizeof gpuTxt, "n/a");
  else std::snprintf(gpuTxt, sizeof gpuTxt, "%.2f ms", gpuAvg);
  std::snprintf(b, sizeof b, "%-22s %6.1f fps  frame p95 %5.1f ms  UI p50 %4.2f p95 %4.2f ms  GPU %s  dropped %d  redrawn %2.0f %%",
                name.c_str(), fps, intervalP95, uiP50, uiP95, gpuTxt, dropped, dirtyShare * 100);
  return b;
}

std::string makeReport(const ReportHeader& h, const PerfRecorder& r) {
  std::string o = "Fortuan Native " + h.version + " · " + h.platform + " · " + h.backend + " · " + h.window;
  char b[64];
  std::snprintf(b, sizeof b, " · display %.0f Hz\n", h.displayHz);
  o += b;
  o += "frames recorded: " + std::to_string(r.count()) + "\n";
  o += r.whole().line() + "\n";
  for (auto& s : r.segments()) o += "  " + s.line() + "\n";
  for (auto& e : h.extra) o += e + "\n";
  return o;
}

Json makeReportJson(const ReportHeader& h, const PerfRecorder& r) {
  Json j = Json::object();
  j.set("version", h.version).set("platform", h.platform).set("backend", h.backend).set("window", h.window);
  j.set("displayHz", h.displayHz);
  j.set("all", r.whole().toJson());
  Json st = Json::array();
  for (auto& s : r.segments()) st.push(s.toJson());
  j.set("steps", std::move(st));
  Json ex = Json::array();
  for (auto& e : h.extra) ex.push(e);
  j.set("extra", std::move(ex));
  return j;
}

// ---- benchmark

void Benchmark::run(std::vector<BenchStep> steps, std::function<void()> done) {
  fSteps = std::move(steps);
  fDone = std::move(done);
  fIdx = -1;
  fRunning = true;
  fRec.clear();
}

bool Benchmark::tick(double now) {
  if (!fRunning || fIn) return fRunning;  // a step's own action must not drive the clock
  struct G { bool& f; G(bool& x) : f(x) { f = true; } ~G() { f = false; } } g(fIn);
  if (fIdx >= 0 && now - fT0 < fSteps[fIdx].seconds) return true;
  if (fIdx >= 0) {
    fRec.endSegment();
    if (fSteps[fIdx].end) fSteps[fIdx].end();
  }
  if (++fIdx >= (int)fSteps.size()) {
    fRunning = false;
    if (fDone) fDone();
    return false;
  }
  fT0 = now;
  fRec.beginSegment(fSteps[fIdx].name);
  if (fSteps[fIdx].start) fSteps[fIdx].start();
  return true;
}

// ---- window

namespace {
class PerfView : public Box {
 public:
  PerfView(PerfRecorder& r, std::function<ReportHeader()> hdr, std::function<void()> bench)
      : Box(Box::Panel2, 8, true), fRec(r), fHdr(std::move(hdr)) {
    width(640).padding(16).gap(10);
    outset = 14;
    addFloatPill(this, "Performance");
    fText = add<Label>("", 2, Label::Lab);
    fText->table();  // a report in columns made with spaces
    View* row = add<View>();
    row->row().gap(8).justify(2);
    row->add<Button>("Copy report", [this] { window()->host().setClipboardText(makeReport(fHdr(), fRec)); window()->notify("Report copied", 1); });
    if (bench) row->add<Button>("Run benchmark", [this, bench] { window()->closeLayer(this); bench(); });
    row->add<Button>("Close", [this] { window()->closeLayer(this); })->setOn(true);
    refresh();
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  void wake(double now) override { refresh(); }
  Label* text() const { return fText; }

 private:
  void refresh() {
    ReportHeader h = fHdr ? fHdr() : ReportHeader{};
    PerfSummary s = fRec.lastSeconds(10);
    std::string t = s.line() + "\n\n";
    for (auto& g : fRec.segments()) t += g.line() + "\n";
    if (fRec.segments().empty()) t += "No benchmark run yet.\n";
    for (auto& e : h.extra) t += e + "\n";
    fText->setText(t);
    if (window()) wakeAt(window()->now() + 1.0);  // one wake a second while open (idle frames are not drawn)
  }
  PerfRecorder& fRec;
  std::function<ReportHeader()> fHdr;
  Label* fText;
};
}  // namespace

View* openPerformance(Window& w, PerfRecorder& r, std::function<ReportHeader()> header, std::function<void()> runBenchmark) {
  auto v = std::make_unique<PerfView>(r, std::move(header), std::move(runBenchmark));
  PerfView* p = v.get();
  p->winId = "performance";
  p->floats = true;
  View* l = w.openLayer(std::move(v), {0, 0}, true);
  p->wakeAt(w.now() + 1.0);
  return l;
}

}  // namespace fn::frame
