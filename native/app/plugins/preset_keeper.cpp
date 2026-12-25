// Fortuan Native: keeps the plug-ins' presets up to date (preset_keeper.h).
#include "plugins/preset_keeper.h"

#include <algorithm>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/plug_presets.h"
#include "frame/panels.h"
#include "frame/settings_look.h"
#include "mixer/mixer_look.h"
#include "plugins/pic_keeper.h"
#include "yoga/Yoga.h"

namespace fn::plug {
using namespace ui;
namespace {
PresetKeeper* gKeeper = nullptr;
constexpr double kShowEvery = 8;  // while plug-ins are read the open Browser gets the new ones this often
}  // namespace
PresetKeeper* PresetKeeper::current() { return gKeeper; }

PresetKeeper::PresetKeeper(PluginHost& h, const std::string& dir, PresetWork::Reader reader, std::function<void()> wakeApp)
    : fH(h), fWork(dir, std::move(reader), std::move(wakeApp)) {
  gKeeper = this;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(0).height(0);
  fH.watch(this, [this] { if (!fH.scanning()) again(); });
}

PresetKeeper::~PresetKeeper() {
  if (gKeeper == this) gKeeper = nullptr;
  *fStop = true;
  if (PluginHost::current() == &fH) fH.unwatch(this);
  dev::clearPlugPresets();
}

void PresetKeeper::again() { fList = true; wakeAt(now()); }
void PresetKeeper::afresh() { fAfresh = fList = true; fOf = 0; fStopped = false; wakeAt(now()); }

void PresetKeeper::set(bool on, bool tidy) {
  const bool other = tidy != fTidy;
  fTidy = tidy;
  dev::tidyPresets(tidy);
  if (on != fOn) {
    fOn = on;
    if (on) { fOf = 0; fStopped = false; again(); }
    else {
      *fStop = true;
      fQueue.clear();
      fHas.clear();
      fWith = 0;
      dev::clearPlugPresets();
      moved(true);
    }
  } else if (on && other) fWork.show(tidy);
  if (onProgress) onProgress();
}

void PresetKeeper::stop() {
  fStopped = true;
  *fStop = true;
  fQueue.clear();
  if (onProgress) onProgress();
}

// every plug-in the Browser offers
void PresetKeeper::list() {
  const uint64_t v = dev::Catalog::pluginsVersion();
  if (v == fOf) return;
  fOf = v;
  *fStop = true;  // what is read now is asked for once more by the new list
  fQueue.clear();
  fNames.clear();
  const ScanList& L = fH.list();
  std::vector<PresetWant> all;
  for (bool inst : {true, false})
    for (auto& g : dev::Catalog::get().groups(inst))
      for (const dev::DeviceDef* d : g.items) {
        if (!d->plug() || fNames.count(d->type)) continue;
        const Found* f = fH.find(d->path, d->uid);
        PresetWant w;
        w.type = d->type; w.path = d->path; w.uid = d->uid; w.name = d->name; w.inst = inst;
        w.vendor = f ? f->vendor : "";
        auto s = L.files.find(d->path);
        w.stamp = s != L.files.end() ? s->second : "v" + (f ? f->version : "");
        w.leaveOut = PicKeeper::leftOut(d->path);
        fNames[w.type] = w.name;
        all.push_back(std::move(w));
      }
  for (auto it = fHas.begin(); it != fHas.end();) {
    if (fNames.count(it->first)) { ++it; continue; }
    dev::setPlugPresets(it->first, {});
    fWith -= it->second;
    it = fHas.erase(it);
  }
  fAll = fRead = 0;
  fWork.look(std::move(all), fTidy, std::exchange(fAfresh, false));
}

void PresetKeeper::moved(bool at_once) {
  if (at_once) { fMoved = false; fMovedAt = now(); if (onMoved) onMoved(); return; }
  if (fMoved) return;
  fMoved = true;
  wakeAt(now());
}

void PresetKeeper::wake(double t) {
  double again = -1;
  auto at = [&](double x) { again = again < 0 ? x : std::min(again, x); };
  if (fMoved) {
    if (fMovedAt < 0 || t >= fMovedAt + kShowEvery - 1e-6 || !reading()) { fMoved = false; fMovedAt = t; if (onMoved) onMoved(); }
    else at(fMovedAt + kShowEvery);
  }
  if (fOn && fList && !fH.safeMode() && !fH.list().plugins.empty()) {
    if (fListAt < 0) fListAt = t + 2.5;  // the start comes first
    if (t < fListAt - 1e-6) at(fListAt);
    else { fList = false; fListAt = 0; list(); }
  }
  if (fOn && !fStopped && !fQueue.empty() && !fBusy) {
    if (playing && playing()) at(t + 3);
    else {
      const std::string type = fQueue.front();
      fQueue.pop_front();
      fBusy = true;
      fName = fNames[type];
      fStop = std::make_shared<std::atomic<bool>>(false);
      fWork.read(type, fStop);
      if (onProgress) onProgress();
    }
  }
  if (again >= 0) wakeAt(again);
}

void PresetKeeper::pump() {
  auto got = fWork.take();
  if (got.empty()) return;
  bool news = false;
  for (auto& g : got) {
    if (g.ended) { fBusy = false; if (!*fStop) ++fRead; }
    if (!fOn || !fNames.count(g.type)) continue;
    if (g.unread && !g.ended && !fStopped && std::find(fQueue.begin(), fQueue.end(), g.type) == fQueue.end()) { fQueue.push_back(g.type); ++fAll; }
    bool& has = fHas[g.type];
    if (!has && g.presets.empty()) continue;
    fWith += (int)!g.presets.empty() - (int)has;
    has = !g.presets.empty();
    dev::setPlugPresets(g.type, std::move(g.presets));
    news = true;
  }
  if (fQueue.empty() && !fBusy) { fAll = fRead = 0; fName.clear(); }
  if (news) moved(false);
  if (fMoved || !fQueue.empty()) wakeAt(now());
  if (onProgress) onProgress();
}

// ================================================================================================= the card in Settings
namespace {
std::string number(size_t n) {  // 12,345
  std::string s = std::to_string(n);
  for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
  return s;
}

class PresetsCard : public frame::Card {
 public:
  PresetsCard() {
    padding(9, 10).gap(7);
    lookHead(this, "Presets in the browser");
    View* r = add<View>();
    r->row().alignItems(1).gap(8);
    fText = r->add<Label>("", 1, Label::Mut);
    fText->lines(3);
    fText->grow(1).shrink(1);
    fGo = r->add<Button>("Read again", [] {
      if (auto* k = PresetKeeper::current()) { if (k->reading()) k->stop(); else k->afresh(); }
    });
    if (auto* k = PresetKeeper::current()) k->onProgress = [this] { sync(); };
    sync();
  }
  ~PresetsCard() override { if (auto* k = PresetKeeper::current()) k->onProgress = nullptr; }
  std::string describe() const override { return "Plug-in presets"; }

