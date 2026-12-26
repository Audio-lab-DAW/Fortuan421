// Fortuan Native (stage 7b): the audio clip edit bar. One audio clip selected = a strip under the top bar with its
// gain, fades, warp (on, mode), mute and Split at hits; the same edits as the clip menu, as one undo step each.
#include "arrange/arrange.h"
#include "yoga/Yoga.h"

namespace fn::ui {

ClipBar::ClipBar(ArrangeScreen* s) : Box(Box::Panel2, 8, true), fS(s) {
  row().alignItems(1).gap(8).padding(4, 10);
  height(36);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeBottom, 12);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 232);
  outset = 10;
  setHidden(true);
  add<Label>("Audio clip", 1, Label::Mut);
  fName = add<Label>("", 2, Label::Ink, 600);
  fName->width(150);
  fName->lines(1);
  add<Label>("Gain", 1, Label::Lab);
  fGain = add<NumberField>(0, -48, 24, "dB", 1);
  fGain->step = 0.5;
  fGain->onChange = [this](double v) { if (song::Song* S = fS->song(); S && !fSync && S->setClipGain(fId, v)) fS->edited(); };
  add<Label>("Fade in", 1, Label::Lab);
  fFi = add<NumberField>(0, 0, 64, "beats", 2);
  fFi->step = 0.25;
  fFi->onChange = [this](double v) { fade(v, -1); };
  add<Label>("Fade out", 1, Label::Lab);
  fFo = add<NumberField>(0, 0, 64, "beats", 2);
  fFo->step = 0.25;
  fFo->onChange = [this](double v) { fade(-1, v); };
  // Warp opens the warp view inside the clip (warp goes on with it), as in the old app; off = right-click or the mode menu
  fWarp = add<Button>("Warp", [this] {
    const std::string id = fId;  // the bar hides, and forgets its clip, when the warp view opens
    if (!id.empty()) fS->openWarpView(id);
  });
  fWarp->onRightClick = [this] { setWarp(!fWarp->on()); };
  fWarp->tip = "Open the warp view on this clip; right-click turns warp on or off";
  fMode = add<Button>("Beats", [this] {
    std::vector<MenuItem> items;
    for (auto [m, l] : std::vector<std::pair<std::string, std::string>>{{"", "Smooth"}, {"beats", "Beats"}, {"pitch", "Re-Pitch"}, {"cx", "Complex"}}) {
      MenuItem o; o.label = l; o.check = true; o.checked = fModeNow == m;
      o.run = [this, m = m] { if (song::Song* S = fS->song(); S && S->setWarpMode(fId, m)) fS->edited(); };
      items.push_back(o);
    }
    items.push_back({"-"});
    MenuItem off; off.label = "Warp off"; off.run = [this] { setWarp(false); };
    items.push_back(off);
    SkRect r = fMode->winRect();
    if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 2});
  })->drop();
  fMode->tip = "Warp mode, and Warp off";
  fMute = add<Button>("Mute", [this] { if (song::Song* S = fS->song(); S && S->muteClips({fId})) fS->edited(); });
  add<Button>("Split at hits", [this] {
    song::Song* S = fS->song();
    if (S && S->splitAtHits(fId, 0.5)) fS->edited();
    else if (window()) window()->notify("No clear hits found in this clip", 1);
  });
}

void ClipBar::setWarp(bool on) {
  if (song::Song* S = fS->song(); S && S->setWarp(fId, on, nullptr, false)) fS->edited();
}

void ClipBar::fade(double fi, double fo) {
  song::Song* S = fS->song();
  int a, b;
  if (fSync || !S || !S->findClip(fId, a, b)) return;
  const song::Clip& c = S->tracks[a].clips[b];
  if (S->setFades(fId, fi < 0 ? c.fi : std::min(fi, c.len), fo < 0 ? c.fo : std::min(fo, c.len), false)) fS->edited(false);
}

void ClipBar::sync() {
  song::Song* S = fS->song();
  int a = -1, b = -1;
  bool show = S && fS->sel.size() == 1 && S->findClip(*fS->sel.begin(), a, b) && !S->tracks[a].clips[b].midi;
  if (fS->editingAudio() || (fS->inClip && fS->inClip->track() >= 0)) show = false;  // the round bar under the clip takes over
  if (fS->tool == ArrangeScreen::Tool::Warp) show = false;  // task WLP: the warp view's round bar under the clip takes over
  if (!show) { if (!hidden()) { setHidden(true); } fId.clear(); return; }
  const song::Clip& c = S->tracks[a].clips[b];
  fSync = true;
  fId = c.id;
  fName->setText(c.name.empty() ? "Audio" : c.name);
  fGain->setValue(c.gain);
  fFi->setValue(c.fi);
  fFo->setValue(c.fo);
  fWarp->setOn(c.warpOn);
  fModeNow = c.warpMode == "smooth" ? "" : c.warpMode;
  fMode->setText(fModeNow == "beats" ? "Beats" : fModeNow == "pitch" ? "Re-Pitch" : fModeNow == "cx" ? "Complex" : "Smooth");
  fMode->setEnabled(c.warpOn);
  fMute->setOn(c.mute);
  fSync = false;
  if (hidden()) setHidden(false);
}

}  // namespace fn::ui
