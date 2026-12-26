#include "core/ui/glass_windows.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "arrange/float_glass.h"
#include "core/ui/materials.h"
#include "core/ui/view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"

namespace fn::ui {

const std::vector<GlassGroup>& glassGroups() {
  static const std::vector<GlassGroup> g = {
      {"Main window", {
          {"tracks", "Tracks", "", false},
          {"devices", "Devices and channel strip", "", false},
          {"bar", "Transport bar", "", false}}},
      {"Editors", {
          {"notes", "Note editor", "", true},
          {"automation", "Automation", "Automation", true},
          {"spectrum", "Spectrum", "Spectrum", false},
          {"pitch", "Pitch Editor", "Pitch Editor", false},
          {"clip", "Audio Clip", "Audio Clip", false},
          {"grid", "Grid", "Grid", false},
          {"zones", "Sampler zones", "Sampler zones", false},
          {"wavetable", "Wavetable editor", "Wavetable editor", false},
          {"cast", "Ballistic cast editor", "Edit |Blend two", false},
          {"serpent", "Inside the Serpent", "Inside the Serpent", false},
          {"rack", "Rack", "Rack", false}}},
      {"Mixing and measuring", {
          {"mixer", "Mixer", "", true},
          {"stage", "Stage", "Stage", false},
          {"loudness", "Master loudness", "Master loudness", true},
          {"visualizer", "Visualizer", "Visualizer", false},
          {"mixcheck", "Mix check", "Check my mix|Clashes between tracks|Fit to headroom", false},
          {"references", "Reference tracks", "Reference tracks", false},
          {"frequencymap", "Frequency map", "Frequency map", false},
          {"gainstaging", "Gain staging", "Gain staging", false},
          {"mono", "Mono loss", "Mono loss", false},
          {"highpass", "High-pass hints", "High-pass hints", false},
          {"journey", "Level journey", "Level journey", false},
          {"kickbass", "Kick and bass lab", "Kick and bass lab", false},
          {"whyclip", "Why is this clipping?", "Why is this clipping?", false},
          {"clipmap", "Where it clipped", "Where it clipped", false},
          {"routing", "Routing map", "Routing map", false},
          {"vca", "VCA faders", "VCA faders", false},
          {"snapshots", "Mix snapshots", "Mix snapshots", false},
          {"analyser", "Analyser", "Analyser", false},
          {"mastering", "Mastering page", "Mastering page", false},
          {"energyline", "Draw your energy line", "Draw your energy line", false},
          {"cpu", "CPU per track and device", "CPU per track and device", false}}},
      {"Browsing and sounds", {
          {"browser", "Browser", "Browser", true},
          {"plugins", "Plug-ins", "Plug-ins", false},
          {"plugin", "Plug-in windows", "", false},
          {"device", "Device in its own window", "", false},
          {"dice", "Dice", "Dice", false},
          {"samples", "Samples", "Samples", false},
          {"stems", "Split into stems", "Split into stems", false},
          {"voices", "AI voices", "AI voices", false},
          {"cortex", "Cortex models", "Cortex models", false}}},
      {"Notes, chords and rhythm", {
          {"capture", "Capture", "Capture", true},
          {"capturehistory", "Capture history", "Capture history", false},
          {"quantize", "Quantize", "Quantize", true},
          {"generate", "Generate", "Generate", false},
          {"chordmatch", "Chord Match", "Chord Match", false},
          {"chordpresets", "Chord Match presets", "Chord Match presets", false},
          {"chordtrack", "Chord track", "Chord track", false},
          {"chordfollow", "Follow the chord lane", "Follow the chord lane", false},
          {"groove", "Groove", "Groove", false},
          {"notetools", "Shape, Feel, Chance, Slide", "Note chance|Note slide", false},
          {"sing", "Sing to notes", "Sing to notes", false},
          {"audiomidi", "Audio to MIDI", "Audio to MIDI", false},
          {"songkey", "Song key", "Song key", false},
          {"build", "Build designer", "Build designer", false},
          {"phrases", "Phrases and DJ check", "Phrases and DJ check", false}}},
      {"Working on clips", {
          {"bounce", "Bounce", "Bounce", false},
          {"slice", "Slice audio", "Slice audio", false},
          {"splittracks", "Split into tracks", "Split into tracks", false},
          {"silence", "Remove silence", "Remove silence", false},
          {"tempofollow", "Make the tempo follow this clip", "Make the tempo follow this clip", false},
          {"lineup", "Line up with the lead", "Line up with the lead", false},
          {"shapes", "Save and load a shape", "Save shape|Load shape", false}}},
      {"Playing and controllers", {
          {"keys", "Keyboard piano", "", true},
          {"controllers", "Controllers and MIDI", "Controllers and MIDI", false},
          {"push", "Push editor", "Push editor|Push 1", false},
          {"mapping", "Mapping", "Mapping", false},
          {"setlist", "Set list", "Set list", false},
          {"clock", "MIDI clock and time code", "MIDI clock and time code", false},
          {"osc", "OSC remote control", "OSC remote control", false}}},
      {"The app itself", {
          {"settings", "Settings", "Settings", false},
          {"mixersettings", "Mixer settings", "Mixer settings", false},
          {"trackcontrols", "Track controls", "Track controls", false},
          {"timemachine", "Time Machine", "Time Machine", false},
          {"history", "Undo and redo history", "Undo history|Redo history|History", false},
          {"workshop", "Workshop", "Workshop", false},
          {"tips", "Tips", "Tips", false},
          {"lessons", "Lessons", "Lessons", false},
          {"tour", "Tour", "Tour", false},
          {"newproject", "New project", "New project", false},
          {"songinfo", "Song info", "Song info", false},
          {"bundle", "Bundle and notes per bar", "Bundle and notes per bar", false},
          {"frames", "CPU and frames", "CPU and frames", false},
          {"performance", "Performance", "Performance", false},
          {"assistant", "Assistant", "axolotl", false},
          {"export", "Export", "Export", false},
          {"about", "About Fortuan", "Fortuan", false},
          {"whatsnew", "What is new", "What is new", false}}}};
  return g;
}

std::string glassIdOf(const std::string& pill) {
  std::string best;
  size_t long_ = 0;
  for (const GlassGroup& g : glassGroups())
    for (const GlassWindow& w : g.windows)
      for (const char* p = w.pills; *p;) {
        const char* e = std::strchr(p, '|');
        const size_t n = e ? (size_t)(e - p) : std::strlen(p);
        if (n > long_ && pill.compare(0, n, p, n) == 0) { long_ = n; best = w.id; }
        p += n + (e ? 1 : 0);
      }
  return best;
}

// ---- which are on
namespace {
std::vector<std::string> gOn;
std::vector<View*> gViews;  // every view that has an id, shown or not
bool gAny = false;
}  // namespace
bool glassBody = false, glassCard = false;

bool fullGlass(const std::string& id) { return std::find(gOn.begin(), gOn.end(), id) != gOn.end(); }
void setFullGlass(const std::string& id, bool on) {
  std::erase(gOn, id);
  if (on) gOn.push_back(id);
  gAny = std::any_of(gOn.begin(), gOn.end(), [](const std::string& s) { return s != "notes"; });
}
bool anyFullGlass() { return gAny; }
bool glassPart(const std::string& id) { return texturesOn && fullGlass(id); }

void View::setGlass(const std::string& id, bool part) {
  fGlassPart = part;
  if (id == fGlassId) return;
  if (fGlassId.empty()) gViews.push_back(this);
  fGlassId = id;
  if (id.empty()) std::erase(gViews, this);
}
void View::dropGlass() { std::erase(gViews, this); }

// ---- the picture
void View::glassPanes(std::vector<SkRRect>& out) const {
  covers(out);
  if (out.size() > 1) out.resize(1);  // its body: without its pill, and where a window slides out only as far as it is
}

struct WinGlass {
  static constexpr float kDown = 3, kBlur = 8, kTint = 0.52f, kLightTint = 0.78f, kVivid = 1.3f;  // as the note editor's; light ones more, or a dark picture behind makes their small text hard to read
  std::vector<View*> wins;  // the glass windows on the screen, or the parts of the main view that are glass
  SoftPicture soft;
  sk_sp<SkSurface> raw;  // what is behind, before it is made soft
  sk_sp<SkImage> pic;
  SkRect at = SkRect::MakeEmpty();
  double taken = -1, due = -1;  // due: when what has changed behind them is taken up; -1 = nothing has
  int pictures = 0;
};

namespace {
std::vector<SkRRect> panesOf(const View* v) {  // window points
  std::vector<SkRRect> r;
  v->glassPanes(r);
  return r;
}
SkRect paneOf(const View* v) {  // all of them
  SkRect all = SkRect::MakeEmpty();
  for (const SkRRect& r : panesOf(v)) all.join(r.rect());
  return all;
}
bool hasGlass(const std::shared_ptr<WinGlass>& g, const View* v) { return g && std::find(g->wins.begin(), g->wins.end(), v) != g->wins.end(); }
}  // namespace

int Window::glassPictures() const { return fWinGlass ? fWinGlass->pictures : 0; }
int Window::partPictures() const { return fPartGlass ? fPartGlass->pictures : 0; }

bool Window::isGlass(const View* v) const { return !v->fGlassId.empty() && hasGlass(v->fGlassPart ? fPartGlass : fWinGlass, v); }

// a change of v: does the glass show it, and does a glass window hide it whole (then it need not be painted itself)
bool Window::behindGlass(const View* v, const SkRect& r) {
  if (fAllDirty) return false;
  const View* top = v;
  bool onPart = false, onWin = false;  // on the glass, not behind it
  for (const View* p = v; p; top = p, p = p->fParent) {
    if (isGlass(p)) (p->fGlassPart ? onPart : onWin) = true;
    onPart |= p->overGlass || p == over || p == sheet.v;
  }
  if (top != fRoot.get() || onWin) return false;  // another window: the picture has none of them
  bool hidden = false;
  auto look = [&](WinGlass& g, double big, double small, bool part) {
    float area = 0;
    for (const View* w : g.wins) {
      if (!View::alive(w)) continue;
      const View* t = w;
      while (t->fParent) t = t->fParent;
      const float q = windowCorner() * 0.3f + 1;
      for (const SkRRect& pane : panesOf(w)) {
        const SkRect p = pane.rect();
        SkRect in = p.makeOutset(24, 24);
        if (!in.intersect(r)) continue;
        area = std::max(area, in.width() * in.height() / std::max(1.f, p.width() * p.height()));
        hidden |= !part && t != fRoot.get() && w->alpha >= 1 && p.makeInset(q, q).contains(r);
      }
    }
    if (area <= 0) return;
    const double at = g.taken + (area >= 0.02f ? big : small);
    if (g.due >= 0 && at >= g.due) return;
    g.due = at;
    if (fNow + 1 / std::clamp(fHost.displayHz(), 30.0, 480.0) >= at) fHost.requestFrame();
    else wakeAt(fRoot.get(), at);
  };
  if (fPartGlass && !onPart) look(*fPartGlass, 0.014, 0.05, true);  // a scroll behind it is followed in every frame, or the glass stutters beside the clips
  if (fWinGlass && !fWinGlass->wins.empty()) look(*fWinGlass, 0.032, 0.125, false);
  return hidden;
}

bool Window::glassDue() const {
  auto due = [&](const std::shared_ptr<WinGlass>& g) { return g && g->due >= 0 && fNow + 1e-4 >= g->due; };
  return due(fWinGlass) || due(fPartGlass);
}

// before a frame is drawn: which windows are glass now, and is their picture still good
void Window::readyGlass(SkCanvas* c, const Ctx& x) {
  fPartNew = false;
  if (!gAny || !texturesOn || !fRoot) {
    if (fWinGlass || fPartGlass) { fWinGlass.reset(); fPartGlass.reset(); fKeptParts.clear(); invalidateAll(); }
    return;
  }
  readyGlass(fPartGlass, true, c, x);
  readyGlass(fWinGlass, false, c, x);
}

void Window::readyGlass(std::shared_ptr<WinGlass>& kept, bool part, SkCanvas* c, const Ctx& x) {
  std::vector<View*> now;
  std::vector<SkRect> panes;
  SkRect need = SkRect::MakeEmpty();
  bool moving = false;
  for (View* v : gViews)
    if (v->fGlassPart == part && v->window() == this && shown(v) && fullGlass(v->fGlassId))
      if (const SkRect p = paneOf(v); !p.isEmpty()) {
        now.push_back(v);
        panes.push_back(p);
        need.join(p);
        moving |= v == fMove || v->slides;
      }
  if (now.empty()) { kept.reset(); return; }
  if (!kept) kept = std::make_shared<WinGlass>();
  WinGlass& g = *kept;
  const SkRect all = SkRect::MakeWH(fSize.width(), fSize.height());
  const bool same = now == g.wins, due = g.due >= 0 && fNow + 1e-4 >= g.due;
  g.wins = std::move(now);
  if (!need.intersect(all)) return;
  if (g.pic && same && !fAllDirty && !due && g.at.contains(need)) return;
  need = moving || part ? all : need.makeOutset(24, 24);  // a move takes no new picture; nor does a part that grows
  if (!need.intersect(all)) return;
  const float k = pixelScale() / (part && pixelScale() >= 2 ? 2 : 1);
  const SkIRect px = SkRect::MakeLTRB(need.left() * k, need.top() * k, need.right() * k, need.bottom() * k).roundOut();
  if (!g.raw || g.raw->width() != px.width() || g.raw->height() != px.height()) g.raw = c->makeSurface(SkImageInfo::MakeN32Premul(px.size(), c->imageInfo().refColorSpace()));
  if (!g.raw) return;
  SkSurface* s = g.raw.get();
  SkAutoCanvasRestore whole(s->getCanvas(), true);
  g.at = SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k);
  if (part) {
    s->getCanvas()->clear(x.th.bg);
    fAsidePart = true;
    for (size_t i = 0; i < panes.size(); ++i) {  // the tracks first: where the devices stand over them, theirs counts; only where they stand: what lies between them is not painted a second time
      SkRect& p = panes[i];
      p.outset(24, 24);
      fNoGlass = g.wins[i];  // not itself
      if (!p.intersect(all)) continue;
      SkCanvas* q = s->getCanvas();
      const SkIRect d = SkRect::MakeLTRB(p.left() * k, p.top() * k, p.right() * k, p.bottom() * k).roundOut();
      q->save();
      q->clipIRect(d.makeOffset(-px.left(), -px.top()));
      paintAside(q, x, px, k, Part::All, nullptr, p);
      q->restore();
    }
    fAsidePart = false;
    fNoGlass = nullptr;
  } else paintAside(s->getCanvas(), x, px, k, Part::All, nullptr, g.at);
  g.pic.reset();  // or the surface keeps the old picture and copies itself
  g.pic = g.soft.take(c, s->makeImageSnapshot(), px.size(), k, WinGlass::kDown, WinGlass::kBlur);
  g.taken = fNow;
  g.due = -1;
  ++g.pictures;
  fPartNew |= part;
  if (!fAllDirty) for (View* v : g.wins) for (const SkRRect& p : panesOf(v)) invalidateWin(p.rect());
}

