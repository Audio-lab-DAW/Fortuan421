#include "rest/slice_cuts.h"

#include <algorithm>
#include <cmath>

#include "../../engine/jobs/aj_listen.h"
#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "edits.h"
#include "json.h"
#include "rest/audio_notes.h"
#include "rest/clip_menu.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {
using fm::Value;

namespace {
// a Sampler that plays its sounds whole, once and as recorded: not with the sound a new Sampler starts with
Value asRecorded(Value inst) {
  for (auto [k, x] : {std::pair{"tune", 0.0}, {"start", 0.0}, {"end", 1.0}, {"a", .001}, {"s", 1.0}, {"cut", 20000.0}, {"fenv", 0.0}, {"lfoa", 0.0}, {"gain", .8}}) inst = fm::objWith(inst, fm::key(k), Value::num(x));
  return fm::objWith(fm::objWith(inst, fm::key("mode"), Value::str("oneshot")), fm::key("loop"), Value::boolean(false));
}

clipfx::Buf partOf(const clipfx::Buf& b, std::pair<double, double> s) { return b.slice((size_t)(s.first * b.sr), (size_t)std::max(1.0, (s.second - s.first) * b.sr)); }

// too many cuts: those between the shortest neighbours go, so the slices still cover the whole clip
void thin(std::vector<double>& p, double end, size_t most) {
  while (p.size() > std::max<size_t>(1, most)) {
    size_t k = 1;
    double least = 1e18;
    for (size_t i = 1; i < p.size(); ++i)
      if (const double d = (i + 1 < p.size() ? p[i + 1] : end) - p[i - 1]; d < least) { least = d; k = i; }
    p.erase(p.begin() + (long)k);
  }
}
}  // namespace

Value notesOf(const std::vector<HeardNote>& ns) {
  std::vector<song::Song::ENote> v;
  for (auto& n : ns) { song::Song::ENote e; e.s = n.s; e.l = n.l; e.v = n.v; e.p = n.p; v.push_back(e); }
  return song::Song::notesValue(v);
}

bool SliceCuts::take(AppCore& app, const std::string& clipId, std::shared_ptr<const clipfx::Buf> b) {
  song::Song* S = songOf(app);
  int t, c;
  if (!S || !b || !S->findClip(clipId, t, c)) return false;
  if (b != buf) heard = false;
  id = clipId;
  buf = std::move(b);
  clip = S->tracks[t].clips[c];
  track = S->tracks[t].id;
  spb = S->tempo.span(clip.start, clip.start + clip.len) / std::max(1e-6, clip.len);
  if (!clip.warpOn) clip.off *= 60 / S->bpm / spb;  // both in beats of the clip's tempo
  f0 = std::clamp(sec(clip.off), 0.0, buf->seconds());
  f1 = std::clamp(sec(clip.off + clip.len), f0 + .01, std::max(f0 + .01, buf->seconds()));
  return true;
}

std::vector<double> SliceCuts::listen(const clipfx::Buf& b) { return al::aj::onsets(b.ch[0].data(), b.ch.back().data(), b.frames(), b.sr); }

double SliceCuts::sec(double at) const {
  if (!clip.warpOn || clip.warp.size() < 2) return at * spb;
  size_t i = 1;
  while (i < clip.warp.size() - 1 && clip.warp[i].b < at) ++i;
  auto &a = clip.warp[i - 1], &z = clip.warp[i];
  return a.s + (z.s - a.s) * (at - a.b) / std::max(1e-9, z.b - a.b);
}

double SliceCuts::beat(double s) const {
  if (!clip.warpOn || clip.warp.size() < 2) return s / spb - clip.off;
  size_t i = 1;
  while (i < clip.warp.size() - 1 && clip.warp[i].s < s) ++i;
  auto &a = clip.warp[i - 1], &z = clip.warp[i];
  return a.b + (z.b - a.b) * (s - a.s) / std::max(1e-9, z.s - a.s) - clip.off;
}

void SliceCuts::find() {
  cuts = {f0};
  if (mode == "hits") {
    if (!heard) { hits = listen(*buf); heard = true; }
    for (double s : hits) if (s > f0 + .02 && s < f1 - .02) cuts.push_back(s);
  } else if (mode == "grid") {
    for (double b = std::ceil(clip.off / grid - 1e-9) * grid; b < clip.off + clip.len - 1e-6; b += grid) { const double s = sec(b); if (s > f0 + .005 && s < f1 - .005) cuts.push_back(s); }
  } else for (int i = 1; i < parts; ++i) cuts.push_back(f0 + (f1 - f0) * i / parts);
  thin(cuts, f1, kMost);
}

std::vector<std::pair<double, double>> SliceCuts::slices(size_t most) const {
  std::vector<double> p = cuts;
  std::sort(p.begin(), p.end());
  thin(p, f1, most);
  std::vector<std::pair<double, double>> o;
  for (size_t i = 0; i < p.size(); ++i) { const double e = i + 1 < p.size() ? p[i + 1] : f1; if (e - p[i] > .004) o.push_back({p[i], e}); }
  return o;
}

bool SliceCuts::add(double s) {
  if (cuts.size() >= kMost || s <= f0 + .005 || s >= f1 - .005) return false;
  cuts.push_back(s);
  std::sort(cuts.begin(), cuts.end());
  return true;
}

void SliceCuts::hear(AppCore& app, int i) const {
  const auto L = slices();
  if (i < 0 || i >= (int)L.size()) return;
  const clipfx::Buf a = partOf(*buf, L[(size_t)i]);
  song::Engine& en = app.arrangement()->engine();
  en.previewStop();
  en.preview(a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr);
}

