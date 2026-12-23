// Fortuan Native: Cortex's Train page in the app (ai/train.h does the work, devices/train_box.h shows it): where recordings come
// from, when training has to wait, and how a finished model gets onto a track and into the song.
#include "ai/ai.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "files/files.h"
#include "files/voice_in.h"
#include "song/song.h"

namespace fn {

namespace {
fm::Value modelValue(const ai::OwnModel& m) {  // as every version of the app kept it
  fm::ObjBuilder o;
  o.set(fm::key("name"), fm::Value::str(m.name));
  o.set(fm::key("g"), fm::Value::str("Mine"));
  o.set(fm::key("b64"), fm::Value::str(m.b64));
  if (!m.p64.empty()) o.set(fm::key("p64"), fm::Value::str(m.p64));
  return o.build();
}
std::string str(const fm::Value& v) { return std::string(v.str()); }
}  // namespace

void AppCore::trainHold() {
  if (!fAi) return;
  const files::VoiceIn* v = fFiles2 ? fFiles2->voice() : nullptr;
  const bool song = fArr->playing() || fArr->recording(), mic = v && (v->sings() || v->cortexHears());
  fAi->trainer.hold(song || mic, !song);
}

void AppCore::wireTraining() {
  ai::CortexTrainer& T = fAi->trainer;
  T.changed = [this] { fDevices->trainChanged(); };
  fDevices->train = [this] { return &fAi->trainer.live(); };
  fDevices->trainAsk = [this](const std::string& track, dev::TrainAsk what, const std::string& text) {
    ai::CortexTrainer& T = fAi->trainer;
    if (what == dev::TrainAsk::AddFiles) {
      fUi.host().openFileDialog([this](std::vector<std::string> p) { for (auto& f : p) fAi->trainer.add(f); });
    } else if (what == dev::TrainAsk::AddSong) {
      const std::string path = fArr->song() ? fArr->song()->wavPath(text) : "";
      std::string name;
      for (auto& [id, n] : fDevices->samples()) if (id == text) name = n;
      if (path.empty()) fUi.notify("This recording is not in the song any more.", 2);
      else T.add(path, name);
    } else {
      if (what == dev::TrainAsk::Start || what == dev::TrainAsk::Hear) fTrainSong = fArr->song();
      T.ask(what, text, track);
    }
  };
  T.made = [this](const std::string& track, const ai::OwnModel& m, bool final) {
    song::Song* s = fArr->song();
    const int t = s && s == fTrainSong ? s->trackIndex(track) : -1;
    if (t < 0 || t >= (int)s->tracks.size() || str(s->value().get("tracks").at((size_t)t).get("inst").get("preset")) != "cortex") {
      if (final) fUi.notify("Cortex: " + m.name + " is ready. Its track is not open, so pick it in the list of Model A.", 1);
      return;
    }
    fDevices->flush();
    if (s->setCortexModel(t, "ma", m.id, modelValue(m), final ? "Train a Cortex model" : "Listen to the training")) fArr->edited(true);
    fDevices->modelsChanged();
    if (final) fUi.notify("Cortex: " + m.name + " is ready and plays on " + s->tracks[(size_t)t].name + ".", 1);
  };
  fDevices->models = [this] {  // the song's own ones, then the others made on this computer
    std::vector<std::pair<std::string, std::string>> o;
    if (song::Song* s = fArr->song())
      if (const fm::Value M = s->value().get("crxModels"); M.isObj())
        for (uint32_t i = 0; i < M.obj()->size(); ++i)
          if (const std::string& id = fm::keyText(M.obj()->keyAt(i)); ai::CortexTrainer::ownId(id)) o.push_back({id, str(M.obj()->valAt(i).get("name"))});
    const size_t own = o.size();
    for (auto& m : fAi->trainer.library()) {
      bool there = false;
      for (size_t i = 0; i < own; ++i) there = there || o[i].first == m.first;
      if (!there) o.push_back(m);
    }
    return o;
  };
  dev::setPicModel([this](const std::string& id) {
    for (auto& [k, name] : fDevices->models()) if (k == id) return name;
    return std::string();
  });
  fDevices->useModel = [this](const std::string& track, const std::string& key, const std::string& id) {
    song::Song* s = fArr->song();
    const int t = s ? s->trackIndex(track) : -1;
    if (t < 0) return;
    fm::Value v;
    if (!s->value().get("crxModels").get(id).isObj()) {  // from this computer into the song, so it opens anywhere with it
      ai::OwnModel m;
      if (!fAi->trainer.fromLibrary(id, m)) { fUi.notify("Cortex: this model's file is gone.", 3); return; }
      v = modelValue(m);
    }
    if (s->setCortexModel(t, key, id, std::move(v), "Choose a Cortex model")) fArr->edited(true);
  };
  song::setCortexFiles([this](const std::string& id, const fm::Value& own) -> std::string {
    ai::OwnModel m;
    if (own.isObj()) m = {id, "", str(own.get("b64")), str(own.get("p64"))};
    if (!m.b64.empty() || fAi->trainer.fromLibrary(id, m)) return fAi->trainer.fileOf(m);
    if (!ai::CortexStore::offers(id)) return "";
    if (fAi->cortex.installed(id)) return fAi->cortex.decoderPath(id);
    fAi->needCortex(id);
    return "";
  });
  fAi->modelsChanged = [this] { if (fArr->song()) fArr->soundChanged(true); };
}

}  // namespace fn
