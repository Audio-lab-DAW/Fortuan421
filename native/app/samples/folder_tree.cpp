// Fortuan Native: the sample library as the tree of its folders (see folder_tree.h).
#include "samples/folder_tree.h"

#include <algorithm>
#include <cmath>

#include "core/ui/menu_icons.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "places/scan.h"

namespace fn::smp {
using namespace fn::ui;

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
bool isSep(char c) {
#if defined(_WIN32)
  return c == '/' || c == '\\';
#else
  return c == '/';
#endif
}
std::string bare(std::string d) {  // without a separator at its end
  while (d.size() > 1 && isSep(d.back())) d.pop_back();
  return d;
}
std::string lastPart(const std::string& dir) {
  const std::string d = bare(dir);
  size_t i = d.size();
  while (i > 0 && !isSep(d[i - 1])) --i;
  return i < d.size() ? d.substr(i) : d;
}
}  // namespace

FolderTree::FolderTree(const Library& lib, const HeardSound& heard, bool compact) : fLib(lib), fHeard(heard), fCompact(compact), fH(compact ? dev::kBrowseRow : 26.f) { height(fH); }

// ---- the nodes, from the paths the library knows
void FolderTree::build() {
  fNodes.clear();
  fTop.clear();
  std::vector<std::string> roots = fLib.folders();
  const std::vector<Library::File> files = fLib.files();  // by path
  std::sort(roots.begin(), roots.end(), [](auto& a, auto& b) { return places::nameLess(lastPart(a), lastPart(b)); });
  for (const std::string& given : roots) {
    const std::string dir = bare(given);
    const int root = (int)fNodes.size();
    fTop.push_back(root);
    Node r;
    r.name = lastPart(dir);
    r.path = dir;
    r.folder = true;
    fNodes.push_back(std::move(r));
    std::unordered_map<std::string, int> dirs;
    auto f = std::lower_bound(files.begin(), files.end(), dir, [](const Library::File& a, const std::string& d) { return a.path < d; });
    for (; f != files.end() && f->path.compare(0, dir.size(), dir) == 0; ++f) {
      const std::string& p = f->path;
      size_t from = dir.size();
      if (!isSep(dir.back())) {
        if (p.size() <= from || !isSep(p[from])) continue;  // "Drums 2" is not in "Drums"
        ++from;
      }
      int up = root;
      for (size_t i = from; i < p.size(); ++i) {
        if (!isSep(p[i])) continue;
        const auto [it, fresh] = dirs.emplace(p.substr(0, i), (int)fNodes.size());
        if (fresh) {
          Node n;
          n.name = p.substr(from, i - from);
          n.path = it->first;
          n.folder = true;
          n.parent = up;
          n.depth = fNodes[(size_t)up].depth + 1;
          fNodes.push_back(std::move(n));
          fNodes[(size_t)up].kids.push_back(it->second);
        }
        up = it->second;
        from = i + 1;
      }
      Node n;
      n.name = f->name;
      n.path = p;
      n.parent = up;
      n.depth = fNodes[(size_t)up].depth + 1;
      fNodes[(size_t)up].kids.push_back((int)fNodes.size());
      fNodes.push_back(std::move(n));
      for (int k = up; k >= 0; k = fNodes[(size_t)k].parent) ++fNodes[(size_t)k].count;
    }
  }
  for (Node& n : fNodes)
    std::stable_sort(n.kids.begin(), n.kids.end(), [this](int a, int b) {
      const Node &x = fNodes[(size_t)a], &y = fNodes[(size_t)b];
      return x.folder != y.folder ? x.folder : places::nameLess(x.name, y.name);
    });
  if (fFirst && fTop.size() == 1) fOpen.insert(fNodes[(size_t)fTop[0]].path);  // the only folder there is stands open
  fFirst = fFirst && fTop.empty();
}

void FolderTree::flatten() {
  fRows.clear();
  auto put = [this](auto& self, int i) -> void {
    fRows.push_back({i, false});
    const Node& n = fNodes[(size_t)i];
    if (!open(n)) return;
    for (int k : n.kids) self(self, k);
    if (n.kids.empty()) fRows.push_back({i, true});
  };
  for (int i : fTop) put(put, i);
  fHot = -1;
  height(std::max(fH, (float)fRows.size() * fH));
  invalidate();
}

