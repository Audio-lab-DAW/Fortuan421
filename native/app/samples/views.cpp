// Fortuan Native (task NGP samples): the sample browser and Where it clipped screens (see views.h).
#include "samples/views.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "core/ui/win_tab.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::smp {
using namespace fn::ui;

namespace {
const uint32_t kColors[8] = {0xffe5484d, 0xfff76b15, 0xffffc53d, 0xff46a758, 0xff12a594, 0xff3e63dd, 0xff8e4ec6, 0xffd6409f};
const char* kColorNames[8] = {"Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink"};

void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, bool bold = false) {
  if (s.empty() || w <= 4) return;
  TextStyle st;  // one line, an ellipsis when it does not fit
  st.size = size;
  st.color = col;
  st.weight = bold ? 600 : 400;
  st.maxLines = 1;
  auto p = x.text.layout(s, st, w);
  p->paint(c, px, cy - p->getHeight() / 2);
}

void drawMiniWave(SkCanvas* c, const std::string& pk, SkRect r, SkColor col) {
  if (pk.empty()) return;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  const float bw = r.width() / (float)pk.size(), mid = r.centerY();
  for (size_t i = 0; i < pk.size(); ++i) {
    char ch = pk[i];
    int q = ch >= 'a' ? ch - 'a' + 10 : ch - '0';
    float h = std::max(0.5f, q / 35.f * r.height() / 2);
    c->drawRect(SkRect::MakeXYWH(r.left() + i * bw, mid - h, std::max(1.f, bw - 0.6f), 2 * h), p);
  }
}

std::string fmtBpm(double b) {
  if (!(b > 0)) return "";
  char s[24];
  std::snprintf(s, sizeof s, std::fabs(b - std::round(b)) < 0.05 ? "%.0f BPM" : "%.1f BPM", b);
  return s;
}
std::string shortKey(const Info& a) {
  if (a.keyRoot < 0) return "";
  static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return std::string(N[a.keyRoot]) + (a.keyMode == 1 ? "m" : a.keyMode == 2 ? " note" : "");
}

class PanelBox : public Box {
 public:
  explicit PanelBox(float w) : Box(Box::Panel2, 8, true) { width(w).padding(12).gap(8); outset = 14; }
  std::function<void()> onClose;
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { if (onClose) onClose(); window()->closeLayer(this); return true; }
    return false;
  }
};

class Swatch : public View {  // a colour dot to click (ring = the sample's colour)
 public:
  Swatch(uint32_t col, bool on, std::function<void()> click) : fCol(col), fOn(on), fClick(std::move(click)) { cursor = Cursor::Point; width(20).height(20); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCol);
    c->drawCircle(10, 10, hovered() ? 7 : 6, p);
    if (fOn) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1.5f);
      p.setColor(x.th.ink);
      c->drawCircle(10, 10, 9, p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { if (fClick) fClick(); return true; }
    return false;
  }

 private:
  uint32_t fCol;
  bool fOn;
  std::function<void()> fClick;
};

class MiniWave : public View {
 public:
  MiniWave() { height(34); }
  std::string peaks;
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setColor(withAlpha(x.th.ink, 0.05f));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), p);
    drawMiniWave(c, peaks, bounds().makeInset(4, 3), withAlpha(x.th.accent, 0.85f));
  }
};
}  // namespace

