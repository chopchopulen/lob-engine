#pragma once
// L3Book: order-by-order book that keeps each price level as a FIFO list.
//
// OrderBook (the benchmarked engine) stores only total shares per level, which
// is all that reconstruction needs. Simulating a resting order needs to know
// who is in front of whom, so this book also keeps arrival order. It is a
// separate, independently written implementation; `book_check` compares the two
// after every message.
//
// Priority rules (Nasdaq price/display/time):
//   A/F add      -> back of the queue
//   X   cancel   -> size shrinks, place in queue kept
//   E/C execute  -> size shrinks, place kept
//   U   replace  -> new reference, new timestamp, back of the queue
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

namespace sim {

struct L3Order {
    uint64_t ref = 0, seq = 0;
    uint32_t price = 0, shares = 0;
    int32_t prev = -1, next = -1;
    char side = 0;
};

struct Level {
    uint64_t shares = 0;
    uint32_t count = 0;
    int32_t head = -1, tail = -1;
};

// What one message did to one resting order.
struct Touched {
    bool found = false;
    char side = 0;
    uint32_t price = 0;
    uint32_t qty = 0;       // shares removed
    uint32_t requested = 0; // shares the message asked to remove
    uint64_t seq = 0;       // arrival number of the order
    bool was_front = false; // it was first in its queue
    uint64_t level_before = 0;
};

class L3Book {
public:
    using Side = std::map<uint32_t, Level>;

    L3Book() { idx_.reserve(1 << 18); pool_.reserve(1 << 16); }

    // Returns false when the reference is already live (feed error).
    bool add(uint64_t ref, char side, uint32_t shares, uint32_t price) {
        if (idx_.count(ref)) return false;
        int32_t i;
        if (!free_.empty()) { i = free_.back(); free_.pop_back(); }
        else { i = int32_t(pool_.size()); pool_.emplace_back(); }
        L3Order& o = pool_[size_t(i)];
        o = L3Order{};
        o.ref = ref; o.seq = ++seq_; o.price = price; o.shares = shares; o.side = side;
        Level& l = levels(side)[price];
        o.prev = l.tail;
        if (l.tail >= 0) pool_[size_t(l.tail)].next = i; else l.head = i;
        l.tail = i;
        l.shares += shares;
        ++l.count;
        idx_[ref] = i;
        return true;
    }

    // Remove up to qty shares; the order disappears at zero.
    Touched reduce(uint64_t ref, uint32_t qty) {
        Touched t;
        t.requested = qty;
        auto it = idx_.find(ref);
        if (it == idx_.end()) return t;
        const int32_t i = it->second;
        L3Order& o = pool_[size_t(i)];
        Side& s = levels(o.side);
        auto lit = s.find(o.price);
        Level& l = lit->second;
        t.found = true; t.side = o.side; t.price = o.price; t.seq = o.seq;
        t.was_front = l.head == i;
        t.level_before = l.shares;
        t.qty = qty < o.shares ? qty : o.shares;
        o.shares -= t.qty;
        l.shares -= t.qty;
        if (o.shares == 0) {
            if (o.prev >= 0) pool_[size_t(o.prev)].next = o.next; else l.head = o.next;
            if (o.next >= 0) pool_[size_t(o.next)].prev = o.prev; else l.tail = o.prev;
            if (--l.count == 0) s.erase(lit);
            idx_.erase(it);
            free_.push_back(i);
        }
        return t;
    }

    Touched remove(uint64_t ref) {
        Touched t = reduce(ref, 0xffffffffU);
        t.requested = t.qty;
        return t;
    }

    bool best_bid(uint32_t& p, uint64_t& q) const {
        if (bids_.empty()) return false;
        p = bids_.rbegin()->first; q = bids_.rbegin()->second.shares; return true;
    }
    bool best_ask(uint32_t& p, uint64_t& q) const {
        if (asks_.empty()) return false;
        p = asks_.begin()->first; q = asks_.begin()->second.shares; return true;
    }
    uint64_t shares_at(char side, uint32_t price) const {
        const Side& s = side == 'B' ? bids_ : asks_;
        auto it = s.find(price);
        return it == s.end() ? 0 : it->second.shares;
    }
    const Side& bids() const { return bids_; }
    const Side& asks() const { return asks_; }
    size_t num_orders() const { return idx_.size(); }
    uint64_t last_seq() const { return seq_; }

    // Hash of the whole visible state: every level and every order in queue order.
    uint64_t digest() const {
        uint64_t h = 1469598103934665603ULL;
        auto mix = [&](uint64_t v) { for (int k = 0; k < 8; ++k) { h ^= (v >> (8 * k)) & 0xff; h *= 1099511628211ULL; } };
        for (const Side* s : {&bids_, &asks_})
            for (const auto& [p, l] : *s) {
                mix(p); mix(l.shares); mix(l.count);
                for (int32_t i = l.head; i >= 0; i = pool_[size_t(i)].next) {
                    const L3Order& o = pool_[size_t(i)];
                    mix(o.ref); mix(o.shares); mix(o.seq);
                }
            }
        return h;
    }

private:
    Side& levels(char side) { return side == 'B' ? bids_ : asks_; }
    Side bids_, asks_;
    std::unordered_map<uint64_t, int32_t> idx_;
    std::vector<L3Order> pool_;
    std::vector<int32_t> free_;
    uint64_t seq_ = 0;
};

}  // namespace sim
