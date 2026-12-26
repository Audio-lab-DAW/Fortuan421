// Fortuan Native: the question before a song with unsaved work closes, and the window with the songs that were not saved
// (Ilja, 26 Dec 2026). The answer never decides whether work survives, only where it goes: Save writes the song's own file,
// Don't save puts it into File > Unsaved songs for 30 days (song_keep.cpp), Cancel leaves everything open. The copy is
// written before the question is shown, so a power cut while it waits loses nothing either.
#include <algorithm>
#include <filesystem>

#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "core/ui/win_tab.h"
#include "files/files.h"

namespace fn {
namespace {
bool is421(const std::string& p) { return p.size() >= 4 && p.compare(p.size() - 4, 4, ".421") == 0; }

class UnsavedWindow : public ui::Box {
 public:
  UnsavedWindow() : Box(Box::Panel2, 8, true) {
    width(460).padding(14).gap(8);
    outset = 14;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  std::string describe() const override { return "Unsaved songs"; }
};
}  // namespace

bool AppCore::asksToSave() const { return askToSave && fFrame->prefs.flag("project.askSave"); }

int AppCore::tabAt(int uid) const {
  for (size_t i = 0; i < fTabs.size(); ++i) if (fTabs[i].uid == uid) return (int)i;
  return -1;
}

std::vector<int> AppCore::unsavedTabs() {
  std::vector<int> out;
  if (fNoSong) return out;
  noteTab();
  for (size_t i = 0; i < fTabs.size(); ++i) {
    const song::Song* s = (int)i == fTab ? fArr->song() : fTabs[i].song.get();
    if (s ? s->dirty() && !(s->empty() && s->path.empty()) : fTabs[i].dirty) out.push_back(fTabs[i].uid);
  }
  return out;
}

void AppCore::askSave(std::vector<int> uids, std::function<void(bool saved)> then) {
  if (fSaveAsk && fUi.hasLayer(fSaveAsk)) return fHost.toFront();  // one question at a time
  std::string names, one;
  for (int uid : uids) {
    const int i = tabAt(uid);
    if (i < 0) continue;
    song::Song* s = i == fTab ? fArr->song() : fTabs[(size_t)i].song.get();
    if (s && !fArr->playing()) keepSong(*s);  // (while it plays, once it is answered: writing a big song takes a moment)
    one = tabName(i);
    names += "• " + one + "\n";
  }
  const bool many = uids.size() > 1;
  fHost.toFront();
  fSaveAsk = ui::openDialog(fUi, many ? "Save " + std::to_string(uids.size()) + " songs?" : "Save “" + one + "”?",
                            (many ? names : "") + std::string("Not saved? Find ") + (many ? "them" : "it") + " for 30 days in File > Unsaved songs", {"Cancel", "Don't save", many ? "Save all" : "Save"},
                            [this, uids, then](int answer) {
                              fSaveAsk = nullptr;
                              if (answer == 1) putAway(uids, then);
                              if (answer != 2) return;
                              const int back = fTabs.empty() ? 0 : fTabs[(size_t)fTab].uid;
                              saveTabs(uids, back, then);
                            });
}

// one after the other, each on screen (a new song asks where it goes); a cancelled file dialog or an error ends it there, and everything stays open
void AppCore::saveTabs(std::vector<int> uids, int back, std::function<void(bool saved)> then) {
  while (!uids.empty()) {
    const int i = tabAt(uids.front());
    uids.erase(uids.begin());
    if (i < 0) continue;
    if (!switchTab(i)) return;
    if (fArr->playing()) fArr->stop();
    settlePlugs();
    song::Song* s = fArr->song();
    if (!s->dirty()) continue;
    if (!is421(s->path)) {
      fFiles2->saveAs([this, uids, back, then](bool ok) {
        showTabs();
        if (ok) saveTabs(uids, back, then);
      });
      return;
    }
    if (!fArr->save()) return;
  }
  if (const int i = tabAt(back); i >= 0) switchTab(i);
  showTabs();
  then(true);
}

void AppCore::putAway(const std::vector<int>& uids, std::function<void(bool saved)> then) {
  if (fArr->playing()) fArr->stop();
  bool ok = writeLiveTakes();
  for (int uid : uids)
    if (const int i = tabAt(uid); i >= 0)
      if (song::Song* s = i == fTab ? fArr->song() : fTabs[(size_t)i].song.get()) ok = keepSong(*s) && ok;
  if (ok) return then(false);
  ui::openDialog(fUi, "No copy could be written", "Close now and the unsaved changes are gone for good", {"Close anyway", "Cancel"}, [this, then](int answer) {
    if (answer != 0) return;
    fLetGo = true;
    then(false);
    fLetGo = false;
  });
}

void AppCore::openUnsaved() {
  sweepKept();
  auto box = std::make_unique<UnsavedWindow>();
  UnsavedWindow* b = box.get();
  ui::addFloatPill(b, "Unsaved songs");
  const std::vector<Unsaved> all = unsavedSongs();
  b->add<ui::Label>("Songs closed without saving stay 30 days", 1, ui::Label::Mut);
  ui::Label* none = b->add<ui::Label>("Nothing here", 2, ui::Label::Lab);
  none->setHidden(!all.empty());
  ui::View* list = b;
  if (all.size() > 7) {
    auto* sv = b->add<ui::ScrollView>();
    sv->height(330);
    list = sv->content()->add<ui::View>();
    list->gap(8);
  }
  auto left = std::make_shared<int>((int)all.size());
  for (const Unsaved& u : all) {
    ui::View* row = list->add<ui::View>();
    row->row().alignItems(1).gap(8);
    ui::View* text = row->add<ui::View>();
    text->gap(1).grow().shrink(1);
    text->add<ui::Label>(u.name, 2, ui::Label::Ink, 600)->lines(1);
    const int days = std::max(1, u.days);
    text->add<ui::Label>(u.when + (u.info.empty() ? "" : "  ·  " + u.info) + "  ·  " + std::to_string(days) + (days == 1 ? " day left" : " days left"), 1, ui::Label::Mut)->lines(1);
    row->add<ui::Button>("Open", [this, b, f = u.file] {
      if (openKept(f) && fUi.hasLayer(b)) fUi.closeLayer(b);
    });
    auto* del = row->add<ui::Button>("Delete", [this, row, none, left, f = u.file] {
      if (!fHost.moveToTrash(f)) { fUi.notify("The song could not be moved to the Trash", 2); return; }
      forgetKept(f);
      row->setHidden(true);
      none->setHidden(--*left > 0);
    });
    del->tip = "Move to Trash";
  }
  fUi.openLayer(std::move(box), {0, 0}, true);
}

}  // namespace fn
