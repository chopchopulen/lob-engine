"""Download archive days and slice them in one pass, without storing the raw file.

Ranges are fetched over several connections and passed on in order to
`gunzip | itch_slice`. gunzip checks the CRC and the slicer the framing, so a
damaged download fails. Output: data/slices/<YYYYMMDD>_<TICKER>.itch and .json.

Usage: python scripts/stream_itch.py            (every replication day still missing)
"""
import json, os, subprocess, sys, time, urllib.request
from collections import deque
from concurrent.futures import ThreadPoolExecutor
from mm_common import *

URL = "https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/"
CHUNK, WORKERS = 16 << 20, 24


def part(url, lo, hi):
    for k in range(12):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"Range": f"bytes={lo}-{hi}"}), timeout=60) as r:
                d = r.read()
            if r.status == 206 and len(d) == hi - lo + 1:
                return d
        except Exception:
            pass
        time.sleep(min(60, 3 * (k + 1)))
    raise IOError(f"range {lo} failed")


def day(d, name):
    final = SLICES / f"{d}.json"
    if final.exists():
        return print(d, "present", flush=True)
    url, t0 = URL + name, time.time()
    size = int(urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=60).headers["Content-Length"])
    tmp = SLICES / f"{d}.json.tmp"
    with open(tmp, "w") as out:
        gz = subprocess.Popen(["gunzip", "-c"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        sl = subprocess.Popen([ROOT / "build/itch_slice", "-", SLICES / d, *TICKERS], stdin=gz.stdout, stdout=out)
        gz.stdout.close()
        with ThreadPoolExecutor(WORKERS) as ex:
            q, los = deque(), iter(range(0, size, CHUNK))
            nxt = lambda: next(los, None)
            for lo in iter(lambda: nxt() if len(q) < WORKERS * 2 else None, None):
                q.append(ex.submit(part, url, lo, min(size, lo + CHUNK) - 1))
            while q:
                gz.stdin.write(q.popleft().result())
                lo = nxt()
                if lo is not None:
                    q.append(ex.submit(part, url, lo, min(size, lo + CHUNK) - 1))
        gz.stdin.close()
        rc = gz.wait(), sl.wait()
    if any(rc):
        raise IOError(f"{d}: gunzip/slicer exit codes {rc}")
    j = json.load(open(tmp))
    j.update(source=name, compressed_bytes=size)
    json.dump(j, open(tmp, "w"))
    os.rename(tmp, final)
    s = time.time() - t0
    print(d, "ok", size, f"{s:.0f}s {size / s / 1e6:.1f} MB/s", flush=True)


if __name__ == "__main__":
    for d, name in NEW_DAYS.items():
        try:
            day(d, name)
        except Exception as e:
            print(d, "FAILED", e, flush=True)
