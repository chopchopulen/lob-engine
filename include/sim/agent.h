#pragma once
// Agent: one hypothetical trader replayed against the real book.
//
// The agent never writes to the book. It sees each real message, decides what
// it would do, and works out which real trades would have reached its orders.
// Assumptions: nobody reacts to the agent, and hidden orders are invisible.
// All fill rules and timing rules are stated in docs/METHODS.md section 4.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include "sim/events.h"
#include "sim/l3_book.h"

namespace sim {

constexpr uint64_t SEC = 1'000'000'000ULL;

enum class FillModel { Fifo, Touch, ProRata };
enum class FillKind : uint8_t { Queue = 0, Through = 1, Cross = 2 };

struct Config {
    std::string name;
    uint64_t latency_ns = 100'000;
    FillModel model = FillModel::Fifo;
    double min_imb = 0.0;          // do not quote a side whose share of touch size is below this
    uint32_t size = 100;
    int64_t max_inv = 500;
    uint64_t start = 34500 * SEC;  // 09:35
    uint64_t stop = 57300 * SEC;   // 15:55
    bool buy = true, sell = true;
    int64_t parent = 0;            // >0: work this many shares once, one side, then stop
};

// Top of the real book.
struct Top {
    uint32_t bid = 0, ask = 0;
    uint64_t bidq = 0, askq = 0;
    bool ok() const { return bid && ask && ask > bid; }
    // Twice the mid, in 1/10000 dollars, so that it is an exact integer.
    int64_t mid2() const { return int64_t(bid) + int64_t(ask); }
};

struct Fill {
    uint64_t ts, order_id, wait_ns;
    int64_t mid2;            // twice the mid just before the message that filled us
    uint32_t price, qty, entry_ahead;
    float entry_imb;
    char side;
    FillKind kind;
};

struct OrderRec {
    uint64_t id, entry_ts, end_ts, first_fill_ts;
    uint32_t price, size, filled, entry_ahead, spread;
    float entry_imb;
    char side, end;          // end: F filled, R replaced or cancelled, S session end
};

class Agent {
public:
    struct Live {
        bool on = false;
        uint64_t id = 0, entry_ts = 0, entry_seq = 0;
        uint32_t price = 0, size = 0, rem = 0, entry_ahead = 0;
        double ahead = 0;
        size_t rec = 0;
    };
    struct Request { uint64_t at; uint32_t price; };  // price 0 = cancel only
    struct SideState {
        char side;
        Live live;
        std::deque<Request> inflight;
        uint32_t target = 0;  // price after every request so far has arrived
    };

    explicit Agent(Config c) : cfg(std::move(c)) { s_[0].side = 'B'; s_[1].side = 'S'; }

    // Requests that arrive strictly before the next real message.
    void before(uint64_t next_ts, const L3Book& book, const Top& top) {
        if (done_) return;
        for (auto& s : s_)
            while (!s.inflight.empty() && s.inflight.front().at < next_ts) {
                Request r = s.inflight.front();
                s.inflight.pop_front();
                if (r.at >= cfg.stop) continue;
                arrive(s, r, book, top);
            }
        if (next_ts > cfg.stop) finish(book, top);
    }

    // One real message. `t` is what it did to a resting order; `pre` is the
    // book top before it. For adds and replaces, (side, price, shares) of the
    // new order are in add_*.
    void on_event(const Event& e, const Touched& t, const Top& pre,
                  char add_side, uint32_t add_price, uint32_t add_shares) {
        if (done_) return;
        for (auto& s : s_) {
            Live& o = s.live;
            if (!o.on) continue;
            const bool buy = s.side == 'B';
            auto beyond = [&](uint32_t p) { return buy ? p < o.price : p > o.price; };
            if ((e.type == 'E' || e.type == 'C') && t.found && t.side == s.side) {
                if (t.price == o.price) {
                    uint32_t reach = 0;
                    if (cfg.model == FillModel::Touch) reach = t.qty;
                    else if (cfg.model == FillModel::Fifo) {
                        if (t.seq <= o.entry_seq) o.ahead -= t.qty; else reach = t.qty;
                    } else {
                        double take = std::min(o.ahead, double(t.qty));
                        o.ahead -= take;
                        reach = uint32_t(double(t.qty) - take);
                    }
                    fill(s, reach, e.ts, FillKind::Queue, pre);
                } else if (beyond(t.price)) {
                    fill(s, t.qty, e.ts, FillKind::Through, pre);
                }
            } else if (e.type == 'P' && beyond(e.price)) {
                fill(s, e.shares, e.ts, FillKind::Through, pre);
            } else if (t.found && t.side == s.side && t.price == o.price) {  // D, X, U: a cancel at my price
                if (cfg.model == FillModel::Fifo) { if (t.seq <= o.entry_seq) o.ahead -= t.qty; }
                else if (cfg.model == FillModel::ProRata && t.level_before)
                    o.ahead -= double(t.qty) * o.ahead / double(t.level_before);
            }
            if (o.on && add_shares && add_side != s.side &&
                (buy ? add_price <= o.price : add_price >= o.price))
                fill(s, add_shares, e.ts, FillKind::Cross, pre);
        }
    }