// ------------------------------------------------------------------------------------------------- SampleRow
class SampleRow : public View {
 public:
  SampleRow(const Sample& s, SampleBrowser* b, double score, Fit fit, bool compact)
      : fS(s), fB(b), fScore(score), fFit(std::move(fit)), fCompact(compact) {
    cursor = Cursor::Point;
    height(compact ? 24 : 26);
    tip = s.path;
  }
  const Sample& sample() const { return fS; }
  bool selected = false;
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    if (selected || hovered()) {
      p.setColor(selected ? withAlpha(x.th.accentFill, 0.8f) : withAlpha(x.th.ink, 0.06f));
      c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), p);
    }
    if (fS.color) { p.setColor(fS.color); c->drawRect(SkRect::MakeXYWH(0, 3, 3, b.height() - 6), p); }
    const float cy = b.centerY(), W = b.width();
    drawText(c, x, fS.fav ? "\xE2\x98\x85" : "\xE2\x98\x86", 8, cy, 16, x.th.fs2, fS.fav ? x.th.unit : x.th.dis);
    // columns from the right: wave, key, tempo, kind; the name takes the rest
    const float waveW = fCompact ? 70 : 96, keyW = 52, bpmW = 64, kindW = fCompact ? 0 : 62;
    float r = W - 6 - waveW;
    if (fS.a.v == 1) drawMiniWave(c, fS.a.peaks, SkRect::MakeXYWH(r, 4, waveW, b.height() - 8), withAlpha(fS.color ? fS.color : x.th.accent, 0.8f));
    else drawText(c, x, fS.a.v == 0 ? "listening\xE2\x80\xA6" : "can't read", r, cy, waveW, x.th.fs1, x.th.dis);
    r -= keyW + 6;
    drawText(c, x, shortKey(fS.a), r, cy, keyW, x.th.fs1, fFit.key == 1 ? x.th.ok : fFit.key == 0 ? x.th.warn : x.th.lab);
    r -= bpmW + 4;
    drawText(c, x, fmtBpm(fS.a.bpm), r, cy, bpmW, x.th.fs1, fFit.tempo == 1 ? x.th.ok : fFit.tempo == 0 ? x.th.warn : x.th.lab);
    if (kindW > 0) { r -= kindW + 4; drawText(c, x, fS.a.kind, r, cy, kindW, x.th.fs1, x.th.mut); }
    float nameW = r - 30;
    if (fScore >= 0) {
      char s[16];
      std::snprintf(s, sizeof s, "%d%%", (int)std::lround(fScore * 100));
      drawText(c, x, s, r - 40, cy, 38, x.th.fs1, x.th.accent);
      nameW -= 42;
    }
    drawText(c, x, fS.name, 34, cy, nameW - 8, x.th.fs2, selected ? x.th.ink : x.th.lab);
    if (fFit.ok) { p.setColor(x.th.ok); c->drawCircle(27, cy, 2.5f, p); }
  }
  bool pointer(const PointerEvent& e, SkPoint at) override {
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 1) { fB->select(fS.path); fB->rowMenu(fS.path, SkPoint{winRect().left() + at.x(), winRect().top() + at.y()}); return true; }
    if (e.button != 0) return false;
    if (at.x() < 20) { fB->select(fS.path); return true; }
    fB->select(fS.path);
    if (e.clicks >= 2) fB->previewSelected();
    return true;
  }
  std::string describe() const override { return "sample " + fS.name; }

 private:
  Sample fS;
  SampleBrowser* fB;
  double fScore;
  Fit fFit;
  bool fCompact;
};

