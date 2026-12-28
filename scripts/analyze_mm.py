"""Phase 3: market-making results. Reads data/sim/*, writes results/mm_replay.json.

Everything is computed per ticker-day first, then averaged over days.
"""
import json
import numpy as np
import pandas as pd
from mm_common import *

REBATES = [0.0, 0.0010, 0.0015, 0.0020, 0.0030, 0.00305]  # 0.0015 is Nasdaq's standard rate, confirmed later: results/fees.json
TAKE_FEE = 0.0030  # Nasdaq's remove fee on every panel day: results/fees.json
HOR = ["1s", "10s", "60s"]
AHEAD_EDGES, AHEAD_LABELS = [-1, 100, 200, 500, 1000, 1e12], ["0-100", "101-200", "201-500", "501-1000", ">1000"]
TOD_EDGES = [34500, 36000, 39600, 43200, 46800, 50400, 54000, 57301]
TOD_LABELS = ["09:35-10", "10-11", "11-12", "12-13", "13-14", "14-15", "15-15:55"]
KIND = {0: "queue", 1: "through", 2: "cross"}


def add_economics(f):
    sg = np.where(f.side == "B", 1.0, -1.0)
    px2 = 2.0 * f.price
    f["capture"] = sg * (f.mid2 - px2) / 2e4                       # $ per share against the mid just before
    for h in HOR:
        f["mk_" + h] = sg * (f["mid2_" + h] - px2) / 2e4           # $ per share kept after h
    f["notional"] = f.price * f.qty / 1e4
    return f


def wavg(f, col):
    q = f.qty.sum()
    return float((f[col] * f.qty).sum() / q) if q else None


def block(f):
    o = {"shares": int(f.qty.sum()), "capture": wavg(f, "capture")}
    for h in HOR:
        o["mk_" + h] = wavg(f, "mk_" + h)
    return o


def one(d, t):
    s = json.load(open(SIM / f"{d}_{t}_summary.json"))
    f = add_economics(pd.read_csv(SIM / f"{d}_{t}_fills.csv"))
    o = pd.read_csv(SIM / f"{d}_{t}_orders.csv")
    b = pd.read_csv(SIM / f"{d}_{t}_bins.csv")
    b = b[(b.sec > 34500) & (b.sec <= 57300)]
    market = int(b.disp_vol.sum())
    res = {}
    for c, v in s.items():
        assert v["identity_residual"] == 0
        g = f[f.config == c]
        sh = v["shares_filled"]
        assert sh == g.qty.sum()
        sec31 = SEC31_PER_USD.get(d, float("nan")) * (v["sold_notional_usd"] + v["exit_sold_notional_usd"])
        gross = v["cash_usd"]
        assert abs(gross - (v["spread_usd"] + v["reval_usd"] - v["exit_cost_usd"])) < 1e-4
        r = block(g)
        r.update(orders=v["orders"], fill_rate_orders=v["orders_touched"] / v["orders"], fill_rate_shares=sh / v["shares_posted"],
                 share_of_displayed_volume=sh / market, gross=gross, spread=v["spread_usd"], reval=v["reval_usd"],
                 exit_cost=v["exit_cost_usd"], sec31=sec31, exit_shares=v["exit_shares"], depth_short=v["exit_short_of_depth"],
                 gross_per_share=gross / sh, gross_bps=1e4 * gross / g.notional.sum(), notional=float(g.notional.sum()),
                 net={f"{x:g}": gross + x * sh - TAKE_FEE * v["exit_shares"] - sec31 for x in REBATES},
                 breakeven_rebate=-(gross - TAKE_FEE * v["exit_shares"] - sec31) / sh)
        r["net_per_share"] = {k: x / sh for k, x in r["net"].items()}
        r["kind"] = {KIND[k]: {**block(x), "share": float(x.qty.sum() / sh)} for k, x in g.groupby("kind")}
        res[c] = r
    g = f[f.config == BASE].copy()
    g["ab"] = pd.cut(g.ahead, AHEAD_EDGES, labels=AHEAD_LABELS)
    g["tod"] = pd.cut(g.ts / 1e9, TOD_EDGES, labels=TOD_LABELS, right=False)
    o["ab"] = pd.cut(o.ahead, AHEAD_EDGES, labels=AHEAD_LABELS)
    o["tod"] = pd.cut(o.entry_ts / 1e9, TOD_EDGES, labels=TOD_LABELS, right=False)
    o["hit"] = o.filled > 0
    o["wait"] = np.where(o.hit, (o.first_fill_ts - o.entry_ts) / 1e9, np.nan)
    o["life"] = (o.end_ts - o.entry_ts) / 1e9
    cuts = {}
    for key, labels in (("ab", AHEAD_LABELS), ("tod", TOD_LABELS)):
        cuts[key] = {}
        for lab in labels:
            x, y = g[g[key] == lab], o[o[key] == lab]
            cuts[key][lab] = {**block(x), "orders": len(y), "fill_rate": float(y.hit.mean()) if len(y) else None,
                              "median_wait_s": float(y.wait.median()) if y.hit.any() else None,
                              "median_life_s": float(y.life.median()) if len(y) else None}
    p = pd.read_csv(SIM / f"{d}_{t}_path.csv")
    path = {"sec": p.sec[::2].tolist(), "pos": p.pos[::2].tolist(), "pnl": p.pnl[::2].round(2).tolist()}
    return res, cuts, path


