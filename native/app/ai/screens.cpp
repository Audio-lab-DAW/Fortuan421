// Fortuan Native (task NUI stage 15): the screens of analysis and AI: Assistant (axolotl chat), Generate, Split into
// stems, Sample listening, Cortex models, Check my mix. Floating panels in the window's layers, built from the stage 4
// widgets; long work runs as jobs and reports back through the pump (no timer, loop or canvas of their own).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "ai/ai.h"
#include "core/safe_text.h"
#include "ai/studio.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkWebpDecoder.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "core/ui/resources.h"
#include "core/ui/win_tab.h"
#include "song/song.h"

namespace fs = std::filesystem;

namespace fn::ai {

using ui::Box;
using ui::Button;
using ui::Label;
using ui::ScrollView;
using ui::View;
using ui::Window;

namespace {

std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
std::string U8(const fs::path& p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }

// a floating panel: title row with ✕, Escape closes
class Panel : public Box {
 public:
  Panel(float w, const std::string& title, SkColor bg = 0) : Box(Box::Panel2, 8, true), fBg(bg) {
    width(w).padding(12).gap(8);
    outset = 14;
    View* head = add<View>();
    head->row().alignItems(1).gap(8);
    fHead = head->add<View>();
    fHead->row().alignItems(1).gap(8).grow().shrink(1);
    ui::addWinTab(this, head, title, {}, [this] { return own ? own() : std::vector<ui::MenuItem>{}; });
  }
  View* head() const { return fHead; }  // what a window adds to its first row
  std::function<std::vector<ui::MenuItem>()> own;  // its own entries of the gear's menu
  // for work that reports back later: expired once this panel is gone. The address alone is not enough, a panel opened
  // afterwards can get the same one
  std::weak_ptr<int> life() const { return fLife; }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    if (!fBg) { Box::paint(c, x); return; }
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fBg);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 8, 8), p);
  }
  bool key(const KeyEvent& e) override {
    if (e.key == fn::Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }

 private:
  SkColor fBg;
  View* fHead;
  std::shared_ptr<int> fLife = std::make_shared<int>(0);
};

// a chat bubble / card: rounded fill with wrapped text
class Bubble : public View {
 public:
  Bubble(const std::string& text, SkColor bg, SkColor ink, const std::string& tag = "") : fBg(bg) {
    padding(7, 10).gap(3);
    if (!tag.empty()) add<Label>(tag, 1, Label::Custom, 600)->setColor(0xff8fd3ff);
    auto* l = add<Label>(text, 2, Label::Custom);
    l->setColor(ink);
    fText = text;
  }
  void paint(SkCanvas* c, const ui::Ctx&) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fBg);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 8, 8), p);
  }
  std::string describe() const override { return fText; }

 private:
  SkColor fBg;
  std::string fText;
};

// a thin progress bar
class Bar : public View {
 public:
  Bar() { height(6); }
  void set(double f) { if (std::fabs(f - fF) > .002) { fF = std::clamp(f, 0.0, 1.0); invalidate(); } }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 3, 3), p);
    p.setColor(x.th.accent);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeWH(bounds().width() * (float)fF, bounds().height()), 3, 3), p);
  }

 private:
  double fF = 0;
};

// a mini piano roll of generated notes
class NotesView : public View {
 public:
  NotesView() { height(140); }
  void set(const std::vector<GNote>& n) { fN = n; invalidate(); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), p);
    if (fN.empty()) return;
    double end = 4;
    int lo = 127, hi = 0;
    for (auto& n : fN) { end = std::max(end, n.s + n.l); lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    end = std::ceil(end / 4) * 4;
    lo -= 1; hi += 1;
    const float W = bounds().width(), H = bounds().height(), rh = H / std::max(1, hi - lo + 1);
    p.setColor(x.th.line);
    for (int b = 0; b <= (int)end; b += 4) c->drawRect(SkRect::MakeXYWH((float)(b / end * W), 0, 1, H), p);
    for (auto& n : fN) {
      p.setColor(withAlphaC(x.th.accent, (float)(.45 + .55 * n.v)));
      const float x0 = (float)(n.s / end * W), w = std::max(2.f, (float)(n.l / end * W) - 1), y = H - (n.p - lo + 1) * rh;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x0, y, w, std::max(2.f, rh - 1)), 2, 2), p);
    }
  }
  static SkColor withAlphaC(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::lround(255 * a)); }

 private:
  std::vector<GNote> fN;
};

}  // namespace

// ======================================================================= Assistant

