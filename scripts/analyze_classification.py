"""Trade classification on equal terms. Writes results/trade_classification.json.

The July write-up compared BVC scored on all labelable volume (1,712 buckets)
with Lee-Ready scored on 'C' trades only (870 buckets, under 1% of volume).
Those are different targets. Here every method is scored on the same buckets
and the same target, next to a baseline that always answers 0.5.
"""
import os, sys
import numpy as np
import pandas as pd
from mm_common import *

os.chdir(ROOT)
sys.path.insert(0, str(ROOT / "analytics"))
import vpin_panel as vp

vp.TRADES_DIR = "data/trades"  # regenerated: the July AMZN 2019-03-27 file was truncated (AUDIT.md)


def main():
    per_td, missing = vp.load_all()
    assert not missing, missing
    tbl2, scored = vp.task2(per_td)
    rows = []
    for (t, d), df in scored.items():
        b, _ = vp.bucket_series(df, adv_divisor=50, window=50)
        b = b.dropna(subset=["gt_buy_frac"]).copy()
        b["ticker"], b["day"] = t, f"{d[4:]}-{d[:2]}-{d[2:4]}"
        rows.append(b)
    p = pd.concat(rows, ignore_index=True)
    c = p.dropna(subset=["lr_buy_frac_c", "gt_buy_frac_c"])
    targets = {"all_labelable": (p, "gt_buy_frac", {"bvc": "bvc_buy_frac", "lee_ready": "lr_buy_frac"}),
               "c_trades_only": (c, "gt_buy_frac_c", {"bvc": "bvc_buy_frac", "lee_ready": "lr_buy_frac_c"})}
    out = {"targets": {}, "note": "mean absolute error of the buy fraction per volume bucket; ± SE over days of the daily mean across tickers"}
    for name, (x, gt, m) in targets.items():
        r = {"buckets": len(x), "methods": {}}
        errs = {k: (x[v] - x[gt]).abs() for k, v in m.items()} | {"always_half": (0.5 - x[gt]).abs()}
        for k, e in errs.items():
            r["methods"][k] = {"pooled_mae": float(e.mean()), "by_day": mean_se(e.groupby(x.day).mean()),
                               "by_ticker": {t: float(v) for t, v in e.groupby(x.ticker).mean().items()}}
        r["bvc_corr_with_truth"] = {t: float(np.corrcoef(g.bvc_buy_frac, g[gt])[0, 1]) for t, g in x.groupby("ticker")}
        out["targets"][name] = r
    acc = tbl2
    out["c_trade_accuracy"] = {r.ticker: {"n": int(r.pooled_c_n), "away_from_mid_pct": r.quote_agree_pct, "away_n": int(r.quote_n),
                                          "at_midpoint_pct": r.tick_agree_pct, "mid_n": int(r.tick_n)} for r in acc.itertuples()}
    hid = vp.task1(per_td)[0]
    out["hidden_pct"] = dict(zip(hid.ticker, hid.hidden_pct))
    out["volume_mix"] = {"E": float(p.e_frac.mean()), "C": float(p.c_frac.mean()), "P": float(p.p_frac.mean())}
    write("trade_classification.json", out)
    for k, v in out["targets"].items():
        print(k, v["buckets"], {a: (round(b["pooled_mae"], 4), round(b["by_day"]["se"], 4)) for a, b in v["methods"].items()}, v["bvc_corr_with_truth"])


if __name__ == "__main__":
    main()
