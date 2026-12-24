// Fortuan Native: the Generate window (old app: tasks GNX, GNC, GNM). Tabs Euclid, Melody, Chords, Match and Change; genre and
// instrument set everything up, own presets keep a setting. It works on the clip in the note editor, or on a new clip of the
// selected track. Play puts the notes into the clip as one undo step and loops it; every change is heard in place, Generate
// keeps the notes and Stop (or closing the window) puts the clip back. What is made: gen_maker.h.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <map>
#include <optional>

#include "core/ui/win_tab.h"
#include "ai/ai.h"
#include "ai/gen_maker.h"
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
};

namespace {
using frame::Json;
using ui::Button;
using ui::Label;
using ui::View;

constexpr float kW = 660, kCell = 312;
constexpr const char* kPresets = "generate.presets";
const char* const kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

std::string pct(int v) { return std::to_string(v) + "%"; }
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string count(size_t n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }

// the notes that would be written, with bar lines
class Picture : public View {
 public:
  Picture() { height(112); }
  void set(std::vector<GNote> n, double from, double len) { fN = std::move(n); fA = from; fL = std::max(1.0, len); invalidate(); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(4), ui::ctlCorner(4)), p);
    const float w = bounds().width() - 8, h = bounds().height() - 10;
    auto at = [&](double b) { return 4 + float((b - fA) / fL) * w; };
    const double every = fL > 64 ? 16 : fL > 16 ? 4 : 1;
    for (double b = 0; b < fL; b += every) {
      p.setColor(std::fmod(b, 4) == 0 ? 0x30ffffff : 0x14ffffff);
      c->drawRect(SkRect::MakeXYWH(at(fA + b), 3, 1, h + 4), p);
    }
    if (fN.empty()) return;
    int lo = 127, hi = 0;
    for (auto& n : fN) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    const float row = std::min(10.f, h / float(hi - lo + 1)), top = 5 + (h - row * float(hi - lo + 1)) / 2;
    for (auto& n : fN) {
      p.setColor(x.th.accent);
      p.setAlphaf(.4f + .6f * (float)n.v);
      const float a = at(n.s);
      c->drawRect(SkRect::MakeXYWH(a, top + float(hi - n.p) * row, std::max(2.f, at(n.s + n.l) - a - 1), std::max(1.5f, row - 1)), p);
    }
  }
  std::string describe() const override { return "notes"; }

 private:
  std::vector<GNote> fN;
  double fA = 0, fL = 16;
};

// one round of the Euclid steps
class Steps : public View {
 public:
  Steps() { height(22); }
  void set(std::vector<bool> v) { if (v != fV) { fV = std::move(v); invalidate(); } }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    if (fV.empty()) return;
    SkPaint p;
    p.setAntiAlias(true);
    const float w = bounds().width() / (float)fV.size();
    for (size_t i = 0; i < fV.size(); ++i) {
      p.setColor(fV[i] ? x.th.accent : x.th.display);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH((float)i * w + 1, 2, w - 2, bounds().height() - 4), ui::ctlCorner(3), ui::ctlCorner(3)), p);
    }
  }
  std::string describe() const override { return "steps"; }

 private:
  std::vector<bool> fV;
};

