// Fortuan Native: similar sounds, the prints (see prints.h).
#include "similar/prints.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "frame/json.h"
#include "samples/library.h"

namespace fn::sim {

Print printOf(const smp::Info& a) {
  Print p;
  if (a.v == 1 && a.fp.size() == 34) { p.fp = a.fp; p.d = a.d; }
  return p;
}

Print printOfAudio(const std::vector<float>& L, const std::vector<float>& R, double sr) {
  Print p;
  const size_t n = L.size();
  if (n < 512 || !(sr > 0)) return p;
  const bool two = R.size() == n;
  float top = 0;
  for (size_t i = 0; i < n; ++i) top = std::max(top, std::max(std::fabs(L[i]), two ? std::fabs(R[i]) : 0.f));
  if (!(top > 1e-4f)) return p;  // nothing sounded
  const float floor = top * 0.001f;  // 60 dB under its loudest moment
  size_t end = n;
  while (end > 0 && std::fabs(L[end - 1]) < floor && (!two || std::fabs(R[end - 1]) < floor)) --end;
  end = std::min(n, end + (size_t)(sr * 0.01));
  end = std::max(end, std::min(n, (size_t)(sr * 0.09)));  // the listening needs a few windows: a rim shot is 20 ms
  smp::Pcm a;
  a.sr = sr;
  a.ch = two ? 2 : 1;
  a.frames = (int64_t)end;
  a.L.assign(L.begin(), L.begin() + (long)end);
  if (two) a.R.assign(R.begin(), R.begin() + (long)end);
  else a.R = a.L;
  return printOf(smp::analyse(a, ""));
}

std::vector<std::pair<int, double>> rank(const Print& to, const std::vector<const Print*>& pool) {
  std::vector<std::pair<int, double>> out;
  if (!to.ok()) return out;
  const size_t D = to.fp.size();
  std::vector<double> m(D, 0), sd(D, 0);
  int c = 1;
  for (size_t i = 0; i < D; ++i) m[i] = to.fp[i];
  for (const Print* p : pool) {
    if (!p || !p->ok()) continue;
    for (size_t i = 0; i < D; ++i) m[i] += p->fp[i];
    ++c;
  }
  if (c < 2) return out;
  for (auto& v : m) v /= c;
  for (size_t i = 0; i < D; ++i) sd[i] = (to.fp[i] - m[i]) * (to.fp[i] - m[i]);
  for (const Print* p : pool) {
    if (!p || !p->ok()) continue;
    for (size_t i = 0; i < D; ++i) sd[i] += (p->fp[i] - m[i]) * (p->fp[i] - m[i]);
  }
  for (auto& v : sd) v = std::max(0.05, std::sqrt(v / c));
  std::vector<double> w = smp::fingerprintWeights();
  w.resize(D, 1);
  double wsum = 0;
  for (double x : w) wsum += x;
  for (size_t k = 0; k < pool.size(); ++k) {
    const Print* p = pool[k];
    if (!p || !p->ok()) continue;
    double d = 0;
    for (size_t i = 0; i < D; ++i) {
      const double z = (p->fp[i] - to.fp[i]) / sd[i];
      d += w[i] * z * z;
    }
    out.push_back({(int)k, 1 / (1 + std::sqrt(d / wsum))});
  }
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  return out;
}

namespace {
void canonInto(std::string& o, const fm::Value& v, const std::unordered_set<std::string>* skip) {
  switch (v.tag()) {
    case fm::Value::Null: o += "n"; break;
    case fm::Value::False: o += "f"; break;
    case fm::Value::True: o += "t"; break;
    case fm::Value::Num: {
      char b[40];
      double d = v.num();
      if (d == 0) d = 0;  // minus zero is zero
      std::snprintf(b, sizeof b, "%.6g", d);
      o += b;
      break;
    }
    case fm::Value::Str: o += '"'; o += v.str(); o += '"'; break;
    case fm::Value::Arr:
      o += '[';
      for (size_t i = 0; i < v.size(); ++i) { if (i) o += ','; canonInto(o, v.at(i), nullptr); }
      o += ']';
      break;
    case fm::Value::Obj: {
      const fm::ObjRep* r = v.obj();
      std::vector<std::pair<std::string_view, const fm::Value*>> ks;
      for (uint32_t i = 0; i < r->size(); ++i) {
        const std::string& k = fm::keyText(r->keyAt(i));
        if (skip && skip->count(k)) continue;
        if (r->valAt(i).isNull()) continue;  // a key that says nothing is no key
        ks.push_back({k, &r->valAt(i)});
      }
      std::sort(ks.begin(), ks.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      o += '{';
      for (size_t i = 0; i < ks.size(); ++i) {
        if (i) o += ',';
        o += ks[i].first;
        o += ':';
        canonInto(o, *ks[i].second, nullptr);
      }
      o += '}';
      break;
    }
  }
}
}  // namespace

std::string canon(const fm::Value& v, const std::unordered_set<std::string>* skip) {
  std::string o;
  canonInto(o, v, skip);
  return o;
}

std::string hashText(std::string_view text) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char ch : text) { h ^= ch; h *= 1099511628211ull; }
  char b[20];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
  return b;
}