// ------------------------------------------------------------------------------------------------- SampleBrowser
SampleBrowser::SampleBrowser(Library& lib, SampleHost& host, bool compact) : fLib(lib), fHost(host), fCompact(compact) {
  gap(6).alignItems(3);
  clips = true;
  View* bar = add<View>();
  bar->row().alignItems(1).gap(6);
  fSearch = bar->add<TextField>("", "Search name, tag, key, bright\xE2\x80\xA6", compact ? 200 : 260);
  fSearch->tip = "Search samples by name, tag, kind, key or sound (bright, dark, short\xE2\x80\xA6)";
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fBFav = bar->add<Button>("\xE2\x98\x85", [this] { setFavOnly(!fFav); });
  fBFav->tip = "Favourites only";
  fBFits = bar->add<Button>("Fits this song", [this] { setFitsOnly(!fFits); });
  fBFits->tip = "Key fits the song's key, tempo within 3 %";
  for (auto [k, t] : std::vector<std::pair<std::string, std::string>>{{"", "All"}, {"one-shot", "One-shots"}, {"loop", "Loops"}, {"long", "Long"}}) {
    if (compact && k == "long") continue;
    auto* b = bar->add<Button>(t, [this, k = k] { setKind(k); });
    fKinds.push_back({k, b});
  }
  View* sp = bar->add<View>();
  sp->grow(1);
  fBTempo = bar->add<Button>("At song tempo", [this] { songTempo = !songTempo; fBTempo->setOn(songTempo); });
  fBTempo->setOn(songTempo);
  fBTempo->tip = "Preview loops at the song's tempo";
  bar->add<Button>("+ Folder", [this] {
    fHost.pickFolder([this](const std::string& d) {
      if (d.empty()) return;
      int n = fLib.addFolder(d);
      say("Added " + d + ": " + std::to_string(n) + " sounds");
      refresh();
    });
  })->tip = "Add a folder of samples";

  View* body = add<View>();
  body->row().grow(1).gap(8).alignItems(3);
  if (!compact) {
    fFolders = body->add<View>();
    fFolders->width(150).gap(2);
  }
  fScroll = body->add<ScrollView>();
  fScroll->grow(1);
  fList = fScroll->content();
  fList->gap(1).padding(2);
  fDetail = compact ? add<View>() : body->add<View>();
  if (compact) fDetail->row().alignItems(1).gap(6).height(28);
  else fDetail->width(230).gap(6);
  fInfo = fDetail->add<Label>("", 1, Label::Lab);
  fInfo->lines(compact ? 1 : 8);
  if (compact) fInfo->grow(1);
  fStatus = add<Label>("", 1, Label::Mut);
  for (auto& [k, b] : fKinds) b->setOn(k == fKind);
  refresh();
}

SampleBrowser::~SampleBrowser() { fHost.stopPreview(); }

void SampleBrowser::say(const std::string& s) {
  lastMessage = s;
  if (window()) window()->notify(s, 0);
}

void SampleBrowser::setQuery(const std::string& q) { fQuery = q; fSimTo.clear(); fSimSong = false; rebuildList(); }
void SampleBrowser::setFavOnly(bool on) { fFav = on; fBFav->setOn(on); rebuildList(); }
void SampleBrowser::setFitsOnly(bool on) { fFits = on; fBFits->setOn(on); rebuildList(); }
void SampleBrowser::setKind(const std::string& k) {
  fKind = k;
  for (auto& [kk, b] : fKinds) b->setOn(kk == k);
  rebuildList();
}
void SampleBrowser::showSimilar(const std::string& path, bool sameKind) { fSimTo = path; fSimSame = sameKind; fSimSong = false; rebuildList(); }
void SampleBrowser::showSimilarTo(const Info& a, const std::string& name) {
  fSimInfo = a;
  fSimName = name;
  fSimTo.clear();
  fSimSame = false;
  fSimSong = true;
  rebuildList();
}
void SampleBrowser::clearSimilar() { fSimTo.clear(); fSimSong = false; rebuildList(); }

std::vector<std::string> SampleBrowser::shownPaths() const {
  std::vector<std::string> v;
  for (auto* r : fRows) v.push_back(r->sample().path);
  return v;
}

void SampleBrowser::refresh() {
  fSeen = fLib.version();
  if (fFolders) {
    fFolders->clearChildren();
    fFolders->add<Label>("Folders", 1, Label::Mut, 600);
    for (auto& f : fLib.folders()) {
      std::string n = f;
      size_t s = n.find_last_of("/\\");
      if (s != std::string::npos && s + 1 < n.size()) n = n.substr(s + 1);
      auto* b = fFolders->add<Button>(n, [this, n] { fSearch->setValue(n); setQuery(n); });
      b->tip = f;
    }
    if (fLib.folders().empty()) fFolders->add<Label>("No folders yet: + Folder adds one.", 1, Label::Dis)->lines(3);
  }
  rebuildList();
}

