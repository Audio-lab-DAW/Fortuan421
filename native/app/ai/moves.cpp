// Fortuan Native: the single mix moves (moves.h).
#include "ai/moves.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "ai/rx.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "scene.h"

namespace fn::ai {

double lowCutFor(const std::string& r) {
  static const std::pair<const char*, double> all[] = {{"pad", 150}, {"chords", 120}, {"keys", 120}, {"lead", 150}, {"pluck", 180}, {"vocal", 100}, {"hats", 350},
                                                       {"perc", 200}, {"snare", 80}, {"fx", 150}, {"synth", 110}, {"audio", 100}};
  for (auto& [k, hz] : all) if (r == k) return hz;
  return 0;
}
int priorityOf(const std::string& r) {
  static const std::pair<const char*, int> all[] = {{"vocal", 10}, {"lead", 9}, {"kick", 9}, {"drums", 8}, {"bass", 8}, {"sub", 8}, {"snare", 7}, {"pluck", 6}, {"keys", 5},
                                                    {"hats", 5}, {"chords", 4}, {"perc", 4}, {"other", 4}, {"pad", 3}, {"fx", 2}};
  for (auto& [k, p] : all) if (r == k) return p;
  return 5;
}
bool isLow(const std::string& r) { return r == "kick" || r == "sub" || r == "bass" || r == "drums"; }

bool livesLow(const std::string& r, const std::string& name) { return isLow(r) || rx(lowerText(name), "\\btoms?\\b|taiko|timpani|impact|boom|sub ?drop|downer|\\b808|rumble"); }

bool fxOn(const Value& f) { return f.get("on").isNull() || fm::scene::truthy(f.get("on")); }
namespace {
Value chain(const Edit& e, int t) { return t < 0 ? e.top("mfx") : e.tracks[(size_t)t].get("fx"); }
}  // namespace
Value fxOf(const Edit& e, int t, const std::string& fx) {
  for (auto& f : listOf(chain(e, t))) if (textOf(f.get("id")) == fx) return f;
  return Value();
}
double fxNum(const Edit& e, int t, const std::string& fx, const char* key, double def) { return numOf(fxOf(e, t, fx).get("p").get(key), def); }

std::string marked(const Edit& e, int t, const char* type, const char* mark) {
  for (auto& f : listOf(chain(e, t))) if (textOf(f.get("type")) == type && textOf(f.get("ax")) == mark) return textOf(f.get("id"));
  return "";
}
std::string ownFx(Edit& e, int t, const char* type, const char* mark, int at) {
  std::string id = marked(e, t, type, mark);
  if (!id.empty()) return id;
  id = e.addFx(t, type, "", {});
  e.editFx(t, id, [&](Value& f) { f = fm::objWith(f, fm::key("ax"), vStr(mark)); });
  if (at >= 0) {
    std::vector<Value> fx = listOf(chain(e, t));
    at = std::min(at, (int)fx.size() - 1);
    std::rotate(fx.begin() + at, fx.end() - 1, fx.end());
    if (t < 0) e.setTop("mfx", fm::makeArr(std::move(fx)));
    else e.set(t, "fx", fm::makeArr(std::move(fx)));
  }
  return id;
}

double gainOf(const Edit& e, int t) { return numOf(e.tracks[(size_t)t].get("trim")); }
double addGain(Edit& e, int t, double db) {
  const double was = gainOf(e, t), now = std::round(std::clamp(was + db, -24., 24.) * 10) / 10;
  if (now != was) e.set(t, "trim", vNum(now));
  return now - was;
}
double faderDb(const Edit& e, int t) { return 20 * std::log10(std::max(1e-6, numOf(e.tracks[(size_t)t].get("vol"), 1))); }
double addFader(Edit& e, int t, double db) {
  const double was = std::max(1e-6, numOf(e.tracks[(size_t)t].get("vol"), 1));
  const double now = std::round(std::min(std::max(was, 1.25), was * std::pow(10, db / 20)) * 1e4) / 1e4;
  e.set(t, "vol", vNum(now));
  return 20 * std::log10(std::max(1e-6, now) / was);
}

int eqAt(const Edit& e, int t) {
  int i = 0;
  for (auto& f : listOf(chain(e, t))) {
    const dev::DeviceDef* d = dev::Catalog::get().fx(textOf(f.get("type")));
    if (!d || !d->midi) break;
    ++i;
  }
  return i;
}
bool lowCut(Edit& e, int t, double hz, int slope) {
  const std::string had = marked(e, t, "eq", "eq");
  const Value b = fxOf(e, t, had).get("p").get("bands").at(0);
  if (!had.empty() && fm::scene::truthy(b.get("on")) && numOf(b.get("f")) >= hz) return false;
  e.setBand(t, ownFx(e, t, "eq", "eq", eqAt(e, t)), 0, {{"t", vStr("highpass")}, {"f", vNum(std::round(hz))}, {"on", vBool(true)}, {"sl", vNum(slope)}});
  return true;
}
double bell(Edit& e, int t, double hz, double db, double q) {
  const std::string id = ownFx(e, t, "eq", "eq", eqAt(e, t));
  const Value B = fxOf(e, t, id).get("p").get("bands");
  auto g = [&](int i) { return numOf(B.at((size_t)i).get("g")); };
  auto isNear = [&](int i) { return g(i) != 0 && std::fabs(std::log2(std::max(1., numOf(B.at((size_t)i).get("f"), 1000)) / hz)) < .34; };
  int at = -1;
  for (int i = 2; i <= 4 && at < 0; ++i) if (isNear(i)) at = i;  // one that is there already moves
  if (at >= 0 && db < 0 && g(at) < 0) db = std::min(db, g(at));
  for (int i = 2; i <= 4 && at < 0; ++i) if (g(i) == 0) at = i;
  if (at < 0) for (int i = at = 2; i <= 4; ++i) if (std::fabs(g(i)) < std::fabs(g(at))) at = i;
  db = std::round(std::clamp(db, -9., 6.) * 10) / 10;
  e.setBand(t, id, at, {{"t", vStr("peaking")}, {"f", vNum(std::round(hz))}, {"g", vNum(db)}, {"q", vNum(q)}, {"on", vBool(true)}});
  return db;
}

namespace {
bool roomAt(const Edit& e, int t, double a, double b) {
  for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (numOf(c.get("start")) < b - 1e-6 && numOf(c.get("start")) + numOf(c.get("len")) > a + 1e-6) return false;
  return true;
}
}  // namespace
void fxHit(Edit& e, const char* kind, double start, double len, const std::string& idHint) {
  static const std::map<std::string, int> keys = {{"riser", 60}, {"downer", 62}, {"impact", 64}, {"zap", 65}, {"reverse", 67}, {"sweep", 69}, {"boom", 71}};
  int t = -1, n = 0;
  for (int i = 0; i < (int)e.tracks.size() && t < 0; ++i)
    if (textOf(e.tracks[(size_t)i].get("inst").get("preset")) == "sfx") { ++n; if (roomAt(e, i, start, start + len)) t = i; }
  if (t < 0) {
    t = e.addInstrument("sfx", n ? "FX " + std::to_string(n + 1) : "FX", idHint + "fx" + std::to_string(n));
    if (t < 0) return;
    e.set(t, "inst", fm::objWith(e.tracks[(size_t)t].get("inst"), fm::key("kind"), vStr("multi")));  // one key per effect
    e.set(t, "vol", vNum(.62));
  }
  e.addClip(t, start, len, kind, {{0, len, keys.at(kind), .85}});
}

}  // namespace fn::ai