namespace {
// the axolotl picture behind the chat (decoded once; null when the build has no WebP decoder)
sk_sp<SkImage> axolotlPicture(char k) {
  static sk_sp<SkImage> img[2];
  static bool tried[2] = {false, false};
  const int i = k == 'D';
  if (!tried[i]) {
    tried[i] = true;
    const std::string name = std::string("ai/axolotl-") + k + ".webp";
    if (const res::Blob* b = res::find(name.c_str())) {
      SkCodec::Result r;
      if (auto codec = SkWebpDecoder::Decode(SkData::MakeWithoutCopy(b->data, b->size), &r)) img[i] = std::get<0>(codec->getImage());
    }
  }
  return img[i];
}

class AssistantView : public Panel {
 public:
  // the page's look: C (the water line) while the chat is empty, then D (the peek) at the bottom once it talks
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    Panel::paint(c, x);
    sk_sp<SkImage> im = axolotlPicture(fAi.assistant.messages().empty() ? 'C' : 'D');
    if (!im) return;
    const SkRect r = bounds();
    const float s = r.width() / im->width();
    const float h = im->height() * s;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(r, 8, 8), true);
    c->drawImageRect(im, SkRect::MakeXYWH(r.left(), r.bottom() - h, r.width(), h), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
    c->restore();
  }
  explicit AssistantView(AiServices& ai) : Panel(430, "axolotl", 0xff101116), fAi(ai) {
    fProv = head()->add<Label>("", 1, Label::Custom);
    fProv->setColor(0xff9aa0b0);
    auto* gear = head()->add<Button>("⚙", [this] { fSettings->setHidden(!fSettings->hidden()); relayout(); });
    gear->tip = "Assistant settings";
    fUndo = head()->add<Button>("↶", [this] { fAi.assistant.undoLast(); });
    fUndo->tip = "Undo the last answer's changes";
    head()->add<Button>("Clear", [this] { fAi.assistant.clear(); });
    own = [this] {
      ui::MenuItem set{"Assistant settings", [this] { fSettings->setHidden(!fSettings->hidden()); relayout(); }};
      set.check = true;
      set.checked = !fSettings->hidden();
      return std::vector<ui::MenuItem>{set, {"Undo the last answer's changes", [this] { fAi.assistant.undoLast(); }}, {"Clear the conversation", [this] { fAi.assistant.clear(); }}};
    };
    // settings (hidden until ⚙)
    fSettings = add<View>();
    fSettings->gap(6);
    buildSettings();
    fSettings->setHidden(true);
    fScroll = add<ScrollView>();
    fScroll->height(360);
    fList = fScroll->content();
    fList->gap(6).padding(2);
    fVersions = add<View>();  // the versions being compared: A / B / C, off, keep
    fVersions->row().wrap().gap(4);
    fFixes = add<View>();  // the newest fix-it list: a button per item, lit while its change is in the song
    fFixes->row().wrap().gap(4);
    // everything the assistant can do without an AI, by kind of work
    View* tabs = add<View>();
    tabs->row().wrap().gap(4);
    for (const char* t : {"Mix", "Dynamics", "Write", "Arrange", "Sound"}) {
      auto* b = tabs->add<Button>(t);
      b->onClick = [this, b, t = std::string(t)] { openTab(t, b); };
      b->tip = std::string("What I can do: ") + t;
    }
    fChips = add<View>();
    fChips->row().wrap().gap(4);
    for (auto& c : fAi.skills.chips()) fChips->add<Button>(c, [this, c] { fAi.assistant.send(c); });
    View* in = add<View>();
    in->row().gap(6).alignItems(1);
    fField = in->add<ui::TextField>("", "Ask axolotl… (mix, chords, beats, any command)", 300);
    fField->grow();
    fField->onEnter = [this](const std::string& t) { sendText(t); };
    in->add<Button>("Send", [this] { sendText(fField->value()); });
    fAi.assistant.changed = [this] { rebuild(); };
    rebuild();
  }
  ~AssistantView() override {
    fAi.assistant.changed = nullptr;
    if (fAi.assistantView == this) fAi.assistantView = nullptr;
  }
  void fill(const std::string& t) { fField->setValue(t); window()->focus(fField); }
  void sendText(const std::string& t) {
    if (t.empty()) return;
    fField->setValue("");
    fAi.assistant.send(t);
    fAi.kick();
  }
  void rebuild() {
    const Provider* p = provider(fAi.assistant.settings.provider);
    fProv->setText((p ? p->name : "") + (fAi.assistant.hasKey() ? "" : " · no key"));
    fList->clearChildren();
    const auto& m = fAi.assistant.messages();
    if (m.empty()) {
      fList->add<Bubble>("Hi, I'm axolotl.", 0xff1c1f28, 0xffe8eaf0);
      fList->add<Bubble>("I measure and change your song: levels, clashes, mono, chords, beats, melodies, and every command in the app. "
                         "Mix analysis only runs when you ask.", 0xff1c1f28, 0xffb8bcc8);
    }
    for (auto& x : m) {
      if (x.role == "user") fList->add<Bubble>(x.text, 0xff2c4a7a, 0xffffffff)->alignSelf(2);
      else if (x.role == "assistant") fList->add<Bubble>(x.text + (x.usd > 0 ? "\n$" + f1(x.usd * 100) + "¢" : ""), 0xff1c1f28, 0xffe8eaf0);
      else if (x.role == "tool") fList->add<Bubble>(utf8::cut(x.text, 700), 0xff16241f, 0xffbfe8d4, x.tool);
      else fList->add<Bubble>(x.text, 0xff3a1c1f, 0xffffc4c4);
    }
    if (fAi.assistant.busy()) fList->add<Label>("thinking…", 1, Label::Mut);
    fUndo->alpha = fAi.assistant.canUndo() ? 1.f : .45f;
    showVersions();
    showFixes();
    relayout();
    fScroll->scrollTo(1e6f);
  }
  std::string describe() const override { return "assistant"; }

