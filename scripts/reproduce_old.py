"""Rerun the July OFI and trade-classification studies in a temporary copy, on
the same archived inputs, and compare with the committed outputs.
Then rerun classification on rebuilt trade files. Writes results/reproduction.json."""
import re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import pandas as pd
from mm_common import *


def same(a, b):
    if a.read_bytes() == b.read_bytes():
        return "identical"
    if a.suffix == ".csv":
        x, y = pd.read_csv(a), pd.read_csv(b)
        if x.shape == y.shape and all(np.allclose(x[c], y[c], rtol=1e-12, atol=1e-12, equal_nan=True) if x[c].dtype.kind in "fi" else (x[c].astype(str) == y[c].astype(str)).all() for c in x):
            return "equal to rounding (1e-12)"
    return "different"


def run(kind, trades=None):
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        (t / "data").symlink_to(ROOT / "data")
        (t / "results").mkdir(); (t / "analytics").mkdir()
        shutil.copytree(ROOT / "scripts", t / "scripts")
        for p in (ROOT / "analytics").glob("vpin_p*.py"): shutil.copy(p, t / "analytics")
        if trades: (t / "analytics/trades").symlink_to(trades)
        cmd = "scripts/ofi_panel_study.py" if kind == "ofi" else "analytics/vpin_panel.py"
        log = subprocess.run([sys.executable, cmd], cwd=t, check=True, capture_output=True, text=True).stdout
        d = "results" if kind == "ofi" else "analytics"
        cmp = {f"{d}/{p.name}": same(p, ROOT / d / p.name) for p in sorted((t / d).glob("panel_*.*")) if (ROOT / d / p.name).exists()}
        return cmp, log


def main():
    with ThreadPoolExecutor(3) as ex:
        a, b, c = ex.submit(run, "ofi"), ex.submit(run, "vpin", ROOT / "analytics/trades"), ex.submit(run, "vpin", ROOT / "data/trades")
        (ofi, _), (old, lo), (_, ln) = a.result(), b.result(), c.result()
    g = lambda log: {"bvc_mae": float(re.search(r"BVC MAE=([\d.]+)", log)[1]), "lr_whole": float(re.search(r"tautology\): ([\d.]+)", log)[1]),
                     "lr_c_only": float(re.search(r"n_buckets_with_c=\d+\): ([\d.]+)", log)[1]), "amzn_c_trades": int(re.search(r"AMZN\s+(\d+)\s+True", log)[1])}
    f = "trades_AMZN_03272019.csv"
    n = lambda p: sum(1 for _ in open(p)) - 1
    types = json.load(open(RESULTS / "integrity.json"))["files"]["2019-12-30"]["types"]
    write("reproduction.json", {"files": {**ofi, **old}, "july_inputs": g(lo), "rebuilt_inputs": g(ln),
          "truncated_file": {"name": f, "july_rows": n(ROOT / "analytics/trades" / f) , "rebuilt_rows": n(ROOT / "data/trades" / f)},
          "parse_callback_messages_20191230": sum(types[k] for k in "AFDUECX")})
    print(open(RESULTS / "reproduction.json").read())


if __name__ == "__main__":
    main()