// the body of a glass window, in its own points
void Window::drawGlass(const View* v, SkCanvas* c, const Ctx& x) const {
  const WinGlass& g = *(v->fGlassPart ? fPartGlass : fWinGlass);
  const SkRect w = v->winRect();
  const float k = std::max(0.01f, v->winScale());
  auto own = [&](const SkRect& r) { return SkRect::MakeXYWH((r.left() - w.left()) / k, (r.top() - w.top()) / k, r.width() / k, r.height() / k); };
  const Theme& t = x.th;
  std::vector<SkRRect> panes = panesOf(v);
  for (size_t i = 0; i + 1 < panes.size();) {  // rows edge to edge are one pane, not one with a rim each
    const SkRect a = panes[i].rect(), b = panes[i + 1].rect();
    if (panes[i].isRect() && panes[i + 1].isRect() && a.left() == b.left() && a.right() == b.right() && std::fabs(a.bottom() - b.top()) < 0.6f) {
      panes[i] = SkRRect::MakeRect(SkRect::MakeLTRB(a.left(), a.top(), a.right(), b.bottom()));
      panes.erase(panes.begin() + (std::ptrdiff_t)i + 1);
    } else ++i;
  }
  for (const SkRRect& p : panes) {
    const SkRect r = own(p.rect());
    if (c->quickReject(r)) continue;
    drawFrost(c, g.pic, own(g.at), r, v->fGlassPart ? p.getSimpleRadii().x() / k : windowCorner(), t.light ? mix(t.panel, deep(t), 0.85f) : pageC(0xff12151f), t.light ? WinGlass::kLightTint : WinGlass::kTint, 1, WinGlass::kVivid);
  }
}

void Window::glassAgain(const View* v, SkCanvas* c, const Ctx& x, const SkRect& r) const {
  if (!isGlass(v)) return;
  SkAutoCanvasRestore keep(c, true);
  c->clipRect(r);
  drawGlass(v, c, x);
}

// Finished pictures of the parts that keep still while the glass behind them moves (View::glassKeeps)
void Window::keepParts(SkCanvas* c, const Ctx& x) {
  for (auto& q : fKeptParts) q.use = false;
  if (!fPartNew || !fPartGlass) return;
  std::erase_if(fKeptParts, [&](const Kept& q) { return !q.v || !hasGlass(fPartGlass, q.v); });
  for (View* v : fPartGlass->wins) {
    if (!v->glassKeeps) continue;
    auto it = std::find_if(fKeptParts.begin(), fKeptParts.end(), [&](const Kept& q) { return q.v == v; });
    if (it == fKeptParts.end()) { fKeptParts.emplace_back(); it = fKeptParts.end() - 1; }
    fNoGlass = v;
    const bool ok = keepUp(*it, v, c, x);
    fNoGlass = nullptr;
    it->use = ok;
  }
}

}  // namespace fn::ui