 private:
  void openTab(const std::string& tab, Button* at) {
    std::vector<ui::MenuItem> items;
    // the sentences name bar 17 (or 9); in a shorter song it is a bar half way
    const song::Song* s = fAi.studio->song();
    const int bars = s ? (int)std::ceil(s->endBeat / 4 - 1e-6) : 32;
    auto fit = [&](std::string p) {
      for (int b : {17, 9})
        if (const size_t at = p.find("bar " + std::to_string(b)); at != std::string::npos && bars < b) p.replace(at + 4, b == 17 ? 2 : 1, std::to_string(std::max(2, bars / 2 + 1)));
      return p;
    };
    for (auto& sk : fAi.skills.list())
      for (auto& m : sk.menu) {
        if (m.tab != tab) continue;
        auto it = std::find_if(items.begin(), items.end(), [&](const ui::MenuItem& x) { return x.label == m.section; });
        if (it == items.end()) { items.push_back({m.section, {}}); it = items.end() - 1; }
        const std::string p = fit(m.phrase);
        it->kids.push_back({p, [this, p] { sendText(p); }});
      }
    if (!items.empty()) ui::openMenu(*window(), items, {at->winRect().left(), at->winRect().bottom()});
  }
  void showVersions() {
    fVersions->clearChildren();
    VariantSet* vs = fAi.studio->set();
    fVersions->setHidden(!vs);
    if (!vs) return;
    auto say = [this](const std::string& t) { return [this, t] { fAi.assistant.send(t); }; };
    for (size_t i = 0; i < vs->v.size(); ++i) {
      const std::string l(1, (char)('A' + i));
      auto* b = fVersions->add<Button>(l + "  " + vs->v[i].name, say("Switch to " + l));
      b->setOn((int)i == vs->cur);
      b->tip = vs->v[i].note;
    }
    auto* off = fVersions->add<Button>("Off", say("Compare off"));
    off->setOn(vs->cur < 0);
    off->tip = "Hear the song without any of them";
    if (vs->cur >= 0) {
      const std::string l(1, (char)('A' + vs->cur));
      fVersions->add<Button>("Keep " + l, say("Keep " + l))->tip = "Keep this one and stop comparing";
    }
  }
  void showFixes() {
    fFixes->clearChildren();
    const auto& l = fAi.studio->fixes;
    size_t can = 0, open = 0;
    if (l) for (auto& it : l->items) if (it.move || it.run) { ++can; open += !fAi.studio->isDone(it); }
    fFixes->setHidden(!l);
    if (!l) return;
    auto say = [this](const std::string& t) { return [this, t] { sendText(t); }; };
    for (size_t i = 0; i < l->items.size(); ++i) {
      const FixItem& it = l->items[i];
      if (!it.move && !it.run) continue;
      const std::string n = std::to_string(i + 1);
      const bool on = fAi.studio->isDone(it);
      auto* b = fFixes->add<Button>(n, say((on ? "Undo " : "Fix ") + n));
      b->setOn(on);
      b->tip = (on ? "Take back: " : "") + it.fix;
    }
    if (open) fFixes->add<Button>("Fix next", say("Fix next"))->tip = "Do the most urgent item that is open";
    fFixes->add<Button>("Re-check", say("Re-check"))->tip = "Listen again and make a new list";
    fFixes->add<Button>("Close list", [this] { fAi.studio->fixes = nullptr; rebuild(); })->tip = "Put the list away; what was done stays";
  }
  void buildSettings() {
    auto& st = fAi.assistant.settings;
    View* r1 = fSettings->add<View>();
    r1->row().gap(6).alignItems(1);
    r1->add<Label>("AI", 2, Label::Custom)->setColor(0xffb8bcc8);
    fProvBtn = r1->add<Button>("", [this] {
      std::vector<ui::MenuItem> items;
      for (auto& p : providers())
        items.push_back({p.name, [this, id = p.id] {
                           fAi.assistant.settings.provider = id;
                           fAi.assistant.settings.model = "";
                           fAi.frame.prefs.set("assistant.provider", Json(id));
                           fAi.frame.prefs.set("assistant.model", Json(""));
                           refreshSettings();
                         }});
      ui::openMenu(*window(), items, {fProvBtn->winRect().left(), fProvBtn->winRect().bottom()});
    });
    fModelBtn = r1->add<Button>("", [this] {
      std::vector<ui::MenuItem> items;
      const Provider* p = provider(fAi.assistant.settings.provider);
      if (p)
        for (auto& m : p->models)
          items.push_back({m, [this, m] { fAi.assistant.settings.model = m; fAi.frame.prefs.set("assistant.model", Json(m)); refreshSettings(); }});
      if (!items.empty()) ui::openMenu(*window(), items, {fModelBtn->winRect().left(), fModelBtn->winRect().bottom()});
    });
    View* r2 = fSettings->add<View>();
    r2->row().gap(6).alignItems(1);
    fKey = r2->add<ui::TextField>("", "API key (kept in " + fAi.assistant.keyWhere() + ")", 240);
    fKey->grow();
    r2->add<Button>("Save key", [this] {
      const bool ok = fAi.assistant.setKey(fKey->value());
      fKey->setValue("");
      window()->notify(ok ? "Key saved in " + fAi.assistant.keyWhere() + "." : "That does not look like a key for this AI.", ok ? 1 : 2);
      refreshSettings();
    });
    View* r3 = fSettings->add<View>();
    r3->row().gap(6).alignItems(1);
    r3->add<Label>("Monthly stop", 2, Label::Custom)->setColor(0xffb8bcc8);
    auto* stop = r3->add<ui::NumberField>(st.stopUsd, 0, 5000, "$", 0);
    stop->onChange = [this](double v) { fAi.assistant.settings.stopUsd = v; fAi.frame.prefs.set("assistant.stopUsd", Json(v)); };
    fSpend = r3->add<Label>("", 1, Label::Custom);
    fSpend->setColor(0xff9aa0b0);
    refreshSettings();
  }
  void refreshSettings() {
    const Provider* p = provider(fAi.assistant.settings.provider);
    fProvBtn->setText(p ? p->name : "?");
    fModelBtn->setText(fAi.assistant.settings.model.empty() ? (p ? p->model : "") : fAi.assistant.settings.model);
    fSpend->setText("this month " + f1(fAi.assistant.monthUsd()) + " $");
    if (fList) rebuild();
  }
  AiServices& fAi;
  Label *fProv = nullptr, *fSpend = nullptr;
  View *fSettings = nullptr, *fList = nullptr, *fChips = nullptr, *fVersions = nullptr, *fFixes = nullptr;
  Button* fUndo = nullptr;
  ScrollView* fScroll = nullptr;
  ui::TextField *fField = nullptr, *fKey = nullptr;
  Button *fProvBtn = nullptr, *fModelBtn = nullptr;
};
}  // namespace

View* AiServices::openAssistant(const std::string& text) {
  if (assistantView && win.hasLayer(assistantView)) {
    win.focus(assistantView);
    if (!text.empty()) static_cast<AssistantView*>(assistantView)->fill(text);
    return assistantView;
  }
  auto v = std::make_unique<AssistantView>(*this);
  const SkSize ws = win.size();
  assistantView = win.openLayer(std::move(v), {std::max(10.f, ws.width() - 450), 50}, false, false);
  if (!text.empty()) static_cast<AssistantView*>(assistantView)->fill(text);
  return assistantView;
}

// ======================================================================= Generate

namespace {
class GenerateView : public Panel {
 public:
  explicit GenerateView(AiServices& ai) : Panel(620, "Generate"), fAi(ai) {
    View* modes = add<View>();
    modes->row().gap(4);
    for (const char* m : {"Kit", "Bass", "Chords", "Melody"}) fModes.push_back(modes->add<Button>(m, [this, m] { fMode = m; regen(); }));
    View* r = add<View>();
    r->row().gap(6).alignItems(1).wrap();
    fGenre = r->add<Button>("", [this] {
      std::vector<ui::MenuItem> items;
      for (auto& g : genres()) items.push_back({g.name, [this, n = g.name] { fG = n; regen(); }});
      ui::openMenu(*window(), items, {fGenre->winRect().left(), fGenre->winRect().bottom()});
    });
    fKeyBtn = r->add<Button>("", [this] {
      std::vector<ui::MenuItem> items;
      static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
      for (int m = 1; m >= 0; --m)
        for (int i = 0; i < 12; ++i) items.push_back({std::string(N[i]) + (m ? " minor" : " major"), [this, i, m] { fKey.root = i; fKey.minor = m; regen(); }});
      ui::openMenu(*window(), items, {fKeyBtn->winRect().left(), fKeyBtn->winRect().bottom()});
    });
    r->add<Label>("Bars", 2, Label::Lab);
    fBars = r->add<ui::NumberField>(4, 1, 32, "", 0);
    fBars->onChange = [this](double) { regen(); };
    r->add<Button>("Variation", [this] { ++fSeed; regen(); })->tip = "A new take with the same settings";
    fNotes = add<NotesView>();
    View* tr = add<View>();
    tr->row().gap(4).wrap();
    for (int i = 0; kTransforms[i]; ++i) {
      std::string t = kTransforms[i];
      tr->add<Button>(t, [this, t] {
        fAi.generated = transform(fAi.generated, t, t == "transpose" ? 2 : t == "swing" ? 60 : 1, fKey, ++fSeed);
        fNotes->set(fAi.generated);
        fInfo->setText(std::to_string(fAi.generated.size()) + " notes (" + t + ")");
      });
    }
    View* bot = add<View>();
    bot->row().gap(6).alignItems(1);
    fInfo = bot->add<Label>("", 1, Label::Mut);
    fInfo->grow();
    bot->add<Button>("Save MIDI file", [this] {
      std::error_code ec;
      fs::create_directories(fs::u8path(fAi.dir + "/generated"), ec);
      const std::string p = fAi.dir + "/generated/" + fMode + "-" + std::to_string(fSeed) + ".mid";
      std::string err;
      const double bpm = fAi.bridge.song && fAi.bridge.song() ? fAi.bridge.song()->bpm : 120;
      window()->notify(writeMidiFile(p, fAi.generated, bpm, err) ? "Saved " + p : err, err.empty() ? 1 : 3);
    });
    if (fAi.bridge.startLoop)
      bot->add<Button>("Start me a loop", [this] { window()->notify(fAi.bridge.startLoop(fG, fKey, (int)fBars->value(), fSeed), 1); })->tip =
          "Drums, bass and chords in this genre and key as new tracks, looped at the playhead. One undo";
    bot->add<Button>("Generate", [this] {
      const std::string w = fAi.bridge.writeNotes ? fAi.bridge.writeNotes(fAi.generated, fG + " " + fMode) : "";
      window()->notify(std::to_string(fAi.generated.size()) + " notes. " + (w.empty() ? "Writing into clips comes with the piano roll (stage 10); use Save MIDI file." : w), 1);
    });
    // the song's key when its notes tell one
    if (fAi.bridge.song && fAi.bridge.song()) {
      std::vector<GNote> all;
      for (auto& t : fAi.bridge.song()->tracks) for (auto& c : t.clips) for (auto& n : c.notes) all.push_back({n.s, n.l, n.p, n.v});
      if (all.size() >= 8) fKey = matchKey(all);
    }
    regen();
  }
  void regen() {
    const Genre* g = genre(fG);
    if (!g) g = &genres()[0];
    const int bars = (int)fBars->value();
    auto prog = progression(*g, fKey, bars);
    if (fMode == "Kit") fAi.generated = genKit(*g, bars, fSeed);
    else if (fMode == "Bass") fAi.generated = genBass(prog, g->bass, bars, fSeed);
    else if (fMode == "Chords") fAi.generated = genChords(prog);
    else {
      MelOpts o;
      o.key = fKey; o.bars = bars; o.chords = prog; o.seed = fSeed;
      fAi.generated = genMelody(o);
    }
    for (auto* b : fModes) b->setOn(b->label()->text() == fMode);
    fGenre->setText("Genre: " + fG);
    fKeyBtn->setText(fKey.name());
    std::string names;
    if (fMode != "Kit") for (auto& c : prog) names += chordName(c) + " ";
    fInfo->setText(std::to_string(fAi.generated.size()) + " notes " + names);
    fNotes->set(fAi.generated);
  }
  std::string describe() const override { return "generate"; }

