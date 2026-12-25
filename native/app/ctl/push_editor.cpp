// Fortuan Native: the Push editor (see push_editor.h).
#include "ctl/push_editor.h"

#include <algorithm>

#include "ctl/controllers.h"
#include "ctl/push1.h"
#include "ctl/push_map.h"
#include "ctl/push_view.h"
#include "frame/frame.h"
#include "frame/store.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "core/ui/win_tab.h"
#include "include/core/SkRRect.h"

namespace fn::ctl {

using ui::Button;
using ui::Label;
using ui::MenuItem;
using ui::Toggle;
using ui::View;

namespace {
struct LayerName { const char *id, *name; };
const LayerName kLayers[] = {{"all|", "Always"}, {"all|shift", "With Shift held"}, {"all|select", "With Select held"}, {"all|delete", "With Delete held"},
                             {"p:note|", "Pads on notes"}, {"p:drum|", "Pads on drums"}, {"p:session|", "Pads on Live"},
                             {"k:device|", "Knobs on a device"}, {"k:vol|", "Knobs on volumes"}, {"k:pan|", "Knobs on pans"}};
std::string layerName(const std::string& id) {
  for (auto& l : kLayers) if (id == l.id) return l.name;
  return id;
}

struct LightName { int v; const char* name; };
const std::vector<LightName>& lightNames(PushControl::Led led) {
  static const std::vector<LightName> one = {{0, "Dark"}, {1, "Dim"}, {4, "Bright"}};
  static const std::vector<LightName> two = {{0, "Dark"}, {4, "Red"}, {10, "Amber"}, {16, "Yellow"}, {22, "Green"},
                                             {1, "Red, dim"}, {7, "Amber, dim"}, {13, "Yellow, dim"}, {19, "Green, dim"}};
  static const std::vector<LightName> colour = {{0, "Dark"}, {-1, "The track's colour"}, {3, "White"}, {5, "Red"}, {9, "Orange"}, {13, "Yellow"},
                                                {17, "Lime"}, {21, "Green"}, {33, "Turquoise"}, {37, "Sky blue"}, {45, "Blue"}, {49, "Violet"},
                                                {53, "Magenta"}, {57, "Pink"}};
  return led == PushControl::Single ? one : led == PushControl::Two ? two : colour;
}
const char* const kMotions[] = {"Steady", "Wave", "Soft wave", "Pulse", "Blink", "Rainbow", "Short dip", "Heartbeat", "Fast blink", "On the beat"};
struct SpeedName { int i; const char* name; };
const SpeedName kSpeeds[] = {{0, "Very slow"}, {1, "Slow"}, {2, "Calm"}, {5, "Medium"}, {3, "Quick"}, {4, "Very quick"}};  // slowest first

SkFont fontOf(const ui::Ctx& x, float size) {
  SkFont f = x.text.ui();
  f.setSize(size);
  return f;
}
}  // namespace

// ================================================================ the picture
PushPicture::PushPicture(Controllers& c, float scale) : fC(c), fK(scale) {
  width(kPushW * scale).height(kPushH * scale);
  fC.hub().pushPaint[this] = [this] { invalidate(); };
}
PushPicture::~PushPicture() { fC.hub().pushPaint.erase(this); }
Push1* PushPicture::push() const { return fC.hub().push(); }
SkRect PushPicture::rectOf(const PushControl& c) const { return SkRect::MakeXYWH(c.x * fK, c.y * fK, c.w * fK, c.h * fK); }

void PushPicture::paint(SkCanvas* c, const ui::Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SkColorSetRGB(17, 17, 19));
  c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::winCorner(12), ui::winCorner(12)), p);
  Push1* ps = push();
  const PushMap& map = fC.hub().pushMap();
  SkFont f = fontOf(x, std::max(6.5f, 4.1f * fK));
  const auto texts = live && ps ? ps->padTexts() : std::array<std::string, 64>{};
  SkFont tiny = fontOf(x, std::max(7.f, 4.4f * fK));
  for (const PushControl& k : pushControls()) {
    const SkRect r = rectOf(k);
    if (k.kind == PushControl::Screen) {
      paintPushScreen(c, r, ps, x);
    } else if (k.kind == PushControl::Knob) {
      p.setColor(SkColorSetRGB(52, 52, 57));
      c->drawOval(r, p);
      p.setColor(SkColorSetRGB(30, 30, 33));
      c->drawOval(r.makeInset(2, 2), p);
    } else if (k.kind == PushControl::Strip) {
      p.setColor(SkColorSetRGB(30, 30, 34));
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5)), p);
      if (live && ps) {  // its 24 lights
        const float h = (r.height() - 8) / 24;
        for (int i = 0; i < 24; i++)
          if (const int v = ps->strip(i)) {
            p.setColor(ui::withAlpha(SkColorSetRGB(255, 176, 64), v >= 3 ? 1.f : .45f));  // colour: the strip's own lamps
            c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.centerX() - 5, r.bottom() - 4 - (i + 1) * h + 1, 10, h - 2), 1, 1), p);
          }
      }
    } else {
      const bool pad = k.kind == PushControl::Pad;
      uint8_t v = 0;
      if (ps) {
        v = pad ? ps->pad(k.num - 36) : ps->button(k.num);
        if (v == 255) v = 0;
      } else if (!pad) {  // no Push here: the light of a usable button
        bool mine = false;
        const PushEntry e = map.get(k.id, {layer, "all|"}, &mine);
        v = e.action.empty() || e.action == "none" ? 0 : pushGlow(k.led, mine && e.lights ? e.off : PushMap::builtInLight(k, false), 41).levels.back();
      }
      p.setColor(SkColorSetRGB(38, 38, 42));
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(3), ui::ctlCorner(3)), p);
      SkColor lit = SkColorSetRGB(120, 120, 128);
      if (v) {
        const uint32_t rgb = k.led == PushControl::Colour ? p1::rgbOf(v) : k.tint;
        lit = k.led == PushControl::Two ? pushButtonColor(k.num, v)
                                        : SkColorSetRGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
        if (k.led == PushControl::Single && v < 4) lit = SkColorSetARGB(255, SkColorGetR(lit) * 2 / 5, SkColorGetG(lit) * 2 / 5, SkColorGetB(lit) * 2 / 5);
      }
      const bool named = !pad && k.column < 0;
      if (pad && live && ps) {
        const uint32_t rgb = ps->padColor(k.num - 36);
        v = rgb ? 1 : 0;
        lit = SkColorSetRGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
      }
      if (v && !named) {
        p.setColor(lit);
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(2, 2), ui::markCorner(2), ui::markCorner(2)), p);
      }
      if (live && ps && (pad || k.column >= 0 || k.id.rfind("sc", 0) == 0)) {  // what it is now
        const std::string t = fitText(pad ? texts[(size_t)(k.num - 36)] : ps->buttonText(k.num), tiny, r.width() - 4);
        if (!t.empty()) {
          const float lum = v ? SkColorGetR(lit) * .3f + SkColorGetG(lit) * .59f + SkColorGetB(lit) * .11f : 0;
          p.setColor(lum > 130 ? SkColorSetRGB(12, 12, 14) : SkColorSetRGB(236, 238, 244));  // colour: writing on a lamp
          utf8::draw(c, t, r.centerX() - utf8::width(tiny, t) / 2, r.centerY() + tiny.getSize() * .36f, tiny, p);
        }
      }
      if (named && !(live && k.id.rfind("sc", 0) == 0 && ps && !ps->buttonText(k.num).empty())) {  // the lettering lights, as on the real one
        const size_t sp = k.label.find(' ');
        const std::string a = k.label.substr(0, sp), b = sp == std::string::npos ? "" : k.label.substr(sp + 1);
        p.setColor(v ? lit : SkColorSetRGB(92, 92, 98));
        SkFont g = f;
        const float wide = std::max(utf8::width(g, a), utf8::width(g, b));
        if (wide > r.width() - 3) g.setSize(g.getSize() * (r.width() - 3) / wide);
        auto line = [&](const std::string& t, float y) {
          utf8::draw(c, t, r.centerX() - utf8::width(g, t) / 2, y, g, p);
        };
        const float h = g.getSize();
        if (b.empty()) line(a, r.centerY() + h * .36f);
        else { line(a, r.centerY() - h * .12f); line(b, r.centerY() + h * .9f); }
      }
      if (!pad && map.own(layer, k.id)) {  // a setting of your own
        p.setColor(x.th.accent);
        c->drawCircle(r.right() - 3.5f, r.top() + 3.5f, 2, p);
      }
    }
    if (k.id == sel || std::find(marks.begin(), marks.end(), k.id) != marks.end()) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(2);
      p.setColor(x.th.accent);
      c->drawRRect(SkRRect::MakeRectXY(r.makeOutset(1, 1), ui::ctlCorner(4), ui::ctlCorner(4)), p);
      p.setStyle(SkPaint::kFill_Style);
    }
  }
}

