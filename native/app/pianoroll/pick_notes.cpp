#include "pianoroll/pick_notes.h"

#include <algorithm>
#include <cmath>

namespace fn::pr {

namespace {
constexpr double kTogether = 1 / 16.0;  // beats: notes this close start together (a played chord)
}

std::vector<int> pickNotes(const std::vector<Note>& ns, const std::vector<int>& from, PickBy by, double v, const std::function<bool(double)>& onBeat) {
  std::vector<int> out, ix = from;
  std::stable_sort(ix.begin(), ix.end(), [&](int a, int b) { return ns[(size_t)a].s < ns[(size_t)b].s; });
  switch (by) {
    case PickBy::Top:
    case PickBy::Low: {
      const int up = by == PickBy::Top ? 1 : -1;
      double longest = 0;
      for (int i : ix) longest = std::max(longest, ns[(size_t)i].l);
      for (size_t k = 0; k < ix.size(); ++k) {
        const Note& n = ns[(size_t)ix[k]];
        bool edge = true;
        auto beats = [&](const Note& o) {  // it sounds, or starts together with n, on the other side of it
          const bool with = std::fabs(o.s - n.s) <= kTogether, over = o.s < n.s && o.s + o.l > n.s + kTogether;
          return (with || over) && (o.p - n.p) * up > 0;
        };
        for (size_t j = k; edge && j-- > 0 && ns[(size_t)ix[j]].s + longest > n.s - kTogether;) edge = !beats(ns[(size_t)ix[j]]);
        for (size_t j = k + 1; edge && j < ix.size() && ns[(size_t)ix[j]].s <= n.s + kTogether; ++j) edge = !beats(ns[(size_t)ix[j]]);
        if (edge) out.push_back(ix[k]);
      }
      break;
    }
    case PickBy::Second: {
      int k = -1;
      double at = -1e9;
      for (int i : ix) {
        if (ns[(size_t)i].s - at > kTogether) { ++k; at = ns[(size_t)i].s; }
        if (k % 2) out.push_back(i);
      }
      break;
    }
    case PickBy::Louder: {
      if (v < 0) {
        v = 0;
        for (int i : ix) v += ns[(size_t)i].v / (double)ix.size();
      }
      for (int i : ix) if (ns[(size_t)i].v > v + 0.002) out.push_back(i);
      break;
    }
    case PickBy::OffBeats:
      for (int i : ix) if (onBeat && !onBeat(ns[(size_t)i].s)) out.push_back(i);
      break;
    case PickBy::SamePitch: {
      bool on[128] = {};
      for (int i : ix) on[std::clamp(ns[(size_t)i].p, 0, 127)] = true;
      for (size_t i = 0; i < ns.size(); ++i) if (on[std::clamp(ns[i].p, 0, 127)]) out.push_back((int)i);
      break;
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace fn::pr
