// mm_replay: run every pre-declared market-making configuration over one day.
//   mm_replay <slice.itch> <out_prefix>
// Writes <prefix>_summary.json, _fills.csv (all configurations), _orders.csv
// and _path.csv (base configuration), _bins.csv (1-second order flow and mid).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "sim/agent.h"
using namespace sim;

static const uint64_t OPEN = 34200 * SEC, CLOSE = 57600 * SEC;

// One update of Cont-Kukanov-Stoikov order flow imbalance.
static double ofi_step(const Top& a, const Top& b) {
    double e = 0;
    if (b.bid >= a.bid) e += double(b.bidq);
    if (b.bid <= a.bid) e -= double(a.bidq);
    if (b.ask <= a.ask) e -= double(b.askq);
    if (b.ask >= a.ask) e += double(a.askq);
    return e;
}

int main(int argc, char** argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s <slice> <out_prefix>\n", argv[0]); return 1; }
    const std::string pre = argv[2];
    auto ev = load_events(argv[1]);

    std::vector<Agent> agents;
    const std::pair<uint64_t, const char*> lats[] = {{100'000, "100us"}, {0, "0"}, {10'000, "10us"}, {1'000'000, "1ms"}};
    for (double imb : {0.0, 0.3})
        for (auto& [l, ln] : lats) {
            Config c; c.latency_ns = l; c.min_imb = imb;
            c.name = std::string("fifo_") + (imb > 0 ? "joinimb_" : "join_") + ln;
            agents.emplace_back(c);
        }
    { Config c; c.model = FillModel::Touch; c.name = "touch_join_100us"; agents.emplace_back(c); }
    { Config c; c.model = FillModel::ProRata; c.name = "prorata_join_100us"; agents.emplace_back(c); }

    std::vector<std::pair<uint64_t, int64_t>> mids;  // (time, twice the mid)
    FILE* bins = fopen((pre + "_bins.csv").c_str(), "w");
    FILE* path = fopen((pre + "_path.csv").c_str(), "w");
    if (!bins || !path) { perror(pre.c_str()); return 1; }
    fprintf(bins, "sec,ofi,mid,bid,ask,bidq,askq,disp_vol,hidden_vol\n");
    fprintf(path, "sec,pos,pnl,mid\n");
    uint64_t next_bin = OPEN + SEC, next_path = agents[0].cfg.start;
    double ofi = 0; uint64_t dv = 0, hv = 0;
    Top prev;
    L3Book book;
    auto flush_to = [&](uint64_t ts) {
        while (next_bin <= CLOSE && ts >= next_bin) {
            fprintf(bins, "%llu,%.0f,%.5f,%u,%u,%llu,%llu,%llu,%llu\n", (unsigned long long)(next_bin / SEC), ofi,
                    prev.ok() ? double(prev.mid2()) / 20000 : 0.0, prev.bid, prev.ask, (unsigned long long)prev.bidq,
                    (unsigned long long)prev.askq, (unsigned long long)dv, (unsigned long long)hv);
            ofi = 0; dv = hv = 0; next_bin += SEC;
        }
        const Agent& a = agents[0];
        while (next_path <= a.cfg.stop && ts >= next_path) {
            fprintf(path, "%llu,%lld,%.2f,%.5f\n", (unsigned long long)(next_path / SEC), (long long)a.pos,
                    double(a.cash2 + a.pos * a.mid2()) / 20000, double(a.mid2()) / 20000);
            next_path += 30 * SEC;
        }
    };
    replay(ev, book, agents, [&](const Event& e, const L3Book&, const Top& top, const Touched& t) {
        // Bins and path points are closed with the state before this message;
        // the agents have seen this message, which matters only for `path` display.
        flush_to(e.ts);
        const bool rth = e.ts >= OPEN && e.ts < CLOSE;
        if (rth) {
            if (prev.ok() && top.ok()) ofi += ofi_step(prev, top);
            if (e.type == 'E' || (e.type == 'C' && e.flag != 'N')) dv += t.qty;
            if (e.type == 'P') hv += e.shares;
        }
        if (top.ok()) {
            if (mids.empty() || mids.back().second != top.mid2()) mids.push_back({e.ts, top.mid2()});
            prev = top;
        }
    });
    flush_to(CLOSE);
    fclose(bins); fclose(path);

    auto mid_at = [&](uint64_t ts) {  // last mid at or before ts
        auto it = std::upper_bound(mids.begin(), mids.end(), ts, [](uint64_t v, const auto& m) { return v < m.first; });
        return it == mids.begin() ? int64_t(0) : std::prev(it)->second;
    };

    FILE* ff = fopen((pre + "_fills.csv").c_str(), "w");
    FILE* fo = fopen((pre + "_orders.csv").c_str(), "w");
    FILE* fs = fopen((pre + "_summary.json").c_str(), "w");
    if (!ff || !fo || !fs) { perror(pre.c_str()); return 1; }
    fprintf(ff, "config,ts,side,price,qty,kind,ahead,imb,wait_ns,mid2,mid2_1s,mid2_10s,mid2_60s\n");
    fprintf(fo, "id,entry_ts,end_ts,first_fill_ts,side,price,size,filled,ahead,spread,imb,end\n");
    fprintf(fs, "{");
    for (size_t i = 0; i < agents.size(); ++i) {
        Agent& a = agents[i];
        if (!a.finished()) { fprintf(stderr, "agent %s never finished\n", a.cfg.name.c_str()); return 2; }
        const long long residual = (long long)(a.cash2 + a.pos * a.mid2() - (a.spread2 + a.reval2 - a.exit2));
        uint64_t posted = 0, filled_orders = 0, filled_sh = 0;
        for (auto& o : a.orders) { posted += o.size; filled_orders += o.filled > 0; filled_sh += o.filled; }
        fprintf(fs, "%s\"%s\": {\"orders\": %zu, \"orders_touched\": %llu, \"shares_posted\": %llu, \"shares_filled\": %llu, "
                "\"requests\": %llu, \"rejected\": %llu, \"cash_usd\": %.6f, \"spread_usd\": %.6f, \"reval_usd\": %.6f, \"exit_cost_usd\": %.6f, "
                "\"identity_residual\": %lld, \"exit_shares\": %lld, \"inv_at_exit\": %lld, \"exit_short_of_depth\": %s, "
                "\"bought\": %lld, \"sold\": %lld, \"sold_notional_usd\": %.4f, \"exit_sold_notional_usd\": %.4f}",
                i ? ", " : "", a.cfg.name.c_str(), a.orders.size(), (unsigned long long)filled_orders, (unsigned long long)posted,
                (unsigned long long)filled_sh, (unsigned long long)a.requests, (unsigned long long)a.rejected, a.cash2 / 2e4, a.spread2 / 2e4,
                a.reval2 / 2e4, a.exit2 / 2e4, residual, (long long)a.exit_shares, (long long)a.inv_at_exit,
                a.exit_short_of_depth ? "true" : "false", (long long)a.bought, (long long)a.sold, a.sold_notional / 1e4, a.exit_sold_notional / 1e4);
        for (auto& f : a.fills)
            fprintf(ff, "%s,%llu,%c,%u,%u,%d,%u,%.4f,%llu,%lld,%lld,%lld,%lld\n", a.cfg.name.c_str(), (unsigned long long)f.ts, f.side, f.price,
                    f.qty, int(f.kind), f.entry_ahead, f.entry_imb, (unsigned long long)f.wait_ns, (long long)f.mid2,
                    (long long)mid_at(f.ts + SEC), (long long)mid_at(f.ts + 10 * SEC), (long long)mid_at(f.ts + 60 * SEC));
        if (i == 0)
            for (auto& o : a.orders)
                fprintf(fo, "%llu,%llu,%llu,%llu,%c,%u,%u,%u,%u,%u,%.4f,%c\n", (unsigned long long)o.id, (unsigned long long)o.entry_ts,
                        (unsigned long long)o.end_ts, (unsigned long long)o.first_fill_ts, o.side, o.price, o.size, o.filled, o.entry_ahead,
                        o.spread, o.entry_imb, o.end);
    }
    fprintf(fs, "}\n");
    fclose(ff); fclose(fo); fclose(fs);
    return 0;
}
