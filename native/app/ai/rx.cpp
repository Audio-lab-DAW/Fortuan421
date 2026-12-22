// Fortuan Native: the small pattern matcher (rx.h). A backtracking matcher over a parsed tree.
#include "ai/rx.h"

#include <bitset>
#include <cctype>
#include <functional>
#include <unordered_map>

namespace fn::ai {
namespace {

struct Node {
  enum Kind { Set, Begin, End, Word, Group, Ahead, Repeat } kind = Set;
  std::bitset<256> set;                 // Set: the characters it takes
  std::vector<std::vector<Node>> alts;  // Group, Ahead: the alternatives; Repeat: alts[0] = the one node repeated
  int cap = 0, lo = 0, hi = 0;          // Group: its number (0 = not kept); Repeat: how often (hi < 0 = no end)
  bool lazy = false, neg = false;       // Repeat: as few as possible; Word, Ahead: negated
};
using Seq = std::vector<Node>;

struct Parser {
  const char* p;
  int caps = 0;

  static void cls(char c, std::bitset<256>& out) {
    std::bitset<256> b;
    const char l = (char)std::tolower((unsigned char)c);
    for (int i = 0; i < 256; ++i)
      if (l == 'd' ? std::isdigit(i) && i < 128 : l == 's' ? std::isspace(i) && i < 128 : (std::isalnum(i) && i < 128) || i == '_') b.set((size_t)i);
    out |= c == l ? b : ~b;
  }
  std::vector<Seq> alternatives() {
    std::vector<Seq> a(1);
    while (*p && *p != ')') {
      if (*p == '|') { ++p; a.emplace_back(); continue; }
      Node n = atom();
      quantify(n);
      a.back().push_back(std::move(n));
    }
    return a;
  }
  Node atom() {
    Node n;
    const char c = *p++;
    if (c == '(') {
      n.kind = Node::Group;
      if (p[0] == '?') {
        if (p[1] != ':') { n.kind = Node::Ahead; n.neg = p[1] == '!'; }
        p += 2;
      } else n.cap = ++caps;
      n.alts = alternatives();
      if (*p == ')') ++p;
    } else if (c == '^') n.kind = Node::Begin;
    else if (c == '$') n.kind = Node::End;
    else if (c == '.') n.set.set();
    else if (c == '\\') {
      const char e = *p++;
      if (e == 'b' || e == 'B') { n.kind = Node::Word; n.neg = e == 'B'; }
      else if (std::string("dDsSwW").find(e) != std::string::npos) cls(e, n.set);
      else n.set.set((unsigned char)e);
    } else if (c == '[') {
      const bool neg = *p == '^';
      if (neg) ++p;
      while (*p && *p != ']') {
        unsigned char a = (unsigned char)*p++;
        if (a == '\\') {
          a = (unsigned char)*p++;
          if (std::string("dDsSwW").find((char)a) != std::string::npos) { cls((char)a, n.set); continue; }
        }
        if (*p == '-' && p[1] && p[1] != ']') { for (int i = a; i <= (unsigned char)p[1]; ++i) n.set.set((size_t)i); p += 2; }
        else n.set.set(a);
      }
      if (*p) ++p;
      if (neg) n.set = ~n.set;
    } else n.set.set((unsigned char)c);
    return n;
  }
  void quantify(Node& n) {
    int lo, hi;
    if (*p == '?') { lo = 0; hi = 1; ++p; }
    else if (*p == '*') { lo = 0; hi = -1; ++p; }
    else if (*p == '+') { lo = 1; hi = -1; ++p; }
    else if (*p == '{') {
      auto num = [&] { int v = 0; while (std::isdigit((unsigned char)*p)) v = v * 10 + (*p++ - '0'); return v; };
      ++p;
      lo = hi = num();
      if (*p == ',') { ++p; hi = *p == '}' ? -1 : num(); }
      if (*p) ++p;
    } else return;
    Node r;
    r.kind = Node::Repeat;
    r.lo = lo;
    r.hi = hi;
    if (*p == '?') { r.lazy = true; ++p; }
    r.alts = {{std::move(n)}};
    n = std::move(r);
  }
};

struct Pattern { std::vector<Seq> alts; int caps = 0; };

struct Matcher {
  const std::string& s;
  std::vector<std::pair<int, int>> cap;
  using Next = std::function<bool(int)>;

