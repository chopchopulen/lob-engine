"""Phase 2: order flow imbalance on the fixed parser. Writes results/ofi.json.

Mid change (in ticks of $0.01) on OFI, per ticker-day, at 1 s, 10 s and 60 s.
Explaining uses the same bin; predicting uses the next bin. See docs/METHODS.md section 3.
"""
import numpy as np
import pandas as pd
from mm_common import *

H = [1, 10, 60]


def bins(d, t, h):
    b = pd.read_csv(SIM / f"{d}_{t}_bins.csv")
    assert len(b) == 23400, (d, t, len(b))
    b = b[b.mid > 0]
    g = (b.sec - 34201) // h
    ofi = b.groupby(g).ofi.sum()
    dm = b.groupby(g).mid.last().diff() * 100
    # the first bin has no earlier mid; drop it for explaining
    return ofi.to_numpy(), dm.to_numpy()


def ols(x, y):
    X, Y = x - x.mean(), y - y.mean()
    sxx = (X * X).sum()
    b = (X * Y).sum() / sxx
    r2 = b * b * sxx / (Y * Y).sum()
    return b, y.mean() - b * x.mean(), r2


def compute(days):
    out = {"definition": "Cont-Kukanov-Stoikov OFI; dependent variable is mid change in ticks ($0.01); regular session",
           "days": [iso(d) for d in days], "horizons_s": H, "tickers": {}, "scatter_sample": {}}
    for t in TICKERS:
        out["tickers"][t] = {}
        for h in H:
            per, xy = [], []
            for d in days:
                o, m = bins(d, t, h)
                b, a, r = ols(o[1:], m[1:])
                xp, yp = o[:-1], m[1:]
                bp, ap, rp = ols(xp, yp)
                xy.append((xp, yp))
                per.append({"day": iso(d), "n": len(o) - 1, "slope": b, "r2": r, "pred_slope": bp, "pred_r2": rp})
            for i, p in enumerate(per):  # leave-one-day-out forecast, scored against "no change"
                if len(days) > 1:
                    x = np.concatenate([q[0] for j, q in enumerate(xy) if j != i])
                    y = np.concatenate([q[1] for j, q in enumerate(xy) if j != i])
                    b, a, _ = ols(x, y)
                    xt, yt = xy[i]
                    p["pred_r2_oos"] = 1 - ((yt - a - b * xt) ** 2).sum() / (yt ** 2).sum()
            keys = ["slope", "r2", "pred_slope", "pred_r2", "pred_r2_oos"]
            out["tickers"][t][h] = {"by_day": per, **{k: mean_se([p.get(k) for p in per]) for k in keys}}
        o, m = bins(days[-1], t, 10)
        k = slice(1, None, 4)  # every 4th bin, last day only, for plotting
        out["scatter_sample"][t] = {"day": iso(days[-1]), "horizon_s": 10, "every": 4,
                                    "ofi": o[k].tolist(), "dmid": np.round(m[k], 2).tolist()}
    return out


def main():
    out = compute(available_days("_bins.csv"))
    write("ofi.json", out)
    for t in TICKERS:
        print(t, *[f"{h}s R2 {out['tickers'][t][h]['r2']['mean']:.3f} oos {out['tickers'][t][h]['pred_r2_oos']['mean']:+.4f}" for h in H])


if __name__ == "__main__":
    main()