class GenerateWindow : public ui::Box {
 public:
  explicit GenerateWindow(AiServices& ai) : Box(Box::Panel2, 8, true), fAi(ai), fMem(*ai.genMemory), S(ai.genMemory->s) {
    width(kW).padding(12).gap(8);
    outset = 14;
    winId = "Generate";
    View* head = add<View>();
    head->row().alignItems(1).gap(8);
    fInto = head->add<Label>("", 1, Label::Mut);
    fInto->oneLine().grow();
    ui::WinTab* tab = ui::addWinTab(this, head, "Generate", [this] { closeMe(); });  // the pill every window has
    tab->shut->tip = "Close. What Play put into the clip goes again; Generate keeps it";

    View* tabs = add<View>();
    tabs->row().gap(4);
    static const char* T[] = {"Euclid", "Melody", "Chords", "Match", "Change"};
    static const char* TT[] = {"Drums and basses: hits spread evenly over the steps", "Melodies, plucks, arpeggios and bass lines", "Chord progressions",
                               "Listens to another clip and makes something that follows its key and chords", "Changes notes that are there: the selected ones, or the whole clip"};
    for (int i = 0; i < 5; ++i) {
      fTabs[i] = tabs->add<Button>(T[i], [this, i] { setTab(i); });
      fTabs[i]->tip = TT[i];
      fTabs[i]->grow();
    }
    View* pick = add<View>();
    pick->row().gap(6).alignItems(1).wrap();
    fGenre = pick->add<Button>("", [this] { genreMenu(); });
    fRole = pick->add<Button>("", [this] { roleMenu(); });
    fKey = pick->add<Button>("", [this] { keyMenu(); });
    fKey->tip = "The key: the note editor's, until you pick one here";
    fBarsLab = pick->add<Label>("Bars", 2, Label::Lab);
    fBars = pick->add<ui::NumberField>(4, 1, 64, "", 0);
    fBars->step = 1;
    fBars->onChange = [this](double) { changed(); };

    fPic = add<Picture>();
    fInfo = add<Label>("", 1, Label::Mut);
    pageEuclid();
    pageMelody();
    pageChords();
    pageMatch();
    pageChange();

    fNameRow = add<View>();
    fNameRow->row().gap(6).alignItems(1);
    fName = fNameRow->add<ui::TextField>("", "Name of your preset", 260);
    fName->grow();
    fName->onEnter = [this](const std::string&) { savePreset(); };
    fNameRow->add<Button>("Save", [this] { savePreset(); });
    fNameRow->add<Button>("Cancel", [this] { fNameRow->setHidden(true); });
    fNameRow->setHidden(true);

    fBottom = add<View>();
    fBottom->row().gap(6).alignItems(1);
    fPlay = fBottom->add<Button>("▶ Play", [this] { fPreview ? cancel() : preview(); });
    fPlay->tip = "Hear it in the song before you keep it. Every change is heard at once; Stop puts the clip back";
    fBottom->add<Button>("Variation", [this] { gen::vary(S, ++fSeed * 7919u + 13u); changed(); })->tip = "A new take with the same settings";
    fBottom->add<Button>("Save preset", [this] {
      fName->setValue(S.mine);
      fNameRow->setHidden(false);
      window()->focus(fName);
      fName->selectAll();
    })->tip = "Keep these settings under a name of your own, in the instrument menu";
    fBottom->add<View>()->grow();
    fBottom->add<Button>("Save MIDI file", [this] { saveMidi(); });
    if (fAi.bridge.startLoop) {
      Button* b = fBottom->add<Button>("Start me a loop", [this] {
        cancel();
        MusicKey k;
        k.root = fT.key.root;
        k.minor = fT.key.minor();
        window()->notify(fAi.bridge.startLoop(S.genre, k, (int)fBars->value(), fSeed), 1);
        changed();
      });
      b->tip = "Drums, bass and chords in this genre and key as new tracks, looped at the playhead. One undo";
    }
    fKeep = fBottom->add<Button>("Generate", [this] { keep(); });
    fKeep->tip = "Write the notes into the clip. One undo takes them back";
    refresh();
  }
  std::string describe() const override { return "generate"; }
  bool key(const KeyEvent& e) override {
    if (e.key != fn::Key::Escape) return false;
    closeMe();
    return true;
  }
  void wake(double now) override {
    if (fApplyAt > 0 && now >= fApplyAt - 1e-4) {
      fApplyAt = 0;
      if (fPreview) apply("Generate");
    }
    if (!fPreview) return;
    // stopped with the song's own Stop: the clip goes back too
    const bool on = fAi.bridge.playing && fAi.bridge.playing();
    if (on) fHeard = true;
    else if (fHeard) { cancel(); return; }
    wakeAt(fApplyAt > 0 ? std::min(fApplyAt, now + .25) : now + .25);
  }
  void hoverWithin(bool in) override {  // another clip was opened meanwhile
    if (in && !fPreview && fAi.bridge.openClip && fAi.bridge.openClip() != fClip) changed();
  }
  ~GenerateWindow() override { if (fAi.generateView == this) fAi.generateView = nullptr; }  // the next window may get this address
  void closeMe() {
    cancel();
    if (window()) window()->closeLayer(this);
  }
  // the clip in the note editor changed or the window was asked for again
  void refresh() {
    changed();
  }

 private:
  using Options = std::vector<std::pair<std::string, std::string>>;