  bool word(int i) const { return i >= 0 && i < (int)s.size() && (std::isalnum((unsigned char)s[(size_t)i]) || s[(size_t)i] == '_'); }

  bool seq(const Seq& q, size_t i, int at, const Next& next) {
    if (i == q.size()) return next(at);
    const Node& n = q[i];
    switch (n.kind) {
      case Node::Set: return at < (int)s.size() && n.set[(unsigned char)s[(size_t)at]] && seq(q, i + 1, at + 1, next);
      case Node::Begin: return at == 0 && seq(q, i + 1, at, next);
      case Node::End: return at == (int)s.size() && seq(q, i + 1, at, next);
      case Node::Word: return (word(at - 1) != word(at)) != n.neg && seq(q, i + 1, at, next);
      case Node::Group:
        for (const Seq& a : n.alts)
          if (seq(a, 0, at, [&](int e) {
                if (!n.cap) return seq(q, i + 1, e, next);
                const auto old = cap[(size_t)n.cap];
                cap[(size_t)n.cap] = {at, e};
                if (seq(q, i + 1, e, next)) return true;
                cap[(size_t)n.cap] = old;
                return false;
              })) return true;
        return false;
      case Node::Ahead: {
        bool hit = false;
        for (const Seq& a : n.alts) hit = hit || seq(a, 0, at, [](int) { return true; });
        return hit != n.neg && seq(q, i + 1, at, next);
      }
      case Node::Repeat: return repeat(n, 0, at, [&](int e) { return seq(q, i + 1, e, next); });
    }
    return false;
  }
  bool repeat(const Node& n, int count, int at, const Next& next) {
    auto more = [&] {
      return (n.hi < 0 || count < n.hi) && seq(n.alts[0], 0, at, [&](int e) { return (e > at || count < n.lo) && repeat(n, count + 1, e, next); });
    };
    if (count < n.lo) return more();
    return n.lazy ? next(at) || more() : more() || next(at);
  }
};

const Pattern& compiled(const char* pattern) {
  static std::unordered_map<std::string, Pattern> all;
  auto it = all.find(pattern);
  if (it == all.end()) {
    Parser ps{pattern};
    Pattern p;
    p.alts = ps.alternatives();
    p.caps = ps.caps;
    it = all.emplace(pattern, std::move(p)).first;
  }
  return it->second;
}

// the first match from `from` on: its start and end, the groups
bool find(const std::string& s, const Pattern& p, int from, std::vector<std::pair<int, int>>& cap) {
  Matcher m{s, {}};
  for (int at = from; at <= (int)s.size(); ++at) {
    m.cap.assign((size_t)p.caps + 1, {-1, -1});
    for (const Seq& a : p.alts)
      if (m.seq(a, 0, at, [&](int e) { m.cap[0] = {at, e}; return true; })) { cap = m.cap; return true; }
  }
  return false;
}

}  // namespace

bool rx(const std::string& s, const char* pattern) {
  std::vector<std::pair<int, int>> cap;
  return find(s, compiled(pattern), 0, cap);
}

bool rx(const std::string& s, const char* pattern, RxGroups& g) {
  std::vector<std::pair<int, int>> cap;
  g.clear();
  if (!find(s, compiled(pattern), 0, cap)) return false;
  for (auto& [a, b] : cap) g.push_back(a < 0 ? "" : s.substr((size_t)a, (size_t)(b - a)));
  return true;
}

std::string rxErase(const std::string& s, const char* pattern) {
  const Pattern& p = compiled(pattern);
  std::string out;
  std::vector<std::pair<int, int>> cap;
  int at = 0;
  while (at <= (int)s.size() && find(s, p, at, cap)) {
    out += s.substr((size_t)at, (size_t)(cap[0].first - at));
    if (cap[0].second == cap[0].first) {  // an empty match: step on
      if (cap[0].first < (int)s.size()) out += s[(size_t)cap[0].first];
      at = cap[0].first + 1;
    } else at = cap[0].second;
  }
  return at <= (int)s.size() ? out + s.substr((size_t)at) : out;
}

}  // namespace fn::ai
