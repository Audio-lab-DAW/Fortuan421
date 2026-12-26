// Fortuan Native: press again to close (Ilja, 26 Dec 2026: "when you press the assistant button and the assistant shows up, you
// should be able to press it again and hide the assistant again"). The window remembers which command opened each layer;
// frame::Registry::tap() asks here before it runs the command once more.
#include "core/ui/view.h"
#include "core/ui/win_tab.h"

namespace fn::ui {

void Window::raise(View* v) {
  asked = v;
  raiseLayer(v);
}

void Window::setBy(View* v, const std::string& by) {
  Layer* l = layerOf(v);
  if (!l || l->by == by) return;
  l->by = by;
  if (onBy) onBy();
}

std::string Window::byOf(const View* v) const {
  for (auto& l : fLayers) if (l.v.get() == v) return l.by;
  return "";
}

View* Window::openedBy(const std::string& by) const {
  if (by.empty()) return nullptr;
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it) if (it->by == by) return it->v.get();
  return nullptr;
}

bool Window::shut(View* v) {
  if (!hasLayer(v)) return true;
  if (WinTab* t = winTabOf(v)) t->close();  // what its X does: some windows have something to put away first
  else {
    KeyEvent esc;
    esc.down = true;
    esc.key = Key::Escape;
    if (!v->key(esc) && hasLayer(v)) closeLayer(v);
  }
  return !hasLayer(v);
}

bool Window::again(View* v) {
  if (!v || !hasLayer(v) || behindOver(v)) return false;
  return shut(v);
}

bool Window::againModal(SkPoint p) {
  View* top = topLayer();
  Layer* l = top ? layerOf(top) : nullptr;
  if (!l || !l->modal || (top->question && !(View::alive(fFocus) && fFocus->typing())) || !l->opener || !View::alive(l->opener)) return false;
  const View* at = viewAt(p);
  if (at && (at != top || top->winRect().width() < size().width() - 2)) return false;  // the dialog itself lies there
  View* o = l->opener;
  if (o->window() != this || !o->winArea().contains(p.x(), p.y())) return false;
  bool there = false;
  for (View* v = viewUnder(p, top); v; v = v->parent()) there |= v == o;
  if (!there) return false;
  return shut(top);
}

}  // namespace fn::ui