  // ---------------------------------------------------------------- controls
  View* page(int tab) {
    View* v = add<View>();
    v->gap(6);
    fPages[tab] = v;
    return v;
  }
  View* grid(View* to) {
    View* g = to->add<View>();
    g->row().gap(8).wrap();
    return g;
  }
  View* cell(View* g, const char* name) {
    View* r = g->add<View>();
    r->row().alignItems(1).gap(6);
    r->width(kCell).height(24);
    r->add<Label>(name, 1, Label::Lab)->oneLine().width(92);
    return r;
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
    return r;
  }
  View* whole(View* g, const char* name, const char* tip, std::function<int&()> v, std::function<int()> lo, std::function<int()> hi, std::function<std::string(int)> text) {
    return slider(g, name, tip, [=] { const int a = lo(), b = hi(); return b > a ? double(v() - a) / (b - a) : 0.0; },
                  [=](double f) { v() = (int)std::lround(lo() + f * (hi() - lo())); }, [=] { return text(v()); });
  }
  View* whole(View* g, const char* name, const char* tip, std::function<int&()> v, int lo, int hi, std::function<std::string(int)> text) {
    return whole(g, name, tip, v, [lo] { return lo; }, [hi] { return hi; }, text);
  }
  View* length(View* g, std::function<double&()> v, std::function<double()> res) {
    return slider(g, "Note length", "From a twentieth of a step up to four bars", [=] { return gen::lenTo(v(), res()); }, [=](double f) { v() = gen::lenFrom(f, res()); },
                  [=] { return gen::lenText(v(), res()); });
  }
  View* choice(View* g, const char* name, const char* tip, std::function<Options()> opts, std::function<std::string()> get, std::function<void(const std::string&)> set) {
    View* r = cell(g, name);
    Button* b = r->add<Button>("");
    b->grow();
    b->label()->oneLine();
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
    return r;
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
    View* r = cell(g, name);
    auto* t = r->add<ui::Toggle>(v());
    t->tip = tip;
    t->onChange = [this, v](bool on) { v() = on; changed(); };
    fSync.push_back([t, v] { t->setOn(v(), false); });
    return r;
  }
  void menu(Button* b, std::vector<ui::MenuItem> items) {
    if (!items.empty() && window()) ui::openMenu(*window(), std::move(items), {b->winRect().left(), b->winRect().bottom()});
  }
  static std::vector<std::pair<double, std::string>> stepSizes() { return {{1, "1/4"}, {.5, "1/8"}, {1 / 3.0, "1/8 triplet"}, {.25, "1/16"}, {1 / 6.0, "1/16 triplet"}, {.125, "1/32"}}; }
  static std::vector<std::pair<double, std::string>> chordBars() { return {{.5, "Half a bar"}, {1, "1 bar"}, {2, "2 bars"}}; }

