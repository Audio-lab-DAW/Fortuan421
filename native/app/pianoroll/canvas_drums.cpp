// Fortuan Native: the note editor on a drum kit (Ilja's pick D3 of 23 Dec 2026): the key column turns into the kit's pads by
// itself, bundled in groups that fold shut with a click; hits are the same outlined notes in their pad's colour and keep their
// length. The rows are a kind of Fold (fFoldP, fFoldRow), so every tool, the box and the pointer work on them as they are.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "pianoroll/glide.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
constexpr float kBarW = 13, kDotX = 22, kNameX = 32;  // the group's bar, a pad's dot, its name
constexpr float kLeastRow = 10.5f;
}  // namespace

// =====================================================================================================================
// the kit
void PianoRoll::loadPads() {
  const song::Song* S = fS->song();
  const bool was = drums();
  const bool one = std::all_of(parts.begin(), parts.end(), [&](const Part& p) { return p.track == track; });  // clips of several tracks: keys
  pads = S && one && track >= 0 && track < (int)S->tracks.size() ? pr::padsOf(S->trackValue(track).get("inst")) : std::vector<pr::DrumPad>{};
  fCanvas->KEYW = drums() ? PrCanvas::PADS : PrCanvas::KEYS;
  for (PrCanvas* c : fMore) c->KEYW = fCanvas->KEYW;
  if (was == drums()) return;
  for (PrCanvas* c : canvases()) c->needFit = true;
  if (isOpen()) place();
}

const pr::DrumPad* PianoRoll::padAt(int pitch) const {
  for (const pr::DrumPad& d : pads) if (d.p == pitch && !d.empty) return &d;
  return nullptr;
}

std::string PianoRoll::pitchName(int pitch) const {
  const pr::DrumPad* d = padAt(pitch);
  return d ? d->name : pr::noteName(pitch);
}

void PianoRoll::closeKitGroup(int g, bool on) {
  if (on) kitClosed.insert(g);
  else kitClosed.erase(g);
  for (PrCanvas* c : canvases()) { c->foldCalc(); c->fitRows(); c->invalidate(); }
  settingsChanged();
}

std::vector<MenuItem> PianoRoll::kitItems() {
  auto tick = [](const std::string& l, bool on, std::function<void()> f) { MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m; };
  std::vector<MenuItem> it = {tick("Every pad", !padsHide, [this] { setFoldMode(0); }), tick("Only pads with notes", padsHide, [this] { setFoldMode(1); })};
  MenuItem h;
  h.label = "Open groups";
  h.head = true;
  it.push_back(h);
  for (int g = (int)pr::KitGroup::Other; g >= 0; --g)
    if (std::any_of(pads.begin(), pads.end(), [&](const pr::DrumPad& d) { return (int)d.group == g && !d.empty; })) {
      it.push_back(tick(pr::kitGroupName((pr::KitGroup)g), !kitClosed.count(g), [this, g] { closeKitGroup(g, !kitClosed.count(g)); }));
      it.back().keep = true;
    }
  return it;
}

// =====================================================================================================================
// the rows
void PrCanvas::padCalc() {
  std::array<bool, 128> has{};
  for (const pr::Note& n : fR->notes) if (rowMine(n)) has[(size_t)std::clamp(n.p, 0, 127)] = true;
  fPadRows = pr::drumRows(fR->pads, has, fR->kitClosed, fR->padsHide);
  fFoldRow.fill(-10000);
  fFoldP.clear();
  for (const pr::DrumRow& r : fPadRows) {
    for (int p : r.pitches) fFoldRow[(size_t)p] = (int)fFoldP.size();
    fFoldP.push_back(r.p);
  }
}

void PrCanvas::padStretch() {  // the rows fill the height; more of them than fit, or made taller by hand: they scroll
  const float gh = gridBottom() - foot - padFoot() - RUL;
  if (gh < 20 || fFoldP.empty()) return;
  const float fill = gh / (float)rows();
  if (fPadFit) rowH = std::max(kLeastRow, fill);
  rowH = std::max(rowH, fill);
  y0 = std::clamp(y0, 0.f, maxY());
}