    // After the book has been updated: revalue inventory and choose new quotes.
    void after(uint64_t ts, const Top& top) {
        if (done_) return;
        if (top.ok()) {
            if (mid2_) reval2 += pos * (top.mid2() - mid2_);
            mid2_ = top.mid2();
        }
        if (ts < cfg.start || ts >= cfg.stop) return;
        for (auto& s : s_) {
            const uint32_t want = desired(s, top);
            if (want != s.target) {
                s.inflight.push_back({ts + cfg.latency_ns, want});
                s.target = want;
                ++requests;
            }
        }
    }

    Config cfg;
    std::vector<Fill> fills;
    std::vector<OrderRec> orders;
    int64_t pos = 0;
    // Money is integer: units of 1/20000 dollar (half a price unit), so the
    // attribution identity can be tested for exact equality.
    int64_t cash2 = 0, spread2 = 0, reval2 = 0, exit2 = 0;
    int64_t bought = 0, sold = 0, sold_notional = 0;        // price units x shares
    int64_t exit_shares = 0, exit_sold_notional = 0, inv_at_exit = 0;
    uint64_t requests = 0, rejected = 0;
    double min_ahead = 0;
    bool exit_short_of_depth = false;
    bool finished() const { return done_; }
    int64_t mid2() const { return mid2_; }
    const SideState& side(int i) const { return s_[i]; }

    // Cross the displayed book for q shares; returns price units x shares.
    static int64_t walk(const L3Book& b, char side, int64_t q, bool* short_depth = nullptr) {
        int64_t cost = 0; uint32_t last = 0;
        auto eat = [&](uint32_t p, const Level& l) {
            int64_t take = std::min<int64_t>(q, int64_t(l.shares));
            cost += take * p; q -= take; last = p;
        };
        if (side == 'B') for (auto it = b.asks().begin(); it != b.asks().end() && q > 0; ++it) eat(it->first, it->second);
        else for (auto it = b.bids().rbegin(); it != b.bids().rend() && q > 0; ++it) eat(it->first, it->second);
        if (q > 0) { cost += q * last; if (short_depth) *short_depth = true; }
        return cost;
    }

private:
    uint32_t desired(const SideState& s, const Top& top) const {
        const bool buy = s.side == 'B';
        if (!top.ok() || (buy ? !cfg.buy : !cfg.sell)) return 0;
        if (cfg.parent) {
            if ((buy ? pos : -pos) >= cfg.parent) return 0;
        } else {
            const int64_t open = s.live.on ? int64_t(s.live.rem) : int64_t(cfg.size);
            const int64_t would = buy ? pos + open : -pos + open;
            if (would > cfg.max_inv) return 0;
            // a replacement would be full size, so moving also needs room for it
            const uint32_t best = buy ? top.bid : top.ask;
            if (s.live.on && best != s.live.price && (buy ? pos : -pos) + int64_t(cfg.size) > cfg.max_inv) return 0;
        }
        const double own = double(buy ? top.bidq : top.askq), tot = double(top.bidq + top.askq);
        if (cfg.min_imb > 0 && own < cfg.min_imb * tot) return 0;
        return buy ? top.bid : top.ask;
    }

    void close(SideState& s, uint64_t ts, char why) {
        if (!s.live.on) return;
        OrderRec& r = orders[s.live.rec];
        r.end_ts = ts; r.end = why;
        s.live.on = false;
    }

    void arrive(SideState& s, const Request& r, const L3Book& book, const Top& top) {
        close(s, r.at, 'R');
        if (!r.price) return;
        const bool buy = s.side == 'B';
        const int64_t signed_pos = buy ? pos : -pos;
        const uint32_t size = cfg.parent ? uint32_t(std::max<int64_t>(0, cfg.parent - signed_pos)) : cfg.size;
        const bool crosses = !top.ok() || (buy ? r.price >= top.ask : r.price <= top.bid);
        if (crosses || (!cfg.parent && signed_pos + int64_t(size) > cfg.max_inv) || (cfg.parent && !size)) {
            ++rejected;
            if (s.inflight.empty()) s.target = 0;
            return;
        }
        Live& o = s.live;
        o = Live{};
        o.on = true; o.id = ++next_id_; o.entry_ts = r.at; o.entry_seq = book.last_seq();
        o.price = r.price; o.size = o.rem = size;
        o.entry_ahead = uint32_t(book.shares_at(s.side, r.price));
        o.ahead = o.entry_ahead;
        o.rec = orders.size();
        const double own = double(buy ? top.bidq : top.askq);
        orders.push_back({o.id, r.at, 0, 0, r.price, size, 0, o.entry_ahead, top.ask - top.bid,
                          float(own / double(top.bidq + top.askq)), s.side, 0});
    }