void FolderTree::refresh(const SongInfo& song) {
  const bool other = song.bpm != fSong.bpm || song.keyRoot != fSong.keyRoot || song.keyMode != fSong.keyMode;
  const uint64_t v = fLib.version(), f = fLib.filesVersion();
  if (v == fSeen && !other) return;
  fSeen = v;
  fSong = song;
  fKnown.clear();
  if (f != fFiles) {
    fFiles = f;
    build();
    flatten();
  }
  invalidate();
}

const FolderTree::Known* FolderTree::known(const std::string& path) {
  if (const auto it = fKnown.find(path); it != fKnown.end()) return &it->second;
  if (fKnown.size() > 2000) fKnown.clear();
  Known k;
  if (!fLib.get(path, &k.s)) return nullptr;
  k.fit = fits(k.s.a, fSong);
  return &(fKnown[path] = std::move(k));
}

// ---- where things are
int FolderTree::find(const std::string& path) const {
  for (int i = 0; i < (int)fNodes.size(); ++i) if (fNodes[(size_t)i].path == path) return i;
  return -1;
}
bool FolderTree::folder(const std::string& path) const { const int i = find(path); return i >= 0 && fNodes[(size_t)i].folder; }
int FolderTree::at(SkPoint p) const {
  const int r = p.y() < 0 || p.x() < 0 || p.x() > bounds().width() ? -1 : (int)(p.y() / fH);
  return r >= 0 && r < (int)fRows.size() && !fRows[(size_t)r].note ? r : -1;
}
FolderTree::Row FolderTree::row(int i) const {
  const Ref& r = fRows[(size_t)i];
  const Node& n = fNodes[(size_t)r.node];
  return r.note ? Row{"No sounds in here", "", n.depth + 1, 0, false, false, true} : rowFor(n);
}
int FolderTree::rowOf(const std::string& name) const {
  for (int i = 0; i < (int)fRows.size(); ++i) if (!fRows[(size_t)i].note && fNodes[(size_t)fRows[(size_t)i].node].name == name) return i;
  return -1;
}
SkRect FolderTree::rowRect(int i) const {
  const SkRect w = winRect(), b = box(i);
  const float k = winScale();
  return SkRect::MakeXYWH(w.left() + b.left() * k, w.top() + b.top() * k, b.width() * k, b.height() * k);
}
SkPoint FolderTree::foldAt(int i) const {
  const SkRect r = rowRect(i);
  return {r.left() + (indent(fNodes[(size_t)fRows[(size_t)i].node]) + 14) * winScale(), r.centerY()};
}
std::vector<FolderTree::Row> FolderTree::inside(const std::string* dir) const {
  std::vector<Row> v;
  const int n = dir ? find(*dir) : -1;
  if (dir && n < 0) return v;
  for (int i : dir ? fNodes[(size_t)n].kids : fTop) v.push_back(rowFor(fNodes[(size_t)i]));
  return v;
}

// ---- what is done with it
void FolderTree::toggle(int i) {
  if (i < 0 || i >= (int)fRows.size() || fRows[(size_t)i].note) return;
  const Node& n = fNodes[(size_t)fRows[(size_t)i].node];
  if (!n.folder) return;
  if (!fOpen.erase(n.path)) fOpen.insert(n.path);
  flatten();
}

void FolderTree::select(const std::string& path) {
  if (path == fSel) return;
  fSel = path;
  invalidate();
  if (onWhere) onWhere();
}

std::vector<FolderTree::Row> FolderTree::where() const {
  std::vector<Row> v;
  for (int n = find(fSel); n >= 0; n = fNodes[(size_t)n].parent) if (fNodes[(size_t)n].folder) v.insert(v.begin(), rowFor(fNodes[(size_t)n]));
  return v;
}

