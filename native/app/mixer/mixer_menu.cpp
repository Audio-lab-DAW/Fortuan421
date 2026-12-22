// Fortuan Native: the Mixer's ⚙ menu. One small window of pictures instead of a list of words (Ilja, 22 Dec 2026): on the
// left a channel whose parts are clicked on and off, on the right the level speed, the strip width, the pictures and the
// fader designs, below them the Mixer's tools. It stays open while things are switched, so each change shows in the Mixer.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>

#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"

namespace fn::ui {
namespace {

bool MixerOpts::* flagOf(const std::string& id) {
  static const std::map<std::string, bool MixerOpts::*> m = {
      {"mixer.showFx", &MixerOpts::fx}, {"mixer.showSends", &MixerOpts::sends}, {"mixer.showOut", &MixerOpts::out},
      {"mixer.cables", &MixerOpts::cables}, {"mixer.showPeak", &MixerOpts::peak}, {"mixer.showValue", &MixerOpts::value},
      {"mixer.showPan", &MixerOpts::pan}, {"mixer.showButtons", &MixerOpts::buttons}, {"mixer.showScale", &MixerOpts::scale},
      {"mixer.channelNumber", &MixerOpts::number}, {"mixer.showReduction", &MixerOpts::reduction}, {"mixer.levelWells", &MixerOpts::meters},
      {"mixer.compact", &MixerOpts::compact}, {"mixer.peakHold", &MixerOpts::peakHold}};
  auto it = m.find(id);
  return it == m.end() ? nullptr : it->second;
}

const char* const kFall[] = {"fast", "normal", "slow"};

class MixerMenu : public View {
 public:
  explicit MixerMenu(MixerPanel* p) : fP(p) {
    padding(12).gap(10);
    outset = 8;
    movable = false;
    fB.get = [this](const std::string& id) { return get(id); };
    fB.set = [this](const std::string& id, const std::string& v) { set(id, v); };

    View* top = add<View>();
    top->row().alignItems(1).gap(8);
    top->add<Label>("Mixer", 3, Label::Ink, 600);
    top->add<Label>("Click a part of the channel to show or hide it", 1, Label::Mut)->oneLine();
    top->add<View>()->grow();
    if (fP->runCmd) top->add<Button>("All Mixer settings…", [this] { leave([p = fP] { p->runCmd("mixer.customise"); }); });

    View* body = add<View>();
    body->row().gap(16);
    View* left = body->add<View>();
    left->gap(10);
    left->add<ChannelMap>(fB, false, 236.f);
    if (fP->toggleCheck && fP->checkOn) {
      View* s = section(left, "Listen");
      View* r = tileRow(s);
      for (auto [part, look, name, tip] : std::vector<std::tuple<MixerStrip::Part, const char*, const char*, const char*>>{
               {MixerStrip::Mono, "tool.mono", "Mono", "Hear in mono. Only what you hear changes, never the export"},
               {MixerStrip::Dim, "tool.dim", "Dim", "Dim the speakers. Only what you hear changes, never the export"},
               {MixerStrip::Swap, "tool.swap", "Swap L/R", "Swap left and right. Only what you hear changes, never the export"}}) {
        LookTile* q = r->add<LookTile>(look, name, 75.f);
        q->lamp = true;
        q->tip = tip;
        q->on = [p = fP, q2 = part] { return p->checkOn(q2); };
        q->click = [this, q2 = part] { fP->toggleCheck(q2); fP->valuesChanged(); invalidate(); };
      }
    }

    View* right = body->add<View>();
    right->width(500).gap(10);
    // how the levels move
    View* s = section(right, "Level speed", [this] { return speedName(get("mixer.meterBallistics")); });
    View* line = s->add<View>();
    line->row().alignItems(1).gap(14);
    View* tiles = line->add<View>();
    addLevelTiles(tiles, fB, 60);
    View* rate = line->add<View>();
    rate->grow().gap(5);
    View* rl = rate->add<View>();
    rl->row();
    rl->add<Label>("Updates", 1, Label::Lab)->grow();
    fRate = rl->add<Label>("", 1, Label::Unit);
    fRate->oneLine();
    fSlide = rate->add<Slider>(140.f);
    fSlide->defaultValue = 0.4f;
    fSlide->tip = "How often the levels and pictures move. More is smoother, less is lighter on the computer";
    fSlide->onChange = [this](float v) { set("performance.meterRate", std::to_string(10 + 5 * (int)std::lround(v * 10))); };

    s = section(right, "Strip width", [this] { return fP->opts.compact ? std::string("Compact") : get("mixer.stripPx") + " px"; });
    View* r = tileRow(s);
    for (auto [v, name] : std::vector<std::pair<const char*, const char*>>{{"64", "Narrow"}, {"84", "Normal"}, {"120", "Wide"}})
      addChoice(r, fB, "mixer.stripPx", v, std::string("width.") + v, name, "How wide each channel is", 60);
    r->add<View>()->width(4);
    addSwitch(r, fB, "mixer.compact", "width.compact", "Compact", "Narrow strips, all the same width", 60);
    LookTile* even = r->add<LookTile>("width.reset", "Reset widths", 72.f);
    even->tip = "Channels you made wider or narrower by hand follow the Mixer again";
    even->click = [this] { fP->resetWidths(); };

    fPicBox = right->add<View>();
    fPicBox->gap(5);
    View* ph = fPicBox->add<View>();
    ph->row().alignItems(1).gap(5);
    View* pt = ph->add<View>();
    pt->grow();
    lookHead(pt, "Picture", [this] { return pictureName(get("pic")); });
    for (int k : {0, 1}) {
      fWho[k] = ph->add<Button>(k ? "On the Master" : "On the channels", [this, k] { fMaster = k; sync(); });
      fWho[k]->glows = false;
    }
    fMore = ph->add<Button>("Colours and look  ▾", [this] { more(); });
    fMore->tip = "Colours of the picture, its lines and grids, and channels with a picture of their own";
    addPictureTiles(fPicBox, fB, "pic", 51);

    s = section(right, "Fader design", [this] { return std::string(faderLook(fP->opts.fader).name); });
    addFaderTiles(s, fB, 41);

    // tools
    View* foot = add<View>();
    foot->row().gap(16);
    View* ab = section(foot, "Two mixes to compare");
    r = tileRow(ab);
    for (int k : {0, 1}) {
      LookTile* q = r->add<LookTile>(k ? "tool.b" : "tool.a", k ? "Mix B" : "Mix A", 52.f);
      q->tip = "Two mixes of the same song: volume, pan, mute and solo";
      q->on = [p = fP, k] { return p->mixAB() == k; };
      q->click = [this, k] { fP->switchMix(k); sync(); };
    }
    for (int k : {0, 1}) {  // the one that copies the mix that is on
      fCopy[k] = r->add<LookTile>(k ? "tool.copyBA" : "tool.copyAB", k ? "Copy B to A" : "Copy A to B", 72.f);
      fCopy[k]->tip = "Puts the mix that is on into the other slot";
      fCopy[k]->click = [this] { fP->copyMix(); };
    }
    View* tools = section(foot, "Tools");
    r = tileRow(tools);
    LookTile* g = r->add<LookTile>("tool.guard", "Headroom guard", 84.f);
    g->lamp = true;
    g->tip = "Turns the Master down slowly when it gets near the red";
    g->on = [p = fP] { return p->guardOn(); };
    g->click = [this] { fP->setGuard(!fP->guardOn()); invalidate(); };
    auto tool = [&](const char* look, const char* name, const char* tip, std::function<void()> run) {
      LookTile* q = r->add<LookTile>(look, name, 74.f);
      q->tip = tip;
      q->click = [this, run] { leave(run); };
    };
    if (fP->runCmd) tool("tool.fit", "Fit to headroom", "Sets the whole mix to a safe level", [p = fP] { p->runCmd("mix.mfit"); });
    tool("tool.vca", "VCA faders", "One fader that moves several channels together", [p = fP] { p->openVca(); });
    tool("tool.snapshots", "Snapshots", "Keep the mix as it is now and come back to it", [p = fP] { p->openSnapshots(); });
    tool("tool.routing", "Routing map", "Which channel goes where", [p = fP] { p->openRouting(); });
    if (fP->runCmd) tool("tool.loss", "Mono loss map", "What each track loses in mono", [p = fP] { p->runCmd("ni.monoLoss"); });
    sync();
  }

