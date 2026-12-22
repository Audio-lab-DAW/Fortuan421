// Fortuan Native: see slot_menu.h.
#include "clips/slot_menu.h"

#include <cmath>
#include <cstdio>

#include "clips/clips.h"

namespace fn::ui {
namespace {
MenuItem pick(const std::string& label, bool on, std::function<void()> run) {
  MenuItem m;
  m.label = label;
  m.check = true;
  m.checked = on;
  m.run = std::move(run);
  return m;
}
}  // namespace

const char* quantLabel(double q) {
  if (q == 0) return "Now";
  if (q < 0) return "1 beat";
  if (q == 1) return "1 bar";
  if (q == 2) return "2 bars";
  return "4 bars";
}

std::string barsLabel(const song::Song& s, double beats) {
  const double b = beats / s.barBeats();
  if (std::fabs(b - std::round(b)) < 1e-6 && b > 0.5) return std::to_string((int)std::lround(b)) + (std::lround(b) == 1 ? " bar" : " bars");
  char t[32];
  std::snprintf(t, sizeof t, beats == 1 ? "%.4g beat" : "%.4g beats", beats);
  return t;
}

std::vector<MenuItem> slotRules(ClipsHost* H, const std::string& tid, const std::string& sid, std::function<void()> changed) {
  std::vector<MenuItem> out;
  song::Song* S = H->hSong();
  const song::SlotClip* c = S ? S->ses.slot(tid, sid) : nullptr;
  if (!c) return out;
  auto set = [=](const char* key, fm::Value v) { if (H->hSong()->setSlotKey(tid, sid, key, std::move(v))) changed(); };

  MenuItem click;
  click.label = "A click on it";
  const std::string press = S->ses.pressOf(tid, sid);
  for (auto [id, name] : {std::pair<const char*, const char*>{"tog", "Starts and stops"}, {"hold", "Plays while held"}, {"re", "Restarts it"}})
    click.kids.push_back(pick(name, press == id, [=, m = std::string(id)] { if (H->hSong()->setSlotPress(tid, sid, m)) changed(); }));
  out.push_back(click);

  MenuItem start;
  start.label = "When it starts";
  for (auto [id, name] : {std::pair<const char*, const char*>{"", "Goes on where the clip before it was"}, {"start", "From its beginning"}, {"sync", "As if it had played since bar 1"}})
    start.kids.push_back(pick(name, c->takeOver == id, [=, v = std::string(id)] { set("lg", v.empty() ? fm::Value() : fm::Value::str(v)); }));
  out.push_back(start);

  MenuItem quant;
  quant.label = "Launch quantise";
  for (double q : {song::SlotClip::kGlobalQ, 0.0, -1.0, 1.0, 2.0, 4.0}) {
    const bool all = q == song::SlotClip::kGlobalQ;
    quant.kids.push_back(pick(all ? std::string("As all clips (") + quantLabel(S->ses.q) + ")" : quantLabel(q), c->q == q, [=] { set("q", all ? fm::Value() : fm::Value::num(q)); }));
  }
  out.push_back(quant);

  const std::string then = c->then, orThen = c->orThen;
  const int n = c->loops;
  const double chance = c->chance;
  auto follow = [=](const std::string& a, const std::string& b, double p, int times) { if (H->hSong()->setSlotFollow(tid, sid, a, b, p, times)) changed(); };
  static const std::pair<const char*, const char*> kThen[] = {{"", "Keeps looping"}, {"next", "The next loop of this track"}, {"prev", "The previous loop of this track"},
                                                              {"rand", "Any loop of this track"}, {"other", "Another loop of this track"}, {"again", "Starts again"}, {"stop", "Stops"}};
  MenuItem after;
  after.label = "After it has played";
  for (auto [id, name] : kThen)
    after.kids.push_back(pick(name, then == id, [=, a = std::string(id)] { follow(a, a.empty() ? "" : orThen, chance, n); }));
  after.kids.push_back({"-"});
  for (int v : {1, 2, 4, 8}) {
    MenuItem q = pick(std::to_string(v) + (v == 1 ? " time" : " times"), n == v, [=] { follow(then, orThen, chance, v); });
    q.disabled = then.empty() && orThen.empty();
    after.kids.push_back(q);
  }
  out.push_back(after);

  MenuItem other;
  other.label = "Otherwise, by chance";
  other.disabled = then.empty() && orThen.empty();
  for (auto [id, name] : kThen)
    other.kids.push_back(pick(name, orThen == id, [=, b = std::string(id)] { follow(then, b, chance >= 100 && !b.empty() ? 50 : chance, n); }));
  other.kids.push_back({"-"});
  for (int p : {25, 50, 75, 100})
    other.kids.push_back(pick("The first one in " + std::to_string(p) + " %", chance == p, [=] { follow(then, orThen, p, n); }));
  out.push_back(other);

  MenuItem len;
  len.label = "Loop length";
  const double bar = S->barBeats();
  std::vector<double> L = {1, 2};
  for (int b : {1, 2, 4, 8}) if (b * bar > 2 + 1e-6) L.push_back(b * bar);
  for (double b : L) len.kids.push_back(pick(barsLabel(*S, b), std::fabs(c->len - b) < 1e-6, [=] { if (H->hSong()->setSlotLen(tid, sid, b)) changed(); }));
  out.push_back(len);
  return out;
}

void slotToLive(ClipsHost* H, const std::string& track, const std::string& scene) {
  song::Song* S = H->hSong();
  if (!S) return;
  const int n = S->slotsToLive(track, scene);
  const std::string page = "Live, page " + S->livePages[S->liveCur].title();
  if (n) H->hEdited(false);
  H->hNotify(!n ? "There is no room left on " + page + " for this. Make the page longer first." : track.empty() ? "Copied the scene to " + page : "Copied to " + page, 0);
}

}  // namespace fn::ui