 private:
  AiServices& fAi;
  std::vector<Button*> fModes;
  Button *fGenre, *fKeyBtn;
  ui::NumberField* fBars;
  NotesView* fNotes;
  Label* fInfo;
  std::string fMode = "Kit", fG = "House";
  MusicKey fKey;
  uint32_t fSeed = 1;
};
}  // namespace

View* AiServices::openGenerate() { return win.openLayer(std::make_unique<GenerateView>(*this), {80, 60}, false, true); }

// ======================================================================= Split into stems

namespace {
// what the split gave: the audio, its picture and its level
struct Heard {
  StemPart part;
  std::vector<std::pair<float, float>> pic;  // lowest and highest sample of each column
  double db = -120;                          // average level
  bool on = true;                            // becomes a track
  double seconds() const { return part.L && part.rate > 0 ? part.L->size() / part.rate : 0; }
  bool silent() const { return db < -60; }
};

// job thread: the stem back at the song audio's own rate and length, so it lies exactly where the mix lay
Heard heardOf(Audio a, const Audio& in, const std::string& name, uint32_t color) {
  if (std::fabs(a.sr - in.sr) > 1e-9) a = resample(a, in.sr);
  a = stereo(a);
  Heard h;
  double e = 0;
  const size_t n = in.frames(), cols = 480;
  for (auto& c : a.ch) c.resize(n, 0.f);
  for (size_t i = 0; i < cols && n; ++i) {
    const size_t s0 = n * i / cols, s1 = std::min(n, std::max(s0 + 1, n * (i + 1) / cols));
    float lo = 0, hi = 0;
    for (size_t k = s0; k < s1; ++k) {
      for (auto& c : a.ch) { lo = std::min(lo, c[k]); hi = std::max(hi, c[k]); }
      e += (double)a.ch[0][k] * a.ch[0][k] + (double)a.ch[1][k] * a.ch[1][k];
    }
    h.pic.push_back({lo, hi});
  }
  if (n) h.db = 10 * std::log10(std::max(1e-12, e / (2.0 * n)));
  h.part = {name, color, std::make_shared<const std::vector<float>>(std::move(a.ch[0])), std::make_shared<const std::vector<float>>(std::move(a.ch[1])), in.sr};
  return h;
}

// one stem's waveform; a click plays it from there. Only the thin strip around the line is drawn again while it plays
class StemLane : public View {
 public:
  StemLane(const Heard& h, float peak) : fH(h), fPeak(std::max(1e-4f, peak)) { height(28).grow().shrink(1); cursor = fn::Cursor::Point; }
  std::function<void(double part)> onPick;
  void line(double part) {  // 0..1, < 0 = none
    const float x = part < 0 ? -1 : (float)(part * bounds().width());
    if (std::fabs(x - fX) < 0.5f && (x < 0) == (fX < 0)) return;
    for (float q : {fX, x}) if (q >= 0) invalidate(SkRect::MakeXYWH(q - 2, 0, 4, bounds().height()));
    fX = x;
  }
  void dim(bool d) { if (d != fDim) { fDim = d; invalidate(); } }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const float w = bounds().width(), h = bounds().height();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), p);
    p.setAntiAlias(false);
    p.setColor(SkColorSetA(fH.part.color, fDim ? 0x55 : 0xe6));
    const SkRect clip = c->getLocalClipBounds();
    const size_t n = fH.pic.size();
    for (int i = std::max(0, (int)clip.left() - 1); i < std::min((int)w, (int)clip.right() + 2) && n; ++i) {
      auto [lo, hi] = fH.pic[std::min(n - 1, (size_t)(i / w * n))];
      const float m = h / 2, k = (h / 2 - 2) / fPeak;
      c->drawRect(SkRect::MakeLTRB((float)i, m - std::max(.5f, std::min(m, hi * k)), i + 1.f, m + std::max(.5f, std::min(m, -lo * k))), p);
    }
    if (fX < 0) return;
    p.setColor(x.th.ink);
    c->drawRect(SkRect::MakeXYWH(fX - .75f, 0, 1.5f, h), p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return e.kind == PointerEvent::Up;
    if (onPick) onPick(std::clamp(p.x() / std::max(1.f, bounds().width()), 0.f, 0.999f));
    return true;
  }
  std::string describe() const override { return "lane " + fH.part.name; }

 private:
  const Heard& fH;
  float fPeak, fX = -1;
  bool fDim = false;
};

