// Fortuan Native: the Browser's Files tab (see files_page.h).
#include "places/files_page.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <memory>
#include <utility>

#include "core/ui/face_button.h"
#include "core/ui/live_sign.h"
#include "core/ui/menu_icons.h"
#include "devices/browser_columns.h"
#include "devices/browser_list.h"
#include "devices/browser_preview.h"
#include "frame/json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::places {
namespace fs = std::filesystem;
using namespace fn::ui;

namespace {
constexpr float kRow = 24, kStep = 16, kPad = 6, kFold = 16;
constexpr SkColor kFolderCol = 0xffe0b25a, kSoundCol = 0xff46a758, kSongCol = 0xff7a8bff;

fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }

// one line, an ellipsis when it does not fit; returns its width
float words(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, int weight = 400, int align = 0) {
  if (s.empty() || w < 6) return 0;
  TextStyle st;
  st.size = size;
  st.color = col;
  st.weight = weight;
  st.maxLines = 1;
  st.align = align;
  auto p = x.text.layout(s, st, w);
  p->paint(c, px, cy - p->getHeight() / 2);
  return p->getLongestLine();
}

std::string sizeText(uint64_t n) {
  char s[32];
  if (n >= (uint64_t)1 << 30) std::snprintf(s, sizeof s, "%.1f GB", n / 1073741824.0);
  else if (n >= (uint64_t)1 << 20) std::snprintf(s, sizeof s, n >= (uint64_t)10 << 20 ? "%.0f MB" : "%.1f MB", n / 1048576.0);
  else std::snprintf(s, sizeof s, "%.0f KB", std::max(1.0, n / 1024.0));
  return s;
}
std::string stemOf(const std::string& name) {
  const size_t dot = name.find_last_of('.');
  return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}
std::string kindOf(const std::string& name) {  // "WAV"
  const size_t dot = name.find_last_of('.');
  std::string e = dot == std::string::npos ? "" : name.substr(dot + 1);
  for (auto& c : e) c = (char)std::toupper((unsigned char)c);
  return e;
}
std::string lastOf(const std::string& dir) {  // a folder's own name
  const fs::path p = u8(dir);
  std::string n = str(p.filename());
  if (n.empty()) n = str(p.parent_path().filename());
  if (n.empty()) n = str(p.root_name());
  return n.empty() ? dir : n;
}
std::string parentOf(const std::string& dir) {
  const fs::path p = u8(dir);
  const fs::path up = p.has_filename() ? p.parent_path() : p.parent_path().parent_path();
  return up == p ? std::string() : str(up);
}
std::string dateText(int64_t t) {
  if (t <= 0) return "";
  const std::time_t tt = (std::time_t)t;
  std::tm v{};
#if defined(_WIN32)
  localtime_s(&v, &tt);
#else
  localtime_r(&tt, &v);
#endif
  char b[64];
  std::strftime(b, sizeof b, "%d.%m.%Y %H:%M", &v);
  return b;
}
std::string many(int n, const char* one, const char* more) { return std::to_string(n) + " " + (n == 1 ? one : more); }

class GlyphButton : public FaceButton {  // a small picture in front of its word, or alone; "up" = an arrow of its own
 public:
  GlyphButton(Face f, const char* pic, const std::string& text, std::function<void()> click, const std::string& name = "")
      : FaceButton(f, pic, text, std::move(click), 0, name), fUp(std::string(pic) == "up") {}

 private:
  void picture(SkCanvas* c, SkPoint centre, SkColor col) override {
    if (!fUp) { FaceButton::picture(c, centre, col); return; }
    const float cx = centre.x(), cy = centre.y();  // an arrow up: the folder above
    SkPathBuilder a;
    a.moveTo(cx - 4.5f, cy - 0.5f);
    a.lineTo(cx, cy - 5);
    a.lineTo(cx + 4.5f, cy - 0.5f);
    a.moveTo(cx, cy - 5);
    a.lineTo(cx, cy + 5);
    SkPaint p = fillP(col);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.6f);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(a.detach(), p);
  }

  bool fUp;
};
}  // namespace

// ------------------------------------------------------------------------------------------------- the tree
struct Node {
  uint8_t kind = FilesPage::Folder;
  std::string name, path, info, id;  // a track: path = its song, id = its own
  std::string song, glyph, err;      // a track: the song's name, its kind's picture
  int parent = -1, depth = 0, tracks = 0;
  bool open = false, loaded = false, loading = false, failed = false, more = false, group = false;
  SkColor color = 0;
  uint64_t size = 0;
  int64_t at = 0;                    // when it was changed
  std::string what, where;           // the List's Kind; a search result: the folder it lies in
  std::vector<int> kids;
  bool folds() const { return kind == FilesPage::Folder || kind == FilesPage::Song || group; }
};

class FileTree : public View {
 public:
  FileTree(Scanner& s, const FilesHost& h) : fScan(s), fHost(h) { height(kRow); fHeard.sounding = h.sounding; }
  ~FileTree() override { fAlive->store(false); }
  std::function<void()> onChange;                 // the selection or the rows changed
  std::function<void()> onRows;                   // other rows: the other views read them again
  std::function<void(SkRect)> onReveal;           // bring this part of it into view
  std::function<void(const std::string&)> onShow; // a folder is asked to be the place
  std::function<void(const std::string&)> onPin;

  void showFolder(const std::string& dir) {
    reset();
    fRoot = dir;
    fTopLoading = true;
    const int gen = fGen;
    fScan.list(dir, fAlive, [this, gen](Listing L) { if (gen == fGen) { fTopLoading = false; fTopFailed = !L.ok; fTopMore = L.more; setKids(-1, L); } });
    flatten();
  }
  void showSongs(const std::vector<std::string>& paths) {
    reset();
    fSongs = paths;
    std::error_code ec;
    for (auto& p : paths) {
      if (!fs::is_regular_file(u8(p), ec)) continue;
      Entry e;
      e.kind = Entry::Song;
      e.path = p;
      e.name = str(u8(p).filename());
      e.size = (uint64_t)fs::file_size(u8(p), ec);
      e.where = lastOf(parentOf(p));
      fTop.push_back(make(e, -1, 0));
    }
    flatten();
  }
  const std::vector<std::string>& songs() const { return fSongs; }
  const std::string& root() const { return fRoot; }

  void setQuery(const std::string& q) {
    if (q == fQuery) return;
    fQuery = q;
    fFound.clear();
    fScan.endSearch();
    fSearching = false;
    fSel = -1;
    if (!q.empty() && !fRoot.empty()) {
      fSearching = true;
      const int gen = fGen, no = ++fQueryNo;
      fScan.search(fRoot, q, fAlive, [this, gen, no](std::vector<Entry> got, bool last) {
        if (gen != fGen || no != fQueryNo) return;
        for (auto& e : got) fFound.push_back(make(e, -1, 0));
        if (last) fSearching = false;
        flatten();
      });
    }
    flatten();
  }

  // what is open is read again (new files, files that went)
  void again() {
    if (fRoot.empty()) return;
    const int gen = fGen;
    fScan.list(fRoot, fAlive, [this, gen](Listing L) { if (gen == fGen) { fTopFailed = !L.ok; fTopMore = L.more; setKids(-1, L); } });
    for (int i = 0; i < (int)fNodes.size(); ++i)
      if (fNodes[i].kind == FilesPage::Folder && fNodes[i].open && fNodes[i].loaded) read(i);
  }

  // ---- the rows
  struct RowRef { int node; int note; };  // note 0 = the node itself, else a line of text under it
  const std::vector<RowRef>& rows() const { return fRows; }
  const Node* node(int i) const { return i >= 0 && i < (int)fNodes.size() ? &fNodes[i] : nullptr; }
  int selNode() const { return fSel; }
  int rowOfNode(int n) const {
    for (int r = 0; r < (int)fRows.size(); ++r) if (fRows[r].node == n && !fRows[r].note) return r;
    return -1;
  }
  std::string noteText(const RowRef& r) const {
    const Node* n = node(r.node);
    switch (r.note) {
      case 1: return "Reading\xE2\x80\xA6";
      case 2: return n && n->kind == FilesPage::Song ? "This song has no tracks" : "No folders, sounds or songs in here";
      case 3: return n && n->kind == FilesPage::Song ? "This song " + n->err : "This folder cannot be read";
      case 4: return "\xE2\x80\xA6 and more. Search to find the rest";
      case 5: return fSearching ? "Searching\xE2\x80\xA6" : "Nothing with that name in here";
      case 6: return "No songs yet. A song you save is listed here";
    }
    return "";
  }
  float indent(const RowRef& r) const {
    const Node* n = node(r.node);
    return kPad + ((n ? n->depth : -1) + (r.note ? 1 : 0)) * kStep;
  }
  SkRect rowBox(int r) const { return SkRect::MakeXYWH(0, r * kRow, bounds().width(), kRow); }
  SkRect foldBox(int r) const { return SkRect::MakeXYWH(indent(fRows[(size_t)r]) - 2, r * kRow, kFold + 2, kRow); }

  // the sound that is heard shows a turning cassette in place of its picture
  void hear(const std::string& path) {
    if (!fHost.hear) return;
    if (fHeard.begin(path, [&] { fHost.hear(path); })) animate();
    invalidate();
  }
  const ui::HeardSound& heard() const { return fHeard; }
  bool tick(double now) override {
    const auto did = fHeard.tick(now);
    if (did == ui::HeardSound::Draw) invalidate(fSignBox);
    if (did == ui::HeardSound::End) invalidate();
    return did != ui::HeardSound::End;
  }
  void stilled() override { fHeard.stop(); }

  void select(int row, bool hear = false) {
    const int n = row >= 0 && row < (int)fRows.size() && !fRows[(size_t)row].note ? fRows[(size_t)row].node : -1;
    selectNode(n, hear);
    if (n >= 0 && onReveal) onReveal(rowBox(row));
  }
  void selectNode(int n, bool hear) {
    if (n != fSel) {
      fSel = n;
      invalidate();
      if (onChange) onChange();
    }
    if (n < 0) return;
    if (fNodes[(size_t)n].kind == FilesPage::Audio) { if (hear && fHost.listen && fHost.listen()) this->hear(std::string(fNodes[(size_t)n].path)); }
    else if (fHost.hush) fHost.hush();
  }

  void toggle(int row) {
    if (row < 0 || row >= (int)fRows.size() || fRows[(size_t)row].note) return;
    const int i = fRows[(size_t)row].node;
    if (!fNodes[(size_t)i].folds()) return;
    fNodes[(size_t)i].open = !fNodes[(size_t)i].open;
    if (fNodes[(size_t)i].open && !fNodes[(size_t)i].loaded && !fNodes[(size_t)i].loading) read(i);
    flatten();
  }