void SampleBrowser::rebuildList() {
  fList->clearChildren();
  fRows.clear();
  SongInfo song = fHost.song();
  if (similarMode()) {
    Sample to;
    if (fSimSong) to.name = fSimName; else fLib.get(fSimTo, &to);
    auto* back = fList->add<Button>("\xE2\x86\x90 Back   \xC2\xB7   Similar to " + to.name + (fSimSame ? " (same kind)" : ""), [this] { clearSimilar(); });
    back->alignSelf(0);
    for (auto& [s, score] : fSimSong ? fLib.similarTo(fSimInfo, 60) : fLib.similar(fSimTo, 60, fSimSame)) {
      auto* r = fList->add<SampleRow>(s, this, score, fits(s.a, song), fCompact);
      fRows.push_back(r);
    }
  } else {
    Query q;
    q.text = fQuery;
    q.favOnly = fFav;
    q.fitsOnly = fFits;
    q.kind = fKind;
    q.song = song;
    q.limit = 400;
    for (auto& s : fLib.search(q)) {
      auto* r = fList->add<SampleRow>(s, this, -1, fits(s.a, song), fCompact);
      fRows.push_back(r);
    }
  }
  for (auto* r : fRows) r->selected = r->sample().path == fSel;
  int todo = fLib.todo();
  char st[160];
  std::snprintf(st, sizeof st, "%zu shown \xC2\xB7 %zu samples%s", fRows.size(), fLib.size(),
                todo ? (" \xC2\xB7 listening to " + std::to_string(todo) + " (only while stopped)").c_str() : "");
  fStatus->setText(st);
  if (fRows.empty() && fLib.size() == 0) fList->add<Label>("Add a folder of samples with + Folder.", 2, Label::Mut);
  else if (fRows.empty()) fList->add<Label>("Nothing matches.", 2, Label::Mut);
  showDetail();
  relayout();
  if (window() && todo > 0) wakeAt(now() + 0.5);
}

void SampleBrowser::wake(double t) {
  if (fLib.version() != fSeen) {
    float off = fScroll->offset();
    refresh();
    fScroll->scrollTo(off);
  } else if (fLib.todo() > 0) {
    wakeAt(t + 0.5);
  }
}

void SampleBrowser::select(const std::string& path) {
  fSel = path;
  for (auto* r : fRows) {
    bool s = r->sample().path == path;
    if (s != r->selected) { r->selected = s; r->invalidate(); }
  }
  showDetail();
}

