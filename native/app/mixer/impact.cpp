// See impact.h: the readings, what a channel shows of them, and the menus behind them.
#include "mixer/impact.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "devices/catalog.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"

namespace fn::ui {
using namespace strip;

// ============================================================================================ the readings

bool Impact::step(double now, bool hurry) {
  if (!read || (!hurry && now - fAt < 0.5)) return false;
  fAt = now;
  ++reads;
  if (gaps) {
    const long long g = gaps();
    if (fGapSeen < 0 || g < fGapSeen) fGapSeen = g;  // the first reading, or the output opened again
    if (now - fGapAt > 10) fGaps = 0;
    if (g > fGapSeen) { fGaps += (int)std::min<long long>(g - fGapSeen, 999); fGapAt = now; }
    fGapSeen = g;
  }
  std::map<std::string, Load> next;
  if (!read(next)) return false;
  for (auto& [id, l] : next) {  // half of what it was: a number that can be read, not one that dances
    const auto it = fNow.find(id);
    if (it == fNow.end()) continue;
    const Load& p = it->second;
    auto calm = [](double& v, double was) { v = (v + was) / 2; };
    calm(l.inst, p.inst);
    calm(l.rest, p.rest);
    l.pct = l.inst + l.rest;
    for (auto& [fx, v] : l.fx) {
      for (auto& [pf, pv] : p.fx) if (pf == fx) { calm(v, pv); break; }
      l.pct += v;
    }
  }
  fNow = std::move(next);
  return true;
}

SkColor Impact::colour(int heat) { return heat == 2 ? kSignClip : heat == 1 ? kSignDrive : kSignShape; }

std::string Impact::text(double pct) {
  char b[24];
  if (pct < 0.05) return "0%";
  std::snprintf(b, sizeof b, pct < 9.95 ? "%.1f%%" : "%.0f%%", pct);
  return b;
}

// ============================================================================================ the Mixer

namespace {
std::string longName(const std::string& type, bool inst) {
  const dev::DeviceDef* d = dev::Catalog::get().find(type, inst);
  return d && !d->name.empty() ? d->name : fxShortName(type);
}
MenuItem headed(std::string s) { MenuItem m; m.label = std::move(s); m.head = true; return m; }
MenuItem ruled() { MenuItem m; m.label = "-"; return m; }

// the snowflake of a frozen track, as in the track list
void flake(SkCanvas* c, float cx, float cy, float r) {
  for (int q = 0; q < 3; ++q) {
    const float a = 1.5707963f + q * 1.0471976f, dx = std::cos(a) * r, dy = std::sin(a) * r;
    c->drawLine(cx - dx, cy - dy, cx + dx, cy + dy, strokeP(kSignEq, 1.2f));
  }
}
}  // namespace

// what a channel stands for: itself, and for a folded group everything in it, since those channels are not to be seen
std::vector<int> MixerPanel::impactOf(int track) const {
  std::vector<int> o;
  const song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return o;
  o.push_back(track);
  const song::Track& t = S->tracks[(size_t)track];
  if (t.kind == "group" && t.fold)
    for (int i = track + 1; i < (int)S->tracks.size() && S->tracks[(size_t)i].depth > t.depth; ++i) o.push_back(i);
  return o;
}

double MixerPanel::impactPct(int track) const {
  double sum = 0;
  if (const song::Song* S = song())
    for (int i : impactOf(track)) if (const Impact::Load* l = impact.of(S->tracks[(size_t)i].id)) sum += l->pct;
  return sum;
}

void MixerPanel::impactStep(bool hurry) {
  if (!opts.impact || hidden() || !window()) return;
  if (impact.step(now(), hurry) || hurry) impactShow();
  else if (fMaster) fMaster->impactIn(0);  // the Master's number is the one in the transport bar
}

void MixerPanel::impactShow() {
  // the bars compare the channels: the heaviest one fills its bar (from 10 % of a core on, so a light song looks light)
  double most = 10;
  for (MixerStrip* s : fStrips) if (s && !s->hidden()) most = std::max(most, impactPct(s->track()));
  for (MixerStrip* s : fStrips) if (s) s->impactIn(most);
  if (fMaster) fMaster->impactIn(most);
}

// the heaviest tracks of the song, each a row that shows it in the Mixer
std::vector<MenuItem> MixerPanel::heaviestItems(int most) {
  std::vector<MenuItem> items;
  song::Song* S = song();
  if (!S) return items;
  std::vector<std::pair<double, int>> v;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (const Impact::Load* l = impact.of(S->tracks[i].id); l && l->pct >= 0.05) v.push_back({l->pct, (int)i});
  std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
  if ((int)v.size() > most) v.resize((size_t)most);
  for (auto& [pct, i] : v) {
    MenuItem m;
    m.label = S->tracks[(size_t)i].name;
    m.value = Impact::text(pct);
    m.bar = (float)(pct / std::max(10.0, v[0].first));
    m.barCol = Impact::colour(Impact::heat(pct));
    m.tip = "Shows this channel in the Mixer";
    m.run = [this, id = S->tracks[(size_t)i].id] {
      const int t = song() ? song()->trackIndex(id) : -1;
      if (t >= 0) screen()->showInMixer(t);
    };
    items.push_back(std::move(m));
  }
  return items;
}

// a click on a channel's performance: what in it needs how much, heavy to light, and what can be done about it
void MixerPanel::impactMenu(int track, SkPoint at) {
  song::Song* S = song();
  if (!S || !window()) return;
  impactStep(true);
  std::vector<MenuItem> items;
  const bool ms = track < 0;
  const std::string id = ms ? "@master" : S->tracks[(size_t)track].id;
  const Impact::Load* l = impact.of(id);
  auto rows = [&](std::vector<MenuItem> v) { for (MenuItem& m : v) items.push_back(std::move(m)); };
  if (ms) {
    const int all = screen()->cpuMeter() ? screen()->cpuMeter()->value() : -1;
    items.push_back(headed(all < 0 ? "Sound engine: nothing measured yet" : "Sound engine: " + std::to_string(all) + "% busy"));
    if (impact.lately()) {
      MenuItem g;
      g.label = std::to_string(impact.lately()) + (impact.lately() == 1 ? " gap" : " gaps") + " in the sound just now";
      g.sub = "Freeze a heavy track, or choose a larger buffer";
      g.disabled = true;
      items.push_back(std::move(g));
    }
    if (auto h = heaviestItems(5); !h.empty()) { items.push_back(headed("Heaviest tracks")); rows(std::move(h)); }
  } else {
    const double pct = impactPct(track);
    items.push_back(headed(S->tracks[(size_t)track].name + (l ? ": " + Impact::text(pct) + " of a processor core" : ": nothing measured yet, play the song")));
  }
  struct Row { double pct; std::string name, fx; int to; };  // fx "" = the channel itself
  std::vector<Row> v;
  const std::vector<int> all = impactOf(track);
  if (all.size() > 1) {  // a folded group: the channels in it
    for (int i : all) if (const Impact::Load* q = impact.of(S->tracks[(size_t)i].id)) v.push_back({q->pct, i == track ? "The group itself" : S->tracks[(size_t)i].name, "", i});
  } else if (l) {
    const std::vector<song::Fx>& fx = ms ? S->masterFx : S->tracks[(size_t)track].fx;
    if (!ms && l->inst > 0) {
      const fm::Value ty = S->trackValue(track).get("inst").get("preset");
      v.push_back({l->inst, ty.isStr() ? longName(std::string(ty.str()), true) : std::string("Instrument"), "", track});
    }
    for (auto& [f, p] : l->fx)
      for (const song::Fx& q : fx) if (q.id == f && q.on) v.push_back({p, longName(q.type, false), f, track});
  }
  std::stable_sort(v.begin(), v.end(), [](const Row& a, const Row& b) { return a.pct > b.pct; });
  if (ms && !v.empty()) items.push_back(headed("Effects on the Master"));
  if (v.size() > 14) v.resize(14);
  const double top = v.empty() ? 1 : std::max(1.0, v[0].pct);
  for (Row& r : v) {
    MenuItem m;
    m.label = r.name;
    m.value = Impact::text(r.pct);
    m.bar = (float)(r.pct / top);
    m.barCol = Impact::colour(Impact::heat(r.pct));
    m.tip = r.fx.empty() && all.size() > 1 ? "Selects this channel" : "Shows it in the devices";
    m.run = [this, r, many = all.size() > 1] {
      if (many || r.to < 0) selectOnly(r.to);
      else if (goDevice) goDevice(r.to, r.fx);
    };
    items.push_back(std::move(m));
  }
  if (!ms && l && all.size() == 1) {
    MenuItem m;
    m.label = "Clips, volume, pan and sends";
    m.value = Impact::text(l->rest);
    m.disabled = true;
    items.push_back(std::move(m));
  }
  items.push_back(ruled());
  if (!ms && freeze && S->tracks[(size_t)track].kind != "return") {
    const bool on = S->tracks[(size_t)track].frozen;
    MenuItem m;
    m.label = on ? "Unfreeze this track" : all.size() > 1 || S->tracks[(size_t)track].group ? "Freeze the group's tracks\xE2\x80\xA6" : "Freeze this track\xE2\x80\xA6";
    m.sub = on ? "It plays live and can be edited again" : "It plays a recording and needs almost nothing";
    m.run = [this, id, on] { if (const int t = song() ? song()->trackIndex(id) : -1; t >= 0) freeze(t, !on); };
    items.push_back(std::move(m));
  }
  if (runCmd) {
    MenuItem m;
    m.label = "Performance settings\xE2\x80\xA6";
    m.run = [this] { runCmd("settings.performance"); };
    items.push_back(std::move(m));
  }
  MenuItem off;
  off.label = "Hide the performance impact";
  off.run = [this] { opts.impact = false; optsChanged(); };
  items.push_back(std::move(off));
  lastLayer = openMenu(*window(), std::move(items), at);
}

// ============================================================================================ a channel

// takes the reading: what it shows is worked out here, and only a channel whose picture changes is drawn again
void MixerStrip::impactIn(double most) {
  if (fImpact.isEmpty()) return;
  Shown s;
  const float w = fImpact.width();
  if (master()) {
    const int all = fP->screen()->cpuMeter() ? fP->screen()->cpuMeter()->value() : -1, gaps = fP->impact.lately();
    s.pct = all < 0 ? "\u2013" : std::to_string(all) + "%";
    s.name = gaps ? std::to_string(gaps) + (gaps == 1 ? " gap" : " gaps") : "CPU";
    s.gaps = gaps > 0;
    s.heat = all >= 85 ? 2 : all >= 60 ? 1 : 0;
    s.fx = std::round(w * std::clamp(all / 100.f, 0.f, 1.f));
  } else if (const song::Song* S = fP->song()) {
    double inst = 0, sum = 0, big = 0;
    bool any = false, froze = true;
    const std::vector<int> all = fP->impactOf(fTrack);
    for (int i : all) {
      const song::Track& t = S->tracks[(size_t)i];
      const Impact::Load* l = fP->impact.of(t.id);
      if (!t.group) froze = froze && (t.frozen || (l && l->frozen));
      if (!l) continue;
      any = true;
      sum += l->pct;
      inst += l->inst;
      if (all.size() > 1) {  // a folded group names its heaviest track
        if (i != fTrack && l->pct > big) { big = l->pct; s.name = t.name; }
        continue;
      }
      if (l->inst > big) { big = l->inst; s.name = fxShortName(fInst); }
      for (auto& [f, v] : l->fx)
        if (v > big) for (const song::Fx& q : t.fx) if (q.id == f) { big = v; s.name = fxShortName(q.type); }
    }
    if (big < 0.05) s.name.clear();
    s.frozen = froze && !(all.size() == 1 && S->tracks[(size_t)fTrack].group) && S->tracks[(size_t)fTrack].kind != "return";
    if (s.frozen) s.name = "Frozen";
    s.pct = any ? Impact::text(sum) : "\u2013";
    s.heat = Impact::heat(sum);
    if (most <= 0) most = 10;
    s.inst = std::round(w * (float)std::clamp(inst / most, 0.0, 1.0));
    s.fx = std::max(s.inst, std::round(w * (float)std::clamp(sum / most, 0.0, 1.0)));
  }
  if (s == fShown) return;
  fShown = s;
  ++impactDraws;
  invalidate(fImpact);
}

// a number, the device that needs the most, and a bar: the darker part is the instrument, the lighter one its effects
void MixerStrip::paintImpact(SkCanvas* c, const Ctx& x) {
  const SkRect r = fImpact;
  const Shown& s = fShown;
  const bool narrow = r.width() < 56;
  const SkColor hot = Impact::colour(s.heat);
  const float y = r.top() + 11;
  const float size = narrow ? 9.5f : 10.5f, pw = txtW(x, s.pct, size, true);
  if (narrow) {
    if (s.frozen) flake(c, r.left() + 5, y - 3.5f, 4);
    drawTxt(c, x, s.pct, r.centerX() + (s.frozen ? 5 : 0), y, size, s.gaps || s.heat ? hot : inkC(), r.width(), true, false, true);
  } else {
    drawTxt(c, x, s.pct, r.left() + 2, y, size, s.heat ? hot : inkC(), r.width(), false, false, true);
    float nx = r.left() + 2 + pw + 5;
    if (s.frozen) { flake(c, nx + 3.5f, y - 3.5f, 4); nx += 10; }
    if (!s.name.empty() && r.right() - nx > 14) {
      const float nw = std::min(txtW(x, s.name, 9.5f), r.right() - 2 - nx);
      drawFit(c, x, s.name, r.right() - 2 - nw, y, 9.5f, 8.5f, s.gaps ? kSignClip : labC(), r.right() - 1 - nx);
    }
  }
  const SkRect bar = SkRect::MakeLTRB(r.left(), r.bottom() - 6, r.right(), r.bottom() - 1);
  c->drawRect(bar, fillP(pageC(kWell)));
  if (s.fx > s.inst) c->drawRect(SkRect::MakeLTRB(bar.left() + s.inst, bar.top(), bar.left() + s.fx, bar.bottom()), fillP(master() ? hot : withAlpha(hot, 0.55f)));
  if (s.inst > 0) c->drawRect(SkRect::MakeLTRB(bar.left(), bar.top(), bar.left() + s.inst, bar.bottom()), fillP(hot));
}

// the same in words, under the pointer
std::string MixerStrip::impactHint() const {
  const song::Song* S = fP->song();
  if (!S) return {};
  if (master()) return "CPU: how busy 421Thalamus is with the whole song; near 100% the sound breaks up \u00B7 Click: the heaviest tracks";
  const Impact::Load* l = fP->impact.of(trk()->id);
  if (!l) return "CPU of this channel \u00B7 Play the song to measure it";
  if (fP->impactOf(fTrack).size() > 1) return "The channels of this group: " + Impact::text(fP->impactPct(fTrack)) + " of a processor core \u00B7 Click: each of them";
  double fx = 0;
  for (auto& [f, v] : l->fx) fx += v;
  std::string s = Impact::text(l->pct) + " of a processor core";
  if (l->inst > 0) s += " \u00B7 Instrument " + Impact::text(l->inst);
  if (fx > 0) s += " \u00B7 Effects " + Impact::text(fx);
  return s + " \u00B7 Click: every device, freeze";
}

}  // namespace fn::ui