  // ---- what the other views need: they show the same nodes
  std::vector<int> top() const {  // what the place holds, or what the search found
    if (fQuery.empty()) return inOrder(fTop);
    if (!fRoot.empty()) return inOrder(fFound);
    std::vector<int> v;
    const std::string q = lower(fQuery);
    for (int i : fTop) if (lower(fNodes[(size_t)i].name).find(q) != std::string::npos) v.push_back(i);
    return inOrder(v);
  }
  std::vector<int> kids(int i) const { return inOrder(fNodes[(size_t)i].kids); }
  std::string emptyNote() const { return noteText({-1, emptyNo()}); }
  void load(int i) { if (i >= 0 && i < (int)fNodes.size() && !fNodes[(size_t)i].loaded && !fNodes[(size_t)i].loading) read(i); }
  int find(const std::string& path, const std::string& id) const {
    for (int i = 0; i < (int)fNodes.size(); ++i) if (fNodes[(size_t)i].path == path && fNodes[(size_t)i].id == id) return i;
    return -1;
  }
  void setSort(int col, bool back) { if (col != fSortBy || back != fBack) { fSortBy = col; fBack = back; flatten(); } }  // 0 name, 1 kind, 2 size, 3 changed
  std::string cell(const Node& n, int col) const {
    if (col == 1) return n.loading ? "reading\xE2\x80\xA6" : n.what;
    if (col == 2) return n.kind == FilesPage::Audio || n.kind == FilesPage::Song ? sizeText(n.size) : "";
    if (col == 3) return n.kind == FilesPage::Track ? "" : dateText(n.at);
    return n.where;
  }
  dev::TableColumns cols;
  void wantPic(const std::string& path) { fWant.push_back(path); wakeAt(now()); }
  sk_sp<SkImage> pic(const std::string& song) {  // null = not here yet, or it has none
    auto it = fPics.find(song);
    if (it == fPics.end()) { wantPic(song); return nullptr; }
    return it->second;
  }
  sk_sp<SkImage> largePic(const std::string& song) {  // the one that is shown large; until it is here the small one
    if (fLargeOf != song) {
      fLargeOf = song;
      fLarge = nullptr;
      fScan.picture(song, 1000, fAlive, [this, song](sk_sp<SkImage> im) { if (song == fLargeOf) { fLarge = std::move(im); if (onPics) onPics(); } });
    }
    return fLarge ? fLarge : pic(song);
  }
  std::function<void()> onPics;
  void useNode(int i, SkPoint at) {  // a double-click in a view that does not fold
    if (i < 0 || i >= (int)fNodes.size()) return;
    const Node n = fNodes[(size_t)i];
    if (n.kind == FilesPage::Folder) { if (onShow) onShow(n.path); }
    else if (n.kind == FilesPage::Song) menuOf(i, at, false);
    else useThing(n);
  }

  // a double-click or Enter: a folder or a song folds, a sound or a track goes into the song
  void use(int row) {
    if (row < 0 || row >= (int)fRows.size() || fRows[(size_t)row].note) return;
    const Node n = fNodes[(size_t)fRows[(size_t)row].node];
    if (n.kind == FilesPage::Folder || n.kind == FilesPage::Song) toggle(row);
    else useThing(n);
  }
  void useThing(const Node& n) {
    if (n.kind == FilesPage::Audio) { if (fHost.addAudio) fHost.addAudio(n.path); }
    else if (n.kind == FilesPage::Track && fHost.addTracks) fHost.addTracks(n.path, {n.id});
  }

  bool keyDown(const KeyEvent& e) {
    const int r = rowOfNode(fSel), last = (int)fRows.size() - 1;
    auto go = [&](int to, int step) {  // the next row that is a thing, not a line of text
      while (to >= 0 && to <= last && fRows[(size_t)to].note) to += step;
      if (to >= 0 && to <= last) select(to, true);
    };
    switch (e.key) {
      case Key::Down: go(r + 1, 1); return true;
      case Key::Up: go(r < 0 ? 0 : r - 1, -1); return true;
      case Key::Right:
        if (r < 0) return true;
        if (fNodes[(size_t)fSel].folds() && !fNodes[(size_t)fSel].open) toggle(r);
        else if (fNodes[(size_t)fSel].folds()) go(r + 1, 1);
        return true;
      case Key::Left:
        if (r < 0) return true;
        if (fNodes[(size_t)fSel].folds() && fNodes[(size_t)fSel].open) toggle(r);
        else if (const int p = rowOfNode(fNodes[(size_t)fSel].parent); p >= 0) select(p);
        return true;
      case Key::Enter: if (r >= 0) use(r); return true;
      case Key::Escape: if (fHost.hush) fHost.hush(); return false;
      default: return false;
    }
  }

  Drag dragOf(const Node& n) const {
    Drag d;
    d.name = n.name;
    d.path = n.path;
    if (n.kind == FilesPage::Audio) { d.kind = Drag::Audio; d.color = kSoundCol; return d; }
    d.kind = Drag::Tracks;
    if (n.kind == FilesPage::Track) { d.tracks = {n.id}; d.from = n.song; d.count = std::max(1, n.tracks); d.color = n.color; }
    else { d.from = n.name; d.count = n.loaded ? n.tracks : 0; d.color = kSongCol; }
    return d;
  }

