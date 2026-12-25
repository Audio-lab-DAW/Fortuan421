// Fortuan Native: hearing a preset from the Browser (see preset_listen.h).
#include "rest/preset_listen.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

#include "core/app_core.h"
#include "devices/plug_presets.h"
#include "edits.h"
#include "files/audio.h"
#include "json.h"
#include "plugins/plugins.h"
#include "rest/analysis.h"
#include "song/song.h"

namespace fn::rest {
using fm::Value;

namespace {
int gAsked = 0;  // only the last one asked for sounds
float gPeak = -1;

struct Phrase { std::vector<song::Song::ENote> notes; double beats; double tail; };

song::Song::ENote note(double s, double l, int p, double v = 0.8) {
  song::Song::ENote n;
  n.s = s; n.l = l; n.p = p; n.v = v;
  return n;
}

// a few hits of a drum, a line for a bass, a chord and a run for the rest
Phrase phraseFor(const dev::DeviceDef& d, const std::string& kind) {
  const std::string& t = d.type;
  auto is = [&](std::initializer_list<const char*> l) { return std::any_of(l.begin(), l.end(), [&](const char* k) { return t == k; }); };
  if (is({"drums", "vxkit"}) || kind == "Drums") {
    Phrase f{{}, 4, 0.8};
    for (int b = 0; b < 4; ++b) {
      f.notes.push_back(note(b, 0.25, 36, 0.95));
      f.notes.push_back(note(b + 0.5, 0.25, 42, 0.6));
      if (b % 2) f.notes.push_back(note(b, 0.25, 38, 0.85));
    }
    f.notes.push_back(note(3.5, 0.5, 46, 0.7));
    return f;
  }
  if (d.group.find("rum") != std::string::npos || is({"kick", "zsnare", "zclap", "zhat", "ztom", "perc"}))
    return {{note(0, 0.5, 60, 0.95), note(1, 0.5, 60, 0.8), note(1.5, 0.25, 60, 0.6), note(2, 0.75, 60, 0.95)}, 3, 1.0};
  if (d.group.find("ass") != std::string::npos || is({"acid", "psyb"}) || kind == "Bass")
    return {{note(0, 0.75, 33, 0.95), note(1, 0.4, 33), note(1.5, 0.4, 36), note(2, 0.4, 40), note(2.5, 1.2, 33, 0.95)}, 4, 0.6};
  return {{note(0, 0.45, 57), note(0.5, 0.45, 60), note(1, 0.45, 64), note(1.5, 0.45, 69, 0.9), note(2, 2, 57), note(2, 2, 60), note(2, 2, 64)}, 4, 1.4};
}

// tries: a plug-in may still load its sounds; a silent one is asked again
void render(AppCore& app, const song::Engine::BounceJob& j, int me, const std::string& plugin, int tries) {
  AppCore* ap = &app;
  app.arrangement()->engine().bounce(j, renderDir(), [ap, me, j, plugin, tries](bool ok, std::string) {
    const std::string& out = j.out;
    files::Pcm a;
    std::string err;
    const bool read = ok && me == gAsked && files::readAudio(out, a, err);
    std::error_code ec;
    std::filesystem::remove(out, ec);
    if (!read || a.L.empty()) return;
    float top = 0;
    for (auto* ch : {&a.L, &a.R}) for (float v : *ch) top = std::max(top, std::fabs(v));
    gPeak = top;
    if (top < 1e-4f && tries > 1) { render(*ap, j, me, plugin, tries - 1); return; }
    if (top < 1e-4f && !plugin.empty()) { ap->ui().notify("Nothing to hear yet. " + plugin + " may still load its sounds: click once more, or double-click to put it on a track", 0); return; }
    ap->arrangement()->engine().preview(a.L, a.R, a.sr, top > 0.9f ? 0.8f * 0.9f / top : 0.8f);  // never louder than full scale
  });
}
}  // namespace

float presetPeak() { return gPeak; }

void hushPreset(AppCore& app) {
  ++gAsked;
  if (app.arrangement()) app.arrangement()->engine().previewStop();
}

void hearPreset(AppCore& app, const dev::DeviceDef& d, const Value& made) {
  Value inst = made;
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S || (d.plug() && !inst.get("vst3").get("prs").isStr())) return;  // a plug-in by itself is not loaded for a click
  if (!inst.isObj()) { app.ui().notify("This preset brings its own sample. Double-click to put it on a track and play it there", 0); return; }
  if (A->playing()) return;  // the info line says how to try it on the track
  hushPreset(app);
  if (d.plug())  // always the same instance, so the next preset of this plug-in is quick; the engine lets it go with the next change of the song
    inst = fm::objWith(inst, fm::key("vst3"), fm::objWith(inst.get("vst3"), fm::key("key"), Value::str(plug::PluginHost::kListenKey)));
  std::string kind;  // a plug-in's preset: a bass gets a bass line
  if (d.plug()) for (auto& p : dev::plugPresets(d.type)) if (p.id == inst.get("vst3").get("prs").str()) kind = p.folder;
  const Phrase f = phraseFor(d, kind);
  fm::ObjBuilder c, t;
  c.set(fm::key("id"), Value::str("listen"));
  c.set(fm::key("name"), Value::str("Listen"));
  c.set(fm::key("start"), Value::num(0));
  c.set(fm::key("len"), Value::num(f.beats));
  c.set(fm::key("off"), Value::num(0));
  c.set(fm::key("notes"), song::Song::notesValue(f.notes));
  t.set(fm::key("id"), Value::str("listen"));
  t.set(fm::key("kind"), Value::str("inst"));
  t.set(fm::key("name"), Value::str("Listen"));
  t.set(fm::key("vol"), Value::num(0.8));
  t.set(fm::key("pan"), Value::num(0));
  t.set(fm::key("mute"), Value::boolean(false));
  t.set(fm::key("solo"), Value::boolean(false));
  t.set(fm::key("fx"), fm::makeArr({}));
  t.set(fm::key("inst"), inst);
  t.set(fm::key("clips"), fm::makeArr({c.build()}));
  Value s = fm::objWith(S->value(), fm::key("tracks"), fm::makeArr({t.build()}));
  s = fm::objWith(s, fm::key("mfx"), fm::makeArr({}));
  s = fm::objWith(s, fm::key("master"), Value::num(1));
  song::Engine::BounceJob j;
  j.scene = S->sceneJsonOf(s, 48000, S->audioDir());
  j.autoList = "[]";  // none of the song's lanes and modulators
  j.out = renderDir() + "/listen-" + fm::edits::newId() + ".wav";
  j.to = f.beats;
  j.tail = f.tail;
  j.background = true;
  render(app, j, gAsked, d.plug() ? d.name : "", d.plug() ? 4 : 1);
}

}  // namespace fn::rest