  // ---------------------------------------------------------------- the pages
  void pageEuclid() {
    View* p = page(gen::Euclid);
    fLayers = p->add<View>();
    fLayers->row().gap(4);
    for (int i = 0; i < 5; ++i) {
      fLayer[i] = fLayers->add<Button>(gen::layerName(i), [this, i] { S.layer = i; changed(); });
      fLayer[i]->tip = "The settings below are this layer's";
      fLayer[i]->grow();
    }
    fSteps = p->add<Steps>();
    View* g = grid(p);
    auto E = [this]() -> gen::Eu& { return S.cur(); };
    fKitOnly = onOff(g, "Layer plays", "Switch this layer of the kit off or on", [E]() -> bool& { return E().on; });
    whole(g, "Steps", "How many steps one round has", [E]() -> int& { return E().steps; }, 2, 32, [](int v) { return std::to_string(v); });
    whole(g, "Hits", "How many of the steps sound, spread as evenly as they can be", [E]() -> int& { return E().hits; }, [] { return 0; }, [E] { return E().steps; }, [](int v) { return std::to_string(v); });
    whole(g, "Turn", "Moves the pattern along the steps", [E]() -> int& { return E().rot; }, [] { return 0; }, [E] { return E().steps - 1; }, [](int v) { return std::to_string(v); });
    number(g, "Step size", "How long one step is", stepSizes(), [E]() -> double& { return E().res; });
    length(g, [E]() -> double& { return E().len; }, [E] { return E().res; });
    onOff(g, "Hold", "Each note lasts until the next one", [E]() -> bool& { return E().tie; });
    whole(g, "Swing", "Delays every second step; 50% is straight", [E]() -> int& { return E().swing; }, 50, 75, pct);
    whole(g, "Humanize", "Small random shifts in timing and loudness", [E]() -> int& { return E().hum; }, 0, 100, pct);
    choice(g, "Loudness", "Which hits are loud", {{"first", "First hit louder"}, {"beat", "Beats louder"}, {"ramp", "Rising"}, {"rand", "Random"}, {"flat", "All the same"}}, [E]() -> std::string& { return E().vel; });
    whole(g, "Accent", "How much louder", [E]() -> int& { return E().acc; }, 0, 100, pct);
    whole(g, "Chance", "How often a hit really plays", [E]() -> int& { return E().prob; }, 0, 100, pct);
    whole(g, "Rolls", "How often a hit becomes a quick roll", [E]() -> int& { return E().rat; }, 0, 100, pct);
    whole(g, "Note", "The key it plays", [E]() -> int& { return E().pitch; }, 12, 96, [](int v) { return pr::noteName(v); });
    fBassOnly[0] = onOff(g, "Follow chords", "Plays the root of the chord at that moment", [E]() -> bool& { return E().fol; });
    fBassOnly[1] = choice(g, "Movement", "Where the bass jumps to", {{"root", "Stays on the root"}, {"oct", "Octave jumps"}, {"fifth", "Root and fifth"}}, [E]() -> std::string& { return E().bmove; });
  }
  void pageMelody() {
    View* g = grid(page(gen::Melody));
    auto M = [this]() -> gen::Me& { return S.me; };
    whole(g, "Density", "How many notes", [M]() -> int& { return M().dens; }, 5, 100, pct);
    whole(g, "Largest step", "How far the melody may move at once, in notes of the key", [M]() -> int& { return M().leap; }, 1, 8, [](int v) { return std::to_string(v); });
    number(g, "Step size", "How long one step is", stepSizes(), [M]() -> double& { return M().res; });
    length(g, [M]() -> double& { return M().len; }, [M] { return M().res; });
    whole(g, "Swing", "Delays every second step; 50% is straight", [M]() -> int& { return M().swing; }, 50, 75, pct);
    choice(g, "Form", "Which bars repeat", {{"AABA", "A A B A"}, {"ABAB", "A B A B"}, {"AAAA", "One bar repeats"}, {"free", "Free, no repeats"}}, [M]() -> std::string& { return M().form; });
    slider(g, "Lowest note", "It stays above this note", [M] { return (M().lo - 24) / 72.0; }, [M](double f) { M().lo = std::min(24 + (int)std::lround(f * 72), M().hi - 5); }, [M] { return pr::noteName(M().lo); });
    slider(g, "Highest note", "It stays below this note", [M] { return (M().hi - 24) / 84.0; }, [M](double f) { M().hi = std::max(24 + (int)std::lround(f * 84), M().lo + 5); }, [M] { return pr::noteName(M().hi); });
    onOff(g, "Follow chords", "Notes on the beat belong to the chord at that moment", [M]() -> bool& { return M().fol; });
  }
  void pageChords() {
    View* g = grid(page(gen::Chords));
    auto C = [this]() -> gen::Ch& { return S.ch; };
    choice(g, "Progression", "The chords and their order", [this] {
      Options o = {{"g0", S.genre + " 1"}, {"g1", S.genre + " 2"}};
      for (auto& c : gen::classics()) o.push_back({std::string("c:") + c.id, c.name});
      if (!fT.lane.empty()) o.push_back({"track", "The song's chord lane"});
      if (!fT.set.empty()) o.push_back({"set", "The Chord Match set"});
      return o;
    }, [C] { return C().prog; }, [C](const std::string& id) { C().prog = id; });
    number(g, "Each chord", "How long each chord lasts", chordBars(), [C]() -> double& { return C().bars; });
    choice(g, "Colour", "Notes added to the plain chords", {{"tri", "Plain"}, {"7", "Sevenths"}, {"9", "Ninths"}, {"sus2", "Sus 2"}, {"sus4", "Sus 4"}}, [C]() -> std::string& { return C().ext; });
    choice(g, "Voicing", "How the notes of a chord are laid out", {{"lead", "Smooth changes"}, {"close", "Close"}, {"drop2", "Open (drop 2)"}, {"spread", "Wide"}}, [C]() -> std::string& { return C().voi; });
    choice(g, "Rhythm", "How the chords are played", {{"whole", "Held"}, {"push", "Held, a bit early"}, {"stab", "Off-beat stabs"}, {"strum", "Strummed"}, {"arp", "Arpeggio"}, {"euclid", "The Euclid tab's steps"}}, [C]() -> std::string& { return C().rh; });
    whole(g, "Height", "Around which note the chords sit", [C]() -> int& { return C().oct; }, 36, 84, [](int v) { return pr::noteName(v); });
    fChordLen = length(g, [C]() -> double& { return C().len; }, [] { return .25; });
    onOff(g, "Song's chords", "Generate also writes the chords onto the song's chord lane, so other tracks can follow them", [C]() -> bool& { return C().song; });
  }
  void pageMatch() {
    View* g = grid(page(gen::Match));
    auto M = [this]() -> gen::Ma& { return S.ma; };
    choice(g, "Listen to", "The clip to follow: vocals, a sample or notes", [this] { return sources(); }, [M] { return M().src; }, [M](const std::string& id) { M().src = id; });
    choice(g, "Make", "What plays along with it", {{"pad", "Pad"}, {"keys", "Keys"}, {"stab", "Stabs"}, {"bass", "Bass"}, {"ctr", "Counter melody"}}, [M]() -> std::string& { return M().make; });
    number(g, "Each chord", "How often the chord may change", chordBars(), [M]() -> double& { return M().bars; });
    onOff(g, "Sevenths", "Also look for seventh chords", [M]() -> bool& { return M().q7; });
    onOff(g, "Song's chords", "Generate also writes the found chords onto the song's chord lane", [M]() -> bool& { return M().song; });
    fFound = fPages[gen::Match]->add<Label>("", 2, Label::Lab);
  }
  void pageChange() {
    View* p = page(gen::Change);
    View* r = p->add<View>();
    r->row().gap(4).wrap();
    for (auto& c : gen::changes()) r->add<Button>(c.name, [this, id = std::string(c.id), n = std::string(c.name)] { change(id, n); })->tip = c.tip;
    View* m = p->add<View>();  // the moves with a window of their own in the note editor
    m->row().gap(4).wrap();
    auto move = [&](const char* name, const char* tip, const char* id) { m->add<Button>(name, [this, id] { fAi.frame.cmds.run(id); })->tip = tip; };
    move("Arpeggiate...", "Selected chords become notes one after the other", "note.arpeggiate");
    move("Shuffle...", "The selected notes swap their pitches", "note.shufflePitch");
    move("Speed up / slow down...", "A curve over the selected notes", "note.speed");
    move("Flam...", "Small notes just before the selected ones", "note.flam");
    whole(grid(p), "Swing", "How far the Swing button moves every second sixteenth", [this]() -> int& { return fSwing; }, 50, 75, pct);
  }

