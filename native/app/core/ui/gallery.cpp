// Fortuan Native (task NUI stage 4): see gallery.h.
#include "core/ui/gallery.h"

#include <cmath>
#include <cstdio>

#include "include/core/SkCanvas.h"
#include "yoga/Yoga.h"

namespace fn::ui {

// ---- shapes

void ShapesView::paint(SkCanvas* c, const Ctx& x) {
  c->save();
  c->clipRect(bounds());
  fScene.draw(c, x.text, bounds().width(), bounds().height(), fT, panX, panY, zoom);
  c->restore();
}

bool ShapesView::tick(double now) {
  if (fLast >= 0) fT += std::min(now - fLast, 0.1);
  fLast = now;
  invalidate();
  bool go = playing && !hidden() && window() && !window()->root()->hidden();
  for (View* p = parent(); p && go; p = p->parent()) go = !p->hidden();
  if (!go) fLast = -1;
  return go;
}

bool ShapesView::scroll(const ScrollEvent& e, SkPoint p) {
  if (e.mods & kCtrl) {
    float nz = std::clamp(zoom * std::exp(-e.dy * 0.01f), 0.25f, 8.f), k = nz / zoom;
    panX = p.x() - (p.x() - panX) * k;
    panY = p.y() - (p.y() - panY) * k;
    zoom = nz;
  } else {
    panX += e.dx;
    panY += e.dy;
  }
  invalidate();
  return true;
}

// ---- gallery

namespace {
// the window's background: a right-click that no widget used opens the context menu
struct ContextBox : Box {
  ContextBox() : Box(Box::None) {}
  std::function<void(SkPoint)> onContext;
  bool hitSelf(SkPoint) const override { return true; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 1 || !onContext) return false;
    onContext({winRect().x() + p.x(), winRect().y() + p.y()});
    return true;
  }
};
}  // namespace

static View* section(View* parent, const std::string& title, float w = 0) {
  Box* b = parent->add<Box>(Box::Panel, 6, true);
  b->padding(12).gap(10);
  if (w > 0) b->width(w);
  if (!title.empty()) b->add<Label>(title, 1, Label::Mut, 600);
  return b;
}

static View* line(View* parent, float gap = 8) {
  View* r = parent->add<View>();
  r->row().alignItems(1).gap(gap);
  return r;
}

void openThemeMenu(Window& w, Gallery& g) {
  std::vector<MenuItem> items;
  for (const std::string& id : Theme::ids()) {
    Theme t = Theme::load(id);
    MenuItem it;
    it.label = t.name;
    it.check = true;
    it.checked = id == w.theme().id;
    it.run = [&w, &g, id] {
      w.setTheme(id);
      g.themeBtn->setText("Theme: " + w.theme().name);
    };
    items.push_back(std::move(it));
  }
  SkRect r = g.themeBtn->winRect();
  openMenu(w, std::move(items), {r.x(), r.bottom() + 4});
}

