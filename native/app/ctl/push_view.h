// Fortuan Native: the Push window (Ilja, 25 Dec 2026: "an accommodating window that shows the appropriate information regarding the
// Push", "help you navigate and see what you're doing", the tutorial and your own live setup inside it; docs/native-ui/push.md).
// Top: where the Push is, what is switched on, and the sixteen pages to go to. Left: the Push as it stands now, every pad, light and
// letter, to click like the real one. Right, one of three pages: Now (what the control in the hand does), Learn, Live setup.
// Nothing here has a clock of its own: it draws again when the Push's lights or its display changed (Hub::pushPaint).
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "core/ui/widgets.h"
#include "ctl/push_pics.h"

namespace fn::ctl {

class Controllers;
class Hub;
class Push1;
class PushLearn;
class PushPicture;

// one of the pads' pictures, as it stands when it is on
class PicView : public ui::View {
 public:
  PicView(pic::Id p, float size);
  void set(pic::Id p, float k = 1) { if (p != fP || k != fK) { fP = p; fK = k; invalidate(); } }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  static void draw(SkCanvas* c, const SkRect& r, pic::Id p, float k = 1, float dark = 1);

 private:
  pic::Id fP;
  float fK = 1;
};

class PushWhere;
class PushNow;
class PushLearnPage;

class PushView : public ui::Box {
 public:
  static constexpr float kSide = 330;  // the page at the right
  enum Page { Now, Learn, Live };
  explicit PushView(Controllers& c);
  ~PushView() override;
  std::string describe() const override { return "Push 1"; }
  void wake(double now) override;
  void hubChanged();                // a Push came or went
  void showPage(Page p);
  Page page() const;
  void learn(const std::string& id);  // starts a lesson, "" = the next one
  void go(pic::Id page);            // as a click on its picture
  void touched(const std::string& control);  // the page Now shows this one
  PushPicture* picture() const { return fPic; }
  PushLearn& lessons() { return *fLearn; }
  Hub& hub();
  Controllers& controllers() { return fC; }

 private:
  void build();
  void addLive();                   // the app hands its page over after the first window may have opened
  void sync();                      // something on the Push changed
  void stay();                      // a page chosen here, or a lesson, may open the Mixer: this window stays over it
  Controllers& fC;
  std::unique_ptr<PushLearn> fLearn;
  PushWhere* fWhere = nullptr;
  PushPicture* fPic = nullptr;
  PushNow* fNow = nullptr;
  PushLearnPage* fLessons = nullptr;
  ui::Tabs* fTabs = nullptr;
  ui::View* fLive = nullptr;
  ui::View* fNone = nullptr;        // no Push is on
  bool fStale = false;
  int fMine = 0;                    // a page was chosen in this window: looks left for the Mixer coming over it
  double fLearnAt = -1, fTouchT = -1;
};

// parts of the picture the Push editor shows too
SkColor pushButtonColor(int cc, uint8_t v);
void paintPushScreen(SkCanvas* c, const SkRect& lcd, const Push1* push, const ui::Ctx& x);

// Opens the Push window as a floating layer (once); returns it.
PushView* openPushWindow(Controllers& c);
PushView* pushWindow(ui::Window& w);  // the open one, or null

}  // namespace fn::ctl
