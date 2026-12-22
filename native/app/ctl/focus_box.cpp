// Fortuan Native: the blue box that shows where the Push works (see focus_box.h).
#include "ctl/focus_box.h"

#include "arrange/arrange.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "mixer/mixer.h"

namespace fn::ctl {

using ui::View;

void markFocus(ui::ArrangeScreen& arr, dev::DevicesDock& dock, const std::string& kind, int first, int count, int device) {
  song::Song* s = arr.song();
  const int sel = arr.selTrack;
  const bool on = !kind.empty() && s && sel >= 0 && sel < (int)s->tracks.size();
  arr.markTrack(on ? s->tracks[(size_t)sel].id : "");

  if (ui::MixerPanel* mx = arr.mixer(); mx && (!on || !mx->hidden())) {
    const bool bank = kind == "mixer" || kind == "tracks";
    const int a = bank ? first : sel, b = bank ? first + count - 1 : sel;
    const auto& strips = mx->strips();
    auto in = [&](size_t i) { return on && i < strips.size() && strips[i]->track() >= a && strips[i]->track() <= b; };
    bool fresh = false;
    for (size_t i = 0; i < strips.size(); i++) {
      const uint8_t m = !in(i) ? 0 : View::MarkOn | (i > 0 && in(i - 1) ? View::MarkLeft : 0) | (in(i + 1) ? View::MarkRight : 0);
      fresh |= m && !strips[i]->mark();
      strips[i]->setMark(m);
    }
    if (fresh) mx->showStrips(a, b);  // only when the box moves: the user may scroll away
  }

  std::string want;
  if (on && device > 0 && (kind == "device" || kind == "browser")) {
    const auto ds = dev::devicesOfTrack(s->trackValue(sel));
    if (device <= (int)ds.size()) want = ds[(size_t)device - 1].id;
  }
  for (dev::DevicePanel* p : dock.chain()->panels()) p->setMark(!want.empty() && p->state().id == want ? View::MarkOn : 0);
  if (!want.empty()) dock.chain()->showPanel(want);
}

}  // namespace fn::ctl
