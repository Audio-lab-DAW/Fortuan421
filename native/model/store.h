// Fortuan song model (task NUI stage 2, T2): the store, transactions and the undo history.
//
//   Tx tx = store.begin("Move clip");    // one undo step (the page's pushUndo)
//   tx.set(path, v); tx.insert(arr, i, v); tx.remove(arr, i); tx.erase(obj, key);
//   tx.commit();                          // new root; the step is recorded; listeners run once
// A Tx edits a private root; commit swaps it in, abort (or destruction without commit) drops it: nobody ever sees half
// an edit. Each step keeps the roots before and after (undo and redo are a root swap, exact by construction) and its
// operations (the record: history labels, mirrors, tests). The history is limited to 64 MB counted from the
// operations' values, as doc.h counts it, and optionally to a number of steps; the oldest whole steps go first.
// store.amend() opens a Tx that merges into the newest step (drags that commit every frame stay one undo step).
// Only one thread (the UI thread) writes a Store; any thread may hold and read a root it was given.
#pragma once
#include "ops.h"
#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace fm {

struct Step {
    std::string label, origin;
    double time = 0;                 // seconds since the epoch, when the step was first committed
    Value before, after;
    std::vector<Op> ops;
    size_t bytes = 0;
};

class Store;

class Tx {
public:
    Tx(Tx&& o) noexcept : s_(o.s_), root_(std::move(o.root_)), ops_(std::move(o.ops_)), label_(std::move(o.label_)), origin_(std::move(o.origin_)), amend_(o.amend_) { o.s_ = nullptr; }
    Tx(const Tx&) = delete;
    Tx& operator=(const Tx&) = delete;
    ~Tx() { abort(); }

    const Value& root() const { return root_; }
    const std::string& error() const { return err_; }
    bool open() const { return s_ != nullptr; }
    bool amending() const { return amend_; }   // commit merges into the newest step
    const std::vector<Op>& ops() const { return ops_; }

    // put v at p (a new key, or a replaced value)
    bool set(const Path& p, Value v) {
        Op op; op.kind = Op::Set; op.p = p; op.hasV = true; op.v = std::move(v);
        if (const Value* old = lookup(root_, p)) { op.hasW = true; op.w = *old; }
        return add(std::move(op));
    }
    bool insert(const Path& arr, uint32_t i, Value v) {
        Op op; op.kind = Op::Ins; op.p = arr; op.p.push_back(Seg::idx(i)); op.hasV = true; op.v = std::move(v);
        return add(std::move(op));
    }
    bool remove(const Path& arr, uint32_t i) {
        Op op; op.kind = Op::Rm; op.p = arr; op.p.push_back(Seg::idx(i));
        const Value* old = lookup(root_, op.p);
        if (!old) { err_ = "index out of range"; return false; }
        op.hasW = true; op.w = *old;
        return add(std::move(op));
    }
    bool erase(const Path& obj, KeyId k) {
        Op op; op.kind = Op::Del; op.p = obj; op.p.push_back(Seg::key(k));
        const Value* old = lookup(root_, op.p);
        if (!old) { err_ = "key not found"; return false; }
        op.hasW = true; op.w = *old;
        return add(std::move(op));
    }
    // an operation made elsewhere (a mirror, a test): checked against its old value
    bool add(Op op) {
        if (!s_) { err_ = "transaction is closed"; return false; }
        if (!apply(root_, op, err_)) return false;
        ops_.push_back(std::move(op));
        return true;
    }
    inline bool commit();
    void abort() { s_ = nullptr; ops_.clear(); root_ = Value(); }

private:
    friend class Store;
    Tx(Store* s, Value root, std::string label, std::string origin, bool amend)
        : s_(s), root_(std::move(root)), label_(std::move(label)), origin_(std::move(origin)), amend_(amend) {}
    Store* s_;
    Value root_;
    std::vector<Op> ops_;
    std::string label_, origin_, err_;
    bool amend_;
};

