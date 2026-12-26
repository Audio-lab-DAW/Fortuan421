// Fortuan Native: the Browser's Stash tab (see stash_page.h).
#include "arrange/stash_page.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/clip_look.h"
#include "arrange/draw_util.h"
#include "clips/clips.h"
#include "devices/browser_list.h"
#include "files/audio.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {
constexpr float kTextH = 17, kGap = 10, kLine = dev::kBrowseRow;

std::string lower(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return s;
}
std::string number(double v) {
  char t[32];
  std::snprintf(t, sizeof t, "%.2f", v);
  std::string s = t;
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}
std::string count(size_t n) { return std::to_string(n) + (n == 1 ? " clip" : " clips"); }
}  // namespace

// ------------------------------------------------------------------------------------------------- the clips
class StashGrid : public View {
 public:
  StashGrid(ArrangeScreen* s, StashPage* p) : fS(s), fPage(p) { setMeasured(); }

  SkSize measure(float maxW, bool, float, bool) override {
    const int cols = columns(maxW), n = (int)fShown.size();
    return {maxW, std::max(pitch(), ((n + cols - 1) / cols) * pitch())};
  }

  // what is shown: the song's Stash through the search
  void read(bool force) {
    const song::Song* S = fS->song();
    std::string sig = S ? std::to_string((size_t)S) + "|" + std::to_string(S->version) : "";
    if (!force && sig == fSig) return;
    fSig = std::move(sig);
    std::vector<song::Parked> now;
    if (S) {
      const std::string q = lower(fQuery);
      for (const song::Parked& p : S->shelf)
        if (q.empty() || lower(p.clip.name).find(q) != std::string::npos || lower(trackName(p)).find(q) != std::string::npos) now.push_back(p);
    }
    if (S && (fSortBy || fBack))
      std::stable_sort(now.begin(), now.end(), [this](const song::Parked& a, const song::Parked& b) {
        int d = 0;
        if (fSortBy == 1) d = a.clip.len < b.clip.len ? -1 : a.clip.len > b.clip.len;
        else if (fSortBy == 2) d = lower(trackName(a)).compare(lower(trackName(b)));
        else if (fSortBy == 3) d = a.at < b.at ? -1 : a.at > b.at;
        if (!d) d = lower(a.clip.name).compare(lower(b.clip.name));
        return fBack ? d > 0 : d < 0;
      });
    const bool other = now.size() != fShown.size();
    fShown = std::move(now);
    if (!find(sel)) sel.clear();
    if (!hear.id.empty() && (!S || std::none_of(S->shelf.begin(), S->shelf.end(), [&](const song::Parked& p) { return p.id == hear.id; }))) stop();
    fHot = -1;
    invalidate();
    if (other) relayout();
  }
  void setQuery(const std::string& q) { if (q != fQuery) { fQuery = q; read(true); } }
  const std::string& query() const { return fQuery; }

  const std::vector<song::Parked>& shown() const { return fShown; }
  const song::Parked* find(const std::string& id) const {
    for (const auto& p : fShown) if (p.id == id) return &p;
    return nullptr;
  }
  int indexOf(const std::string& id) const {
    for (int i = 0; i < (int)fShown.size(); ++i) if (fShown[(size_t)i].id == id) return i;
    return -1;
  }

  // ---- the views: tiles as large as the slider says, or a line for each clip
  void setLook(bool list, float tileW) {
    if (list == fList && tileW == fTileW) return;
    fList = list;
    fTileW = tileW;
    fClipH = std::round(std::clamp(tileW * 0.3f, 34.f, 104.f));
    fHot = -1;
    invalidate();
    relayout();
  }
  void setSort(int col, bool back) { if (col != fSortBy || back != fBack) { fSortBy = col; fBack = back; read(true); } }  // 0 name (the order they came in until it is clicked), 1 length, 2 track, 3 place
  dev::TableColumns table;
  float pitch() const { return fList ? kLine : fClipH + kTextH + kGap; }
  int columns(float w) const { return fList ? 1 : std::max(1, (int)std::floor((w + kGap) / (fTileW + kGap))); }
  int cols() const { return columns(bounds().width()); }
  SkRect tile(int i) const {  // the clip and the words under it
    if (fList) return SkRect::MakeXYWH(0, i * kLine, bounds().width(), kLine);
    const int n = cols();
    const float w = std::min(fTileW * 1.6f, (bounds().width() - (n - 1) * kGap) / n);
    return SkRect::MakeXYWH((i % n) * (w + kGap), (i / n) * pitch(), w, fClipH + kTextH);
  }
  SkRect clipBox(int i) const {
    const SkRect t = tile(i);
    return fList ? SkRect::MakeXYWH(t.left() + 8, t.top() + 2, 87, t.height() - 4) : SkRect::MakeXYWH(t.left() + 2, t.top() + 2, t.width() - 4, fClipH - 4);
  }
  int at(SkPoint p) const {
    for (int i = 0; i < (int)fShown.size(); ++i) if (tile(i).contains(p.x(), p.y())) return i;
    return -1;
  }

