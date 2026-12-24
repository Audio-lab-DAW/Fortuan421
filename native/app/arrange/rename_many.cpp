// Fortuan Native: Rename several, see rename_many.h. The window writes the names it would give into
// ArrangeScreen::namePreview; the headers and clips draw those until it closes. The song changes once, on Enter or Rename.
#include "arrange/rename_many.h"

#include <algorithm>
#include <cctype>
#include <map>

#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "json.h"
#include "mixer/mixer.h"

namespace fn::ui {

namespace {
std::string trimmed(std::string s) {
  const size_t a = s.find_first_not_of(' '), z = s.find_last_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, z - a + 1);
}
std::string lower(std::string s) {  // the plain letters only, so the length and the places stay
  for (char& c : s) if ((unsigned char)c < 128) c = (char)std::tolower((unsigned char)c);
  return s;
}
}  // namespace

std::vector<std::string> newNames(const std::vector<std::string>& old, const NamePlan& p, size_t most) {
  std::vector<std::string> out = old;
  if (p.replace) {
    if (p.find.empty()) return out;
    const std::string f = lower(p.find);
    for (std::string& n : out) {
      const std::string l = lower(n);
      std::string made;
      size_t i = 0, k;
      bool any = false;
      while ((k = l.find(f, i)) != std::string::npos) { made += n.substr(i, k - i) + p.with; i = k + f.size(); any = true; }
      if (!any) continue;
      made = trimmed(made + n.substr(i));
      if (!made.empty()) n = utf8::cut(made, most);
    }
    return out;
  }
  std::string base = trimmed(p.name);
  if (base.empty()) return out;
  if (!p.numbers) { for (std::string& n : out) n = utf8::cut(base, most); return out; }
  int from = 1;
  size_t d = base.size();
  while (d > 0 && std::isdigit((unsigned char)base[d - 1])) --d;
  if (d > 0 && d < base.size() && base.size() - d <= 4 && base[d - 1] == ' ') { from = std::stoi(base.substr(d)); base = trimmed(base.substr(0, d)); }
  for (size_t i = 0; i < out.size(); ++i) {
    const std::string no = " " + std::to_string(from + (int)i);
    out[i] = utf8::cut(base, most - no.size()) + no;  // the number is never what is cut off
  }
  return out;
}

namespace {
struct Named { std::vector<std::string> ids; std::string name; };  // a track, or a clip with its repeats

class RenameBox : public Box {
 public:
  RenameBox(ArrangeScreen* a, bool clips, std::vector<Named> things) : Box(Box::Panel2, kWindowCorner, true), fA(a), fClips(clips), fThings(std::move(things)) {
    question = true;
    padding(14).gap(8).width(320);
    const std::string what = std::to_string(fThings.size()) + (clips ? " clips" : " tracks");
    add<Label>("Rename " + what, 3, Label::Ink, 600);
    View* row = add<View>();
    row->row().gap(6);
    fOne = row->add<Button>("One name", [this] { mode(false); });
    fWord = row->add<Button>("Replace a word", [this] { mode(true); });
    fOne->tip = "All get this name, with a number behind it";
    fWord->tip = "One word is replaced in every name that has it";
    fName = add<TextField>(common(), "Name", 290);
    fNumbers = add<Button>("Numbers behind the name", [this] { fPlan.numbers = !fPlan.numbers; fNumbers->setOn(fPlan.numbers); show(); });
    fNumbers->setOn(true);
    fNumbers->alignSelf(0);
    fNumbers->tip = "Vocal 1, Vocal 2 … A name that ends in a number goes on from there";
    fFind = add<TextField>("", "Find", 290);
    fWith = add<TextField>("", "Replace with (nothing takes it out)", 290);
    fSays = add<Label>("", 1, Label::Lab);
    View* end = add<View>();
    end->row().justify(2).gap(8);
    end->add<Button>("Cancel", [this] { close(); });
    fOk = end->add<Button>("Rename", [this] { done(); });
    fOk->setOn(true);
    for (TextField* f : {fName, fFind, fWith}) {
      f->onChange = [this](const std::string&) { show(); };
      f->onEnter = [this](const std::string&) { done(); };
    }
    layoutMode();
  }
  ~RenameBox() override { clear(); }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { close(); return true; }
    if (e.down && e.key == Key::Tab && fPlan.replace) {  // between the two fields; Tab alone is a key of the arrangement
      TextField* f = fFind->focused() ? fWith : fFind;
      f->focus();
      f->selectAll();
      return true;
    }
    return Box::key(e);
  }
  const std::vector<Named>& things() const { return fThings; }
  void begin() { fName->focus(); fName->selectAll(); show(); }