void FolderTree::show(const std::string& given) {
  const std::string path = bare(given);
  const int n = find(path);
  if (n < 0) return;
  if (fNodes[(size_t)n].folder) fOpen.insert(path);
  for (int k = fNodes[(size_t)n].parent; k >= 0; k = fNodes[(size_t)k].parent) fOpen.insert(fNodes[(size_t)k].path);
  flatten();
  select(path);
  fReveal = path;
  fTries = 0;
  wakeAt(now());
}

void FolderTree::wake(double) {  // the rows have their places now
  if (fReveal.empty()) return;
  if (std::fabs(bounds().height() - std::max(fH, (float)fRows.size() * fH)) > 1 && ++fTries < 4) { wakeAt(now() + 0.001); return; }
  const std::string path = std::exchange(fReveal, std::string());
  for (int r = 0; r < (int)fRows.size(); ++r) {
    const Node& n = fNodes[(size_t)fRows[(size_t)r].node];
    if (fRows[(size_t)r].note || n.path != path) continue;
    if (onReveal) onReveal(box(r), n.folder);
    return;
  }
}

void FolderTree::pick(int r) {
  const Node n = fNodes[(size_t)fRows[(size_t)r].node];
  select(n.path);
  if (onPick) onPick(n.path, !n.folder);
}

bool FolderTree::keyDown(const KeyEvent& e) {
  int r = -1;
  const int last = (int)fRows.size() - 1;
  for (int i = 0; i <= last && r < 0; ++i) if (!fRows[(size_t)i].note && fNodes[(size_t)fRows[(size_t)i].node].path == fSel) r = i;
  auto go = [&](int to, int step) {
    while (to >= 0 && to <= last && fRows[(size_t)to].note) to += step;
    if (to < 0 || to > last) return;
    pick(to);
    if (onReveal) onReveal(box(to), false);
    if (const Node& n = fNodes[(size_t)fRows[(size_t)to].node]; !n.folder && onHear) onHear(std::string(n.path));
  };
  const bool dir = r >= 0 && fNodes[(size_t)fRows[(size_t)r].node].folder;
  const bool isOpen = dir && open(fNodes[(size_t)fRows[(size_t)r].node]);
  switch (e.key) {
    case Key::Down: go(r + 1, 1); return true;
    case Key::Up: go(r < 0 ? 0 : r - 1, -1); return true;
    case Key::Right:
      if (dir && !isOpen) toggle(r); else if (dir) go(r + 1, 1);
      return true;
    case Key::Left:
      if (isOpen) { toggle(r); return true; }
      if (r >= 0)
        for (int up = fNodes[(size_t)fRows[(size_t)r].node].parent, i = r - 1; i >= 0; --i)
          if (fRows[(size_t)i].node == up && !fRows[(size_t)i].note) { go(i, -1); break; }
      return true;
    case Key::Enter:
      if (dir) toggle(r); else if (r >= 0 && onUse) onUse(fSel);
      return true;
    default: return false;
  }
}

void FolderTree::heardMoved(bool all) {
  if (all) { invalidate(); return; }
  for (int r = 0; r < (int)fRows.size(); ++r) {
    const Node& n = fNodes[(size_t)fRows[(size_t)r].node];
    if (!fRows[(size_t)r].note && !n.folder && fHeard.on(n.path)) invalidate(sampleSignBox(box(r), indent(n)));
  }
}