  void menu(int row, SkPoint at) {
    if (row >= 0 && !fRows[(size_t)row].note) menuOf(fRows[(size_t)row].node, at, true);
  }
  void menuOf(int i, SkPoint at, bool tree) {  // tree: it can be folded there
    if (!window() || i < 0 || i >= (int)fNodes.size()) return;
    const Node n = fNodes[(size_t)i];
    auto fold = [this, i] { toggle(rowOfNode(i)); };
    const std::string dir = n.kind == FilesPage::Folder ? n.path : parentOf(n.path);
    std::vector<ui::MenuItem> m;
    if (n.kind == FilesPage::Folder) {
      if (tree) m.push_back({n.open ? "Fold it shut" : "Fold it open", fold});
      m.push_back({"Show only this folder", [this, dir] { if (onShow) onShow(dir); }});
      m.push_back({"-"});
      m.push_back({"Pin it to the places", [this, dir] { if (onPin) onPin(dir); }});
      if (fHost.toSamples) m.push_back({"Add it to my samples", [this, dir] { fHost.toSamples(dir); }});
      m.back().tip = "The sample library listens to every sound in it, so Find similar and Fits this song know them";
      m.push_back({"-"});
      m.push_back({"Look again", [this] { again(); }});
    } else if (n.kind == FilesPage::Audio) {
      m.push_back({"Listen", [this, p = n.path] { hear(p); }});
      m.push_back({"Add it to the selected track", [this, p = n.path] { if (fHost.addAudio) fHost.addAudio(p); }});
      m.back().tip = "At the playhead. Or drag it onto any track";
      m.push_back({"-"});
      m.push_back({"Show its folder", [this, dir] { if (onShow) onShow(dir); }});
    } else if (n.kind == FilesPage::Song) {
      if (tree) m.push_back({n.open ? "Fold it shut" : "Fold it open: its tracks", fold});
      m.push_back({"Add all its tracks to this song", [this, p = n.path] { if (fHost.addTracks) fHost.addTracks(p, {}); }});
      m.push_back({"-"});
      m.push_back({"Open this song", [this, p = n.path] { if (fHost.openSong) fHost.openSong(p); }});
      m.push_back({"Show its folder", [this, dir] { if (onShow) onShow(dir); }});
    } else {
      m.push_back({n.group ? "Add this group with its tracks" : "Add this track to this song", [this, p = n.path, id = n.id] { if (fHost.addTracks) fHost.addTracks(p, {id}); }});
      m.back().tip = "Under the selected track, with its devices, clips and automation. Or drag it between your tracks";
    }
    openMenu(*window(), std::move(m), at);
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect clip = SkRect::MakeEmpty();
    c->getLocalClipBounds(&clip);
    const float W = bounds().width();
    const auto slot = cols.slots(W);
    const int r0 = std::max(0, (int)std::floor(clip.top() / kRow)), r1 = std::min((int)fRows.size() - 1, (int)std::floor(clip.bottom() / kRow));
    for (int r = r0; r <= r1; ++r) {
      const RowRef& ref = fRows[(size_t)r];
      const SkRect b = SkRect::MakeXYWH(0, r * kRow, W, kRow - 1);
      const float cy = b.centerY(), x0 = indent(ref);
      const Node* n = node(ref.node);
      const int depth = (n ? n->depth : -1) + (ref.note ? 1 : 0);
      const bool inSong = n && (n->kind == FilesPage::Track || (ref.note && n->kind == FilesPage::Song));
      if (inSong) c->drawRect(SkRect::MakeLTRB(kPad + (depth - (n->kind == FilesPage::Track ? n->depth - songDepth(*n) - 1 : 0)) * kStep - 4, b.top(), W - 4, b.bottom() + 1), fillP(x.th.flat ? withAlpha(x.th.ink, 0.025f) : withAlpha(kSongCol, 0.05f)));
      for (int d = 0; d < depth; ++d) c->drawRect(SkRect::MakeXYWH(kPad + d * kStep + 6.5f, b.top(), 1, kRow), fillP(withAlpha(x.th.ink, 0.07f)));
      if (ref.note) {
        words(c, x, noteText(ref), x0 + kFold + 2, cy, W - x0 - kFold - 10, x.th.fs1, ref.note == 3 ? x.th.warn : x.th.mut);
        continue;
      }
      const bool sel = ref.node == fSel, hot = r == fHot;
      dev::drawBrowseRow(c, x.th, SkRect::MakeLTRB(2, b.top(), W - 4, b.bottom()), sel, hot);
      if (n->folds()) {  // the arrow: to the right when shut, down when open
        SkPathBuilder a;
        const float ax = x0 + 7, k = 3.6f;
        if (n->open) { a.moveTo(ax - k, cy - 2); a.lineTo(ax + k, cy - 2); a.lineTo(ax, cy + k - 0.4f); }
        else { a.moveTo(ax - 2, cy - k); a.lineTo(ax + k - 0.4f, cy); a.lineTo(ax - 2, cy + k); }
        a.close();
        c->drawPath(a.detach(), fillP(withAlpha(x.th.ink, hot || sel ? 0.9f : 0.55f)));
      }
      float tx = x0 + kFold + 2;
      if (n->kind == FilesPage::Folder) {
        drawGlyph(c, glyphNamed("folder"), {tx + 8, cy}, mix(kFolderCol, x.th.ink, 0.75f), 15);
        tx += 23;
      } else if (n->kind == FilesPage::Audio) {
        if (fHeard.on(n->path)) {
          fSignBox = SkRect::MakeXYWH(tx - 1, cy - 7, ui::signWidth(ui::Sign::Cassette, 14), 14);
          ui::drawSign(c, ui::Sign::Cassette, {fSignBox.left(), fSignBox.top()}, 14, x.th.ink, fHeard.turned());
        } else {
          drawGlyph(c, glyphNamed("wave"), {tx + 8, cy}, mix(kSoundCol, x.th.ink, 0.8f), 15);
        }
        tx += 23;
      } else if (n->kind == FilesPage::Song) {  // its own picture, small; without one the mark of a song
        const SkRect pic = SkRect::MakeXYWH(tx, cy - 9, 32, 18);
        const float rad = markCorner(3);
        auto it = fPics.find(n->path);
        if (it == fPics.end()) { fWant.push_back(n->path); wakeAt(now()); }
        if (it != fPics.end() && it->second) {
          c->save();
          c->clipRRect(SkRRect::MakeRectXY(pic, rad, rad), true);
          c->drawImageRect(it->second, pic, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
          c->restore();
        } else {
          c->drawRRect(SkRRect::MakeRectXY(pic, rad, rad), fillP(withAlpha(kSongCol, 0.22f)));
          drawGlyph(c, glyphNamed("note"), pic.center(), mix(kSongCol, x.th.ink, 0.7f), 13);
        }
        SkPaint edge = fillP(withAlpha(x.th.ink, 0.16f));
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setStrokeWidth(1);
        c->drawRRect(SkRRect::MakeRectXY(pic.makeInset(0.5f, 0.5f), rad, rad), edge);
        tx += 39;
      } else {  // a track: a chip in its colour with its kind's picture
        const SkRect chip = SkRect::MakeXYWH(tx, cy - 8, 22, 16);
        c->drawRRect(SkRRect::MakeRectXY(chip, markCorner(4), markCorner(4)), fillP(n->color));
        const float lum = 0.299f * SkColorGetR(n->color) + 0.587f * SkColorGetG(n->color) + 0.114f * SkColorGetB(n->color);
        drawGlyph(c, glyphNamed(n->glyph), chip.center(), lum > 140 ? 0xe614151a : 0xf2ffffff, 12);
        tx += 29;
      }
      for (const auto& k : slot) {
        if (!k.col) words(c, x, n->name, tx, cy, k.w - tx, x.th.fs2, x.th.ink, sel || n->kind == FilesPage::Song ? 600 : 400);
        else words(c, x, cell(*n, k.col), k.x, cy, k.w, x.th.fs1, x.th.mut, 400, cols.all[(size_t)k.col].right ? 2 : 0);
      }
    }
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (const int phase = fGrab.step(e)) { if (fHeldOn && fHost.drag) fHost.drag(fHeld, phase, {e.x, e.y}); return true; }
    int r = p.y() < 0 || p.x() < 0 || p.x() > bounds().width() ? -1 : (int)(p.y() / kRow);
    if (r >= (int)fRows.size() || (r >= 0 && fRows[(size_t)r].note)) r = -1;
    if (e.kind == PointerEvent::Move) {
      if (r != fHot) {
        fHot = r;
        const Node* n = r >= 0 ? node(fRows[(size_t)r].node) : nullptr;
        tip = !n ? "" : n->kind == FilesPage::Track ? n->name + " \xC2\xB7 a track of " + n->song : n->path;
        cursor = n ? Cursor::Point : Cursor::None;
        invalidate();
      }
      return false;
    }
    if (e.kind != PointerEvent::Down || r < 0) return false;
    if (e.button == 1) {
      select(r);
      const SkRect w = winRect();
      menu(r, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
      return true;
    }
    if (e.button != 0) return false;
    const Node& n = fNodes[(size_t)fRows[(size_t)r].node];
    if (n.folds() && foldBox(r).contains(p.x(), p.y())) { select(r); toggle(r); return true; }
    fHeldOn = n.kind != FilesPage::Folder;
    if (fHeldOn) fHeld = dragOf(n);
    if (e.clicks == 1) fGrab.down(e);
    select(r, e.clicks == 1);
    if (e.clicks >= 2) use(r);
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }

  void wake(double) override {
    // the pictures of the songs in sight, a few at a time
    std::vector<std::string> want;
    want.swap(fWant);
    if (fPics.size() > 400) fPics.clear();
    int n = 0;
    for (auto& p : want) {
      if (fPics.count(p) || ++n > 24) continue;
      fPics[p] = nullptr;
      fScan.picture(p, 256, fAlive, [this, p](sk_sp<SkImage> im) { if (im) { fPics[p] = std::move(im); invalidate(); if (onPics) onPics(); } });
    }
  }

  std::string helpAt(SkPoint p, SkRect* area) const override {
    const int r = p.y() < 0 ? -1 : (int)(p.y() / kRow);
    if (r < 0 || r >= (int)fRows.size() || fRows[(size_t)r].note) return "";
    if (area) *area = rowBox(r);
    const Node& n = fNodes[(size_t)fRows[(size_t)r].node];
    if (n.kind == FilesPage::Folder) return "Click the arrow or double-click to fold the folder open. Right-click: pin it, add it to your samples";
    if (n.kind == FilesPage::Audio) return "Click to hear it. Drag it onto a track, or double-click to add it to the selected track at the playhead";
    if (n.kind == FilesPage::Song) return "Fold the song open to see its tracks. Drag the song itself to bring all its tracks in";
    return "Drag the track between your tracks: it comes with its devices, clips and automation. Double-click adds it under the selected track";
  }
  std::string describe() const override { return "file tree"; }

 private:
  void reset() {
    ++fGen;
    fScan.endSearch();
    fNodes.clear();
    fTop.clear();
    fFound.clear();
    fSongs.clear();
    fRoot.clear();
    fQuery.clear();
    fSel = fHot = -1;
    fTopLoading = fTopFailed = fTopMore = fSearching = false;
  }
  int songDepth(const Node& t) const {  // the depth of the song a track belongs to
    int i = t.parent;
    while (i >= 0 && fNodes[(size_t)i].kind != FilesPage::Song) i = fNodes[(size_t)i].parent;
    return i >= 0 ? fNodes[(size_t)i].depth : 0;
  }
  int make(const Entry& e, int parent, int depth) {
    Node n;
    n.kind = e.kind == Entry::Folder ? FilesPage::Folder : e.kind == Entry::Audio ? FilesPage::Audio : FilesPage::Song;
    n.path = e.path;
    n.parent = parent;
    n.depth = depth;
    describe(n, e);
    fNodes.push_back(std::move(n));
    return (int)fNodes.size() - 1;
  }
  void describe(Node& n, const Entry& e) {
    n.name = e.kind == Entry::Folder ? e.name : stemOf(e.name);
    n.size = e.size;
    n.at = e.at;
    n.where = e.where;
    if (!n.loaded || n.kind != FilesPage::Song) n.what = e.kind == Entry::Folder ? "Folder" : e.kind == Entry::Song ? "Song" : kindOf(e.name);
    if (n.loaded && n.kind == FilesPage::Song) return;  // it says its tempo and tracks
    n.info = e.kind == Entry::Audio ? kindOf(e.name) + " \xC2\xB7 " + sizeText(e.size) : e.kind == Entry::Song ? sizeText(e.size) : "";
    if (!e.where.empty()) n.info = e.where + (n.info.empty() ? "" : " \xC2\xB7 " + n.info);
  }
  void read(int i) {
    fNodes[(size_t)i].loading = true;
    const int gen = fGen;
    const std::string path = fNodes[(size_t)i].path;
    if (fNodes[(size_t)i].kind == FilesPage::Song) fScan.peek(path, fAlive, [this, gen, i](SongPeek P) { if (gen == fGen) setTracks(i, P); });
    else fScan.list(path, fAlive, [this, gen, i](Listing L) { if (gen == fGen) { fNodes[(size_t)i].failed = !L.ok; fNodes[(size_t)i].more = L.more; setKids(i, L); } });
  }
  // a folder's content as it is now; what was there before keeps its place and what was open in it
  void setKids(int parent, const Listing& L) {
    const std::vector<int> old = parent < 0 ? fTop : fNodes[(size_t)parent].kids;
    const int depth = parent < 0 ? 0 : fNodes[(size_t)parent].depth + 1;
    std::vector<int> fresh;
    for (const Entry& e : L.items) {
      const uint8_t kind = e.kind == Entry::Folder ? FilesPage::Folder : e.kind == Entry::Audio ? FilesPage::Audio : FilesPage::Song;
      int at = -1;
      for (int o : old) if (fNodes[(size_t)o].path == e.path && fNodes[(size_t)o].kind == kind) { at = o; break; }
      if (at < 0) at = make(e, parent, depth);
      else describe(fNodes[(size_t)at], e);
      fresh.push_back(at);
    }
    if (parent < 0) fTop = std::move(fresh);
    else {
      fNodes[(size_t)parent].kids = std::move(fresh);
      fNodes[(size_t)parent].loaded = true;
      fNodes[(size_t)parent].loading = false;
    }
    bool still = false;  // what was selected may be gone
    for (const RowRef& r : fRows) still = still || r.node == fSel;
    flatten();
    if (fSel >= 0 && rowOfNode(fSel) < 0 && still) { fSel = -1; if (onChange) onChange(); }
  }
  // a song folded open: its tracks, the members of a group under it
  void setTracks(int s, const SongPeek& P) {
    fNodes[(size_t)s].loading = false;
    fNodes[(size_t)s].loaded = true;
    fNodes[(size_t)s].failed = !P.ok;
    fNodes[(size_t)s].err = P.err;
    fNodes[(size_t)s].kids.clear();
    if (!P.ok) { flatten(); return; }
    const int first = (int)fNodes.size();
    const std::string song = fNodes[(size_t)s].name, path = fNodes[(size_t)s].path;
    for (const PeekTrack& k : P.tracks) {
      Node n;
      n.kind = FilesPage::Track;
      n.name = k.name;
      n.id = k.id;
      n.path = path;
      n.song = song;
      n.color = k.color;
      n.group = k.kind == "group";
      n.open = n.loaded = true;
      n.glyph = k.kind == "group" ? "folder" : k.kind == "return" ? "into" : k.inst.empty() ? "wave" : "keys";
      n.info = k.kind == "group" ? "Group" : k.kind == "return" ? "Return" : k.inst.empty() ? "Audio" : fHost.instName ? fHost.instName(k.inst) : k.inst;
      if (k.clips) n.info += " \xC2\xB7 " + many(k.clips, "clip", "clips");
      if (k.fx) n.info += " \xC2\xB7 " + many(k.fx, "effect", "effects");
      n.what = n.info;
      fNodes.push_back(std::move(n));
    }
    for (size_t i = 0; i < P.tracks.size(); ++i) {  // every track under its group, or under the song
      int up = s;
      if (!P.tracks[i].grp.empty())
        for (size_t g = 0; g < P.tracks.size(); ++g) if (g != i && P.tracks[g].id == P.tracks[i].grp && P.tracks[g].kind == "group") up = first + (int)g;
      fNodes[(size_t)first + i].parent = up;
      fNodes[(size_t)up].kids.push_back(first + (int)i);
    }
    std::function<int(int, int)> walk = [&](int i, int depth) {  // depths, and how many tracks a group brings
      fNodes[(size_t)i].depth = depth;
      int n = 1;
      for (int k : std::vector<int>(fNodes[(size_t)i].kids)) n += walk(k, depth + 1);
      fNodes[(size_t)i].tracks = n;
      return n;
    };
    const int depth = fNodes[(size_t)s].depth;
    int all = 0;
    for (int k : std::vector<int>(fNodes[(size_t)s].kids)) all += walk(k, depth + 1);
    fNodes[(size_t)s].tracks = all;
    char bpm[32];
    std::snprintf(bpm, sizeof bpm, std::fabs(P.bpm - std::round(P.bpm)) < 0.05 ? "%.0f BPM" : "%.1f BPM", P.bpm);
    fNodes[(size_t)s].info = (P.bpm > 0 ? std::string(bpm) + " \xC2\xB7 " : std::string()) + many(all, "track", "tracks");
    fNodes[(size_t)s].what = fNodes[(size_t)s].info;
    flatten();
  }

  void flatten() {
    fRows.clear();
    std::function<void(int)> put = [&](int i) {
      fRows.push_back({i, 0});
      const Node& n = fNodes[(size_t)i];
      if (!n.open) return;
      for (int k : inOrder(n.kids)) put(k);
      if (n.kind == FilesPage::Track) return;  // a group without tracks says nothing
      if (n.loading && n.kids.empty()) fRows.push_back({i, 1});
      else if (n.failed) fRows.push_back({i, 3});
      else if (n.loaded && n.kids.empty()) fRows.push_back({i, 2});
      else if (n.more) fRows.push_back({i, 4});
    };
    for (int i : top()) put(i);
    if (fRows.empty()) fRows.push_back({-1, emptyNo()});
    else if (fQuery.empty() && fTopMore) fRows.push_back({-1, 4});
    else if (!fQuery.empty() && fSearching) fRows.push_back({-1, 5});
    fHot = -1;
    height(std::max(kRow, fRows.size() * kRow));
    invalidate();
    relayout();
    if (onRows) onRows();
    if (onChange) onChange();
  }
  int emptyNo() const { return !fQuery.empty() ? 5 : fTopLoading ? 1 : fTopFailed ? 3 : fRoot.empty() ? 6 : 2; }
  // in the order the user picked; folders stay before the rest, a song's tracks as they are in the song
  std::vector<int> inOrder(std::vector<int> v) const {
    if (v.empty() || fNodes[(size_t)v[0]].kind == FilesPage::Track || (!fSortBy && !fBack)) return v;
    std::stable_sort(v.begin(), v.end(), [this](int a, int b) {
      const Node &x = fNodes[(size_t)a], &y = fNodes[(size_t)b];
      if ((x.kind == FilesPage::Folder) != (y.kind == FilesPage::Folder)) return x.kind == FilesPage::Folder;
      int d = 0;  // the largest and the newest first
      if (fSortBy == 1) d = x.what.compare(y.what);
      else if (fSortBy == 2) d = x.size == y.size ? 0 : x.size > y.size ? -1 : 1;
      else if (fSortBy == 3) d = x.at == y.at ? 0 : x.at > y.at ? -1 : 1;
      if (!d) d = nameLess(x.name, y.name) ? -1 : nameLess(y.name, x.name) ? 1 : 0;
      return fBack ? d > 0 : d < 0;
    });
    return v;
  }

  int fSortBy = 0;
  bool fBack = false;
  std::string fLargeOf;
  sk_sp<SkImage> fLarge;
  Scanner& fScan;
  const FilesHost& fHost;
  Scanner::Alive fAlive = std::make_shared<std::atomic<bool>>(true);
  std::vector<Node> fNodes;
  std::vector<int> fTop, fFound;
  std::vector<RowRef> fRows;
  std::vector<std::string> fSongs;
  std::string fRoot, fQuery;
  int fGen = 0, fQueryNo = 0, fSel = -1, fHot = -1;
  HeardSound fHeard;
  SkRect fSignBox = SkRect::MakeEmpty();  // where its cassette stands
  bool fTopLoading = false, fTopFailed = false, fTopMore = false, fSearching = false;
  dev::Grab fGrab;
  Drag fHeld;
  bool fHeldOn = false;
  std::map<std::string, sk_sp<SkImage>> fPics;  // the songs' pictures; null = asked for, or it has none
  mutable std::vector<std::string> fWant;
};

// ------------------------------------------------------------------------------------------------- the places
class PlaceList : public View {
 public:
  PlaceList() { height(kRow); }
  std::function<void(const std::string& id)> onPick;
  std::function<void(const Place&, SkPoint at)> onMenu;
  std::function<void()> onAdd;
  void set(const std::vector<Place>& p, const std::string& on) {
    fP = p;
    fOn = on;
    fLines.clear();
    static const char* kHeads[] = {"Songs", "This computer", "Pinned", "Sample folders"};
    float y = 0;
    for (int g = 0; g < 4; ++g) {
      bool any = g == 2;  // Pinned always shows: its last row adds a folder
      for (auto& q : fP) any = any || q.group == g;
      if (!any) continue;
      fLines.push_back({-1, kHeads[g], y + (y > 0 ? 6 : 0), 20});
      y = fLines.back().y + 20;
      for (int i = 0; i < (int)fP.size(); ++i)
        if (fP[(size_t)i].group == g) { fLines.push_back({i, fP[(size_t)i].name, y, kRow}); y += kRow; }
      if (g == 2) { fLines.push_back({-2, "Add a folder\xE2\x80\xA6", y, kRow}); y += kRow; }
    }
    fHot = -1;
    height(std::max(kRow, y + 4));
    invalidate();
    relayout();
  }
  void setOn(const std::string& on) { if (on != fOn) { fOn = on; invalidate(); } }
  SkRect lineBox(int i) const { return SkRect::MakeXYWH(0, fLines[(size_t)i].y, bounds().width(), fLines[(size_t)i].h); }
  SkRect placeBox(const std::string& id) const {  // empty = it is not there
    for (int i = 0; i < (int)fLines.size(); ++i) if (const int p = fLines[(size_t)i].place; p >= 0 && fP[(size_t)p].id == id) return lineBox(i);
    return SkRect::MakeEmpty();
  }
  int lineOf(const std::string& name) const {
    for (int i = 0; i < (int)fLines.size(); ++i) if (fLines[(size_t)i].text == name) return i;
    return -1;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float W = bounds().width();
    for (int i = 0; i < (int)fLines.size(); ++i) {
      const Line& l = fLines[(size_t)i];
      const SkRect b = SkRect::MakeXYWH(0, l.y, W - 6, l.h - 1);
      if (l.place == -1) { words(c, x, l.text, 8, b.centerY() + 1, W - 16, x.th.fs1, x.th.mut, 600); continue; }
      const bool on = l.place >= 0 && fP[(size_t)l.place].id == fOn, hot = i == fHot;
      dev::drawBrowsePlace(c, x.th, b, on, hot);
      const Glyph g = glyphNamed(l.place == -2 ? "plus" : fP[(size_t)l.place].glyph);
      const int group = l.place >= 0 ? fP[(size_t)l.place].group : 2;
      const SkColor tint = group == 0 ? kSongCol : group == 3 ? kSoundCol : kFolderCol;
      drawGlyph(c, g, {17, b.centerY()}, l.place == -2 ? x.th.mut : on && x.th.flat ? x.th.onAccent : mix(tint, x.th.ink, on ? 0.9f : 0.65f), 14);
      words(c, x, l.text, 30, b.centerY(), W - 40, x.th.fs2, dev::browsePlaceInk(x.th, on, l.place == -2 ? x.th.lab : x.th.ink), on ? 600 : 400);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    int at = -1;
    for (int i = 0; i < (int)fLines.size(); ++i) if (fLines[(size_t)i].place != -1 && p.y() >= fLines[(size_t)i].y && p.y() < fLines[(size_t)i].y + fLines[(size_t)i].h) at = i;
    if (e.kind == PointerEvent::Move) {
      if (at != fHot) {
        fHot = at;
        cursor = at >= 0 ? Cursor::Point : Cursor::None;
        tip = at < 0 ? "" : fLines[(size_t)at].place == -2 ? "Pin a folder of your own here" : fP[(size_t)fLines[(size_t)at].place].path;
        invalidate();
      }
      return false;
    }
    if (e.kind != PointerEvent::Down || at < 0) return false;
    const int pl = fLines[(size_t)at].place;
    if (e.button == 1) {
      const SkRect w = winRect();
      if (pl >= 0 && onMenu) onMenu(fP[(size_t)pl], {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
      return true;
    }
    if (e.button != 0) return false;
    if (pl == -2) { if (onAdd) onAdd(); }
    else if (onPick) onPick(fP[(size_t)pl].id);
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  std::string describe() const override { return "places"; }

 private:
  struct Line { int place; std::string text; float y, h; };  // place -1 = a heading, -2 = "Add a folder"
  std::vector<Place> fP;
  std::vector<Line> fLines;
  std::string fOn;
  int fHot = -1;
};

// the line between the places and what is in them: dragged for more room, a double-click gives the usual
class SplitGrip : public View {
 public:
  static constexpr float kThick = 9;
  SplitGrip() { outset = 0; shrink(0); }
  std::function<void(float by, bool done)> onMove;  // points from where it was taken
  std::function<void()> onTake, onUsual;
  void set(bool across, bool live) {  // across: it lies between two parts one over the other. live: it can be dragged
    fAcross = across;
    fLive = live;
    if (across) { YGNodeStyleSetWidthAuto(node()); height(kThick); }
    else { YGNodeStyleSetHeightAuto(node()); width(kThick); }
    cursor = !live ? Cursor::None : across ? Cursor::SizeV : Cursor::SizeH;
    tip = live ? "Drag for more room. Double-click: as it was" : "";
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const bool lit = fLive && (hovered() || fOn);
    const float t = lit ? 2 : 1;
    const SkRect b = bounds();
    c->drawRect(fAcross ? SkRect::MakeXYWH(0, 4, b.width(), t) : SkRect::MakeXYWH(4, 0, t, b.height()),
                fillP(lit ? x.th.accent : x.th.flat ? x.th.line : withAlpha(x.th.ink, 0.08f)));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (!fLive || e.button != 0) return false;
    const float at = (fAcross ? e.y : e.x) / winScale();
    if (e.kind == PointerEvent::Down) {
      if (e.clicks >= 2) { if (onUsual) onUsual(); return true; }
      fOn = true;
      fFrom = at;
      if (onTake) onTake();
      return true;
    }
    if (!fOn) return false;
    if (e.kind == PointerEvent::Up) { fOn = false; invalidate(); }
    if (onMove) onMove(at - fFrom, e.kind == PointerEvent::Up);
    return true;
  }
  std::string describe() const override { return "files split"; }

 private:
  bool fAcross = false, fLive = true, fOn = false;
  float fFrom = 0;
};

// the heading of a part that folds: an arrow (down = open) and its name; the arrow alone where the column names stand beside it
class FoldHead : public View {
 public:
  static constexpr float kH = 22, kArrow = 18;
  explicit FoldHead(std::function<void()> click) : fClick(std::move(click)) { height(kH); shrink(0); cursor = Cursor::Point; }
  void set(const std::string& name, bool open, bool alone) {
    fName = name;
    fOpen = open;
    fAlone = alone;
    YGNodeStyleSetPositionType(node(), alone ? YGPositionTypeAbsolute : YGPositionTypeRelative);  // alone it lies on the column names
    if (alone) width(kArrow); else YGNodeStyleSetWidthAuto(node());
    tip = open ? "Fold it shut" : "Fold it open";
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float cy = kH / 2 - 1, ax = 9, k = 3.6f;
    SkPathBuilder a;
    if (fOpen) { a.moveTo(ax - k, cy - 2); a.lineTo(ax + k, cy - 2); a.lineTo(ax, cy + k - 0.4f); }
    else { a.moveTo(ax - 2, cy - k); a.lineTo(ax + k - 0.4f, cy); a.lineTo(ax - 2, cy + k); }
    a.close();
    c->drawPath(a.detach(), fillP(withAlpha(x.th.ink, hovered() ? 0.95f : 0.6f)));
    if (!fAlone) words(c, x, fName, kArrow + 5, cy, bounds().width() - kArrow - 12, x.th.fs1, hovered() ? x.th.ink : x.th.lab, 600);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    if (fClick) fClick();
    return true;
  }
  std::string describe() const override { return "fold " + fName; }

 private:
  std::function<void()> fClick;
  std::string fName;
  bool fOpen = true, fAlone = false;
};

// where the tree is: the folders down to it, each one a way back
class Crumbs : public View {
 public:
  Crumbs() { height(26); grow(1).shrink(1); minWidth(60); }
  std::function<void(const std::string& dir)> onPick;
  void set(const std::string& dir, const std::string& title) {
    fParts.clear();
    if (dir.empty()) fParts.push_back({title, ""});
    else {
      fs::path cum;
      for (const fs::path& part : u8(dir)) {
        cum /= part;
        const std::string t = str(part);
        if (t.empty()) continue;
        if (t == "/" || t == "\\") {  // the drive's own top, or the computer's
          if (!fParts.empty()) fParts.back().dir = str(cum);
          else fParts.push_back({"Computer", str(cum)});
          continue;
        }
        fParts.push_back({t, str(cum)});
      }
    }
    fHot = -1;
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    // the last folders that fit, the nearest ones first to stay
    const float W = bounds().width(), cy = bounds().centerY();
    fBoxes.assign(fParts.size(), SkRect::MakeEmpty());
    std::vector<float> w(fParts.size());
    TextStyle st;
    st.size = x.th.fs2;
    st.maxLines = 1;
    for (size_t i = 0; i < fParts.size(); ++i) w[i] = std::clamp(x.text.layout(fParts[i].name, st, 400)->getLongestLine() + 2, 12.f, 180.f);  // a one-letter folder still shows its name
    size_t from = fParts.size();
    float need = 0;
    while (from > 0 && need + w[from - 1] + 18 <= W - (from > 1 ? 20 : 0)) { need += w[from - 1] + 18; --from; }
    if (from == fParts.size() && from > 0) --from;
    float px = 4;
    if (from > 0) { words(c, x, "\xE2\x80\xA6", px, cy, 16, x.th.fs2, x.th.mut); px += 18; }
    for (size_t i = from; i < fParts.size(); ++i) {
      const bool last = i + 1 == fParts.size(), hot = (int)i == fHot && !fParts[i].dir.empty() && !last;
      const float room = std::min(w[i], W - px - 4);
      fBoxes[i] = SkRect::MakeXYWH(px - 4, 3, room + 8, bounds().height() - 6);
      if (hot) c->drawRRect(SkRRect::MakeRectXY(fBoxes[i], ctlCorner(4), ctlCorner(4)), fillP(withAlpha(x.th.ink, 0.08f)));
      words(c, x, fParts[i].name, px, cy, room, x.th.fs2, last ? x.th.ink : x.th.lab, last ? 600 : 400);
      px += room + 6;
      if (!last) {
        SkPathBuilder a;
        a.moveTo(px, cy - 3.5f);
        a.lineTo(px + 3.5f, cy);
        a.lineTo(px, cy + 3.5f);
        SkPaint p = fillP(withAlpha(x.th.ink, 0.4f));
        p.setStyle(SkPaint::kStroke_Style);
        p.setStrokeWidth(1.2f);
        c->drawPath(a.detach(), p);
        px += 12;
      }
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    int at = -1;
    for (size_t i = 0; i < fBoxes.size(); ++i) if (fBoxes[i].contains(p.x(), p.y())) at = (int)i;
    if (e.kind == PointerEvent::Move) {
      if (at != fHot) { fHot = at; cursor = at >= 0 && at + 1 < (int)fParts.size() ? Cursor::Point : Cursor::None; invalidate(); }
      return false;
    }
    if (e.kind != PointerEvent::Down || e.button != 0 || at < 0 || fParts[(size_t)at].dir.empty()) return false;
    if (onPick) onPick(fParts[(size_t)at].dir);
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  std::string describe() const override {
    std::string s = "path";
    for (auto& p : fParts) s += " / " + p.name;
    return s;
  }

 private:
  struct Part { std::string name, dir; };
  std::vector<Part> fParts;
  std::vector<SkRect> fBoxes;
  int fHot = -1;
};

// ------------------------------------------------------------------------------------------------- the page
FilesPage::FilesPage(Scanner& scan, FilesHost host) : fScan(scan), fHost(std::move(host)) {
  gap(6).alignItems(3);
  clips = true;
  View* bar = fBar = add<View>();
  bar->row().alignItems(1).gap(6).height(26);
  fUp = bar->add<GlyphButton>(FaceButton::Key, "up", "", [this] {
    const std::string up = fTree->root().empty() ? std::string() : parentOf(fTree->root());
    if (!up.empty()) { openList(); showPlace(up); }
  }, "Up");
  fUp->tip = "The folder this one lies in";
  fCrumbs = bar->add<Crumbs>();
  fCrumbs->onPick = [this](const std::string& dir) { openList(); showPlace(dir); };
  fSearch = bar->add<TextField>("", "Search in this place", 220);
  YGNodeStyleSetFlexShrink(fSearch->node(), 1);
  YGNodeStyleSetMinWidth(fSearch->node(), 110);
  fSearch->tip = "Folders, sounds and songs in this place and in every folder inside it, by name";
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fSearch->onEnter = [this](const std::string&) { if (fTree->selNode() < 0) fTree->select(0, true); fTree->use(fTree->rowOfNode(fTree->selNode())); };
  fListen = bar->add<GlyphButton>(FaceButton::Tick, "speaker", "Listen on click", [this] {
    if (fHost.setListen) fHost.setListen(!(fHost.listen && fHost.listen()));
    if (fHost.hush && !(fHost.listen && fHost.listen())) fHost.hush();
    lightListen();
  });
  fListen->tip = "One click plays a sound, also while your song plays";
  using dev::BrowseView;
  constexpr auto bit = dev::BrowseLook::bit;
  fSwitch = bar->add<dev::ViewSwitch>(bit(BrowseView::List) | bit(BrowseView::Columns) | bit(BrowseView::Pictures) | bit(BrowseView::Gallery));

  View* body = fBody = add<View>();
  body->row().grow(1).alignItems(3);
  YGNodeStyleSetFlexBasis(body->node(), 0);
  fPlacesHead = body->add<FoldHead>([this] { setFold(fFold == NoPlaces ? Both : NoPlaces); });
  fPlaceScroll = body->add<dev::ListScroll>();
  fList = fPlaceScroll->content()->add<PlaceList>();
  fList->onPick = [this](const std::string& id) { openList(); showPlace(id); };
  fList->onAdd = [this] { addFolder(); };
  fList->onMenu = [this](const Place& p, SkPoint at) {
    if (!window() || p.path.empty()) return;
    std::vector<ui::MenuItem> m;
    const bool pinned = std::find(fPins.begin(), fPins.end(), p.path) != fPins.end();
    if (p.group == 2) m.push_back({"Take it off the places", [this, d = p.path] { unpin(d); }});
    else if (!pinned) m.push_back({"Pin it to the places", [this, d = p.path] { pin(d); }});
    if (fHost.toSamples && p.group != 3) m.push_back({"Add it to my samples", [this, d = p.path] { fHost.toSamples(d); makePlaces(); }});
    if (!m.empty()) openMenu(*window(), std::move(m), at);
  };
  fGrip = body->add<SplitGrip>();
  fGrip->onTake = [this] { fPullFrom = placesSize(); };
  fGrip->onMove = [this](float by, bool done) {
    const float size = splitRoom(std::round(fPullFrom + by));
    if (float& own = fSlim ? fTall : fWide; size != own) { own = size; split(); }
    if (done) saveState();
  };
  fGrip->onUsual = [this] { (fSlim ? fTall : fWide) = 0; split(); saveState(); };
  fListHead = body->add<View>();
  fListHead->shrink(0).height(FoldHead::kH).alignItems(3);
  fListArrow = fListHead->add<FoldHead>([this] { setFold(fFold == NoList ? Both : NoList); });
  auto fills = [](View* v) { v->grow(1); YGNodeStyleSetFlexBasis(v->node(), 0); };
  fMid = body->add<View>();
  fMid->alignItems(3);
  fills(fMid);
  auto tree = std::make_unique<dev::ListScroll>();
  fTreeScroll = tree.get();
  fills(fTreeScroll);
  fTree = fTreeScroll->content()->add<FileTree>(fScan, fHost);
  fTree->cols.marks = false;
  fTree->cols.all = {{"Name"}, {"Kind", 190}, {"Size", 64, true}, {"Changed", 112}};
  fHead = fMid->add<dev::TableHead>(&fTree->cols);
  fHead->setSort(0, false);
  fMid->addChild(std::move(tree));
  fHead->onSort = [this](int col) {
    fSortBack = col == fSortBy ? !fSortBack : false;
    fSortBy = col;
    fHead->setSort(col, fSortBack);
    fTree->setSort(col, fSortBack);
  };
  fHead->onWidth = [this](int col, float w, bool) {
    fTree->cols.all[(size_t)col].w = w > 0 ? w : col == 1 ? 190 : col == 2 ? 64 : col == 3 ? 112 : 0;
    fHead->invalidate();
    fTree->invalidate();
  };
  fHead->onMenu = [this](SkPoint at) {
    if (!window()) return;
    std::vector<ui::MenuItem> m;
    for (int k = 1; k < (int)fTree->cols.all.size(); ++k) {
      ui::MenuItem i{fTree->cols.all[(size_t)k].name, [this, k] { fTree->cols.all[(size_t)k].off = !fTree->cols.all[(size_t)k].off; fHead->invalidate(); fTree->invalidate(); }};
      i.check = i.keep = true;
      i.checked = !fTree->cols.all[(size_t)k].off;
      m.push_back(std::move(i));
    }
    openMenu(*window(), std::move(m), at);
  };
  // ---- the other views show the tree's nodes: BrowseItem::id is the node
  fPics.own = [this](SkCanvas* c, const Ctx& x, const dev::BrowseItem& it, const SkRect& r) { return drawThing(c, x, it.id, r); };
  auto drag = [this](const dev::BrowseItem& it, int phase, SkPoint win) {
    const Node* n = fTree->node(it.id);
    if (n && n->kind != Folder && fHost.drag) fHost.drag(fTree->dragOf(*n), phase, win);
  };
  fUpper = fMid->add<View>();
  fUpper->row().alignItems(3);
  fills(fUpper);
  fCardScroll = fMid->add<ScrollView>();
  fills(fCardScroll);
  fCards = fCardScroll->content()->add<dev::BrowseList>(&fPics);
  fCards->cols.marks = false;
  fCards->help = "Click to see or hear it, double-click to go in or to use it. Drag a sound or a song onto the arrangement";
  fCards->onDrag = drag;
  fCards->onClick = [this](int i, int clicks) { pickCard(i, clicks); };
  fCards->onMenu = [this](int i, SkPoint at) { fCards->select(i); const int n = fCards->at(i)->id; fTree->selectNode(n, false); fTree->menuOf(n, at, false); };
  fColumns = body->add<dev::ColumnsView>(&fPics);
  fills(fColumns);
  fColumns->marks = false;
  fColumns->ask = [this](const std::vector<const dev::ColNode*>& path) { return nodes(path.empty() ? -1 : path.back()->it.id); };
  fColumns->onPick = [this](const dev::ColNode& k, int clicks) {
    focus();
    fTree->selectNode(k.it.id, clicks < 2);
    const Node* n = fTree->node(k.it.id);
    if (clicks > 1 && n && !n->folds()) fTree->useNode(k.it.id, {0, 0});
  };
  fColumns->onDrag = [drag](const dev::ColNode& k, int phase, SkPoint win) { drag(k.it, phase, win); };
  fColumns->onMenu = [this](const dev::ColNode& k, SkPoint at) { fTree->selectNode(k.it.id, false); fTree->menuOf(k.it.id, at, false); };
  fPane = body->add<dev::PreviewPane>(&fPics);
  fPane->onHide = [this] { fSwitch->onPane(fLook.view); };
  fPane->onHear = [this] { if (const Node* n = fTree->node(fTree->selNode())) fTree->hear(std::string(n->path)); };
  fPane->onUse = [this] {
    const Node* n = fTree->node(fTree->selNode());
    if (!n) return;
    if (n->kind == Song) { if (fHost.addTracks) fHost.addTracks(n->path, {}); }
    else fTree->useNode(fTree->selNode(), {0, 0});
  };
  fTree->onPics = [this] { fCards->invalidate(); fColumns->invalidate(); fPane->invalidate(); };
  fTree->onRows = [this] { rowsChanged(); };
  fTree->onChange = [this] { status(); };
  fTree->onShow = [this](const std::string& dir) { showPlace(dir); };
  fTree->onPin = [this](const std::string& dir) { pin(dir); };
  fTree->onReveal = [this](SkRect r) {
    const float top = fTreeScroll->offset(), h = fTreeScroll->bounds().height();
    if (r.top() < top) fTreeScroll->scrollTo(r.top());
    else if (r.bottom() > top + h) fTreeScroll->scrollTo(r.bottom() - h);
  };
  fStatus = add<Label>("", 1, Label::Lab);
  fStatus->lines(1);
  setLook(dev::BrowseLook());
  lightListen();
  status();
}

FilesPage::~FilesPage() {
  fAlive->store(false);
  if (fHost.hush) fHost.hush();
}

namespace {
constexpr float kPlacesTall = 150, kPlacesWide = 176;             // as they come
constexpr float kLeastTall = 52, kLeastWide = 110;                // the places never get smaller,
constexpr float kLeastListTall = 74, kLeastListWide = 220;        // nor what is in them
}  // namespace

// the narrow Browser: the places stand over what is in them
void FilesPage::setSlim(bool on) {
  fSlim = on;
  dev::slimBar(fBar, fSearch, 220, 26, on);
  fSwitch->setHidden(on);
  fColumns->setSlim(on);
  setLook(fLook);
  fStatus->lines(on ? 2 : 1);
  split();
  invalidate();
}

// the size asked for, as far as both parts keep their least
float FilesPage::splitRoom(float want) const {
  const SkRect b = fBody->bounds();
  if (fSlim) return std::clamp(want, kLeastTall, std::max(kLeastTall, b.height() - 2 * FoldHead::kH - SplitGrip::kThick - kLeastListTall));
  return std::clamp(want, kLeastWide, std::max(kLeastWide, b.width() - SplitGrip::kThick - kLeastListWide - (fPane->hidden() || fPane->parent() != fBody ? 0 : fPane->bounds().width() + 10)));
}
float FilesPage::placesSize() const { const SkRect b = fPlaceScroll->bounds(); return fSlim ? b.height() : b.width(); }
View* FilesPage::splitGrip() const { return fGrip; }
View* FilesPage::foldHead(bool places) const { return places ? fPlacesHead : fListArrow; }

void FilesPage::setFold(Fold f) {
  if (f == fFold) return;
  fFold = f;
  split();
  saveState();
}

void FilesPage::split() {
  using dev::BrowseView;
  const bool noPlaces = fSlim && fFold == NoPlaces, noList = fSlim && fFold == NoList, list = fLook.view == BrowseView::List;
  YGNodeStyleSetFlexDirection(fBody->node(), fSlim ? YGFlexDirectionColumn : YGFlexDirectionRow);
  fPlacesHead->setHidden(!fSlim);
  fListHead->setHidden(!fSlim);
  fPlacesHead->set("Places", !noPlaces, false);
  // ---- the places: their size gives way when the window gets too small for both
  fPlaceScroll->setHidden(noPlaces);
  YGNodeRef p = fPlaceScroll->node();
  YGNodeStyleSetMinHeight(p, fSlim ? kLeastTall : YGUndefined);
  YGNodeStyleSetMinWidth(p, fSlim ? YGUndefined : kLeastWide);
  if (fSlim) YGNodeStyleSetWidthAuto(p); else YGNodeStyleSetHeightAuto(p);
  if (noList) { fPlaceScroll->grow(1); YGNodeStyleSetHeightAuto(p); }
  else {
    fPlaceScroll->grow(0);
    YGNodeStyleSetFlexBasisAuto(p);
    if (fSlim) fPlaceScroll->height(fTall > 0 ? fTall : kPlacesTall); else fPlaceScroll->width(fWide > 0 ? fWide : kPlacesWide);
  }
  fPlaceScroll->shrink(1);
  fGrip->set(fSlim, !noPlaces && !noList);
  // ---- what is in them. The names of the List's columns stand beside the arrow in the narrow panel, else over the tree
  View* home = fSlim ? fListHead : fMid;
  if (fHead->parent() != home) {
    std::unique_ptr<View> h = fHead->parent()->takeChild(fHead);
    home->addChild(std::move(h));
    std::vector<View*> o{fHead};  // over the tree, and under the arrow
    for (auto& k : home->children()) if (k.get() != fHead) o.push_back(k.get());
    home->orderChildren(o);
  }
  fHead->lead = fSlim ? FoldHead::kArrow : 0;
  fHead->setHidden(!list || noList);
  fListArrow->set(list ? "Name" : fPlace == "recent" ? "Recent songs" : lastOf(fPlace), !noList, list && !noList);
  const bool columns = fLook.view == BrowseView::Columns;
  fMid->setHidden(columns || noList);
  fColumns->setHidden(!columns || noList);
  for (View* v : {fMid, (View*)fColumns}) {
    YGNodeStyleSetMinHeight(v->node(), fSlim ? kLeastListTall : YGUndefined);
    YGNodeStyleSetMinWidth(v->node(), fSlim ? YGUndefined : kLeastListWide);
  }
  const bool gallery = fLook.view == BrowseView::Gallery;
  fPane->setHidden((!gallery && !fLook.pane()) || (noList && !gallery));
  YGNodeStyleSetMargin(fPane->node(), YGEdgeLeft, gallery || fSlim ? 0 : 10);
  fBody->relayout();
}

void FilesPage::addFolder() {
  if (!fHost.pickFolder) return;
  fHost.pickFolder([this](const std::string& d) {
    if (d.empty()) return;
    pin(d);
    openList();
    showPlace(d);
    fShowPlace = true;  // its line among the places, once they are laid out
    wakeAt(now());
  });
}

void FilesPage::lightListen() { fListen->setOn(fHost.listen && fHost.listen()); }

void FilesPage::makePlaces() {
  fPlaces.clear();
  fPlaces.push_back({"recent", "Recent songs", "", "clock", 0});
  std::error_code ec;
  std::vector<std::string> dirs, seen;
  auto folder = [&](const std::string& d) {  // one folder once, also when it is written in two ways (/tmp and /private/tmp on a Mac, a link)
    if (d.empty() || dirs.size() >= 5 || !fs::is_directory(u8(d), ec)) return;
    const fs::path real = fs::weakly_canonical(u8(d), ec);
    const std::string key = ec || real.empty() ? d : str(real);
    if (std::find(seen.begin(), seen.end(), key) != seen.end()) return;
    seen.push_back(key);
    dirs.push_back(d);
  };
  if (fHost.songsFolder) folder(fHost.songsFolder());
  if (fHost.recentSongs) for (auto& s : fHost.recentSongs()) folder(parentOf(s));
  for (auto& d : dirs) fPlaces.push_back({d, lastOf(d), d, "note", 0});
  for (auto& p : computerPlaces()) fPlaces.push_back(p);
  for (auto& d : fPins) fPlaces.push_back({d, lastOf(d), d, "pin", 2});
  if (fHost.sampleFolders) for (auto& d : fHost.sampleFolders()) fPlaces.push_back({d, lastOf(d), d, "wave", 3});
  fList->set(fPlaces, fPlace);
}

void FilesPage::shown() {
  if (fFirst) {
    fFirst = false;
    bool ok = false;
    const frame::Json j = frame::Json::parse(fHost.state ? fHost.state() : std::string(), &ok);
    if (ok) {
      if (const frame::Json* p = j.find("pins")) for (auto& d : p->a) if (!d.str().empty()) fPins.push_back(d.str());
      fPlace = j.get("place");
      fTall = (float)j.getNum("tall");
      fWide = (float)j.getNum("wide");
      const int fold = (int)j.getNum("fold");
      fFold = fold == 1 ? NoPlaces : fold == 2 ? NoList : Both;
      split();
    }
    makePlaces();
    std::error_code ec;
    if (fPlace != "recent" && (fPlace.empty() || !fs::is_directory(u8(fPlace), ec))) fPlace.clear();
    if (fPlace.empty()) {  // the first time: the songs when there are some, else the music folder
      const bool songs = fHost.recentSongs && !fHost.recentSongs().empty();
      fPlace = "recent";
      if (!songs) for (auto& p : fPlaces) if (p.group == 1 && (p.name == "Music" || fPlace == "recent")) fPlace = p.id;
    }
    showPlace(fPlace);
    return;
  }
  makePlaces();
  lightListen();
  if (fPlace != "recent") fTree->again();
  else if (fHost.recentSongs && fHost.recentSongs() != fTree->songs()) showPlace("recent");
}

void FilesPage::showPlace(const std::string& id) {
  fPlace = id;
  if (!fSearch->value().empty()) fSearch->setValue("");
  if (id == "recent") {
    fTree->showSongs(fHost.recentSongs ? fHost.recentSongs() : std::vector<std::string>());
    fCrumbs->set("", "Recent songs");
    fSearch->setPlaceholder("Search your recent songs");
  } else {
    fTree->showFolder(id);
    fCrumbs->set(id, "");
    fSearch->setPlaceholder("Search in " + lastOf(id));
  }
  fUp->setEnabled(id != "recent" && !parentOf(id).empty());
  fList->setOn(id);
  split();  // the heading may name the place
  fTreeScroll->scrollTo(0);
  fCardScroll->scrollTo(0);
  fColumns->clear();
  rowsChanged();
  saveState();
  status();
}

void FilesPage::setQuery(const std::string& q) {
  if (fSearch->value() != q) fSearch->setValue(q);
  if (!q.empty()) openList();
  fTree->setQuery(q);
}

void FilesPage::pin(const std::string& dir) {
  if (dir.empty() || std::find(fPins.begin(), fPins.end(), dir) != fPins.end()) return;
  fPins.push_back(dir);
  makePlaces();
  saveState();
  if (window()) window()->notify("\xE2\x80\x9C" + lastOf(dir) + "\xE2\x80\x9D is pinned to the places", 1);
}

void FilesPage::unpin(const std::string& dir) {
  fPins.erase(std::remove(fPins.begin(), fPins.end(), dir), fPins.end());
  makePlaces();
  saveState();
}

void FilesPage::saveState() {
  if (!fHost.saveState || fFirst) return;
  frame::Json j = frame::Json::object(), pins = frame::Json::array();
  for (auto& p : fPins) pins.push(frame::Json(p));
  j.set("pins", pins);
  j.set("place", frame::Json(fPlace));
  if (fTall > 0) j.set("tall", frame::Json((double)fTall));  // the places' height beside the song, their width elsewhere
  if (fWide > 0) j.set("wide", frame::Json((double)fWide));
  if (fFold != Both) j.set("fold", frame::Json((double)fFold));
  fHost.saveState(j.dump());
}

// ------------------------------------------------------------------------------------------------- the views (devices/browse_look.h)
void FilesPage::setLook(const dev::BrowseLook& look) {
  using dev::BrowseView;
  const BrowseView was = fLook.view;
  fLook = fSwitch->shown(look);
  const BrowseView v = fLook.view;
  const bool gallery = v == BrowseView::Gallery, cards = gallery || v == BrowseView::Pictures;
  fTreeScroll->setHidden(v != BrowseView::List);
  fCardScroll->setHidden(!cards);
  fUpper->setHidden(!gallery);
  fCardScroll->grow(gallery ? 0 : 1);
  if (gallery) { YGNodeStyleSetFlexBasisAuto(fCardScroll->node()); fCardScroll->height(dev::BrowseList::stripHeight()); }
  else { YGNodeStyleSetHeightAuto(fCardScroll->node()); YGNodeStyleSetFlexBasis(fCardScroll->node(), 0); }
  View* home = gallery ? fUpper : fMid->parent();
  if (fPane->parent() != home) {
    std::unique_ptr<View> p = fPane->parent()->takeChild(fPane);
    home->addChild(std::move(p));
  }
  fPane->setShape(dev::PreviewPane::shapeFor(gallery, fSlim));
  fPane->setHidden(!gallery && !fLook.pane());
  split();
  fCards->setView(gallery ? BrowseView::Gallery : BrowseView::Pictures, fLook.size);
  fColumns->setColumn(fLook.column);
  if (v != was || (v == BrowseView::Columns && !fColumns->levels())) rowsChanged();
  status();
  relayout();
}

// other rows in the tree: a folder was read, a search found something, another order
void FilesPage::rowsChanged() {
  using dev::BrowseView;
  if (fLook.view == BrowseView::Columns) { fColumns->reset(); return; }
  if (fLook.view == BrowseView::List) return;
  dev::BrowseList::Section S[3] = {{"Folders", kFolderCol, {}}, {"Songs", kSongCol, {}}, {"Sounds", kSoundCol, {}}};
  std::string sig;
  for (int i : fTree->top()) {
    const Node& n = *fTree->node(i);
    dev::BrowseItem it = itemOf(i);
    sig += std::to_string(i) + n.name + "\n" + n.info + "\n";
    S[n.kind == Folder ? 0 : n.kind == Song ? 1 : 2].items.push_back(std::move(it));
  }
  if (sig == fCardsOf && !sig.empty()) return;
  fCardsOf = sig;
  std::vector<dev::BrowseList::Section> v;
  for (auto& s : S) if (!s.items.empty()) v.push_back(std::move(s));
  fCards->set(std::move(v));
  int at = -1;
  for (int i = 0; i < (int)fCards->count(); ++i) if (fCards->at(i)->id == fTree->selNode()) at = i;
  if (at < 0 && fLook.view == BrowseView::Gallery && fCards->count()) { at = 0; fTree->selectNode(fCards->at(0)->id, false); }
  fCards->select(at);
  fPane->empty = sig.empty() ? fTree->emptyNote() : "Click something to see it here";
}

dev::BrowseItem FilesPage::itemOf(int node) const {
  dev::BrowseItem it;
  const Node& n = *fTree->node(node);
  it.kind = dev::BrowseItem::Own;
  it.id = node;
  it.key = n.path + "\n" + n.id;
  it.name = n.name;
  it.sub = n.what;
  return it;
}

std::vector<dev::ColNode> FilesPage::nodes(int in) {
  std::vector<dev::ColNode> v;
  const Node* of = fTree->node(in);
  if (of && !of->loaded) { fToRead = in; wakeAt(now()); }  // (not in the middle of a change of the rows)
  for (int i : of ? fTree->kids(in) : fTree->top()) {
    const Node& n = *fTree->node(i);
    dev::ColNode k;
    k.name = n.name;
    k.item = true;
    k.it = itemOf(i);
    k.more = n.folds();
    if (n.kind == Folder) { k.icon = "folder"; k.color = kFolderCol; }
    if (n.kind == Audio) { k.icon = "wave"; k.color = kSoundCol; k.sub = n.what; }
    v.push_back(std::move(k));
  }
  if (v.empty()) {
    dev::ColNode k;
    k.note = true;
    k.name = !of ? fTree->emptyNote() : !of->loaded ? "Reading\xE2\x80\xA6" : fTree->noteText({in, of->failed ? 3 : 2});
    v.push_back(std::move(k));
  }
  return v;
}

void FilesPage::wake(double) {
  if (std::exchange(fShowPlace, false)) {
    const float top = fPlaceScroll->offset(), h = fPlaceScroll->bounds().height();
    if (const SkRect r = fList->placeBox(fPlace); !r.isEmpty() && (r.top() < top || r.bottom() > top + h)) fPlaceScroll->scrollTo(r.centerY() - h / 2);
  }
  if (const int n = std::exchange(fToRead, -1); n >= 0) fTree->load(n);
  std::vector<std::string> want;
  want.swap(fWantSounds);
  if (fSounds.size() > 600) fSounds.clear();
  int k = 0;
  for (auto& p : want) {
    if (fSounds.count(p) || ++k > 24) continue;
    fSounds[p] = SoundPeek();
    fScan.sound(p, fAlive, [this, p](SoundPeek s) {
      fSounds[p] = std::move(s);
      fCards->invalidate();
      if (const Node* n = fTree->node(fTree->selNode()); n && n->path == p) status();
    });
  }
}

// a sound's wave, when it is known; asks for it (in a grid only for files that are read at once)
const SoundPeek* FilesPage::sound(const std::string& path, uint64_t size, bool sure) {
  const auto it = fSounds.find(path);
  if (it != fSounds.end()) return it->second.ok ? &it->second : nullptr;
  if (sure || size < ((uint64_t)4 << 20)) { fWantSounds.push_back(path); wakeAt(now()); }
  return nullptr;
}

// the picture of a folder, a song, a sound or a track, small in a column or large in the preview
bool FilesPage::drawThing(SkCanvas* c, const Ctx& x, int node, const SkRect& r) {
  const Node* n = fTree->node(node);
  if (!n) return true;
  const float rad = markCorner(3), mark = std::clamp(r.height() * 0.5f, 12.f, 52.f);
  const SkRRect rr = SkRRect::MakeRectXY(r, rad, rad);
  auto ground = [&](SkColor col) {
    c->drawRRect(rr, fillP(x.th.flat ? x.th.well : withAlpha(x.th.ink, 0.06f)));
    c->drawRRect(rr, fillP(withAlpha(col, 0.12f)));
  };
  if (n->kind == Song) {
    if (sk_sp<SkImage> im = r.width() > 200 && node == fTree->selNode() ? fTree->largePic(n->path) : fTree->pic(n->path)) {
      c->save();
      c->clipRRect(rr, true);
      const float k = std::max(r.width() / im->width(), r.height() / im->height());  // it fills the place, its middle in sight
      const float w = im->width() * k, h = im->height() * k;
      c->drawImageRect(im, SkRect::MakeXYWH(r.centerX() - w / 2, r.centerY() - h / 2, w, h), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
      c->restore();
      return true;
    }
    ground(kSongCol);
    drawGlyph(c, glyphNamed("note"), r.center(), mix(kSongCol, x.th.ink, 0.7f), mark);
  } else if (n->kind == Audio) {
    ground(kSoundCol);
    const SoundPeek* s = sound(n->path, n->size, r.width() > 200);
    if (!s) { drawGlyph(c, glyphNamed("wave"), r.center(), mix(kSoundCol, x.th.ink, 0.8f), mark); return true; }
    const size_t step = std::max<size_t>(1, (size_t)std::ceil(s->peaks.size() * 1.6f / (r.width() - 8)));  // small: fewer, thicker bars
    const float bw = (r.width() - 8) / (float)((s->peaks.size() + step - 1) / step);
    const SkPaint p = fillP(mix(kSoundCol, x.th.ink, 0.85f));
    for (size_t i = 0, b = 0; i < s->peaks.size(); i += step, ++b) {
      char top = '0';
      for (size_t k = i; k < std::min(i + step, s->peaks.size()); ++k) top = std::max(top, s->peaks[k]);
      const float h = std::max(0.5f, (top >= 'a' ? top - 'a' + 10 : top - '0') / 35.f * (r.height() - 8) / 2);
      c->drawRect(SkRect::MakeXYWH(r.left() + 4 + (float)b * bw, r.centerY() - h, std::max(0.6f, bw * 0.75f), 2 * h), p);
    }
  } else if (n->kind == Folder) {
    ground(kFolderCol);
    drawGlyph(c, glyphNamed("folder"), r.center(), mix(kFolderCol, x.th.ink, 0.8f), mark * 1.2f);
  } else {
    c->drawRRect(rr, fillP(n->color));
    const float lum = 0.299f * SkColorGetR(n->color) + 0.587f * SkColorGetG(n->color) + 0.114f * SkColorGetB(n->color);
    drawGlyph(c, glyphNamed(n->glyph), r.center(), lum > 140 ? withAlpha(SK_ColorBLACK, 0.8f) : withAlpha(SK_ColorWHITE, 0.95f), mark);
  }
  return true;
}

void FilesPage::pickCard(int i, int clicks) {
  focus();
  const dev::BrowseItem* it = fCards->at(i);
  if (!it) return;
  const int n = it->id;
  fCards->select(i);
  fCards->reveal(i);
  const SkRect r = fCards->row(i), w = fCards->winRect();
  if (fLook.view != dev::BrowseView::Gallery) {
    const float top = fCardScroll->offset(), h = fCardScroll->bounds().height();
    if (r.top() - dev::BrowseList::kHead < top) fCardScroll->scrollTo(std::max(0.f, r.top() - dev::BrowseList::kHead));
    else if (r.bottom() > top + h) fCardScroll->scrollTo(r.bottom() + 6 - h);
  }
  const float k = fCards->winScale();
  fTree->selectNode(n, clicks < 2);
  if (clicks > 1) fTree->useNode(n, {w.left() + r.centerX() * k, w.top() + r.centerY() * k});
}

void FilesPage::preview() {
  dev::PreviewInfo p;
  const int at = fTree->selNode();
  const Node* n = fTree->node(at);
  if (n && !fPane->hidden()) {
    p.has = true;
    p.marks = false;
    p.it = itemOf(at);
    p.kind = n->what;
    if (n->kind != Track) p.facts.push_back({"Changed", dateText(n->at)});
    if (n->kind == Audio) {
      p.use = "Add";
      p.hear = true;
      p.facts.insert(p.facts.begin(), {"Size", sizeText(n->size)});
      if (const SoundPeek* s = sound(n->path, n->size, true)) {
        char t[48];
        if (s->secs < 60) std::snprintf(t, sizeof t, "%.2f s", s->secs);
        else std::snprintf(t, sizeof t, "%d:%02d", (int)s->secs / 60, (int)s->secs % 60);
        p.facts.insert(p.facts.begin(), {"Length", t});
        std::snprintf(t, sizeof t, "%.4g kHz, %s", s->sr / 1000, s->ch == 1 ? "mono" : s->ch == 2 ? "stereo" : "more channels");
        p.facts.insert(p.facts.begin() + 1, {"Sound", t});
      }
    } else if (n->kind == Song) {
      p.use = "Add its tracks";
      if (!n->loaded) { fToRead = at; wakeAt(now()); }
      std::string names;
      for (int k : fTree->kids(at)) names += (names.empty() ? "" : ", ") + fTree->node(k)->name;
      p.about = names;
      p.facts.insert(p.facts.begin(), {"Size", sizeText(n->size)});
    } else if (n->kind == Track) {
      p.use = "Add";
      p.facts.push_back({"Song", n->song});
    } else p.use = "Open";
    if (!n->where.empty()) p.facts.push_back({"In", n->where});
  }
  fPane->show(std::move(p));
}

void FilesPage::status() {
  if (!fStatus) return;
  preview();
  const Node* n = fTree->node(fTree->selNode());
  std::string t;
  if (!n) t = "Fold a song open to see its tracks. Drag a track or a sound onto the arrangement.";
  else if (n->kind == Folder) t = n->path;
  else if (n->kind == Audio) t = n->name + " \xC2\xB7 " + n->info + " \xC2\xB7 Drag it onto a track, or double-click to add it at the playhead.";
  else if (n->kind == Song) t = n->name + " \xC2\xB7 " + n->info + " \xC2\xB7 Fold it open for its tracks, or drag the whole song in.";
  else t = n->name + " \xC2\xB7 " + (n->group ? many(n->tracks - 1, "track", "tracks") + " in it \xC2\xB7 " : std::string()) + "from " + n->song +
           " \xC2\xB7 Drag it between your tracks. It comes with its devices, clips and automation.";
  fStatus->setText(t);
}

bool FilesPage::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Up && (e.mods & kPrimary)) {  // the folder above, as in the Finder
    if (fUp->enabled()) fUp->onClick();
    return true;
  }
  using dev::BrowseView;
  const BrowseView v = fLook.view;
  if (v == BrowseView::List || e.key == Key::Escape) return fTree->keyDown(e);
  const int dx = e.key == Key::Left ? -1 : e.key == Key::Right ? 1 : 0, dy = e.key == Key::Up ? -1 : e.key == Key::Down ? 1 : 0;
  if (v == BrowseView::Columns) {
    if (dx || dy) { fColumns->step(dx, dy); return true; }
    if (e.key == Key::Enter && fTree->selNode() >= 0) { if (const Node* n = fTree->node(fTree->selNode()); !n->folds()) fTree->useNode(fTree->selNode(), {0, 0}); return true; }
    return false;
  }
  if (dx || dy) { if (const int i = fCards->next(dx, dy); i >= 0) pickCard(i, 1); return true; }
  if (e.key == Key::Enter && fCards->selected() >= 0) { pickCard(fCards->selected(), 2); return true; }
  return false;
}

// ---- the rows, for tests and the keys
std::vector<FilesPage::Row> FilesPage::rows() const {
  std::vector<Row> v;
  for (auto& r : fTree->rows()) {
    Row o;
    const Node* n = fTree->node(r.node);
    if (r.note) { o.kind = Note; o.name = fTree->noteText(r); o.depth = (n ? n->depth : -1) + 1; }
    else { o.kind = n->kind; o.name = n->name; o.info = n->info; o.path = n->path; o.id = n->id; o.depth = n->depth; o.open = n->open; o.folds = n->folds(); }
    v.push_back(std::move(o));
  }
  return v;
}
std::string FilesPage::heardPath() const { return fTree->heard().any() ? fTree->heard().key() : ""; }
double FilesPage::heardTurned() const { return fTree->heard().turned(); }

int FilesPage::rowOf(const std::string& name, int kind) const {
  const auto& R = fTree->rows();
  for (int i = 0; i < (int)R.size(); ++i) {
    const Node* n = R[(size_t)i].note ? nullptr : fTree->node(R[(size_t)i].node);
    if (n && n->name == name && (kind < 0 || n->kind == kind)) return i;
  }
  return -1;
}
SkRect FilesPage::rowRect(int row) const {
  const SkRect w = fTree->winRect(), b = fTree->rowBox(row);
  const float k = fTree->winScale();
  return SkRect::MakeXYWH(w.left() + b.left() * k, w.top() + b.top() * k, b.width() * k, b.height() * k);
}
SkRect FilesPage::placeRect(const std::string& line) const {
  const int i = fList->lineOf(line);
  if (i < 0) return SkRect::MakeEmpty();
  const SkRect w = fList->winRect(), b = fList->lineBox(i);
  const float k = fList->winScale();
  return SkRect::MakeXYWH(w.left() + b.left() * k, w.top() + b.top() * k, b.width() * k, b.height() * k);
}
SkPoint FilesPage::foldAt(int row) const {
  const SkRect w = fTree->winRect(), b = fTree->foldBox(row);
  const float k = fTree->winScale();
  return {w.left() + b.centerX() * k, w.top() + b.centerY() * k};
}
void FilesPage::toggle(int row) { fTree->toggle(row); }
void FilesPage::select(int row) { fTree->select(row); }
int FilesPage::selected() const { return fTree->rowOfNode(fTree->selNode()); }

}  // namespace fn::places