class Store {
public:
    // what a listener gets after a commit, an undo or a redo: the roots before and after and the operations that lead
    // from one to the other (for an undo: the inverse operations)
    enum class Cause { Edit, Amend, Undo, Redo, Load };
    using Listener = std::function<void(Cause, const Value& before, const Value& after, const std::vector<Op>& ops)>;

    void load(Value root) {
        Value before = root_;
        root_ = std::move(root); undo_.clear(); redo_.clear(); bytes_ = 0; seq_++;
        notify(Cause::Load, before, root_, {});
    }
    // the same song seen another way (Live page shown or left): a new root without an undo step, the history stays
    void restate(Value root) {
        Value before = root_;
        root_ = std::move(root); seq_++; amendable_ = false;
        notify(Cause::Load, before, root_, {});
    }
    // the undo and redo steps of a song that was just loaded (a step without ops: only its states count). undo: oldest first,
    // redo: the nearest last, as undoSteps() and redoSteps() give them
    void restoreSteps(std::vector<Step> undo, std::vector<Step> redo) {
        undo_ = std::move(undo); redo_ = std::move(redo); amendable_ = false; bytes_ = 0;
        for (auto& s : undo_) bytes_ += s.bytes;
        trim();
    }
    const Value& root() const { return root_; }
    uint64_t seq() const { return seq_; }

    Tx begin(std::string label, std::string origin = "ui") { return Tx(this, root_, std::move(label), std::move(origin), false); }
    // a Tx whose commit merges into the newest step (a new step when there is none, or the newest was undone)
    Tx amend(std::string origin = "ui") {
        std::string label = undo_.empty() ? std::string() : undo_.back().label;
        return Tx(this, root_, std::move(label), std::move(origin), !undo_.empty() && redo_.empty() && amendable_);
    }

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    bool undo() {
        if (undo_.empty()) return false;
        Step s = std::move(undo_.back()); undo_.pop_back(); bytes_ -= s.bytes;
        Value before = root_;
        root_ = s.before; seq_++; amendable_ = false;
        std::vector<Op> inv = inverseAll(s.ops);
        redo_.push_back(std::move(s));
        notify(Cause::Undo, before, root_, inv);
        return true;
    }
    bool redo() {
        if (redo_.empty()) return false;
        Step s = std::move(redo_.back()); redo_.pop_back();
        Value before = root_;
        root_ = s.after; seq_++; amendable_ = false;
        bytes_ += s.bytes;
        undo_.push_back(std::move(s));
        notify(Cause::Redo, before, root_, undo_.back().ops);
        trim();
        return true;
    }

    const std::vector<Step>& undoSteps() const { return undo_; }
    const std::vector<Step>& redoSteps() const { return redo_; }
    size_t historyBytes() const { return bytes_; }
    uint64_t droppedSteps() const { return dropped_; }
    void setLimits(size_t bytes, size_t steps) { limitBytes_ = bytes; limitSteps_ = steps; trim(); }
    // An edit that a window tries out in the song while it is open: the step that began at the root `before` is made again
    // (`put` lays the new state into any later root of the song), and the steps that came after it stay. False: there is no
    // such step any more (undone, or a song was loaded).
    bool redoStep(const Value& before, const std::function<void(Tx&)>& put, const std::string& label) {
        const size_t i = stepFrom(before);
        if (i == undo_.size()) return false;
        std::vector<Op> ops;
        again(before, put, &ops);
        Step& s = undo_[i];
        s.label = label;
        bytes_ -= s.bytes;
        s.after = again(s.after, put);
        s.ops = std::move(ops);
        s.bytes = approxBytes(s.ops);
        bytes_ += s.bytes;
        relay(i + 1, put);
        return true;
    }
    // that step goes as if it had never been, with no redo; `back` lays what was there before into the later roots
    bool dropStep(const Value& before, const std::function<void(Tx&)>& back) {
        const size_t i = stepFrom(before);
        if (i == undo_.size()) return false;
        const bool newest = i + 1 == undo_.size();
        const Value was = undo_[i].before;
        bytes_ -= undo_[i].bytes;
        undo_.erase(undo_.begin() + (std::ptrdiff_t)i);
        if (newest && redo_.empty()) {
            Value now = root_;
            root_ = was; seq_++; amendable_ = false;
            notify(Cause::Undo, now, root_, {});
        } else {
            relay(i, back);
        }
        return true;
    }