void SampleBrowser::showDetail() {
  // rebuild the detail side for the selection
  while (fDetail->children().size() > 1) fDetail->removeChild(fDetail->children().back().get());
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) {
    fInfo->setText(fCompact ? "" : "Pick a sample: double-click previews, right-click for more.");
    return;
  }
  SongInfo song = fHost.song();
  Fit f = fits(s.a, song);
  std::string info = s.name;
  if (fCompact) {
    info += "  \xC2\xB7 " + s.a.kind + (s.a.bpm > 0 ? " \xC2\xB7 " + fmtBpm(s.a.bpm) : "") + (s.a.keyRoot >= 0 ? " \xC2\xB7 " + keyName(s.a.keyRoot, s.a.keyMode) : "");
  } else {
    char d[64];
    std::snprintf(d, sizeof d, "%.2f s", s.a.d);
    info += "\n" + s.a.kind + " \xC2\xB7 " + d + (s.a.bpm > 0 ? " \xC2\xB7 " + fmtBpm(s.a.bpm) : "");
    if (s.a.keyRoot >= 0) info += "\nKey " + keyName(s.a.keyRoot, s.a.keyMode);
    if (!s.a.words.empty()) { info += "\nSounds"; for (auto& w : s.a.words) info += " " + w; }
    info += "\n" + std::string(f.ok ? "Fits this song: " : "This song: ") + f.why;
    if (!s.tags.empty()) { info += "\nTags:"; for (auto& t : s.tags) info += " #" + t; }
  }
  fInfo->setText(info);
  if (!fCompact) {
    auto* w = fDetail->add<MiniWave>();
    w->peaks = s.a.peaks;
  }
  View* b1 = fDetail->add<View>();
  b1->row().gap(4).wrap();
  b1->add<Button>("\xE2\x96\xB6 Preview", [this] { previewSelected(); });
  b1->add<Button>("Similar", [this] { showSimilar(fSel); });
  b1->add<Button>("To a track", [this] { insertSelected(); });
  b1->add<Button>(s.fav ? "\xE2\x98\x85" : "\xE2\x98\x86", [this, fav = s.fav] { fLib.setFav(fSel, !fav); refresh(); })->tip = "Favourite";
  b1->add<Button>("To Sampler", [this] { samplerSelected(); })->tip = "On every key of a new Sampler track";
  if (!fCompact) {
    View* cs = fDetail->add<View>();
    cs->row().gap(4).wrap();
    for (int i = 0; i < 8; ++i) {
      auto* b = cs->add<Swatch>(kColors[i], s.color == kColors[i], [this, i, on = s.color == kColors[i]] { fLib.setColor(fSel, on ? 0 : kColors[i]); refresh(); });
      b->tip = kColorNames[i];
    }
    fTag = fDetail->add<TextField>("", "Add a tag + Enter", 210);
    fTag->onEnter = [this](const std::string& t) { fLib.addTag(fSel, t); refresh(); };
  }
  relayout();
}

void SampleBrowser::previewSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  double rate = 1;
  if (songTempo && s.a.bpm > 0) {
    Fit f = fits(s.a, fHost.song());
    rate = f.tempo == 1 ? f.rate : fHost.song().bpm / s.a.bpm;
    // a far-off tempo plays as recorded rather than at a silly speed
    if (rate < 0.5 || rate > 2) rate = 1;
  }
  std::string why;
  if (fHost.preview(s, rate, &why)) {
    char m[96];
    std::snprintf(m, sizeof m, "Preview %s%s", s.name.c_str(), rate != 1 ? (" at " + std::to_string((int)std::lround(rate * 100)) + " %").c_str() : "");
    lastMessage = m;
  } else {
    say(why.empty() ? "No preview" : why);
  }
}

void SampleBrowser::insertSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  std::string why;
  if (fHost.insert(s, &why)) say("Added " + s.name + " to the track");
  else say(why.empty() ? "Could not add it" : why);
}

void SampleBrowser::samplerSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  std::string why;
  if (fHost.toSampler(s, &why)) say(s.name + " is on a new Sampler track");
  else say(why.empty() ? "Could not add it" : why);
}

void SampleBrowser::rowMenu(const std::string& path, SkPoint at) {
  if (!window()) return;
  Sample s;
  if (!fLib.get(path, &s)) return;
  std::vector<ui::MenuItem> colours;
  for (int i = 0; i < 8; ++i) {
    ui::MenuItem m{kColorNames[i], [this, path, i] { fLib.setColor(path, kColors[i]); refresh(); }};
    m.check = true;
    m.checked = s.color == kColors[i];
    colours.push_back(m);
  }
  ui::MenuItem col{"Colour", nullptr};
  col.kids = colours;
  ui::MenuItem fav{s.fav ? "Remove from favourites" : "Add to favourites", [this, path, f = s.fav] { fLib.setFav(path, !f); refresh(); }};
  std::vector<ui::MenuItem> items = {
      {"Find similar", [this, path] { showSimilar(path); }},
      {"Find similar, same kind only", [this, path] { showSimilar(path, true); }},
      {"-"},
      {"Preview", [this] { previewSelected(); }},
      {"To a track", [this] { insertSelected(); }},
      {"-"},
      fav, col,
      {"No colour", [this, path] { fLib.setColor(path, 0); refresh(); }},
      {"Show only its folder", [this, s] {
         std::string n = s.path;
         size_t e = n.find_last_of("/\\");
         n = e == std::string::npos ? "" : n.substr(0, e);
         size_t b = n.find_last_of("/\\");
         if (b != std::string::npos) n = n.substr(b + 1);
         fSearch->setValue(n);
         setQuery(n);
       }},
      {"-"},
      {"To Sampler", [this] { samplerSelected(); }},
  };
  openMenu(*window(), items, at);
}

