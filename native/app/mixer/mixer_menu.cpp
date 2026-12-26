// Fortuan Native: the Mixer's ⚙ menu (Ilja, 24 Dec 2026: "more compact", the channel to click at the left stays, the fader
// designs and the stereo pictures behind a drop-down arrow). At the left a small channel whose parts are clicked on and
// off, at the right what is chosen now: the fader, the stereo picture, the picture, where the names stand, how the effect
// tiles look, and under More the rest. A drop-down opens inside the menu, one at a time, and shows its choices as
// pictures. It stays open while things are switched, and it stands beside the Mixer in the shape that has room there, so
// each change is seen in the Mixer.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "mixer/pic_view.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {

bool MixerOpts::* flagOf(const std::string& id) {
  static const std::map<std::string, bool MixerOpts::*> m = {
      {"mixer.showFx", &MixerOpts::fx}, {"mixer.showSends", &MixerOpts::sends}, {"mixer.showOut", &MixerOpts::out},
      {"mixer.cables", &MixerOpts::cables}, {"mixer.showPeak", &MixerOpts::peak}, {"mixer.showValue", &MixerOpts::value},
      {"mixer.showPan", &MixerOpts::pan}, {"mixer.showButtons", &MixerOpts::buttons}, {"mixer.showScale", &MixerOpts::scale},
      {"mixer.channelNumber", &MixerOpts::number}, {"mixer.showReduction", &MixerOpts::reduction}, {"mixer.levelWells", &MixerOpts::meters},
      {"mixer.compact", &MixerOpts::compact}, {"mixer.peakHold", &MixerOpts::peakHold},
      {"mixer.notes", &MixerOpts::notes}, {"mixer.clashMarks", &MixerOpts::clashMarks},
      {"mixer.effectSigns", &MixerOpts::signs}, {"mixer.impact", &MixerOpts::impact}, {"pic.on", &MixerOpts::picture}};
  auto it = m.find(id);
  return it == m.end() ? nullptr : it->second;
}

const char* const kFall[] = {"fast", "normal", "slow"};

// one of your channel presets: a click puts it on the selected channel, the cross at its end deletes it
class PresetRow : public View {
 public:
  PresetRow(std::string name, float w) : fName(std::move(name)) { width(w).height(24); cursor = Cursor::Point; }
  std::function<void()> click, remove;
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(mix(t.ink, t.panel2, hovered() ? 0.13f : 0.05f));
    c->drawRRect(SkRRect::MakeRectXY(b, ctlCorner(4), ctlCorner(4)), p);
    lookText(c, x, fName, 8, b.centerY() + 4, 11.5f, t.ink, b.width() - 30);
    p.setColor(hovered() ? t.lab : withAlpha(t.lab, 0.4f));
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.3f);
    const float cx = b.right() - 11, cy = b.centerY();
    c->drawLine(cx - 3, cy - 3, cx + 3, cy + 3, p);
    c->drawLine(cx - 3, cy + 3, cx + 3, cy - 3, p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) {
      auto f = p.x() > bounds().right() - 22 ? remove : click;
      if (f) f();
    }
    return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space) return false;
    if (auto f = click) f();
    return true;
  }
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); }
  std::string hintAt(SkPoint p) const override { return p.x() > bounds().right() - 22 ? "Delete this preset" : "Put it on the selected channel"; }
  std::string describe() const override { return fName; }

 private:
  std::string fName;
};

