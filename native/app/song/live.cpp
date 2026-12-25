// Fortuan Native: the Live pages' data (S.live = {on, pg:[{id, n?, bars, t:{trackId:[clips]}}], cur, song, sl}), same shapes as
// the page (lvb*). A Live page is a looping mini arrangement of N bars with its own clips. While it is shown (on), every
// track's clip list IS the page's list and the song's lists wait in live.song (its loop in live.sl), so every tool of the
// arrangement works on the page as it is. Showing and leaving it is a view change: no undo step.
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "song/arrange_range.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, fm::key(k)); }
double num(const Value& v, double d) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
bool pageShown(const Value& root) { return num(root.get("live").get("on"), 0) != 0; }

Value newPage(const std::string& id, int bars) {
  fm::ObjBuilder o;
  o.set(fm::key("id"), Value::str(id));
  o.set(fm::key("bars"), Value::num(bars));
  o.set(fm::key("t"), fm::emptyObj());
  return o.build();
}
Value liveOf(const Value& root) {
  Value L = root.get("live");
  if (!L.isObj()) L = with(with(fm::emptyObj(), "on", Value::num(0)), "cur", Value::num(0));
  if (!L.get("pg").isArr() || !L.get("pg").size()) L = with(L, "pg", fm::makeArr({newPage("A", 8)}));
  return L;
}
size_t curOf(const Value& L) { return (size_t)std::clamp(num(L.get("cur"), 0), 0.0, double(L.get("pg").size() - 1)); }
double barLen(const Value& root) {  // the page counts in the song's first time signature
  return std::clamp(num(root.get("sigN"), 4), 1.0, 64.0) * 4 / std::clamp(num(root.get("sigD"), 4), 1.0, 64.0);
}
int barsOf(const Value& page) { return (int)std::clamp(num(page.get("bars"), 8), 1.0, 64.0); }
Value loopRange(double a, double b) { return with(with(fm::emptyObj(), "a", Value::num(a)), "b", Value::num(b)); }
Value put(const Value& arr, size_t i, Value v) {
  std::vector<Value> r;
  for (size_t k = 0; k < arr.size(); ++k) r.push_back(k == i ? v : arr.at(k));
  return fm::makeArr(std::move(r));
}
Value withPage(const Value& L, size_t i, Value page) { return with(L, "pg", put(L.get("pg"), i, std::move(page))); }

Value pageLoop(const Value& root) {  // the page is what loops
  const Value L = root.get("live");
  return with(with(root, "loop", Value::boolean(true)), "loopRange", loopRange(0, barsOf(L.get("pg").at(curOf(L))) * barLen(root)));
}

// the page's clips on the tracks, or the song's
Value swapped(const Value& root, bool on) {
  if (!root.isObj() || pageShown(root) == on) return root;
  Value L = liveOf(root), page = L.get("pg").at(curOf(L)), from = on ? page.get("t") : L.get("song"), away = fm::emptyObj(), T = root.get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    const std::string id = text(T.at(i).get("id"));
    const Value now = T.at(i).get("clips"), next = from.get(id);
    if (on ? now.isArr() : now.size() > 0) away = with(away, id.c_str(), now);
    out.push_back(now.isArr() || next.isArr() ? with(T.at(i), "clips", next.isArr() ? next : fm::emptyArr()) : T.at(i));
  }
  Value R = with(root, "tracks", fm::makeArr(std::move(out)));
  if (on) {
    L = with(with(withPage(L, curOf(L), with(page, "t", fm::emptyObj())), "song", away), "on", Value::num(1));
    L = with(L, "sl", with(with(fm::emptyObj(), "lo", root.get("loop")), "r", root.get("loopRange")));
    return pageLoop(with(R, "live", L));
  }
  const Value sl = L.get("sl");
  L = without(without(with(withPage(L, curOf(L), with(page, "t", away)), "on", Value::num(0)), "song"), "sl");
  R = with(R, "loop", sl.get("lo"));
  R = sl.get("r").isObj() ? with(R, "loopRange", sl.get("r")) : without(R, "loopRange");
  return with(R, "live", L);
}

