// Tests for the queue-aware replay. Every expected number below was worked out
// by hand from the message sequence. Usage: mm_test [slice.itch ...]
// With slices, the invariants are also checked on real data.
#include <cstdio>
#include <cstdlib>
#include <map>
#include "book/order_book.h"
#include "sim/agent.h"
using namespace sim;

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

static const uint64_t T0 = 36000 * SEC;  // 10:00
struct Tape {
    std::vector<Event> ev;
    uint64_t t = T0;
    Event& push(char type, uint64_t dt_ns) { t += dt_ns; Event e; e.type = type; e.ts = t; ev.push_back(e); return ev.back(); }
    void add(uint64_t dt, uint64_t ref, char side, uint32_t sh, uint32_t px) { auto& e = push('A', dt); e.ref = ref; e.side = side; e.shares = sh; e.price = px; }
    void exec(uint64_t dt, uint64_t ref, uint32_t sh) { auto& e = push('E', dt); e.ref = ref; e.shares = sh; }
    void cancel(uint64_t dt, uint64_t ref, uint32_t sh) { auto& e = push('X', dt); e.ref = ref; e.shares = sh; }
    void del(uint64_t dt, uint64_t ref) { push('D', dt).ref = ref; }
    void rep(uint64_t dt, uint64_t ref, uint64_t ref2, uint32_t sh, uint32_t px) { auto& e = push('U', dt); e.ref = ref; e.ref2 = ref2; e.shares = sh; e.price = px; }
    void hidden(uint64_t dt, uint32_t sh, uint32_t px) { auto& e = push('P', dt); e.shares = sh; e.price = px; }
};
static const uint64_t MS = 1'000'000;
static const uint32_t B = 1000000, A = 1000200, TICK = 100;  // $100.00 / $100.02

static Config cfg(uint64_t lat = 0) { Config c; c.latency_ns = lat; c.start = T0; c.stop = T0 + 3600 * SEC; return c; }
static Agent run(const Tape& tp, Config c) {
    L3Book b; std::vector<Agent> a{Agent(c)};
    replay(tp.ev, b, a, [](auto&&...) {});
    return a[0];
}
// 300 shares bid (two orders), 200 offered; the agent joins both sides behind them.
static Tape base() { Tape t; t.add(0, 1, 'B', 100, B); t.add(0, 2, 'B', 200, B); t.add(0, 3, 'S', 200, A); return t; }

static void identity(const Agent& a) {
    // cash + inventory x mark == spread + revaluation - exit cost, exactly
    CHECK(a.cash2 + a.pos * a.mid2() == a.spread2 + a.reval2 - a.exit2);
}

static void test_queue_ahead_and_fill() {
    Tape t = base();
    t.add(MS, 4, 'B', 500, B);     // arrives behind me
    t.exec(MS, 1, 100);            // ahead 300 -> 200
    t.cancel(MS, 2, 150);          // ahead 200 -> 50
    t.cancel(MS, 4, 400);          // behind me: no change
    t.exec(MS, 2, 50);             // ahead 50 -> 0, no fill yet
    CHECK(run(t, cfg()).fills.empty());
    CHECK(run(t, cfg()).side(0).live.ahead == 0);  // cancels behind me must not count
    t.exec(MS, 4, 30);             // order behind me trades: I would have had these 30
    Agent a = run(t, cfg());
    CHECK(a.fills.size() == 1 && a.fills[0].qty == 30 && a.fills[0].price == B);
    CHECK(a.fills[0].kind == FillKind::Queue && a.fills[0].entry_ahead == 300);
    CHECK(a.fills[0].wait_ns == 6 * MS);
    CHECK(a.spread2 == 30 * 200);  // half-spread of one tick x 30 shares, in half price units
    CHECK(a.pos == 30);
    t.exec(MS, 4, 70);             // the remaining 70 fill, never more than my size
    a = run(t, cfg());
    CHECK(a.pos == 100 && a.fills.size() == 2);
    identity(a);
}

static void test_replace_goes_to_back() {
    Tape t = base();
    t.rep(MS, 1, 9, 100, B);       // order 1 re-enters behind me: ahead 300 -> 200
    t.exec(MS, 2, 200);            // ahead -> 0
    t.exec(MS, 9, 40);             // behind me now
    Agent a = run(t, cfg());
    CHECK(a.pos == 40);
}