    void fill(SideState& s, uint32_t reach, uint64_t ts, FillKind k, const Top&) {
        Live& o = s.live;
        const uint32_t q = std::min(o.rem, reach);
        if (o.ahead < min_ahead) min_ahead = o.ahead;
        if (!q || !o.on) return;
        const int64_t sg = s.side == 'B' ? 1 : -1;
        OrderRec& r = orders[o.rec];
        if (!r.first_fill_ts) r.first_fill_ts = ts;
        r.filled += q;
        o.rem -= q;
        pos += sg * q;
        cash2 -= sg * 2 * int64_t(o.price) * q;
        spread2 += sg * (mid2_ - 2 * int64_t(o.price)) * q;
        if (sg > 0) bought += q; else { sold += q; sold_notional += int64_t(o.price) * q; }
        fills.push_back({ts, o.id, ts - o.entry_ts, mid2_, o.price, q, o.entry_ahead, r.entry_imb, s.side, k});
        if (!o.rem) {
            close(s, ts, 'F');
            s.inflight.clear();  // the exchange rejects requests for a finished order
            s.target = 0;
        }
    }

    void finish(const L3Book& book, const Top& top) {
        for (auto& s : s_) { close(s, cfg.stop, 'S'); s.inflight.clear(); }
        done_ = true;
        inv_at_exit = pos;
        int64_t need = cfg.parent ? (cfg.buy ? cfg.parent - pos : cfg.parent + pos) : (pos < 0 ? -pos : pos);
        const char side = cfg.parent ? (cfg.buy ? 'B' : 'S') : (pos < 0 ? 'B' : 'S');
        if (!need) return;
        const int64_t mid2 = top.ok() ? top.mid2() : mid2_;
        const int64_t notional = walk(book, side, need, &exit_short_of_depth);
        const int64_t sg = side == 'B' ? 1 : -1;
        cash2 -= sg * 2 * notional;
        exit2 = sg * (2 * notional - mid2 * need);   // cost against the mid, positive = paid
        if (mid2_) reval2 += pos * (mid2 - mid2_);
        mid2_ = mid2;
        pos += sg * need;
        exit_shares = need;
        if (sg < 0) exit_sold_notional = notional;
    }

    SideState s_[2];
    int64_t mid2_ = 0;
    uint64_t next_id_ = 0;
    bool done_ = false;
};

// Apply one real message to the book. Reports what it touched and any new order.
inline void apply(const Event& e, L3Book& book, Touched& t, char& as, uint32_t& ap, uint32_t& aq) {
    switch (e.type) {
        case 'A': case 'F': if (book.add(e.ref, e.side, e.shares, e.price)) { as = e.side; ap = e.price; aq = e.shares; } break;
        case 'D': t = book.remove(e.ref); break;
        case 'X': case 'E': case 'C': t = book.reduce(e.ref, e.shares); break;
        case 'U': t = book.remove(e.ref);
            if (t.found && book.add(e.ref2, t.side, e.shares, e.price)) { as = t.side; ap = e.price; aq = e.shares; }
            break;
        default: break;
    }
}

// Drives any number of agents over one day with a single shared real book.
// `hook(event, book, top)` runs after each message (recorders, tests).
template <class Hook>
void replay(const std::vector<Event>& ev, L3Book& book, std::vector<Agent>& agents, Hook&& hook) {
    Top top;
    for (const Event& e : ev) {
        if (e.type == 'S' || e.type == 'H' || e.type == 'Q') continue;
        for (auto& a : agents) a.before(e.ts, book, top);
        Touched t;
        char as = 0; uint32_t ap = 0, aq = 0;
        apply(e, book, t, as, ap, aq);
        const Top pre = top;
        Top now;
        book.best_bid(now.bid, now.bidq);
        book.best_ask(now.ask, now.askq);
        for (auto& a : agents) { a.on_event(e, t, pre, as, ap, aq); a.after(e.ts, now); }
        top = now;
        hook(e, book, now, t);
    }
}

}  // namespace sim
