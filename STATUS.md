<!-- Generated from docs/templates/STATUS.md by scripts/build_docs.py. Edit the template. -->
# Status

## Data

Venue: Nasdaq (XNAS) TotalView-ITCH 5.0. Five tickers: AAPL, AMZN, ETSY, NFLX, WDAY. All raw files were read, never changed.

| Day | File | Size on disk (bytes) | Uncompressed (bytes) | Messages |
|---|---|---:|---:|---:|
| 2019-01-30 | `data/raw/01302019.NASDAQ_ITCH50.gz` | 4,764,426,091 | 11,245,883,092 | 368,366,634 |
| 2019-03-27 | `data/raw/03272019.NASDAQ_ITCH50.gz` | 5,510,131,732 | 12,874,304,981 | 422,264,305 |
| 2019-07-30 | `data/raw/07302019.NASDAQ_ITCH50.gz` | 3,662,140,094 | 8,661,679,413 | 282,229,684 |
| 2019-08-30 | `data/raw/08302019.NASDAQ_ITCH50.gz` | 4,075,649,457 | 9,501,203,136 | 310,317,357 |
| 2019-10-30 | `data/raw/10302019.NASDAQ_ITCH50.gz` | 3,872,931,242 | 9,035,016,843 | 293,989,079 |
| 2019-12-30 | `data/raw/12302019.NASDAQ_ITCH50` | 8,251,407,909 | 8,251,407,909 | 268,744,780 |
| 2020-01-30 | `~/Desktop/lob-engine/NASDAQ ITCH 50 Jan 30 2020` | 12,952,050,754 | 12,952,050,754 | 423,285,709 |

Only 2019-12-30 and 2020-01-30 were on disk at the start. The other five were downloaded again from
Nasdaq's public archive; each passed `gzip -t` and was read to its last message without truncation.

## Integrity, 35 ticker-days, 21,156,797 messages

| Check | Result |
|---|---:|
| Messages naming an unknown order | 0 |
| Order numbers used twice | 0 |
| Reductions larger than the order (negative size) | 0 |
| Crossed book, regular hours / other hours | 0 / 0 |
| Locked book, regular hours / other hours | 0 / 0 |
| Disagreements between `OrderBook` and `L3Book`, checked after every message | 0 |
| Timestamps going backwards | 0 |
| Orders left open at the end of the day | 0 |
| Trading halts in regular hours | 0 |
| Messages after 16:00 (normal after-hours activity) | 842,585 |
| Displayed trades that hit the best price | 100.00% |
| Displayed trades that hit the order my queue had first | 99.08% |

By day and ticker (share of trades hitting the front of the queue; messages after 16:00):

| Day | AAPL | AMZN | ETSY | NFLX | WDAY |
|---|---|---|---|---|---|
| 2019-01-30 | 98.91%; 45,112 | 98.42%; 43,707 | 99.98%; 1,429 | 99.24%; 15,092 | 100.00%; 1,808 |
| 2019-03-27 | 99.76%; 37,020 | 98.56%; 36,740 | 100.00%; 1,265 | 98.92%; 13,498 | 100.00%; 2,285 |
| 2019-07-30 | 99.26%; 91,863 | 97.31%; 35,145 | 100.00%; 1,320 | 98.94%; 16,742 | 99.92%; 2,406 |
| 2019-08-30 | 99.82%; 40,859 | 98.85%; 40,590 | 99.97%; 1,697 | 99.54%; 15,968 | 99.81%; 2,951 |
| 2019-10-30 | 98.75%; 66,477 | 97.53%; 43,203 | 99.87%; 10,219 | 99.02%; 16,249 | 99.67%; 2,915 |
| 2019-12-30 | 98.91%; 27,886 | 97.27%; 37,559 | 99.88%; 2,308 | 99.06%; 11,737 | 100.00%; 3,392 |
| 2020-01-30 | 98.69%; 33,183 | 98.89%; 123,175 | 100.00%; 1,930 | 99.32%; 11,735 | 100.00%; 3,120 |

Every other check above is zero for every day and ticker. Full counts: `results/integrity.json`.

## Every number in FINAL_NUMBERS.md and the README

"Reproduces" was tested in this run by rerunning the code. Benchmarks were not rerun, by instruction.

| Number | Status | Reproduces? |
|---|---|---|
| `BM_FullPipeline` mean 17.17 ns, p50 16.93 ns; the other seven benchmarks | claimable | not rerun (benchmark) |
| Pool-allocator latency reductions | claimable | not rerun (benchmark) |
| Parse throughput 18.4-18.8M msg/s | claimable | speed not rerun; its message count is exact: 263,241,937 |
| End to end ~19.5M msg/s, 14.68 s | claimable | speed not rerun; the count 268,744,780 is exact |
| Early-exit speedup 1.88x | claimable | not rerun (benchmark) |
| Contemporaneous OFI R², pooled | claimable | yes, identical |
| Predictive OFI R², cross-regime split | claimable | yes, identical |
| Hidden-volume shares | claimable | yes; AMZN's input was cut short, effect under 0.1 point |
| Trades at the displayed price: 100% | claimable | yes, 100.00% of displayed trades hit an order at the best price |
| Lee-Ready accuracy on `C` trades | claimable, AMZN count corrected | yes on the old input; AMZN has 364 trades, not 353 |
| BVC error 0.1981 | claimable, corrected to 0.1983 | yes on the old input |
| README: "BVC is more accurate than Lee-Ready" (0.1981 vs 0.2911) | **retired by this run** | the figures reproduce, the comparison is invalid (AUDIT.md 1) |
| 41-209 ns latencies; p99 and p999; `items_per_second` table | retired | not applicable |
| 226M messages / 7.8M msg/s / 29.0 s; ~18.8k msg/s | retired | no |
| "BVC ~6x worse" framing | retired | see AUDIT.md 1 |
| OFI iterations 1-3, spread vs volatility, cross-asset, `signal_decay.png` | void | computed before commit 3253443 |
| README sample run: 1,512,179 messages and 60,543 trades for AAPL | claimable | yes, both exact when the engine is rerun on the AAPL slice; trades here means displayed (`E` and `C`), not hidden |
| README sample run: 27.87 s elapsed | stale | predates the early exit; see AUDIT.md 5 |

The feature files behind the OFI numbers reproduce byte for byte in 35 of 35 cases, the trade files in 34 of 35.