// an edit made on the pages while all clips are where they belong
template <class F> Value onPages(const Value& root, F edit) {
  const bool on = pageShown(root);
  Value R = swapped(root, false);
  return swapped(with(R, "live", edit(liveOf(R))), on);
}
}  // namespace

Value Song::songView(const Value& root) { return swapped(root, false); }

Value Song::cutAtPageEnd(const Value& root) {
  if (!pageShown(root)) return root;
  const Value L = liveOf(root), T = root.get("tracks");
  const double end = barsOf(L.get("pg").at(curOf(L))) * barLen(root);
  std::vector<Value> tracks;
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    std::vector<Value> keep;
    bool cut = false;
    for (size_t j = 0; j < C.size(); ++j) {
      const double s = num(C.at(j).get("start"), 0), l = num(C.at(j).get("len"), 0);
      if (s + l <= end + 1e-9) { keep.push_back(C.at(j)); continue; }
      cut = true;
      if (s < end - 1e-9) keep.push_back(with(C.at(j), "len", Value::num(end - s)));
    }
    tracks.push_back(cut ? with(T.at(i), "clips", fm::makeArr(std::move(keep))) : T.at(i));
  }
  return with(root, "tracks", fm::makeArr(std::move(tracks)));
}

void Song::readLive() {
  const Value L = fStore.root().get("live");
  liveOn = pageShown(fStore.root());
  livePages.clear();
  const Value P = L.get("pg");
  for (size_t i = 0; i < P.size(); ++i) livePages.push_back({text(P.at(i).get("id")), text(P.at(i).get("n")), barsOf(P.at(i))});
  if (livePages.empty()) livePages.push_back({"A", "", 8});
  livePageClips.clear();
  if (const Value t = liveOn ? Value() : P.at((size_t)std::clamp(num(L.get("cur"), 0), 0.0, std::max(0.0, double(P.size()) - 1))).get("t"); t.isObj())
    for (uint32_t i = 0; i < t.obj()->size(); ++i) {
      std::vector<Clip>& v = livePageClips[std::string(fm::Keys::get().text(t.obj()->keyAt(i)))];
      for (size_t j = 0; j < t.obj()->valAt(i).size(); ++j) v.push_back(clipFrom(t.obj()->valAt(i).at(j)));
    }
  liveCur = (int)std::clamp(num(L.get("cur"), 0), 0.0, double(livePages.size() - 1));
}

void Song::restate(const Value& root) {
  if (root.sameNode(fStore.root())) return;
  const bool saved = !dirty();
  fStore.restate(root);
  if (saved) fSavedSeq = fStore.seq(), fSavedRoot = fStore.root();
}

Song::LivePads Song::livePads() const {
  const int n = livePages[liveCur].bars;
  double bars = n / 8.0;
  if (n & (n - 1)) { bars = 0.5; while (n / bars > 8) bars *= 2; }
  return {bars * barBeats(), std::min(8, (int)std::ceil(n / bars - 1e-9))};
}

