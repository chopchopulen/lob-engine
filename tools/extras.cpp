// extras: follow-up studies of docs/METHODS.md section 8.  extras <slice>  -> JSON on stdout
#include <algorithm>
#include <cstdio>
#include <unordered_map>
#include "sim/agent.h"
using namespace sim;

struct Acc {  // share-weighted sums, in half price units
    int64_t n = 0, q = 0; double cap = 0, m[3] = {0, 0, 0};
    void out(const char* k, bool first) const {
        double d = q ? double(q) * 2e4 : 1;
        printf("%s\"%s\": {\"trades\": %lld, \"shares\": %lld, \"capture\": %.8f, \"mk_1s\": %.8f, \"mk_10s\": %.8f, \"mk_60s\": %.8f}", first ? "" : ", ", k,
               (long long)n, (long long)q, cap / d, m[0] / d, m[1] / d, m[2] / d);
    }
};

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    auto ev = load_events(argv[1]);
    const uint64_t A = 34500 * SEC, Z = 57300 * SEC;
    const uint32_t sizes[] = {1, 10, 100, 500};
    std::vector<Agent> ag;
    for (uint32_t s : sizes) { Config c; c.size = s; c.max_inv = 5 * int64_t(s); ag.emplace_back(c); }
    struct Real { uint64_t ts; int64_t mid2; uint32_t px, q; int8_t sg; int8_t bucket; };
    std::vector<Real> real;
    std::vector<std::pair<uint64_t, int64_t>> mids;
    std::unordered_map<uint64_t, int8_t> joined;  // real orders that joined the best price -> bucket of shares ahead
    Top prev; L3Book book;
    auto bucket = [](uint64_t a) { return int8_t(a <= 100 ? 0 : a <= 200 ? 1 : a <= 500 ? 2 : a <= 1000 ? 3 : 4); };
    replay(ev, book, ag, [&](const Event& e, const L3Book& b, const Top& top, const Touched& t) {
        if ((e.type == 'E' || e.type == 'C') && t.found && e.ts >= A && e.ts < Z && prev.ok() && e.flag != 'N') {
            auto it = joined.find(e.ref);
            real.push_back({e.ts, prev.mid2(), e.type == 'C' ? e.price : t.price, t.qty, int8_t(t.side == 'B' ? 1 : -1), it == joined.end() ? int8_t(-1) : it->second});
        }
        if (e.type == 'D' || e.type == 'U') joined.erase(e.ref);
        const uint64_t ref = e.type == 'U' ? e.ref2 : e.ref;
        const char side = e.type == 'U' ? t.side : e.side;
        if ((e.type == 'A' || e.type == 'F' || (e.type == 'U' && t.found)) && prev.ok() && e.price == (side == 'B' ? prev.bid : prev.ask)) {
            const uint64_t lvl = b.shares_at(side, e.price);
            if (lvl > e.shares) joined[ref] = bucket(lvl - e.shares);
        }
        if (top.ok()) { if (mids.empty() || mids.back().second != top.mid2()) mids.push_back({e.ts, top.mid2()}); prev = top; }
    });
    auto mid_at = [&](uint64_t ts) {
        auto it = std::upper_bound(mids.begin(), mids.end(), ts, [](uint64_t v, const auto& m) { return v < m.first; });
        return std::prev(it)->second;
    };
    const uint64_t H[3] = {SEC, 10 * SEC, 60 * SEC};
    auto put = [&](Acc& a, uint64_t ts, int64_t mid2, uint32_t px, uint32_t q, int sg) {
        ++a.n; a.q += q; a.cap += double(sg * (mid2 - 2 * int64_t(px))) * q;
        for (int k = 0; k < 3; ++k) a.m[k] += double(sg * (mid_at(ts + H[k]) - 2 * int64_t(px))) * q;
    };
    Acc all, b[5];
    for (auto& r : real) { put(all, r.ts, r.mid2, r.px, r.q, r.sg); if (r.bucket >= 0) put(b[r.bucket], r.ts, r.mid2, r.px, r.q, r.sg); }
    printf("{\"real_makers\": {"); all.out("all", true);
    const char* L[] = {"0-100", "101-200", "201-500", "501-1000", ">1000"};
    for (int i = 0; i < 5; ++i) b[i].out(L[i], false);
    printf("}, \"sizes\": {");
    for (size_t i = 0; i < ag.size(); ++i) {
        Acc a; for (auto& f : ag[i].fills) put(a, f.ts, f.mid2, f.price, f.qty, f.side == 'B' ? 1 : -1);
        printf("%s\"%u\": {\"gross\": %.6f, ", i ? ", " : "", sizes[i], ag[i].cash2 / 2e4); a.out("fills", true); printf("}");
    }
    printf("}}\n");
}