class MixerMenu : public View {
 public:
  explicit MixerMenu(MixerPanel* p) : fP(p) {
    padding(12).gap(10);
    onTop = true;  // it belongs to the Mixer: a press on the Mixer leaves it in sight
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
    p.setColor(winBody(mix(t.panel2, t.glass, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), p);
    p.setColor(winEdge(withAlpha(t.ink, 0.16f)));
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
  // the same parts in three shapes: the usual one, a narrower one for beside a wide Mixer, a long low one for under or over
  // it (there the open drop-down has a column of its own, so the menu never gets higher)
  enum Shape { Wide, Tall, Low };
  enum Side { Right, Left, Below, Above };
  enum Drop { None, Fader, Scope, Pics, Speed, Width, Listen, Tools, Presets, kDrops };

  void build(Shape shape) {
    fShape = shape;
    clearChildren();
    fList = nullptr;
    for (View*& p : fPanel) p = nullptr;
    const bool low = shape == Low;
    fW = shape == Wide ? 330.f : shape == Tall ? 270.f : 340.f;  // how wide an open drop-down is
    View* top = add<View>();
    top->row().alignItems(1).gap(8);
    top->add<Label>("Click a part of the channel to show or hide it", 1, Label::Lab)->oneLine();
    top->add<View>()->grow();
    addWinTab(this, top, "Mixer settings")->gear->setHidden(true);  // its name and the X

    auto column = [](View* to, float w) { View* v = to->add<View>(); v->gap(10).width(w).shrink(0); return v; };
    View* body = add<View>();
    body->row().gap(16);
    body->add<ChannelMap>(fB, false, 256.f, low ? 0.84f : 1.f);
    View* a = column(body, low ? 236.f : fW);
    View* b = low ? column(body, 290.f) : a;
    fSide = low ? column(body, fW) : nullptr;

    // ---- what is chosen now, each behind its arrow
    LookDrop* f = drop(section(a, "Fader and level"), Fader, "Fader and level");
    f->look = [this] { return "fader." + get("mixer.fader"); };
    f->name = [this] { return std::string(faderLook(fP->opts.fader).name); };
    if (View* p = panel(Fader, a)) {
      addFaderTiles(p, fB, tileW(shape == Tall ? 5 : 6, 4), true, true);
      addSegments(section(p, "Levels show"), fB, "mixer.levelShows", {{"both", "Both"}, {"peak", "Peak"}, {"rms", "Average"}, {"vu", "VU"}, {"ppm", "PPM"}, {"k14", "K-14"}},
                  "Both: peak and average. VU: the slow classic needle. PPM: quick up, slow down. K-14: both, with a mark where a good loudness sits");
      addSegments(section(p, "dB numbers"), fB, "mixer.scaleNumbers", {{"faint", "Faint"}, {"small", "Small"}, {"marks", "With marks"}, {"three", "Only three"}}, "The numbers beside each level");
    }
    View* two = a;
    if (!low) { two = a->add<View>(); two->row().gap(10); }
    auto half = [&](const char* title) { View* v = section(two, title); if (!low) v->grow(1).shrink(1).width(0); return v; };
    LookDrop* st = drop(half("Stereo picture"), Scope, "Stereo picture in the pan");
    st->look = [this] { return "scope." + std::to_string(fP->opts.scope); };
    st->name = [this] { return std::string(PicView::scopeName(fP->opts.scope)); };
    st->tip = "Small in every pan screen, and large as the Stereoscope picture";
    LookDrop* pd = drop(half("Picture over the effects"), Pics, "Picture over the effects");
    auto shows = [p = fP] { return std::to_string(p->opts.picture ? MixerOpts::picLive(p->opts.pic) + 1 : 0); };  // of the channels
    pd->look = [shows] { return "pic." + shows(); };
    pd->name = [shows] { return pictureName(shows()); };
    pd->tip = "The picture over each channel's effects. A right-click on one in the Mixer gives that channel its own";
    if (View* p = panel(Scope, a)) {
      addScopeTiles(p, fB, tileW(4));
      addSegments(section(p, "Pan"), fB, "mixer.panControl", {{"slider", "Line"}, {"under", "Slider"}, {"arc", "Arc"}, {"bar", "Bar"}, {"half", "Half dial"}, {"full", "Dial"}}, "Sideways: pan. Up and down: how wide the sound is");
      addSegments(section(p, "Ghost of a moving pan"), fB, "mixer.panGhost", {{"flat", "Flat"}, {"fading", "Fading"}, {"colour", "Colour"}, {"path", "Path"}, {"off", "Off"}},
                  "A faint trace behind the pan while automation or a modulator moves it");
    }
    if (View* p = panel(Pics, a)) pictures(p);

    // ---- words
    addSegments(section(b, "Names"), fB, "mixer.names", {{"top", "On top"}, {"bottom", "At the bottom"}}, "Where the name of each channel stands");
    addSegments(section(b, "Effect tiles"), fB, "mixer.tileLook", {{"tiles", "Tiles"}, {"well", "Well"}, {"edge", "Edge"}, {"picture", "Picture"}, {"line", "Line"}},
                "How the effects look in every channel");

    // ---- the rest
    View* more = tileRow(section(b, "More"));
    const int cols = shape == Wide ? 3 : 2;
    const float w = std::floor(((low ? 290.f : fW) - 5 * (cols - 1)) / cols);
    auto small = [&](Drop k, const char* name) { drop(more, k, name)->width(w).height(26); };
    small(Speed, "Level speed");
    small(Width, "Strip width");
    if (fP->toggleCheck && fP->checkOn) small(Listen, "Listen");
    small(Tools, "Tools");
    if (fP->presets.names) small(Presets, "Channel presets");
    if (fP->runCmd) {
      Button* all = more->add<Button>("All settings…", [this] { leave([p = fP] { p->runCmd("mixer.customise"); }); });
      all->width(w).height(26);
      all->tip = "Settings > Mixer: everything here and the rest";
    }
    if (View* p = panel(Speed, b)) addLevelTiles(p, fB, tileW(5));
    if (View* p = panel(Width, b)) widths(p);
    if (View* p = panel(Listen, b); p && fP->checkOn) listen(p);
    if (View* p = panel(Tools, b)) tools(p);
    if (View* p = panel(Presets, b)) { p->add<Label>("", 1, Label::Lab)->oneLine(); fList = p->add<View>(); fList->gap(5); }
    fSaid.clear();
    sync();
  }

  // ---- the drop-downs
  LookDrop* drop(View* to, Drop k, const char* name) {
    LookDrop* d = to->add<LookDrop>(name, [this, k] { toggle(k); });
    d->height(46);
    d->open = [this, k] { return shown() == k; };
    return d;
  }
  // where the choices of a drop-down stand: under it, or in the column at the right
  View* panel(Drop k, View* to) {
    View* p = (fSide ? fSide : to)->add<View>();
    p->gap(6);
    if (fSide) {
      static const char* const kTitle[kDrops] = {"", "Fader and level", "Stereo picture in the pan", "Picture over the effects", "Level speed", "Strip width", "Listen", "Tools", "Channel presets"};
      lookHead(p, kTitle[k]);
    }
    p->setHidden(shown() != k);
    return fPanel[k] = p;
  }
  Drop shown() const { return fShape == Low && fOpen == None ? Fader : fOpen; }  // the column is never empty
  void toggle(Drop k) {
    window()->closeLayersAbove(this);
    fOpen = fOpen == k ? None : k;
    for (int i = 1; i < kDrops; ++i) if (fPanel[i]) fPanel[i]->setHidden(shown() != i);
    fGrew = true;  // the next frame looks whether it still has room where it stands
    relayout();
    invalidate();
    animate();
  }
  float tileW(int cols, float gap = 5) const { return std::floor((fW - gap * (cols - 1)) / cols); }

  void listen(View* to) {
    View* r = tileRow(to);
    for (auto [part, look, name, tip] : std::vector<std::tuple<MixerStrip::Part, const char*, const char*, const char*>>{
             {MixerStrip::Mono, "tool.mono", "Mono", "Hear in mono. Only what you hear changes, never the export"},
             {MixerStrip::Dim, "tool.dim", "Dim", "Dim the speakers. Only what you hear changes, never the export"},
             {MixerStrip::Swap, "tool.swap", "Swap L/R", "Swap left and right. Only what you hear changes, never the export"}}) {
      LookTile* q = r->add<LookTile>(look, name, tileW(3));
      q->lamp = true;
      q->tip = tip;
      q->on = [p = fP, q2 = part] { return p->checkOn(q2); };
      q->click = [this, q2 = part] { fP->toggleCheck(q2); fP->valuesChanged(); invalidate(); };
    }
  }

  void widths(View* to) {
    View* r = tileRow(to);
    const float w = tileW(5);
    for (auto [v, name] : std::vector<std::pair<const char*, const char*>>{{"64", "Narrow"}, {"88", "Normal"}, {"120", "Wide"}})
      addChoice(r, fB, "mixer.stripPx", v, std::string("width.") + v, name, "How wide each channel is", w);
    addSwitch(r, fB, "mixer.compact", "width.compact", "Compact", "Narrow strips, all the same width", w);
    LookTile* even = r->add<LookTile>("width.reset", "Reset widths", w);
    even->tip = "Channels you made wider or narrower by hand follow the Mixer again";
    even->click = [this] { fP->resetWidths(); };
  }

  void pictures(View* to) {
    View* ph = to->add<View>();
    ph->row().alignItems(1).gap(5);
    for (int k : {0, 1}) {
      fWho[k] = ph->add<Button>(k ? "On the Master" : "On the channels", [this, k] { fMaster = k; sync(); });
      fWho[k]->glows = false;
    }
    addPictureTiles(to, fB, "pic", tileW(5));
    fMore = to->add<Button>("Colours and look  ▾", [this] { more(); });
    fMore->tip = "Colours of the picture, its lines and grids, and channels with a picture of their own";
    fMore->alignSelf(0);
  }

  void tools(View* to) {
    const float w = tileW(4);
    View* m = tileRow(to);
    for (int k : {0, 1}) {
      LookTile* q = m->add<LookTile>(k ? "tool.b" : "tool.a", k ? "Mix B" : "Mix A", w);
      q->tip = "Two mixes of the same song: volume, pan, mute and solo";
      q->on = [p = fP, k] { return !p->blind() && p->mixAB() == k; };
      q->click = [this, k] { fP->switchMix(k); };
    }
    for (int k : {0, 1}) {  // the one that copies the mix that is on
      fCopy[k] = m->add<LookTile>(k ? "tool.copyBA" : "tool.copyAB", k ? "Copy B to A" : "Copy A to B", w);
      fCopy[k]->tip = "Puts the mix that is on into the other slot";
      fCopy[k]->click = [this] { fP->copyMix(); };
    }
    LookTile* g = m->add<LookTile>("tool.guard", "Headroom guard", w);
    g->lamp = true;
    g->tip = "Turns the Master down slowly when it gets near the red";
    g->on = [p = fP] { return p->guardOn(); };
    g->click = [this] { fP->setGuard(!fP->guardOn()); invalidate(); };
    auto tool = [&](const char* look, const char* name, const char* tip, std::function<void()> run) {
      LookTile* q = m->add<LookTile>(look, name, w);
      q->tip = tip;
      q->click = [this, run] { leave(run); };
    };
    if (fP->runCmd) tool("tool.fit", "Fit to headroom", "Sets the whole mix to a safe level", [p = fP] { p->runCmd("mix.mfit"); });
    tool("tool.vca", "VCA faders", "One fader that moves several channels together", [p = fP] { p->openVca(); });
    tool("tool.snapshots", "Snapshots", "Keep the mix as it is now and come back to it", [p = fP] { p->openSnapshots(); });
    tool("tool.routing", "Routing map", "Which channel goes where", [p = fP] { p->openRouting(); });
    if (fP->runCmd) tool("tool.loss", "Mono loss map", "What each track loses in mono", [p = fP] { p->runCmd("ni.monoLoss"); });
  }

  // Your channel presets, made new when a preset or another channel's name comes (Mixer redesign, idea 8: "save a whole
  // channel, with effects, sends and pan, and drop it onto another channel")
  void presetList() {
    if (!fList || shown() != Presets) return;
    const std::vector<std::string> names = fP->presets.names();
    const song::Song* S = fP->song();
    const ArrangeScreen* A = fP->screen();
    const int t = S && !A->masterSelected() && A->selTrack >= 0 && A->selTrack < (int)S->tracks.size() ? A->selTrack : -1;
    const size_t n = t < 0 ? 0 : A->severalTracks(t).size();
    const std::string who = t < 0 ? "" : n > 1 ? std::to_string(n) + " channels" : "“" + S->tracks[(size_t)t].name + "”";
    std::string said = who;
    for (auto& k : names) said += "\n" + k;
    if (said == fSaid) return;
    fSaid = said;
    static_cast<Label*>(fPanel[Presets]->children()[fSide ? 1 : 0].get())->setText(
        who.empty() ? "Select a channel first" : names.empty() ? "Keeps a channel's effects, sends and pan" : "A click puts one on " + who);
    fList->clearChildren();
    if (!names.empty()) {
      View* to = fList;
      if (names.size() > 12) {
        auto* sv = fList->add<ScrollView>();
        sv->height(6 * 29);
        to = sv->content();
      }
      View* r = tileRow(to);
      for (auto& k : names) {
        PresetRow* q = r->add<PresetRow>(k, tileW(2) - (names.size() > 12 ? 5 : 0));
        q->click = [this, k] { fP->presets.apply(k); };
        q->remove = [this, k] { fP->presets.remove(k); };
      }
    }
    if (t >= 0) {
      Button* b = fList->add<Button>("Save " + (n > 1 ? "“" + S->tracks[(size_t)t].name + "”" : who) + " as a preset…", [this] { fP->presets.save(); });
      b->tip = "Its effects, sends and pan. The volume and the instrument stay out of it";
      b->alignSelf(0);
    }
    fGrew = true;
    relayout();
    animate();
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
  // A drop-down opened or closed: it stays where it is, only up a little when its foot would leave the window. When it
  // covered more of the Mixer now, it goes to another side or into another shape.
  void grown() {
    if (fAt.isEmpty()) return;
    const SkSize s = measure(), a = window()->size();
    const SkRect was = winRect();
    auto in = [&](float x, float y) {
      return SkRect::MakeXYWH(std::clamp(x, 4.f, std::max(4.f, a.width() - s.width() - 4)), std::clamp(y, 4.f, std::max(4.f, a.height() - s.height() - 4)), s.width(), s.height());
    };
    if (window()->layerMoved(this)) { const SkRect r = in(was.left(), was.top()); window()->placeLayer(this, {r.left(), r.top()}, true); return; }
    const SkRect r = in(fAt.left(), fAt.top());
    if (shared(r, fP->floatRect()) <= fOver + 1) put(r);
    else settle(fFrom);
  }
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
    presetList();
    sync();
    if (std::exchange(fGrew, false)) grown();
    else stepAside();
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
    if (id == "mixer.levelShows") return MixerOpts::showsId(o.shows);
    if (id == "mixer.scaleNumbers") return MixerOpts::numbersId(o.numbers);
    if (id == "mixer.panControl") return MixerOpts::panId(o.panKind);
    if (id == "mixer.panGhost") return MixerOpts::ghostId(o.ghost);
    if (id == "mixer.meterBallistics") return kFall[std::clamp(o.fall, 0, 2)];
    if (id == "mixer.names") return o.nameLow ? "bottom" : "top";
    if (id == "mixer.tileLook") return kTileLookIds[std::clamp(o.tileLook, 0, 4)];
    if (id == "mixer.stereoPicture") return PicView::scopeId(o.scope);
    if (id == "mixer.picture") return std::to_string(MixerOpts::picLive(o.pic) + 1);
    if (id == "pic") {
      if (!fMaster) return std::to_string(o.picture ? MixerOpts::picLive(o.pic) + 1 : 0);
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
    else if (id == "mixer.levelShows") o.shows = MixerOpts::showsOf(v);
    else if (id == "mixer.scaleNumbers") o.numbers = MixerOpts::numbersOf(v);
    else if (id == "mixer.panControl") o.panKind = MixerOpts::panOf(v);
    else if (id == "mixer.panGhost") o.ghost = MixerOpts::ghostOf(v);
    else if (id == "mixer.meterBallistics") { for (int i = 0; i < 3; ++i) if (v == kFall[i]) o.fall = i; }
    else if (id == "mixer.names") o.nameLow = v == "bottom";
    else if (id == "mixer.tileLook") o.tileLook = tileLookOf(v);
    else if (id == "mixer.stereoPicture") o.scope = PicView::scopeOf(v);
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
    invalidate();
  }
  void leave(std::function<void()> run) {
    Window* w = window();
    w->closeLayer(this);
    if (run) run();
  }
  // what stands under the pictures: colours, looks, own pictures of channels (the stereo picture has its own drop-down)
  void more() {
    std::vector<MenuItem> out = fP->picLookItems(-1, !fMaster);
    out.erase(std::remove_if(out.begin(), out.end(), [](const MenuItem& m) { return m.label == "Stereo picture"; }), out.end());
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
  Drop fOpen = None;                 // the drop-down that is open
  bool fGrew = false;                // it opened or closed since the last frame
  float fW = 330;
  View *fPanel[kDrops] = {}, *fSide = nullptr, *fList = nullptr;
  std::string fSaid;                 // what the list of presets shows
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