const PushControl* PushPicture::hit(SkPoint p) const {
  for (const PushControl& k : pushControls()) if (rectOf(k).contains(p.x(), p.y())) return &k;
  return nullptr;
}

void PushPicture::press(const PushControl& c, bool down) {
  Push1* ps = push();
  if (!ps) return;
  if (c.kind == PushControl::Pad) ps->mirrorPad(c.num - 36, down, 100);
  else if (c.kind == PushControl::Button) ps->mirrorButton(c.num, down);
}

std::string fitText(const std::string& s, const SkFont& f, float w) {
  if (utf8::width(f, s) <= w) return s;
  std::string t = s;
  while (!t.empty() && utf8::width(f, t + "\u2026") > w) utf8::pop(t);
  return t.empty() ? t : t + "\u2026";
}

bool PushPicture::pointer(const PointerEvent& e, SkPoint p) {
  Push1* ps = push();
  if (e.kind == PointerEvent::Down) {
    const PushControl* k = hit(p);
    if (!k) return false;  // the body: drag the window
    if (live && e.button == 1) {
      if (onMenu) onMenu(k->id, {winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()});
      return true;
    }
    if (play && e.button == 0) {
      fDown = k;
      fAt = p;
      if (live && onSelect) onSelect(k->id);
      if (k->kind == PushControl::Knob && ps && k->num >= p1::Enc0) ps->mirrorTouch(k->num - p1::Enc0, true);
      else if (k->kind == PushControl::Strip && ps) ps->mirrorStrip(1 - 2 * (p.y() - rectOf(*k).top()) / rectOf(*k).height(), true);
      else press(*k, true);
    } else if (onSelect) onSelect(k->id);
    return true;
  }
  if (e.kind == PointerEvent::Move && fDown && ps) {
    if (fDown->kind == PushControl::Knob) {  // up or to the right = more
      const int n = (int)((p.x() - fAt.x() - (p.y() - fAt.y())) / (fDown->num == p1::Tempo ? 8 : 3));
      if (n) { fAt = p; ps->mirrorDial(fDown->num, n); }
    } else if (fDown->kind == PushControl::Strip) {
      ps->mirrorStrip(std::clamp(1 - 2 * (p.y() - rectOf(*fDown).top()) / rectOf(*fDown).height(), -1.f, 1.f), true);
    }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDown) {
    if (fDown->kind == PushControl::Knob && ps && fDown->num >= p1::Enc0) ps->mirrorTouch(fDown->num - p1::Enc0, false);
    else if (fDown->kind == PushControl::Strip && ps) ps->mirrorStrip(0, false);
    else press(*fDown, false);
    fDown = nullptr;
    return true;
  }
  return fDown != nullptr;
}

