// Fortuan Native: keeps the plug-ins' pictures up to date (pic_keeper.h).
#include "plugins/pic_keeper.h"

#include <algorithm>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/plug_marks.h"
#include "frame/panels.h"
#include "frame/settings_look.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

namespace fn::plug {
using namespace ui;
namespace {
PicKeeper* gKeeper = nullptr;
constexpr int kShotSeconds = 25;
}  // namespace
PicKeeper* PicKeeper::current() { return gKeeper; }

PicKeeper::PicKeeper(PluginHost& h, const std::string& dir, std::function<void()> wakeApp, LogoNet::MakeHttp http)
    : fH(h), fDir(dir), fTaker(h.engine().windowPicture()), fLogos(dir, wakeApp, std::move(http)), fWork(dir, wakeApp) {
  gKeeper = this;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(0).height(0);
  fH.watch(this, [this] { if (!fH.scanning()) { fList = true; wakeAt(now()); } });
  fH.onWindow = [this](const std::string& key) { fOpen[key] = -1; wakeAt(now()); };
  dev::askLargePlugPic = [this](const std::string& type) { fWork.large(type); };
}

PicKeeper::~PicKeeper() {
  if (gKeeper == this) gKeeper = nullptr;
  if (fStop) *fStop = true;
  if (PluginHost::current() == &fH) { fH.unwatch(this); fH.onWindow = nullptr; }
  dev::askLargePlugPic = nullptr;
}

void PicKeeper::wake(double t) {
  double again = -1;
  auto at = [&](double x) { again = again < 0 ? x : std::min(again, x); };
  if (fList && !fH.list().plugins.empty()) {
    if (fListAt < 0) fListAt = t + 1.5;  // the start comes first
    if (t < fListAt - 1e-6) at(fListAt);
    else { fList = false; fListAt = 0; list(); }
  }
  const bool plays = playing && playing();
  for (auto it = fOpen.begin(); it != fOpen.end();) {
    if (it->second < 0) it->second = t + 2;  // most plug-ins draw a moment after they open
    if (t < it->second - 1e-6) { at(it->second); ++it; continue; }
    if (plays) { it->second = t + 5; at(it->second); ++it; continue; }
    const std::string key = it->first, type = typeOf ? typeOf(key) : "";
    it = fOpen.erase(it);
    if (type.empty() || !fWant.count(type)) continue;
    const Has& h = fHas[type];
    // three pictures of a version at most, each in place of the last: the first ones may show a welcome or a sign-in page, above
    // all the one that "Take the missing pictures" took. An empty one does not count, but ends after three
    if (!h.wantsShot || h.shots >= 3 || ++fTries[type] > 3) continue;
    const std::string file = fDir + "/window-" + type.substr(type.find('~') + 1) + ".raw";
    frame::Json a = frame::Json::object();
    a.set("file", frame::Json(file));
    fH.editor(key, "snap", a, [this, key, type, file](const frame::Json& r) {
      if (gKeeper != this) return;
      if (auto* c = r.find("covered"); c && c->boolean()) {  // a menu or another window lies over it: later, and it does not count
        --fTries[type];
        fOpen[key] = now() + 5;
        wakeAt(fOpen[key]);
        return;
      }
      if (r.getNum("ms") > 120) fTries[type] = 3;  // slow to draw: not once more
      if (auto* ok = r.find("ok"); ok && ok->boolean()) fWork.shot(type, file);
    });
  }
  if (!fQueue.empty() && !fBusy) {
    if (plays) at(t + 3); else next();
  }
  if (again >= 0) wakeAt(again);
}

void PicKeeper::list() {
  const ScanList& L = fH.list();
  std::map<std::string, int> per;
  for (auto& p : L.plugins) ++per[p.path];
  std::vector<PicWant> v;
  fWant.clear();
  for (auto& p : L.plugins) {
    PicWant w;
    w.type = dev::plugType(p.path, p.uid);
    if (fWant.count(w.type)) continue;
    w.path = p.path; w.uid = p.uid; w.name = p.name; w.vendor = p.vendor;
    auto f = L.files.find(p.path);
    w.stamp = f != L.files.end() ? f->second : "v" + p.version;
    w.alone = per[p.path] == 1;
    fWant[w.type] = w;
    v.push_back(std::move(w));
  }
  fWork.look(std::move(v));
  // the makers of what is installed: their logos, kept ones always, new ones from their sites when the user allows it
  std::vector<LogoWant> makers;
  std::set<std::string> had;
  for (auto& p : L.plugins) {
    const dev::PlugMaker m = dev::plugMakerOf(p.vendor, p.name);
    if (!m.key.empty() && had.insert(m.key).second) makers.push_back({m.key, m.site});
  }
  fLogos.look(std::move(makers), online && online() && !fH.safeMode(), dev::plugCatalogueNumber());
}

void PicKeeper::pump() {
  bool logos = false;
  for (auto& g : fLogos.take()) { dev::setMakerLogo(g.key, std::move(g.logo)); logos = true; }
  if (const std::string list = fLogos.takeList(); !list.empty() && dev::setPlugCatalogue(list)) {  // a newer list: other kinds, more makers
    logos = true;
    fList = true;
    wakeAt(now());
  }
  auto got = fWork.take();
  if (got.empty()) {
    if (logos) { dev::plugPicsMoved(); if (onMoved) onMoved(); if (onProgress) onProgress(); }
    return;
  }
  bool ended = false;
  for (auto& g : got) {
    ended = ended || g.ended;
    fHas[g.type] = {g.pic.kind != dev::PlugPic::None, g.wantsShot, g.shots};
    dev::setPlugPic(g.type, std::move(g.pic));
  }
  dev::plugPicsMoved();
  if (onMoved) onMoved();
  if (ended && fBusy) {
    fBusy = false;
    fDone += !*fStop;  // (one that Stop ended is not one of a new round)
    if (fQueue.empty()) stopTaking(); else wakeAt(now());
  }
  if (onProgress) onProgress();
}

// Apple's AUNetSend and AUNetReceive look for other computers as soon as they are opened: macOS then asks whether Fortuan may
// use the local network (Ilja's Mac, 23 Dec 2026). They get a picture only when the user opens their window.
bool PicKeeper::leftOut(const std::string& path) {
  return path.compare(0, 3, "au:") == 0 && (path.find("6e736e646170706c") != std::string::npos || path.find("6e7263766170706c") != std::string::npos);
}

int PicKeeper::with() const { int n = 0; for (auto& [t, w] : fWant) { auto h = fHas.find(t); n += h != fHas.end() && h->second.pic; } return n; }
int PicKeeper::without() const {
  int n = 0;
  for (auto& [t, w] : fWant) { auto h = fHas.find(t); n += h != fHas.end() && h->second.wantsShot && !h->second.shots && !leftOut(w.path); }
  return n;
}

void PicKeeper::takeAll() {
  if (taking() || !fTaker || fH.safeMode()) return;
  for (auto& [t, w] : fWant) if (auto h = fHas.find(t); h != fHas.end() && h->second.wantsShot && !h->second.shots && !leftOut(w.path)) fQueue.push_back(t);
  std::sort(fQueue.begin(), fQueue.end(), [this](auto& a, auto& b) { return fWant[a].name < fWant[b].name; });
  fAll = (int)fQueue.size();
  fDone = 0;
  if (fAll) wakeAt(now());
  if (onProgress) onProgress();
}

void PicKeeper::stopTaking() {
  if (fStop) *fStop = true;
  fQueue.clear();
  fAll = fDone = 0;
  fName.clear();
  if (onProgress) onProgress();
}

void PicKeeper::next() {
  const std::string type = fQueue.front();
  fQueue.pop_front();
  const PicWant w = fWant[type];
  fBusy = true;
  fStop = std::make_shared<std::atomic<bool>>(false);
  fName = w.name;
  const std::string file = fDir + "/child-" + type.substr(type.find('~') + 1) + ".raw";
  fWork.picture(type, file, [take = fTaker, w, file, stop = fStop] {
    return take(w.path, w.uid, file, kShotSeconds, [stop] { return stop->load(); });
  }, fStop);
  if (onProgress) onProgress();
}

// ================================================================================================= the card in Settings
namespace {
class PicturesCard : public frame::Card {
 public:
  PicturesCard() {
    padding(9, 10).gap(7);
    lookHead(this, "Pictures in the browser", {}, true);
    View* r = add<View>();
    r->row().alignItems(1).gap(8);
    fText = r->add<Label>("", 1, Label::Mut);
    fText->lines(2);
    fText->grow(1).shrink(1);
    fGo = r->add<Button>("Take the missing pictures", [] {
      if (auto* k = PicKeeper::current()) { if (k->taking()) k->stopTaking(); else k->takeAll(); }
    });
    fGo->tip = "Opens each plug-in without a picture for a few seconds, out of sight and in a process of its own, and pictures its window. "
               "A plug-in may show a question of its own meanwhile. It waits while a song plays";
    fNet = add<Label>("", 1, Label::Mut);
    fNet->lines(2);
    if (auto* k = PicKeeper::current()) k->onProgress = [this] { sync(); };
    sync();
  }
  ~PicturesCard() override { if (auto* k = PicKeeper::current()) k->onProgress = nullptr; }
  std::string describe() const override { return "Plug-in pictures"; }

