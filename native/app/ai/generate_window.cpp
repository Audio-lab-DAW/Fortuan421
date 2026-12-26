// Fortuan Native: the Generate window (old app: tasks GNX, GNC, GNM; its look: Ilja's picks of 26 Dec 2026, LY2 KD2 DR1 CT3
// TK1 PC0 BT3). A wide window under the notes. At the left what to make (Drums, Bass, Melody, Chords, Follow, Edit), its style,
// sound and key, the steps and the takes; at the right a pad for busy and loose, the settings one reaches for most, and More.
// It works on the clip in the note editor, or on a new clip of the selected track. It is live: every change goes into the clip
// at once and is heard in its loop. Apply keeps it and closes the window; closing without Apply puts the clip back. All of it
// is one undo step. What is made: gen_maker.h. The window's own controls: gen_parts.h.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>

#include "core/ui/win_tab.h"
#include "ai/ai.h"
#include "ai/gen_maker.h"
#include "ai/gen_parts.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fs = std::filesystem;

namespace fn::ai {

struct GenMemory {
  gen::State s;
  bool started = false;
  std::optional<gen::Key> key;          // picked in the window
  std::string hearing;                  // what is being listened to, the clip as text
  std::map<std::string, gen::Heard> heard;
  // every kind keeps its own sound and its own takes
  struct Of { std::string role, mine, genre; std::vector<gen::State> takes; int take = 0; };
  Of of[gen::kKinds];
  gen::Kind made = gen::Drums;          // the kind before Edit
  std::string takesFor;                 // the clip the takes belong to
  uint32_t seed = 1;
};

namespace {
using frame::Json;
using ui::Button;
using ui::Label;
using ui::View;

constexpr float kW = 1000, kLeft = 512, kRight = 448, kCell = 220;
constexpr size_t kTakes = 50;
constexpr const char* kMore = "generate.more";
constexpr const char* kPresets = "generate.presets";
const char* const kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

std::string pct(int v) { return std::to_string(v) + "%"; }
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string count(size_t n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }

class GenerateWindow : public ui::Box {
 public:
  explicit GenerateWindow(AiServices& ai) : Box(Box::Panel2, 8, true), fAi(ai), fMem(*ai.genMemory), S(ai.genMemory->s) {
    width(kW).padding(12).gap(8);
    outset = 14;
    winId = "Generate notes";
    noNotes = true;
    View* head = add<View>();
    head->row().alignItems(1).gap(8);
    fInto = head->add<Label>("", 1, Label::Mut);
    fInto->oneLine().grow();
    ui::WinTab* tab = ui::addWinTab(this, head, "Generate", [this] { closeMe(); });  // the pill every window has
    tab->shut->tip = "Close without keeping: the clip goes back as it was. Apply keeps";

    View* body = add<View>();
    body->row().gap(16);
    View* left = body->add<View>();
    left->width(kLeft).gap(8);
    View* right = body->add<View>();
    right->width(kRight).gap(8);

    View* pick = left->add<View>();
    pick->row().gap(6).wrap();
    auto drop = [&](const char* name, const char* tip, std::function<void()> open) {
      auto* d = pick->add<parts::Drop>(name, std::move(open));
      YGNodeStyleSetFlexGrow(d->node(), 1);
      d->tip = tip;
      return d;
    };
    fKindD = drop("Make", "Drums, bass, a melody or chords; Follow listens to another clip; Edit changes the notes that are there", [this] { kindMenu(); });
    fGenre = drop("Style", "The style: it sets everything below", [this] { genreMenu(); });
    fRole = drop("Sound", "What it is for, and your own presets", [this] { roleMenu(); });
    fKey = drop("Key", "The key: the note editor's, until you pick one here", [this] { keyMenu(); });

    for (int k = 0; k < gen::kKinds; ++k) {
      fLeft[k] = left->add<View>();
      fLeft[k]->gap(k == gen::Edit ? 8 : 2);
    }
    fTakeRow = left->add<View>();
    fTakeRow->row().gap(6).alignItems(1);
    fPrev = fTakeRow->add<Button>("◀", [this] { go(-1); });
    fPrev->tip = "The take before";
    fTake = fTakeRow->add<Label>("", 1, Label::Lab);
    fTake->oneLine().center().width(84);
    fNext = fTakeRow->add<Button>("▶", [this] { go(1); });
    fNext->tip = "The next take";
    fTakeRow->add<Button>("New take", [this] { newTake(); })->tip = "Another one with the same settings. The takes before it are kept, and so are drums you set by hand";
    fTakeRow->add<View>()->grow();
    fBarsLab = fTakeRow->add<Label>("Bars", 2, Label::Lab);
    fBars = fTakeRow->add<ui::NumberField>(4, 1, 64, "", 0);
    fBars->step = 1;
    fBars->onChange = [this](double) {
      if (fLive && fMade) cancel();  // the new clip is made again in the new length
      changed();
    };
    fInfo = left->add<Label>("", 1, Label::Mut);
    fFound = left->add<Label>("", 1, Label::Lab);

    fPad = right->add<parts::BusyPad>([this](float x, float y) {
      if (x != fPadX) gen::setBusy(S, x);
      if (y != fPadY) gen::setLoose(S, y);
      fPadX = x;
      fPadY = y;
      fPadB = gen::busy(S);
      fPadL = gen::loose(S);
      changed();
    });
    fPad->tip = "One hand for both: how much it plays, and how loosely";
    for (int k = 0; k < gen::kKinds; ++k) {
      fMain[k] = right->add<View>();
      fMain[k]->gap(8);
    }
    fMoreB = right->add<Button>("", [this] { fAi.frame.prefs.set(kMore, !fAi.frame.prefs.flag(kMore)); controls(); });
    fMoreB->quiet = true;
    fMoreB->alignSelf(0);
    for (int k = 0; k < gen::kKinds; ++k) {
      fRest[k] = right->add<View>();
      fRest[k]->gap(8);
    }
    pageDrums();
    pageBass();
    pageMelody();
    pageChords();
    pageFollow();
    pageEdit();

    fNameRow = add<View>();
    fNameRow->row().gap(6).alignItems(1);
    fName = fNameRow->add<ui::TextField>("", "Name of your preset", 260);
    fName->grow();
    fName->onEnter = [this](const std::string&) { savePreset(); };
    fNameRow->add<Button>("Save", [this] { savePreset(); });
    fNameRow->add<Button>("Cancel", [this] { fNameRow->setHidden(true); });
    fNameRow->setHidden(true);

    View* foot = add<View>();
    foot->row().gap(6).alignItems(1);
    fPlay = foot->add<Button>("▶ Play", [this] { fSound ? halt() : listen(); });
    fPlay->tip = "Start or stop the sound. Your changes stay in the clip until you apply or close";
    View* ab = foot->add<View>();
    ab->row().gap(1);
    fBeforeB = ab->add<Button>("Before", [this] { compare(true); });
    fBeforeB->tip = "Hear the clip as it was";
    fAfterB = ab->add<Button>("After", [this] { compare(false); });
    fAfterB->tip = "Hear it with what is made here";
    fAdd = foot->add<parts::Tick>("Keep my notes", [this](bool on) { S.add = on; changed(); });
    fAdd->tip = "Adds to the notes of the clip instead of replacing them";
    foot->add<View>()->grow();
    fFile = foot->add<Button>("⋯", [this] { fileMenu(); });
    fFile->tip = "Save a MIDI file, your own presets, Start me a loop";
    foot->add<Button>("Cancel", [this] { closeMe(); })->tip = "Close: the clip goes back as it was";
    Button* ok = foot->add<Button>("Apply", [this] { keep(); });
    ok->tip = "Keep the notes and close the window. One undo takes them back";
    ok->setOn(true);
    repaint();
  }
  std::string describe() const override { return "generate"; }
  bool key(const KeyEvent& e) override {
    if (e.key != fn::Key::Escape) return false;
    closeMe();
    return true;
  }
  void wake(double at) override {
    if (fDirty && at >= fApplyAt - 1e-4) push();
    if (fSound) {  // stopped with the song's own Stop: it stays stopped until Play
      if (fAi.bridge.playing && fAi.bridge.playing()) fHeard = true;
      else if (fHeard) { fSound = false; fMuted = true; controls(); }
    }
    if (fDirty) wakeAt(fApplyAt);
    else if (fSound) wakeAt(at + .25);
  }
  void hoverWithin(bool in) override {  // another clip was opened meanwhile
    if (!in) return;
    follow();
    if (!fLive && fAi.bridge.openClip && fAi.bridge.openClip() != fClip) repaint();
  }
  ~GenerateWindow() override {
    if (fAlive.expired()) return;  // the app is closing, its services went first
    if (fAi.generateView == this) fAi.generateView = nullptr;  // the next window may get this address
    // closed by somebody else, without closeMe(): the clip still goes back, once the frame that frees this window is over
    if (fLive) fAi.work([back = putBack()](Jobs::Cancel) -> std::function<void()> { return back; });
  }
  void closeMe() {
    cancel();
    if (window()) window()->closeLayer(this);
  }
  // the clip in the note editor changed or the window was asked for again: looking writes nothing
  void repaint() { changed(false); }