  std::string trackName(const song::Parked& p) const {
    const song::Song* S = fS->song();
    const int t = S ? S->trackIndex(p.track) : -1;
    return t >= 0 ? S->tracks[(size_t)t].name : std::string();
  }
  SkColor color(const song::Parked& p) const {
    const song::Song* S = fS->song();
    const int t = S ? S->trackIndex(p.track) : -1;
    return t >= 0 ? S->tracks[(size_t)t].color : 0xff8a93a6;  // colour: the track it came from is gone
  }
  std::string length(const song::Parked& p) const {
    const song::Song* S = fS->song();
    if (!S) return {};
    const double bar = S->barBeats(p.home ? p.at : 0), bars = p.clip.len / bar;
    std::string s = p.clip.len < bar - 1e-6 ? number(p.clip.len) + (std::abs(p.clip.len - 1) < 1e-6 ? " beat" : " beats") : number(bars) + (std::abs(bars - 1) < 0.005 ? " bar" : " bars");
    if (p.times > 1.001) s += " \xC3\x97 " + number(p.times);
    return s;
  }
  std::string cell(const song::Parked& p, int col) const {
    if (col == 1) return length(p);
    if (col == 2) return trackName(p);
    return p.home && fS->song() ? "bar " + fS->song()->sigs.bar(p.at) : std::string();
  }
  std::string words(const song::Parked& p) const {
    const song::Song* S = fS->song();
    if (!S) return {};
    std::string s = length(p);
    if (const std::string t = trackName(p); !t.empty()) s += " \xC2\xB7 " + t;
    if (p.home) s += " \xC2\xB7 bar " + S->sigs.bar(p.at);
    return s;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect dirty = SkRect::MakeEmpty();
    c->getLocalClipBounds(&dirty);
    for (int i = 0; i < (int)fShown.size(); ++i) {
      const SkRect t = tile(i);
      if (!SkRect::Intersects(t.makeOutset(3, 3), dirty)) continue;
      const song::Parked& p = fShown[(size_t)i];
      const SkRect r = clipBox(i);
      const bool on = p.id == sel, playing = p.id == hear.id;
      if (fList) dev::drawBrowseRow(c, x.th, t, on, i == fHot);
      drawClipLook(c, x, fS->timeline(), p.clip, color(p), r, 0, "|stash");
      if (!fList && (on || i == fHot)) {
        SkPaint q = fillP(on ? x.th.accent : withAlpha(x.th.ink, 0.45f));
        q.setStyle(SkPaint::kStroke_Style);
        q.setStrokeWidth(on ? 2 : 1);
        c->drawRRect(SkRRect::MakeRectXY(r.makeOutset(1, 1), markCorner(5), markCorner(5)), q);
      }
      if (playing) c->drawRect(LinePos::line(this, r.left() + hear.at * r.width(), 1.5f, r.top(), r.bottom()), fillP(x.th.ink));
      if (fList) {
        for (const auto& k : table.slots(bounds().width())) {
          const float left = k.col ? k.x : r.right() + 9;
          dev::browseWords(c, x, k.col ? cell(p, k.col) : p.clip.name.empty() ? (p.clip.midi ? "MIDI clip" : "Audio clip") : p.clip.name, left, t.centerY(), k.x + k.w - left, k.col ? x.th.fs1 : x.th.fs2,
                           k.col ? dev::browseQuiet(x.th, on, x.th.lab) : dev::browseInk(x.th, on, x.th.ink), !k.col && on ? 600 : 400);
        }
        continue;
      }
      c->save();
      c->clipRect(SkRect::MakeLTRB(t.left(), r.bottom(), t.right() - 2, t.bottom()));
      textAt(c, x, words(p), t.left() + 3, t.bottom() - 4, 11, playing || on ? x.th.ink : x.th.lab);
      c->restore();
    }
    if (!fShown.empty()) return;
    const bool any = fS->song() && !fS->song()->shelf.empty();
    const SkRect room = SkRect::MakeXYWH(0, 0, bounds().width(), std::max(pitch(), 40.f));
    if (any) emptyLine(c, x, "Nothing with that name in the Stash", room, 40);
    else if (!emptyLine(c, x, "Drag a clip here to keep it out of the song. It is saved with the song", room, 40)) emptyLine(c, x, "Drag a clip here to keep it", room, 40);
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    const SkRect w = winRect();
    const SkPoint win{w.left() + p.x() * winScale(), w.top() + p.y() * winScale()};
    if (const bool was = fGrab.moving; const int step = fGrab.step(e)) {
      if (find(fHeld) && fPage->onDrag) {
        if (!was) stop();
        fDragging = step == 1;
        fPage->onDrag(fHeld, step, win, e.mods & kShift);
      }
      return true;
    }
    const int i = at(p);
    if (e.kind == PointerEvent::Move) {
      if (i != fHot) {
        mark(fHot);
        mark(fHot = i);
        cursor = i >= 0 ? Cursor::Point : Cursor::None;
        tip = i < 0 ? "" : "Click to listen, double-click to put it at the playhead, or drag it onto a track";
      }
      return false;
    }
    if (e.kind == PointerEvent::Up) {
      // a click plays; the first half of a double-click too, the second half then puts it in the song
      if (e.button == 0 && i >= 0 && fShown[(size_t)i].id == fHeld && !fTwice) fPage->listen(std::string(fHeld));
      fHeld.clear();
      return true;
    }
    if (e.kind != PointerEvent::Down) return false;
    fPage->focus();
    if (i < 0) {
      if (e.button == 1) menu("", win);
      else fPage->select("");
      return true;
    }
    const std::string id = fShown[(size_t)i].id;
    fPage->select(id);
    if (e.button == 1) { menu(id, win); return true; }
    if (e.button != 0) return false;
    fHeld = id;
    fTwice = e.clicks > 1;
    if (fTwice) { stop(); fPage->toPlayhead(id); }
    else fGrab.down(e);
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { mark(fHot); fHot = -1; } }
  bool giveUp() {  // Escape while one is dragged
    if (!fDragging) return false;
    fGrab = {};
    fDragging = false;
    if (fPage->onDrag) fPage->onDrag(fHeld, 3, {0, 0}, false);
    return true;
  }

