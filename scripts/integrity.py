"""Phase 0: collect per-day integrity checks and reproduction checks into
results/integrity.json.

Reproduction: runs the existing binaries on the slices and compares their CSVs,
byte for byte, with the ones archived in data/ and analytics/trades/ in July."""
import filecmp, json, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from mm_common import *

OLD = Path.home() / "Desktop/lob-engine/NASDAQ ITCH 50 Jan 30 2020"


def mdy(d):
    return d[4:] + d[:4]


def raw(d):
    for p in (ROOT / f"data/raw/{mdy(d)}.NASDAQ_ITCH50", ROOT / f"data/raw/{mdy(d)}.NASDAQ_ITCH50.gz", OLD if d == "20200130" else None):
        if p and p.exists():
            return p


def reproduce(x):
    d, t = x
    s = str(SLICES / f"{d}_{t}.itch")
    with tempfile.TemporaryDirectory() as tmp:
        a, b = f"{tmp}/f.csv", f"{tmp}/t.csv"
        subprocess.run([ROOT / "build/lob_engine", s, t, a], check=True, capture_output=True)
        subprocess.run([ROOT / "build/vpin_extract", s, t, b], check=True, capture_output=True)
        return {"features_identical": filecmp.cmp(a, ROOT / f"data/features_{t}_{mdy(d)}.csv", shallow=False),
                "trades_identical": filecmp.cmp(b, ROOT / f"analytics/trades/trades_{t}_{mdy(d)}.csv", shallow=False)}


def main():
    days = available_days("_check.json")
    out = {"venue": "Nasdaq (XNAS) TotalView-ITCH 5.0", "files": {}, "checks": {}, "reproduction": {}}
    for d in days:
        j, p = json.load(open(SLICES / f"{d}.json")), raw(d)
        out["files"][iso(d)] = {"path": str(p).replace(str(Path.home()), "~").replace("~/Desktop/lob-engine-v3/lob-engine/", ""),
                                "bytes_on_disk": p.stat().st_size, "uncompressed_bytes": j["bytes"], "frames": j["frames"],
                                "malformed": j["malformed"], "truncated": j["truncated"], "types": j["types"]}
        out["checks"][iso(d)] = {t: json.load(open(SIM / f"{d}_{t}_check.json")) for t in TICKERS}
    keys = [(d, t) for d in days for t in TICKERS]
    with ThreadPoolExecutor(8) as ex:
        for (d, t), r in zip(keys, ex.map(reproduce, keys)):
            out["reproduction"].setdefault(iso(d), {})[t] = r
    zero = ["orphan_refs", "duplicate_refs", "oversize_reductions", "crossed_msgs_session", "locked_msgs_session", "crossed_msgs_ext",
            "locked_msgs_ext", "engine_mismatch_msgs", "time_backwards", "zero_share_adds", "halt_msgs_session", "one_sided_ns_session", "orders_left_at_end"]
    allc = [c for v in out["checks"].values() for c in v.values()]
    ex_ = sum(c["exec_session"] for c in allc)
    out["totals"] = {**{k: sum(c[k] for c in allc) for k in zero + ["messages", "book_messages", "msgs_after_1600", "exec_session"]},
                     "front_of_queue_share": sum(c["exec_front_of_queue"] for c in allc) / ex_, "at_best_share": sum(c["exec_at_best"] for c in allc) / ex_,
                     "frames": sum(f["frames"] for f in out["files"].values()), "days": len(days),
                     "reproduced_features": sum(r["features_identical"] for v in out["reproduction"].values() for r in v.values()),
                     "reproduced_trades": sum(r["trades_identical"] for v in out["reproduction"].values() for r in v.values()), "ticker_days": len(keys)}
    write("integrity.json", out)
    print(json.dumps(out["totals"], indent=1))


if __name__ == "__main__":
    main()