 private:
  void sync() {
    auto* k = PicKeeper::current();
    const int n = k ? k->with() : 0, miss = k ? k->without() : 0;
    std::string t;
    if (k && k->taking()) t = std::to_string(std::min(k->taken() + 1, k->toTake())) + " of " + std::to_string(k->toTake()) + "  \xC2\xB7  " + k->takingName();
    else {
      t = "Every plug-in shows a logo: its own, or the mark of what it does in its maker's colour. ";
      t += n == 1 ? "1 also has a picture of its window." : std::to_string(n) + " also have a picture of their window.";
      if (miss) t += " The others get one the first time you open their window";
    }
    fText->setText(t);
    fGo->setText(k && k->taking() ? "Stop" : "Take the missing pictures");
    fGo->setHidden(!k || !k->canTakeAll());
    fGo->setEnabled(k && (k->taking() || miss));
    const int logos = k ? k->makerLogos() : 0;
    const bool on = k && k->online && k->online();
    fNet->setText(std::string(on ? "Makers' logos are looked for on their web sites" : "Makers' logos from their web sites: switched off (\"Look online for makers' logos\" below)") +
                  (logos ? "  \xC2\xB7  " + std::to_string(logos) + (logos == 1 ? " logo kept" : " logos kept") : ""));
  }
  Label* fText;
  Label* fNet = nullptr;
  Button* fGo;
};
}  // namespace
void addPicturesCard(View* to) { if (PicKeeper::current()) to->add<PicturesCard>(); }

}  // namespace fn::plug
