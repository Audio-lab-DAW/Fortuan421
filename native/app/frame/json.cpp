#include "frame/json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace fn::frame {
namespace {

void esc(std::string& out, const std::string& s) {
  out += '"';
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += (char)c;
    }
  }
  out += '"';
}

void put(const Json& j, std::string& out, bool pretty, int ind) {
  auto nl = [&](int d) { if (pretty) { out += '\n'; out.append(d * 2, ' '); } };
  switch (j.type) {
    case Json::Null: out += "null"; break;
    case Json::Bool: out += j.b ? "true" : "false"; break;
    case Json::Num: {
      char b[40];
      if (std::floor(j.n) == j.n && std::fabs(j.n) < 1e15) std::snprintf(b, sizeof b, "%.0f", j.n);
      else std::snprintf(b, sizeof b, "%.17g", j.n);
      out += b;
      break;
    }
    case Json::Str: esc(out, j.s); break;
    case Json::Arr:
      out += '[';
      for (size_t i = 0; i < j.a.size(); ++i) { if (i) out += ','; nl(ind + 1); put(j.a[i], out, pretty, ind + 1); }
      if (!j.a.empty()) nl(ind);
      out += ']';
      break;
    case Json::Obj:
      out += '{';
      for (size_t i = 0; i < j.o.size(); ++i) {
        if (i) out += ',';
        nl(ind + 1);
        esc(out, j.o[i].first);
        out += pretty ? ": " : ":";
        put(j.o[i].second, out, pretty, ind + 1);
      }
      if (!j.o.empty()) nl(ind);
      out += '}';
      break;
  }
}

struct Parser {
  const std::string& t;
  size_t i = 0;
  bool ok = true;
  explicit Parser(const std::string& s) : t(s) {}
  void ws() { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) ++i; }
  bool lit(const char* w) {
    size_t n = std::char_traits<char>::length(w);
    if (t.compare(i, n, w) == 0) { i += n; return true; }
    return false;
  }
  static void utf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    else { o += (char)(0xF0 | cp >> 18); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
  }
  unsigned hex4() {
    unsigned v = 0;
    for (int k = 0; k < 4; ++k) {
      if (i >= t.size()) { ok = false; return 0; }
      char c = t[i++];
      v <<= 4;
      if (c >= '0' && c <= '9') v |= c - '0';
      else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
      else { ok = false; return 0; }
    }
    return v;
  }
  std::string str() {
    std::string o;
    ++i;  // opening quote
    while (i < t.size() && t[i] != '"') {
      char c = t[i++];
      if (c != '\\') { o += c; continue; }
      if (i >= t.size()) break;
      char e = t[i++];
      switch (e) {
        case 'n': o += '\n'; break;
        case 'r': o += '\r'; break;
        case 't': o += '\t'; break;
        case 'b': o += '\b'; break;
        case 'f': o += '\f'; break;
        case 'u': {
          unsigned cp = hex4();
          if (cp >= 0xD800 && cp < 0xDC00 && t.compare(i, 2, "\\u") == 0) { i += 2; cp = 0x10000 + ((cp - 0xD800) << 10) + (hex4() - 0xDC00); }
          utf8(o, cp);
          break;
        }
        default: o += e;
      }
    }
    if (i >= t.size()) ok = false;
    else ++i;
    return o;
  }
  Json val(int depth) {
    ws();
    if (i >= t.size() || depth > 64) { ok = false; return {}; }
    char c = t[i];
    if (c == '{') {
      Json j = Json::object();
      ++i; ws();
      if (i < t.size() && t[i] == '}') { ++i; return j; }
      while (ok) {
        ws();
        if (i >= t.size() || t[i] != '"') { ok = false; break; }
        std::string k = str();
        ws();
        if (i >= t.size() || t[i] != ':') { ok = false; break; }
        ++i;
        j.o.emplace_back(k, val(depth + 1));
        ws();
        if (i < t.size() && t[i] == ',') { ++i; continue; }
        if (i < t.size() && t[i] == '}') { ++i; break; }
        ok = false;
      }
      return j;
    }
    if (c == '[') {
      Json j = Json::array();
      ++i; ws();
      if (i < t.size() && t[i] == ']') { ++i; return j; }
      while (ok) {
        j.a.push_back(val(depth + 1));
        ws();
        if (i < t.size() && t[i] == ',') { ++i; continue; }
        if (i < t.size() && t[i] == ']') { ++i; break; }
        ok = false;
      }
      return j;
    }
    if (c == '"') return Json(str());
    if (lit("true")) return Json(true);
    if (lit("false")) return Json(false);
    if (lit("null")) return {};
    char* end = nullptr;
    double d = std::strtod(t.c_str() + i, &end);
    if (end == t.c_str() + i) { ok = false; return {}; }
    i = end - t.c_str();
    return Json(d);
  }
};

}  // namespace

std::string Json::dump(bool pretty) const {
  std::string o;
  put(*this, o, pretty, 0);
  return o;
}

Json Json::parse(const std::string& text, bool* okOut) {
  Parser p(text);
  Json j = p.val(0);
  p.ws();
  if (p.i != text.size()) p.ok = false;
  if (okOut) *okOut = p.ok;
  return p.ok ? j : Json();
}

}  // namespace fn::frame