static void test_fill_models_differ() {
    Tape t = base();
    t.add(MS, 4, 'B', 300, B);     // level 600, I am at 300
    t.cancel(MS, 4, 300);          // behind me. fifo ahead stays 300; pro-rata 300 - 300*300/600 = 150
    t.exec(MS, 1, 100);            // fifo 200, pro-rata 50, touch fills 100
    t.exec(MS, 2, 120);            // fifo 80, pro-rata: 50 ahead then 70 to me
    Config c = cfg();
    CHECK(run(t, c).pos == 0);
    c.model = FillModel::ProRata; CHECK(run(t, c).pos == 70);
    c.model = FillModel::Touch; CHECK(run(t, c).pos >= 100);
}

static void test_through_and_cross() {
    Config slow = cfg(50 * MS);
    Tape t = base();
    t.add(100 * MS, 5, 'B', 100, B - TICK);  // next level down
    t.del(MS, 1); t.del(MS, 2);              // best bid falls; my order at B is stale for 50 ms
    Tape u = t, h = t;
    t.exec(MS, 5, 60);                       // displayed trade below my price
    Agent a = run(t, slow);
    CHECK(a.fills.size() == 1 && a.fills[0].kind == FillKind::Through && a.fills[0].qty == 60 && a.fills[0].price == B);
    CHECK(a.spread2 == 60 * int64_t((B - TICK) + A - 2 * B));  // mid is now 100.005: half a tick
    identity(a);
    u.add(MS, 6, 'S', 80, B);                // a seller posts at my price: would have hit me
    a = run(u, slow);
    CHECK(a.fills.size() == 1 && a.fills[0].kind == FillKind::Cross && a.fills[0].qty == 80);
    identity(a);
    h.hidden(MS, 25, B - 50);                // hidden trade below my price
    CHECK(run(h, slow).pos == 25);
    Tape g = base(); g.hidden(MS, 25, B);    // hidden trade AT my price: ignored
    CHECK(run(g, cfg()).pos == 0);
}

static void test_latency() {
    // Best bid rises at 100 ms. With 5 ms latency my new bid is only behind what
    // is there when it arrives.
    Tape t = base();
    t.add(100 * MS, 5, 'B', 100, B + TICK);
    t.add(2 * MS, 6, 'B', 70, B + TICK);
    t.add(10 * MS, 7, 'B', 500, B + TICK);
    t.exec(MS, 5, 100); t.exec(MS, 6, 70); t.exec(MS, 7, 10);
    Agent a0 = run(t, cfg(0)), a5 = run(t, cfg(5 * MS));
    CHECK(a0.fills.size() >= 1 && a0.fills[0].entry_ahead == 100 && a0.fills[0].qty == 70);
    CHECK(a5.fills.size() == 1 && a5.fills[0].entry_ahead == 170 && a5.fills[0].qty == 10);
    // Requests may not act inside a burst sharing one timestamp, even at L=0.
    Tape s = base();
    s.add(0, 5, 'B', 10, B + TICK); s.exec(0, 5, 10);
    CHECK(run(s, cfg(0)).orders.empty());
}

static void test_inventory_limit_and_exit() {
    Tape t = base();
    t.add(MS, 4, 'B', 100000, B);
    t.exec(MS, 1, 100); t.exec(MS, 2, 200);
    for (int i = 0; i < 20; ++i) t.exec(MS, 4, 1000);
    Config c = cfg(); c.stop = t.t + 10 * SEC;
    Agent mid = run(t, c);
    CHECK(mid.pos <= 500 && mid.pos >= 100);
    t.add(20 * SEC, 99, 'B', 1, B - 5 * TICK);  // first message after the stop: flatten
    Agent a = run(t, c);
    CHECK(a.finished() && a.pos == 0 && a.exit_shares == a.inv_at_exit && a.inv_at_exit == mid.pos);
    CHECK(a.exit2 == a.inv_at_exit * int64_t(A - B));  // sells at the bid: one half-spread each (x2 units)
    identity(a);
}

static void test_parent_order() {
    // Buy 150 passively: 40 fill in the queue, 110 cross at the deadline.
    Tape t = base();
    t.add(MS, 4, 'B', 40, B);
    t.exec(MS, 1, 100); t.exec(MS, 2, 200); t.exec(MS, 4, 40);
    t.add(MS, 5, 'B', 10, B);
    Config c = cfg(); c.parent = 150; c.sell = false; c.stop = T0 + SEC;
    t.add(2 * SEC, 6, 'B', 10, B - TICK);
    Agent a = run(t, c);
    CHECK(a.finished() && a.pos == 150 && a.exit_shares == 110);
    CHECK(a.cash2 == -2 * (40LL * B + 110LL * A));
    identity(a);
}