 private:
  std::string common() const {  // what all names begin with: "Vocal 1", "Vocal 2" suggest "Vocal"
    std::string c = fThings[0].name;
    for (const Named& n : fThings) {
      size_t k = 0;
      while (k < c.size() && k < n.name.size() && c[k] == n.name[k]) ++k;
      while (k > 0 && k < c.size() && ((unsigned char)c[k] & 0xc0) == 0x80) --k;  // a letter stays whole
      c.resize(k);
    }
    while (!c.empty() && (c.back() == ' ' || std::isdigit((unsigned char)c.back()))) c.pop_back();
    return c.size() < 2 ? fThings[0].name : c;
  }
  void mode(bool replace) {
    fPlan.replace = replace;
    layoutMode();
    TextField* f = replace ? fFind : fName;
    f->focus();
    f->selectAll();
    show();
  }
  void layoutMode() {
    fOne->setOn(!fPlan.replace);
    fWord->setOn(fPlan.replace);
    fName->setHidden(fPlan.replace);
    fNumbers->setHidden(fPlan.replace);
    fFind->setHidden(!fPlan.replace);
    fWith->setHidden(!fPlan.replace);
    relayout();
  }
  std::vector<std::string> made() {
    fPlan.name = fName->value();
    fPlan.find = fFind->value();
    fPlan.with = fWith->value();
    std::vector<std::string> old;
    for (const Named& n : fThings) old.push_back(n.name);
    return newNames(old, fPlan);
  }
  void show() {
    const std::vector<std::string> v = made();
    std::map<std::string, std::string> m;
    size_t n = 0;
    std::string first;
    for (size_t i = 0; i < v.size(); ++i) {
      if (v[i] == fThings[i].name) continue;
      if (!n++) first = fThings[i].name + " → " + v[i];
      for (const std::string& id : fThings[i].ids) m[id] = v[i];
    }
    bool has = false;
    for (const Named& t : fThings) has |= !fPlan.find.empty() && lower(t.name).find(lower(fPlan.find)) != std::string::npos;
    fSays->setText(!n ? (!fPlan.replace || fPlan.find.empty() ? "No name changes" : has ? "Now type what stands there instead" : "No name has this word") : n == 1 ? first : std::to_string(n) + " names change: " + first);
    fOk->setEnabled(n > 0);
    put(std::move(m));
  }
  void put(std::map<std::string, std::string> m) {
    if (!View::alive(fA) || m == fA->namePreview) return;
    fA->namePreview = std::move(m);
    fA->headers()->invalidate();
    fA->timeline()->invalidate();
  }
  void clear() { put({}); }
  void close() {
    clear();
    if (window()) window()->closeLayer(this);
  }
  void done() {
    song::Song* S = fA->song();
    const std::vector<std::string> v = made();
    ArrangeScreen* a = fA;
    int n = 0;
    if (S) {
      const size_t steps = S->history().undoSteps().size();
      for (size_t i = 0; i < v.size(); ++i) {
        if (v[i] == fThings[i].name) continue;
        bool any = false;
        for (const std::string& id : fThings[i].ids)
          any |= fClips ? S->editClip(id, "Rename clip", [&](fm::Value& c) { c = fm::objWith(c, fm::key("name"), fm::Value::str(v[i])); return true; })
                        : S->renameTrack(S->trackIndex(id), v[i]);
        n += any;
      }
      if (n) S->squashSince(steps, "Rename " + std::to_string(n) + (fClips ? " clips" : " tracks"));
    }
    if (!n) return;  // nothing to change: the window stays
    close();
    a->edited(false);
  }

  ArrangeScreen* fA;
  bool fClips;
  std::vector<Named> fThings;
  NamePlan fPlan;
  Button *fOne, *fWord, *fNumbers, *fOk;
  TextField *fName, *fFind, *fWith;
  Label* fSays;
};

View* openBox(ArrangeScreen* a, bool clips, std::vector<Named> things) {
  Window* w = a->window();
  if (!w || things.size() < 2) return nullptr;
  a->endNameEdit();
  auto box = std::make_unique<RenameBox>(a, clips, std::move(things));
  RenameBox* b = box.get();
  // the names that change stay in sight: beside the headers for tracks, under the lowest clip for clips
  const SkRect h = a->headers()->winRect();
  float y = h.top() + 40;
  if (clips) {
    const song::Song* S = a->song();
    float low = 0;
    for (const Named& n : b->things()) for (const std::string& id : n.ids) {
      int t, c;
      if (!S->findClip(id, t, c)) continue;
      const SkRect r = a->timeline()->clipWinRect(t, c);
      if (r.top() < h.bottom()) low = std::max(low, r.bottom());
    }
    if (low > 0) y = std::max(h.top() + 8, low + 8);  // the window keeps it on the screen
  }
  w->openLayer(std::move(box), {h.right() + 16, y}, false, true);
  b->begin();
  return b;
}
}  // namespace

std::vector<std::vector<std::string>> clipUnits(ArrangeScreen* a) {
  std::vector<std::vector<std::string>> out;
  const song::Song* S = a->song();
  if (!S) return out;
  for (const song::Track& t : S->tracks) {
    std::vector<const song::Clip*> cs;
    for (const song::Clip& c : t.clips) if (a->sel.count(c.id)) cs.push_back(&c);
    std::stable_sort(cs.begin(), cs.end(), [](auto* x, auto* y) { return x->start < y->start; });
    std::map<int, size_t> chain;
    for (const song::Clip* c : cs) {
      if (c->chain >= 0) {
        if (auto it = chain.find(c->chain); it != chain.end()) { out[it->second].push_back(c->id); continue; }
        chain[c->chain] = out.size();
      }
      out.push_back({c->id});
    }
  }
  return out;
}

View* renameMany(ArrangeScreen* a, bool clips, const std::vector<std::string>& ids) {
  song::Song* S = a->song();
  if (!S) return nullptr;
  std::vector<Named> v;
  for (const std::string& id : ids) {
    int t, c;
    if (clips && S->findClip(id, t, c)) v.push_back({{id}, S->tracks[t].clips[c].name});
    if (!clips && (t = S->trackIndex(id)) >= 0) v.push_back({{id}, S->tracks[t].name});
  }
  return openBox(a, clips, std::move(v));
}

bool renameSelection(ArrangeScreen* a, bool clips) {
  song::Song* S = a->song();
  if (!S) return false;
  std::vector<Named> v;
  if (clips) {
    for (auto& u : clipUnits(a)) {
      int t, c;
      if (S->findClip(u[0], t, c)) v.push_back({u, S->tracks[t].clips[c].name});
    }
  } else {
    for (int t : a->severalTracks(a->selTrack)) v.push_back({{S->tracks[t].id}, S->tracks[t].name});
  }
  return openBox(a, clips, std::move(v)) != nullptr;
}

}  // namespace fn::ui