class SplitView : public Panel {
 public:
  SplitView(AiServices& ai, const std::string& path, const std::string& clip) : Panel(560, "Split into stems"), fAi(ai), fPath(path), fClip(clip) {
    View* f = add<View>();
    f->row().gap(6).alignItems(1);
    fFile = f->add<Label>("", 2, Label::Lab);
    fFile->grow();
    f->add<Button>("Choose audio…", [this] {
      window()->host().openFileDialog([this](std::vector<std::string> p) { if (!p.empty()) { fPath = p[0]; fClip.clear(); if (!fBusy) showParts({}); refresh(); } });
    });
    for (auto& m : stemModels()) {
      View* row = add<View>();
      row->row().gap(8).alignItems(1);
      auto* b = row->add<Button>(m.label, [this, k = m.key] { fKey = k; fKeep.clear(); refresh(); });
      b->width(210);
      fModelBtns.push_back({m.key, b});
      row->add<Label>(m.model + " · " + m.best, 1, Label::Mut)->grow().shrink(1);
    }
    fStems = add<View>();
    fStems->row().gap(10).wrap();
    fPhase = add<Label>("", 1, Label::Mut);
    fBar = add<Bar>();
    View* bot = add<View>();
    bot->row().gap(6).justify(2);
    fGo = bot->add<Button>("Split", [this] { go(); });
    fListen = add<View>();
    fListen->gap(4);
    fListen->setHidden(true);
    refresh();
  }
  ~SplitView() override { drop(); }
  void refresh() {
    fFile->setText(fPath.empty() ? "No audio chosen" : U8(fs::u8path(fPath).filename()));
    const StemModel* m = stemModel(fKey);
    for (auto& [k, b] : fModelBtns) b->setOn(k == fKey);
    fStems->clearChildren();
    if (fKeep.size() != m->stems.size()) fKeep.assign(m->stems.size(), true);
    for (size_t i = 0; i < m->stems.size(); ++i) {
      View* s = fStems->add<View>();
      s->row().gap(4).alignItems(1);
      s->add<ui::Toggle>(fKeep[i], [this, i](bool on) { fKeep[i] = on; });
      s->add<Label>(m->stems[i], 2, Label::Lab);
    }
    const bool rt = fAi.store.installed(ModelStore::onnxRuntime(fAi.platform)) || m->family == 0;
    const bool have = m->family == 0 || fAi.store.installed(m->file);
    fPhase->setText(m->family == 0 ? "Built in: nothing to download." :
                    std::string(have ? "Model ready." : "Downloads " + f1(m->file.mb) + " MB once") + (rt ? "" : " + ONNX Runtime (" + f1(ModelStore::onnxRuntime(fAi.platform).mb) + " MB)") +
                    ", then works offline.");
    relayout();
  }
  void go() {
    if (fBusy) { fCancel = true; fGo->setText("Stopping…"); return; }
    if (fPath.empty()) { window()->notify("Choose an audio file (WAV) first.", 2); return; }
    showParts({});
    fBar->set(0);
    fBusy = true;
    fCancel = false;
    fGo->setText("Stop");
    const std::string key = fKey, path = fPath, clip = fClip;
    std::vector<bool> keep = fKeep;
    AiServices* A = &fAi;
    SplitView* self = this;
    Window* w = &fAi.win;  // not window(): a panel can start a job before it is attached (the constructor)
    auto alive = [w, self, l = life()] { return !l.expired() && w->hasLayer(self); };
    fAi.work([A, key, path, clip, keep, self, w, alive, this](Jobs::Cancel) -> std::function<void()> {
      Audio in;
      std::string err;
      SplitResult res;
      bool ok = readWav(path, in, err);
      if (std::getenv("FN_VERBOSE")) std::printf("split job: read %d\n", (int)ok);
      if (ok)
        ok = A->splitter.split(key, in, keep, res, [A, self, w, alive](const SplitProgress& p) {
          A->jobs.post([self, p, alive] {
            if (!alive()) return;
            self->fPhase->setText(p.phase == "runtime" ? "Getting ONNX Runtime… " + f1(p.mb) + " MB"
                                  : p.phase == "download" ? "Downloading the model… " + f1(p.mb) + " MB"
                                  : p.phase == "load" ? "Loading the model…" : p.phase == "run" ? "Splitting…" : "Done");
            self->fBar->set(p.frac);
          });
        }, fCancel, err);
      if (std::getenv("FN_VERBOSE")) std::printf("split job: split %d %s\n", (int)ok, err.c_str());
      std::vector<std::string> files;
      auto parts = std::make_shared<std::vector<Heard>>();
      if (ok) {
        const std::string out = A->dir + "/stems/" + U8(fs::u8path(path).stem()) + "-" + key;
        std::error_code ec;
        fs::create_directories(fs::u8path(out), ec);
        for (size_t i = 0; i < res.stems.size(); ++i) {
          if (res.stems[i].ch.empty()) continue;
          const std::string f = out + "/" + (i < res.names.size() ? res.names[i] : "stem" + std::to_string(i)) + ".wav";
          if (writeWav(f, res.stems[i], err)) files.push_back(f);
          const StemModel* m = stemModel(key);
          parts->push_back(heardOf(std::move(res.stems[i]), in, i < res.names.size() ? res.names[i] : "Stem " + std::to_string(i + 1),
                                   i < m->colors.size() ? m->colors[i] : 0xff4cc9f0));
          parts->back().on = !parts->back().silent();
        }
        parts->insert(parts->begin(), heardOf(in, in, "Original", 0xffc9ccd6));
      }
      const double secs = res.seconds;
      if (std::getenv("FN_VERBOSE")) std::printf("split job: wrote %d\n", (int)files.size());
      return [A, self, alive, ok, err, files, secs, path, clip, parts] {
        A->lastSplitInfo = ok ? std::to_string(files.size()) + " stems in " + f1(secs) + " s" : err;
        if (!alive()) return;
        self->fBusy = false;
        self->fGo->setText("Split");
        if (!ok) { self->fPhase->setText(err == "stopped" ? "Stopped." : "Could not split: " + err); return; }
        self->fFolder = files.empty() ? A->dir : U8(fs::u8path(files[0]).parent_path());
        self->fPhase->setText(A->lastSplitInfo + ". Also saved in " + self->fFolder);
        self->fBar->set(1);
        self->fDoneClip = clip;
        self->fDoneName = U8(fs::u8path(path).stem());
        self->showParts(std::move(*parts));
      };
    });
  }