 private:
  using Options = std::vector<std::pair<std::string, std::string>>;

  // ---------------------------------------------------------------- controls
  View* grid(View* to) {
    View* g = to->add<View>();
    g->row().gap(8).wrap();
    return g;
  }
  View* slider(View* g, const char* name, const char* tip, std::function<double()> get, std::function<void(double)> set, std::function<std::string()> text) {
    // the roomy slider of the universal controls: the name and the number stand inside the bar
    View* r = g->add<View>();
    r->row().alignItems(1);
    r->width(kCell).height(24);
    auto* s = r->add<ui::Slider>(140);
    s->setLook(ui::Slider::Flat, name);
    s->grow();
    s->tip = tip;
    s->onChange = [this, set](float f) { set(f); changed(); };
    fSync.push_back([s, get, text] {
      if (!s->dragging()) s->setValue((float)std::clamp(get(), 0.0, 1.0));
      s->setRead(text());
    });
    fRests.push_back([s, get] { s->defaultValue = (float)std::clamp(get(), 0.0, 1.0); });
    fNewest = s;
    return r;
  }
  View* whole(View* g, const char* name, const char* tip, std::function<int&()> v, std::function<int()> lo, std::function<int()> hi, std::function<std::string(int)> text) {
    return slider(g, name, tip, [=] { const int a = lo(), b = hi(); return b > a ? double(v() - a) / (b - a) : 0.0; },
                  [=](double f) { v() = (int)std::lround(lo() + f * (hi() - lo())); }, [=] { return text(v()); });
  }
  View* whole(View* g, const char* name, const char* tip, std::function<int&()> v, int lo, int hi, std::function<std::string(int)> text) {
    return whole(g, name, tip, v, [lo] { return lo; }, [hi] { return hi; }, text);
  }
  // the far right end is as long as it can be: until the next note
  View* length(View* g, std::function<double&()> v, std::function<double()> res, std::function<bool*()> tie, const char* longest = "Until the next") {
    constexpr double kEnd = .95;
    auto at = [=] { bool* t = tie(); const double f = gen::lenTo(v(), res()); return (t && *t) || (!t && f > .999) ? 1.0 : std::min(f, 1.0) * kEnd; };
    return slider(g, "Note length", "From a twentieth of a step; at the right end each note lasts until the next one", at,
                  [=](double f) {
                    const bool end = f > (1 + kEnd) / 2;
                    if (bool* t = tie()) *t = end;
                    if (!end || !tie()) v() = gen::lenFrom(end ? 1 : f / kEnd, res());
                  },
                  [=] { const std::string t = gen::lenText(v(), res()); return at() > .999 ? std::string(longest) : t.back() == '%' ? t + " of a step" : t; });
  }
  View* choice(View* g, const char* name, const char* tip, std::function<Options()> opts, std::function<std::string()> get, std::function<void(const std::string&)> set) {
    auto* b = g->add<parts::Drop>(name, nullptr);
    b->width(kCell);
    b->tip = tip;
    b->onClick = [this, b, opts, get, set] {
      std::vector<ui::MenuItem> items;
      for (auto& [id, l] : opts()) {
        ui::MenuItem m;
        m.label = l;
        m.check = true;
        m.checked = id == get();
        m.run = [this, set, id = id] { set(id); changed(); };
        items.push_back(std::move(m));
      }
      menu(b, std::move(items));
    };
    fSync.push_back([b, opts, get] {
      std::string t = "Choose…";
      for (auto& [id, l] : opts()) if (id == get()) t = l;
      b->setText(t);
    });
    return b;
  }
  View* choice(View* g, const char* name, const char* tip, Options opts, std::function<std::string&()> v) {
    return choice(g, name, tip, [opts] { return opts; }, [v] { return v(); }, [v](const std::string& id) { v() = id; });
  }
  View* number(View* g, const char* name, const char* tip, std::vector<std::pair<double, std::string>> opts, std::function<double&()> v) {
    Options o;
    for (auto& x : opts) o.push_back({std::to_string(x.first), x.second});
    return choice(g, name, tip, [o] { return o; },
                  [opts, v] { for (auto& x : opts) if (std::fabs(x.first - v()) < 1e-6) return std::to_string(x.first); return std::string(); },
                  [opts, v](const std::string& id) { for (auto& x : opts) if (std::to_string(x.first) == id) v() = x.first; });
  }
  View* onOff(View* g, const char* name, const char* tip, std::function<bool&()> v) {
    auto* t = g->add<parts::Tick>(name, [this, v](bool on) { v() = on; changed(); });
    t->width(kCell);
    t->tip = tip;
    fSync.push_back([t, v] { t->set(v()); });
    return t;
  }
  void menu(Button* b, std::vector<ui::MenuItem> items) {
    if (!items.empty() && window()) ui::openMenu(*window(), std::move(items), {b->winRect().left(), b->winRect().bottom()});
  }
  static std::vector<std::pair<double, std::string>> stepSizes() { return {{1, "1/4"}, {.5, "1/8"}, {1 / 3.0, "1/8 triplet"}, {.25, "1/16"}, {1 / 6.0, "1/16 triplet"}, {.125, "1/32"}}; }
  static std::vector<std::pair<double, std::string>> chordBars() { return {{.5, "Half a bar"}, {1, "1 bar"}, {2, "2 bars"}}; }

