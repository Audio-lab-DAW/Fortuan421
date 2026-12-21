// Fortuan song model (task NUI stage 2, T3): typed views made from schema.def.
//
//   SongView song(store.root());
//   for (TrackView t : song[f::Song::tracks]) { double v = t[f::Track::vol]; std::string_view n = t[f::Track::name]; }
// A view is one pointer into a root the caller holds (no copies, no strings built). Reading a field is a slot lookup
// by a pre-interned key; a missing or wrongly typed field reads as its default. Fields are descriptors (f::Kind::name)
// rather than member functions: the X-macro list cannot open one class per kind, and a descriptor of another kind
// does not compile (View<K>::operator[] takes only fields of K). Writers go through Tx only (edits.h).
#pragma once
#include "signals.h"

namespace fm {

template <Kind K> class View;

template <Kind K> struct NumField { KeyId k; double def; };
template <Kind K> struct StrField { KeyId k; };
template <Kind K> struct BoolField { KeyId k; bool def; };
template <Kind K> struct AnyField { KeyId k; };
template <Kind K, Kind C> struct ArrField { KeyId k; };

template <class V> class ListView {
public:
    ListView() {}
    explicit ListView(const Value* a) : a_(a && a->isArr() ? a->arr() : nullptr) {}
    size_t size() const { return a_ ? a_->n : 0; }
    V operator[](size_t i) const { return V(a_ && i < a_->n ? &a_->vals()[i] : nullptr); }
    struct It {
        const Value* p;
        V operator*() const { return V(p); }
        It& operator++() { ++p; return *this; }
        bool operator!=(const It& o) const { return p != o.p; }
    };
    It begin() const { return It{a_ ? a_->vals() : nullptr}; }
    It end() const { return It{a_ ? a_->vals() + a_->n : nullptr}; }
    // the element with this id (an invalid view when there is none)
    V byId(std::string_view id) const {
        for (size_t i = 0; i < size(); i++) { std::string_view x; if (a_->vals()[i].isObj() && idOf(a_->vals()[i], x) && x == id) return V(&a_->vals()[i]); }
        return V(nullptr);
    }
private:
    const ArrRep* a_ = nullptr;
};

template <Kind K> class View {
public:
    View() {}
    explicit View(const Value* v) : v_(v && v->isObj() ? v : nullptr) {}
    bool valid() const { return v_ != nullptr; }
    const Value* value() const { return v_; }
    std::string_view id() const { std::string_view s; if (v_) idOf(*v_, s); return s; }

    double operator[](const NumField<K>& f) const { const Value* x = find(f.k); return x && x->isNum() ? x->num() : f.def; }
    std::string_view operator[](const StrField<K>& f) const { const Value* x = find(f.k); return x && x->isStr() ? x->str() : std::string_view(); }
    bool operator[](const BoolField<K>& f) const { const Value* x = find(f.k); return x && x->isBool() ? x->boolean() : f.def; }
    Value operator[](const AnyField<K>& f) const { const Value* x = find(f.k); return x ? *x : Value(); }
    template <Kind C> ListView<View<C>> operator[](const ArrField<K, C>& f) const { return ListView<View<C>>(find(f.k)); }
    bool has(KeyId k) const { return find(k) != nullptr; }
    const Value* find(KeyId k) const { return v_ ? v_->find(k) : nullptr; }

private:
    const Value* v_ = nullptr;
};

#define KIND(K) using K##View = View<Kind::K>;
#include "schema.def"

namespace f {
#define NUM(K, name, keyName, def) namespace K { inline const NumField<Kind::K> name{key(keyName), def}; }
#define STR(K, name, keyName) namespace K { inline const StrField<Kind::K> name{key(keyName)}; }
#define BOOL(K, name, keyName, def) namespace K { inline const BoolField<Kind::K> name{key(keyName), def}; }
#define ANY(K, name, keyName) namespace K { inline const AnyField<Kind::K> name{key(keyName)}; }
#define ARR(K, name, keyName, C) namespace K { inline const ArrField<Kind::K, Kind::C> name{key(keyName)}; }
#include "schema.def"
}  // namespace f

// keys the schema names for objects of kind k (for `almodel fields`)
inline std::vector<KeyId> schemaKeys(Kind k) {
    std::vector<KeyId> out;
#define NUM(K, name, keyName, def) if (k == Kind::K) out.push_back(key(keyName));
#define STR(K, name, keyName) if (k == Kind::K) out.push_back(key(keyName));
#define BOOL(K, name, keyName, def) if (k == Kind::K) out.push_back(key(keyName));
#define ANY(K, name, keyName) if (k == Kind::K) out.push_back(key(keyName));
#define ARR(K, name, keyName, C) if (k == Kind::K) out.push_back(key(keyName));
#include "schema.def"
    return out;
}

}  // namespace fm