  // ---- listen, compare, choose: a row for the original and one for each stem
  void showParts(std::vector<Heard> v) {
    drop();
    fListen->clearChildren();
    fRows.clear();
    fParts = std::move(v);
    fAt = fFrom = 0;
    fAdd = nullptr;
    fListen->setHidden(fParts.empty());
    if (fParts.empty()) { relayout(); return; }
    fListen->add<Label>("Listen, then choose which ones become tracks", 2, Label::Ink, 600);
    float peak = 0;
    for (auto& q : fParts[0].pic) peak = std::max({peak, -q.first, q.second});
    for (size_t i = 0; i < fParts.size(); ++i) {
      Heard& h = fParts[i];
      View* r = fListen->add<View>();
      r->row().gap(8).alignItems(1);
      if (i) {
        auto* t = r->add<ui::Toggle>(h.on, [this, i](bool on) { fParts[i].on = on; fRows[i].lane->dim(!on); choose(); });
        t->tip = "On: " + h.part.name + " becomes a track";
      } else r->add<View>()->width(30);
      Row w;
      w.play = r->add<Button>("▶", [this, i] { if (fPlaying == (int)i) hush(); else play((int)i, place()); });
      w.play->width(34);
      w.play->tip = i ? "Listen to " + h.part.name + ". While another one plays, it goes on from the same place" : std::string("Listen to the audio before the split");
      Label* n = r->add<Label>(h.part.name, 2, Label::Ink);
      n->oneLine().width(104);
      w.lane = r->add<StemLane>(h, peak);
      w.lane->tip = "Click to listen from here";
      w.lane->onPick = [this, i](double p) { fFrom = p * fParts[i].seconds(); play((int)i, fFrom); };
      w.lane->dim(i && !h.on);
      Label* l = r->add<Label>(h.silent() ? "silent" : f1(h.db) + " dB", 1, Label::Mut);
      l->oneLine().width(56);
      fRows.push_back(w);
    }
    View* b = fListen->add<View>();
    b->row().gap(6).alignItems(1);
    b->add<Label>(fDoneClip.empty() ? "" : "They take the place of the clip.", 1, Label::Mut)->grow().shrink(1);
    fAdd = b->add<Button>("", [this] { addTracks(); });
    fAdd->setOn(true);
    choose();
    relayout();
  }
  void choose() {
    size_t n = 0;
    for (size_t i = 1; i < fParts.size(); ++i) n += fParts[i].on;
    fAdd->setText(n == 0 ? "Choose a stem" : n == 1 ? "Add 1 track" : "Add " + std::to_string(n) + " tracks");
    fAdd->setEnabled(n > 0);
  }
  double place() const { return fPlaying >= 0 ? fAt + (now() - fT0) : fFrom; }  // where the next one starts: the same place
  void play(int i, double at) {
    if (!fAi.bridge.hear || i >= (int)fParts.size()) return;
    const double len = fParts[(size_t)i].seconds();
    if (at >= len) at = 0;
    if (fPlaying >= 0) quiet();
    fTicket = fAi.bridge.hear(fParts[(size_t)i].part, at);
    fPlaying = i;
    fAt = at;
    fT0 = now();
    fRows[(size_t)i].play->setText("■");
    fRows[(size_t)i].play->setOn(true);
    animate();
  }
  void quiet() {  // the row only
    Row& r = fRows[(size_t)fPlaying];
    r.play->setText("▶");
    r.play->setOn(false);
    r.lane->line(-1);
    fPlaying = -1;
  }
  void hush() {
    if (fPlaying < 0) return;
    quiet();
    if (fAi.bridge.hush) fAi.bridge.hush();
  }
  bool tick(double t) override {
    if (fPlaying < 0) return false;
    const double len = fParts[(size_t)fPlaying].seconds(), at = fAt + (t - fT0);
    if (at >= len || !fAi.bridge.hearing(fTicket)) { quiet(); return false; }  // its end, or another sound took over
    fRows[(size_t)fPlaying].lane->line(at / len);
    return true;
  }
  void stilled() override { hush(); }
  // the audio is let go: stopped, and once the sound engine has faded it out it gives its hold on the samples back
  void drop() {
    if (fParts.empty()) return;
    const bool mine = fPlaying >= 0;
    fPlaying = -1;
    if (mine && fAi.bridge.hush) fAi.bridge.hush();
    if (!fTicket) return;
    fTicket = 0;
    AiServices* A = &fAi;
    A->work([A](Jobs::Cancel) -> std::function<void()> {
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
      return [A] { if (A->bridge.hearing) A->bridge.hearing(0); };
    });
  }
  void addTracks() {
    std::vector<StemPart> v;
    for (size_t i = 1; i < fParts.size(); ++i) if (fParts[i].on) v.push_back(fParts[i].part);
    if (v.empty()) return;
    hush();
    std::string said;
    Window* w = window();
    if (fAi.bridge.addStems && fAi.bridge.addStems(fDoneClip, v, fDoneClip.empty() ? fDoneName : "the clip", said)) {
      w->notify(said, 1);
      w->closeLayer(this);
      return;
    }
    fPhase->setText(said.empty() ? "No song is open. The stems are saved in " + fFolder : said);
  }
  std::string describe() const override { return "split"; }
  Label* fPhase;
  Bar* fBar;
  Button* fGo;
  bool fBusy = false;
  std::atomic<bool> fCancel{false};

 private:
  AiServices& fAi;
  std::string fPath, fClip, fKey = "n4";  // fClip: the song's clip that plays fPath, "" = a file
  Label* fFile;
  View* fStems;
  // after the split
  struct Row { Button* play = nullptr; StemLane* lane = nullptr; };
  std::vector<Heard> fParts;  // [0] = the original
  std::vector<Row> fRows;
  View* fListen = nullptr;
  Button* fAdd = nullptr;
  std::string fDoneClip, fDoneName, fFolder;
  int fPlaying = -1, fTicket = 0;
  double fAt = 0, fT0 = 0, fFrom = 0;  // it plays from fAt since fT0; fFrom: where a click last put the start
  std::vector<bool> fKeep;
  std::vector<std::pair<std::string, Button*>> fModelBtns;
};
}  // namespace

View* AiServices::openSplit(const std::string& wav, const std::string& clip) { return win.openLayer(std::make_unique<SplitView>(*this, wav, clip), {70, 60}, false, false); }

// ======================================================================= AI voices (stage 15b)

