# Status

## Data

Venue: {{I['venue']}}. Five tickers: {{', '.join(TK)}}. All raw files were read, never changed.

| Day | File | Size on disk (bytes) | Uncompressed (bytes) | Messages |
|---|---|---:|---:|---:|
{{rows(I['files'].items(), lambda kv: (kv[0], '`'+kv[1]['path']+'`', num(kv[1]['bytes_on_disk'],0), num(kv[1]['uncompressed_bytes'],0), num(kv[1]['frames'],0)))}}

Only 2019-12-30 and 2020-01-30 were on disk at the start. The other five were downloaded again from
Nasdaq's public archive; each passed `gzip -t` and was read to its last message without truncation.

## Integrity, {{Z['ticker_days']}} ticker-days, {{num(Z['messages'],0)}} messages

| Check | Result |
|---|---:|
| Messages naming an unknown order | {{Z['orphan_refs']}} |
| Order numbers used twice | {{Z['duplicate_refs']}} |
| Reductions larger than the order (negative size) | {{Z['oversize_reductions']}} |
| Crossed book, regular hours / other hours | {{Z['crossed_msgs_session']}} / {{Z['crossed_msgs_ext']}} |
| Locked book, regular hours / other hours | {{Z['locked_msgs_session']}} / {{Z['locked_msgs_ext']}} |
| Disagreements between `OrderBook` and `L3Book`, checked after every message | {{Z['engine_mismatch_msgs']}} |
| Timestamps going backwards | {{Z['time_backwards']}} |
| Orders left open at the end of the day | {{Z['orders_left_at_end']}} |
| Trading halts in regular hours | {{Z['halt_msgs_session']}} |
| Messages after 16:00 (normal after-hours activity) | {{num(Z['msgs_after_1600'],0)}} |
| Displayed trades that hit the best price | {{pct(Z['at_best_share'],2)}} |
| Displayed trades that hit the order my queue had first | {{pct(Z['front_of_queue_share'],2)}} |

By day and ticker (share of trades hitting the front of the queue; messages after 16:00):

| Day | {{' | '.join(TK)}} |
|---|{{'---|'*5}}
{{rows(I['checks'].items(), lambda kv: [kv[0]] + [pct(kv[1][t]['exec_front_of_queue']/kv[1][t]['exec_session'],2)+'; '+num(kv[1][t]['msgs_after_1600'],0) for t in TK])}}

Every other check above is zero for every day and ticker. Full counts: `results/integrity.json`.

## Every number in FINAL_NUMBERS.md and the README

"Reproduces" was tested in this run by rerunning the code. Benchmarks were not rerun, by instruction.

| Number | Status | Reproduces? |
|---|---|---|
| `BM_FullPipeline` mean {{K['latency_mean_ns']}} ns, p50 {{K['latency_p50_ns']}} ns; the other seven benchmarks | claimable | not rerun (benchmark) |
| Pool-allocator latency reductions | claimable | not rerun (benchmark) |
| Parse throughput 18.4-18.8M msg/s | claimable | speed not rerun; its message count is exact: {{num(P['parse_callback_messages_20191230'],0)}} |
| End to end ~{{K['end_to_end_msgs_per_s_millions']}}M msg/s, {{K['end_to_end_seconds']}} s | claimable | speed not rerun; the count {{num(I['files']['2019-12-30']['frames'],0)}} is exact |
| Early-exit speedup 1.88x | claimable | not rerun (benchmark) |
| Contemporaneous OFI R², pooled | claimable | yes, {{P['files']['results/panel_contemporaneous_r2.csv']}} |
| Predictive OFI R², cross-regime split | claimable | yes, {{P['files']['results/panel_predictive_summary.csv']}} |
| Hidden-volume shares | claimable | yes; AMZN's input was cut short, effect under 0.1 point |
| Trades at the displayed price: 100% | claimable | yes, {{pct(Z['at_best_share'],2)}} of displayed trades hit an order at the best price |
| Lee-Ready accuracy on `C` trades | claimable, AMZN count corrected | yes on the old input; AMZN has {{P['rebuilt_inputs']['amzn_c_trades']}} trades, not {{P['july_inputs']['amzn_c_trades']}} |
| BVC error {{P['july_inputs']['bvc_mae']}} | claimable, corrected to {{P['rebuilt_inputs']['bvc_mae']}} | yes on the old input |
| README: "BVC is more accurate than Lee-Ready" ({{P['july_inputs']['bvc_mae']}} vs {{P['july_inputs']['lr_c_only']}}) | **retired by this run** | the figures reproduce, the comparison is invalid (AUDIT.md 1) |
| 41-209 ns latencies; p99 and p999; `items_per_second` table | retired | not applicable |
| 226M messages / 7.8M msg/s / 29.0 s; ~18.8k msg/s | retired | no |
| "BVC ~6x worse" framing | retired | see AUDIT.md 1 |
| OFI iterations 1-3, spread vs volatility, cross-asset, `signal_decay.png` | void | computed before commit 3253443 |
| README sample run: 1,512,179 messages and 60,543 trades for AAPL | claimable | yes, both exact when the engine is rerun on the AAPL slice; trades here means displayed (`E` and `C`), not hidden |
| README sample run: 27.87 s elapsed | stale | predates the early exit; see AUDIT.md 5 |

The feature files behind the OFI numbers reproduce byte for byte in {{Z['reproduced_features']}} of {{Z['ticker_days']}} cases, the trade files in {{Z['reproduced_trades']}} of {{Z['ticker_days']}}.
