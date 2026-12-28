#!/usr/bin/env bash
# Slice every raw day that is present, then check and replay it.
# Usage: scripts/run_pipeline.sh [YYYYMMDD ...]   (default: the 7 panel days)
# Raw files are only ever read. RAW_20200130 may point to a file elsewhere.
set -euo pipefail
cd "$(dirname "$0")/.."
TICKERS=(AAPL AMZN ETSY NFLX WDAY)
DAYS=("$@"); [ $# -gt 0 ] || DAYS=(20190130 20190327 20190730 20190830 20191030 20191230 20200130)
RAW_20200130="${RAW_20200130:-$HOME/Desktop/lob-engine/NASDAQ ITCH 50 Jan 30 2020}"
mkdir -p data/slices data/sim
raw_path() {  # MMDDYYYY naming in data/raw
    local m="data/raw/${1:4:4}${1:0:4}.NASDAQ_ITCH50"
    if [ -f "$m" ]; then echo "$m"; elif [ -f "$m.gz" ]; then echo "$m.gz"
    elif [ "$1" = 20200130 ] && [ -f "$RAW_20200130" ]; then echo "$RAW_20200130"; fi
}
for d in "${DAYS[@]}"; do
    if [ ! -f "data/slices/$d.json" ]; then
        raw=$(raw_path "$d"); [ -n "$raw" ] || { echo "$d: raw file missing, skipped"; continue; }
        case "$raw" in
            *.gz) gunzip -c "$raw" | ./build/itch_slice - "data/slices/$d" "${TICKERS[@]}" > "data/slices/$d.json.tmp" ;;
            *) ./build/itch_slice "$raw" "data/slices/$d" "${TICKERS[@]}" > "data/slices/$d.json.tmp" ;;
        esac
        mv "data/slices/$d.json.tmp" "data/slices/$d.json"
    fi
    pids=()
    for t in "${TICKERS[@]}"; do
        ( ./build/book_check "data/slices/${d}_$t.itch" "$t" > "data/sim/${d}_${t}_check.json"
          ./build/mm_replay "data/slices/${d}_$t.itch" "data/sim/${d}_$t" ) & pids+=($!)
    done
    for p in "${pids[@]}"; do wait "$p"; done
    echo "$d: done"
done