bool PushPicture::scroll(const ScrollEvent& e, SkPoint p) {
  const PushControl* k = live ? hit(p) : nullptr;
  Push1* ps = push();
  if (!k || !ps || k->kind != PushControl::Knob) return false;
  fWheel += e.precise ? e.dy / 4 : e.dy / 8;
  if (const int n = (int)fWheel) { fWheel -= n; ps->mirrorDial(k->num, n); }
  return true;
}

// ================================================================ the window
PushEditor::PushEditor(Controllers& c) : ui::Box(ui::Box::Panel, 10, true), fC(c) {
  padding(14).gap(10);
  rebuild();
}

void PushEditor::changed() {
  fStale = true;
  wakeAt(now());
}
void PushEditor::wake(double) {
  if (!fStale) return;
  fStale = false;
  rebuild();
}
void PushEditor::select(const std::string& id) {
  if (!pushControl(id)) return;
  fSel = id;
  changed();
}
void PushEditor::setLayer(const std::string& layer) {
  fLayer = layer;
  changed();
}

Button* PushEditor::menuButton(View* row, const std::string& text, std::function<std::vector<MenuItem>()> items) {
  Button* b = row->add<Button>(text + "  \xE2\x96\xBE");
  b->onClick = [this, b, items] {
    const SkRect r = b->winRect();
    if (window()) ui::openMenu(*window(), items(), {r.left(), r.bottom() + 2});
  };
  return b;
}

std::string PushEditor::nameOf(const std::string& action) const {
  if (action.rfind("cmd:", 0) != 0) return pushActionName(action);
  const frame::CommandDef* c = fC.frame().cmds.find(action.substr(4));
  return c ? c->title : "A command this version does not have";
}

