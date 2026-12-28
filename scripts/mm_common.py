"""Shared helpers for the market-making study. Unit of inference: the trading day."""
import json, math, os
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
SIM, SLICES, RESULTS = ROOT / "data" / "sim", ROOT / "data" / "slices", ROOT / "results"
DAYS = ["20190130", "20190327", "20190730", "20190830", "20191030", "20191230", "20200130"]
# Replication days (docs/METHODS.md 9) and their names in Nasdaq's public archive.
NEW_DAYS = {"20191018": "S101819-v50.txt.gz", "20210713": "S071321-v50.txt.gz", "20210813": "S081321-v50.txt.gz",
            **{f"202512{d:02d}": f"S12{d:02d}25-v50.txt.gz" for d in (8, 9, 10, 11, 12, 16, 17, 18)},
            "20260515": "itch50_05_15.gz", "20260518": "itch50_05_18.gz", "20260612": "S061226-v50.txt.gz"}
TICKERS = ["AAPL", "AMZN", "ETSY", "NFLX", "WDAY"]
BASE = "fifo_join_100us"
SEC31_PER_USD = {d: (13.00e-6 if d < "20190416" else 20.70e-6) for d in DAYS}


def iso(d):
    return f"{d[:4]}-{d[4:6]}-{d[6:]}"


def mean_se(xs):
    """Mean and standard error over days; every day's value is kept alongside."""
    v = np.array([x for x in xs if x is not None and np.isfinite(x)], float)
    n = len(v)
    if n == 0:
        return {"mean": None, "se": None, "n_days": 0}
    return {"mean": float(v.mean()), "se": float(v.std(ddof=1) / math.sqrt(n)) if n > 1 else None, "n_days": n}


def clean(o):
    """Round floats and drop NaN so that the JSON is valid and compact."""
    if isinstance(o, dict):
        return {str(k): clean(v) for k, v in o.items()}
    if isinstance(o, (list, tuple)):
        return [clean(v) for v in o]
    if isinstance(o, (np.integer,)):
        return int(o)
    if isinstance(o, (float, np.floating)):
        return None if not math.isfinite(o) else float(f"{float(o):.8g}")
    return o


def write(name, obj, compact=False):
    RESULTS.mkdir(exist_ok=True)
    with open(RESULTS / name, "w") as f:
        json.dump(clean(obj), f, **({"separators": (",", ":")} if compact else {"indent": 1}))
        f.write("\n")


def available_days(suffix):
    return [d for d in DAYS if all((SIM / f"{d}_{t}{suffix}").exists() for t in TICKERS)]
