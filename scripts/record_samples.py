"""Sampled windows for the dashboard. Fixed rules (docs/METHODS.md section 11). Writes results/samples.json."""
import json, subprocess
import pandas as pd
from mm_common import *

DAY = "20191230"
REC = str(ROOT / "build" / "record")


def rec(*a):
    return json.loads(subprocess.run([REC, *map(str, a)], check=True, capture_output=True, text=True).stdout)


def pick(t):
    o = pd.read_csv(SIM / f"{DAY}_{t}_orders.csv")
    o = o[(o.entry_ts > 36000e9) & (o.end_ts - o.entry_ts >= 5e9)]
    ids = {}
    for name, x in (("filled", o[o.end == "F"]), ("cancelled", o[(o.end == "R") & (o.filled == 0)])):
        for need in (200, 100, 0):
            y = x[x.ahead >= need]
            if len(y):
                ids[name] = int(y.id.iloc[0])
                break
    return ids


def main():
    out = {"day": iso(DAY), "sampled": "replay: 60 s windows every 250 ms, 10 levels a side; heatmap: 10 min every 1 s, 15 levels a side",
           "replay": {}, "heatmap": {}, "orders": {}}
    for t in TICKERS:
        s = SLICES / f"{DAY}_{t}.itch"
        out["replay"][t] = {"10:00": rec("book", s, 36000, 60, 250, 10), "15:30": rec("book", s, 55800, 60, 250, 10)}
        out["heatmap"][t] = rec("book", s, 36000, 600, 1000, 15)
        ids = pick(t)
        r = {o["id"]: o for o in rec("order", s, *ids.values())["orders"]}
        out["orders"][t] = {k: r[i] for k, i in ids.items()}
    write("samples.json", out, compact=True)


if __name__ == "__main__":
    main()
