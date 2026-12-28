"""Replication on new days (docs/METHODS.md section 9) -> results/replication.json.

Runs the unchanged replay on every new day that has arrived, then reports the
same measures for the original panel, the new days and both together. Missing
days are listed. Nothing here has a parameter to choose.
"""
import json, subprocess, sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import analyze_exec, analyze_mm, analyze_ofi
from mm_common import *

era = lambda d: "2019-20" if d < "20210101" else "2021" if d < "20220101" else "2025-26"
CFG = {"base": BASE, "zero": "fifo_join_0", "1ms": "fifo_join_1ms", "touch": "touch_join_100us", "filter": "fifo_joinimb_100us"}


def run(*a):
    return subprocess.run(list(map(str, a)), check=True, capture_output=True, text=True).stdout


def prepare(k):
    d, t = k
    s, pre = SLICES / f"{d}_{t}.itch", SIM / f"{d}_{t}"
    if not Path(f"{pre}_check.json").exists():
        run(ROOT / "build/mm_replay", s, pre)
        Path(f"{pre}_check.json").write_text(run(ROOT / "build/book_check", s, t))
    x = json.loads(run(ROOT / "build/extras", s))["real_makers"]["all"]
    return json.load(open(f"{pre}_check.json")), x, analyze_mm.one(d, t)[0]


def clustered(vals):
    """Mean of month means, SE over months: guards against several days from one month."""
    m = defaultdict(list)
    for d, v in vals.items():
        m[d[:6]].append(v)
    r = mean_se([float(np.mean(v)) for v in m.values()])
    return {"mean": r["mean"], "se": r["se"], "n_months": r["n_days"]}


