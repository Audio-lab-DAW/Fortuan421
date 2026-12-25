#include "frame/notices.h"

#include <algorithm>
#include <cctype>

#include "core/ui/notice_heard.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

static std::string onceKey(const std::string& t) {
  std::string k;
  for (char c : t) if (!std::isdigit((unsigned char)c)) k += (char)std::tolower((unsigned char)c);
  return k;
}

bool Notices::post(const std::string& text, int kind, Mode m) {
  std::string level = fPrefs.text("general.notifications");
  bool show = true;
  if (m == Quiet) show = false;
  else if (m == Once) {
    std::string k = onceKey(text);
    show = std::find(fSeen.begin(), fSeen.end(), k) == fSeen.end();
    if (show) fSeen.push_back(k);
  }
  if (m != Loud) {
    if (level == "off") show = false;
    else if (level == "important" && kind < 2) show = false;
  }
  if (kind >= 3) show = true;  // errors are never hidden
  fHist.insert(fHist.begin(), {text, kind, show, fWin.now()});
  if (fHist.size() > 100) fHist.pop_back();
  if (show) {
    fWin.notify(text, kind);
    if (announce) announce(text);
  } else {
    ++fUnread;
  }
  return show;
}

namespace {
class BellView : public Box {
 public:
  BellView(Notices& n) : Box(Box::Panel2, 8, true) {
    width(380).padding(12).gap(6);
    outset = 14;
    View* top = add<View>();
    top->row().alignItems(1);
    top->add<Label>("Notifications", 3, Label::Ink, 600);
    top->add<View>()->grow();
    top->add<Button>("Clear", [this, &n] { n.clear(); window()->closeLayer(this); });
    ScrollView* sv = add<ScrollView>();
    sv->height(260);
    View* c = sv->content();
    c->gap(4);
    if (n.history().empty()) c->add<Label>("Nothing yet", 2, Label::Mut);
    for (auto& e : n.history()) {
      auto* l = c->add<Label>((e.kind >= 3 ? "⚠ " : e.kind == 2 ? "• " : "") + e.text, 2, e.shown ? Label::Ink : Label::Lab);
      l->lines(3);
    }
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};
}  // namespace

void Notices::heard(const std::string& text, int kind) {
  if (kind < 2) return;
  if (kind >= kMustSee) fUrgent = true;
  if (!fHist.empty() && fHist.front().text == text && fHist.front().time == fWin.now()) return;  // post() has put it there
  fHist.insert(fHist.begin(), {text, kind, true, fWin.now()});
  if (fHist.size() > 100) fHist.pop_back();
}

View* Notices::openList(SkPoint at) {
  fUnread = 0;
  fUrgent = false;
  if (at.isZero()) at = {fWin.size().width(), 28};  // under the bell, at the right end of the top bar
  return fWin.openLayer(std::make_unique<BellView>(*this), at, false, true);
}

// ---- accessibility

static void walk(View* v, std::vector<AccessNode>& out, bool modal) {
  if (v->hidden()) return;
  std::string d = v->describe();
  if (!d.empty() || v->canFocus()) {
    AccessNode n;
    n.label = d;
    n.focusable = v->canFocus() && v->enabled();
    n.focused = v->focused();
    n.modal = modal;
    n.rect = v->winRect();
    out.push_back(std::move(n));
  }
  for (auto& k : v->children()) walk(k.get(), out, modal);
}

std::vector<AccessNode> accessTree(Window& w) {
  std::vector<AccessNode> out;
  auto layers = w.layers();
  bool modalOpen = false;
  for (View* l : layers) if (l != w.topLayer()) {}
  // what is under an open layer is reported after it (a screen reader reads the top layer first)
  for (size_t i = layers.size(); i-- > 0;) walk(layers[i], out, true);
  if (w.root()) walk(w.root(), out, false);
  (void)modalOpen;
  return out;
}

int focusableCount(Window& w) {
  int n = 0;
  for (auto& a : accessTree(w)) n += a.focusable;
  return n;
}

}  // namespace fn::frame
