// exec_replay: execute parent orders against the replayed book.
//   exec_replay calib <slice> <parent>                      -> CSV on stdout
//   exec_replay run   <slice> <parent> <name:n1,n2,...>...  -> CSV on stdout
// calib: average cost per share, against the mid, of crossing the displayed
//   book for k tenths of the parent, sampled once a minute 09:40-15:50.
// run: each schedule lists ten child sizes, sent one a minute as marketable
//   orders. The passive strategy is always added. Starts every 10 minutes from
//   09:40 to 15:40, buys and sells. The book does not react to any of it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "sim/agent.h"
using namespace sim;

int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: see header\n"); return 1; }
    const bool calib = !strcmp(argv[1], "calib");
    auto ev = load_events(argv[2]);
    const int64_t parent = atoll(argv[3]);
    const uint64_t MIN = 60 * SEC, T0 = 34800 * SEC, WINDOW = 10 * MIN;
    const int starts = 37;
    struct Sched { std::string name; std::vector<int64_t> n; };
    std::vector<Sched> sch;
    for (int i = 4; i < argc; ++i) {
        std::string s = argv[i]; size_t c = s.find(':');
        Sched x; x.name = s.substr(0, c);
        const char* p = s.c_str() + c + 1; int64_t sum = 0;
        while (*p) { char* e; x.n.push_back(strtoll(p, &e, 10)); sum += x.n.back(); p = *e ? e + 1 : e; }
        if (x.n.size() != 10 || sum != parent) { fprintf(stderr, "bad schedule %s\n", s.c_str()); return 1; }
        sch.push_back(x);
    }
    std::vector<Agent> agents;
    if (!calib)
        for (int k = 0; k < starts; ++k)
            for (int b = 0; b < 2; ++b) {
                Config c; c.parent = parent; c.start = T0 + uint64_t(k) * WINDOW; c.stop = c.start + WINDOW;
                c.buy = b == 0; c.sell = b == 1; c.name = "passive";
                agents.emplace_back(c);
            }
    // [start][side][schedule] notional; arrival mid per start
    std::vector<int64_t> cost(size_t(starts) * 2 * sch.size(), 0), arrival(size_t(starts), 0);
    const uint64_t last_min = calib ? 371 : 380;  // 09:40..15:50, or through 15:59
    uint64_t next = 0;
    bool short_depth = false;
    printf(calib ? "minute,k,cost_usd,mid\n" : "strategy,start_sec,side,notional2,arrival2,passive_shares,parent\n");
    L3Book book; Top top;
    auto act = [&](uint64_t ts) {
        while (next < last_min && ts > T0 + next * MIN) {
            const uint64_t j = next++;
            if (!top.ok()) continue;
            if (calib) {
                for (int k = 1; k <= 10; ++k) {
                    int64_t q = parent * k / 10; double c = 0;
                    c += double(2 * Agent::walk(book, 'B', q) - top.mid2() * q);
                    c += double(top.mid2() * q - 2 * Agent::walk(book, 'S', q));
                    printf("%llu,%d,%.8f,%.5f\n", (unsigned long long)j, k, c / 2 / double(q) / 2e4, double(top.mid2()) / 2e4);
                }
            } else {
                const size_t st = j / 10, child = j % 10;
                if (st >= size_t(starts)) continue;
                if (child == 0) arrival[st] = top.mid2();
                for (size_t b = 0; b < 2; ++b)
                    for (size_t s = 0; s < sch.size(); ++s)
                        if (sch[s].n[child]) cost[(st * 2 + b) * sch.size() + s] += Agent::walk(book, b ? 'S' : 'B', sch[s].n[child], &short_depth);
            }
        }
    };
    // Same loop as replay(), with `act` called before each message.
    for (const Event& e : ev) {
        if (e.type == 'S' || e.type == 'H' || e.type == 'Q') continue;
        act(e.ts);
        for (auto& a : agents) a.before(e.ts, book, top);
        Touched t; char as = 0; uint32_t ap = 0, aq = 0;
        apply(e, book, t, as, ap, aq);
        const Top pre = top; Top now;
        book.best_bid(now.bid, now.bidq); book.best_ask(now.ask, now.askq);
        for (auto& a : agents) { a.on_event(e, t, pre, as, ap, aq); a.after(e.ts, now); }
        top = now;
    }
    if (calib) return 0;
    for (size_t st = 0; st < size_t(starts); ++st)
        for (size_t b = 0; b < 2; ++b) {
            for (size_t s = 0; s < sch.size(); ++s)
                printf("%s,%llu,%c,%lld,%lld,0,%lld\n", sch[s].name.c_str(), (unsigned long long)(T0 / SEC + st * 600), b ? 'S' : 'B',
                       (long long)(2 * cost[(st * 2 + b) * sch.size() + s]), (long long)arrival[st], (long long)parent);
            const Agent& a = agents[st * 2 + b];
            if (!a.finished()) { fprintf(stderr, "unfinished passive agent\n"); return 2; }
            printf("passive,%llu,%c,%lld,%lld,%lld,%lld\n", (unsigned long long)(T0 / SEC + st * 600), b ? 'S' : 'B',
                   (long long)(b ? a.cash2 : -a.cash2), (long long)arrival[st], (long long)(parent - a.exit_shares), (long long)parent);
        }
    if (short_depth) fprintf(stderr, "warning: a child exceeded displayed depth\n");
}