std::string SliceCuts::make(AppCore& app, bool pads, bool clipToo) {
  song::Song* S = songOf(app);
  const size_t all = slices().size();
  auto L = pads || all <= kKeys ? slices() : slices(kKeys);
  if (pads && L.size() > 16) L.resize(16);
  if (!S || L.empty()) return "";
  const int key0 = std::min(36, 128 - (int)L.size());  // from C1 up; lower when they need more keys
  const size_t steps = S->history().undoSteps().size();
  std::vector<Value> list;
  std::string err;
  auto num = [](double v) { return Value::num(v); };
  for (size_t i = 0; i < (pads ? 16 : L.size()); ++i) {
    fm::ObjBuilder o;
    const std::string name = "Slice " + std::to_string(i + 1);
    if (pads) {
      const bool on = i < L.size();
      o.set(fm::key("type"), Value::str(on ? "smp" : "off"));
      o.set(fm::key("name"), Value::str(on ? name : "Empty"));
      for (auto [k, v] : {std::pair{"tune", 0.0}, {"dec", 1.0}, {"tone", .5}, {"lvl", .8}, {"pan", 0.0}}) o.set(fm::key(k), num(v));
      o.set(fm::key("mute"), Value::boolean(false));
      if (on) { o.set(fm::key("buf"), Value::str(clip.buf)); o.set(fm::key("s"), num(L[i].first)); o.set(fm::key("e"), num(L[i].second)); }
    } else {  // each slice its own sound on one key
      const clipfx::Buf a = partOf(*buf, L[i]);
      const std::string b = S->addAudio(a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr, err);
      if (b.empty()) return "Could not add the slices: " + err;
      o.set(fm::key("f"), Value::str(b));
      for (const char* k : {"lo", "hi", "root"}) o.set(fm::key(k), num(key0 + (double)i));
      o.set(fm::key("vlo"), num(0));
      o.set(fm::key("vhi"), num(127));
      o.set(fm::key("name"), Value::str(name));
    }
    list.push_back(o.build());
  }
  std::vector<HeardNote> N;
  for (size_t i = 0; i < L.size(); ++i) {
    const double a = beat(L[i].first), z = std::min(beat(L[i].second), clip.len);
    if (a < -1e-6 || a >= clip.len - 1e-6) continue;
    N.push_back({std::max(0.0, a), std::max(.03, z - std::max(0.0, a)), .85, key0 + (int)i});
  }
  app.arrangement()->selTrack = S->trackIndex(track);
  const int t = cmds::addInstrumentTrack(app, pads ? "drums" : "sampler");
  if (t < 0) return "";
  std::string nm = clip.name.empty() ? "Audio" : clip.name;
  if (const size_t dot = nm.rfind('.'); dot != std::string::npos && dot > 0 && nm.size() - dot <= 5) nm.resize(dot);
  nm += " slices";
  S->editTrack(t, "Slice", [&](Value& v) {
    Value inst = fm::objWith(v.get("inst"), fm::key(pads ? "pads" : "npz"), fm::makeArr(std::move(list)));
    if (pads) inst = fm::objWith(inst, fm::key("psel"), num(0));
    else inst = asRecorded(inst);
    v = fm::objWith(fm::objWith(v, fm::key("name"), Value::str(nm)), fm::key("inst"), inst);
    if (clipToo && !N.empty()) {
      fm::ObjBuilder c;
      c.set(fm::key("id"), Value::str(fm::edits::newId()));
      c.set(fm::key("name"), Value::str(nm));
      c.set(fm::key("start"), num(clip.start));
      c.set(fm::key("len"), num(clip.len));
      c.set(fm::key("off"), num(0));
      c.set(fm::key("notes"), notesOf(N));
      v = fm::objWith(v, fm::key("clips"), fm::makeArr({c.build()}));
    }
    return true;
  });
  S->squashSince(steps, pads ? "Slice to pads" : "Slice to the Sampler");
  if (!pads) ensureZoneFiles(*S);
  app.arrangement()->edited(true);
  app.arrangement()->selectTrack(t);
  return std::string(pads ? "Drum kit" : "Sampler") + " made with " + std::to_string(L.size()) + " slices" +
                (pads && all > 16 ? "; the first 16 went to the pads, use the Sampler for more" : "") +
                (!pads && all > L.size() ? " (one per key; the shortest of the " + std::to_string(all) + " were joined)" : "") + ". Undo takes it back.";
}

bool sampleToSampler(AppCore& app, const std::string& name, const std::string& buf) {
  song::Song* S = songOf(app);
  if (!S || buf.empty()) return false;
  const size_t steps = S->history().undoSteps().size();
  const int t = cmds::addInstrumentTrack(app, "sampler");
  if (t < 0) return false;
  fm::ObjBuilder o;
  o.set(fm::key("name"), Value::str(name));
  o.set(fm::key("f"), Value::str(buf));
  for (auto [k, x] : {std::pair{"lo", 0.0}, {"hi", 127.0}, {"root", 60.0}, {"vlo", 0.0}, {"vhi", 127.0}}) o.set(fm::key(k), Value::num(x));
  S->editTrack(t, "To Sampler", [&](Value& v) {
    const Value inst = fm::objWith(v.get("inst"), fm::key("npz"), fm::makeArr({o.build()}));
    v = fm::objWith(fm::objWith(v, fm::key("name"), Value::str(name)), fm::key("inst"), asRecorded(inst));
    return true;
  });
  S->squashSince(steps, "To Sampler");
  ensureZoneFiles(*S);
  app.arrangement()->edited(true);
  app.arrangement()->selectTrack(t);
  return true;
}

}  // namespace fn::rest