 private:
  void sync() {
    auto* k = PresetKeeper::current();
    if (!k) return;
    const size_t n = dev::plugPresetCount();
    const int w = k->with(), none = k->plugins() - w;
    std::string t = n ? number(n) + (n == 1 ? " preset of " : " presets of ") + std::to_string(w) + (w == 1 ? " plug-in. " : " plug-ins. ") : "";
    if (k->reading()) t += "Reading " + std::to_string(std::min(k->read() + 1, k->toRead())) + " of " + std::to_string(k->toRead()) + "  \xC2\xB7  " + k->readingName();
    else if (none == 1) t += std::string(n ? "The other plug-in" : "The plug-in") + " keeps its presets to itself: pick those in its own window";
    else if (none) t += std::string(n ? "The other " : "The ") + std::to_string(none) + " plug-ins keep their presets to themselves: pick those in the plug-in's own window";
    fText->setText(t);
    fGo->setText(k->reading() ? "Stop" : "Read again");
    fGo->tip = k->reading() ? "The rest is read after the next start" : "Lists the preset files and opens each plug-in once more, out of sight and in a process of its own. It waits while a song plays";
  }
  Label* fText;
  Button* fGo;
};
}  // namespace
void addPresetsCard(View* to) { if (PresetKeeper::current()) to->add<PresetsCard>(); }

}  // namespace fn::plug
