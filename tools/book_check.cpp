// book_check: replay one sliced day and test the reconstructed book.
//   book_check <slice.itch> <TICKER>   -> one JSON object on stdout
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include "book/order_book.h"
#include "sim/events.h"
#include "sim/l3_book.h"

using namespace sim;
static const uint64_t S = 1'000'000'000ULL, OPEN = 34200 * S, CLOSE = 57600 * S;

int main(int argc, char** argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s <slice> <ticker>\n", argv[0]); return 1; }
    auto ev = load_events(argv[1]);
    L3Book b;
    OrderBook ob(argv[2]);
    std::map<std::string, uint64_t> n;
    for (const char* k : {"messages", "book_messages", "time_backwards", "orphan_refs", "duplicate_refs", "oversize_reductions",
         "crossed_msgs_session", "locked_msgs_session", "crossed_msgs_ext", "locked_msgs_ext", "crossed_ns_session", "locked_ns_session",
         "engine_mismatch_msgs", "msgs_after_1600", "adds_after_1600", "execs_after_1600", "msgs_after_end_of_system",
         "exec_session", "exec_front_of_queue", "exec_at_best", "exec_c_session", "exec_c_nonprintable", "vol_e", "vol_c", "vol_p", "vol_q",
         "vol_display_session", "vol_hidden_session", "halt_msgs_session", "zero_share_adds", "one_sided_ns_session"}) n[k] = 0;
    uint64_t prev_ts = 0, last_state_ts = 0;
    int state = 0;  // 0 ok, 1 locked, 2 crossed, 3 one-sided
    bool ended = false;
    double spread_time = 0, mid_first = 0, mid_last = 0, bidq_time = 0, askq_time = 0;
    uint64_t two_sided_ns = 0;
    uint32_t bp = 0, ap = 0; uint64_t bq = 0, aq = 0;

    for (const Event& e : ev) {
        ++n["messages"];
        if (e.ts < prev_ts) ++n["time_backwards"];
        prev_ts = e.ts;
        const bool rth = e.ts >= OPEN && e.ts < CLOSE;
        if (ended) ++n["msgs_after_end_of_system"];
        if (e.type == 'S') { if (e.flag == 'E') ended = true; continue; }
        if (e.type == 'H') { if (rth && e.flag != 'T') ++n["halt_msgs_session"]; continue; }
        if (e.ts >= CLOSE) {
            ++n["msgs_after_1600"];
            if (e.type == 'A' || e.type == 'F') ++n["adds_after_1600"];
            if (e.type == 'E' || e.type == 'C') ++n["execs_after_1600"];
        }
        if (e.type == 'P') { n["vol_p"] += e.shares; if (rth) n["vol_hidden_session"] += e.shares; continue; }
        if (e.type == 'Q') { n["vol_q"] += e.shares; continue; }

        // time-weighted state over the regular session, up to this message
        if (last_state_ts) {
            uint64_t lo = std::max(last_state_ts, OPEN), hi = std::min(e.ts, CLOSE);
            if (hi > lo) {
                uint64_t dt = hi - lo;
                if (state == 1) n["locked_ns_session"] += dt;
                if (state == 2) n["crossed_ns_session"] += dt;
                if (state == 3) n["one_sided_ns_session"] += dt;
                if (state == 0) { two_sided_ns += dt; spread_time += double(dt) * (ap - bp);
                    bidq_time += double(dt) * double(bq); askq_time += double(dt) * double(aq); }
            }
        }
        last_state_ts = e.ts;

        ++n["book_messages"];
        Touched t;
        const bool best_known = bp && ap;
        switch (e.type) {
            case 'A': case 'F':
                if (!e.shares) ++n["zero_share_adds"];
                if (!b.add(e.ref, e.side, e.shares, e.price)) ++n["duplicate_refs"];
                ob.add_order(e.ts, e.ref, e.side, e.shares, e.price);
                break;
            case 'D': t = b.remove(e.ref); if (!t.found) ++n["orphan_refs"]; ob.delete_order(e.ts, e.ref); break;
            case 'X': t = b.reduce(e.ref, e.shares); if (!t.found) ++n["orphan_refs"];
                ob.cancel_order(e.ts, e.ref, e.shares); break;
            case 'U': t = b.remove(e.ref);
                if (!t.found) ++n["orphan_refs"];
                else if (!b.add(e.ref2, t.side, e.shares, e.price)) ++n["duplicate_refs"];
                ob.replace_order(e.ts, e.ref, e.ref2, e.shares, e.price); break;
            case 'E': case 'C': t = b.reduce(e.ref, e.shares); if (!t.found) ++n["orphan_refs"];
                ob.execute_order(e.ts, e.ref, e.shares);
                n[e.type == 'E' ? "vol_e" : "vol_c"] += t.qty;
                if (e.type == 'C' && e.flag == 'N') ++n["exec_c_nonprintable"];
                if (rth && t.found) {
                    if (!(e.type == 'C' && e.flag == 'N')) n["vol_display_session"] += t.qty;
                    if (e.type == 'C') ++n["exec_c_session"];
                    if (e.type == 'E') {
                        ++n["exec_session"];
                        n["exec_front_of_queue"] += t.was_front;
                        n["exec_at_best"] += best_known && t.price == (t.side == 'B' ? bp : ap);
                    }
                }
                break;
        }
        if (t.found && t.qty < t.requested) ++n["oversize_reductions"];

        bool hb = b.best_bid(bp, bq), ha = b.best_ask(ap, aq);
        if (!hb) bp = 0; if (!ha) ap = 0;
        state = (!hb || !ha) ? 3 : bp > ap ? 2 : bp == ap ? 1 : 0;
        if (state == 2) ++n[rth ? "crossed_msgs_session" : "crossed_msgs_ext"];
        if (state == 1) ++n[rth ? "locked_msgs_session" : "locked_msgs_ext"];
        if (state == 0 && rth) { double m = (bp + ap) / 20000.0; if (!mid_first) mid_first = m; mid_last = m; }

        // compare the independent engines: top 10 levels per side
        bool same = b.num_orders() == ob.num_orders();
        auto eb = ob.bid_levels(10), ea = ob.ask_levels(10);
        size_t k = 0;
        for (auto it = b.bids().rbegin(); it != b.bids().rend() && k < 10; ++it, ++k)
            same = same && k < eb.size() && eb[k].first == it->first && eb[k].second == it->second.shares;
        same = same && k == eb.size();
        k = 0;
        for (auto it = b.asks().begin(); it != b.asks().end() && k < 10; ++it, ++k)
            same = same && k < ea.size() && ea[k].first == it->first && ea[k].second == it->second.shares;
        same = same && k == ea.size();
        if (!same) ++n["engine_mismatch_msgs"];
    }
    n["orders_left_at_end"] = b.num_orders();
    printf("{");
    for (auto& [k, v] : n) printf("\"%s\": %llu, ", k.c_str(), (unsigned long long)v);
    double w = two_sided_ns ? double(two_sided_ns) : 1;
    printf("\"avg_spread_usd\": %.6f, \"avg_bid_size\": %.2f, \"avg_ask_size\": %.2f, \"mid_open\": %.4f, \"mid_close\": %.4f}\n",
           spread_time / w / 1e4, bidq_time / w, askq_time / w, mid_first, mid_last);
}