    // marks the newest step closed: the next amend() starts a new step (call on gesture end)
    void closeStep() { amendable_ = false; }

    // listeners run on the writing thread at the end of each commit, undo, redo and load
    // `fn` sees every edit just before it goes in and may add to it (the additions are part of the same step)
    void prepare(std::function<void(Tx&)> fn) { prepare_ = std::move(fn); }
    size_t listen(Listener fn) { listeners_.push_back(std::move(fn)); return listeners_.size() - 1; }
    void unlisten(size_t id) { if (id < listeners_.size()) listeners_[id] = nullptr; }

private:
    friend class Tx;
    static double nowSec() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    bool commitTx(Tx& tx) {
        if (tx.ops_.empty()) { tx.abort(); return true; }   // nothing changed: no step
        if (prepare_) prepare_(tx);
        Value before = root_;
        root_ = tx.root_;
        seq_++;
        if (tx.amend_ && !undo_.empty()) {
            Step& s = undo_.back();
            s.after = root_;
            size_t add = approxBytes(tx.ops_);
            for (auto& op : tx.ops_) s.ops.push_back(op);
            s.bytes += add; bytes_ += add;
            notify(Cause::Amend, before, root_, tx.ops_);
        } else {
            Step s; s.label = tx.label_; s.origin = tx.origin_; s.time = nowSec();
            s.before = before; s.after = root_; s.ops = tx.ops_; s.bytes = approxBytes(s.ops);
            bytes_ += s.bytes;
            undo_.push_back(std::move(s));
            redo_.clear();
            amendable_ = true;
            notify(Cause::Edit, before, root_, undo_.back().ops);
        }
        tx.abort();
        trim();
        return true;
    }
    size_t stepFrom(const Value& before) const {
        size_t i = undo_.size();
        while (i && !undo_[i - 1].before.sameNode(before)) --i;
        return i ? i - 1 : undo_.size();
    }
    Value again(const Value& root, const std::function<void(Tx&)>& put, std::vector<Op>* ops = nullptr) {
        Tx t(this, root, {}, {}, false);
        put(t);
        if (ops) *ops = t.ops_;
        return t.root_;
    }
    void relay(size_t from, const std::function<void(Tx&)>& put) {
        for (size_t i = from; i < undo_.size(); ++i) { undo_[i].before = again(undo_[i].before, put); undo_[i].after = again(undo_[i].after, put); }
        for (Step& s : redo_) { s.before = again(s.before, put); s.after = again(s.after, put); }
        Value now = root_;
        std::vector<Op> ops;
        root_ = again(root_, put, &ops);
        seq_++; amendable_ = false;
        notify(Cause::Amend, now, root_, ops);
    }
    void trim() {
        // whole steps only, the newest always stays
        while (undo_.size() > 1 && (bytes_ > limitBytes_ || (limitSteps_ && undo_.size() > limitSteps_))) {
            bytes_ -= undo_.front().bytes;
            undo_.erase(undo_.begin());
            dropped_++;
        }
    }
    void notify(Cause c, const Value& before, const Value& after, const std::vector<Op>& ops) {
        for (auto& fn : listeners_) if (fn) fn(c, before, after, ops);
    }
    Value root_ = emptyObj();
    std::vector<Step> undo_, redo_;
    size_t bytes_ = 0, limitBytes_ = 64u << 20, limitSteps_ = 0;
    uint64_t seq_ = 0, dropped_ = 0;
    bool amendable_ = false;
    std::vector<Listener> listeners_;
    std::function<void(Tx&)> prepare_;
};

inline bool Tx::commit() {
    if (!s_) { err_ = "transaction is closed"; return false; }
    return s_->commitTx(*this);
}

}  // namespace fm