bool Song::tapLivePad(int track, int pad, const Value& clip) {
  const LivePads P = livePads();
  if (!liveOn || track < 0 || track >= (int)tracks.size() || tracks[track].bus || pad < 0 || pad >= P.count) return false;
  const double a = pad * P.beats, end = liveBeats(), b = std::min(a + P.beats, end);
  double next = end;  // where the next clip starts
  for (const Clip& c : tracks[track].clips) {
    if (c.start < b - 1e-6 && c.start + c.len > a + 1e-6) {
      RangeSel r;
      r.a = a;
      r.b = b;
      r.tracks = {track};
      return clearRange(r, "Empty a Live pad");
    }
    if (c.start >= b - 1e-6) next = std::min(next, c.start);
  }
  if (!clip.isObj()) return false;
  Value c = clip;
  for (const char* key : {"link", "rg", "rgL", "rgO"}) c = without(c, key);
  const double len = num(c.get("len"), 0) > 0 ? num(c.get("len"), 0) : b - a;
  const Value T = value().get("tracks"), C = T.at((size_t)track).get("clips");
  std::vector<Value> all;
  for (size_t i = 0; i < C.size(); ++i) all.push_back(C.at(i));
  auto add = [&](double at, double l) {
    all.push_back(with(with(with(c, "id", Value::str("c" + fm::edits::newId())), "start", Value::num(at)), "len", Value::num(l)));
  };
  if (len <= b - a + 1e-6) for (double at = a; at < b - 1e-6; at += len) add(at, std::min(len, b - at));
  else add(a, std::min(len, next - a));
  commitRoot(with(value(), "tracks", put(T, (size_t)track, with(T.at((size_t)track), "clips", fm::makeArr(std::move(all))))), "Fill a Live pad");
  return true;
}

void Song::showLive(bool on) { restate(swapped(value(), on)); }

void Song::setLivePage(int i) {
  if (i < 0 || i == liveCur || i >= (int)livePages.size()) return;
  restate(onPages(value(), [&](Value L) { return with(L, "cur", Value::num(i)); }));
}

bool Song::addLivePage() {
  if (livePages.size() >= 26) return false;
  std::string id;
  for (char c = 'A'; c <= 'Z' && id.empty(); ++c)
    if (std::none_of(livePages.begin(), livePages.end(), [&](const LivePage& p) { return p.id == std::string(1, c); })) id = c;
  if (id.empty()) return false;
  const int bars = livePages[liveCur].bars;
  commitRoot(onPages(value(), [&](Value L) {
    std::vector<Value> pg;
    for (size_t i = 0; i < L.get("pg").size(); ++i) pg.push_back(L.get("pg").at(i));
    pg.push_back(newPage(id, bars));
    const double last = double(pg.size() - 1);
    return with(with(L, "pg", fm::makeArr(std::move(pg))), "cur", Value::num(last));
  }), "New Live page");
  return true;
}

bool Song::removeLivePage() {
  if (livePages.size() < 2) return false;
  commitRoot(onPages(value(), [&](Value L) {
    std::vector<Value> pg;
    const size_t cur = curOf(L);
    for (size_t i = 0; i < L.get("pg").size(); ++i) if (i != cur) pg.push_back(L.get("pg").at(i));
    return with(with(L, "pg", fm::makeArr(std::move(pg))), "cur", Value::num(cur ? double(cur - 1) : 0));
  }), "Remove Live page");
  return true;
}

void Song::renameLivePage(const std::string& name) {
  commitRoot(onPages(value(), [&](Value L) {
    const Value P = L.get("pg").at(curOf(L));
    return withPage(L, curOf(L), name.empty() ? without(P, "n") : with(P, "n", Value::str(name)));
  }), "Rename Live page");
}

bool Song::setLiveBars(int bars) {
  if (bars < 1 || bars > 64 || bars == livePages[liveCur].bars) return false;
  Value R = value(), L = liveOf(R);
  R = with(R, "live", withPage(L, curOf(L), with(L.get("pg").at(curOf(L)), "bars", Value::num(bars))));
  commitRoot(pageShown(R) ? pageLoop(R) : R, "Live page length");
  return true;
}

bool Song::doubleLivePage() {
  const int bars = livePages[liveCur].bars;
  if (bars * 2 > 64) return false;
  const double page = bars * barBeats();
  commitRoot(onPages(value(), [&](Value L) {
    Value P = L.get("pg").at(curOf(L)), t = P.get("t");
    for (const Track& k : tracks) {
      const Value C = t.get(k.id);
      std::vector<Value> all;
      for (size_t i = 0; i < C.size(); ++i) all.push_back(C.at(i));
      for (size_t i = 0; i < C.size(); ++i) {
        const double s = num(C.at(i).get("start"), 0);
        if (s < page - 1e-9) all.push_back(without(with(with(C.at(i), "id", Value::str("c" + fm::edits::newId())), "start", Value::num(s + page)), "link"));
      }
      if (C.size()) t = with(t, k.id.c_str(), fm::makeArr(std::move(all)));
    }
    return withPage(L, curOf(L), with(with(P, "t", t), "bars", Value::num(bars * 2)));
  }), "Double Live page");
  return true;
}