  // ---------------------------------------------------------------- the pages
  // for sliders of the whole kit: set in every drum
  template <class F> void every(F f) { for (auto& e : S.kit) f(e); }
  void rows(View* g, std::function<gen::Eu&()> E) {  // the settings a drum and a bass share
    slider(g, "Steps", "How many steps one round has", [E] { return (E().steps - 2) / 30.0; }, [E](double f) { gen::setSteps(E(), 2 + (int)std::lround(f * 30)); }, [E] { return std::to_string(E().steps); });
    slider(g, "Turn", "Moves the pattern along the steps", [E] { return E().steps > 1 ? (double)E().rot / (E().steps - 1) : 0.0; }, [E](double f) { gen::setTurn(E(), (int)std::lround(f * (E().steps - 1))); }, [E] { return std::to_string(E().rot); });
    number(g, "Step size", "How long one step is", stepSizes(), [E]() -> double& { return E().res; });
    choice(g, "Loudness", "Which hits are loud", {{"first", "First hit louder"}, {"beat", "Beats louder"}, {"ramp", "Rising"}, {"rand", "Random"}, {"flat", "All the same"}}, [E]() -> std::string& { return E().vel; });
    whole(g, "Chance", "How often a hit really plays", [E]() -> int& { return E().prob; }, 0, 100, pct);
    whole(g, "Rolls", "How often a hit becomes a quick roll", [E]() -> int& { return E().rat; }, 0, 100, pct);
    whole(g, "Note", "The key it plays", [E]() -> int& { return E().pitch; }, 12, 96, [](int v) { return pr::noteName(v); });
  }
  void hits(View* g, std::function<gen::Eu&()> E, float width, std::function<void()> first = {}) {
    View* r = slider(g, "Hits", "How many of the steps sound, spread as evenly as they can be", [E] { return E().steps > 0 ? (double)E().hits / E().steps : 0.0; },
                     [E, first](double f) { if (first) first(); gen::setHits(E(), (int)std::lround(f * E().steps)); }, [E] { return std::to_string(E().hits); });
    r->width(width);
  }
  static double perBeat(const gen::Eu& e) { return e.res > 0 ? 1 / e.res : 4; }
  void pageDrums() {
    for (int i = 0; i < 5; ++i) {
      auto pickIt = [this, i] { S.layer = i; };
      fLayer[i] = fLeft[gen::Drums]->add<parts::LayerRow>([this, pickIt] { pickIt(); repaint(); });
      fLayer[i]->tip = "Click: its own settings at the right";
      auto* on = fLayer[i]->add<ui::Toggle>(true);
      on->tip = std::string(gen::layerName(i)) + " on or off";
      on->onChange = [this, pickIt, i](bool v) { pickIt(); S.kit[(size_t)i].on = v; S.mine.clear(); changed(); };
      fLayerName[i] = fLayer[i]->add<Label>(gen::layerName(i), 2, Label::Ink);
      fLayerName[i]->oneLine().width(58);
      auto* st = fLayer[i]->add<parts::StepRow>([this, pickIt, i](int k, bool v) { pickIt(); gen::setStep(S.kit[(size_t)i], k, v); changed(); });
      st->grow();
      hits(fLayer[i], [this, i]() -> gen::Eu& { return S.kit[(size_t)i]; }, 92, pickIt);
      fSync.push_back([this, i, on, st] {
        const gen::Eu& e = S.kit[(size_t)i];
        on->setOn(e.on, false);
        st->show(gen::pattern(e), perBeat(e), e.on);
        fLayer[i]->setPicked(S.layer == i);
        fLayerName[i]->setRole(e.on ? Label::Ink : Label::Dis);
      });
    }
    auto L = [this]() -> gen::Eu& { return S.kit[(size_t)S.layer]; };
    View* m = grid(fMain[gen::Drums]);
    slider(m, "Accent", "How much louder the loud hits of all drums are", [this] { return S.kit[0].acc / 100.0; }, [this](double f) { every([&](gen::Eu& e) { e.acc = (int)std::lround(f * 100); }); }, [this] { return pct(S.kit[0].acc); });
    length(m, [L]() -> double& { return L().len; }, [L] { return L().res; }, [L] { return &L().tie; });
    fSync.push_back([this, s = fNewest, was = std::string()]() mutable {
      const std::string n = std::string(gen::layerName(S.layer)) + " length";
      if (n != was) s->setLook(ui::Slider::Flat, was = n);
    });
    View* r = fRest[gen::Drums];
    View* all = grid(r);
    slider(all, "Swing", "Delays every second step of all drums; 50% is straight", [this] { return (S.kit[0].swing - 50) / 25.0; }, [this](double f) { every([&](gen::Eu& e) { e.swing = 50 + (int)std::lround(f * 25); }); }, [this] { return pct(S.kit[0].swing); });
    looseSlider(all);
    fOnly = r->add<Label>("", 1, Label::Lab);
    rows(grid(r), L);
  }
  void looseSlider(View* g) {
    slider(g, "Loose timing", "Small random shifts in timing and loudness", [this] { return gen::loose(S); }, [this](double f) { gen::setLoose(S, f); }, [this] { return pct((int)std::lround(gen::loose(S) * 100)); });
  }
  void pageBass() {
    auto E = [this]() -> gen::Eu& { return S.eu; };
    auto* st = fLeft[gen::Bass]->add<parts::StepRow>([this](int k, bool v) { gen::setStep(S.eu, k, v); changed(); });
    st->height(30);
    fSync.push_back([this, st] { st->show(gen::pattern(S.eu), perBeat(S.eu), true); });
    View* m = grid(fMain[gen::Bass]);
    hits(m, E, kCell);
    length(m, [E]() -> double& { return E().len; }, [E] { return E().res; }, [E] { return &E().tie; });
    choice(m, "Movement", "Where the bass jumps to", {{"root", "Stays on the root"}, {"oct", "Octave jumps"}, {"fifth", "Root and fifth"}}, [E]() -> std::string& { return E().bmove; });
    whole(m, "Swing", "Delays every second step; 50% is straight", [E]() -> int& { return E().swing; }, 50, 75, pct);
    View* r = grid(fRest[gen::Bass]);
    looseSlider(r);
    whole(r, "Accent", "How much louder the loud hits are", [E]() -> int& { return E().acc; }, 0, 100, pct);
    rows(r, E);
    onOff(r, "Follow the chords", "Plays the root of the chord at that moment", [E]() -> bool& { return E().fol; });
  }
  void pageMelody() {
    auto M = [this]() -> gen::Me& { return S.me; };
    View* m = grid(fMain[gen::Tune]);
    whole(m, "Busy", "How many notes", [M]() -> int& { return M().dens; }, 5, 100, pct);
    constexpr int lo = 24, span = 84;
    auto* e = m->add<parts::Ends>("Range", [this, M](float a, float b) {
      const int l = lo + (int)std::lround(a * span), h = lo + (int)std::lround(b * span);
      if (l == M().lo && h == M().hi) return;
      if (l != M().lo && h != M().hi) { M().lo = l; M().hi = h; }
      else if (l != M().lo) M().lo = std::min(l, M().hi - 5);
      else M().hi = std::max(h, M().lo + 5);
      changed();
    });
    e->step = 1.f / span;
    e->width(kCell);
    e->tip = "The lowest and the highest note";
    fSync.push_back([M, e] { e->show((float)(M().lo - lo) / span, (float)(M().hi - lo) / span, pr::noteName(M().lo) + " to " + pr::noteName(M().hi)); });
    choice(m, "Form", "Which bars repeat", {{"AABA", "A A B A"}, {"ABAB", "A B A B"}, {"AAAA", "One bar repeats"}, {"free", "Free, no repeats"}}, [M]() -> std::string& { return M().form; });
    length(m, [M]() -> double& { return M().len; }, [M] { return M().res; }, [] { return (bool*)nullptr; });
    View* r = grid(fRest[gen::Tune]);
    whole(r, "Largest step", "How far the melody may move at once, in notes of the key", [M]() -> int& { return M().leap; }, 1, 8, [](int v) { return std::to_string(v); });
    number(r, "Step size", "How long one step is", stepSizes(), [M]() -> double& { return M().res; });
    whole(r, "Swing", "Delays every second step; 50% is straight", [M]() -> int& { return M().swing; }, 50, 75, pct);
    looseSlider(r);
    onOff(r, "Follow the chords", "Notes on the beat belong to the chord at that moment", [M]() -> bool& { return M().fol; });
  }
  void pageChords() {
    auto C = [this]() -> gen::Ch& { return S.ch; };
    View* g = grid(fMain[gen::Harmony]);
    choice(g, "Progression", "The chords and their order", [this] {
      Options o = {{"g0", S.genre + " 1"}, {"g1", S.genre + " 2"}};
      for (auto& c : gen::classics()) o.push_back({std::string("c:") + c.id, c.name});
      if (!fT.lane.empty()) o.push_back({"track", "The song's chord lane"});
      if (!fT.set.empty()) o.push_back({"set", "The Chord Match set"});
      return o;
    }, [C] { return C().prog; }, [C](const std::string& id) { C().prog = id; });
    choice(g, "Rhythm", "How the chords are played", {{"whole", "Held"}, {"push", "Held, a bit early"}, {"stab", "Off-beat stabs"}, {"strum", "Strummed"}, {"arp", "Arpeggio"}, {"euclid", "On the bass's steps"}}, [C]() -> std::string& { return C().rh; });
    choice(g, "Colour", "Notes added to the plain chords", {{"tri", "Plain"}, {"7", "Sevenths"}, {"9", "Ninths"}, {"sus2", "Sus 2"}, {"sus4", "Sus 4"}}, [C]() -> std::string& { return C().ext; });
    whole(g, "Height", "Around which note the chords sit", [C]() -> int& { return C().oct; }, 36, 84, [](int v) { return pr::noteName(v); });
    g = grid(fRest[gen::Harmony]);
    choice(g, "Voicing", "How the notes of a chord are laid out", {{"lead", "Smooth changes"}, {"close", "Close"}, {"drop2", "Open (drop 2)"}, {"spread", "Wide"}}, [C]() -> std::string& { return C().voi; });
    number(g, "Each chord", "How long each chord lasts", chordBars(), [C]() -> double& { return C().bars; });
    looseSlider(g);
    onOff(g, "Write the song's chords", "Apply also writes the chords onto the song's chord lane, so other tracks can follow them", [C]() -> bool& { return C().song; });
    fChordLen = length(g, [C]() -> double& { return C().len; }, [] { return .25; }, [] { return (bool*)nullptr; }, "As the chord");
  }
  void pageFollow() {
    auto M = [this]() -> gen::Ma& { return S.ma; };
    View* g = grid(fMain[gen::Follow]);
    choice(g, "Listen to", "The clip to follow: vocals, a sample or notes", [this] { return sources(); }, [M] { return M().src; }, [M](const std::string& id) { M().src = id; });
    number(g, "Each chord", "How often the chord may change", chordBars(), [M]() -> double& { return M().bars; });
    g = grid(fRest[gen::Follow]);
    onOff(g, "Sevenths", "Also look for seventh chords", [M]() -> bool& { return M().q7; });
    looseSlider(g);
    onOff(g, "Write the song's chords", "Apply also writes the found chords onto the song's chord lane", [M]() -> bool& { return M().song; });
  }
  void pageEdit() {
    auto group = [&](View* to, const char* name, std::initializer_list<const char*> ids) {
      to->add<Label>(name, 1, Label::Lab);
      View* r = to->add<View>();
      r->row().gap(4).wrap();
      for (const char* id : ids)
        for (auto& c : gen::changes()) if (!std::strcmp(c.id, id)) r->add<Button>(c.name, [this, id = std::string(c.id), n = std::string(c.name)] { change(id, n); })->tip = c.tip;
      return r;
    };
    auto move = [&](View* r, const char* name, const char* tip, const char* id) { r->add<Button>(name, [this, id] { fAi.frame.cmds.run(id); })->tip = tip; };  // these have a window of their own
    View* t = group(fLeft[gen::Edit], "Time", {"rev", "dbl", "half", "left", "right", "legato", "stac"});
    move(t, "Arpeggiate...", "Selected chords become notes one after the other", "note.arpeggiate");
    move(t, "Speed up / slow down...", "A curve over the selected notes", "note.speed");
    move(t, "Flam...", "Small notes just before the selected ones", "note.flam");
    move(group(fMain[gen::Edit], "Pitch", {"up", "down", "inv", "fit"}), "Shuffle...", "The selected notes swap their pitches", "note.shufflePitch");
    group(fMain[gen::Edit], "Feel", {"swing", "hum", "ramp", "thin"});
    whole(grid(fMain[gen::Edit]), "Swing amount", "How far the Swing button moves every second sixteenth", [this]() -> int& { return fSwing; }, 50, 75, pct);
  }