def agg(rows, key):
    return mean_se([r[key] for r in rows])


def main():
    days = available_days("_summary.json")
    out = {"base": BASE, "days": [iso(d) for d in days], "rebates": REBATES, "take_fee": TAKE_FEE,
           "units": "capture, mk_*, *_per_share in $ per share; gross, spread, reval, exit_cost, sec31, net in $ per day",
           "sec31_per_million_usd": {iso(d): SEC31_PER_USD[d] * 1e6 for d in days}, "configs": {}, "cuts": {}, "by_day": {}}
    data = {(d, t): one(d, t) for d in days for t in TICKERS}
    cfgs = list(data[(days[0], TICKERS[0])][0])
    metr = ["shares", "capture", "mk_1s", "mk_10s", "mk_60s", "orders", "fill_rate_orders", "fill_rate_shares", "share_of_displayed_volume",
            "gross", "spread", "reval", "exit_cost", "sec31", "gross_per_share", "gross_bps", "breakeven_rebate"]
    for t in TICKERS:
        out["configs"][t] = {}
        for c in cfgs:
            rows = [data[(d, t)][0][c] for d in days]
            a = {m: agg(rows, m) for m in metr}
            a["net"] = {r: mean_se([x["net"][r] for x in rows]) for r in rows[0]["net"]}
            a["net_per_share"] = {r: mean_se([x["net_per_share"][r] for x in rows]) for r in rows[0]["net"]}
            a["days_gross_positive"] = sum(x["gross"] > 0 for x in rows)
            a["kind"] = {k: {m: mean_se([x["kind"].get(k, {}).get(m) for x in rows]) for m in ("share", "capture", "mk_1s", "mk_10s", "mk_60s")}
                         for k in KIND.values()}
            out["configs"][t][c] = a
        # Paired by day: difference from the base configuration.
        out["configs"][t]["_paired_vs_base"] = {
            c: {m: mean_se([data[(d, t)][0][c][m] - data[(d, t)][0][BASE][m] for d in days]) for m in ("gross_per_share", "mk_10s", "gross")}
            for c in cfgs if c != BASE}
        out["cuts"][t] = {}
        for key in ("ab", "tod"):
            out["cuts"][t][key] = {lab: {m: mean_se([data[(d, t)][1][key][lab][m] for d in days])
                                         for m in ("shares", "capture", "mk_1s", "mk_10s", "mk_60s", "orders", "fill_rate", "median_wait_s", "median_life_s")}
                                   for lab in data[(days[0], t)][1][key]}
        out["by_day"][t] = {iso(d): {m: data[(d, t)][0][BASE][m] for m in metr + ["net", "exit_shares", "depth_short"]} for d in days}
    # Equal-weight book of all five tickers: one number per day.
    out["portfolio"] = {c: {m: mean_se([sum(data[(d, t)][0][c][m] for t in TICKERS) for d in days]) for m in ("gross", "spread", "reval", "exit_cost", "sec31", "shares")}
                        | {"net": {r: mean_se([sum(data[(d, t)][0][c]["net"][r] for t in TICKERS) for d in days]) for r in map(lambda x: f"{x:g}", REBATES)}}
                        for c in cfgs}
    pg = {c: np.array([sum(data[(d, t)][0][c]["gross"] for t in TICKERS) for d in days]) for c in cfgs}
    out["portfolio_paired"] = {"zero_minus_1ms": mean_se(pg["fifo_join_0"] - pg["fifo_join_1ms"]), "zero_minus_base": mean_se(pg["fifo_join_0"] - pg[BASE]),
                               "filter_minus_base": mean_se(pg["fifo_joinimb_100us"] - pg[BASE]), "touch_minus_base": mean_se(pg["touch_join_100us"] - pg[BASE])}
    write("mm_replay.json", out)
    write("mm_paths.json", {"note": "base configuration, sampled every 60 s", "paths": {t: {iso(d): data[(d, t)][2] for d in days} for t in TICKERS}}, compact=True)
    for t in TICKERS:
        for c in cfgs:
            a = out["configs"][t][c]
            print(f"{t} {c:20} cap {a['capture']['mean']*100:6.3f}c mk10 {a['mk_10s']['mean']*100:7.3f}c gross/sh {a['gross_per_share']['mean']*100:7.3f}±{(a['gross_per_share']['se'] or 0)*100:.3f}c  $/day {a['gross']['mean']:9.0f}")


if __name__ == "__main__":
    main()