  void menu(const std::string& id, SkPoint win) {
    if (!window()) return;
    StashPage* P = fPage;
    std::vector<MenuItem> m;
    if (const song::Parked* p = find(id)) {
      MenuItem h{p->clip.name.empty() ? (p->clip.midi ? "MIDI clip" : "Audio clip") : p->clip.name};
      h.head = true;
      m.push_back(h);
      m.push_back({hear.id == id ? "Stop" : "Listen", [P, id] { P->listen(id); }});
      m.push_back({"Put at the playhead", [P, id] { P->toPlayhead(id); }});
      m.push_back({"Put back where it was", [P, id] { P->putBack(id); }});
      const bool home = fS->song()->stashHome(id);
      m.back().disabled = !home;
      m.back().tip = home ? "On its own track, at bar " + fS->song()->sigs.bar(p->at) : p->home ? "Its track is gone. Drag it onto another one" : "An older version kept this clip without its place. Drag it onto a track";
      m.push_back({"-"});
      m.push_back({"Rename\xE2\x80\xA6", [P, id] { P->rename(id); }});
      m.push_back({"Delete", [P, id] { P->remove(id); }});
      m.back().danger = true;
    } else {
      const size_t n = fS->song() ? fS->song()->shelf.size() : 0;
      m.push_back({"Empty the Stash", [P] { P->remove(""); }});
      m.back().danger = true;
      m.back().disabled = !n;
    }
    openMenu(*window(), std::move(m), win);
  }

  // ---- one clip by itself: a sound through the preview voice, notes on the instrument of its track
  struct Hear {
    std::string id, track;
    double secs = 0, t0 = -1;
    float at = 0;
    std::vector<song::Note> notes;
    size_t next = 0;
    std::vector<std::pair<double, int>> offs;  // when, pitch
  } hear;
  std::string sel;