  // ---------------------------------------------------------------- menus
  static const char* kindName(int k) { static const char* N[] = {"Drums", "Bass", "Melody", "Chords", "Follow", "Edit"}; return N[k]; }
  static ui::MenuItem entry(std::string name, bool on, std::function<void()> run) {
    ui::MenuItem m;
    m.label = std::move(name);
    m.check = true;
    m.checked = on;
    m.run = std::move(run);
    return m;
  }
  void kindMenu() {
    static const char* T[] = {"A kit of five drums, each with its own steps", "A bass that follows the chords", "Melodies, plucks, arpeggios and bass lines", "Chord progressions",
                              "Listens to another clip and makes something that follows its key and chords", "Changes notes that are there: the selected ones, or the whole clip"};
    std::vector<ui::MenuItem> items;
    for (int k = 0; k < gen::kKinds; ++k) {
      items.push_back(entry(kindName(k), gen::kindOf(S) == k, [this, k] { setKind((gen::Kind)k); }));
      items.back().tip = T[k];
    }
    menu(fKindD, std::move(items));
  }
  void genreMenu() {
    std::vector<ui::MenuItem> items;
    for (auto& g : genres()) {
      ui::MenuItem m;
      m.label = g.name;
      m.check = true;
      m.checked = g.name == S.genre;
      m.run = [this, n = g.name] {
        S.genre = n;
        const gen::Tab t = S.tab;
        if (t != gen::Match) gen::preset(S, fT.key);
        changed();
      };
      items.push_back(std::move(m));
    }
    menu(fGenre, std::move(items));
  }
  // what the sound of this kind is called now, and what else it could be
  static const Options& follows() { static const Options O = {{"pad", "Pad"}, {"keys", "Keys"}, {"stab", "Stabs"}, {"bass", "Bass"}, {"ctr", "Counter melody"}}; return O; }
  std::string soundName() const {
    if (!S.mine.empty()) return S.mine;
    switch (gen::kindOf(S)) {
      case gen::Follow:
        for (auto& [id, n] : follows()) if (id == S.ma.make) return n;
        return "";
      case gen::Drums: {
        int n = 0;
        std::string one;
        for (int i = 0; i < 5; ++i) if (S.kit[(size_t)i].on) { ++n; one = std::string(gen::layerName(i)) + " only"; }
        return n == 5 ? "Full kit" : n == 1 ? one : std::to_string(n) + " drums";
      }
      default:
        for (auto& r : gen::roles()) if (S.role == r.id) return r.name;
        return "";
    }
  }
  void roleMenu() {
    std::vector<ui::MenuItem> items;
    const gen::Kind k = gen::kindOf(S);
    const std::string now = S.mine.empty() ? soundName() : "";
    if (k == gen::Follow)
      for (auto& [id, n] : follows()) items.push_back(entry(n, now == n, [this, id = id] { S.ma.make = id; S.ma.dens = -1; S.mine.clear(); changed(); }));
    else if (k == gen::Drums)
      for (int only = -1; only < 5; ++only) {
        const std::string n = only < 0 ? "Full kit" : std::string(gen::layerName(only)) + " only";
        items.push_back(entry(n, now == n, [this, only] {
          for (int i = 0; i < 5; ++i) S.kit[(size_t)i].on = only < 0 || i == only;
          if (only >= 0) S.layer = only;
          S.mine.clear();
          changed();
        }));
      }
    else
      for (auto& r : gen::roles()) {
        gen::State x;
        x.tab = r.tab;
        x.role = r.id;
        if (gen::kindOf(x) == k) items.push_back(entry(r.name, now == r.name, [this, id = std::string(r.id)] { S.role = id; gen::preset(S, fT.key); changed(); }));
      }
    bool head = false;
    for (auto& p : presets().a) {
      const Json* st = p.find("state");
      if (!st || gen::kindOf(gen::fromJson(*st, gen::State())) != k) continue;
      if (!head) { ui::MenuItem m; m.label = "My presets"; m.head = head = true; items.push_back(std::move(m)); }
      const std::string n = p.get("name");
      items.push_back(entry(n, S.mine == n, [this, n] { loadPreset(n); }));
    }
    menu(fRole, std::move(items));
  }
  void fileMenu() {
    std::vector<ui::MenuItem> items;
    const bool edit = S.tab == gen::Change;
    auto put = [&](const char* name, const char* tip, std::function<void()> run) {
      ui::MenuItem m;
      m.label = name;
      m.tip = tip;
      m.run = std::move(run);
      m.disabled = edit;
      items.push_back(std::move(m));
    };
    put("Save MIDI file", "The notes as a file for another program", [this] { saveMidi(); });
    if (fAi.bridge.startLoop)
      put("Start me a loop", "Drums, bass and chords in this style and key as new tracks, looped at the playhead. One undo", [this] {
        cancel();
        MusicKey k;
        k.root = fT.key.root;
        k.minor = fT.key.minor();
        window()->notify(fAi.bridge.startLoop(S.genre, k, (int)fBars->value(), fMem.seed), 1);
        repaint();
      });
    ui::MenuItem line;
    line.label = "-";
    items.push_back(line);
    put("Save as my preset…", "Keep these settings under a name of your own, in the Sound menu", [this] {
      fName->setValue(S.mine);
      fNameRow->setHidden(false);
      window()->focus(fName);
      fName->selectAll();
    });
    const Json own = presets();
    if (!own.a.empty()) {
      ui::MenuItem mine, del;
      mine.label = "My presets";
      del.label = "Delete a preset";
      for (auto& p : own.a) {
        const std::string n = p.get("name");
        mine.kids.push_back(entry(n, S.mine == n, [this, n] { loadPreset(n); }));
        del.kids.push_back({n, [this, n] { deletePreset(n); }});
      }
      items.push_back(std::move(mine));
      items.push_back(std::move(del));
    }
    menu(fFile, std::move(items));
  }
  void keyMenu() {
    std::vector<ui::MenuItem> items;
    for (int sc : {2, 1})
      for (int i = 0; i < 12; ++i) {
        const gen::Key k{i, sc};
        ui::MenuItem m;
        m.label = keyName(k);
        m.check = true;
        m.checked = k == fT.key;
        m.run = [this, k] { fMem.key = k; changed(); };
        items.push_back(std::move(m));
      }
    menu(fKey, std::move(items));
  }
  static std::string keyName(const gen::Key& k) { return std::string(kNote[k.root]) + " " + lower(pr::scales()[(size_t)k.scale].name); }