  void paint(SkCanvas* c, const Ctx& x) override {  // like every menu: a drawn shadow, no blur
    const Theme& t = x.th;
    const SkRect r = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(70, 0, 0, 0));
    c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 3).makeOutset(1, 1), 9, 9), p);
    p.setColor(mix(t.panel2, t.glass, 0.5f));
    c->drawRRect(SkRRect::MakeRectXY(r, 8, 8), p);
    p.setColor(withAlpha(t.ink, 0.16f));
    p.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 8, 8), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) window()->closeLayersAbove(this);
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  std::string describe() const override { return "Mixer menu"; }

 private:
  View* section(View* to, const std::string& title, std::function<std::string()> now = {}) {
    View* s = to->add<View>();
    s->gap(5);
    lookHead(s, title, std::move(now));
    return s;
  }
  std::string get(const std::string& id) const {
    const MixerOpts& o = fP->opts;
    if (auto f = flagOf(id)) return o.*f ? "1" : "0";
    if (id == "mixer.stripPx") return std::to_string((int)std::lround(o.stripW));
    if (id == "mixer.fader") return std::to_string(o.fader);
    if (id == "mixer.meterBallistics") return kFall[std::clamp(o.fall, 0, 2)];
    if (id == "performance.meterRate") return std::to_string(o.rate);
    if (id == "pic") {
      if (!fMaster) return std::to_string(o.picture ? o.pic + 1 : 0);
      const song::Song* S = fP->song();
      return std::to_string(S ? MixerPanel::picOf(S->masterMxv) + 1 : 0);
    }
    return "";
  }
  void set(const std::string& id, const std::string& v) {
    if (window()) window()->closeLayersAbove(this);
    MixerOpts& o = fP->opts;
    if (auto f = flagOf(id)) o.*f = v == "1";
    else if (id == "mixer.stripPx") { o.stripW = (float)std::atof(v.c_str()); o.compact = false; }  // (Compact would hide the choice)
    else if (id == "mixer.fader") o.fader = std::atoi(v.c_str());
    else if (id == "mixer.meterBallistics") { for (int i = 0; i < 3; ++i) if (v == kFall[i]) o.fall = i; }
    else if (id == "performance.meterRate") o.rate = std::atoi(v.c_str());
    else if (id == "pic") {
      const int k = std::atoi(v.c_str()) - 1;
      if (fMaster) {
        if (song::Song* S = fP->song()) { S->setPicture(-1, k < 0 ? "" : MixerPanel::picId(k)); fP->commit(false); }
      } else {
        o.picture = k >= 0;
        if (k >= 0) o.pic = k;
      }
    }
    fP->optsChanged();
    sync();
  }
  void sync() {
    for (int k : {0, 1}) { fWho[k]->setOn(fMaster == (k == 1)); fCopy[k]->setHidden(fP->mixAB() != k); }
    const int hz = fP->opts.rate;
    if (!fSlide->dragging()) fSlide->setValue((hz - 10) / 50.f);
    fRate->setText(std::to_string(hz) + " a second");
    invalidate();
  }
  void leave(std::function<void()> run) {
    Window* w = window();
    w->closeLayer(this);
    if (run) run();
  }
  // what the old list had under the pictures: the Fun pictures, colours, looks, own pictures of channels
  void more() {
    std::vector<MenuItem> out;
    bool past = false;
    for (MenuItem& m : fP->picItems(-1, !fMaster)) {
      if (past) { out.push_back(std::move(m)); continue; }
      if (m.label == "-") past = true;
      else if (!m.kids.empty() && m.checked) { out.push_back(m); out.back().check = false; out.push_back({"-"}); }
    }
    std::function<void(MenuItem&)> then = [&](MenuItem& m) {  // the tiles show what it did
      if (m.run) m.run = [this, run = m.run] { run(); sync(); };
      for (MenuItem& k : m.kids) then(k);
    };
    for (MenuItem& m : out) then(m);
    const SkRect r = fMore->winRect();
    openMenu(*window(), std::move(out), {r.left(), r.bottom() + 2}, this);
  }

  MixerPanel* fP;
  MixBind fB;
  bool fMaster = false;  // whose picture
  Slider* fSlide = nullptr;
  Label* fRate = nullptr;
  View* fPicBox = nullptr;
  Button *fWho[2] = {}, *fMore = nullptr;
  LookTile* fCopy[2] = {};
};

}  // namespace

void MixerPanel::openSettings(SkPoint at) {
  if (window()) lastLayer = window()->openLayer(std::make_unique<MixerMenu>(this), at, false, true);
}

void MixerPanel::resetWidths() {
  song::Song* S = song();
  if (!S) return;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (S->tracks[i].mxw > 0) S->setMixerWidth((int)i, 0);
  commit(false);
  optsChanged();
}

}  // namespace fn::ui