  // ---------------------------------------------------------------- menus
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
  void roleMenu() {
    std::vector<ui::MenuItem> items;
    auto head = [&](const char* t) { ui::MenuItem m; m.label = t; m.head = true; items.push_back(std::move(m)); };
    static const char* H[] = {"Drums and bass", "Melody", "Chords"};
    int last = -1;
    for (auto& r : gen::roles()) {
      if (r.tab != last) head(H[last = r.tab]);
      ui::MenuItem m;
      m.label = r.name;
      m.check = true;
      m.checked = S.mine.empty() && S.role == r.id;
      m.run = [this, id = std::string(r.id)] { S.role = id; gen::preset(S, fT.key); changed(); };
      items.push_back(std::move(m));
    }
    const Json own = presets();
    if (!own.a.empty()) {
      head("My presets");
      ui::MenuItem del;
      del.label = "Delete a preset";
      for (auto& p : own.a) {
        const std::string n = p.get("name");
        ui::MenuItem m;
        m.label = n;
        m.check = true;
        m.checked = S.mine == n;
        m.run = [this, n] { loadPreset(n); };
        items.push_back(std::move(m));
        del.kids.push_back({n, [this, n] { deletePreset(n); }});
      }
      items.push_back(std::move(del));
    }
    menu(fRole, std::move(items));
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
    window()->notify("Saved as " + n + ", in the instrument menu.", 1);
    changed();
  }
  void loadPreset(const std::string& n) {
    for (auto& p : presets().a)
      if (const Json* st = p.find("state"); st && p.get("name") == n) {
        const std::string src = S.ma.src;
        S = gen::fromJson(*st, S);
        S.ma.src = src;
        S.mine = n;
      }
    changed();
  }
  void deletePreset(const std::string& n) {
    Json all = Json::array();
    for (auto& p : presets().a) if (p.get("name") != n) all.push(p);
    fAi.frame.prefs.set(kPresets, all);
    if (S.mine == n) S.mine.clear();
    changed();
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
    if (!fPreview) {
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
    if (s) t.lane = fPreview ? fLane : s->chords();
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
          if (ai->generateView && ai->win.hasLayer(ai->generateView)) static_cast<GenerateWindow*>(ai->generateView)->changed();
        };
      });
    });
    return nullptr;
  }

  // ---------------------------------------------------------------- after every change: notes, picture, controls
  void changed() {
    if (S.tab == gen::Match && S.ma.src.empty()) if (const auto o = sources(); !o.empty()) S.ma.src = o[0].first;
    gen::Eu& e = S.cur();
    e.hits = std::min(e.hits, e.steps);
    e.rot = std::min(e.rot, e.steps - 1);
    target();
    fNote.clear();
    fPut.clear();
    std::string chords;
    if (S.tab == gen::Change) {
      std::vector<GNote> now;
      if (song::Song* s = song(); s && !fClip.empty()) for (auto& n : s->clipNotes(fClip)) if (!n.m) now.push_back({n.s, n.l, n.p, n.v});
      fNote = fClip.empty() ? "Open a clip in the note editor to change its notes." : "";
      fPic->set(std::move(now), fT.off, fT.len);
    } else {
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
      fPic->set(fAi.generated, fT.off, fT.len);
    }
    if (S.tab == gen::Match && !fNote.empty()) fFound->setText(fNote);
    fInfo->setText(!fNote.empty() && S.tab != gen::Match ? fNote : S.tab == gen::Change ? "The selected notes, or the whole clip when none is selected" : count(fAi.generated.size(), "note") + (chords.empty() ? "" : "   " + chords));
    controls();
    if (fPreview) {
      fApplyAt = now() + .09;
      wakeAt(fApplyAt);
    }
  }
  void controls() {
    for (auto& f : fSync) f();
    for (int i = 0; i < 5; ++i) { fTabs[i]->setOn(S.tab == i); fPages[i]->setHidden(S.tab != i); }
    const bool kit = S.isKit();
    fLayers->setHidden(!kit);
    fKitOnly->setHidden(!kit);
    for (View* v : fBassOnly) v->setHidden(!S.isBass());
    for (int i = 0; i < 5; ++i) { fLayer[i]->setOn(S.layer == i); fLayer[i]->label()->setRole(S.kit[(size_t)i].on ? Label::Ink : Label::Dis); }
    fSteps->set(euclid(S.cur().steps, S.cur().hits, S.cur().rot));
    fChordLen->setHidden(S.ch.rh != "stab" && S.ch.rh != "strum" && S.ch.rh != "arp");
    fGenre->setText("Genre: " + S.genre);
    std::string role = S.mine;
    if (role.empty()) for (auto& r : gen::roles()) if (S.role == r.id) role = r.name;
    fRole->setText("Instrument: " + role);
    fKey->setText(keyName(fT.key));
    fGenre->setHidden(S.tab == gen::Change);
    fRole->setHidden(S.tab == gen::Change || S.tab == gen::Match);
    fBottom->setHidden(S.tab == gen::Change);
    const bool fixed = !fClip.empty();
    fBars->setHidden(fixed || S.tab == gen::Change);
    fBarsLab->setHidden(fixed || S.tab == gen::Change);
    fPlay->setText(fPreview ? "■ Stop" : "▶ Play");
    fPlay->setOn(fPreview);
    fPlay->setHidden(fSlot || !song() || !fAi.bridge.play);
    song::Song* s = song();
    int t = -1;
    const song::Clip* c = s && !fClip.empty() ? s->anyClip(fClip, &t) : nullptr;
    if (c) fInto->setText("into " + (c->name.empty() ? std::string("the open clip") : c->name) + (t >= 0 && s->tracks[(size_t)t].name != c->name ? " on " + s->tracks[(size_t)t].name : ""));
    else if (const int k = s ? newTrack(*s) : -1; k >= 0) fInto->setText("into a new clip on " + s->tracks[(size_t)k].name);
    else fInto->setText("");
  }
  void setTab(int i) {
    if (S.tab == i) return;
    if (i == gen::Change) cancel();  // Change works on what is in the clip
    S.tab = (gen::Tab)i;
    static const char* first[] = {"kit", "lead", "pad"};
    if (i < 3) {  // the instrument belongs to its tab
      gen::Tab has = gen::Euclid;
      for (auto& r : gen::roles()) if (S.role == r.id) has = r.tab;
      if (has != i) { S.role = first[i]; S.mine.clear(); gen::preset(S, fT.key); }
    }
    changed();
  }

  // ---------------------------------------------------------------- into the song
  // the clip gets the notes (and the loop, while it plays): one undo step, however often it is called
  bool apply(const char* label, bool loop = true, bool lane = false) {
    song::Song* s = song();
    if (!s || fAi.generated.empty() || (!fClip.empty() && !s->anyClip(fClip))) return false;
    const bool ours = fSeq && s->store().seq() == fSeq;
    bool made = false;
    if (fPreview && !ours) fMixed = true;  // edited while it played: undo alone can't take our part back any more
    if (!fPreview) {
      fMixed = false;
      fLane = s->chords();
      fLoopOn = s->loopOn;
      fLoopA = s->loopA;
      fLoopB = s->loopB;
      fLooped = false;
      if (fClip.empty()) {
        fClip = s->addMidiClip(newTrack(*s), fT.start, fT.len, label);
        if (fClip.empty()) return false;
        made = true;
      }
      fOld = s->clipNotes(fClip);
    }
    std::vector<pr::Note> ns;
    for (auto& n : fOld) if (n.s < fT.off - 1e-9 || n.s >= fT.off + fT.len - 1e-9) ns.push_back(n);
    for (auto& g : fAi.generated) {
      pr::Note n;
      n.s = g.s;
      n.l = g.l;
      n.p = g.p;
      n.v = g.v;
      ns.push_back(n);
    }
    if (ours || made) s->amendNext();
    s->setClipNotes(fClip, std::move(ns), false, label);
    if (!s->liveOn) {
      if (loop && !fLooped) { s->amendNext(); s->setLoop(true, fT.start, fT.start + fT.len); fLooped = true; }
      else if (!loop && fLooped) { s->amendNext(); s->setLoop(fLoopOn, fLoopA, fLoopB); fLooped = false; }
    }
    const bool put = lane && !fPut.empty();
    if (put) { s->amendNext(); s->setChords(gen::laneWith(fLane, fT.start, fT.start + fT.len, fPut), label); }
    fSeq = s->store().seq();
    fApplied = s->clipNotes(fClip);
    if (fAi.bridge.edited) fAi.bridge.edited();
    if (put && fAi.bridge.chordsChanged) fAi.bridge.chordsChanged();
    return true;
  }
  static bool same(const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](auto& x, auto& y) { return x.s == y.s && x.l == y.l && x.p == y.p && x.v == y.v && x.m == y.m; });
  }
  void preview() {
    changed();  // the open clip may be another one by now
    fSeq = 0;
    if (fAi.generated.empty()) { window()->notify(fNote.empty() ? "There are no notes with these settings." : fNote, 2); return; }
    fWas = fAi.bridge.playing && fAi.bridge.playing();
    if (!apply("Generate")) { window()->notify("Open a song with an instrument track first.", 2); return; }
    fPreview = true;
    fHeard = false;
    fAi.bridge.play(fT.start);
    controls();
    wakeAt(now() + .25);
  }
  // the clip as it was
  void cancel() {
    if (!fPreview) return;
    fPreview = false;
    fApplyAt = 0;
    if (!fWas && fAi.bridge.stop && fAi.bridge.playing && fAi.bridge.playing()) fAi.bridge.stop();
    if (song::Song* s = song(); s && s->anyClip(fClip)) {
      if (!fMixed && s->store().seq() == fSeq && fAi.bridge.undo) fAi.bridge.undo();
      else if (same(s->clipNotes(fClip), fApplied)) {  // edited elsewhere meanwhile: the old notes as a step of their own
        s->setClipNotes(fClip, fOld, false, "Generate stopped");
        if (fLooped && !s->liveOn && s->loopA == fT.start) { s->amendNext(); s->setLoop(fLoopOn, fLoopA, fLoopB); }
        if (fAi.bridge.edited) fAi.bridge.edited();
      }  // else these notes were edited or undone by hand: they stay as they are
    }
    fSeq = 0;
    changed();
  }
  void keep() {
    if (!fPreview) changed();
    if (fAi.generated.empty()) { window()->notify(fNote.empty() ? "There are no notes with these settings." : fNote, 2); return; }
    song::Song* s = song();
    const std::string what = S.genre + " " + (S.mine.empty() ? S.role : S.mine);
    if (!s || (fClip.empty() && newTrack(*s) < 0)) {  // nothing to write into: a MIDI file
      window()->notify(count(fAi.generated.size(), "note") + ". " + (fAi.bridge.writeNotes ? fAi.bridge.writeNotes(fAi.generated, what) : ""), 1);
      return;
    }
    const bool was = fPreview;
    if (!was) fSeq = 0;
    const bool lane = !fPut.empty();
    if (!apply("Generate", false, true)) return;
    if (was && !fWas && fAi.bridge.stop && fAi.bridge.playing && fAi.bridge.playing()) fAi.bridge.stop();
    fPreview = false;
    fApplyAt = 0;
    fSeq = 0;
    window()->notify(count(fAi.generated.size(), "note") + " written" + (lane ? ", and the chords onto the song's chord lane" : "") + ". Undo takes them back.", 1);
    changed();
  }
  void change(const std::string& id, const std::string& name) {
    song::Song* s = song();
    if (!s || fClip.empty()) { window()->notify("Open a clip in the note editor first.", 2); return; }
    auto ns = s->clipNotes(fClip);
    std::vector<int> which;
    if (fAi.bridge.selectedNotes && fAi.bridge.openClip && fAi.bridge.openClip() == fClip) which = fAi.bridge.selectedNotes();
    const int n = gen::change(ns, which, id, fT.off, fT.len, .25, fSwing, fT.key, ++fSeed * 31u);
    if (!n) { window()->notify("There are no notes to change.", 2); return; }
    s->setClipNotes(fClip, std::move(ns), false, name.c_str());
    if (fAi.bridge.edited) fAi.bridge.edited();
    changed();
  }
  void saveMidi() {
    std::error_code ec;
    fs::create_directories(fs::u8path(fAi.dir + "/generated"), ec);
    const std::string p = fAi.dir + "/generated/" + S.role + "-" + std::to_string(fSeed) + ".mid";
    auto n = fAi.generated;
    for (auto& x : n) x.s -= fT.off;
    std::string err;
    const bool ok = writeMidiFile(p, n, song() ? song()->bpm : 120, err);
    window()->notify(ok ? "Saved " + p : err, ok ? 1 : 3);
  }

  AiServices& fAi;
  GenMemory& fMem;
  gen::State& S;
  gen::Target fT;
  std::string fClip, fNote;                   // the clip it works on ("" = a new one)
  bool fSlot = false;                         // a clip of the launcher: no Play here
  std::vector<pr::LaneChord> fPut;            // for the song's chord lane
  gen::Heard fNotesHeard;
  gen::Key fGuess;
  bool fGuessed = false;
  int fSwing = 58;
  uint32_t fSeed = 1;
  // Play before writing
  bool fPreview = false, fHeard = false, fWas = false, fLooped = false, fLoopOn = false;
  double fLoopA = 0, fLoopB = 0, fApplyAt = 0;
  uint64_t fSeq = 0;                          // the song right after our last write
  bool fMixed = false;
  std::vector<pr::Note> fOld, fApplied;
  std::vector<pr::LaneChord> fLane;

  std::vector<std::function<void()>> fSync;
  Button *fTabs[5]{}, *fLayer[5]{}, *fGenre = nullptr, *fRole = nullptr, *fKey = nullptr, *fPlay = nullptr, *fKeep = nullptr;
  View *fPages[5]{}, *fLayers = nullptr, *fKitOnly = nullptr, *fBassOnly[2]{}, *fChordLen = nullptr, *fNameRow = nullptr, *fBottom = nullptr;
  Label *fInto = nullptr, *fInfo = nullptr, *fFound = nullptr, *fBarsLab = nullptr;
  ui::NumberField* fBars = nullptr;
  ui::TextField* fName = nullptr;
  Picture* fPic = nullptr;
  Steps* fSteps = nullptr;
};
}  // namespace

View* AiServices::openGenerate() {
  if (generateView && win.hasLayer(generateView)) {
    win.raise(generateView);
    static_cast<GenerateWindow*>(generateView)->refresh();
    return generateView;
  }
  frame.prefs.define(kPresets, Json::array());
  if (!genMemory) genMemory = std::make_shared<GenMemory>();
  if (!genMemory->started) { genMemory->s = gen::fresh({}); genMemory->started = true; }
  return generateView = win.openLayer(std::make_unique<GenerateWindow>(*this), {80, 60}, false, false);
}

}  // namespace fn::ai