  void stop() {
    if (hear.id.empty()) return;
    if (hear.notes.empty()) fS->engine().previewStop();
    for (auto& [t, p] : hear.offs) fS->engine().note(hear.track, false, p, 0);
    const int i = indexOf(hear.id);
    hear = Hear();
    fLine = LinePos();
    mark(i);
  }
  void play(const std::string& id) {
    stop();
    song::Song* S = fS->song();
    const song::Parked* P = find(id);
    if (!S || !P) return;
    const song::Clip& k = P->clip;
    const double spb = 60 / std::max(1.0, S->bpm);
    Hear h;
    h.id = id;
    h.secs = k.len * spb;
    if (k.midi) {
      int ti = S->trackIndex(P->track);
      if (ti < 0 || !S->fits(ti, k)) {
        ti = -1;
        for (size_t i = 0; i < S->tracks.size() && ti < 0; ++i) if (S->fits((int)i, k)) ti = (int)i;
      }
      if (ti < 0) { fS->hNotify("Add an instrument track to hear this clip", 0); return; }
      h.track = S->tracks[(size_t)ti].id;
      for (const song::Note& n : k.notes) if (n.s >= 0 && n.s < k.len) h.notes.push_back(n);
      std::sort(h.notes.begin(), h.notes.end(), [](const song::Note& a, const song::Note& b) { return a.s < b.s; });
      if (h.notes.empty()) return;
    } else {
      files::Pcm pcm;
      std::string err;
      if (k.buf.empty() || S->audioDir().empty() || !files::readAudio(S->audioDir() + "/a_" + k.buf + ".wav", pcm, err) || pcm.L.empty()) {
        fS->hNotify("This sound is not loaded yet", 0);
        return;
      }
      const size_t n = pcm.L.size(), a = std::min(n - 1, (size_t)std::max(0.0, k.off * spb * pcm.sr)), e = std::min(n, a + (size_t)(h.secs * pcm.sr));
      if (e <= a) return;
      auto cut = [&](const std::vector<float>& v) { return v.size() < e ? std::vector<float>() : std::vector<float>(v.begin() + (long)a, v.begin() + (long)e); };
      h.secs = double(e - a) / pcm.sr;
      fS->engine().preview(cut(pcm.L), cut(pcm.R), pcm.sr);
    }
    hear = std::move(h);
    mark(indexOf(id));
    animate();
  }
  bool tick(double now) override {
    if (hear.id.empty()) return false;
    if (hear.t0 < 0) hear.t0 = now;
    const double t = now - hear.t0, spb = 60 / std::max(1.0, fS->song() ? fS->song()->bpm : 120.0);
    for (auto it = hear.offs.begin(); it != hear.offs.end();) {
      if (it->first > t) { ++it; continue; }
      fS->engine().note(hear.track, false, it->second, 0);
      it = hear.offs.erase(it);
    }
    for (; hear.next < hear.notes.size() && hear.notes[hear.next].s * spb <= t; ++hear.next) {
      const song::Note& n = hear.notes[hear.next];
      fS->engine().note(hear.track, true, n.p, n.v);
      hear.offs.push_back({std::min(hear.secs, n.s * spb + std::max(0.03, n.l * spb)), n.p});
    }
    if (t >= hear.secs) { stop(); return false; }
    if (const int i = indexOf(hear.id); i >= 0) {  // only the strip the line leaves and the one it comes to
      const SkRect r = clipBox(i);
      const float was = r.left() + hear.at * r.width();
      hear.at = float(t / hear.secs);
      const float x = r.left() + hear.at * r.width();
      if (fLine.moved(this, x, r.left(), r.right())) invalidate(SkRect::MakeLTRB(std::min(was, x) - 2, r.top(), std::max(was, x) + 2, r.bottom()));
    }
    return true;
  }
  void stilled() override { stop(); }  // the tab was left: its ticks are gone, and with them the ends of its notes

  void mark(int i) { if (i >= 0 && i < (int)fShown.size()) invalidate(tile(i).makeOutset(3, 3)); }
  std::string describe() const override { return "stashed clips"; }

 private:
  ArrangeScreen* fS;
  StashPage* fPage;
  std::vector<song::Parked> fShown;
  std::string fQuery, fSig, fHeld;
  int fHot = -1, fSortBy = 0;
  float fTileW = 176, fClipH = 52;
  bool fList = false, fBack = false;
  bool fTwice = false, fDragging = false;
  dev::Grab fGrab;
  LinePos fLine;
};

