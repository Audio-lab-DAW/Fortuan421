// Fortuan song model (task NUI stage 2, T5): handing song roots to another thread without a lock.
//
// The UI thread publishes the root after each commit; the engine's build thread (never an audio thread) takes the
// newest one. The reader only ever needs the latest root, so the hand-over is a one-slot mailbox: publish() swaps
// the new root in and releases a root the reader never took (on the writing thread); take() swaps the slot empty and
// returns what was there. Both are one atomic exchange. Reference counts keep every root alive while anyone holds it,
// and a root the reader is done with is released on the reader's thread.
// (Design section 10 named a 64-slot ring with "the newest replaces the last unread one"; with latest-wins the other
// 63 slots are never read, so the ring is this one slot.)
#pragma once
#include "value.h"
#include <atomic>

namespace fm {

class Mailbox {
public:
    Mailbox() = default;
    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
    ~Mailbox() { delete slot_.exchange(nullptr, std::memory_order_acq_rel); }

    // writer: the newest root (and its sequence number)
    void publish(const Value& root, uint64_t seq) {
        Item* n = new Item{root, seq};
        Item* old = slot_.exchange(n, std::memory_order_acq_rel);
        published_.fetch_add(1, std::memory_order_relaxed);
        if (old) { dropped_.fetch_add(1, std::memory_order_relaxed); delete old; }
    }
    // reader: the newest root since the last take, or false
    bool take(Value& root, uint64_t& seq) {
        Item* it = slot_.exchange(nullptr, std::memory_order_acq_rel);
        if (!it) return false;
        root = std::move(it->root); seq = it->seq;
        delete it;
        taken_.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    uint64_t published() const { return published_.load(std::memory_order_relaxed); }
    uint64_t taken() const { return taken_.load(std::memory_order_relaxed); }
    uint64_t dropped() const { return dropped_.load(std::memory_order_relaxed); }

private:
    struct Item { Value root; uint64_t seq; };
    std::atomic<Item*> slot_{nullptr};
    std::atomic<uint64_t> published_{0}, taken_{0}, dropped_{0};
};

}  // namespace fm