void FolderTree::paint(SkCanvas* c, const Ctx& x) {
  SkRect clip = SkRect::MakeEmpty();
  c->getLocalClipBounds(&clip);
  const float W = bounds().width();
  const int r0 = std::max(0, (int)std::floor(clip.top() / fH)), r1 = std::min((int)fRows.size() - 1, (int)std::floor(clip.bottom() / fH));
  for (int r = r0; r <= r1; ++r) {
    const Ref& ref = fRows[(size_t)r];
    const Node& n = fNodes[(size_t)ref.node];
    const SkRect b = SkRect::MakeXYWH(0, (float)r * fH, W, fH);
    const int depth = n.depth + (ref.note ? 1 : 0);
    const float x0 = (float)depth * kStep, cy = b.centerY();
    for (int d = 0; d < depth; ++d) c->drawRect(SkRect::MakeXYWH((float)d * kStep + 13.5f, (float)r * fH, 1, fH), fillP(withAlpha(x.th.ink, 0.07f)));
    if (ref.note) { dev::browseWords(c, x, "No sounds in here", x0 + 10, cy, W - x0 - 16, x.th.fs1, x.th.mut); continue; }
    const bool sel = n.path == fSel, hot = r == fHot;
    if (!n.folder) {
      if (const Known* k = known(n.path)) drawSampleLine(c, x, b, {k->s, k->fit, fHeard, fCompact, sel, hot, -1, x0});
      continue;
    }
    dev::drawBrowseRow(c, x.th, b, sel, hot);
    SkPathBuilder a;  // the arrow: to the right when shut, down when open
    const float ax = x0 + 14, k = 3.6f;
    if (open(n)) { a.moveTo(ax - k, cy - 2); a.lineTo(ax + k, cy - 2); a.lineTo(ax, cy + k - 0.4f); }
    else { a.moveTo(ax - 2, cy - k); a.lineTo(ax + k - 0.4f, cy); a.lineTo(ax - 2, cy + k); }
    a.close();
    c->drawPath(a.detach(), fillP(withAlpha(dev::browseInk(x.th, sel, x.th.ink), hot || sel ? 0.9f : 0.55f)));
    drawGlyph(c, glyphNamed("tab.files"), {x0 + 33, cy}, dev::kFolderCol, 15);
    const float tx = x0 + 46, cnt = 46;
    dev::browseWords(c, x, n.name, tx, cy, W - tx - cnt - 10, x.th.fs2, dev::browseInk(x.th, sel, x.th.ink), sel || !n.depth ? 600 : 400);
    dev::drawCount(c, x, W - 10, cy, n.count, true, sel);
  }
}

bool FolderTree::pointer(const PointerEvent& e, SkPoint p) {
  if (const int phase = fGrab.step(e)) { if (onDrag && !fHeld.path.empty()) onDrag(fHeld, phase, {e.x, e.y}); return true; }
  const int r = at(p);
  if (e.kind == PointerEvent::Move) {
    if (r != fHot) {
      fHot = r;
      tip = r >= 0 ? fNodes[(size_t)fRows[(size_t)r].node].path : "";
      cursor = r >= 0 ? Cursor::Point : Cursor::None;
      invalidate();
    }
    return false;
  }
  if (e.kind != PointerEvent::Down || r < 0) return false;
  const Node n = fNodes[(size_t)fRows[(size_t)r].node];  // a copy: what a click does may read the library again
  const SkRect w = winRect();
  const float k = winScale(), from = indent(n);
  const SkPoint win{w.left() + p.x() * k, w.top() + p.y() * k};
  if (e.button == 1) {
    pick(r);
    if (!n.folder) { if (onMenu) onMenu(n.path, win); return true; }
    if (!window()) return true;
    std::vector<ui::MenuItem> m;
    m.push_back({open(n) ? "Fold it shut" : "Fold it open", [this, path = n.path] { if (!fOpen.erase(path)) fOpen.insert(path); flatten(); }});
    m.push_back({"Look again", [this] { if (onLookAgain) onLookAgain(); }});
    m.back().tip = "New sounds in your folders join, sounds that are gone leave";
    openMenu(*window(), std::move(m), win);
    return true;
  }
  if (e.button != 0) return false;
  if (n.folder) {
    if (p.x() >= from && p.x() < from + 24) { toggle(r); return true; }
    pick(r);
    if (e.clicks == 2) toggle(r);
    return true;
  }
  if (p.x() < from + 24) { pick(r); if (onStar) onStar(n.path); return true; }
  if (e.clicks == 1 && fLib.get(n.path, &fHeld)) fGrab.down(e);
  pick(r);
  if (e.clicks == 2 && onHear) onHear(n.path);
  return true;
}

std::string FolderTree::helpAt(SkPoint p, SkRect* area) const {
  const int r = at(p);
  if (r < 0) return "";
  if (area) *area = box(r);
  return fNodes[(size_t)fRows[(size_t)r].node].folder ? "Click the arrow or double-click to fold the folder open"
                                                      : "Double-click to hear it, or drag it onto a track. The star makes it a favourite";
}

}  // namespace fn::smp