// ------------------------------------------------------------------------------------------------- the page
StashPage::StashPage(ArrangeScreen* s) : fS(s) {
  gap(8).alignItems(3);
  clips = true;
  View* bar = fBar = add<View>();
  bar->row().alignItems(1).gap(8).height(26);
  fSearch = bar->add<TextField>("", "Search the Stash", 200);
  YGNodeStyleSetFlexShrink(fSearch->node(), 1);
  YGNodeStyleSetMinWidth(fSearch->node(), 110);
  fSearch->tip = "Clips by their name or their track's name";
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fStatus = bar->add<Label>("", 1, Label::Lab);
  fStatus->lines(1);
  fStatus->grow(1).shrink(1);
  fEmpty = bar->add<Button>("Empty the Stash", [this] { remove(""); });
  fEmpty->tip = "Deletes every clip in here. Undo brings them back";
  using dev::BrowseView;
  constexpr auto bit = dev::BrowseLook::bit;
  fSwitch = bar->add<dev::ViewSwitch>(bit(BrowseView::Overview) | bit(BrowseView::List) | bit(BrowseView::Pictures), false);
  YGNodeStyleSetMargin(bar->node(), YGEdgeHorizontal, dev::kPagePad);
  dev::BrowsePart* part = add<dev::BrowsePart>();
  part->grow(1);
  YGNodeStyleSetFlexBasis(part->node(), 0);
  auto scroll = std::make_unique<ScrollView>();
  fScroll = scroll.get();
  fScroll->grow(1);
  YGNodeStyleSetFlexBasis(fScroll->node(), 0);
  fGrid = fScroll->content()->add<StashGrid>(s, this);
  fGrid->table.marks = false;
  fGrid->table.all = {{"Name"}, {"Length", 120}, {"Track", 170}, {"Stood at", 90}};
  fPartHead = part->add<dev::ListHead>(&fGrid->table, [this] { fShut = !fShut; setLook(fLook); });
  fHead = fPartHead->table();
  part->addChild(std::move(scroll));
  fHead->onSort = [this](int col) {
    const bool back = fHead->sorted() == col && !fHead->back();
    fHead->setSort(col, back);
    fGrid->setSort(col, back);
  };
  fHead->onWidth = [this](int col, float w, bool) {
    fGrid->table.all[(size_t)col].w = w > 0 ? w : col == 1 ? 120 : col == 2 ? 170 : col == 3 ? 90 : 0;
    fHead->invalidate();
    fGrid->invalidate();
  };
  status();
}

StashPage::~StashPage() { fGrid->stop(); }

void StashPage::setSlim(bool on) {
  fSlim = on;
  dev::slimBar(fBar, fSearch, 200, 26, on);
  fSwitch->setHidden(on);
  setLook(fLook);
}

void StashPage::setLook(const dev::BrowseLook& look) {
  fLook = look;
  const dev::BrowseLook l = fSwitch->shown(look);
  const bool list = l.view == dev::BrowseView::List;
  fPartHead->set(list ? "Name" : "Stash", fGrid->shown().empty() ? -1 : (int)fGrid->shown().size(), !fShut, list);
  fScroll->setHidden(fShut);
  // the tiles keep off the edges, the lines run from one to the other
  for (YGEdge e : {YGEdgeHorizontal, YGEdgeTop}) YGNodeStyleSetMargin(fGrid->node(), e, list ? 0 : dev::kPagePad);
  fGrid->setLook(list, l.view == dev::BrowseView::Pictures ? std::max(112.f, l.size * 1.6f) : fSlim ? 134 : 176);
  relayout();
}

void StashPage::shown() {
  fGrid->read(true);
  status();
}

void StashPage::songChanged() {
  fGrid->read(false);
  status();
}

void StashPage::setQuery(const std::string& q) {
  if (fSearch->value() != q) fSearch->setValue(q);
  if (fShut && !q.empty()) { fShut = false; setLook(fLook); }
  fGrid->setQuery(q);
  fScroll->scrollTo(0);
  status();
}

void StashPage::status() {
  const song::Song* S = fS->song();
  const size_t all = S ? S->shelf.size() : 0, n = fGrid->shown().size();
  fStatus->setText(!all ? "" : n < all ? std::to_string(n) + " of " + count(all) : count(all) + ". Drag one onto a track to use it");
  fEmpty->setHidden(!all);
  const bool list = fPartHead->fold()->name() == "Name";
  fPartHead->set(list ? "Name" : "Stash", n ? (int)n : -1, !fShut, list);
}

void StashPage::listen(const std::string& id) {
  if (fGrid->hear.id == id) fGrid->stop();
  else fGrid->play(id);
}
void StashPage::stopListening() { fGrid->stop(); }
const std::string& StashPage::listening() const { return fGrid->hear.id; }

