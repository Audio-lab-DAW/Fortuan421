// Fortuan Native: the Mixer's ⚙ menu. One small window of pictures instead of a list of words (Ilja, 22 Dec 2026): on the
// left a channel whose parts are clicked on and off, on the right the level speed, the strip width, the pictures and the
// fader designs, below them the Mixer's tools. It stays open while things are switched, and it stands beside the Mixer in the shape that has
// room there, so each change is seen in the Mixer.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>

#include "core/ui/materials.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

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
    fB.get = [this](const std::string& id) { return get(id); };
    fB.set = [this](const std::string& id, const std::string& v) { set(id, v); };

    build(Wide);
  }

  // Beside the Mixer, so every change is seen there (Ilja, 23 Dec 2026): the first shape and side with room for it. With no
  // room anywhere, where it covers the least of the Mixer.
  void settle(SkPoint from) {
    fFrom = from;
    struct Try { Shape shape; Side side; };
    static const Try kTries[] = {{Wide, Right}, {Wide, Left}, {Tall, Right}, {Tall, Left}, {Wide, Below}, {Wide, Above}, {Low, Below}, {Low, Above}};
    const SkRect m = fP->floatRect();
    SkSize size[3];
    for (Shape k : {Low, Tall, Wide}) { build(k); size[k] = measure(); }
    Try best = kTries[0];
    float least = 1e12f;
    for (const Try& t : kTries) {
      const float over = shared(spot(size[t.shape], m, t.side), m);
      if (over < least - 1) { least = over; best = t; }
      if (least <= 0) break;
    }
    if (best.shape != fShape) build(best.shape);
    put(spot(size[best.shape], m, best.side));
  }

  void paint(SkCanvas* c, const Ctx& x) override {  // like every menu: a drawn shadow, no blur
    const Theme& t = x.th;
    const SkRect r = bounds();
    const float q = WinTab::corner();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(70, 0, 0, 0));
    c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 3).makeOutset(1, 1), q + 1, q + 1), p);
    p.setColor(mix(t.panel2, t.glass, 0.5f));
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), p);
    p.setColor(withAlpha(t.ink, 0.16f));
    p.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), q, q), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) window()->closeLayersAbove(this);
    return false;  // its empty places move it, as in every window
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  std::string describe() const override { return "Mixer menu"; }

 private:
  // the same sections in three shapes: the usual one, a narrow high one for beside the Mixer, a long low one for under or over it
  enum Shape { Wide, Tall, Low };
  enum Side { Right, Left, Below, Above };

  void build(Shape shape) {
    fShape = shape;
    clearChildren();
    View* top = add<View>();
    top->row().alignItems(1).gap(8);
    top->add<Label>("Click a part of the channel to show or hide it", 1, Label::Mut)->oneLine();
    top->add<View>()->grow();
    if (fP->runCmd) top->add<Button>("All Mixer settings…", [this] { leave([p = fP] { p->runCmd("mixer.customise"); }); });
    addWinTab(this, top, "Mixer settings")->gear->setHidden(true);  // its name and the X

    auto column = [](View* to, float w) { View* v = to->add<View>(); v->gap(10); if (w > 0) v->width(w); return v; };
    auto line = [](View* to) { View* v = to->add<View>(); v->row().gap(16); return v; };
    View* body = line(this);
    View* left = column(body, 0);
    left->add<ChannelMap>(fB, false, 236.f);
    if (shape == Wide) {
      listen(left);
      View* right = column(body, 500);
      speed(right);
      widths(right);
      picture(right);
      faders(right);
      View* foot = line(this);
      mixes(foot);
      tools(foot);
    } else if (shape == Tall) {
      View* right = column(body, 248);
      listen(right);
      widths(right);
      mixes(right);
      View* rest = column(this, 500);
      speed(rest);
      picture(rest);
      faders(rest);
      tools(rest);
    } else {
      View* mid = column(body, 500);
      speed(mid);
      widths(mid);
      tools(mid);
      View* right = column(body, 500);
      picture(right);
      faders(right);
      View* foot = line(right);
      listen(foot);
      mixes(foot);
    }
    sync();
  }

  void listen(View* to) {
    if (!fP->toggleCheck || !fP->checkOn) return;
    View* r = tileRow(section(to, "Listen"));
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

  void speed(View* to) {  // how the levels move
    View* s = section(to, "Level speed", [this] { return speedName(get("mixer.meterBallistics")); });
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
  }

  void widths(View* to) {
    View* s = section(to, "Strip width", [this] { return fP->opts.compact ? std::string("Compact") : get("mixer.stripPx") + " px"; });
    View* r = tileRow(s);
    for (auto [v, name] : std::vector<std::pair<const char*, const char*>>{{"64", "Narrow"}, {"84", "Normal"}, {"120", "Wide"}})
      addChoice(r, fB, "mixer.stripPx", v, std::string("width.") + v, name, "How wide each channel is", 60);
    if (fShape != Tall) r->add<View>()->width(4);  // there these two start a row of their own
    addSwitch(r, fB, "mixer.compact", "width.compact", "Compact", "Narrow strips, all the same width", 60);
    LookTile* even = r->add<LookTile>("width.reset", "Reset widths", 72.f);
    even->tip = "Channels you made wider or narrower by hand follow the Mixer again";
    even->click = [this] { fP->resetWidths(); };
  }

  void picture(View* to) {
    View* box = to->add<View>();
    box->gap(5);
    View* ph = box->add<View>();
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
    addPictureTiles(box, fB, "pic", 51);
  }

  void faders(View* to) {
    addFaderTiles(section(to, "Fader design", [this] { return std::string(faderLook(fP->opts.fader).name); }), fB, 41);
  }

  void mixes(View* to) {
    View* r = tileRow(section(to, "Two mixes to compare"));
    for (int k : {0, 1}) {
      LookTile* q = r->add<LookTile>(k ? "tool.b" : "tool.a", k ? "Mix B" : "Mix A", 52.f);
      q->tip = "Two mixes of the same song: volume, pan, mute and solo";
      q->on = [p = fP, k] { return p->mixAB() == k; };
      q->click = [this, k] { fP->switchMix(k); };
    }
    for (int k : {0, 1}) {  // the one that copies the mix that is on
      fCopy[k] = r->add<LookTile>(k ? "tool.copyBA" : "tool.copyAB", k ? "Copy B to A" : "Copy A to B", 72.f);
      fCopy[k]->tip = "Puts the mix that is on into the other slot";
      fCopy[k]->click = [this] { fP->copyMix(); };
    }
  }

  void tools(View* to) {
    View* r = tileRow(section(to, "Tools"));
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
  }

  // ---- where it stands (window points)
  SkSize measure() const {  // as Window::layoutLayer draws it: smaller when the window is too small for it
    YGNodeCalculateLayout(node(), YGUndefined, YGUndefined, YGDirectionLTR);
    const float w = YGNodeLayoutGetWidth(node()), h = YGNodeLayoutGetHeight(node());
    const SkSize a = window()->size();
    const float k = std::min({1.f, std::max(50.f, a.width() - 8) / std::max(1.f, w), std::max(50.f, a.height() - 8) / std::max(1.f, h)});
    return {w * k, h * k};
  }
  // on that side of the Mixer m, but always whole in the window (so it may cover some of the Mixer)
  SkRect spot(SkSize s, const SkRect& m, Side side) const {
    constexpr float gap = 8, edge = 4;
    float x = fFrom.x() - s.width() / 2, y = m.top();
    if (side == Right) x = m.right() + gap;
    else if (side == Left) x = m.left() - gap - s.width();
    else y = side == Below ? m.bottom() + gap : m.top() - gap - s.height();
    const SkSize a = window()->size();
    return SkRect::MakeXYWH(std::clamp(x, edge, std::max(edge, a.width() - s.width() - edge)),
                            std::clamp(y, edge, std::max(edge, a.height() - s.height() - edge)), s.width(), s.height());
  }
  static float shared(SkRect a, const SkRect& b) { return a.intersect(b) ? a.width() * a.height() : 0; }
  // Beside the Mixer it stays open while one works there; where it covers some of the Mixer a press outside closes it.
  void put(const SkRect& r) {
    fAt = r;
    fOver = shared(r, fP->floatRect());
    window()->standLayer(this, {r.left(), r.top()}, fOver > 0);
  }
  // The Mixer got another place or size and lies under the menu now: to another side of it, or to another shape. Otherwise
  // it stays where it is, under the pointer. Where the user has put it by hand it always stays.
  void stepAside() {
    if (fAt.isEmpty() || window()->layerMoved(this)) return;
    const SkRect m = fP->floatRect();
    if (const float over = shared(fAt, m); over <= fOver + 1) {
      if (over < fOver) put(fAt);
      return;
    }
    for (Side side : {Right, Left, Below, Above})
      if (const SkRect r = spot({fAt.width(), fAt.height()}, m, side); shared(r, m) <= 0) { put(r); return; }
    settle(fFrom);
  }
  // on the frame after a change (see MixerPanel::settingsFollow), and not while something is still being dragged
  bool tick(double) override {
    if (window()->captured()) return true;
    sync();
    stepAside();
    return false;
  }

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
  Shape fShape = Wide;
  SkPoint fFrom{0, 0};               // the gear, or the right-click it was opened with
  SkRect fAt = SkRect::MakeEmpty();  // where it stands
  float fOver = 0;                   // how much of the Mixer it covers there
  Slider* fSlide = nullptr;
  Label* fRate = nullptr;
  Button *fWho[2] = {}, *fMore = nullptr;
  LookTile* fCopy[2] = {};
};

}  // namespace

void MixerPanel::openSettings(SkPoint at) {
  if (!window()) return;
  closeSettings();
  auto* m = static_cast<MixerMenu*>(window()->openLayer(std::make_unique<MixerMenu>(this), at, false, true));
  fSettings = lastLayer = m;
  m->settle(at);
}

bool MixerPanel::settingsOpen() const { return fSettings && window() && window()->hasLayer(fSettings); }
void MixerPanel::closeSettings() { if (settingsOpen()) window()->closeLayer(fSettings); fSettings = nullptr; }
void MixerPanel::settingsFollow() { if (settingsOpen()) fSettings->animate(); }

void MixerPanel::resetWidths() {
  song::Song* S = song();
  if (!S) return;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (S->tracks[i].mxw > 0) S->setMixerWidth((int)i, 0);
  commit(false);
  optsChanged();
}

}  // namespace fn::ui