// the clips of the current page while the song is shown: edit(track id, clips) changes them in place
template <class F> static Value pageEdited(const Value& root, F edit) {
  return onPages(root, [&](Value L) {
    const Value P = L.get("pg").at(curOf(L));
    std::vector<std::pair<std::string, std::vector<Value>>> rows;
    if (const Value t = P.get("t"); t.isObj())
      for (uint32_t i = 0; i < t.obj()->size(); ++i) {
        rows.push_back({std::string(fm::Keys::get().text(t.obj()->keyAt(i))), {}});
        for (size_t j = 0; j < t.obj()->valAt(i).size(); ++j) rows.back().second.push_back(t.obj()->valAt(i).at(j));
      }
    edit(rows);
    Value t = fm::emptyObj();
    for (auto& [id, c] : rows) if (!c.empty()) t = with(t, id.c_str(), fm::makeArr(std::move(c)));
    return withPage(L, curOf(L), with(P, "t", t));
  });
}
using PageRows = std::vector<std::pair<std::string, std::vector<Value>>>;
static Value takeOff(PageRows& rows, const std::string& id) {
  for (auto& [t, c] : rows)
    for (size_t i = 0; i < c.size(); ++i)
      if (text(c[i].get("id")) == id) { const Value v = c[i]; c.erase(c.begin() + (long)i); return v; }
  return Value();
}
static void putOn(PageRows& rows, const std::string& track, Value clip) {
  for (auto& [t, c] : rows) if (t == track) { c.push_back(std::move(clip)); return; }
  rows.push_back({track, {std::move(clip)}});
}

