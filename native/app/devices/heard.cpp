#include "devices/heard.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"

namespace fn::dev {

void Heard::add(const std::vector<NoteIn>& in, double t) {
  now = t;
  for (const NoteIn& e : in) {
    if (e.vel <= 0) {
      for (auto n = notes.rbegin(); n != notes.rend(); ++n)
        if (n->pitch == e.pitch && n->off > t) { n->off = t; break; }
      continue;
    }
    for (Note& n : notes) if (n.pitch == e.pitch && n.off > t) n.off = t;  // the same key again
    if (notes.size() >= 24) notes.erase(notes.begin());
    notes.push_back({e.pitch, e.vel, t, e.seconds > 0 ? t + e.seconds : kHeld, count++});
  }
}

void Heard::letGo(double t) {
  for (Note& n : notes) n.off = std::min(n.off, t);
}

bool Heard::active(double tail) const {
  for (const Note& n : notes) if (n.off + tail > now) return true;
  return false;
}

void Heard::forget(double tail) {
  notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const Note& n) { return n.off + tail <= now; }), notes.end());
}

double Heard::env(const Note& n, double a, double d, double s, double r) const {
  auto down = [&](double t) { return t < a ? t / std::max(1e-4, a) : s + (1 - s) * std::pow(std::max(0., 1 - (t - a) / std::max(1e-4, d)), 2); };
  const double t = std::max(0., age(n)), l = dur(n);
  if (t <= l) return down(t);
  const double u = std::min(1., (t - l) / std::max(.02, r));
  return down(l) * (1 - u) * (1 - u);
}

double Heard::env(double a, double d, double s, double r) const {
  double m = 0;
  for (const Note& n : notes) m = std::max(m, env(n, a, d, s, r));
  return m;
}

bool Moving::feed(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report, double t) {
  if (report && !report->empty()) notes.report = *report;
  fFed = t;
  if (stopped) notes.letGo(t);
  bool begins = false;
  if (Heard::motion && !in.empty()) {
    notes.add(in, t);
    fSound = t;
    if (!on) { on = begins = true; since = t; }
  }
  if (!on) return false;
  if (level > .0005f) fSound = t;
  if (!Heard::motion || t - fSound > 1) notes.notes.clear();  // muted, or a note whose end was lost: nothing to show
  return begins;
}

bool Moving::due(double t, double tail) {
  if (!on || t - fFrame < 1 / Heard::rate - .002) return false;
  fFrame = t;
  notes.now = t;
  if (t - fFed > .5) notes.notes.clear();  // folded or hidden meanwhile: nobody tells it any more
  notes.forget(tail);
  if (!notes.active(tail)) {  // one last frame, still again
    on = false;
    notes = {};
  }
  return true;
}

void StillCopy::draw(SkCanvas* c, SkSize z, const std::string& theme, const std::function<void(SkCanvas*)>& paint) {
  const float k = std::max(.5f, c->getTotalMatrix().getMaxScale());
  if (!fImage || stale || k != fScale || theme != fTheme) {
    stale = false;
    fScale = k;
    fTheme = theme;
    fImage = nullptr;
    const SkImageInfo ii = SkImageInfo::MakeN32Premul((int)std::ceil(z.width() * k), (int)std::ceil(z.height() * k), c->imageInfo().refColorSpace());
    sk_sp<SkSurface> s = c->makeSurface(ii);
    if (!s) s = SkSurfaces::Raster(ii);
    if (s) {
      s->getCanvas()->scale(k, k);
      paint(s->getCanvas());
      ++paints;
      fImage = s->makeImageSnapshot();
    }
  }
  if (fImage) c->drawImageRect(fImage, SkRect::MakeWH(fImage->width() / k, fImage->height() / k), SkSamplingOptions());
  else paint(c);
}

}  // namespace fn::dev