  // ---------------------------------------------------------------- own presets
  Json presets() const { return fAi.frame.prefs.get(kPresets); }
  void savePreset() {
    std::string n = fName->value();
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n.front() == ' ') n.erase(0, 1);
    if (n.empty()) { window()->notify("Give the preset a name first.", 2); return; }
    Json one, all = Json::array();
    one.set("name", n).set("state", gen::toJson(S));
    bool put = false;
    for (auto& p : presets().a) {
      if (p.get("name") != n) all.push(p);
      else { all.push(one); put = true; }
    }
    if (!put) all.push(one);
    fAi.frame.prefs.set(kPresets, all);
    S.mine = n;
    fNameRow->setHidden(true);
    window()->notify("Saved as " + n + ", in the Sound menu.", 1);
    repaint();
  }
  void loadPreset(const std::string& n) {
    for (auto& p : presets().a)
      if (const Json* st = p.find("state"); st && p.get("name") == n) {
        remember();
        gen::State x = gen::fromJson(*st, S);
        if (x.tab == gen::Euclid && !x.isKit() && !x.isBass())  // saved when a single drum was a sound of its own
          for (int i = 0; i < 5; ++i) {
            x.kit[(size_t)i].on = x.role == gen::kLayers[i];
            if (x.kit[(size_t)i].on) { const int l = x.layer = i; x.kit[(size_t)l] = x.eu; x.kit[(size_t)l].on = true; }
          }
        if (x.tab == gen::Euclid && !x.isBass()) x.role = "kit";
        x.ma.src = S.ma.src;
        S.layer = x.layer;
        gen::copyKind(S, x);
        S.mine = n;
      }
    changed();
  }
  void deletePreset(const std::string& n) {
    Json all = Json::array();
    for (auto& p : presets().a) if (p.get("name") != n) all.push(p);
    fAi.frame.prefs.set(kPresets, all);
    if (S.mine == n) S.mine.clear();
    repaint();
  }

  // ---------------------------------------------------------------- what it works on
  song::Song* song() const { return fAi.bridge.song ? fAi.bridge.song() : nullptr; }
  const song::Clip* source(double* shift = nullptr) const {
    song::Song* s = song();
    const song::Clip* c = s && !S.ma.src.empty() ? s->anyClip(S.ma.src) : nullptr;
    if (c && shift) *shift = c->start < fT.start + fT.len && c->start + c->len > fT.start ? 0 : fT.start - c->start;  // elsewhere in the song: as if it played here
    return c;
  }
  Options sources() const {
    Options here, others;
    song::Song* s = song();
    if (!s) return here;
    for (auto& t : s->tracks)
      for (auto& c : t.clips) {
        if (c.id == fClip || (c.midi && c.notes.empty()) || (!c.midi && c.buf.empty())) continue;
        const bool now = c.start < fT.start + fT.len && c.start + c.len > fT.start;
        (now ? here : others).push_back({c.id, t.name + (c.name.empty() || c.name == t.name ? "" : ": " + c.name) + (now ? "" : ", bar " + std::to_string((int)(c.start / 4) + 1))});
      }
    for (auto& o : others) { if (here.size() >= 40) break; here.push_back(o); }
    return here;
  }
  int newTrack(song::Song& s) const {
    auto ok = [&](int t) { return t >= 0 && t < (int)s.tracks.size() && !s.tracks[(size_t)t].bus && !s.tracks[(size_t)t].group && s.tracks[(size_t)t].kind != "audio"; };
    const int t = fAi.bridge.selectedTrack ? fAi.bridge.selectedTrack() : -1;
    if (ok(t)) return t;
    for (int i = 0; i < (int)s.tracks.size(); ++i) if (ok(i)) return i;
    return -1;
  }
  void target() {
    song::Song* s = song();
    if (!fLive) {
      fClip = s && fAi.bridge.openClip ? fAi.bridge.openClip() : "";
      if (s && !fClip.empty() && !s->anyClip(fClip)) fClip.clear();
    }
    gen::Target t;
    if (const song::Clip* c = s && !fClip.empty() ? s->anyClip(fClip) : nullptr) {
      t.start = c->start;
      t.off = c->off;
      t.len = c->len;
      fSlot = [&] { std::string a, b; return s->findSlot(fClip, a, b); }();
    } else {
      fSlot = false;
      t.len = fBars->value() * 4;
      if (const int k = s ? newTrack(*s) : -1; k >= 0) {
        double end = 0;
        for (auto& c : s->tracks[(size_t)k].clips) end = std::max(end, c.start + c.len);
        t.start = std::ceil(end / 4 - 1e-9) * 4;
        const song::Clip* src = S.tab == gen::Match && !S.ma.src.empty() ? s->anyClip(S.ma.src) : nullptr;
        if (src) {  // it goes where the source plays, when there is room on the track
          bool clear = true;
          for (auto& c : s->tracks[(size_t)k].clips) clear &= c.start >= src->start + src->len - 1e-6 || c.start + c.len <= src->start + 1e-6;
          if (clear) { t.start = src->start; t.len = src->len; }
        }
      }
    }
    // the key: picked here, the note editor's, what the song's notes tell, A minor
    const auto roll = fAi.bridge.noteKey ? fAi.bridge.noteKey() : std::pair{0, 0};
    if (fMem.key) t.key = *fMem.key;
    else if (roll.second > 0) t.key = {roll.first, roll.second};
    else {
      if (!fGuessed && s) {
        std::vector<GNote> all;
        for (auto& tr : s->tracks) for (auto& c : tr.clips) for (auto& n : c.notes) all.push_back({n.s, n.l, n.p, n.v});
        if (all.size() >= 8) { const MusicKey k = matchKey(all); fGuess = {k.root, k.minor ? 2 : 1}; }
      }
      fGuessed = true;
      t.key = fGuess;
    }
    if (s) t.lane = fLive ? fLane : s->chords();
    if (fAi.bridge.chordSet) t.set = fAi.bridge.chordSet();
    fT = std::move(t);
    S.me.key = fT.key;
  }
  // the source as heard, null while it is being listened to
  const gen::Heard* hear() {
    double shift = 0;
    const song::Clip* c = source(&shift);
    if (!c) { fNote = "Pick the clip to listen to."; return nullptr; }
    song::Song* s = song();
    if (c->midi) {
      fNotesHeard = gen::hearNotes(s->clipNotes(c->id), c->start + shift, c->off, c->len);
      return &fNotesHeard;
    }
    const std::string k = std::to_string(shift) + fm::json::toText(s->clipValue(c->id));
    if (const auto i = fMem.heard.find(k); i != fMem.heard.end()) return &i->second;
    fNote = "Listening to " + (c->name.empty() ? std::string("the clip") : c->name) + "…";
    if (fMem.hearing == k || !fAi.bridge.hearClip) return nullptr;
    fMem.hearing = k;
    AiServices* ai = &fAi;
    const std::weak_ptr<GenMemory> mem = fAi.genMemory;
    const double start = c->start, len = c->len;
    auto beatAt = [tm = s->tempo, start, shift, sec = s->tempo.secOf(start)](double t) { return tm.beatOf(sec + t) + shift; };
    fAi.bridge.hearClip(c->id, [ai, mem, k, start, len, shift, beatAt](Audio a) {
      auto pcm = std::make_shared<Audio>(std::move(a));
      ai->work([ai, mem, k, start, len, shift, beatAt, pcm](Jobs::Cancel) -> std::function<void()> {
        auto h = std::make_shared<gen::Heard>(gen::hearAudio(*pcm, start + shift, len, beatAt));
        return [ai, mem, k, h] {
          const auto m = mem.lock();
          if (!m) return;
          if (m->heard.size() > 20) m->heard.clear();
          m->heard[k] = std::move(*h);
          if (m->hearing == k) m->hearing.clear();
          if (ai->generateView && ai->win.hasLayer(ai->generateView)) static_cast<GenerateWindow*>(ai->generateView)->heardNow();
        };
      });
    });
    return nullptr;
  }

