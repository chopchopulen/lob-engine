"""Phase 4: execution study. Calibrates on the other days, runs exec_replay,
writes results/execution.json. Design fixed in docs/METHODS.md section 5."""
import io, math, subprocess
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import pandas as pd
from mm_common import *

BIN = str(ROOT / "build" / "exec_replay")
LAMBDAS = [1e-6, 1e-5, 1e-4]
TAU, N = 60.0, 10


def tool(*a):
    return pd.read_csv(io.StringIO(subprocess.run([BIN, *map(str, a)], check=True, capture_output=True, text=True).stdout))


def split(weights, total):
    c = np.rint(np.cumsum(weights) / np.sum(weights) * total).astype(int)
    return np.diff(np.concatenate([[0], c]))


def ac_schedule(parent, lam, sigma2, k):
    """Child sizes minimizing sum k n_j^2 + lam sigma2 tau sum x_j^2 (Almgren-Chriss, no permanent impact)."""
    kap = math.acosh(1 + lam * sigma2 * TAU / (2 * k))  # per interval
    if kap < 1e-6:
        return split(np.ones(N), parent), kap
    x = np.array([math.sinh(min(kap * (N - j), 700)) for j in range(N + 1)])
    return split(x[:-1] - x[1:], parent), kap


def compute(days):
    bins = {(d, t): pd.read_csv(SIM / f"{d}_{t}_bins.csv") for d in days for t in TICKERS}
    parent = {t: max(100, int(round(0.05 * np.mean([bins[(d, t)].disp_vol.sum() for d in days]) / 39 / 100)) * 100) for t in TICKERS}
    keys = [(d, t) for t in TICKERS for d in days]
    sl = lambda d, t: SLICES / f"{d}_{t}.itch"
    with ThreadPoolExecutor(8) as ex:
        cal = dict(zip(keys, ex.map(lambda x: tool("calib", sl(*x), parent[x[1]]), keys)))
    slope, var = {}, {}
    for (d, t), c in cal.items():
        m = c.groupby("k").cost_usd.mean()
        q = m.index.to_numpy() * parent[t] / 10
        slope[(d, t)] = np.polyfit(q, m.to_numpy(), 1)[0]                    # $ per share, per share of child size
        b = bins[(d, t)]
        mid = b.mid[b.sec.between(34800, 57300) & (b.sec % 60 == 0)].to_numpy()
        var[(d, t)] = np.var(np.diff(mid), ddof=1) / 60                      # $^2 per second
    args, params = {}, {}
    for d, t in keys:
        others = [x for x in days if x != d] or days
        k, s2 = np.mean([slope[(x, t)] for x in others]), np.mean([var[(x, t)] for x in others])
        scheds = {"twap": (split(np.ones(N), parent[t]), 0.0)}
        for lam in LAMBDAS:
            scheds[f"ac_{lam:.0e}"] = ac_schedule(parent[t], lam, s2, k)
        params[(d, t)] = {"impact_slope_usd_per_share2": k, "sigma2_usd2_per_s": s2,
                          "schedules": {n: {"shares": v[0].tolist(), "kappa_per_minute": v[1]} for n, v in scheds.items()}}
        args[(d, t)] = [f"{n}:{','.join(map(str, v[0]))}" for n, v in scheds.items()]
    with ThreadPoolExecutor(8) as ex:
        runs = dict(zip(keys, ex.map(lambda x: tool("run", sl(*x), parent[x[1]], *args[x]), keys)))
    out = {"days": [iso(d) for d in days], "parent_shares": parent, "window_s": 600, "starts_per_day": 37, "tickers": {}, "calibration": {},
           "units": "implementation shortfall in basis points of the arrival mid, positive = cost, before fees; buys and sells averaged"}
    for t in TICKERS:
        rows = {}
        for d in days:
            r = runs[(d, t)]
            assert (r.arrival2 > 0).all()
            sg = np.where(r.side == "B", 1, -1)
            r["bps"] = 1e4 * sg * (r.notional2 / r.parent - r.arrival2) / r.arrival2
            r["pf"] = r.passive_shares / r.parent
            for n, g in r.groupby("strategy"):
                rows.setdefault(n, []).append({"day": iso(d), "bps": g.bps.mean(), "sd_within_day": g.bps.std(), "buy": g.bps[g.side == "B"].mean(),
                                               "sell": g.bps[g.side == "S"].mean(), "passive_share": g.pf.mean()})
        tw = [x["bps"] for x in rows["twap"]]
        out["tickers"][t] = {n: {"bps": mean_se([x["bps"] for x in v]), "sd_within_day": mean_se([x["sd_within_day"] for x in v]),
                                 "passive_share": mean_se([x["passive_share"] for x in v]),
                                 "minus_twap": mean_se([x["bps"] - y for x, y in zip(v, tw)]), "by_day": v} for n, v in rows.items()}
        out["calibration"][t] = {iso(d): params[(d, t)] for d in days}
    return out


def main():
    out = compute(available_days("_bins.csv"))
    parent = out["parent_shares"]
    write("execution.json", out)
    for t in TICKERS:
        print(t, parent[t], {n: f"{v['bps']['mean']:.2f}±{v['bps']['se'] or 0:.2f}" for n, v in out["tickers"][t].items()})


if __name__ == "__main__":
    main()