int PrCanvas::rowOf(float y) const { return std::clamp((int)std::floor((y - RUL + y0) / rowH), 0, std::max(0, rows() - 1)); }

int PrCanvas::rowStep(int pitch, int down) const {
  const int r = fFoldRow[(size_t)std::clamp(pitch, 0, 127)];
  return down == 0 || r < 0 ? pitch : fFoldP[(size_t)std::clamp(r + down, 0, rows() - 1)];
}

bool PrCanvas::sameRow(int a, int b) const { return a == b || (fR->drums() && fFoldRow[(size_t)std::clamp(a, 0, 127)] == fFoldRow[(size_t)std::clamp(b, 0, 127)]); }

// the selected notes a row up or down, all or none; false: one of them stands at the edge
bool PrCanvas::stepSel(int down) {
  if (fG == G::None) foldCalc();
  // clips on one track share their rows
  for (int i : fR->selected()) if (const int r = fFoldRow[(size_t)fR->notes[(size_t)i].p]; r < 0 || r + down < 0 || r + down >= rows()) return false;
  for (int i : fR->selected()) fR->notes[(size_t)i].p = rowStep(fR->notes[(size_t)i].p, down);
  return true;
}

SkColor PrCanvas::padColor(int pitch) const {
  const pr::DrumPad* d = fR->padAt(pitch);
  return d ? d->color : pr::kitGroupColor(pr::KitGroup::Other);
}

int PrCanvas::kitGroupAt(SkPoint p) const {
  if (!fR->drums() || p.x() >= KEYW || p.y() < RUL || p.y() >= gridBottom() || fPadRows.empty()) return -1;
  const pr::DrumRow& r = fPadRows[(size_t)std::min(rowOf(p.y()), (int)fPadRows.size() - 1)];
  return p.x() < kBarW + 3 || r.closed ? (int)r.group : -1;
}

std::string PrCanvas::padHint(SkPoint p) const {
  if (const int g = kitGroupAt(p); g >= 0) return std::string(pr::kitGroupName((pr::KitGroup)g)) + " · Click: " + (fR->kitClosed.count(g) ? "open the group" : "fold the group into one row") + " · Right-click: which pads show";
  const int k = pitchAt(p.y());
  return fR->pitchName(k) + " (" + pr::noteName(k) + ") · Click: hear it · Shift: select its hits · Drag sideways: zoom the rows · Right-click: which pads show";
}

// =====================================================================================================================
// drawing
void PrCanvas::drawPadRows(SkCanvas* c, float gb, SkColor line, bool dark) {
  const float W = bounds().width();
  for (size_t i = 0; i < fPadRows.size(); ++i) {
    const float y = RUL + (float)i * rowH - y0;
    if (y + rowH < RUL || y > gb) continue;
    if (fPadRows[i].closed) c->drawRect(SkRect::MakeLTRB(KEYW, y, W, y + rowH), fillP(withAlpha(line, 0.05f)));
    else if (i % 2) c->drawRect(SkRect::MakeLTRB(KEYW, y, W, y + rowH), fillP(withAlpha(SK_ColorBLACK, dark ? 0.12f : 0.05f)));
    const bool last = i + 1 < fPadRows.size() && fPadRows[i + 1].group != fPadRows[i].group;
    c->drawLine(KEYW, y + rowH - 0.5f, W, y + rowH - 0.5f, lineP(withAlpha(line, last ? 0.26f : 0.1f)));
  }
}