void PushEditor::rebuild() {
  clearChildren();
  PushMap& map = fC.hub().pushMap();
  View* head = add<View>();
  head->row().alignItems(1).gap(8);
  View* top = head->add<View>();
  top->row().gap(8).alignItems(1);
  top->add<Label>("Use my settings", 1, Label::Mut);
  top->add<Toggle>(map.on(), [&map](bool on) { map.setOn(on); })->tip = "Off: every button works and lights as it does built in. Your settings are kept.";
  Button* play = top->add<Button>("Play it", [this] { fPlay = !fPlay; changed(); });
  play->setOn(fPlay);
  play->tip = "On: a click on the picture presses the Push's button or pad. Off: a click chooses it";
  top->add<Button>("Save to a file", [this] { saveFile(); });
  top->add<Button>("Load a file", [this] { loadFile(); })->tip = "Also a file saved by the Push 1 editor of the old app";
  ui::addWinTab(this, head, "Push editor", {}, [this] {
    PushMap& map = fC.hub().pushMap();
    MenuItem mine{"Use my settings", [this] { PushMap& m = fC.hub().pushMap(); m.setOn(!m.on()); }};
    mine.check = true;
    mine.checked = map.on();
    MenuItem play{"Play it", [this] { fPlay = !fPlay; changed(); }};
    play.check = true;
    play.checked = fPlay;
    return std::vector<MenuItem>{mine, play, {"-"}, {"Save to a file", [this] { saveFile(); }}, {"Load a file", [this] { loadFile(); }}, {"-"},
                                 {"Push window", [this] { fC.openPush(); }}, {"Controllers and MIDI", [this] { fC.openWindow(); }}};
  });

  View* body = add<View>();
  body->row().gap(14);
  const SkSize win = fC.window().size();
  const float k = std::clamp(std::min((win.width() - 340) / kPushW, (win.height() - 110) / kPushH), 1.1f, 2.1f);
  fPic = body->add<PushPicture>(fC, k);
  fPic->sel = fSel;
  fPic->layer = fLayer;
  fPic->play = fPlay;
  fPic->onSelect = [this](const std::string& id) { select(id); };
  View* s = body->add<View>();
  s->width(250).gap(8);
  side(s);
}

void PushEditor::side(View* v) {
  const PushControl* c = pushControl(fSel);
  if (!c) return;
  PushMap& map = fC.hub().pushMap();
  v->add<Label>(c->label, 3, Label::Ink, 600);
  if (c->kind != PushControl::Button || c->id == "shift") {
    v->add<Label>(c->kind == PushControl::Pad    ? "The pads play notes, drums, clips or chords. Hold Note on the Push for the Chord Match pads and their colours."
                  : c->kind == PushControl::Knob ? "The knobs follow what the Push shows on its screen: a device, the volumes or the pans."
                  : c->kind == PushControl::Strip ? "The touch strip bends the note."
                  : c->kind == PushControl::Screen ? "The screen shows what the knobs and buttons do now."
                                                   : "Shift always is Shift: held, it gives the other buttons their second action.",
                  1, Label::Mut)->lines(5);
    return;
  }
  menuButton(v, layerName(fLayer), [this, c] {
    std::vector<MenuItem> m;
    for (auto& l : kLayers) {
      MenuItem i{l.name, [this, id = std::string(l.id)] { setLayer(id); }};
      i.check = true;
      i.checked = fLayer == l.id;
      if (fC.hub().pushMap().own(l.id, c->id)) i.shortcut = "yours";
      m.push_back(i);
    }
    return m;
  })->tip = "When this setting holds";

  const PushEntry* own = map.own(fLayer, c->id);
  const PushEntry built = PushMap::builtIn(fLayer, c->id);
  const bool here = own || !built.action.empty();
  const PushEntry e = own ? *own : here ? built : map.get(c->id, {fLayer, "all|"});
  v->add<Label>("What it does", 1, Label::Mut);
  menuButton(v, here ? nameOf(e.action) : "Same as always", [this, c, e, here] {
    PushMap& map = fC.hub().pushMap();
    auto pick = [this, c, e](const std::string& a) {
      PushEntry n = e;
      n.action = a;
      fC.hub().pushMap().set(fLayer, c->id, n);
    };
    auto item = [&](const std::string& name, const std::string& a) {
      MenuItem i{name, [pick, a] { pick(a); }};
      i.check = true;
      i.checked = here && e.action == a;
      return i;
    };
    std::vector<MenuItem> m = {item("Nothing (dark)", "none")};
    std::vector<std::string> groups;
    for (auto& a : pushActions())
      if (*a.group && std::find(groups.begin(), groups.end(), a.group) == groups.end()) groups.push_back(a.group);
    for (auto& g : groups) {
      MenuItem sub{g, {}};
      for (auto& a : pushActions()) {
        if (g != a.group) continue;
        const std::string id = a.id;
        if (c->column < 0 && (id == "tsel" || id == "tarm" || id == "tmute" || id == "tsolo" || id == "tstop")) continue;  // they need a column
        if (c->id.rfind("sc", 0) != 0 && (id == "rate" || id == "seclaunch")) continue;
        sub.kids.push_back(item(a.name, id));
      }
      if (!sub.kids.empty()) m.push_back(sub);
    }
    MenuItem cmds{"App commands", {}};
    for (auto& g : fC.frame().cmds.groups()) {
      MenuItem sub{g, {}};
      for (auto& d : fC.frame().cmds.all())
        if (d.group == g) sub.kids.push_back(item(d.title, "cmd:" + d.id));
      if (!sub.kids.empty()) cmds.kids.push_back(sub);
    }
    m.push_back(cmds);
    (void)map;
    return m;
  });
  light(v, *c, false);
  light(v, *c, true);
  if (own) v->add<Button>("Back to built in", [&map, id = c->id, l = fLayer] { map.reset(l, id); });
  if (const int n = map.count())
    v->add<Button>("Reset all " + std::to_string(n) + (n == 1 ? " setting" : " settings"), [this, &map] {
      ui::openMenu(*window(), {{"Put every button back to built in", [&map] { map.resetAll(); }}, {"Keep my settings", [] {}}},
                   {winRect().right() - 260, winRect().bottom() - 90});
    });
}

