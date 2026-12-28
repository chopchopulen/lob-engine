"""Resumable, chunked download of raw ITCH days into data/raw (gitignored).

Nasdaq's server limits speed per connection, so each file is fetched in 32 MB
ranges over a few connections. Finished chunks are listed in <file>.done, so an
interrupted run resumes. A file gets its final name only when its size matches
and `gzip -t` passes. Existing files are never touched.

Usage: python scripts/fetch_itch.py 01302019 03272019 ...
"""
import os, subprocess, sys, threading, time, urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed

BASE = "https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/{}.NASDAQ_ITCH50.gz"
RAW = os.path.join(os.path.dirname(__file__), "..", "data", "raw")
CHUNK, WORKERS = 32 << 20, 16


def fetch(url, path, i, size):
    lo, hi = i * CHUNK, min(size, (i + 1) * CHUNK) - 1
    for attempt in range(12):
        try:
            req = urllib.request.Request(url, headers={"Range": f"bytes={lo}-{hi}"})
            with urllib.request.urlopen(req, timeout=60) as r:
                if r.status != 206:
                    raise IOError(f"status {r.status}")
                data = r.read()
            if len(data) != hi - lo + 1:
                raise IOError("short read")
            with open(path, "r+b") as f:
                f.seek(lo)
                f.write(data)
            return i
        except Exception:
            time.sleep(min(60, 3 * (attempt + 1)))
    raise IOError(f"chunk {i} failed")


def main(dates):
    lock = threading.Lock()
    for d in dates:
        final = os.path.join(RAW, f"{d}.NASDAQ_ITCH50.gz")
        if os.path.exists(final):
            print(d, "already present", flush=True)
            continue
        url, part, done_path = BASE.format(d), final + ".chunks", final + ".done"
        size = int(urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=60).headers["Content-Length"])
        done = set(map(int, open(done_path).read().split())) if os.path.exists(done_path) else set()
        if not os.path.exists(part):
            with open(part, "wb") as f:
                f.truncate(size)
            done = set()
        todo = [i for i in range((size + CHUNK - 1) // CHUNK) if i not in done]
        with ThreadPoolExecutor(WORKERS) as ex, open(done_path, "a") as log:
            for fut in as_completed([ex.submit(fetch, url, part, i, size) for i in todo]):
                with lock:
                    log.write(f"{fut.result()}\n")
                    log.flush()
        subprocess.run(["gzip", "-t", "-S", ".chunks", part], check=True)
        os.rename(part, final)
        os.remove(done_path)
        print(d, "ok", size, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