void PrCanvas::drawPads(SkCanvas* c, const Ctx& x, float gb, SkColor ink) {
  keyNames = 0;
  auto name = [&](std::string s, float left, float mid, float room, int weight, SkColor col) {  // smaller before it is cut
    float fs = std::clamp(rowH * 0.5f, 8.f, 11.f);
    SkFont f = x.text.inter(weight, fs);
    if (const float w = utf8::width(f, s); w > room) { fs = std::max(7.f, fs * room / w); f = x.text.inter(weight, fs); }
    if (utf8::width(f, s) > room + 0.5f) {
      while (s.size() > 1 && utf8::width(f, s + "…") > room) { do s.pop_back(); while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80); if (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0xC0) s.pop_back(); }
      s += "…";
    }
    utf8::draw(c, s, left, mid + fs * 0.36f, f, fillP(col));
    ++keyNames;
  };
  SkPaint fill;
  fill.setAntiAlias(true);
  const std::vector<int> held = fR->heldPitches();
  for (size_t i = 0; i < fPadRows.size();) {
    size_t z = i;
    while (z + 1 < fPadRows.size() && fPadRows[z + 1].group == fPadRows[i].group) ++z;
    const pr::DrumRow& first = fPadRows[i];
    const SkColor gc = pr::kitGroupColor(first.group);
    const float top = RUL + (float)i * rowH - y0, bot = RUL + (float)(z + 1) * rowH - y0;
    if (bot >= RUL && top <= gb) {
      const SkRect bar = SkRect::MakeLTRB(1, top + 1, kBarW, bot - 1);
      fill.setColor(gc);
      c->drawRoundRect(bar, 3, 3, fill);
      if (first.closed) {  // one row: an arrow and the group's name
        SkPath a;
        a.moveTo(bar.centerX() - 2, top + rowH / 2 - 3.5f); a.lineTo(bar.centerX() + 2.5f, top + rowH / 2); a.lineTo(bar.centerX() - 2, top + rowH / 2 + 3.5f);
        c->drawPath(a, picStroke(0xff14161d, 1.6f));
        name(pr::kitGroupName(first.group), kBarW + 6, top + rowH / 2, KEYW - kBarW - 10, 700, ink);
      } else {
        std::string s = pr::kitGroupName(first.group);
        for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
        const float seen0 = std::max(bar.top(), RUL), seen1 = std::min(bar.bottom(), gb), room = seen1 - seen0 - 4;  // it stays in sight while its rows scroll
        float fs = 8.5f;
        SkFont f = x.text.inter(800, fs);
        float w = utf8::width(f, s);
        if (w * 6 / fs > room && first.group == pr::KitGroup::Percussion) w = utf8::width(f, s = "PERC");
        if (w > room) f = x.text.inter(800, fs *= room / w);
        if (fs >= 6) {
          c->save();
          c->translate(bar.centerX() + fs * 0.36f, (seen0 + seen1) / 2 + utf8::width(f, s) / 2);
          c->rotate(-90);
          utf8::draw(c, s, 0, 0, f, fillP(0xff14161d));
          c->restore();
        }
      }
    }
    for (size_t k = i; k <= z; ++k) {
      const pr::DrumRow& r = fPadRows[k];
      const float y = RUL + (float)k * rowH - y0, mid = y + rowH / 2;
      if (y + rowH < RUL || y > gb) continue;
      const bool down = std::any_of(r.pitches.begin(), r.pitches.end(), [&](int p) { return p == pressedKey || std::find(held.begin(), held.end(), p) != held.end(); });
      if (down) c->drawRect(SkRect::MakeLTRB(kBarW + 1, y, KEYW, y + rowH - 1), fillP(withAlpha(x.th.accent, 0.55f)));
      if (k > i || i > 0) c->drawLine(k == i ? 0 : kBarW + 1, y - 0.5f, KEYW, y - 0.5f, lineP(withAlpha(ink, k == i ? 0.22f : 0.08f)));
      if (r.closed) continue;
      const pr::DrumPad* d = fR->padAt(r.p);
      const bool mute = d && d->mute;
      fill.setColor(withAlpha(padColor(r.p), mute ? 0.4f : 1));
      c->drawRoundRect(SkRect::MakeXYWH(kDotX - 3.5f, mid - 3.5f, 7, 7), 2, 2, fill);
      name(fR->pitchName(r.p), kNameX, mid, KEYW - kNameX - 4, 600, withAlpha(ink, mute ? 0.45f : 1));
    }
    i = z + 1;
  }
}

}  // namespace fn::ui