bool SampleBrowser::key(const KeyEvent& e) {
  if (!e.down || fRows.empty()) return false;
  if (e.key == Key::Down || e.key == Key::Up) {
    int i = 0;
    for (size_t k = 0; k < fRows.size(); ++k) if (fRows[k]->sample().path == fSel) i = (int)k + (e.key == Key::Down ? 1 : -1);
    i = std::max(0, std::min((int)fRows.size() - 1, i));
    select(fRows[i]->sample().path);
    previewSelected();  // the page's arrow-key audition
    return true;
  }
  if (e.key == Key::Enter) { insertSelected(); return true; }
  return false;
}

View* openSampleBrowser(Window& w, Library& lib, SampleHost& host, SampleBrowser** out) {
  auto box = std::make_unique<PanelBox>(900);
  PanelBox* b = box.get();
  b->height(560);
  addFloatPill(b, "Sample browser");
  auto* sb = b->add<SampleBrowser>(lib, host, false);
  sb->grow(1);
  if (out) *out = sb;
  return w.openLayer(std::move(box), {60, 50}, false, false);
}

// ------------------------------------------------------------------------------------------------- Where it clipped
class ClipMapView : public View {
 public:
  ClipMapView(ClipLog& log, ClipLogHost& host) : fLog(log), fHost(host) { fTracks = host.tracks(); relayoutSize(); }
  static constexpr float kName = 96, kRow = 20, kMaster = 44;
  void reload() { fTracks = fHost.tracks(); relayoutSize(); invalidate(); }
  void relayoutSize() { height(8 + kRow * (float)fTracks.size() + kMaster + 8); }
  double span() const {
    double s = std::max(16.0, fHost.songBeats());
    for (auto& p : fLog.places()) s = std::max(s, fLog.bars.barStart(p.bar));
    s = std::max(s, (double)fLog.masterWave().size());
    return s;
  }
  float xOf(double beat) const { return kName + (float)(beat / span()) * (bounds().width() - kName - 6); }
  float rowY(const std::string& id) const {
    if (id == "@master") return 8 + kRow * (float)fTracks.size() + kMaster / 2;
    for (size_t i = 0; i < fTracks.size(); ++i) if (fTracks[i].id == id) return 8 + kRow * (float)i + kRow / 2;
    return -1;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.ink, 0.04f));
    c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), p);
    const song::SigMap& G = fLog.bars;
    // bar lines every 4 bars
    p.setColor(withAlpha(x.th.ink, 0.06f));
    for (int k = 0; G.barStart(k) < span(); k += 4) c->drawRect(SkRect::MakeXYWH(xOf(G.barStart(k)), 4, 1, b.height() - 8), p);
    for (size_t i = 0; i < fTracks.size(); ++i) {
      const auto& t = fTracks[i];
      float y = 8 + kRow * (float)i;
      drawText(c, x, t.name, 8, y + kRow / 2, kName - 12, x.th.fs1, x.th.lab);
      for (auto& [s, l] : t.clips) {
        SkRect r = SkRect::MakeLTRB(xOf(s), y + 3, std::max(xOf(s) + 2, xOf(s + l)), y + kRow - 3);
        bool hot = false;
        for (auto& pl : fLog.places())
          if (pl.track == t.id) {
            const double a = G.barStart(pl.bar - 1), e = G.barStart(pl.bar);
            if (a < s + l && e > s) hot = true;
          }
        p.setStyle(SkPaint::kFill_Style);
        p.setColor(withAlpha(t.color, 0.45f));
        c->drawRRect(SkRRect::MakeRectXY(r, 2, 2), p);
        if (hot) {  // the clip that clipped: red outline
          p.setStyle(SkPaint::kStroke_Style);
          p.setStrokeWidth(1.5f);
          p.setColor(x.th.rec);
          c->drawRRect(SkRRect::MakeRectXY(r, 2, 2), p);
        }
      }
      p.setStyle(SkPaint::kFill_Style);
    }
    // master: waveform, 1 byte per beat
    float my = 8 + kRow * (float)fTracks.size(), mh = kMaster - 6;
    drawText(c, x, "Master", 8, my + kMaster / 2, kName - 12, x.th.fs1, x.th.ink, true);
    const auto& wv = fLog.masterWave();
    if (!wv.empty()) {
      SkPath path;
      float mid = my + kMaster / 2;
      for (size_t i = 0; i < wv.size(); ++i) {
        float h = std::min(1.f, wv[i] / 200.f) * mh / 2;
        float x0 = xOf((double)i), x1 = xOf((double)i + 1);
        SkRect r = SkRect::MakeLTRB(x0, mid - h, std::max(x0 + 0.8f, x1 - 0.3f), mid + h);
        p.setColor(wv[i] > 200 ? withAlpha(x.th.rec, 0.9f) : withAlpha(x.th.accent, 0.6f));
        c->drawRect(r, p);
      }
    } else {
      drawText(c, x, "the master's level shows here while the song plays", kName, my + kMaster / 2, b.width() - kName - 10, x.th.fs1, x.th.dis);
    }
    // red dots: one per place, bigger with more hits
    for (auto& pl : fLog.places()) {
      float y = rowY(pl.track);
      if (y < 0) continue;
      float cx = xOf((G.barStart(pl.bar - 1) + G.barStart(pl.bar)) / 2), r = std::min(7.f, 2.5f + std::log2(1.f + pl.hits));
      p.setColor(x.th.rec);
      c->drawCircle(cx, y, r, p);
      p.setColor(withAlpha(SK_ColorWHITE, 0.5f));
      c->drawCircle(cx - r * 0.3f, y - r * 0.3f, r * 0.3f, p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint at) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    const ClipPlace* best = nullptr;
    float bd = 14;
    for (auto& pl : fLog.places()) {
      float y = rowY(pl.track);
      if (y < 0) continue;
      float d = std::hypot(at.x() - xOf((fLog.bars.barStart(pl.bar - 1) + fLog.bars.barStart(pl.bar)) / 2), at.y() - y);
      if (d < bd) { bd = d; best = &pl; }
    }
    if (best) { fHost.locate(best->track, fLog.bars.barStart(best->bar - 1)); return true; }
    if (at.x() > kName) {  // a click elsewhere locates there
      double beat = (at.x() - kName) / std::max(1.f, bounds().width() - kName - 6) * span();
      fHost.locate("", fLog.bars.barAt(beat));
      return true;
    }
    return false;
  }
  std::string describe() const override { return "clip map"; }
  const std::vector<ClipTrackInfo>& tracks() const { return fTracks; }

 private:
  ClipLog& fLog;
  ClipLogHost& fHost;
  std::vector<ClipTrackInfo> fTracks;
};

