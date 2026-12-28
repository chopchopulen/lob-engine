"""Follow-up studies (docs/METHODS.md section 8). Writes results/extras.json."""
import json, subprocess
from concurrent.futures import ThreadPoolExecutor
import pandas as pd
from mm_common import *

KS = ["capture", "mk_1s", "mk_10s", "mk_60s", "shares"]
EDGES, LAB = [-0.01, 0.2, 0.4, 0.6, 0.8, 1.01], ["0-20%", "20-40%", "40-60%", "60-80%", "80-100%"]


def signal(d, t):
    b = pd.read_csv(SIM / f"{d}_{t}_bins.csv")
    x = (b.bidq / (b.bidq + b.askq)).where(b.mid > 0)
    g = pd.cut(x, EDGES, labels=LAB)
    return {h: (100 * (b.mid.shift(-h) - b.mid)).groupby(g, observed=False).mean().to_dict() for h in (1, 10)}


def main():
    days = available_days("_bins.csv")
    keys = [(d, t) for t in TICKERS for d in days]
    with ThreadPoolExecutor(8) as ex:
        R = dict(zip(keys, ex.map(lambda k: json.loads(subprocess.run([ROOT / "build/extras", SLICES / f"{k[0]}_{k[1]}.itch"], check=True, capture_output=True, text=True).stdout), keys)))
    mm = json.load(open(RESULTS / "mm_replay.json"))
    out = {"days": [iso(d) for d in days], "units": "$ per share; imbalance signal in ticks of $0.01", "real_makers": {}, "real_minus_sim": {}, "sizes": {}, "signal": {}}
    for t in TICKERS:
        rows = [R[(d, t)] for d in days]
        out["real_makers"][t] = {b: {k: mean_se([r["real_makers"][b][k] if r["real_makers"][b]["shares"] else None for r in rows]) for k in KS} for b in rows[0]["real_makers"]}
        sim = [mm["by_day"][t][iso(d)] for d in days]
        out["real_minus_sim"][t] = {k: mean_se([r["real_makers"]["all"][k] - s[k] for r, s in zip(rows, sim)]) for k in KS[:4]}
        out["sizes"][t] = {s: {**{k: mean_se([r["sizes"][s]["fills"][k] for r in rows]) for k in KS},
                               "gross_per_share": mean_se([r["sizes"][s]["gross"] / r["sizes"][s]["fills"]["shares"] for r in rows])} for s in rows[0]["sizes"]}
        for r, s in zip(rows, sim):  # the size-100 run must equal the base run exactly
            assert abs(r["sizes"]["100"]["gross"] - s["gross"]) < 1e-3
        sg = [signal(d, t) for d in days]
        out["signal"][t] = {h: {b: mean_se([x[h][b] for x in sg]) for b in LAB} for h in (1, 10)}
    write("extras.json", out)
    p = lambda o: f"{o['mean']*100:7.3f}±{o['se']*100:.3f}"
    for t in TICKERS:
        print(t, "REAL cap", p(out["real_makers"][t]["all"]["capture"]), "mk1", p(out["real_makers"][t]["all"]["mk_1s"]), "mk10", p(out["real_makers"][t]["all"]["mk_10s"]), "mk60", p(out["real_makers"][t]["all"]["mk_60s"]))
        print("   real mk10 by ahead", {b: p(v["mk_10s"]) for b, v in out["real_makers"][t].items() if b != "all"})
        print("   sim  mk10 by ahead", {b: p(v["mk_10s"]) for b, v in mm["cuts"][t]["ab"].items() if v["mk_10s"]["mean"] is not None})
        print("   sizes gross/sh", {s: p(v["gross_per_share"]) for s, v in out["sizes"][t].items()}, "mk10", {s: p(v["mk_10s"]) for s, v in out["sizes"][t].items()})
        print("   signal 1s", {b: round(v["mean"], 3) for b, v in out["signal"][t][1].items()})
        b=mm["configs"][t]["fifo_join_100us"]; print("   kinds", {k: (round(v["share"]["mean"],3), p(v["mk_10s"])) for k,v in b["kind"].items()}, "part", round(b["share_of_displayed_volume"]["mean"],3), "BE", p(b["breakeven_rebate"]), "days+", b["days_gross_positive"])
        print("   paired vs base", {c: p(v["gross_per_share"]) for c, v in mm["configs"][t]["_paired_vs_base"].items()})
    print({c: (round(v["gross"]["mean"]), round(v["gross"]["se"]), {r: round(x["mean"]) for r, x in v["net"].items()}) for c, v in mm["portfolio"].items()})


if __name__ == "__main__":
    main()