namespace {
class VoiceView : public Panel {
 public:
  VoiceView(AiServices& ai, const std::string& path) : Panel(560, "AI voices"), fAi(ai), fPath(path) {
    fModel = add<Label>("", 1, Label::Mut);
    View* f = add<View>();
    f->row().gap(6).alignItems(1);
    fFile = f->add<Label>("", 2, Label::Lab);
    fFile->grow();
    f->add<Button>("Choose recording…", [this] {
      window()->host().openFileDialog([this](std::vector<std::string> p) { if (!p.empty()) { fPath = p[0]; refresh(); } });
    })->tip = "A WAV of singing or talking: it is sung again with the voice you pick";
    add<Label>("Voice", 2, Label::Lab);
    fList = add<View>();
    fList->gap(3);
    View* mk = add<View>();
    mk->row().gap(6).alignItems(1);
    mk->add<Button>("Make a voice from an example…", [this] {
      window()->host().openFileDialog([this](std::vector<std::string> p) { if (!p.empty()) make(p[0]); });
    })->tip = "10 to 30 seconds of one person singing or talking (a WAV); the voice is kept for every song";
    fPhase = add<Label>("", 1, Label::Mut);
    fBar = add<Bar>();
    View* bot = add<View>();
    bot->row().gap(6).justify(2);
    fGo = bot->add<Button>("Sing with this voice", [this] { go(); });
    refresh();
  }
  void refresh() {
    fFile->setText(fPath.empty() ? "No recording chosen" : U8(fs::u8path(fPath).filename()));
    const double mb = fAi.voice.downloadMb();
    fModel->setText("OpenVoice V2 (MyShell, MIT) on this computer's processor. " +
                    (mb > 0.05 ? "Downloads " + f1(mb) + " MB once, then works offline." : std::string("Model ready.")));
    fVoices = fAi.voice.voices();
    if (fSel.empty() && !fVoices.empty()) fSel = fVoices[0].id;
    fList->clearChildren();
    fBtns.clear();
    for (auto& v : fVoices) {
      View* row = fList->add<View>();
      row->row().gap(8).alignItems(1);
      auto* b = row->add<Button>(v.name, [this, id = v.id] { fSel = id; for (auto& [k, x] : fBtns) x->setOn(k == fSel); });
      b->width(180);
      b->setOn(v.id == fSel);
      fBtns.push_back({v.id, b});
      row->add<Label>(v.builtin ? v.from + " (built in)" : v.from, 1, Label::Mut)->grow().shrink(1);
      if (!v.builtin)
        row->add<Button>("✕", [this, id = v.id] {
          fAi.voice.removeVoice(id);
          if (fSel == id) fSel.clear();
          refresh();
        })->tip = "Forget this voice";
    }
    relayout();
  }
  void make(const std::string& wav) {
    if (fBusy) { window()->notify("Wait for the current AI job to finish.", 2); return; }
    fBusy = true;
    fCancel = false;
    fPhase->setText("Listening to the voice…");
    AiServices* A = &fAi;
    VoiceView* self = this;
    Window* w = &fAi.win;
    auto alive = [w, self, l = life()] { return !l.expired() && w->hasLayer(self); };
    fAi.work([A, wav, self, alive](Jobs::Cancel c) -> std::function<void()> {
      Audio ex;
      std::string err;
      Voice v;
      bool ok = readWav(wav, ex, err);
      if (ok && !A->voice.encRun) ok = A->voice.ready([A, self, alive](double f, double mb) {
        A->jobs.post([self, f, mb, alive] { if (alive()) { self->fPhase->setText("Downloading the voice model… " + f1(mb) + " MB"); self->fBar->set(f); } });
      }, c, err);
      const std::string name = U8(fs::u8path(wav).stem());
      if (ok) ok = A->voice.makeVoice(name, "made from " + U8(fs::u8path(wav).filename()), ex, v, err);
      return [A, self, alive, ok, err, v] {
        A->lastVoiceInfo = ok ? "voice " + v.name + " made" : err;
        if (!alive()) return;
        self->fBusy = false;
        if (!ok) { self->fPhase->setText("Could not make the voice: " + err); return; }
        self->fSel = v.id;
        self->refresh();
        self->fPhase->setText("Saved the voice " + v.name + ". Pick a recording and press Sing.");
      };
    });
  }
  void go() {
    if (fBusy) { fCancel = true; fGo->setText("Stopping…"); return; }
    if (fPath.empty()) { window()->notify("Choose a recording (WAV) first.", 2); return; }
    const Voice* pick = nullptr;
    for (auto& v : fVoices) if (v.id == fSel) pick = &v;
    if (!pick) { window()->notify("Choose a voice first (or make one from an example).", 2); return; }
    fBusy = true;
    fCancel = false;
    fGo->setText("Stop");
    const std::string path = fPath;
    const Voice v = *pick;
    AiServices* A = &fAi;
    VoiceView* self = this;
    Window* w = &fAi.win;
    auto alive = [w, self, l = life()] { return !l.expired() && w->hasLayer(self); };
    fAi.work([A, path, v, self, alive, this](Jobs::Cancel) -> std::function<void()> {
      const auto t0 = std::chrono::steady_clock::now();
      Audio in, out;
      std::string err, file;
      auto say = [A, self, alive](const std::string& s, double f) {
        A->jobs.post([self, s, f, alive] { if (alive()) { self->fPhase->setText(s); self->fBar->set(f); } });
      };
      bool ok = readWav(path, in, err);
      if (ok && !A->voice.encRun) ok = A->voice.ready([&](double f, double mb) { say("Downloading the voice model… " + f1(mb) + " MB", f); }, fCancel, err);
      if (ok) ok = A->voice.sing(in, v, out, [&](double f) { say("Singing with " + v.name + "…", f); }, fCancel, err);
      if (ok) {
        const std::string dir = A->dir + "/voice-ai/out";
        std::error_code ec;
        fs::create_directories(fs::u8path(dir), ec);
        std::string safe;
        for (char c : v.name) safe += std::isalnum((unsigned char)c) ? c : '-';
        file = dir + "/" + U8(fs::u8path(path).stem()) + "-" + safe + ".wav";
        ok = writeWav(file, out, err);
      }
      const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      return [A, self, alive, ok, err, file, secs, v] {
        A->lastVoiceInfo = ok ? "sung with " + v.name + " in " + f1(secs) + " s" : err;
        if (!alive()) return;
        self->fBusy = false;
        self->fGo->setText("Sing with this voice");
        if (!ok) { self->fPhase->setText(err == "stopped" ? "Stopped." : "Could not sing: " + err); return; }
        const std::string added = A->bridge.addAudio ? A->bridge.addAudio({file}, v.name + " voice") : "";
        self->fPhase->setText("Done in " + f1(secs) + " s. " + (added.empty() ? "Saved as " + file : added));
        self->fBar->set(1);
      };
    });
  }
  std::string describe() const override { return "voices"; }
  Label* fPhase;
  Bar* fBar;
  Button* fGo;
  bool fBusy = false;
  std::atomic<bool> fCancel{false};
  std::string fSel;

 private:
  AiServices& fAi;
  std::string fPath;
  Label *fFile, *fModel;
  View* fList;
  std::vector<Voice> fVoices;
  std::vector<std::pair<std::string, Button*>> fBtns;
};
}  // namespace

View* AiServices::openVoices(const std::string& wav) { return win.openLayer(std::make_unique<VoiceView>(*this, wav), {80, 60}, false, false); }

// ======================================================================= Samples (listening)