Gallery buildGallery(Window& w, int shapes) {
  Gallery g;
  auto root = std::make_unique<ContextBox>();
  ContextBox* rootV = root.get();
  root->padding(16).gap(12);

  // header
  View* hdr = line(root.get(), 10);
  hdr->add<Label>("Fortuan Native", 4, Label::Ink, 600);
  hdr->add<Label>("UI toolkit · stage 4", 2, Label::Mut);
  hdr->add<View>()->grow();
  g.themeBtn = hdr->add<Button>("Theme: " + w.theme().name);
  g.themeBtn->tip = "Colours from the page's theme files (themes/*.tokens.json)";
  hdr->add<Label>("Interface size", 1, Label::Lab);
  g.size = hdr->add<Slider>(110.f);
  g.size->setValue((1 - 0.5f) / 1.5f);
  g.size->onRelease = true;
  g.size->defaultValue = (1 - 0.5f) / 1.5f;
  g.size->tip = "Interface size 75 % to 150 % (Cmd/Ctrl + = / - / 0)";
  g.size->onChange = [&w](float v) { w.setZoom(0.5f + std::round(v * 30) * 0.05f); };

  g.tabs = root->add<Tabs>();
  g.tabs->grow();

  // ---- Widgets tab
  View* pw = g.tabs->addTab("Widgets");
  pw->row().wrap().gap(12);
  YGNodeStyleSetAlignContent(pw->node(), YGAlignFlexStart);

  View* s = section(pw, "BUTTONS", 300);
  View* r = line(s);
  g.playBtn = r->add<Button>("Play");
  r->add<Button>("Loop")->toggles();
  Button* dis = r->add<Button>("Disabled");
  dis->setEnabled(false);
  r = line(s);
  Button* tipB = r->add<Button>("Hover for a tooltip");
  tipB->tip = "Tooltips open after 0.6 s of hover, on the one frame clock";
  Button* ctr = r->add<Button>("Count 0");
  auto count = std::make_shared<int>(0);
  ctr->onClick = [ctr, count] { ctr->setText("Count " + std::to_string(++*count)); };

  s = section(pw, "TOGGLES", 220);
  const char* tnames[] = {"Follow playhead", "Metronome", "Snap to grid"};
  for (int i = 0; i < 3; ++i) {
    r = line(s);
    Toggle* t = r->add<Toggle>(i != 1);
    if (i == 0) g.toggle = t;
    r->add<Label>(tnames[i], 2, Label::Lab);
  }

  s = section(pw, "DIALS (SHAPE ONLY; MATERIALS IN STAGE 5)");
  r = line(s, 6);
  g.dial = r->add<Dial>("Volume", 42.f);
  g.dial->defaultValue = 0.75f;
  g.dial->format = [](float v) {
    double db = v <= 0 ? -INFINITY : 40 * std::log10(v / 0.75);
    char b[32];
    if (std::isinf(db)) return std::string("−∞ dB");
    std::snprintf(b, sizeof b, "%+.1f dB", db);
    std::string t = b;
    if (t[0] == '-') t = "\xE2\x88\x92" + t.substr(1);
    return t;
  };
  g.dial->setValue(0.75f);
  Dial* pan = r->add<Dial>("Pan", 42.f);
  pan->bipolar = true;
  g.pan = pan;
  pan->format = [](float v) {
    int p = (int)std::lround((v - 0.5f) * 200);
    return p == 0 ? std::string("C") : std::to_string(std::abs(p)) + (p < 0 ? " L" : " R");
  };
  pan->setValue(0.49f);
  pan->setValue(0.5f);
  Dial* cut = r->add<Dial>("Cutoff", 42.f);
  cut->format = [](float v) {
    double hz = 20 * std::pow(1000.0, v);
    char b[32];
    if (hz >= 1000) std::snprintf(b, sizeof b, "%.2f kHz", hz / 1000);
    else std::snprintf(b, sizeof b, "%.0f Hz", hz);
    return std::string(b);
  };
  cut->setValue(0.62f);
  r->add<Dial>("Res", 28.f)->setValue(0.3f);
  // a dial for each job (Ilja's picks, 22 Dec 2026): the same bar, drawn by what the dial does
  r = line(s, 6);
  {
    auto pct = [](float v) { return std::to_string((int)std::lround(v * 100)) + " %"; };
    Dial* d = r->add<Dial>("Voices", 42.f);  // few states: the bar is in pieces and it clicks
    d->steps = 8;
    g.voices = d;
    d->format = [](float v) { return std::to_string(1 + (int)std::lround(v * 7)); };
    d->setValue(4 / 7.f);
    d = r->add<Dial>("Wave", 42.f);  // a choice: only the chosen piece is lit
    d->steps = 5;
    d->pick = true;
    d->format = [](float v) { static const char* n[] = {"Sine", "Tri", "Saw", "Sqr", "Noise"}; return std::string(n[std::clamp((int)std::lround(v * 4), 0, 4)]); };
    d->setValue(0.5f);
    d->refresh();
    d = r->add<Dial>("Phase", 42.f);  // endless: a full ring, only the line
    d->endless = true;
    d->format = [](float v) { return std::to_string((int)std::lround(v * 360)) + " \xC2\xB0"; };
    d->setValue(0.3f);
    d = r->add<Dial>("Mix", 42.f);  // dry and wet: the rest of the bar is the dry part
    d->dryWet = true;
    d->format = pct;
    d->setValue(0.35f);
    d = r->add<Dial>("Drive", 60.f);  // the main dial of a device: larger, the same bar
    d->color = 0xffef4b4b;
    d->format = pct;
    d->setValue(0.7f);
    d = r->add<Dial>("Trim", 42.f);  // the quiet bar: gives no light
    d->setStyle(Dial::Quiet);
    d->format = pct;
    d->setValue(0.55f);
    d = r->add<Dial>("Rate", 42.f);  // automated (the red dot) and moved by an LFO (its curve and the dot on the bar)
    d->format = pct;
    d->setValue(0.5f);
    d->refresh();
    DialLook k;
    k.lane = k.on = true;
    k.v = 0.5f;
    k.mod = k.live = k.shown = k.wave = true;
    k.lo = -0.2f; k.hi = 0.2f; k.now = 0.14f;
    for (int i = 0; i < DialLook::kWave; ++i) k.w[i] = 0.2f * std::sin((i - 12) * 6.2831853f / 24 + 0.78f);
    d->setLook(k);
  }

  s = section(pw, "SLIDERS AND NUMBERS", 330);
  r = line(s);
  r->add<Label>("Send A", 2, Label::Lab)->width(64);
  Slider* sl = r->add<Slider>(140.f);
  sl->setValue(0.4f);
  Label* slv = r->add<Label>("40 %", 2, Label::Ink);
  slv->mono();
  sl->onChange = [slv](float v) { slv->setText(std::to_string((int)std::lround(v * 100)) + " %"); };
  // the three looks with the name and the number inside: little room, more room flat, more room sunk in
  r = line(s);
  Slider* s2 = r->add<Slider>(150.f);
  s2->setLook(Slider::Text, "Send B");
  s2->setValue(0.55f);
  {
    DialLook k;  // automated and moved by a modulator, as on a dial
    k.lane = k.on = k.mod = k.live = k.shown = true;
    k.lo = -0.15f; k.hi = 0.15f; k.now = 0.1f;
    s2->setMarks(k);
  }
  Slider* s3 = r->add<Slider>(150.f);
  s3->setLook(Slider::Flat, "Width");
  s3->setValue(0.7f);
  r = line(s);
  Slider* s4 = r->add<Slider>(150.f);
  s4->setLook(Slider::Sunk, "Pan");
  s4->bipolar = true;
  s4->format = [](float v) { const int p = (int)std::lround((v - 0.5f) * 200); return p == 0 ? std::string("C") : std::to_string(std::abs(p)) + (p < 0 ? " L" : " R"); };
  s4->setValue(0.32f);
  r = line(s);
  r->add<Label>("Tempo", 2, Label::Lab)->width(64);
  g.tempo = r->add<NumberField>(120.0, 20, 999, "BPM", 2);
  g.tempo->step = 0.01;
  r = line(s);
  r->add<Label>("Gain", 2, Label::Lab)->width(64);
  r->add<NumberField>(-6.0, -70, 24, "dB", 1);
  r = line(s);
  r->add<Label>("Delay", 2, Label::Lab)->width(64);
  NumberField* dl = r->add<NumberField>(250, 0, 2000, "ms", 0);
  dl->step = 1;

  s = section(pw, "MENUS, NOTIFICATIONS, DIALOGS", 330);
  r = line(s);
  g.menuBtn = r->add<Button>("Clip menu \xE2\x96\xBE");
  Button* nb = r->add<Button>("Notify");
  Button* db = r->add<Button>("Dialog…");
  g.status = s->add<Label>("Right-click anywhere for the same menu.", 1, Label::Mut);
  Label* status = g.status;
  auto clipMenu = [&w, status](SkPoint at) {
    auto say = [status](std::string t) { return [status, t] { status->setText("Chose: " + t); }; };
    std::vector<MenuItem> colours;
    for (const char* c : {"Red", "Orange", "Yellow", "Green", "Blue", "Violet"}) colours.push_back({c, say(c)});
    std::vector<MenuItem> fades = {{"Fade in", say("Fade in")}, {"Fade out", say("Fade out")}, {"Crossfade", say("Crossfade")}};
    MenuItem warp{"Warp", say("Warp")};
    warp.check = warp.checked = true;
    MenuItem del{"Delete", say("Delete"), "\xE2\x8C\xAB"};
    del.danger = true;
    MenuItem off{"Consolidate", {}};
    off.disabled = true;
    MenuItem col{"Colour", {}};
    col.kids = colours;
    MenuItem fd{"Fades", {}};
    fd.kids = fades;
    openMenu(w, {{"Cut", say("Cut"), "⌘X"}, {"Copy", say("Copy"), "⌘C"}, {"Paste", say("Paste"), "⌘V"}, {"-"},
                 warp, col, fd, off, {"-"}, del},
             at);
  };
  rootV->onContext = clipMenu;
  g.menuBtn->onClick = [clipMenu, mb = g.menuBtn] {
    SkRect rr = mb->winRect();
    clipMenu({rr.x(), rr.bottom() + 4});
  };
  int* nk = new int(0);  // lives as long as the app
  nb->onClick = [&w, nk] {
    const char* t[] = {"Saved “Fractals.421”", "Bounce finished: 2 stems", "Disk is almost full", "Audio device lost"};
    int k = (*nk)++ % 4;
    w.notify(t[k], k == 0 ? 0 : k);
  };
  db->onClick = [&w, status] {
    openDialog(w, "Close this project?", "You have changes that are not saved. They are lost if you close without saving.",
               {"Don't save", "Cancel", "Save"}, [status](int i) {
                 const char* n[] = {"Don't save", "Cancel", "Save"};
                 status->setText(std::string("Dialog: ") + (i < 0 ? "closed" : n[i]));
               });
  };

  // ---- Text tab
  View* pt = g.tabs->addTab("Text");
  pt->gap(12);
  s = section(pt, "");
  r = line(s);
  r->add<Label>("Name", 2, Label::Lab)->width(70);
  g.name = r->add<TextField>("Fortuan 4:2:1", "Track name", 260.f);
  r = line(s);
  r->add<Label>("Search", 2, Label::Lab)->width(70);
  TextField* search = r->add<TextField>("", "Find devices, presets, samples…", 260.f);
  Label* echo = s->add<Label>("Type, select (Shift + arrows, drag, double-click), copy and paste; input methods show "
                              "their composing text underlined.", 1, Label::Mut);
  echo->lines(2);
  search->onChange = [echo](const std::string& t) { echo->setText(t.empty() ? std::string("(empty)") : "Searching: " + t); };
  s = section(pt, "");
  s->add<Label>("Scripts and fallback", 1, Label::Mut, 600);
  s->add<Label>("Fortuan 4:2:1 · 日本語 · العربية · Ελληνικά · ✓ ♪ → −6.0 dB", 3, Label::Ink);
  Label* para = s->add<Label>(
      "Every view lays out with Yoga and draws with Skia into one GPU surface per window. A label keeps its laid-out "
      "paragraph until its text, width or theme changes, so a frame that changes a dial value repaints that dial's small "
      "area and nothing else. When nothing changes, no frame is drawn.",
      2, Label::Lab);
  para->lines(4);
  g.files = s->add<Label>("Drop files on the window or use File > Open.", 1, Label::Mut);

  // ---- List tab
  View* pl = g.tabs->addTab("List");
  g.list = pl->add<ScrollView>();
  g.list->height(360).width(420);
  Box* lb = g.list->content()->add<Box>(Box::Panel, 6, true);
  lb->padding(4, 0);
  const char* kinds[] = {"Drums", "Bass", "Pad", "Lead", "Vocals", "FX"};
  for (int i = 0; i < 60; ++i) {
    View* row = lb->add<View>();
    row->row().alignItems(1).height(26).padding(0, 10).gap(10);
    char b[48];
    std::snprintf(b, sizeof b, "%02d", i + 1);
    row->add<Label>(b, 1, Label::Mut)->mono();
    row->add<Label>(std::string(kinds[i % 6]) + " " + std::to_string(i / 6 + 1), 2, Label::Ink)->grow();
    row->add<Toggle>(i % 3 != 0);
  }

  // ---- Shapes test
  View* ps = g.tabs->addTab("Shapes test");
  g.shapes = ps->add<ShapesView>(shapes);
  g.tabs->onSelect = [sv = g.shapes](int i) {
    if (i == 3) sv->start();
  };

  // ---- Materials (stage 5)
  buildMaterialsTab(g.tabs->addTab("Materials"), g.mat);

  g.root = std::move(root);
  return g;
}

}  // namespace fn::ui