static void test_walk() {
    L3Book b; b.add(1, 'S', 100, A); b.add(2, 'S', 50, A + TICK); b.add(3, 'B', 10, B);
    CHECK(Agent::walk(b, 'B', 120) == 100LL * A + 20LL * (A + TICK));
    bool shortd = false; Agent::walk(b, 'S', 11, &shortd); CHECK(shortd);
}

// ── Real-data invariants ─────────────────────────────────────────────────────
static void test_slice(const std::string& path) {
    auto ev = load_events(path);
    // 1. The replayed book is identical with no agents, with zero-size agents, and with real ones.
    auto digests = [&](std::vector<Agent> ag, std::vector<Agent>* out = nullptr) {
        L3Book b; uint64_t h = 0; size_t i = 0;
        replay(ev, b, ag, [&](const Event&, const L3Book& bk, const Top& tp, const Touched&) {
            h = h * 1099511628211ULL ^ (uint64_t(tp.bid) << 32 | tp.ask) ^ tp.bidq * 31 ^ tp.askq * 17;
            if (++i % 2000 == 0) h = h * 31 + bk.digest();   // full queue contents
        });
        if (out) *out = std::move(ag);
        return h;
    };
    Config zero; zero.size = 0;
    Config real, fast, touch, pro; fast.latency_ns = 0; touch.model = FillModel::Touch; pro.model = FillModel::ProRata;
    std::vector<Agent> za, ra;
    const uint64_t none = digests({});
    CHECK(none == digests({Agent(zero)}, &za));
    CHECK(none == digests({Agent(real), Agent(fast), Agent(touch), Agent(pro)}, &ra));
    CHECK(za[0].fills.empty() && za[0].pos == 0 && za[0].orders.size() > 100);

    // 2. Queue fills at a price never exceed shares executed there; same for through and cross.
    std::map<std::pair<char, uint32_t>, int64_t> traded, mine;
    std::map<uint64_t, int64_t> by_ts_trade, by_ts_mine;
    { L3Book b; std::vector<Agent> n;
      replay(ev, b, n, [&](const Event& e, const L3Book&, const Top&, const Touched& t) {
        if (e.type == 'E' || e.type == 'C') { traded[{t.side, t.price}] += t.qty; by_ts_trade[e.ts] += t.qty; }
        else if (e.type == 'P' || e.type == 'A' || e.type == 'F' || e.type == 'U') by_ts_trade[e.ts] += e.shares; }); }
    for (auto& a : ra) {
        mine.clear(); by_ts_mine.clear();
        for (auto& f : a.fills) { if (f.kind == FillKind::Queue) mine[{f.side, f.price}] += f.qty; by_ts_mine[f.ts] += f.qty; }
        for (auto& [k, q] : mine) CHECK(q <= traded[k]);
        for (auto& [k, q] : by_ts_mine) CHECK(q <= 2 * by_ts_trade[k]);  // at most one fill per side per message
        // 3. Accounting identity, inventory limit, flat at the end, queue never negative.
        identity(a);
        CHECK(a.pos == 0 && a.finished());
        int64_t p = 0;
        for (auto& f : a.fills) { p += f.side == 'B' ? int64_t(f.qty) : -int64_t(f.qty); CHECK(p <= 500 && p >= -500); }
        CHECK(p == a.inv_at_exit);
        CHECK(a.min_ahead > -1e-6);
        for (auto& o : a.orders) CHECK(o.filled <= o.size && o.end != 0);
    }
    // 4. Being filled on touch is never slower to trade than waiting in the queue.
    int64_t vf = 0, vt = 0;
    for (auto& f : ra[0].fills) vf += f.qty;
    for (auto& f : ra[2].fills) vt += f.qty;
    CHECK(vt >= vf);
    printf("PASS real-data invariants %s\n", path.c_str());
}

int main(int argc, char** argv) {
    test_queue_ahead_and_fill(); puts("PASS queue position and fills");
    test_replace_goes_to_back(); puts("PASS replace loses priority");
    test_fill_models_differ(); puts("PASS fill models");
    test_through_and_cross(); puts("PASS through and cross fills");
    test_latency(); puts("PASS latency");
    test_inventory_limit_and_exit(); puts("PASS inventory limit and exit");
    test_parent_order(); puts("PASS parent order");
    test_walk(); puts("PASS book walk");
    for (int i = 1; i < argc; ++i) test_slice(argv[i]);
    printf("%d checks passed\n", checks);
}
