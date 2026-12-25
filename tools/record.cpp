// record: sampled views of the replay for the dashboard. JSON on stdout.
//   record book  <slice> <start_s> <dur_s> <step_ms> <levels>
//   record order <slice> <order_id>...      (ids from *_orders.csv, base configuration)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "sim/agent.h"
using namespace sim;

static void levels(const L3Book& b, int n) {
    int k = 0;
    printf("[");
    for (auto it = b.bids().rbegin(); it != b.bids().rend() && k < n; ++it, ++k) printf("%s[%.2f,%llu]", k ? "," : "", it->first / 1e4, (unsigned long long)it->second.shares);
    printf("],["); k = 0;
    for (auto it = b.asks().begin(); it != b.asks().end() && k < n; ++it, ++k) printf("%s[%.2f,%llu]", k ? "," : "", it->first / 1e4, (unsigned long long)it->second.shares);
    printf("]");
}

int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: see header\n"); return 1; }
    auto ev = load_events(argv[2]);
    L3Book book;
    if (!strcmp(argv[1], "book") && argc == 7) {
        const uint64_t t0 = strtoull(argv[3], 0, 10) * SEC, t1 = t0 + strtoull(argv[4], 0, 10) * SEC, step = strtoull(argv[5], 0, 10) * 1'000'000ULL;
        const int n = atoi(argv[6]);
        uint64_t next = t0; std::string trades; char buf[128];
        printf("{\"t0\":%.3f,\"step\":%.3f,\"frames\":[", t0 / 1e9, step / 1e9);
        for (const Event& e : ev) {
            while (next <= t1 && e.ts > next) { printf("%s[", next == t0 ? "" : ","); levels(book, n); printf("]"); next += step; }
            if (e.ts > t1) break;
            Touched t; char s = 0; uint32_t p = 0, q = 0;
            apply(e, book, t, s, p, q);
            if (e.ts > t0 && ((e.type == 'E' || e.type == 'C') || e.type == 'P')) {
                const bool hid = e.type == 'P';
                // aggressor: sell when a resting bid was hit; hidden trades have no known side
                snprintf(buf, sizeof buf, "%s[%.3f,%.4f,%u,\"%c\"]", trades.empty() ? "" : ",", (e.ts - t0) / 1e9,
                         (hid || e.type == 'C' ? e.price : t.price) / 1e4, hid ? e.shares : t.qty, hid ? 'H' : t.side == 'B' ? 'S' : 'B');
                trades += buf;
            }
        }
        printf("],\"trades\":[%s]}\n", trades.c_str());
        return 0;
    }
    std::vector<uint64_t> ids;
    for (int i = 3; i < argc; ++i) ids.push_back(strtoull(argv[i], 0, 10));
    struct Tr { std::string pts; double last = -1; uint64_t entry = 0; uint32_t rem = 0; };
    std::vector<Tr> tr(ids.size());
    Config c; c.name = "base";
    std::vector<Agent> a{Agent(c)};
    replay(ev, book, a, [&](const Event& e, const L3Book& b, const Top& tp, const Touched& t) {
        for (size_t i = 0; i < ids.size(); ++i)
            for (int s = 0; s < 2; ++s) {
                const auto& o = a[0].side(s).live;
                if (o.id != ids[i]) continue;
                Tr& r = tr[i];
                if (r.pts.empty()) r.entry = o.entry_ts;
                const bool changed = r.last != o.ahead || r.rem != o.rem;
                const bool mine = t.found && t.side == a[0].side(s).side && t.price == o.price;
                if (!r.pts.empty() && !changed && !mine) continue;
                if (!r.pts.empty() && !o.on && r.rem == o.rem) continue;
                char buf[160];
                const char* why = r.pts.empty() ? "enter" : r.rem != o.rem ? "fill" : r.last != o.ahead ? (e.type == 'E' || e.type == 'C' ? "trade ahead" : "cancel ahead") : "behind";
                snprintf(buf, sizeof buf, "%s[%.6f,%.0f,%llu,%u,\"%s\",%.4f]", r.pts.empty() ? "" : ",", (e.ts - o.entry_ts) / 1e9, o.ahead,
                         (unsigned long long)b.shares_at(a[0].side(s).side, o.price), o.rem, why, tp.mid2() / 2e4);
                r.pts += buf; r.last = o.ahead; r.rem = o.rem;
            }
    });
    printf("{\"orders\":[");
    for (size_t i = 0; i < ids.size(); ++i) {
        for (const auto& o : a[0].orders)
            if (o.id == ids[i])
                printf("%s{\"id\":%llu,\"side\":\"%c\",\"price\":%.2f,\"entry\":%.6f,\"end_after\":%.6f,\"end\":\"%c\",\"filled\":%u,\"ahead0\":%u,\"points\":[%s]}", i ? "," : "",
                       (unsigned long long)o.id, o.side, o.price / 1e4, o.entry_ts / 1e9, (o.end_ts - o.entry_ts) / 1e9, o.end, o.filled, o.entry_ahead, tr[i].pts.c_str());
    }
    printf("]}\n");
}
