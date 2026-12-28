"""Tests of why some trades skip the front of the queue (docs/METHODS.md 10) -> results/queue_skips.json."""
import json, subprocess
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from mm_common import *


def shares(rs):
    n = Counter()
    for r in rs:
        n.update(r)
    q = lambda a, b: n[a] / n[b]
    return n, {"skip_rate": q("skips", "trades"), "skip_rate_0935_1555": q("skips_0935_1555", "trades_0935_1555"),
               "first_5min_of_skips": q("skips_first_5min", "skips"),
               "same_timestamp": q("front_trades_same_ts", "skips"), "trades_later": q("front_trades_later", "skips"),
               "cancelled": (n["front_cancelled_same_ts"] + n["front_cancelled_later"]) / n["skips"],
               "whole_dollar_of_skips": q("skips_whole_dollar", "skips"), "whole_dollar_of_trades": q("trades_whole_dollar", "trades"),
               "skip_rate_whole_dollar": q("skips_whole_dollar", "trades_whole_dollar"),
               "skip_rate_other_prices": (n["skips"] - n["skips_whole_dollar"]) / (n["trades"] - n["trades_whole_dollar"])}


def main():
    new = [d for d in NEW_DAYS if (SLICES / f"{d}.json").exists()]
    keys = [(d, t) for d in DAYS + new for t in TICKERS]
    with ThreadPoolExecutor(6) as ex:
        R = dict(zip(keys, ex.map(lambda k: json.loads(subprocess.run([ROOT / "build/queue_skips", SLICES / f"{k[0]}_{k[1]}.itch"], check=True, capture_output=True, text=True).stdout), keys)))
    n, sh = shares([R[(d, t)] for d in DAYS for t in TICKERS])
    out = {"totals": {k: n[k] for k in next(iter(R.values()))}, "by_ticker_day": {iso(d): {t: R[(d, t)] for t in TICKERS} for d in DAYS}, "shares": sh}
    old = json.load(open(RESULTS / "integrity.json"))["totals"]
    assert n["trades"] == old["exec_session"] and abs(1 - sh["skip_rate"] - old["front_of_queue_share"]) < 1e-7  # agrees with book_check
    if new:  # not planned in advance: does the pattern found on the panel hold on the new days?
        m, sn = shares([R[(d, t)] for d in new for t in TICKERS])
        rep = json.load(open(RESULTS / "replication.json"))["integrity_new"]
        assert m["trades"] == rep["exec_session"] and m["skips"] == rep["exec_session"] - rep["exec_front_of_queue"]
        out["new_days"] = {"totals": {k: m[k] for k in out["totals"]}, "shares": sn, "by_day": {iso(d): shares([R[(d, t)] for t in TICKERS])[1] for d in new}}
    write("queue_skips.json", out)
    print(json.dumps({"panel": sh, "new": out.get("new_days", {}).get("shares"), "new_totals": out.get("new_days", {}).get("totals")}, indent=1))


if __name__ == "__main__":
    main()
