// queue_skips: why do some trades hit an order that is not first in line?
//   queue_skips <slice.itch>   -> one JSON object on stdout
//
// Tests of docs/METHODS.md section 10. "Skipped" orders are those in front of the one
// that traded. A "burst" is a run of consecutive 'E' messages with one
// timestamp at one price: usually one incoming order.
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "sim/events.h"

using namespace sim;
static const uint64_t S = 1'000'000'000ULL, OPEN = 34200 * S, CLOSE = 57600 * S;
struct Rest { uint64_t ref; uint32_t left, init; char how; };

int main(int argc, char** argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s <slice>\n", argv[0]); return 1; }
    const auto ev = load_events(argv[1]);
    std::map<std::pair<char, uint32_t>, std::vector<Rest>> book;
    std::unordered_map<uint64_t, std::pair<char, uint32_t>> where;
    std::unordered_map<uint64_t, std::vector<size_t>> named;  // every later message about an order
    for (size_t i = 0; i < ev.size(); ++i)
        if (ev[i].type == 'E' || ev[i].type == 'C' || ev[i].type == 'D' || ev[i].type == 'X' || ev[i].type == 'U') named[ev[i].ref].push_back(i);
    auto add = [&](uint64_t r, char side, uint32_t sh, uint32_t px, char how) { book[{side, px}].push_back({r, sh, sh, how}); where[r] = {side, px}; };
    auto cut = [&](uint64_t r, uint32_t sh) {
        auto w = where.find(r);
        auto& q = book[w->second];
        auto it = std::find_if(q.begin(), q.end(), [&](const Rest& x) { return x.ref == r; });
        it->left -= std::min(sh, it->left);
        if (!it->left) { q.erase(it); where.erase(w); }
    };
    std::map<std::string, uint64_t> n;
    for (const char* k : {"trades", "skips", "skips_first_5min", "skips_0935_1555", "trades_0935_1555", "front_was_replace", "front_trades_same_ts", "front_cancelled_same_ts",
         "front_trades_later", "front_cancelled_later", "front_never_named", "skips_whole_dollar", "trades_whole_dollar",
         "returns", "returns_after_full_fill", "odd_reached", "odd_skipped", "round_reached", "round_skipped", "bursts", "bursts_with_skip"}) n[k] = 0;
    std::unordered_map<uint64_t, bool> was_skipped;
    uint64_t burst_ts = 0; std::pair<char, uint32_t> burst_at{0, 0}; bool burst_skip = false;
    for (size_t i = 0; i < ev.size(); ++i) {
        const Event& e = ev[i];
        if (e.type == 'A' || e.type == 'F') add(e.ref, e.side, e.shares, e.price, 'A');
        else if (e.type == 'U') { const char side = where.at(e.ref).first; cut(e.ref, ~0U); add(e.ref2, side, e.shares, e.price, 'U'); }
        else if (e.type == 'D') cut(e.ref, ~0U);
        else if (e.type == 'X') cut(e.ref, e.shares);
        else if (e.type == 'C') cut(e.ref, e.shares);
        else if (e.type == 'E') {
            if (e.ts >= OPEN && e.ts < CLOSE) {
                const auto at = where.at(e.ref);
                const auto& q = book[at];
                const size_t pos = size_t(std::find_if(q.begin(), q.end(), [&](const Rest& x) { return x.ref == e.ref; }) - q.begin());
                const bool mid = e.ts >= 34500 * S && e.ts < 57300 * S;
                ++n["trades"]; n["trades_whole_dollar"] += at.second % 10000 == 0; n["trades_0935_1555"] += mid;
                if (e.ts != burst_ts || at != burst_at) { burst_ts = e.ts; burst_at = at; burst_skip = false; ++n["bursts"]; }
                ++n[q[pos].init < 100 ? "odd_reached" : "round_reached"];
                if (pos) {
                    ++n["skips"]; n["skips_whole_dollar"] += at.second % 10000 == 0; n["skips_0935_1555"] += mid; n["skips_first_5min"] += e.ts < 34500 * S;
                    if (!burst_skip) { burst_skip = true; ++n["bursts_with_skip"]; }
                    const Rest& f = q[0];
                    n["front_was_replace"] += f.how == 'U';
                    const auto& later = named[f.ref];
                    const auto nx = std::upper_bound(later.begin(), later.end(), i);
                    if (nx == later.end()) ++n["front_never_named"];
                    else {
                        const Event& x = ev[*nx];
                        const bool trade = x.type == 'E' || x.type == 'C', now = x.ts == e.ts;
                        ++n[trade ? (now ? "front_trades_same_ts" : "front_trades_later") : (now ? "front_cancelled_same_ts" : "front_cancelled_later")];
                    }
                    for (size_t k = 0; k < pos; ++k)
                        if (!was_skipped[q[k].ref]) { was_skipped[q[k].ref] = true; ++n[q[k].init < 100 ? "odd_skipped" : "round_skipped"]; }
                } else if (was_skipped.count(e.ref) && q[0].left == q[0].init && i && ev[i - 1].type == 'E' && ev[i - 1].ts == e.ts) {
                    // The run comes back to an order it passed over. Was the order before it used up completely?
                    ++n["returns"];
                    const auto p = where.find(ev[i - 1].ref);
                    n["returns_after_full_fill"] += p == where.end();
                }
            }
            cut(e.ref, e.shares);
        }
    }
    printf("{");
    const char* sep = "";
    for (auto& [k, v] : n) { printf("%s\"%s\": %llu", sep, k.c_str(), (unsigned long long)v); sep = ", "; }
    printf("}\n");
}
