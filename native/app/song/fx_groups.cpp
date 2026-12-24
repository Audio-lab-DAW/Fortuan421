// Fortuan Native: devices of a track in a group (fx_groups.h).
#include "song/fx_groups.h"

#include <algorithm>

#include "edits.h"

namespace fn::song {
using fm::Value;

std::function<bool(const Value&)> fxIsNote;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
bool isNote(const Value& f) { return fxIsNote && fxIsNote(f); }
bool isOn(const Value& f) { return !(f.get("on").isBool() && !f.get("on").boolean()); }
bool has(const std::vector<std::string>& ids, const Value& f) { return std::find(ids.begin(), ids.end(), f.get("id").str()) != ids.end(); }
}  // namespace

FxTag fxTag(const Value& fx) {
  const Value g = fx.get("dg");
  if (!g.isObj() || !g.get("id").isStr()) return {};
  return {std::string(g.get("id").str()), std::string(g.get("name").str()), g.get("inst").boolean()};
}

Value fxTagged(const Value& fx, const FxTag& t) {
  if (!fx.isObj()) return fx;
  if (t.id.empty()) return fx.get("dg").isNull() ? fx : fm::objWithout(fx, fm::key("dg"));
  Value g = with(with(fm::emptyObj(), "id", Value::str(t.id)), "name", Value::str(t.name));
  if (t.inst) g = with(g, "inst", Value::boolean(true));
  if (fx.get("dg").get("w").boolean()) g = with(g, "w", Value::boolean(true));
  return with(fx, "dg", g);
}

std::string newFxGroup() { return "dg" + fm::edits::newId(); }

void fxSettle(std::vector<Value>& fx, size_t at, size_t n) {
  if (!n || at + n > fx.size()) return;
  const bool note = isNote(fx[at]);
  // the instrument stands between the last note effect and the first of the others: it is in a group when one of them says so
  auto instTag = [&]() -> FxTag {
    for (size_t i = 0; i < fx.size(); ++i)
      if (i < at || i >= at + n)
        if (const FxTag t = fxTag(fx[i]); t.inst) return t;
    return {};
  };
  FxTag prev, next;
  bool p = false, q = false;
  for (size_t i = at; i-- > 0 && !p;) if (isNote(fx[i]) == note) prev = fxTag(fx[i]), p = true;
  for (size_t i = at + n; i < fx.size() && !q; ++i) if (isNote(fx[i]) == note) next = fxTag(fx[i]), q = true;
  if (!p && !note) prev = instTag();
  if (!q && note) next = instTag();
  const bool between = !prev.id.empty() && prev == next;
  // all of one group, and nothing of it anywhere else: a whole group that moved
  const FxTag own = fxTag(fx[at]);
  bool whole = !own.id.empty();
  for (size_t i = 0; i < fx.size(); ++i) {
    const bool in = i >= at && i < at + n;
    if (in != (fxTag(fx[i]) == own)) whole = false;
  }
  for (size_t i = at; i < at + n; ++i) {
    const FxTag t = fxTag(fx[i]);
    if (between) fx[i] = fxTagged(fx[i], prev);
    else if (!whole && !t.id.empty() && !(t == prev) && !(t == next)) fx[i] = fxTagged(fx[i], {});
  }
}

bool fxAnyOn(const std::vector<Value>& fx, const std::vector<std::string>& ids) {
  return std::any_of(fx.begin(), fx.end(), [&](const Value& f) { return has(ids, f) && isOn(f); });
}

void fxSwitch(std::vector<Value>& fx, const std::vector<std::string>& ids, bool on) {
  const bool some = std::any_of(fx.begin(), fx.end(), [&](const Value& f) { return has(ids, f) && f.get("dg").get("w").boolean(); });
  for (Value& f : fx) {
    if (!has(ids, f)) continue;
    const Value g = f.get("dg");
    if (on) {
      if (!some || g.get("w").boolean()) f = with(f, "on", Value::boolean(true));
      if (!g.get("w").isNull()) f = with(f, "dg", fm::objWithout(g, fm::key("w")));
    } else if (isOn(f)) {
      if (g.isObj()) f = with(f, "dg", with(g, "w", Value::boolean(true)));
      f = with(f, "on", Value::boolean(false));
    }
  }
}

}  // namespace fn::song
