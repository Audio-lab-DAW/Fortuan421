// Fortuan Native: the page Live setup of the Push window (Ilja, 25 Dec 2026: "in that window, you should also be able to pre-build
// your songs, pick macro dials that you want. So be able to build your own live setup in that window"; docs/native-ui/push.md).
// Three things under each other, in the order one prepares a show: the songs of the set, the parts of the song on screen, and the
// eight dials of the chosen part, which are the eight dials over the Push's display while Live is on. It holds nothing itself: the
// set is core/set_list.h, the parts and their macros are the song's, so the Set list and the Stage window show the same.
#pragma once
#include <memory>

#include "core/ui/widgets.h"

namespace fn {
class AppCore;
namespace ui { class ArrangeScreen; }

class LiveSetup : public ui::View {
 public:
  explicit LiveSetup(AppCore& a);
  ~LiveSetup() override;
  std::string describe() const override { return "live setup page"; }
  void wake(double now) override;
  void sync();
  int part() const;                      // whose dials show: the chosen one, else the one that plays or stands under the cursor
  void choose(const std::string& id);
  // a whole song ahead: its parts in a row, empty. In an empty song they are the song, else they stand beside it. One undo step
  struct Form { const char* name; const char* says; std::vector<std::pair<const char*, int>> parts; };  // name, bars
  static const std::vector<Form>& forms();
  void build(const Form& f);
  // tests
  ui::Dial* dial(int m) const { return fDials[(size_t)m]; }
  ui::Button* mapButton(int m) const { return fMaps[(size_t)m]; }
  View* songs() const { return fSongs; }
  View* parts() const { return fParts; }

 private:
  void sets(SkPoint at);
  AppCore& fA;
  ui::ArrangeScreen* fArr;               // only to say goodbye
  ui::ScrollView* fScroll = nullptr;
  ui::Button *fSet = nullptr, *fLive = nullptr, *fAddPart = nullptr;
  View *fSongs = nullptr, *fParts = nullptr;
  ui::Label *fOf = nullptr, *fNoParts = nullptr, *fNoSongs = nullptr, *fNoDials = nullptr;
  View* fDialBox = nullptr;
  ui::Dial* fDials[8] = {};
  ui::Button* fMaps[8] = {};
  std::string fPart;
  bool fStale = false;
};

std::unique_ptr<ui::View> makeLiveSetup(AppCore& a);

}  // namespace fn