  // ---------------------------------------------------------------- after every change: notes, picture, controls
  // write = a setting was changed: it goes into the clip now
  void changed(bool write = true) {
    if (write) follow();
    if (fLive && (!song() || !song()->anyClip(fClip))) {  // the clip is gone (deleted, undone)
      fLive = fOurStep = false;
      silence();
    }
    if (S.tab == gen::Match && S.ma.src.empty()) if (const auto o = sources(); !o.empty()) S.ma.src = o[0].first;
    target();
    takes(write);
    fNote.clear();
    fPut.clear();
    std::string chords;
    if (S.tab == gen::Change) fNote = fClip.empty() ? "Open a clip in the note editor to change its notes." : "";
    else {
      const gen::Heard* h = S.tab == gen::Match ? hear() : nullptr;
      fAi.generated = gen::make(S, fT, h);
      fPut = gen::laneFor(S, fT, h);
      std::vector<pr::LaneChord> names;
      if (S.tab == gen::Chords) names = fPut.empty() ? gen::chordsOf(S, fT) : fPut;
      else if (h) {
        const gen::Found f = gen::find(*h, S.ma.bars, S.ma.q7);
        names = f.chords;
        fFound->setText(f.keys.empty() ? "No notes heard in that clip." : gen::keyText(f));
      }
      for (size_t i = 0; i < names.size() && i < 16; ++i) chords += (i ? "  " : "") + pr::chordName(names[i].r, names[i].q);
      if (names.size() > 16) chords += " …";
    }
    if (S.tab == gen::Match && !fNote.empty()) fFound->setText(fNote);
    fInfo->setText(!fNote.empty() && S.tab != gen::Match ? fNote : S.tab == gen::Change ? "The selected notes, or the whole clip when none is selected" : count(fAi.generated.size(), "note") + (chords.empty() ? "" : "   " + chords));
    controls();
    if (!write || S.tab == gen::Change || !song()) return;
    if (S.tab == gen::Match && !hearing()) {  // written once the clip has been listened to
      fAwait = true;
      fDirty = false;
      return;
    }
    fAwait = false;
    fBefore = false;
    if (!fDirty) fApplyAt = std::max(now(), fLast + .06);  // not pushed back by the next change: a drag is heard as it moves
    fDirty = true;
    wakeAt(fApplyAt);
  }
  bool hearing() {
    double shift = 0;
    const song::Clip* c = source(&shift);
    return c && (c->midi || fMem.heard.count(std::to_string(shift) + fm::json::toText(song()->clipValue(c->id))));
  }
  void heardNow() { changed(fAwait); }
  // another clip was opened in the note editor: what wasn't applied to the old one goes again
  void follow() {
    if (!fLive || !fAi.bridge.openClip) return;
    const std::string open = fAi.bridge.openClip();
    if (!open.empty() && open != fClip && open != fOpenAt) cancel();
  }
  // a double-click on a control: as the style and the sound have it
  void rests() {
    const gen::Kind k = gen::kindOf(S);
    const std::string of = std::to_string(k) + S.genre + S.role + S.ma.make + std::to_string(S.layer);
    if (k == gen::Edit || of == fRestOf) return;
    fRestOf = of;
    const gen::State was = S;
    if (k == gen::Follow) { S.ma = gen::Ma(); S.ma.make = was.ma.make; }
    else { S.me.hum = S.ch.hum = 0; gen::preset(S, fT.key); }
    for (auto& f : fRests) f();
    fPad->restX = (float)gen::busy(S);
    fPad->restY = (float)gen::loose(S);
    S = was;
  }
  void controls() {
    rests();
    for (auto& f : fSync) f();
    const gen::Kind k = gen::kindOf(S);
    const bool edit = k == gen::Edit, more = fAi.frame.prefs.flag(kMore);
    for (int i = 0; i < gen::kKinds; ++i) {
      fLeft[i]->setHidden(i != k || (i != gen::Drums && i != gen::Bass && i != gen::Edit));
      fMain[i]->setHidden(i != k);
      fRest[i]->setHidden(i != k || edit || !more);
    }
    fMoreB->setHidden(edit);
    fMoreB->setText(more ? "▾ Less" : "▸ More");
    fPad->setHidden(edit);
    // the dot stays where the hand left it until a setting moved it
    const double b = gen::busy(S), l = gen::loose(S);
    if (b != fPadB) { fPadX = (float)b; fPadB = b; }
    if (l != fPadL) { fPadY = (float)l; fPadL = l; }
    fPad->show(fPadX, fPadY);
    fOnly->setText(std::string("Only for the ") + lower(gen::layerName(S.layer)) + ":");
    fChordLen->setHidden(S.ch.rh != "stab" && S.ch.rh != "strum" && S.ch.rh != "arp");
    fKindD->setText(kindName(k));
    YGNodeStyleSetFlexGrow(fKindD->node(), edit ? 0.f : 1.f);
    fGenre->setText(S.genre);
    fRole->setText(soundName());
    fKey->setText(keyName(fT.key));
    fGenre->setHidden(edit);
    fRole->setHidden(edit);
    fKey->setHidden(edit || k == gen::Drums || k == gen::Follow);  // these two have no use for it
    const auto& of = fMem.of[k];
    fTakeRow->setHidden(edit);
    fTake->setText("Take " + std::to_string(of.take + 1) + " of " + std::to_string(std::max<size_t>(1, of.takes.size())));
    fPrev->setEnabled(of.take > 0);
    fNext->setEnabled(of.take + 1 < (int)of.takes.size());
    fFound->setHidden(k != gen::Follow);
    const bool noBars = !fClip.empty() && !(fLive && fMade);
    fBars->setHidden(noBars);
    fBarsLab->setHidden(noBars);
    fPlay->setText(fSound ? "■ Stop" : "▶ Play");
    fPlay->setHidden(fSlot || !song() || !fAi.bridge.play);
    fBeforeB->setOn(!fLive || fBefore);
    fAfterB->setOn(fLive && !fBefore);
    fAdd->setHidden(edit);
    fAdd->set(S.add);
    song::Song* s = song();
    int t = -1;
    const song::Clip* c = s && !fClip.empty() ? s->anyClip(fClip, &t) : nullptr;
    fAdd->setEnabled(c && !(fLive && fMade) && (fLive ? !fOld.empty() : !c->notes.empty()));
    std::string into;
    if (c) into = "into " + (c->name.empty() ? std::string("the open clip") : c->name) + (t >= 0 && s->tracks[(size_t)t].name != c->name ? " on " + s->tracks[(size_t)t].name : "");
    else if (const int n = s ? newTrack(*s) : -1; n >= 0) into = "into a new clip on " + s->tracks[(size_t)n].name;
    fInto->setText(into + (fLive ? (fBefore ? " · as it was before" : " · not applied yet") : ""));
  }

