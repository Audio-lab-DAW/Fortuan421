#include "core/ui/glass_windows.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "arrange/float_glass.h"
#include "core/ui/materials.h"
#include "core/ui/view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"

namespace fn::ui {

const std::vector<GlassGroup>& glassGroups() {
  static const std::vector<GlassGroup> g = {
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
bool glassBody = false;

bool fullGlass(const std::string& id) { return std::find(gOn.begin(), gOn.end(), id) != gOn.end(); }
void setFullGlass(const std::string& id, bool on) {
  std::erase(gOn, id);
  if (on) gOn.push_back(id);
  gAny = std::any_of(gOn.begin(), gOn.end(), [](const std::string& s) { return s != "notes"; });
}
bool anyFullGlass() { return gAny; }

void View::setGlass(const std::string& id) {
  if (id == fGlassId) return;
  if (fGlassId.empty()) gViews.push_back(this);
  fGlassId = id;
  if (id.empty()) std::erase(gViews, this);
}
void View::dropGlass() { std::erase(gViews, this); }

// ---- the picture
struct WinGlass {
  static constexpr float kDown = 3, kBlur = 8, kTint = 0.52f, kLightTint = 0.78f, kVivid = 1.3f;  // as the note editor's; light ones more, or a dark picture behind makes their small text hard to read
  std::vector<View*> wins;  // the glass windows on the screen
  SoftPicture soft;
  sk_sp<SkImage> pic;
  SkRect at = SkRect::MakeEmpty();
  double taken = -1, due = -1;  // due: when what has changed behind them is taken up; -1 = nothing has
  int pictures = 0;
};

namespace {
// where its body stands, window points: without its pill, and where a window slides out only as far as it is
SkRect paneOf(const View* v) {
  std::vector<SkRRect> r;
  v->covers(r);
  return r.empty() ? SkRect::MakeEmpty() : r[0].rect();
}
}  // namespace

int Window::glassPictures() const { return fWinGlass ? fWinGlass->pictures : 0; }

bool Window::isGlass(const View* v) const {
  return fWinGlass && !v->fGlassId.empty() && std::find(fWinGlass->wins.begin(), fWinGlass->wins.end(), v) != fWinGlass->wins.end();
}

// a change of v: does the glass show it, and does a glass window hide it whole (then it need not be painted itself)
bool Window::behindGlass(const View* v, const SkRect& r) {
  if (!fWinGlass || fWinGlass->wins.empty() || fAllDirty) return false;
  const View* top = v;
  for (const View* p = v; p; top = p, p = p->fParent) if (isGlass(p)) return false;  // on the glass, not behind it
  if (top != fRoot.get()) return false;  // another window: the picture has none of them
  WinGlass& g = *fWinGlass;
  float area = 0;
  bool hidden = false;
  for (const View* w : g.wins) {
    if (!View::alive(w)) continue;
    const SkRect p = paneOf(w);
    SkRect in = p.makeOutset(24, 24);
    if (!in.intersect(r)) continue;
    area = std::max(area, in.width() * in.height() / std::max(1.f, p.width() * p.height()));
    const View* t = w;
    while (t->fParent) t = t->fParent;
    const float q = windowCorner() * 0.3f + 1;
    hidden |= t != fRoot.get() && w->alpha >= 1 && p.makeInset(q, q).contains(r);
  }
  if (area > 0) {
    const double at = g.taken + (area >= 0.02f ? 0.032 : 0.125);
    if (g.due < 0 || at < g.due) {
      g.due = at;
      if (fNow + 1 / std::clamp(fHost.displayHz(), 30.0, 480.0) >= at) fHost.requestFrame();
      else wakeAt(fRoot.get(), at);
    }
  }
  return hidden;
}

bool Window::glassDue() const { return fWinGlass && fWinGlass->due >= 0 && fNow + 1e-4 >= fWinGlass->due; }

// before a frame is drawn: which windows are glass now, and is their picture still good
void Window::readyGlass(SkCanvas* c, const Ctx& x) {
  if (!gAny || !texturesOn || !fRoot) {
    if (fWinGlass) { fWinGlass.reset(); invalidateAll(); }
    return;
  }
  std::vector<View*> now;
  SkRect need = SkRect::MakeEmpty();
  bool moving = false;
  for (View* v : gViews)
    if (v->window() == this && shown(v) && fullGlass(v->fGlassId))
      if (const SkRect p = paneOf(v); !p.isEmpty()) {
        now.push_back(v);
        need.join(p);
        moving |= v == fMove;
      }
  if (now.empty()) { fWinGlass.reset(); return; }
  if (!fWinGlass) fWinGlass = std::make_shared<WinGlass>();
  WinGlass& g = *fWinGlass;
  const SkRect all = SkRect::MakeWH(fSize.width(), fSize.height());
  const bool same = now == g.wins;
  g.wins = std::move(now);
  if (!need.intersect(all)) return;
  if (g.pic && same && !fAllDirty && !glassDue() && g.at.contains(need)) return;
  need = moving ? all : need.makeOutset(24, 24);  // a move takes no new picture
  if (!need.intersect(all)) return;
  const float k = pixelScale();
  const SkIRect px = SkRect::MakeLTRB(need.left() * k, need.top() * k, need.right() * k, need.bottom() * k).roundOut();
  sk_sp<SkSurface> s = c->makeSurface(SkImageInfo::MakeN32Premul(px.size(), c->imageInfo().refColorSpace()));
  if (!s) return;
  g.at = SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k);
  paintAside(s->getCanvas(), x, px, Part::All, nullptr);
  g.pic.reset();  // or the surface keeps the old picture and copies itself
  g.pic = g.soft.take(c, s->makeImageSnapshot(), px.size(), k, WinGlass::kDown, WinGlass::kBlur);
  g.taken = fNow;
  g.due = -1;
  ++g.pictures;
  if (!fAllDirty) for (View* v : g.wins) invalidateWin(paneOf(v));
}

// the body of a glass window, in its own points
void Window::drawGlass(const View* v, SkCanvas* c, const Ctx& x) {
  const WinGlass& g = *fWinGlass;
  const SkRect w = v->winRect(), p = paneOf(v);
  const float k = std::max(0.01f, v->winScale());
  auto own = [&](const SkRect& r) { return SkRect::MakeXYWH((r.left() - w.left()) / k, (r.top() - w.top()) / k, r.width() / k, r.height() / k); };
  const Theme& t = x.th;
  drawFrost(c, g.pic, own(g.at), own(p), windowCorner(), t.light ? mix(t.panel, deep(t), 0.85f) : pageC(0xff12151f), t.light ? WinGlass::kLightTint : WinGlass::kTint, 1, WinGlass::kVivid);
}

}  // namespace fn::ui