bool Song::moveOnLivePage(const std::string& id, const std::string& to, double start) {
  if (liveOn) return false;
  bool found = false;
  const Value R = pageEdited(value(), [&](PageRows& rows) {
    const Value c = takeOff(rows, id);
    if ((found = c.isObj())) putOn(rows, to, with(c, "start", Value::num(std::max(0.0, start))));
  });
  if (found) commitRoot(R, "Move on the Live page");
  return found;
}
bool Song::copyOntoLivePage(const Value& clip, const std::string& to, double start) {
  if (liveOn || !clip.isObj()) return false;
  const Value c = without(with(with(clip, "id", Value::str("c" + fm::edits::newId())), "start", Value::num(std::max(0.0, start))), "link");
  commitRoot(pageEdited(value(), [&](PageRows& rows) { putOn(rows, to, c); }), "Copy to Live");
  return true;
}
int Song::slotsToLive(const std::string& track, const std::string& scene) {
  if (liveOn) return 0;
  std::vector<std::pair<std::string, Value>> from;
  for (const Track& k : tracks)
    if (track.empty() || track == k.id)
      if (Value c = slotValue(k.id, scene); c.isObj()) {
        c = without(c, "link");
        for (const char* key : {"pm", "lg", "q", "fa"}) c = without(c, key);
        from.push_back({k.id, c});
      }
  int n = 0;
  const double end = liveBeats(), bar = barBeats();
  const Value R = pageEdited(value(), [&](PageRows& rows) {
    for (auto& [id, c] : from) {
      double at = 0;
      for (auto& [t, have] : rows) if (t == id) for (const Value& q : have) at = std::max(at, num(q.get("start"), 0) + num(q.get("len"), 0));
      at = std::ceil(at / bar - 1e-6) * bar;
      const double len = std::max(1 / 16.0, num(c.get("len"), 4));
      if (at < end - 1e-6) ++n;
      for (double from = at; at < end - 1e-6; at += len)
        putOn(rows, id, with(with(with(bakeLoopEnv(c, at - from), "id", Value::str("c" + fm::edits::newId())), "start", Value::num(at)), "len", Value::num(std::min(len, end - at))));
    }
  });
  if (n) commitRoot(R, "Copy to Live");
  return n;
}
bool Song::songClipToLivePage(const std::string& id, double start) {
  int t, i;
  if (liveOn || !findClip(id, t, i)) return false;
  const Value T = value().get("tracks"), C = T.at((size_t)t).get("clips");
  Value clip;
  std::vector<Value> rest;
  for (size_t k = 0; k < C.size(); ++k) if (text(C.at(k).get("id")) == id) clip = C.at(k); else rest.push_back(C.at(k));
  if (!clip.isObj()) return false;
  const std::string track = tracks[(size_t)t].id;
  const Value R = with(value(), "tracks", put(T, (size_t)t, with(T.at((size_t)t), "clips", fm::makeArr(std::move(rest)))));
  commitRoot(pageEdited(R, [&](PageRows& rows) { putOn(rows, track, with(clip, "start", Value::num(std::max(0.0, start)))); }), "Add audio to Live");
  return true;
}
bool Song::removeFromLivePage(const std::string& id) {
  if (liveOn) return false;
  bool found = false;
  const Value R = pageEdited(value(), [&](PageRows& rows) { found = takeOff(rows, id).isObj(); });
  if (found) commitRoot(R, "Remove from Live");
  return found;
}
bool Song::livePageToSong(const std::string& id, const std::string& to, double at) {
  const int ti = trackIndex(to);
  if (liveOn || ti < 0) return false;
  Value c;
  pageEdited(value(), [&](PageRows& rows) { c = takeOff(rows, id); });
  if (!c.isObj()) return false;
  c = without(with(with(c, "id", Value::str("c" + fm::edits::newId())), "start", Value::num(std::max(0.0, at))), "link");
  const Value T = value().get("tracks"), C = T.at((size_t)ti).get("clips");
  std::vector<Value> all;
  for (size_t i = 0; i < C.size(); ++i) all.push_back(C.at(i));
  all.push_back(c);
  commitRoot(with(value(), "tracks", put(T, (size_t)ti, with(T.at((size_t)ti), "clips", fm::makeArr(std::move(all))))), "Copy from Live");
  return true;
}

int Song::copyToLive(const std::vector<std::string>& ids, bool* past) {
  if (liveOn) return 0;
  std::vector<std::pair<std::string, Value>> found;
  double first = 1e18, last = 0;
  const Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j) {
      if (std::find(ids.begin(), ids.end(), text(C.at(j).get("id"))) == ids.end()) continue;
      found.push_back({text(T.at(i).get("id")), C.at(j)});
      const double s = num(C.at(j).get("start"), 0);
      first = std::min(first, s);
      last = std::max(last, s + num(C.at(j).get("len"), 0));
    }
  }
  if (found.empty()) return 0;
  const double from = sigs.pos(first).start;  // the first bar of the selection becomes the page's bar 1
  if (past) *past = last - from > liveBeats() + 1e-6;
  commitRoot(onPages(value(), [&](Value L) {
    Value P = L.get("pg").at(curOf(L)), t = P.get("t").isObj() ? P.get("t") : fm::emptyObj();
    for (auto& [track, clip] : found) {
      std::vector<Value> all;
      const Value C = t.get(track);
      for (size_t i = 0; i < C.size(); ++i) all.push_back(C.at(i));
      all.push_back(without(with(with(clip, "id", Value::str("c" + fm::edits::newId())), "start", Value::num(std::max(0.0, num(clip.get("start"), 0) - from))), "link"));
      t = with(t, track.c_str(), fm::makeArr(std::move(all)));
    }
    return withPage(L, curOf(L), with(P, "t", t));
  }), "Copy to Live");
  return (int)found.size();
}

}  // namespace fn::song