def main():
    new = [d for d in NEW_DAYS if (SLICES / f"{d}.json").exists()]
    if not new:
        sys.exit("no new day has arrived yet")
    days = sorted(DAYS + new)
    keys = [(d, t) for d in days for t in TICKERS]
    with ThreadPoolExecutor(6) as ex:
        data = dict(zip(keys, ex.map(prepare, keys)))
    ofi, exe = {}, {}
    for e in ("2019-20", "2021", "2025-26"):
        ds = [d for d in days if era(d) == e]
        if not ds:
            continue
        o, x = analyze_ofi.compute(ds), analyze_exec.compute(ds)
        for t in TICKERS:
            for i, d in enumerate(ds):
                if d in new:
                    ofi[(d, t)] = {h: o["tickers"][t][h]["by_day"][i] for h in (1, 10, 60)}
                    exe[(d, t)] = {s: x["tickers"][t][s]["by_day"][i]["bps"] for s in ("twap", "passive")}
    O, E = json.load(open(RESULTS / "ofi.json")), json.load(open(RESULTS / "execution.json"))
    for i, d in enumerate(DAYS):
        for t in TICKERS:
            ofi[(d, t)] = {h: O["tickers"][t][str(h)]["by_day"][i] for h in (1, 10, 60)}
            exe[(d, t)] = {s: E["tickers"][t][s]["by_day"][i]["bps"] for s in ("twap", "passive")}

    def values(d, t):
        chk, real, r = data[(d, t)]
        b = r[BASE]
        px = b["notional"] / b["shares"]              # average fill price, turns $ per share into bps
        v = {"gross_bps_" + n: r[c]["gross_bps"] for n, c in CFG.items()}
        v.update(gross_usd=b["gross"], capture_bps=1e4 * b["capture"] / px, mk_10s_bps=1e4 * b["mk_10s"] / px, real_mk_10s_bps=1e4 * real["mk_10s"] / px,
                 real_capture_bps=1e4 * real["capture"] / px, price=px, spread_bps=1e4 * chk["avg_spread_usd"] / px, participation=b["share_of_displayed_volume"],
                 zero_minus_1ms_bps=r["fifo_join_0"]["gross_bps"] - r["fifo_join_1ms"]["gross_bps"], touch_volume_ratio=r["touch_join_100us"]["shares"] / b["shares"],
                 front_share=chk["exec_front_of_queue"] / chk["exec_session"], r2_10s=ofi[(d, t)][10]["r2"], oos_10s=ofi[(d, t)][10].get("pred_r2_oos"),
                 r2_1s=ofi[(d, t)][1]["r2"], oos_1s=ofi[(d, t)][1].get("pred_r2_oos"), r2_60s=ofi[(d, t)][60]["r2"], oos_60s=ofi[(d, t)][60].get("pred_r2_oos"),
                 twap_bps=exe[(d, t)]["twap"], passive_minus_twap_bps=exe[(d, t)]["passive"] - exe[(d, t)]["twap"])
        return v

    V = {k: values(*k) for k in keys}
    groups = {"original": DAYS, "new": new, "all": days, "2025-26": [d for d in new if era(d) == "2025-26"]}
    names = list(V[keys[0]])
    out = {"days": {g: [iso(d) for d in v] for g, v in groups.items()}, "missing": [iso(d) for d in NEW_DAYS if d not in new],
           "units": "bps are basis points of the average fill price; gross_usd is $ per day; before fees",
           "summary": {g: {t: {m: {**mean_se([V[(d, t)][m] for d in v]), "by_month": clustered({d: V[(d, t)][m] for d in v if V[(d, t)][m] is not None})} for m in names} for t in TICKERS} for g, v in groups.items() if v},
           "portfolio": {g: {n: mean_se([sum(data[(d, t)][2][c]["gross"] for t in TICKERS) for d in v]) for n, c in CFG.items()}
                         | {"zero_minus_1ms": mean_se([sum(data[(d, t)][2]["fifo_join_0"]["gross"] - data[(d, t)][2]["fifo_join_1ms"]["gross"] for t in TICKERS) for d in v])}
                         for g, v in groups.items() if v},
           "by_day": {t: {iso(d): V[(d, t)] for d in days} for t in TICKERS}}
    zero = ["orphan_refs", "duplicate_refs", "oversize_reductions", "crossed_msgs_session", "locked_msgs_session", "engine_mismatch_msgs", "time_backwards", "halt_msgs_session", "orders_left_at_end"]
    nk = [(d, t) for d in new for t in TICKERS]
    out["integrity_new"] = {**{z: sum(data[k][0][z] for k in nk) for z in zero + ["book_messages", "exec_session", "exec_front_of_queue"]}, "ticker_days": len(nk)}
    files = {d: json.load(open(SLICES / f"{d}.json")) for d in new}
    out["files"] = {iso(d): {"source": f["source"], "compressed_bytes": f["compressed_bytes"], "uncompressed_bytes": f["bytes"], "messages": f["frames"], "truncated": f["truncated"]} for d, f in files.items()}
    S = out["summary"]["new"]
    n = lambda f: sum(bool(f(S[t])) for t in TICKERS)
    I = out["integrity_new"]
    out["predictions"] = {
        "a": {"text": "Gross P&L negative on average in at least 4 of 5 tickers", "count": n(lambda s: s["gross_bps_base"]["mean"] < 0), "needed": 4},
        "b": {"text": "No delay beats 1 ms (five tickers together)", "count": int(out["portfolio"]["new"]["zero_minus_1ms"]["mean"] > 0), "needed": 1},
        "c": {"text": "Real passive fills below zero after 10 s in at least 4 of 5 tickers", "count": n(lambda s: s["real_mk_10s_bps"]["mean"] < 0), "needed": 4},
        "d": {"text": "Order flow R² at 10 s above 0.2 in the same window and under 0.01 in the next, every ticker", "count": n(lambda s: s["r2_10s"]["mean"] > 0.2 and (s["oos_10s"]["mean"] or 0) < 0.01), "needed": 5},
        "e": {"text": "Posting beats TWAP in every ticker", "count": n(lambda s: s["passive_minus_twap_bps"]["mean"] < 0), "needed": 5},
        "f": {"text": "At least 98% of trades hit the front of the queue", "count": int(I["exec_front_of_queue"] / I["exec_session"] >= 0.98), "needed": 1}}
    for p in out["predictions"].values():
        p["held"] = p["count"] >= p["needed"]
    write("replication.json", out)
    print("new", len(new), "missing", out["missing"], {k: v["held"] for k, v in out["predictions"].items()})


if __name__ == "__main__":
    main()