void StashPage::select(const std::string& id) {
  if (id == fGrid->sel) return;
  fGrid->mark(fGrid->indexOf(fGrid->sel));
  fGrid->sel = id;
  const int i = fGrid->indexOf(id);
  if (i < 0) return;
  fGrid->mark(i);
  const SkRect r = fGrid->tile(i);
  const float top = fScroll->offset(), h = fScroll->bounds().height();
  if (r.top() < top) fScroll->scrollTo(r.top());
  else if (r.bottom() > top + h) fScroll->scrollTo(r.bottom() - h);
}
const std::string& StashPage::selected() const { return fGrid->sel; }

void StashPage::toPlayhead(const std::string& id) {
  song::Song* S = fS->song();
  const song::Parked* p = fGrid->find(id);
  if (!S || !p) return;
  // its own track, else the selected one when it takes such a clip
  std::string track = p->track;
  if (const int t = S->trackIndex(track); t < 0 || !S->fits(t, p->clip)) {
    const int sel = fS->selTrack;
    if (sel < 0 || sel >= (int)S->tracks.size() || !S->fits(sel, p->clip)) {
      fS->hNotify(p->clip.midi ? "Select an instrument track for this clip" : "Select an audio track for this clip", 0);
      return;
    }
    track = S->tracks[(size_t)sel].id;
  }
  fGrid->stop();
  const std::string made = S->unstash(id, track, fS->cursor(), false);
  if (made.empty()) return;
  fS->select(S->chainOf(made), false);
  fS->edited(true);
}

void StashPage::putBack(const std::string& id) {
  song::Song* S = fS->song();
  std::string track;
  double at = 0;
  if (!S || !S->stashHome(id, &track, &at)) return;
  fGrid->stop();
  const std::string made = S->unstash(id, track, at, false);
  if (made.empty()) return;
  fS->select(S->chainOf(made), false);
  fS->edited(true);
}

void StashPage::rename(const std::string& id) {
  const song::Parked* p = fGrid->find(id);
  if (!p || !window()) return;
  askText(*window(), "Rename clip", p->clip.name, [this, id](const std::string& name) {
    if (song::Song* S = fS->song(); S && S->renameStashed(id, name)) fS->edited(false);
  });
}

void StashPage::remove(const std::string& id) {
  song::Song* S = fS->song();
  if (!S) return;
  const size_t n = id.empty() ? S->shelf.size() : 1;
  if (!S->removeStashed(id)) return;
  fS->edited(false);
  if (id.empty()) fS->hNotify(count(n) + " deleted from the Stash. Undo brings " + (n == 1 ? "it" : "them") + " back", 0);
}

std::vector<std::string> StashPage::ids() const {
  std::vector<std::string> v;
  for (const auto& p : fGrid->shown()) v.push_back(p.id);
  return v;
}
SkRect StashPage::tileRect(const std::string& id) const {
  const int i = fGrid->indexOf(id);
  if (i < 0) return SkRect::MakeEmpty();
  const SkRect w = fGrid->winRect(), b = fGrid->clipBox(i);
  const float k = fGrid->winScale();
  return SkRect::MakeXYWH(w.left() + b.left() * k, w.top() + b.top() * k, b.width() * k, b.height() * k);
}
std::string StashPage::line(const std::string& id) const {
  const song::Parked* p = fGrid->find(id);
  return p ? fGrid->words(*p) : std::string();
}

bool StashPage::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Escape) return fGrid->giveUp();
  if (e.mods & ~kShift) return false;
  const auto& v = fGrid->shown();
  const int i = fGrid->indexOf(fGrid->sel), n = (int)v.size();
  auto go = [&](int d) {
    if (!n) return true;
    const int to = i < 0 ? 0 : i + d;
    if (to >= 0 && to < n) select(std::string(v[(size_t)to].id));
    return true;
  };
  switch (e.key) {
    case Key::Left: return go(-1);
    case Key::Right: return go(1);
    case Key::Up: return go(-fGrid->cols());
    case Key::Down: return go(fGrid->cols());
    case Key::Enter: if (i >= 0) toPlayhead(std::string(fGrid->sel)); return i >= 0;
    case Key::Delete:
    case Key::Backspace: if (i >= 0) remove(std::string(fGrid->sel)); return true;  // never the clips selected in the song
    default: return false;
  }
}

}  // namespace fn::ui
