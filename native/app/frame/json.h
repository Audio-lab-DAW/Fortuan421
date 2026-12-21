// Fortuan Native (task NUI stage 14): a small JSON value for the app's own files (settings, session, feeds).
// Not a general library: numbers are doubles, strings are UTF-8, object keys keep their order.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace fn::frame {

struct Json {
  enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<Json> a;
  std::vector<std::pair<std::string, Json>> o;

  Json() = default;
  Json(bool v) : type(Bool), b(v) {}
  Json(double v) : type(Num), n(v) {}
  Json(int v) : type(Num), n(v) {}
  Json(const char* v) : type(Str), s(v) {}
  Json(std::string v) : type(Str), s(std::move(v)) {}
  static Json array() { Json j; j.type = Arr; return j; }
  static Json object() { Json j; j.type = Obj; return j; }

  bool isNull() const { return type == Null; }
  const Json* find(const std::string& k) const {
    for (auto& kv : o) if (kv.first == k) return &kv.second;
    return nullptr;
  }
  Json& set(const std::string& k, Json v) {
    if (type != Obj) { *this = object(); }
    for (auto& kv : o) if (kv.first == k) { kv.second = std::move(v); return *this; }
    o.emplace_back(k, std::move(v));
    return *this;
  }
  void push(Json v) { if (type != Arr) *this = array(); a.push_back(std::move(v)); }
  std::string str(const std::string& d = "") const { return type == Str ? s : d; }
  double num(double d = 0) const { return type == Num ? n : d; }
  bool boolean(bool d = false) const { return type == Bool ? b : d; }
  std::string get(const std::string& k, const std::string& d = "") const { auto* j = find(k); return j ? j->str(d) : d; }
  double getNum(const std::string& k, double d = 0) const { auto* j = find(k); return j ? j->num(d) : d; }

  std::string dump(bool pretty = false) const;
  static Json parse(const std::string& text, bool* ok = nullptr);  // bad text = Null and *ok = false
};

}  // namespace fn::frame
