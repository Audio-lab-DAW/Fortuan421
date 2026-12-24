// Fortuan Native: the quantize edit shared by the note editor's quantize controls and the Quantize panel (quant_edit.h).
#include "pianoroll/quant_edit.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
bool same(const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const pr::Note &x = a[i], &y = b[i];
    if (x.p != y.p || x.m != y.m || std::fabs(x.s - y.s) > 1e-4 || std::fabs(x.l - y.l) > 1e-4 || std::fabs(x.v - y.v) > 1e-3 || std::fabs(x.qo - y.qo) > 1e-4) return false;
    for (const char* k : {"nex", "ch", "rt", "cd"}) if (!fm::equal(x.raw.get(k), y.raw.get(k))) return false;  // glide, pressure, chance
  }
  return true;
}
}  // namespace

std::vector<char> QuantEdit::mask(std::vector<char> sel, size_t n) {
  sel.resize(n, 0);
  if (std::find(sel.begin(), sel.end(), 1) == sel.end()) sel.assign(n, 1);
  return sel;
}

QuantEdit::Found QuantEdit::rebase() {
  std::string open;
  for (const auto& p : fR->parts) open += p.clipId + " ";
  const bool clip = fClip != open;
  if (!clip && !fStale && fR->sel == fLastSel && same(fR->notes, fLast)) return Same;
  if (clip) { fClip = open; mark(); }
  base = fLast = fR->notes;
  baseSel = fLastSel = fR->sel;
  baseSel.resize(base.size(), 0);
  timed = fDirty = fStale = false;
  len = {};
  chosen = mask(baseSel, base.size());
  bool any = false;  // moved before: the strength it was done with
  for (size_t i = 0; i < base.size(); ++i) if (chosen[i]) any |= std::fabs(base[i].qo) > 1e-6;
  str = !any ? 0 : fR->liveQuant ? fR->liveQuant : fR->q.str;
  return clip ? Clip : Notes;
}

void QuantEdit::moved(bool done) {
  if (!str) str = fR->q.str > 0 ? fR->q.str : 100;
  timed = true;
  edit(done);
}

void QuantEdit::setStrength(int percent, bool done) {
  str = std::clamp(percent, 0, 100);
  timed = true;
  edit(done);
}

std::vector<pr::Note> QuantEdit::result(int strength, std::vector<char>& sel, bool timing) const {
  pr::QOpts o = fR->q;
  o.str = strength;
  sel = baseSel;
  std::vector<pr::Note> r = base;
  pr::eachPart(r, sel, [&](std::vector<pr::Note>& ns, std::vector<char>& s) { ns = pr::quantizePanel(ns, s, o, len, timing, fR->snapStep(), &fR->quantizeStrums); });
  return r;
}

void QuantEdit::edit(bool done) {
  if (base.empty()) { fR->settingsChanged(); fR->quantShown(); return; }
  fR->prepareQuantize();
  if (str > 0 && timed) fR->q.str = str;  // what Q does from now on
  std::vector<char> sel;
  std::vector<pr::Note> r = result(str, sel, timed);
  if (!same(r, fLast) || fDirty) {
    fDirty = !done;
    const bool all = fR->selCount() == 0;
    fMine = true;
    fR->ghost.clear();
    fR->notes = std::move(r);
    fR->sel = std::move(sel);
    fR->commitQuant("Quantize", all && timed ? str : -1, done);
    fMine = false;
    fLast = fR->notes;
    fLastSel = fR->sel;
  }
  if (done) fR->settingsChanged();
  fR->quantShown();
}

void QuantEdit::all() { setStrength(str > 0 ? 100 : fR->q.str > 0 ? fR->q.str : 100, true); }

void QuantEdit::take(const pr::QOpts& o, const pr::QLen& l) {
  fR->q = o;
  len = l;
  setStrength(o.str, true);
}

void QuantEdit::mark() { fOpen = fR->notes; fOpenAmount = fR->liveQuant; }

bool QuantEdit::reverts() const { return !same(fR->notes, fOpen); }

void QuantEdit::revert() {
  fMine = true;
  fR->notes = fOpen;
  fR->sel.assign(fOpen.size(), 0);
  fR->commitQuant("Revert the quantize", fOpenAmount, true);
  fMine = false;
  fStale = true;
  fR->notesChanged();
}

}  // namespace fn::ui
