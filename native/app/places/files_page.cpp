// Fortuan Native: the Browser's Files tab (see files_page.h).
#include "places/files_page.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>

#include "core/ui/face_button.h"
#include "core/ui/live_sign.h"
#include "core/ui/menu_icons.h"
#include "devices/browser_list.h"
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
  std::vector<int> kids;
  bool folds() const { return kind == FilesPage::Folder || kind == FilesPage::Song || group; }
};

class FileTree : public View {
 public:
  FileTree(Scanner& s, const FilesHost& h) : fScan(s), fHost(h) { height(kRow); fHeard.sounding = h.sounding; }
  ~FileTree() override { fAlive->store(false); }
  std::function<void()> onChange;                 // the selection or the rows changed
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
    if (n != fSel) {
      fSel = n;
      invalidate();
      if (onChange) onChange();
    }
    if (n < 0) return;
    if (onReveal) onReveal(rowBox(row));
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

  // a double-click or Enter: a folder or a song folds, a sound or a track goes into the song
  void use(int row) {
    if (row < 0 || row >= (int)fRows.size() || fRows[(size_t)row].note) return;
    const Node n = fNodes[(size_t)fRows[(size_t)row].node];
    if (n.kind == FilesPage::Folder || n.kind == FilesPage::Song) toggle(row);
    else if (n.kind == FilesPage::Audio) { if (fHost.addAudio) fHost.addAudio(n.path); }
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
    if (!window() || row < 0 || fRows[(size_t)row].note) return;
    const Node n = fNodes[(size_t)fRows[(size_t)row].node];
    const std::string dir = n.kind == FilesPage::Folder ? n.path : parentOf(n.path);
    std::vector<ui::MenuItem> m;
    if (n.kind == FilesPage::Folder) {
      m.push_back({n.open ? "Fold it shut" : "Fold it open", [this, row] { toggle(row); }});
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
      m.push_back({n.open ? "Fold it shut" : "Fold it open: its tracks", [this, row] { toggle(row); }});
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
      const float room = W - 10 - tx;
      const float w = words(c, x, n->name, tx, cy, room, x.th.fs2, x.th.ink, sel || n->kind == FilesPage::Song ? 600 : 400);
      if (room - w > 40) words(c, x, n->loading ? "reading\xE2\x80\xA6" : n->info, tx + w + 12, cy, room - w - 12, x.th.fs1, x.th.mut, 400, 2);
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
      fScan.picture(p, 128, fAlive, [this, p](sk_sp<SkImage> im) { if (im) { fPics[p] = std::move(im); invalidate(); } });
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
    flatten();
  }

  void flatten() {
    fRows.clear();
    std::function<void(int)> put = [&](int i) {
      fRows.push_back({i, 0});
      const Node& n = fNodes[(size_t)i];
      if (!n.open) return;
      for (int k : n.kids) put(k);
      if (n.kind == FilesPage::Track) return;  // a group without tracks says nothing
      if (n.loading && n.kids.empty()) fRows.push_back({i, 1});
      else if (n.failed) fRows.push_back({i, 3});
      else if (n.loaded && n.kids.empty()) fRows.push_back({i, 2});
      else if (n.more) fRows.push_back({i, 4});
    };
    if (fQuery.empty()) for (int i : fTop) put(i);
    else if (!fRoot.empty()) for (int i : fFound) put(i);
    else {  // the recent songs: looked through here
      const std::string q = lower(fQuery);
      for (int i : fTop) if (lower(fNodes[(size_t)i].name).find(q) != std::string::npos) put(i);
    }
    if (fRows.empty()) fRows.push_back({-1, !fQuery.empty() ? 5 : fTopLoading ? 1 : fTopFailed ? 3 : fRoot.empty() ? 6 : 2});
    else if (fQuery.empty() && fTopMore) fRows.push_back({-1, 4});
    else if (!fQuery.empty() && fSearching) fRows.push_back({-1, 5});
    fHot = -1;
    height(std::max(kRow, fRows.size() * kRow));
    invalidate();
    relayout();
    if (onChange) onChange();
  }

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
  View* bar = add<View>();
  bar->row().alignItems(1).gap(6).height(26);
  fUp = bar->add<GlyphButton>(FaceButton::Key, "up", "", [this] {
    const std::string up = fTree->root().empty() ? std::string() : parentOf(fTree->root());
    if (!up.empty()) showPlace(up);
  }, "Up");
  fUp->tip = "The folder this one lies in";
  fCrumbs = bar->add<Crumbs>();
  fCrumbs->onPick = [this](const std::string& dir) { showPlace(dir); };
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

  View* body = add<View>();
  body->row().grow(1).gap(10).alignItems(3);
  YGNodeStyleSetFlexBasis(body->node(), 0);
  fPlaceScroll = body->add<ScrollView>();
  fPlaceScroll->width(176).shrink(0);
  fList = fPlaceScroll->content()->add<PlaceList>();
  fList->onPick = [this](const std::string& id) { showPlace(id); };
  fList->onAdd = [this] {
    if (fHost.pickFolder) fHost.pickFolder([this](const std::string& d) { if (!d.empty()) { pin(d); showPlace(d); } });
  };
  fList->onMenu = [this](const Place& p, SkPoint at) {
    if (!window() || p.path.empty()) return;
    std::vector<ui::MenuItem> m;
    const bool pinned = std::find(fPins.begin(), fPins.end(), p.path) != fPins.end();
    if (p.group == 2) m.push_back({"Take it off the places", [this, d = p.path] { unpin(d); }});
    else if (!pinned) m.push_back({"Pin it to the places", [this, d = p.path] { pin(d); }});
    if (fHost.toSamples && p.group != 3) m.push_back({"Add it to my samples", [this, d = p.path] { fHost.toSamples(d); makePlaces(); }});
    if (!m.empty()) openMenu(*window(), std::move(m), at);
  };
  fTreeScroll = body->add<ScrollView>();
  fTreeScroll->grow(1);
  YGNodeStyleSetFlexBasis(fTreeScroll->node(), 0);
  fTree = fTreeScroll->content()->add<FileTree>(fScan, fHost);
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
  lightListen();
  status();
}

FilesPage::~FilesPage() {
  if (fHost.hush) fHost.hush();
}

void FilesPage::lightListen() { fListen->setOn(fHost.listen && fHost.listen()); }

void FilesPage::paint(SkCanvas* c, const Ctx& x) {  // a line between the places and what is in them
  const SkRect p = fPlaceScroll->frame(), body = fPlaceScroll->parent()->frame();
  c->drawRect(SkRect::MakeXYWH(body.left() + p.right() + 4.5f, body.top(), 1, body.height()), fillP(x.th.flat ? x.th.line : withAlpha(x.th.ink, 0.08f)));
}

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
  fTreeScroll->scrollTo(0);
  saveState();
  status();
}

void FilesPage::setQuery(const std::string& q) {
  if (fSearch->value() != q) fSearch->setValue(q);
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
  fHost.saveState(j.dump());
}

void FilesPage::status() {
  if (!fStatus) return;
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
  return fTree->keyDown(e);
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
SkPoint FilesPage::foldAt(int row) const {
  const SkRect w = fTree->winRect(), b = fTree->foldBox(row);
  const float k = fTree->winScale();
  return {w.left() + b.centerX() * k, w.top() + b.centerY() * k};
}
void FilesPage::toggle(int row) { fTree->toggle(row); }
void FilesPage::select(int row) { fTree->select(row); }
int FilesPage::selected() const { return fTree->rowOfNode(fTree->selNode()); }

}  // namespace fn::places
