// Fortuan Native: typing a value (see type_value.h).
#include "core/ui/type_value.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "core/ui/widgets.h"

namespace fn::ui {
namespace {
std::string plain(const std::string& s) {  // small letters, no spaces, the real minus sign as "-"
  std::string o;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s.compare(i, 3, "\xE2\x88\x92") == 0) { o += '-'; i += 2; continue; }
    if (s[i] == ' ') continue;
    o += s[i] == ',' ? '.' : (char)std::tolower((unsigned char)s[i]);
  }
  return o;
}

class TypeField : public TextField {
 public:
  TypeField(const View* over, const std::string& t, float w, std::function<void(const std::string&)> done)
      : TextField(t, "", w), over(over), fDone(std::move(done)) {
    height(20);
    onEnter = [this](const std::string&) { end(true); };
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { end(false); return true; }
    if (e.down && e.key == Key::Tab) { end(true); return true; }
    return TextField::key(e);
  }
  void focusChanged() override {
    TextField::focusChanged();
    if (focused()) fHad = true;
    else if (fHad) end(true);
  }
  const View* over;

 private:
  void end(bool keep) {
    if (fEnded) return;
    fEnded = true;
    const std::string was = fWas, now = value();
    auto done = std::move(fDone);
    const bool alive = View::alive(over);
    if (window()) window()->closeLayer(this);  // (this is gone after it)
    if (keep && alive && done && now != was) done(now);
  }
  std::function<void(const std::string&)> fDone;
  std::string fWas = value();
  bool fHad = false, fEnded = false;
};
TypeField* gField = nullptr;
}  // namespace

TypedNumber readNumber(const std::string& text) {
  TypedNumber n;
  const std::string s = plain(text);
  if (s.find("inf") != std::string::npos) { n.ok = true; n.v = s[0] == '-' ? -1e9 : 1e9; return n; }
  size_t i = 0;
  while (i < s.size() && !std::isdigit((unsigned char)s[i]) && !(s[i] == '.' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]))) ++i;
  if (i >= s.size()) return n;
  char* end = nullptr;
  n.v = std::strtod(s.c_str() + i, &end);
  n.ok = true;
  if (i && s[i - 1] == '-') n.v = -n.v;
  const std::string before = s.substr(0, i);
  n.unit = std::string(end);
  if (before == "l" || n.unit == "l" || n.unit == "left" || n.unit == "mleft") n.v = -n.v;  // a pan: left is less
  if (before == "l" || before == "r" || n.unit == "l" || n.unit == "r") n.unit.clear();
  if (n.unit == "k" || n.unit == "khz") { n.v *= 1000; n.unit = "hz"; }
  else if (n.unit == "s" || n.unit == "sec") { n.v *= 1000; n.unit = "ms"; }
  else if (n.unit == "h") n.unit = "hz";
  return n;
}

bool valueFromText(const std::string& typed, const std::function<std::string(float)>& format, float now, int steps, float* out) {
  const std::string want = plain(typed);
  if (want.empty() || !format) return false;
  const int N = steps > 1 ? steps - 1 : 400;
  auto at = [&](int i) { return (float)i / N; };
  std::vector<std::string> said((size_t)N + 1);
  for (int i = 0; i <= N; ++i) said[(size_t)i] = plain(format(at(i)));
  // the very words: a name, a note value, "c"
  int a = -1, b = -1;
  for (int i = 0; i <= N; ++i) if (said[(size_t)i] == want) { if (a < 0) a = i; b = i; }
  if (a >= 0) { *out = at((a + b) / 2); return true; }
  TypedNumber t = readNumber(typed);
  if (!t.ok) {  // the beginning of a name
    for (int i = 0; i <= N; ++i) if (said[(size_t)i].compare(0, want.size(), want) == 0) { *out = at(i); return true; }
    return false;
  }
  auto num = [&](const std::string& s) { return s == "c" || s == "off" || s == "middle" ? TypedNumber{true, 0, ""} : readNumber(s); };
  std::vector<double> v;
  bool all = true, percent = false;
  double lo = 1e300, hi = -1e300;
  std::string unit;
  for (const std::string& s : said) {
    const TypedNumber n = num(s);
    all = all && n.ok;
    v.push_back(n.ok ? n.v : NAN);
    if (n.ok && std::fabs(n.v) < 1e8) { lo = std::min(lo, n.v); hi = std::max(hi, n.v); }
    if (n.ok && unit.empty()) unit = n.unit;
    percent = percent || n.unit.find('%') != std::string::npos;
  }
  if (lo > hi) return false;
  if (t.unit == "%" && !percent) { *out = std::clamp((float)(t.v / 100), 0.f, 1.f); return true; }  // so far along its travel
  if (t.unit.empty()) {  // a bare number is meant in the unit that stands there, unless only the plain one fits
    const std::string s = plain(format(now));
    const TypedNumber here = num(s);
    const bool big = here.ok && ((here.unit == "hz" && s.find("k") != std::string::npos) || (here.unit == "ms" && s.find("ms") == std::string::npos));
    if (big && t.v * 1000 <= hi * 1.0001) t.v *= 1000;
  }
  // the place that is nearest; between two places it is looked for more closely
  int best = -1;
  for (int i = 0; i <= N; ++i) if (!std::isnan(v[(size_t)i]) && (best < 0 || std::fabs(v[(size_t)i] - t.v) < std::fabs(v[(size_t)best] - t.v))) best = i;
  if (best < 0) return false;
  *out = at(best);
  if (steps > 1 || !all) return true;
  int last = best;  // a number that is rounded stands for more than one place
  while (last < N && v[(size_t)last + 1] == v[(size_t)best]) ++last;
  const int i0 = std::max(0, best - 1), i1 = std::min(N, last + 1);
  const bool up = v[(size_t)i1] >= v[(size_t)i0];
  auto edge = [&](bool past) {  // where the numbers reach it (past: go beyond it): the middle of the two is where it stands
    float l = at(i0), r = at(i1);
    for (int k = 0; k < 24; ++k) {
      const float m = (l + r) / 2;
      const double n = num(plain(format(m))).v;
      const bool over = up ? (past ? n > t.v + 1e-9 : n >= t.v - 1e-9) : (past ? n < t.v - 1e-9 : n <= t.v + 1e-9);
      (over ? r : l) = m;
    }
    return (l + r) / 2;
  };
  const float mid = (edge(false) + edge(true)) / 2;
  if (std::fabs(num(plain(format(mid))).v - t.v) <= std::fabs(v[(size_t)best] - t.v)) *out = mid;
  return true;
}

void typeOver(View* v, const SkRect& r, const std::string& text, std::function<void(const std::string&)> done) {
  if (!v || !v->window()) return;
  const SkRect w = v->winRect();
  const float wide = std::max(58.f, r.width() + 14);
  auto f = std::make_unique<TypeField>(v, text, wide, std::move(done));
  gField = static_cast<TypeField*>(v->window()->openLayer(std::move(f), {w.left() + r.centerX() - wide / 2, w.top() + r.centerY() - 10}, false, false));
  gField->focus();
  gField->selectAll();
}
bool typingOver(const View* v) { return View::alive(gField) && gField->window() && gField->over == v; }

}  // namespace fn::ui