  // ---------------------------------------------------------------- kinds and takes
  void remember() {
    if (S.tab == gen::Change) return;
    auto& o = fMem.of[gen::kindOf(S)];
    o.role = S.role;
    o.mine = S.mine;
    o.genre = S.genre;
  }
  void setKind(gen::Kind k) {
    const gen::Kind from = gen::kindOf(S);
    if (from == k) return;
    if (k == gen::Edit && fDirty) push();  // Edit works on what is in the clip
    remember();
    if (from != gen::Edit) fMem.made = from;
    static const gen::Tab T[] = {gen::Euclid, gen::Euclid, gen::Melody, gen::Chords, gen::Match, gen::Change};
    static const char* first[] = {"kit", "sub", "lead", "pad"};
    S.tab = T[k];
    if (k < gen::Follow) {
      const auto& o = fMem.of[k];
      S.role = o.role.empty() ? first[k] : o.role;
      S.mine = o.mine;
      if (o.genre != S.genre) gen::preset(S, fT.key);  // new, or the style was changed since
    } else S.mine = k == gen::Follow ? fMem.of[k].mine : "";
    changed(k != gen::Edit && (from != gen::Edit || k != fMem.made));  // back from Edit to the same kind keeps what Edit did
  }
  // keeps the takes in step with the settings; another clip starts with its own
  void takes(bool write) {
    const std::string clip = fLive && fMade ? "" : fClip;
    if (clip != fMem.takesFor && !(fMade && fMem.takesFor.empty())) for (auto& o : fMem.of) { o.takes.clear(); o.take = 0; }
    fMem.takesFor = clip;
    if (S.tab == gen::Change) return;
    auto& o = fMem.of[gen::kindOf(S)];
    if (o.takes.empty()) { o.takes.push_back(S); o.take = 0; }
    else if (write || o.take >= (int)o.takes.size()) o.takes[(size_t)(o.take = std::clamp(o.take, 0, (int)o.takes.size() - 1))] = S;
  }
  void newTake() {
    auto& o = fMem.of[gen::kindOf(S)];
    gen::vary(S, ++fMem.seed * 7919u + 13u);
    o.takes.push_back(S);
    if (o.takes.size() > kTakes) o.takes.erase(o.takes.begin());
    o.take = (int)o.takes.size() - 1;
    changed();
  }
  void go(int d) {
    auto& o = fMem.of[gen::kindOf(S)];
    const int to = o.take + d;
    if (to < 0 || to >= (int)o.takes.size()) return;
    o.take = to;
    gen::copyKind(S, o.takes[(size_t)to]);
    changed();
  }