// ---- the book
Book::Book(std::string path) : fPath(std::move(path)) {}

const Print* Book::find(const std::string& key) const {
  if (auto it = fOwn.find(key); it != fOwn.end()) return &it->second;
  if (auto it = fBuiltIn.find(key); it != fBuiltIn.end()) return &it->second;
  return nullptr;
}

void Book::put(const std::string& key, Print p) {
  if (!p.ok()) { fail(key); return; }
  fFailed.erase(key);
  fOwn[key] = std::move(p);
  fDirty = true;
}

int Book::read(std::string_view json, std::unordered_map<std::string, Print>& into) {
  bool ok = false;
  const frame::Json j = frame::Json::parse(std::string(json), &ok);
  const frame::Json* ps = ok ? j.find("p") : nullptr;
  if (!ps || j.getNum("v") != 1) return 0;
  int n = 0;
  for (auto& [k, a] : ps->o) {
    if (a.a.size() != 35) continue;
    Print p;
    p.d = a.a[0].num();
    for (size_t i = 1; i < 35; ++i) p.fp.push_back(a.a[i].num());
    into[k] = std::move(p);
    ++n;
  }
  return n;
}

int Book::readBuiltIn(std::string_view json) { return read(json, fBuiltIn); }

bool Book::load() {
  if (fPath.empty()) return false;
  std::ifstream f(std::filesystem::path(std::u8string(fPath.begin(), fPath.end())), std::ios::binary);
  if (!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  read(ss.str(), fOwn);
  fDirty = false;
  return true;
}

std::string Book::text(bool all) const {
  std::vector<std::pair<std::string, const Print*>> ps;
  for (auto& [k, p] : fOwn) ps.push_back({k, &p});
  if (all) for (auto& [k, p] : fBuiltIn) if (!fOwn.count(k)) ps.push_back({k, &p});
  std::sort(ps.begin(), ps.end(), [](const auto& a, const auto& b) { return a.first < b.first; });  // the same file for the same prints
  std::string o = "{\"v\":1,\"p\":{";
  char b[32];
  bool first = true;
  for (auto& [k, p] : ps) {
    if (!first) o += ",";
    first = false;
    o += "\n\"" + k + "\":[";
    std::snprintf(b, sizeof b, "%.3f", p->d);
    o += b;
    for (double v : p->fp) {
      std::snprintf(b, sizeof b, ",%.4g", v);
      o += b;
    }
    o += "]";
  }
  o += "\n}}\n";
  return o;
}

bool Book::save() {
  if (fPath.empty()) return false;
  const std::filesystem::path p(std::u8string(fPath.begin(), fPath.end()));
  std::filesystem::path tmp = p;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return false;
    f << text(false);
    if (!f) return false;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, p, ec);
  if (ec) return false;
  fDirty = false;
  return true;
}

}  // namespace fn::sim