// one line of light choices: the colour, how it moves, how fast
void PushEditor::light(View* v, const PushControl& c, bool on) {
  PushMap& map = fC.hub().pushMap();
  bool mine = false;
  PushEntry e = map.get(c.id, {fLayer, "all|"}, &mine);
  if (!mine || !e.lights) {
    e.off = PushMap::builtInLight(c, false);
    e.on = PushMap::builtInLight(c, true);
  }
  const PushLight l = on ? e.on : e.off;
  auto put = [this, id = c.id, e, on](const PushLight& n) {
    PushEntry q = e;
    q.lights = true;
    (on ? q.on : q.off) = n;
    fC.hub().pushMap().set(fLayer, id, q);
  };
  v->add<Label>(on ? "Light when it is on" : "Light when it can be used", 1, Label::Mut);
  std::string colour = "Its own";
  for (auto& n : lightNames(c.led)) if (n.v == l.v) colour = n.name;
  View* row = v->add<View>();
  row->row().gap(6).wrap();
  menuButton(row, colour, [c, l, put] {
    std::vector<MenuItem> m;
    for (auto& n : lightNames(c.led)) {
      if (n.v == -1 && c.column < 0) continue;
      MenuItem i{n.name, [put, l, val = n.v] { PushLight q = l; q.v = val; put(q); }};
      i.check = true;
      i.checked = l.v == n.v;
      m.push_back(i);
    }
    return m;
  });
  menuButton(row, kMotions[l.motion], [c, l, put] {
    std::vector<MenuItem> m;
    for (int k = 0; k < (int)std::size(kMotions); k++) {
      if (k == PushLight::Rainbow && c.led != PushControl::Colour) continue;
      if (k == PushLight::SoftWave && c.led != PushControl::Colour) continue;
      MenuItem i{kMotions[k], [put, l, k] { PushLight q = l; q.motion = (PushLight::Motion)k; put(q); }};
      i.check = true;
      i.checked = l.motion == k;
      m.push_back(i);
    }
    return m;
  });
  if (l.motion == PushLight::Steady) return;
  std::string speed;
  for (auto& s : kSpeeds) if (s.i == l.speed) speed = s.name;
  menuButton(row, speed, [l, put] {
    std::vector<MenuItem> m;
    for (auto& s : kSpeeds) {
      MenuItem i{s.name, [put, l, k = s.i] { PushLight q = l; q.speed = k; put(q); }};
      i.check = true;
      i.checked = l.speed == s.i;
      m.push_back(i);
    }
    return m;
  });
}

void PushEditor::saveFile() {
  fC.window().host().saveFileDialog("Push 1 buttons.json", [&c = fC](std::string path) {
    if (path.empty()) return;
    const bool ok = frame::writeFileAtomic(path, c.hub().pushMap().text());
    c.window().notify(ok ? "Push settings saved" : "The file could not be written", ok ? 1 : 3);
  });
}

void PushEditor::loadFile() {
  fC.window().host().openFileDialog([&c = fC](std::vector<std::string> p) {
    if (p.empty()) return;
    std::string text;
    const bool ok = frame::readFile(p[0], &text) && c.hub().pushMap().load(text);
    c.window().notify(ok ? "Push settings loaded" : "This is not a file with Push settings", ok ? 1 : 3);
  });
}

}  // namespace fn::ctl