namespace {
class SamplesView : public Panel {
 public:
  explicit SamplesView(AiServices& ai) : Panel(620, "Samples: listen, find similar, fits this song"), fAi(ai) {
    View* r = add<View>();
    r->row().gap(6).alignItems(1);
    r->add<Button>("Add folder…", [this] {
      window()->host().openFileDialog([this](std::vector<std::string> p) {
        if (p.empty()) return;
        std::error_code ec;
        fAi.samples.addFolder(fs::is_directory(fs::u8path(p[0]), ec) ? p[0] : U8(fs::u8path(p[0]).parent_path()));
        listen();
      });
    })->tip = "Pick a sample: its whole folder (and the folders inside) joins the library";
    r->add<Button>("Listen now", [this] { listen(); });
    fFit = r->add<ui::Toggle>(false, [this](bool) { fill(); });
    r->add<Label>("Fits this song", 2, Label::Lab);
    fInfo = r->add<Label>("", 1, Label::Mut);
    fInfo->grow();
    auto* sv = add<ScrollView>();
    sv->height(380);
    fList = sv->content();
    fList->gap(2);
    fill();
    if (fAi.samples.todo()) listen();  // what is new gets listened to while the song is stopped
  }
  void listen() {
    if (fAi.bridge.playing && fAi.bridge.playing()) { fInfo->setText("Listening waits until the song stops."); return; }
    if (fBusy || !fAi.samples.todo()) { fill(); return; }
    fBusy = true;
    fInfo->setText("Listening… " + std::to_string(fAi.samples.todo()) + " to go");
    // the library is only touched by this job until it reports back
    AiServices* A = &fAi;
    Window* w = &fAi.win;  // not window(): a panel can start a job before it is attached (the constructor)
    SamplesView* self = this;
    fAi.work([A, w, self, l = life()](Jobs::Cancel c) -> std::function<void()> {
      A->samples.runIdle(1 << 30, c);
      return [A, w, self, l] {
        A->saveSamples();
        if (l.expired() || !w->hasLayer(self)) return;
        self->fBusy = false;
        self->fill();
      };
    });
  }
  void fill() {
    if (fBusy) return;
    fList->clearChildren();
    SongKey sk;
    if (song::Song* s = fAi.bridge.song ? fAi.bridge.song() : nullptr) {
      std::vector<std::pair<int, double>> notes;
      for (auto& t : s->tracks) for (auto& c : t.clips) for (auto& n : c.notes) notes.push_back({n.p, n.l});
      sk = songKeyFromNotes(notes, s->bpm);
    }
    std::vector<std::pair<const Sample*, double>> rows;
    if (fSeed.fp.size()) rows = fAi.samples.similar(fSeed, 200, fSeedPath);
    else for (auto& s : fAi.samples.samples()) rows.push_back({&s, -1});
    int shown = 0;
    for (auto& [s, score] : rows) {
      Fit f = SampleLibrary::fits(s->a, sk);
      if (fFit->on() && (f.key == 0 || f.tempo == 0 || s->a.v < 2)) continue;
      if (++shown > 300) break;
      View* row = fList->add<View>();
      row->row().gap(8).alignItems(1);
      std::string words;
      for (auto& x : s->a.words) words += x + " ";
      auto* b = row->add<Button>(s->name, [this, s = s] { fSeed = s->a; fSeedPath = s->path; fInfo->setText("Like " + s->name); fill(); });
      b->width(220);
      b->tip = "Find similar";
      row->add<Label>(words, 1, Label::Accent)->width(130);
      row->add<Label>(keyName(s->a.keyRoot, s->a.keyMode) + (s->a.bpm > 0 ? " · " + std::to_string((int)std::lround(s->a.bpm)) + " BPM" : ""), 1, Label::Mut)->width(110);
      row->add<Label>(score >= 0 ? f1(score * 100) + " %" : (sk.root >= 0 ? f.why : s->a.kind), 1, Label::Mut)->grow().shrink(1);
    }
    if (!shown) fList->add<Label>(fAi.samples.samples().empty() ? "Add a folder of samples to start." : "Nothing fits.", 2, Label::Mut);
    if (fSeed.fp.empty())
      fInfo->setText(std::to_string(fAi.samples.samples().size()) + " samples" + (fAi.samples.todo() ? ", " + std::to_string(fAi.samples.todo()) + " not listened to yet" : ""));
    relayout();
  }
  std::string describe() const override { return "samples"; }
  bool fBusy = false;

 private:
  AiServices& fAi;
  ui::Toggle* fFit;
  Label* fInfo;
  View* fList;
  SampleInfo fSeed;
  std::string fSeedPath;
};
}  // namespace

View* AiServices::openSamples() { return win.openLayer(std::make_unique<SamplesView>(*this), {60, 60}, false, true); }

// ======================================================================= Cortex models

namespace {
class CortexView : public Panel {
 public:
  explicit CortexView(AiServices& ai) : Panel(520, "Cortex models"), fAi(ai) {
    fInfo = add<Label>("Asking the model store…", 1, Label::Mut);
    fList = add<View>();
    fList->gap(4);
    AiServices* A = &fAi;
    Window* w = &ai.win;
    CortexView* self = this;
    fAi.work([A, w, self, l = life()](Jobs::Cancel) -> std::function<void()> {
      std::string err;
      bool online = false;
      const bool ok = A->cortex.refresh(err, &online);
      return [A, w, self, l, ok, err, online] {
        if (l.expired() || !w->hasLayer(self)) return;
        self->fInfo->setText(ok ? (online ? "Real-instrument models for Cortex: download once, then they play offline." : "Offline: the last known list.")
                                : "Could not read the model list: " + err);
        self->fill();
      };
    });
  }
  void fill() {
    fList->clearChildren();
    for (auto& m : fAi.cortex.models()) {
      View* row = fList->add<View>();
      row->row().gap(8).alignItems(1);
      row->add<Label>(m.name, 2, Label::Ink, 600)->width(170);
      row->add<Label>(f1(m.bytes / 1048576) + " MB · " + m.licence, 1, Label::Mut)->grow();
      auto* b = row->add<Button>(m.have ? "Installed" : "Download", nullptr);
      b->setEnabled(!m.have);
      b->onClick = [this, id = m.id, b] { download(id, b); };
    }
    relayout();
  }
  void download(const std::string& id, Button* b) {
    b->setText("0 %");
    b->setEnabled(false);
    AiServices* A = &fAi;
    Window* w = &fAi.win;
    CortexView* self = this;
    fAi.work([A, w, self, l = life(), id, b](Jobs::Cancel c) -> std::function<void()> {
      std::string err;
      const bool ok = A->cortex.download(id, [A, w, self, l, b](double f, double) {
        A->jobs.post([w, self, l, b, f] { if (!l.expired() && w->hasLayer(self)) b->setText(std::to_string((int)(f * 100)) + " %"); });
      }, c, err);
      return [w, self, l, ok, err] {
        if (l.expired() || !w->hasLayer(self)) return;
        if (!ok) self->fInfo->setText("Download failed: " + err);
        self->fill();
      };
    });
  }
  std::string describe() const override { return "cortex models"; }

 private:
  AiServices& fAi;
  Label* fInfo;
  View* fList;
};
}  // namespace

View* AiServices::openCortex() { return win.openLayer(std::make_unique<CortexView>(*this), {90, 70}, false, true); }

}  // namespace fn::ai