namespace {
class ClipListRow : public View {
 public:
  ClipListRow(ClipPlace p, std::string name, ClipLogHost& h, double at) : fP(std::move(p)), fName(std::move(name)), fH(h), fAt(at) { cursor = Cursor::Point; height(22); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    if (hovered()) { p.setColor(withAlpha(x.th.ink, 0.06f)); c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), p); }
    p.setColor(x.th.rec);
    c->drawCircle(10, b.centerY(), 3.5f, p);
    drawText(c, x, fName, 20, b.centerY(), 170, x.th.fs2, x.th.ink);
    drawText(c, x, "bar " + std::to_string(fP.bar), 200, b.centerY(), 70, x.th.fs2, x.th.lab);
    char s[64];
    std::snprintf(s, sizeof s, "%d hit%s \xC2\xB7 peak %+.1f dB", fP.hits, fP.hits == 1 ? "" : "s", 20 * std::log10(std::max(1e-6f, fP.peak)));
    drawText(c, x, s, 280, b.centerY(), b.width() - 290, x.th.fs1, x.th.mut);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fH.locate(fP.track, fAt); return true; }
    return false;
  }
  std::string describe() const override { return "clip " + fName + " bar " + std::to_string(fP.bar); }

 private:
  ClipPlace fP;
  std::string fName;
  ClipLogHost& fH;
  double fAt;  // the bar's first beat
};

