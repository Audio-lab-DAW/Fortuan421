#include "core/ui/dial_ruler.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "core/ui/type_value.h"

namespace fn::ui {
namespace {

struct Place { double n = 0, t = 0; bool mark = true; int size = 2; };  // mark = false: only an end of the travel

// the number a read-out says; a name with a number in it ("C3", "1/8", "Soft 40%") is no number
bool saysNumber(const std::string& s, double* out) {
  if (s == "C") { *out = 0; return true; }  // the middle of a pan
  if (s.empty() || (std::isalpha((unsigned char)s[0]) && s.rfind("a = ", 0) != 0)) return false;
  const size_t slash = s.find('/');
  if (slash != std::string::npos && slash + 1 < s.size() && std::isdigit((unsigned char)s[slash + 1])) return false;
  const TypedNumber n = readNumber(s);
  if (!n.ok || std::fabs(n.v) > 1e8) return false;
  *out = n.v;
  return true;
}

// the travel as places whose numbers only grow. A number that is rounded stands for a stretch of the travel: its middle counts,
// and where the stretch begins and ends is looked for more closely (`closer`), or the marks would stand unevenly
bool readTravel(const std::function<std::string(float)>& format, int N, bool closer, std::vector<Place>& out) {
  int from = -1, last = -1;
  double now = 0, begins = 0;
  auto close = [&](double ends) {
    if (from >= 0) out.push_back({now, from == 0 ? 0 : last == N ? 1 : from == last ? (double)from / N : (begins + ends) / 2});
  };
  bool names = false;
  for (int i = 0; i <= N; ++i) {
    double n;
    if (!saysNumber(format((float)i / N), &n)) { names = names || from >= 0; continue; }  // "off" and "infinite" stand at the ends
    if (names) return false;
    if (from < 0 || n != now) {
      double l = (double)last / N, h = (double)i / N;
      if (from < 0) l = h;
      for (int k = 0; closer && from >= 0 && last > from && k < 6; ++k) {
        const double m = (l + h) / 2;
        double q;
        (saysNumber(format((float)m), &q) && q == now ? l : h) = m;
      }
      close((l + h) / 2);
      begins = (l + h) / 2;
      from = i;
      now = n;
    }
    last = i;
  }
  close((double)last / N);
  if (out.size() < 2) return false;
  if (out.front().n > out.back().n) std::reverse(out.begin(), out.end());
  for (size_t i = 1; i < out.size(); ++i) if (out[i].n <= out[i - 1].n) return false;
  return true;
}

bool multiple(double n, double step) { return std::fabs(n / step - std::round(n / step)) < 1e-6; }

}  // namespace

std::vector<RulerMark> rulerMarks(const std::function<std::string(float)>& format, int steps, float points, bool fine, int samples) {
  std::vector<Place> travel;
  if (!format || !readTravel(format, steps > 1 ? steps - 1 : samples, steps < 2, travel)) travel = {{0, 0}, {steps > 1 ? steps - 1.0 : 100.0, 1}};
  const double closest = fine ? 2.5 : 4, longFrom = fine ? 16 : 10;  // points between two marks: at least; and for long ones
  double unit = steps > 1 ? 1 : 0;                                   // no mark finer than what the dial can say
  if (travel.size() > 2) {
    unit = 1e300;
    for (size_t i = 1; i < travel.size(); ++i) unit = std::min(unit, travel[i].n - travel[i - 1].n);
  }
  auto placeOf = [&](double n) {
    size_t i = 1;
    while (i + 1 < travel.size() && travel[i].n < n) ++i;
    const Place &a = travel[i - 1], &b = travel[i];
    return a.t + (b.t - a.t) * std::clamp((n - a.n) / (b.n - a.n), 0.0, 1.0);
  };

  // From the coarsest round step to the finest, each gap between two marks is divided as a whole or not at all, so a mark keeps
  // its place and its length while the ruler goes by.
  std::vector<Place> marks = {travel.front(), travel.back()};
  marks.front().mark = marks.back().mark = false;
  if (marks[0].n > 0) {  // over several tens (10, 100, 1000) these come first, as on a log ruler
    std::vector<Place> tens;
    for (double n = std::pow(10, std::ceil(std::log10(marks[0].n) - 1e-9)); n <= marks[1].n * (1 + 1e-9); n *= 10) tens.push_back({n, placeOf(n)});
    bool apart = tens.size() > 1;
    for (size_t i = 1; i < tens.size(); ++i) apart = apart && std::fabs(tens[i].t - tens[i - 1].t) * points >= longFrom;
    if (apart) marks.insert(marks.begin() + 1, tens.begin(), tens.end());
  }
  const double most = std::max(std::fabs(travel.front().n), std::fabs(travel.back().n));
  const int top = (int)std::ceil(std::log10(std::max(most, 1e-6)) - 1e-9);
  for (int e = top; e > top - 7; --e) {
    for (double part : {1.0, 0.5, 0.2}) {
      const double step = std::pow(10, e) * part;
      if (step < unit * (1 - 1e-6)) continue;
      std::vector<Place> next = {marks.front()};
      for (size_t i = 1; i < marks.size(); ++i) {
        const Place a = marks[i - 1], b = marks[i];
        const bool wide = a.n > 0 ? b.n >= 5 * a.n * (1 - 1e-9) : b.n < 0 && a.n <= 5 * b.n * (1 - 1e-9);  // a log scale: 1, 2, 5, 10
        auto fits = [&](const Place& p) { return part == 1 || wide || multiple(p.n, step) || (!p.mark && part == 0.5); };
        std::vector<Place> in;
        if (fits(a) && fits(b) && (b.n - a.n) / step <= 200) {
          for (double q = std::ceil(a.n / step - 1e-6); q * step <= b.n + step * 1e-6; ++q) {
            const double n = q == 0 ? 0 : q * step;
            if ((a.mark && n <= a.n + step * 1e-6) || (b.mark && n >= b.n - step * 1e-6)) continue;
            in.push_back({n, placeOf(n)});
          }
          auto room = [&] {
            double least = 1e9;
            const Place* before = a.mark ? &a : nullptr;
            for (const Place& p : in) {
              if (before) least = std::min(least, std::fabs(p.t - before->t) * points);
              before = &p;
            }
            return before && b.mark ? std::min(least, std::fabs(b.t - before->t) * points) : least;
          };
          double least = room();
          if (least < closest && wide && part == 0.2 && in.size() > 1) { in.resize(1); least = room(); }  // 1, 2, 5, 10 without the 4
          if (least < closest) in.clear();
          for (Place& p : in) p.size = least >= longFrom ? 2 : least >= longFrom / 2 ? 1 : 0;
        }
        next.insert(next.end(), in.begin(), in.end());
        next.push_back(b);
      }
      marks = std::move(next);
    }
  }
  std::vector<RulerMark> out;
  for (const Place& p : marks) if (p.mark) out.push_back({(float)p.t, p.n, p.size});
  return out;
}

}  // namespace fn::ui