  // ---------------------------------------------------------------- into the song
  // before the first write: what closing has to put back
  void begin(song::Song& s) {
    fMixed = fOurStep = fLooped = fMade = fBefore = false;
    fLane = s.chords();
    fLanePend.clear();
    fLoopOn = s.loopOn;
    fLoopA = s.loopA;
    fLoopB = s.loopB;
    fWas = fAi.bridge.playing && fAi.bridge.playing();
    fOpenAt = fAi.bridge.openClip ? fAi.bridge.openClip() : "";
    fOld = fClip.empty() ? std::vector<pr::Note>() : s.clipNotes(fClip);
  }
  // our undo step is still the newest: the next write joins it
  bool ours(song::Song& s) const { return fOurStep && s.store().seq() == fSeq; }
  // after our writes, `before` = the song's state ahead of them
  void wrote(song::Song& s, uint64_t before) {
    s.amendNext(false);  // a write that changed nothing leaves no flag for somebody else's edit
    if (s.store().seq() != before) { fOurStep = true; fSeq = s.store().seq(); }
    fApplied = s.clipNotes(fClip);
    fLive = true;
    if (fAi.bridge.edited) fAi.bridge.edited();
  }
  // these notes go into the clip, joined to our undo step, however often it is called
  bool put(std::vector<pr::Note> ns) {
    song::Song* s = song();
    if (!s || (!fClip.empty() && !s->anyClip(fClip))) return false;
    const uint64_t before = s->store().seq();
    bool join = ours(*s);
    if (fLive && !join) fMixed = true;  // edited meanwhile: undo alone can't take our part back any more
    if (fClip.empty()) {
      const int k = newTrack(*s);
      if (k < 0) return false;
      fClip = s->addMidiClip(k, fT.start, fT.len, "Generate");
      if (fClip.empty()) return false;
      fMade = join = true;
    }
    if (join) s->amendNext();
    s->setClipNotes(fClip, std::move(ns), false, "Generate");
    if (!s->liveOn && !fSlot && !fLooped) {
      if (join || s->store().seq() != before) s->amendNext();
      s->setLoop(true, fT.start, fT.start + fT.len);
      fLooped = true;
    }
    wrote(*s, before);
    return true;
  }
  bool apply() {
    song::Song* s = song();
    if (!s || (!fLive && fAi.generated.empty()) || (!fClip.empty() && !s->anyClip(fClip))) return false;
    if (!fLive) begin(*s);
    std::vector<pr::Note> ns;
    for (auto& n : fOld) if (S.add || n.s < fT.off - 1e-9 || n.s >= fT.off + fT.len - 1e-9) ns.push_back(n);
    const size_t own = ns.size();
    for (auto& g : fAi.generated) {
      bool there = false;  // a note of the clip's own stands there already
      for (size_t i = 0; i < own && !there; ++i) there = ns[i].p == g.p && std::fabs(ns[i].s - g.s) < 1e-3;
      if (there) continue;
      pr::Note n;
      n.s = g.s;
      n.l = g.l;
      n.p = g.p;
      n.v = g.v;
      ns.push_back(n);
    }
    if (!put(std::move(ns))) return false;
    fLanePend = fPut;
    return true;
  }
  // Before and After: the clip as it was, or with what was made; the loop goes on
  void compare(bool before) {
    if (fDirty) push();
    song::Song* s = song();
    if (!fLive) { if (!before) listen(); return; }
    if (before == fBefore || !s || !s->anyClip(fClip)) return;
    if (before) { fAfter = s->clipNotes(fClip); fBefore = put(fOld); }
    else {
      if (same(s->clipNotes(fClip), fOld)) put(fAfter);  // else edited by hand meanwhile: that stays
      fBefore = false;
    }
    controls();
  }
  static bool same(const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](auto& x, auto& y) { return x.s == y.s && x.l == y.l && x.p == y.p && x.v == y.v && x.m == y.m; });
  }
  // the change that is waiting goes in, and is heard
  void push() {
    fDirty = false;
    if (S.tab == gen::Change || !apply()) return;
    fLast = now();
    if (!fSound && !fMuted) start();
    controls();
  }
  void start() {
    song::Song* s = song();
    if (!s || fSlot || s->liveOn || !fAi.bridge.play) return;  // a live show's transport is left alone
    fAi.bridge.play(fT.start);
    fSound = true;
    fHeard = false;
    wakeAt(now() + .25);
  }
  // our own sound ends, a song that played before stays playing
  void silence() {
    if (fSound && !fWas && fAi.bridge.stop && fAi.bridge.playing && fAi.bridge.playing()) fAi.bridge.stop();
    fSound = false;
  }
  void halt() {  // the Stop button
    if (fAi.bridge.stop) fAi.bridge.stop();
    fSound = false;
    fMuted = true;
    controls();
  }
  void listen() {  // the Play button
    fMuted = false;
    if (fDirty) push();
    if (!fLive) {
      repaint();  // the open clip may be another one by now
      if (fAi.generated.empty()) { window()->notify(fNote.empty() ? "There are no notes with these settings." : fNote, 2); return; }
      if (!apply()) { window()->notify("Open a song with an instrument track first.", 2); return; }
    }
    if (!fSound) start();
    controls();
  }
  // ends our sound and puts the clip and the loop back, without this window
  std::function<void()> putBack() const {
    return [ai = &fAi, clip = fClip, old = fOld, put = fApplied, seq = fSeq, start = fT.start, step = fOurStep, mixed = fMixed, quiet = fSound && !fWas,
            looped = fLooped, on = fLoopOn, a = fLoopA, b = fLoopB] {
      SongBridge& br = ai->bridge;
      if (quiet && br.stop && br.playing && br.playing()) br.stop();
      song::Song* s = br.song ? br.song() : nullptr;
      if (!step || !s || !s->anyClip(clip)) return;
      if (!mixed && s->store().seq() == seq && br.undo) br.undo();
      else if (same(s->clipNotes(clip), put)) {  // edited elsewhere meanwhile: the old notes as a step of their own
        s->setClipNotes(clip, old, false, "Generate closed");
        if (looped && !s->liveOn && s->loopA == start) { s->amendNext(); s->setLoop(on, a, b); s->amendNext(false); }
        if (br.edited) br.edited();
      }  // else these notes were edited or undone by hand: they stay as they are
    };
  }
  // the clip as it was
  void cancel() {
    fDirty = fAwait = false;
    fBefore = false;
    if (!fLive) return;
    const auto back = putBack();
    fLive = fSound = false;
    back();
    fOurStep = false;
    repaint();
  }
  // Apply: what is in the clip stays, the loop goes back, the song's chords are written, the window closes
  void keep() {
    if (fDirty) push();
    if (fBefore) compare(false);
    if (S.tab == gen::Change && !fLive) { closeMe(); return; }
    if (fAwait && S.tab == gen::Match) { window()->notify(fNote.empty() ? "Still listening to the clip." : fNote, 2); return; }
    song::Song* s = song();
    if (!fLive) {
      repaint();
      if (fAi.generated.empty()) { window()->notify(fNote.empty() ? "There are no notes with these settings." : fNote, 2); return; }
      if (!s || (fClip.empty() && newTrack(*s) < 0)) {  // nothing to write into: a MIDI file
        const std::string what = S.genre + " " + (S.mine.empty() ? S.role : S.mine);
        window()->notify(count(fAi.generated.size(), "note") + ". " + (fAi.bridge.writeNotes ? fAi.bridge.writeNotes(fAi.generated, what) : ""), 1);
        closeMe();
        return;
      }
      if (!apply()) return;
    }
    const uint64_t before = s->store().seq();
    const bool join = ours(*s), lane = !fLanePend.empty();
    if (fLooped && !s->liveOn && (join || s->loopA == fT.start)) {
      if (join) s->amendNext();
      s->setLoop(fLoopOn, fLoopA, fLoopB);
    }
    if (lane) {
      if (join || s->store().seq() != before) s->amendNext();
      s->setChords(gen::laneWith(s->chords(), fT.start, fT.start + fT.len, fLanePend), "Generate");
    }
    s->amendNext(false);
    silence();
    fLive = fOurStep = false;
    if (fAi.bridge.edited) fAi.bridge.edited();
    if (lane && fAi.bridge.chordsChanged) fAi.bridge.chordsChanged();
    window()->notify(std::string(lane ? "Applied, with the chords on the song's chord lane" : "Applied") + ". Undo takes it back.", 1);
    closeMe();
  }
  void change(const std::string& id, const std::string& name) {
    if (fDirty) push();
    if (fBefore) compare(false);
    follow();
    if (!fLive) target();
    song::Song* s = song();
    if (!s || fClip.empty() || !s->anyClip(fClip)) { window()->notify("Open a clip in the note editor first.", 2); return; }
    auto ns = s->clipNotes(fClip);
    std::vector<int> which;
    if (fAi.bridge.selectedNotes && fAi.bridge.openClip && fAi.bridge.openClip() == fClip) which = fAi.bridge.selectedNotes();
    const int n = gen::change(ns, which, id, fT.off, fT.len, .25, fSwing, fT.key, ++fMem.seed * 31u);
    if (!n) { window()->notify("There are no notes to change.", 2); return; }
    if (!fLive) begin(*s);
    const uint64_t before = s->store().seq();
    const bool join = ours(*s);
    if (fLive && !join) fMixed = true;
    if (join) s->amendNext();
    s->setClipNotes(fClip, std::move(ns), false, name.c_str());
    wrote(*s, before);
    if (!fSound && !fMuted) start();
    repaint();
  }
  void saveMidi() {
    std::error_code ec;
    fs::create_directories(fs::u8path(fAi.dir + "/generated"), ec);
    const std::string p = fAi.dir + "/generated/" + S.role + "-" + std::to_string(fMem.seed) + ".mid";
    auto n = fAi.generated;
    for (auto& x : n) x.s -= fT.off;
    std::string err;
    const bool ok = writeMidiFile(p, n, song() ? song()->bpm : 120, err);
    window()->notify(ok ? "Saved " + p : err, ok ? 1 : 3);
  }

  AiServices& fAi;
  GenMemory& fMem;
  std::weak_ptr<GenMemory> fAlive = fAi.genMemory;
  gen::State& S;
  gen::Target fT;
  std::string fClip, fNote;                   // the clip it works on ("" = a new one)
  bool fSlot = false;                         // a clip of the launcher: no Play here
  std::vector<pr::LaneChord> fPut;            // for the song's chord lane
  gen::Heard fNotesHeard;
  gen::Key fGuess;
  bool fGuessed = false;
  int fSwing = 58;
  // live until Apply: fLive = the clip holds what isn't applied yet, fDirty = a change waits to be written
  bool fLive = false, fDirty = false, fAwait = false, fOurStep = false, fMade = false;
  bool fSound = false, fMuted = false, fHeard = false, fWas = false, fLooped = false, fLoopOn = false;
  double fLoopA = 0, fLoopB = 0, fApplyAt = 0, fLast = 0;
  std::string fOpenAt;                        // the clip that was open when it began
  uint64_t fSeq = 0;                          // the song right after our last write
  bool fMixed = false;
  bool fBefore = false;                       // Before is pressed: the clip holds fOld for now, fAfter waits
  std::vector<pr::Note> fOld, fApplied, fAfter;
  std::vector<pr::LaneChord> fLane, fLanePend;

  std::vector<std::function<void()>> fSync, fRests;  // what the controls show; where a double-click puts them
  std::string fRestOf;
  ui::Slider* fNewest = nullptr;               // the slider made last (while the window is built)
  Button *fGenre = nullptr, *fRole = nullptr, *fKey = nullptr, *fKindD = nullptr, *fPlay = nullptr, *fPrev = nullptr, *fNext = nullptr,
         *fMoreB = nullptr, *fBeforeB = nullptr, *fAfterB = nullptr, *fFile = nullptr;
  parts::Tick* fAdd = nullptr;
  parts::BusyPad* fPad = nullptr;
  float fPadX = -1, fPadY = -1;
  double fPadB = -1, fPadL = -1;
  parts::LayerRow* fLayer[5]{};
  Label* fLayerName[5]{};
  View *fLeft[gen::kKinds]{}, *fMain[gen::kKinds]{}, *fRest[gen::kKinds]{}, *fTakeRow = nullptr, *fChordLen = nullptr, *fNameRow = nullptr;
  Label *fInto = nullptr, *fInfo = nullptr, *fFound = nullptr, *fBarsLab = nullptr, *fTake = nullptr, *fOnly = nullptr;
  ui::NumberField* fBars = nullptr;
  ui::TextField* fName = nullptr;
};
}  // namespace

View* AiServices::openGenerate() {
  if (generateView && win.hasLayer(generateView)) {
    win.raise(generateView);
    static_cast<GenerateWindow*>(generateView)->repaint();
    return generateView;
  }
  frame.prefs.define(kPresets, Json::array());
  frame.prefs.define(kMore, Json(false));
  if (!genMemory) genMemory = std::make_shared<GenMemory>();
  if (!genMemory->started) { genMemory->s = gen::fresh({}); genMemory->started = true; }
  genMemory->s.add = false;  // asked for each time
  // under the notes, so they can be seen; over them where there is more room; the window keeps it on the screen
  const SkSize all = win.size();
  const SkRect notes = bridge.notesRect ? bridge.notesRect() : SkRect::MakeEmpty();
  constexpr float kTall = 440;  // with More open
  SkPoint at{(all.width() - kW) / 2, all.height()};
  if (!notes.isEmpty()) {
    at = {notes.centerX() - kW / 2, notes.bottom() + 6};
    if (all.height() - notes.bottom() < 300 && notes.top() > kTall + 40) at.fY = notes.top() - kTall - 6;
  }
  return generateView = win.openLayer(std::make_unique<GenerateWindow>(*this), at, false, false);
}

}  // namespace fn::ai