class ClipLogPane : public View {
 public:
  ClipLogPane(View* into, ClipLog& log, ClipLogHost& host, std::function<void()> close) : fLog(log), fHost(host) {
    gap(8).alignItems(3);
    View* top = add<View>();
    top->row().alignItems(1).gap(6);
    if (!close) top->add<Label>("Where it clipped", 3, Label::Ink, 600)->grow(1);
    fSum = top->add<Label>("", 1, Label::Mut);
    top->add<Button>("Clear", [this] { fLog.clear(); rebuild(); })->tip = "Forget every clip";
    fTop = top;
    fMap = add<ClipMapView>(log, host);
    fScroll = add<ScrollView>();
    fScroll->height(150);
    rebuild();
  }
  View* top() const { return fTop; }
  void forget() { fLog.clear(); rebuild(); }
  void rebuild() {
    fSeen = fLog.version();
    fMap->reload();
    View* c = fScroll->content();
    c->clearChildren();
    c->gap(1);
    auto tr = fMap->tracks();
    for (auto& pl : fLog.newestFirst()) {
      std::string n = pl.track == "@master" ? "Master" : pl.track;
      for (auto& t : tr) if (t.id == pl.track) n = t.name;
      c->add<ClipListRow>(pl, n, fHost, fLog.bars.barStart(pl.bar - 1));
    }
    if (fLog.places().empty()) c->add<Label>("Nothing clipped. Overs show here while the song plays.", 2, Label::Mut);
    fSum->setText(std::to_string(fLog.total()) + " hits in " + std::to_string(fLog.places().size()) + " places");
    relayout();
    invalidate();
  }
  // the log grows while playing: the window looks again on display frames it is given (twice a second at most)
  void paint(SkCanvas*, const Ctx& x) override {
    if (!fWake) { fWake = true; wakeAt(x.now + 0.5); }
  }
  void wake(double t) override {
    if (fLog.version() != fSeen) rebuild();
    wakeAt(t + 0.5);
  }
  ClipMapView* map() const { return fMap; }

 private:
  ClipLog& fLog;
  ClipLogHost& fHost;
  ClipMapView* fMap;
  ScrollView* fScroll;
  Label* fSum;
  View* fTop = nullptr;
  uint64_t fSeen = 0;
  bool fWake = false;
};
}  // namespace

View* buildClipLog(View* into, ClipLog& log, ClipLogHost& host, std::function<void()> close) {
  const bool tab = (bool)close;
  auto* p = into->add<ClipLogPane>(into, log, host, close);
  if (tab) addWinTab(into, p->top(), "Where it clipped", close, [p] {  // after the pane: the pill lies over it
    return std::vector<ui::MenuItem>{{"Forget every clip", [p] { p->forget(); }}};
  });
  return p;
}

View* openClipLog(Window& w, ClipLog& log, ClipLogHost& host) {
  auto box = std::make_unique<PanelBox>(720);
  PanelBox* b = box.get();
  Window* win = &w;
  buildClipLog(b, log, host, [win, b] { win->closeLayer(b); });
  return w.openLayer(std::move(box), {80, 70}, false, false);
}

}  // namespace fn::smp
